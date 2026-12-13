#include "monitor.h"
#include "led.h"
#include "audio.h"
#include <string.h>
#include <wchar.h>

#ifndef PROCESS_QUERY_LIMITED_INFORMATION
#define PROCESS_QUERY_LIMITED_INFORMATION 0x1000
#endif

#define AUDIO_HIST_LEN 25

typedef BOOL  (WINAPI *PFN_QFPINW)(HANDLE, DWORD, LPWSTR, PDWORD);
typedef DWORD (WINAPI *PFN_GMBNW)(HANDLE, HMODULE, LPWSTR, DWORD);
typedef DWORD (WINAPI *PFN_GPIFNW)(HANDLE, LPWSTR, DWORD);
typedef BOOL  (WINAPI *PFN_GETSYSTIMES)(LPFILETIME, LPFILETIME, LPFILETIME);

typedef struct {
    DWORD host_pid;
    DWORD child_pid;
} UwpEnumCtx;

static CRITICAL_SECTION g_mon_cs;
static HANDLE           g_thread        = NULL;
static HANDLE           g_stop_event    = NULL;
static HWND             g_notify_hwnd   = NULL;
static AppConfig        g_mon_cfg;
static MonitorStatus    g_status        = MON_STATUS_ACTIVE;
static int              g_reset_act     = 0;
static int              g_initialized   = 0;

static DWORD            g_kb_act_seq    = 0;
static DWORD            g_kb_edge_seq   = 0;

static int              g_timer_running = 0;
static DWORD            g_timer_end     = 0;
static int              g_timer_rem_sec = 0;
static int              g_hw_test_req   = 0;

static HMODULE          g_psapi_mod     = NULL;
static PFN_QFPINW       g_pfn_qfpin     = NULL;
static PFN_GMBNW        g_pfn_gmbn      = NULL;
static PFN_GPIFNW       g_pfn_gpifn     = NULL;
static PFN_GETSYSTIMES  g_pfn_gst       = NULL;

static void init_proc_apis(void) {
    HMODULE hKernel;
    FARPROC fp;

    g_pfn_qfpin = NULL;
    g_pfn_gmbn  = NULL;
    g_pfn_gpifn = NULL;
    g_pfn_gst   = NULL;
    g_psapi_mod = NULL;

    hKernel = GetModuleHandleW(L"kernel32.dll");
    if (hKernel) {
        fp = GetProcAddress(hKernel, "QueryFullProcessImageNameW");
        if (fp) {
            memcpy(&g_pfn_qfpin, &fp, sizeof(g_pfn_qfpin));
        }
        fp = GetProcAddress(hKernel, "GetSystemTimes");
        if (fp) {
            memcpy(&g_pfn_gst, &fp, sizeof(g_pfn_gst));
        }
    }

    g_psapi_mod = LoadLibraryW(L"psapi.dll");
    if (g_psapi_mod) {
        fp = GetProcAddress(g_psapi_mod, "GetModuleBaseNameW");
        if (fp) {
            memcpy(&g_pfn_gmbn, &fp, sizeof(g_pfn_gmbn));
        }
        fp = GetProcAddress(g_psapi_mod, "GetProcessImageFileNameW");
        if (fp) {
            memcpy(&g_pfn_gpifn, &fp, sizeof(g_pfn_gpifn));
        }
    }
}

static void free_proc_apis(void) {
    g_pfn_qfpin = NULL;
    g_pfn_gmbn  = NULL;
    g_pfn_gpifn = NULL;
    g_pfn_gst   = NULL;
    if (g_psapi_mod) {
        FreeLibrary(g_psapi_mod);
        g_psapi_mod = NULL;
    }
}

static ULONGLONG ft_to_u64(const FILETIME *ft) {
    return ((ULONGLONG)ft->dwHighDateTime << 32) | (ULONGLONG)ft->dwLowDateTime;
}

static void extract_basename(const WCHAR *path, WCHAR *out, int out_chars) {
    const WCHAR *last = path;
    const WCHAR *p = path;

    if (!path || !out || out_chars <= 0) {
        return;
    }
    while (*p) {
        if (*p == L'\\' || *p == L'/') {
            last = p + 1;
        }
        ++p;
    }
    lstrcpynW(out, last, out_chars);
}

static int get_process_name_by_pid(DWORD pid, WCHAR *out, int out_chars) {
    HANDLE hProc;
    WCHAR full[MAX_PATH];

    out[0] = L'\0';
    if (pid == 0) {
        return 0;
    }

    if (g_pfn_qfpin) {
        hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hProc) {
            DWORD len = MAX_PATH;
            BOOL ok = g_pfn_qfpin(hProc, 0, full, &len);
            CloseHandle(hProc);
            if (ok && len > 0) {
                extract_basename(full, out, out_chars);
                return (out[0] != L'\0') ? 1 : 0;
            }
        }
    }

    if (g_pfn_gmbn) {
        hProc = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
        if (hProc) {
            DWORD len = g_pfn_gmbn(hProc, NULL, out, (DWORD)out_chars);
            CloseHandle(hProc);
            if (len > 0) {
                return 1;
            }
        }
    }

    if (g_pfn_gpifn) {
        hProc = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
        if (hProc) {
            DWORD len = g_pfn_gpifn(hProc, full, MAX_PATH);
            CloseHandle(hProc);
            if (len > 0) {
                extract_basename(full, out, out_chars);
                return (out[0] != L'\0') ? 1 : 0;
            }
        }
    }

    return 0;
}

static BOOL CALLBACK enum_uwp_child_proc(HWND child, LPARAM lParam) {
    UwpEnumCtx *ctx = (UwpEnumCtx *)lParam;
    DWORD pid = 0;

    GetWindowThreadProcessId(child, &pid);
    if (pid != 0 && pid != ctx->host_pid) {
        ctx->child_pid = pid;
        return FALSE;
    }
    return TRUE;
}

static int resolve_window_process_name(HWND fg, DWORD pid, WCHAR *out, int out_chars) {
    if (!get_process_name_by_pid(pid, out, out_chars)) {
        return 0;
    }

    if (lstrcmpiW(out, L"ApplicationFrameHost.exe") == 0) {
        UwpEnumCtx ctx;
        WCHAR child_name[MAX_PATH];

        ctx.host_pid  = pid;
        ctx.child_pid = 0;
        EnumChildWindows(fg, enum_uwp_child_proc, (LPARAM)&ctx);
        if (ctx.child_pid != 0 && get_process_name_by_pid(ctx.child_pid, child_name, MAX_PATH)) {
            lstrcpynW(out, child_name, out_chars);
            return 1;
        }
        return 0;
    }

    return 1;
}

static int is_name_in_exclude_list(const WCHAR *proc_name, const WCHAR *list) {
    const WCHAR *p = list;
    WCHAR token[128];
    WCHAR with_ext[136];

    if (!proc_name || proc_name[0] == L'\0' || !list || list[0] == L'\0') {
        return 0;
    }

    while (*p) {
        int len = 0;

        while (*p == L' ' || *p == L'\t' || *p == L';' || *p == L',') {
            ++p;
        }
        if (*p == L'\0') {
            break;
        }

        while (*p && *p != L';' && *p != L',') {
            if (len < 127) {
                token[len++] = *p;
            }
            ++p;
        }
        while (len > 0 && (token[len - 1] == L' ' || token[len - 1] == L'\t')) {
            --len;
        }
        token[len] = L'\0';

        if (len == 0) {
            continue;
        }
        if (lstrcmpiW(token, proc_name) == 0) {
            return 1;
        }
        if (wcschr(token, L'.') == NULL && len < 120) {
            wsprintfW(with_ext, L"%s.exe", token);
            if (lstrcmpiW(with_ext, proc_name) == 0) {
                return 1;
            }
        }
    }

    return 0;
}

static int is_foreground_fullscreen(HWND fg, DWORD fg_pid, DWORD self_pid) {
    WCHAR cls[64];
    RECT rc_win;
    HMONITOR hMon;
    MONITORINFO mi;

    if (!fg || fg_pid == self_pid) {
        return 0;
    }
    if (!IsWindowVisible(fg) || IsIconic(fg)) {
        return 0;
    }
    if (fg == GetDesktopWindow() || fg == GetShellWindow()) {
        return 0;
    }

    cls[0] = L'\0';
    if (GetClassNameW(fg, cls, 64) > 0) {
        if (lstrcmpiW(cls, L"Progman") == 0 ||
            lstrcmpiW(cls, L"WorkerW") == 0 ||
            lstrcmpiW(cls, L"Shell_TrayWnd") == 0 ||
            lstrcmpiW(cls, L"Shell_SecondaryTrayWnd") == 0) {
            return 0;
        }
    }

    if (!GetWindowRect(fg, &rc_win)) {
        return 0;
    }
    hMon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    if (!hMon) {
        return 0;
    }

    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) {
        return 0;
    }

    return (rc_win.left   <= mi.rcMonitor.left &&
            rc_win.top    <= mi.rcMonitor.top &&
            rc_win.right  >= mi.rcMonitor.right &&
            rc_win.bottom >= mi.rcMonitor.bottom) ? 1 : 0;
}

static int is_within_schedule(const AppConfig *cfg) {
    SYSTEMTIME st;
    int now_min;
    int start_min;
    int end_min;

    if (!cfg->schedule_enabled) {
        return 1;
    }

    GetLocalTime(&st);
    now_min   = (int)st.wHour * 60 + (int)st.wMinute;
    start_min = cfg->schedule_start_min;
    end_min   = cfg->schedule_end_min;

    if (start_min == end_min) {
        return 1;
    }
    if (start_min < end_min) {
        return (now_min >= start_min && now_min < end_min) ? 1 : 0;
    }
    return (now_min >= start_min || now_min < end_min) ? 1 : 0;
}

static DWORD get_last_input_tick(void) {
    LASTINPUTINFO lii;
    lii.cbSize = sizeof(lii);
    if (GetLastInputInfo(&lii)) {
        return lii.dwTime;
    }
    return GetTickCount();
}

static void begin_flash_sequence(
    int *steps_left, int *next_led, DWORD *next_tick, DWORD *step_ms_out,
    DWORD now_tick, DWORD step_ms
) {
    int curr = led_get_state();
    *next_led    = curr ? 0 : 1;
    *steps_left  = 6;
    *step_ms_out = step_ms;
    *next_tick   = now_tick;
}

static DWORD WINAPI monitor_thread_proc(LPVOID param) {
    AppConfig cfg;
    MonitorStatus prev_status = MON_STATUS_ACTIVE;
    MonitorStatus next_status = MON_STATUS_ACTIVE;
    DWORD self_pid = GetCurrentProcessId();
    DWORD prev_input_tick;
    DWORD last_activity_tick;
    DWORD prev_kb_act_seq = 0;
    DWORD prev_kb_edge_seq = 0;
    DWORD last_fg_check = 0;
    DWORD last_ui_post = 0;
    DWORD last_cpu_tick = 0;
    DWORD cpu_cooldown_until = 0;
    DWORD audio_hold_until = 0;
    DWORD typing_pulse_until = 0;
    DWORD pattern_epoch = 0;
    DWORD flash_next_tick = 0;
    DWORD flash_step_ms = 250;
    DWORD sleep_ms = 50;
    ULONGLONG prev_cpu_idle = 0;
    ULONGLONG prev_cpu_kern = 0;
    ULONGLONG prev_cpu_user = 0;
    HWND  cached_fg = NULL;
    DWORD cached_pid = 0;
    WCHAR cached_proc[MAX_PATH];
    float audio_hist[AUDIO_HIST_LEN];
    int audio_hist_idx = 0;
    int audio_hist_cnt = 0;
    int audio_active = 0;
    int cpu_has_prev = 0;
    int cpu_high_sec = 0;
    int flash_steps_left = 0;
    int flash_next_led = 0;
    int fg_excluded = 0;
    int fg_fullscreen = 0;
    int is_idle = 0;
    int ui_dirty = 0;
    int prev_mode = -1;
    int prev_wake_mouse = -1;
    int prev_advanced = -1;

    (void)param;

    cached_proc[0]     = L'\0';
    ZeroMemory(audio_hist, sizeof(audio_hist));
    prev_input_tick    = get_last_input_tick();
    last_activity_tick = GetTickCount();
    last_cpu_tick      = last_activity_tick;
    cpu_cooldown_until = last_activity_tick;
    pattern_epoch      = last_activity_tick;

    while (WaitForSingleObject(g_stop_event, sleep_ms) == WAIT_TIMEOUT) {
        int reset_req;
        int hw_test_req;
        int led_changed = 0;
        int force_ui_post = 0;
        int timer_finished = 0;
        int use_adv;
        int effective_wake_mouse;
        int effective_mode;
        int fast_mode;
        int kb_act_hit;
        int kb_edge_hit;
        DWORD curr_kb_act_seq;
        DWORD curr_kb_edge_seq;
        DWORD now_tick;
        DWORD curr_input_tick;

        now_tick = GetTickCount();

        EnterCriticalSection(&g_mon_cs);
        cfg              = g_mon_cfg;
        reset_req        = g_reset_act;
        g_reset_act      = 0;
        hw_test_req      = g_hw_test_req;
        g_hw_test_req    = 0;
        curr_kb_act_seq  = g_kb_act_seq;
        curr_kb_edge_seq = g_kb_edge_seq;

        if (g_timer_running) {
            if (!cfg.advanced_view) {
                g_timer_running = 0;
                g_timer_rem_sec = 0;
                force_ui_post   = 1;
            } else {
                LONG rem_ms = (LONG)(g_timer_end - now_tick);
                if (rem_ms <= 0) {
                    g_timer_running = 0;
                    g_timer_rem_sec = 0;
                    timer_finished  = 1;
                    force_ui_post   = 1;
                } else {
                    int rem_sec = (int)((rem_ms + 999L) / 1000L);
                    if (rem_sec != g_timer_rem_sec) {
                        g_timer_rem_sec = rem_sec;
                        force_ui_post   = 1;
                    }
                }
            }
        }
        LeaveCriticalSection(&g_mon_cs);

        kb_act_hit       = (curr_kb_act_seq != prev_kb_act_seq) ? 1 : 0;
        kb_edge_hit      = (curr_kb_edge_seq != prev_kb_edge_seq) ? 1 : 0;
        prev_kb_act_seq  = curr_kb_act_seq;
        prev_kb_edge_seq = curr_kb_edge_seq;

        use_adv              = cfg.advanced_view ? 1 : 0;
        effective_wake_mouse = use_adv ? cfg.wake_on_mouse : 1;
        effective_mode       = (!use_adv && cfg.mode > KG_MODE_SMART) ? KG_MODE_SMART : cfg.mode;
        fast_mode            = (effective_mode == KG_MODE_AUDIO ||
                                effective_mode == KG_MODE_TYPING ||
                                effective_mode == KG_MODE_PATTERN);

        if (reset_req || effective_mode != prev_mode ||
            effective_wake_mouse != prev_wake_mouse || use_adv != prev_advanced) {
            if (prev_mode == KG_MODE_AUDIO && effective_mode != KG_MODE_AUDIO && audio_active) {
                audio_shutdown();
                audio_active = 0;
            }
            if (!use_adv) {
                flash_steps_left = 0;
                cpu_has_prev     = 0;
                cpu_high_sec     = 0;
            }

            prev_mode          = effective_mode;
            prev_wake_mouse    = effective_wake_mouse;
            prev_advanced      = use_adv;
            prev_input_tick    = get_last_input_tick();
            last_activity_tick = now_tick;
            last_fg_check      = now_tick - 1000UL;
            is_idle            = 0;
            kb_act_hit         = 0;
            kb_edge_hit        = 0;
            audio_hold_until   = now_tick;
            typing_pulse_until = now_tick;
            pattern_epoch      = now_tick;
            audio_hist_idx     = 0;
            audio_hist_cnt     = 0;
            ZeroMemory(audio_hist, sizeof(audio_hist));
        }

        if (effective_mode == KG_MODE_SMART) {
            if (effective_wake_mouse) {
                curr_input_tick = get_last_input_tick();
                if (curr_input_tick != prev_input_tick) {
                    prev_input_tick = curr_input_tick;
                    if (!led_is_self_input(curr_input_tick)) {
                        last_activity_tick = now_tick;
                        is_idle = 0;
                    }
                }
            } else if (kb_act_hit) {
                last_activity_tick = now_tick;
                is_idle = 0;
            }
        }

        if (!use_adv) {
            cached_fg      = NULL;
            cached_pid     = 0;
            cached_proc[0] = L'\0';
            fg_excluded    = 0;
            fg_fullscreen  = 0;
        } else if ((DWORD)(now_tick - last_fg_check) >= 250UL) {
            HWND fg = GetForegroundWindow();
            DWORD pid = 0;

            last_fg_check = now_tick;
            if (fg) {
                GetWindowThreadProcessId(fg, &pid);
                if (fg != cached_fg || pid != cached_pid) {
                    if (resolve_window_process_name(fg, pid, cached_proc, MAX_PATH)) {
                        cached_fg  = fg;
                        cached_pid = pid;
                    } else {
                        cached_fg  = NULL;
                        cached_pid = 0;
                    }
                }
                fg_excluded   = is_name_in_exclude_list(cached_proc, cfg.exclude_processes);
                fg_fullscreen = (effective_mode != KG_MODE_MANUAL && cfg.pause_on_fullscreen)
                                ? is_foreground_fullscreen(fg, pid, self_pid) : 0;
            } else {
                cached_fg      = NULL;
                cached_pid     = 0;
                cached_proc[0] = L'\0';
                fg_excluded    = 0;
                fg_fullscreen  = 0;
            }
        }

        if (use_adv && cfg.cpu_alert_enabled && g_pfn_gst) {
            if ((DWORD)(now_tick - last_cpu_tick) >= 1000UL) {
                FILETIME ft_idle, ft_kern, ft_user;
                last_cpu_tick = now_tick;
                if (g_pfn_gst(&ft_idle, &ft_kern, &ft_user)) {
                    ULONGLONG cur_idle = ft_to_u64(&ft_idle);
                    ULONGLONG cur_kern = ft_to_u64(&ft_kern);
                    ULONGLONG cur_user = ft_to_u64(&ft_user);

                    if (cpu_has_prev) {
                        ULONGLONG d_idle = cur_idle - prev_cpu_idle;
                        ULONGLONG d_kern = cur_kern - prev_cpu_kern;
                        ULONGLONG d_user = cur_user - prev_cpu_user;
                        ULONGLONG total  = d_kern + d_user;
                        int pct = 0;

                        if (total > 0ULL && total >= d_idle) {
                            pct = (int)(((total - d_idle) * 100ULL) / total);
                        }
                        if (pct >= cfg.cpu_threshold_pct) {
                            ++cpu_high_sec;
                        } else {
                            cpu_high_sec = 0;
                        }

                        if (cpu_high_sec >= cfg.cpu_hold_sec &&
                            (LONG)(now_tick - cpu_cooldown_until) >= 0 &&
                            !fg_excluded && flash_steps_left == 0) {
                            begin_flash_sequence(
                                &flash_steps_left, &flash_next_led,
                                &flash_next_tick, &flash_step_ms,
                                now_tick, 220UL
                            );
                            cpu_high_sec       = 0;
                            cpu_cooldown_until = now_tick + 30000UL;
                        }
                    }

                    prev_cpu_idle = cur_idle;
                    prev_cpu_kern = cur_kern;
                    prev_cpu_user = cur_user;
                    cpu_has_prev  = 1;
                }
            }
        } else {
            cpu_has_prev = 0;
            cpu_high_sec = 0;
        }

        if (hw_test_req && flash_steps_left == 0) {
            begin_flash_sequence(
                &flash_steps_left, &flash_next_led,
                &flash_next_tick, &flash_step_ms,
                now_tick, 280UL
            );
        } else if (timer_finished && !fg_excluded && flash_steps_left == 0) {
            begin_flash_sequence(
                &flash_steps_left, &flash_next_led,
                &flash_next_tick, &flash_step_ms,
                now_tick, 250UL
            );
        }

        if (flash_steps_left > 0) {
            sleep_ms = 25;
            if ((LONG)(now_tick - flash_next_tick) >= 0) {
                led_changed = led_set(flash_next_led);
                flash_next_led = flash_next_led ? 0 : 1;
                --flash_steps_left;
                flash_next_tick = now_tick + flash_step_ms;
            }
        } else if (effective_mode == KG_MODE_MANUAL) {
            next_status = MON_STATUS_ACTIVE;
            sleep_ms    = 50;
        } else if (fg_excluded) {
            next_status = MON_STATUS_PAUSED_APP;
            sleep_ms    = 50;
        } else if (!is_within_schedule(&cfg)) {
            next_status = MON_STATUS_PAUSED_SCH;
            led_changed = led_set(0);
            sleep_ms    = 50;
        } else if (fg_fullscreen) {
            next_status = MON_STATUS_PAUSED_FS;
            led_changed = led_set(0);
            sleep_ms    = 50;
        } else {
            next_status = MON_STATUS_ACTIVE;
            sleep_ms    = fast_mode ? 15 : 50;

            switch (effective_mode) {
                case KG_MODE_SMART: {
                    DWORD timeout_ms = (DWORD)cfg.idle_timeout_sec * 1000UL;
                    if (!is_idle && (DWORD)(now_tick - last_activity_tick) >= timeout_ms) {
                        is_idle = 1;
                    }
                    led_changed = led_set(is_idle ? 0 : 1);
                    break;
                }

                case KG_MODE_AUDIO: {
                    float peak = 0.0f;

                    if (!audio_active) {
                        audio_active = audio_init();
                    }
                    if (audio_active && audio_get_peak(&peak)) {
                        float sum = 0.0f;
                        float avg;
                        float gate = (float)cfg.audio_noise_gate / 100.0f;
                        float sens = (float)cfg.audio_sensitivity / 100.0f;
                        int i;
                        int target;

                        audio_hist[audio_hist_idx] = peak;
                        audio_hist_idx = (audio_hist_idx + 1) % AUDIO_HIST_LEN;
                        if (audio_hist_cnt < AUDIO_HIST_LEN) {
                            ++audio_hist_cnt;
                        }
                        for (i = 0; i < audio_hist_cnt; ++i) {
                            sum += audio_hist[i];
                        }
                        avg = (audio_hist_cnt > 0) ? (sum / (float)audio_hist_cnt) : 0.0f;

                        if (peak > gate && (peak > avg * sens || peak > 0.85f)) {
                            audio_hold_until = now_tick + (DWORD)cfg.audio_hold_ms;
                        }

                        target = ((LONG)(audio_hold_until - now_tick) > 0) ? 1 : 0;
                        led_changed = led_set(target);
                    } else {
                        led_changed = led_set(0);
                    }
                    break;
                }

                case KG_MODE_TYPING: {
                    int pulsing;
                    int target;

                    if (kb_edge_hit) {
                        typing_pulse_until = now_tick + (DWORD)cfg.typing_pulse_ms;
                    }
                    pulsing = ((LONG)(typing_pulse_until - now_tick) > 0) ? 1 : 0;
                    target  = cfg.typing_inverted ? (pulsing ? 0 : 1) : pulsing;
                    led_changed = led_set(target);
                    break;
                }

                case KG_MODE_PATTERN: {
                    DWORD period_ms = (DWORD)(10000 / cfg.pattern_freq_tenths);
                    DWORD on_ms;
                    DWORD phase;

                    if (period_ms < 20UL) {
                        period_ms = 20UL;
                    }
                    on_ms = (period_ms * (DWORD)cfg.pattern_duty_pct) / 100UL;
                    if (on_ms < 10UL) {
                        on_ms = 10UL;
                    }
                    phase = (DWORD)(now_tick - pattern_epoch) % period_ms;
                    led_changed = led_set((phase < on_ms) ? 1 : 0);
                    break;
                }

                default:
                    break;
            }
        }

        if (led_changed) {
            ui_dirty = 1;
        }

        if (next_status != prev_status) {
            prev_status = next_status;
            EnterCriticalSection(&g_mon_cs);
            g_status = next_status;
            LeaveCriticalSection(&g_mon_cs);
            ui_dirty     = 0;
            last_ui_post = now_tick;
            if (g_notify_hwnd) {
                PostMessageW(g_notify_hwnd, WM_APP_MONITOR_SYNC, 0, 0);
            }
        } else if (force_ui_post && g_notify_hwnd) {
            ui_dirty     = 0;
            last_ui_post = now_tick;
            PostMessageW(g_notify_hwnd, WM_APP_MONITOR_SYNC, 0, 0);
        } else if (ui_dirty && g_notify_hwnd) {
            if (!fast_mode || (DWORD)(now_tick - last_ui_post) >= 120UL) {
                ui_dirty     = 0;
                last_ui_post = now_tick;
                PostMessageW(g_notify_hwnd, WM_APP_MONITOR_SYNC, 0, 0);
            }
        }
    }

    if (audio_active) {
        audio_shutdown();
    }

    return 0;
}

int monitor_start(HWND notify_hwnd, const AppConfig *initial_cfg) {
    if (g_initialized) {
        return 1;
    }

    InitializeCriticalSection(&g_mon_cs);
    init_proc_apis();

    g_notify_hwnd   = notify_hwnd;
    g_mon_cfg       = *initial_cfg;
    g_status        = MON_STATUS_ACTIVE;
    g_reset_act     = 1;
    g_kb_act_seq    = 0;
    g_kb_edge_seq   = 0;
    g_timer_running = 0;
    g_timer_end     = 0;
    g_timer_rem_sec = 0;
    g_hw_test_req   = 0;

    g_stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!g_stop_event) {
        free_proc_apis();
        DeleteCriticalSection(&g_mon_cs);
        return 0;
    }

    g_thread = CreateThread(NULL, 0, monitor_thread_proc, NULL, 0, NULL);
    if (!g_thread) {
        CloseHandle(g_stop_event);
        g_stop_event = NULL;
        free_proc_apis();
        DeleteCriticalSection(&g_mon_cs);
        return 0;
    }

    g_initialized = 1;
    return 1;
}

void monitor_stop(void) {
    if (!g_initialized) {
        return;
    }

    g_initialized = 0;
    if (g_stop_event) {
        SetEvent(g_stop_event);
    }
    if (g_thread) {
        WaitForSingleObject(g_thread, 2000);
        CloseHandle(g_thread);
        g_thread = NULL;
    }
    if (g_stop_event) {
        CloseHandle(g_stop_event);
        g_stop_event = NULL;
    }
    free_proc_apis();
    DeleteCriticalSection(&g_mon_cs);
}

void monitor_update_config(const AppConfig *cfg) {
    if (!g_initialized) {
        return;
    }

    EnterCriticalSection(&g_mon_cs);
    g_mon_cfg = *cfg;
    LeaveCriticalSection(&g_mon_cs);
}

void monitor_reset_activity(void) {
    if (!g_initialized) {
        return;
    }

    EnterCriticalSection(&g_mon_cs);
    g_reset_act = 1;
    LeaveCriticalSection(&g_mon_cs);
}

MonitorStatus monitor_get_status(void) {
    MonitorStatus st;

    if (!g_initialized) {
        return MON_STATUS_ACTIVE;
    }

    EnterCriticalSection(&g_mon_cs);
    st = g_status;
    LeaveCriticalSection(&g_mon_cs);
    return st;
}

void monitor_notify_key_event(int is_new_press) {
    if (!g_initialized) {
        return;
    }

    EnterCriticalSection(&g_mon_cs);
    ++g_kb_act_seq;
    if (is_new_press) {
        ++g_kb_edge_seq;
    }
    LeaveCriticalSection(&g_mon_cs);
}

void monitor_timer_start(int minutes) {
    if (!g_initialized) {
        return;
    }
    if (minutes < 1) {
        minutes = 1;
    }
    if (minutes > 120) {
        minutes = 120;
    }

    EnterCriticalSection(&g_mon_cs);
    g_timer_running = 1;
    g_timer_rem_sec = minutes * 60;
    g_timer_end     = GetTickCount() + (DWORD)minutes * 60000UL;
    LeaveCriticalSection(&g_mon_cs);

    if (g_notify_hwnd) {
        PostMessageW(g_notify_hwnd, WM_APP_MONITOR_SYNC, 0, 0);
    }
}

void monitor_timer_stop(void) {
    if (!g_initialized) {
        return;
    }

    EnterCriticalSection(&g_mon_cs);
    g_timer_running = 0;
    g_timer_rem_sec = 0;
    LeaveCriticalSection(&g_mon_cs);

    if (g_notify_hwnd) {
        PostMessageW(g_notify_hwnd, WM_APP_MONITOR_SYNC, 0, 0);
    }
}

int monitor_timer_get_remaining(int *out_running) {
    int rem = 0;
    int run = 0;

    if (g_initialized) {
        EnterCriticalSection(&g_mon_cs);
        run = g_timer_running;
        rem = g_timer_rem_sec;
        LeaveCriticalSection(&g_mon_cs);
    }

    if (out_running) {
        *out_running = run;
    }
    return rem;
}

void monitor_trigger_hw_test(void) {
    if (!g_initialized) {
        return;
    }

    EnterCriticalSection(&g_mon_cs);
    g_hw_test_req = 1;
    LeaveCriticalSection(&g_mon_cs);
}