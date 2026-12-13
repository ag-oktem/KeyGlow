#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <string.h>
#include <wchar.h>
#include "../res/resource.h"
#include "led.h"
#include "config.h"
#include "lang.h"
#include "monitor.h"
#include "audio.h"

#ifndef RIDEV_REMOVE
#define RIDEV_REMOVE     0x00000001
#endif
#ifndef RIDEV_INPUTSINK
#define RIDEV_INPUTSINK  0x00000100
#endif
#ifndef RIM_TYPEKEYBOARD
#define RIM_TYPEKEYBOARD 1
#endif
#ifndef RI_KEY_BREAK
#define RI_KEY_BREAK     0x0001
#endif
#ifndef RID_INPUT
#define RID_INPUT        0x10000003
#endif

#define APP_CLASS_NAME       L"KeyGlowMainWindow"
#define TAB_PAGE_CLASS_NAME  L"KeyGlowTabPage"
#define APP_MUTEX_NAME       L"Local\\KeyGlow_SingleInstance_v1"

#define CLIENT_WIDTH         380
#define CLIENT_HEIGHT_SIMPLE 300
#define CLIENT_HEIGHT_ADV    540

#define WM_APP_TRAY          (WM_APP + 1)
#define TRAY_ICON_ID         1

#define IDC_LBL_STATUS       1001
#define IDC_BTN_LANG         1002
#define IDC_BTN_ABOUT        1003
#define IDC_BTN_TOGGLE       1004
#define IDC_BTN_SYNC         1005
#define IDC_BTN_ADV          1006

#define IDC_GRP_MODE         1010
#define IDC_CMB_MODE         1011
#define IDC_LBL_MON_STATUS   1012

#define IDC_GRP_SIMPLE       1020
#define IDC_LBL_IDLE         1021
#define IDC_CMB_IDLE         1022
#define IDC_CHK_SCHEDULE     1023
#define IDC_EDT_SCH_START    1024
#define IDC_LBL_SCH_DASH     1025
#define IDC_EDT_SCH_END      1026

#define IDC_GRP_SYSTEM       1030
#define IDC_CHK_STARTUP      1031
#define IDC_CHK_TRAY         1032

#define IDC_TAB_ADV          1040

#define IDC_LBL_EXCLUDE      1050
#define IDC_EDT_EXCLUDE      1051
#define IDC_CHK_FULLSCREEN   1052
#define IDC_CHK_WAKE_MOUSE   1053

#define IDC_LBL_AUDIO_XP     1060
#define IDC_LBL_AUDIO_SENS   1061
#define IDC_SLD_AUDIO_SENS   1062
#define IDC_VAL_AUDIO_SENS   1063
#define IDC_LBL_AUDIO_GATE   1064
#define IDC_SLD_AUDIO_GATE   1065
#define IDC_VAL_AUDIO_GATE   1066
#define IDC_LBL_AUDIO_HOLD   1067
#define IDC_SLD_AUDIO_HOLD   1068
#define IDC_VAL_AUDIO_HOLD   1069
#define IDC_CHK_TYPING_INV   1070
#define IDC_LBL_TYPING_PULSE 1071
#define IDC_SLD_TYPING_PULSE 1072
#define IDC_VAL_TYPING_PULSE 1073
#define IDC_LBL_PAT_FREQ     1074
#define IDC_SLD_PAT_FREQ     1075
#define IDC_VAL_PAT_FREQ     1076
#define IDC_LBL_PAT_DUTY     1077
#define IDC_SLD_PAT_DUTY     1078
#define IDC_VAL_PAT_DUTY     1079

#define IDC_CHK_CPU_ALERT    1080
#define IDC_LBL_CPU_THRESH   1081
#define IDC_SLD_CPU_THRESH   1082
#define IDC_VAL_CPU_THRESH   1083
#define IDC_LBL_CPU_HOLD     1084
#define IDC_SLD_CPU_HOLD     1085
#define IDC_VAL_CPU_HOLD     1086
#define IDC_LBL_TIMER        1087
#define IDC_SLD_TIMER        1088
#define IDC_VAL_TIMER        1089
#define IDC_BTN_TIMER_TOGGLE 1090
#define IDC_LBL_TIMER_REM    1091
#define IDC_BTN_HW_TEST      1092
#define IDC_BTN_RESET        1093

#define IDM_TRAY_SHOW        2001
#define IDM_TRAY_TOGGLE      2002
#define IDM_TRAY_EXIT        2003
#define IDM_TRAY_MODE_BASE   2010

typedef HRESULT (WINAPI *PFN_ETDT)(HWND, DWORD);

static const int g_idle_presets[] = { 15, 30, 60, 120, 180, 300, 600 };
#define IDLE_PRESET_COUNT ((int)(sizeof(g_idle_presets) / sizeof(g_idle_presets[0])))

static UINT          g_msg_show        = 0;
static UINT          g_msg_taskbar     = 0;
static HFONT         g_ui_font         = NULL;
static HFONT         g_ui_font_bold    = NULL;
static HICON         g_ico_on_l        = NULL;
static HICON         g_ico_on_s        = NULL;
static HICON         g_ico_off_l       = NULL;
static HICON         g_ico_off_s       = NULL;
static HMODULE       g_uxtheme_mod     = NULL;
static PFN_ETDT      g_pfn_etdt        = NULL;
static int           g_tray_added      = 0;
static int           g_force_exit      = 0;
static int           g_updating_ui     = 0;
static int           g_audio_supported = 0;
static int           g_raw_input_on    = 0;
static unsigned char g_raw_key_down[256];
static AppConfig     g_cfg;

static HWND g_lbl_status       = NULL;
static HWND g_btn_lang         = NULL;
static HWND g_btn_about        = NULL;
static HWND g_btn_toggle       = NULL;
static HWND g_btn_sync         = NULL;
static HWND g_btn_adv          = NULL;

static HWND g_grp_mode         = NULL;
static HWND g_cmb_mode         = NULL;
static HWND g_lbl_mon_status   = NULL;

static HWND g_grp_simple       = NULL;
static HWND g_lbl_idle         = NULL;
static HWND g_cmb_idle         = NULL;
static HWND g_chk_schedule     = NULL;
static HWND g_edt_sch_start    = NULL;
static HWND g_lbl_sch_dash     = NULL;
static HWND g_edt_sch_end      = NULL;

static HWND g_grp_system       = NULL;
static HWND g_chk_startup      = NULL;
static HWND g_chk_tray         = NULL;

static HWND g_tab_adv          = NULL;
static HWND g_tab_pages[3]     = { NULL, NULL, NULL };

static HWND g_lbl_exclude      = NULL;
static HWND g_edt_exclude      = NULL;
static HWND g_chk_fullscreen   = NULL;
static HWND g_chk_wake_mouse   = NULL;

static HWND g_lbl_audio_xp     = NULL;
static HWND g_lbl_audio_sens   = NULL;
static HWND g_sld_audio_sens   = NULL;
static HWND g_val_audio_sens   = NULL;
static HWND g_lbl_audio_gate   = NULL;
static HWND g_sld_audio_gate   = NULL;
static HWND g_val_audio_gate   = NULL;
static HWND g_lbl_audio_hold   = NULL;
static HWND g_sld_audio_hold   = NULL;
static HWND g_val_audio_hold   = NULL;
static HWND g_chk_typing_inv   = NULL;
static HWND g_lbl_typing_pulse = NULL;
static HWND g_sld_typing_pulse = NULL;
static HWND g_val_typing_pulse = NULL;
static HWND g_lbl_pat_freq     = NULL;
static HWND g_sld_pat_freq     = NULL;
static HWND g_val_pat_freq     = NULL;
static HWND g_lbl_pat_duty     = NULL;
static HWND g_sld_pat_duty     = NULL;
static HWND g_val_pat_duty     = NULL;

static HWND g_chk_cpu_alert    = NULL;
static HWND g_lbl_cpu_thresh   = NULL;
static HWND g_sld_cpu_thresh   = NULL;
static HWND g_val_cpu_thresh   = NULL;
static HWND g_lbl_cpu_hold     = NULL;
static HWND g_sld_cpu_hold     = NULL;
static HWND g_val_cpu_hold     = NULL;
static HWND g_lbl_timer        = NULL;
static HWND g_sld_timer        = NULL;
static HWND g_val_timer        = NULL;
static HWND g_btn_timer_toggle = NULL;
static HWND g_lbl_timer_rem    = NULL;
static HWND g_btn_hw_test      = NULL;
static HWND g_btn_reset        = NULL;

static LRESULT CALLBACK tab_page_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND:
        case WM_HSCROLL:
        case WM_NOTIFY:
            return SendMessageW(GetParent(hwnd), msg, wParam, lParam);
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

static void set_raw_input_enabled(HWND hwnd, int enable) {
    RAWINPUTDEVICE rid;

    enable = enable ? 1 : 0;
    if (enable == g_raw_input_on) {
        return;
    }

    ZeroMemory(&rid, sizeof(rid));
    rid.usUsagePage = 0x01;
    rid.usUsage     = 0x06;
    if (enable) {
        rid.dwFlags    = RIDEV_INPUTSINK;
        rid.hwndTarget = hwnd;
    } else {
        rid.dwFlags    = RIDEV_REMOVE;
        rid.hwndTarget = NULL;
    }

    if (RegisterRawInputDevices(&rid, 1, sizeof(rid))) {
        g_raw_input_on = enable;
        ZeroMemory(g_raw_key_down, sizeof(g_raw_key_down));
    }
}

static void sync_raw_input_registration(HWND hwnd) {
    int need = 0;

    if (g_cfg.advanced_view) {
        if (g_cfg.mode == KG_MODE_TYPING) {
            need = 1;
        } else if (g_cfg.mode == KG_MODE_SMART && !g_cfg.wake_on_mouse) {
            need = 1;
        }
    }
    set_raw_input_enabled(hwnd, need);
}

static void handle_raw_input(LPARAM lParam) {
    RAWINPUT raw;
    UINT size = sizeof(raw);
    USHORT vkey;
    USHORT flags;

    if (GetRawInputData((HRAWINPUT)lParam, RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) == (UINT)-1) {
        return;
    }
    if (raw.header.dwType != RIM_TYPEKEYBOARD) {
        return;
    }

    vkey  = raw.data.keyboard.VKey;
    flags = raw.data.keyboard.Flags;
    if (vkey == VK_SCROLL || vkey == 0 || vkey >= 255) {
        return;
    }

    if (flags & RI_KEY_BREAK) {
        g_raw_key_down[vkey] = 0;
    } else {
        int is_new_press = (g_raw_key_down[vkey] == 0) ? 1 : 0;
        g_raw_key_down[vkey] = 1;
        monitor_notify_key_event(is_new_press);
    }
}

static void init_uxtheme(void) {
    FARPROC fp;

    g_pfn_etdt = NULL;
    g_uxtheme_mod = LoadLibraryW(L"uxtheme.dll");
    if (g_uxtheme_mod) {
        fp = GetProcAddress(g_uxtheme_mod, "EnableThemeDialogTexture");
        if (fp) {
            memcpy(&g_pfn_etdt, &fp, sizeof(g_pfn_etdt));
        }
    }
}

static void free_uxtheme(void) {
    g_pfn_etdt = NULL;
    if (g_uxtheme_mod) {
        FreeLibrary(g_uxtheme_mod);
        g_uxtheme_mod = NULL;
    }
}

static void create_ui_fonts(void) {
    NONCLIENTMETRICSW ncm;
    ZeroMemory(&ncm, sizeof(ncm));
    ncm.cbSize = sizeof(ncm);

    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) {
        g_ui_font = CreateFontIndirectW(&ncm.lfMessageFont);
        ncm.lfMessageFont.lfWeight = FW_BOLD;
        g_ui_font_bold = CreateFontIndirectW(&ncm.lfMessageFont);
    }
    if (!g_ui_font) {
        g_ui_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    }
    if (!g_ui_font_bold) {
        g_ui_font_bold = g_ui_font;
    }
}

static void destroy_ui_fonts(void) {
    HFONT def_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    if (g_ui_font_bold && g_ui_font_bold != g_ui_font && g_ui_font_bold != def_font) {
        DeleteObject(g_ui_font_bold);
    }
    if (g_ui_font && g_ui_font != def_font) {
        DeleteObject(g_ui_font);
    }
    g_ui_font      = NULL;
    g_ui_font_bold = NULL;
}

static void set_ctrl_font(HWND ctrl, HFONT font) {
    if (ctrl && font) {
        SendMessageW(ctrl, WM_SETFONT, (WPARAM)font, TRUE);
    }
}

static void tray_add(HWND hwnd) {
    NOTIFYICONDATAW nid;
    int on = led_get_state();

    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize           = sizeof(nid);
    nid.hWnd             = hwnd;
    nid.uID              = TRAY_ICON_ID;
    nid.uFlags           = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY;
    nid.hIcon            = on ? g_ico_on_s : g_ico_off_s;
    lstrcpynW(nid.szTip, lang_str(on ? STR_TRAY_TIP_ON : STR_TRAY_TIP_OFF), 128);

    if (Shell_NotifyIconW(NIM_ADD, &nid)) {
        g_tray_added = 1;
    }
}

static void tray_update(HWND hwnd) {
    NOTIFYICONDATAW nid;
    int on;

    if (!g_tray_added) {
        return;
    }

    on = led_get_state();
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd   = hwnd;
    nid.uID    = TRAY_ICON_ID;
    nid.uFlags = NIF_ICON | NIF_TIP;
    nid.hIcon  = on ? g_ico_on_s : g_ico_off_s;
    lstrcpynW(nid.szTip, lang_str(on ? STR_TRAY_TIP_ON : STR_TRAY_TIP_OFF), 128);

    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

static void tray_remove(HWND hwnd) {
    NOTIFYICONDATAW nid;

    if (!g_tray_added) {
        return;
    }

    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd   = hwnd;
    nid.uID    = TRAY_ICON_ID;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    g_tray_added = 0;
}

static void show_main_window(HWND hwnd) {
    if (IsIconic(hwnd)) {
        ShowWindow(hwnd, SW_RESTORE);
    } else {
        ShowWindow(hwnd, SW_SHOW);
    }
    SetForegroundWindow(hwnd);
}

static LangStrId status_to_str(MonitorStatus st) {
    switch (st) {
        case MON_STATUS_PAUSED_APP: return STR_STATUS_PAUSED_APP;
        case MON_STATUS_PAUSED_FS:  return STR_STATUS_PAUSED_FS;
        case MON_STATUS_PAUSED_SCH: return STR_STATUS_PAUSED_SCH;
        default:                    return STR_STATUS_ACTIVE;
    }
}

static void sync_timer_ui(void) {
    int running = 0;
    int rem_sec;
    WCHAR buf[16];

    if (!g_btn_timer_toggle || !g_lbl_timer_rem || !g_sld_timer) {
        return;
    }

    rem_sec = monitor_timer_get_remaining(&running);
    if (running) {
        wsprintfW(buf, L"%02d:%02d", rem_sec / 60, rem_sec % 60);
    } else {
        wsprintfW(buf, L"%02d:00", g_cfg.timer_minutes);
    }

    SetWindowTextW(g_btn_timer_toggle, lang_str(running ? STR_BTN_TIMER_STOP : STR_BTN_TIMER_START));
    SetWindowTextW(g_lbl_timer_rem, buf);
    EnableWindow(g_sld_timer, running ? FALSE : TRUE);
}

static void sync_visual_state(HWND hwnd) {
    int on = led_get_state();
    MonitorStatus st = monitor_get_status();

    SendMessageW(hwnd, WM_SETICON, ICON_BIG,   (LPARAM)(on ? g_ico_on_l : g_ico_off_l));
    SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)(on ? g_ico_on_s : g_ico_off_s));

    if (g_lbl_status) {
        SetWindowTextW(g_lbl_status, lang_str(on ? STR_LED_ON : STR_LED_OFF));
    }
    if (g_lbl_mon_status) {
        SetWindowTextW(g_lbl_mon_status, lang_str(status_to_str(st)));
    }
    sync_timer_ui();
    tray_update(hwnd);
}

static void update_effect_value_labels(void) {
    WCHAR buf[24];

    wsprintfW(buf, L"%d.%02dx", g_cfg.audio_sensitivity / 100, g_cfg.audio_sensitivity % 100);
    SetWindowTextW(g_val_audio_sens, buf);

    wsprintfW(buf, L"%d%%", g_cfg.audio_noise_gate);
    SetWindowTextW(g_val_audio_gate, buf);

    wsprintfW(buf, L"%d ms", g_cfg.audio_hold_ms);
    SetWindowTextW(g_val_audio_hold, buf);

    wsprintfW(buf, L"%d ms", g_cfg.typing_pulse_ms);
    SetWindowTextW(g_val_typing_pulse, buf);

    wsprintfW(buf, L"%d.%d Hz", g_cfg.pattern_freq_tenths / 10, g_cfg.pattern_freq_tenths % 10);
    SetWindowTextW(g_val_pat_freq, buf);

    wsprintfW(buf, L"%d%%", g_cfg.pattern_duty_pct);
    SetWindowTextW(g_val_pat_duty, buf);
}

static void update_system_value_labels(void) {
    WCHAR buf[24];

    wsprintfW(buf, L"%d%%", g_cfg.cpu_threshold_pct);
    SetWindowTextW(g_val_cpu_thresh, buf);

    wsprintfW(buf, L"%d %s", g_cfg.cpu_hold_sec, lang_str(STR_UNIT_SEC));
    SetWindowTextW(g_val_cpu_hold, buf);

    wsprintfW(buf, L"%d %s", g_cfg.timer_minutes, lang_str(STR_UNIT_MIN));
    SetWindowTextW(g_val_timer, buf);
}

static void sync_effect_controls(void) {
    g_updating_ui = 1;
    SendMessageW(g_sld_audio_sens,   TBM_SETPOS, TRUE, (LPARAM)g_cfg.audio_sensitivity);
    SendMessageW(g_sld_audio_gate,   TBM_SETPOS, TRUE, (LPARAM)g_cfg.audio_noise_gate);
    SendMessageW(g_sld_audio_hold,   TBM_SETPOS, TRUE, (LPARAM)g_cfg.audio_hold_ms);
    SendMessageW(g_chk_typing_inv,   BM_SETCHECK, g_cfg.typing_inverted ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_sld_typing_pulse, TBM_SETPOS, TRUE, (LPARAM)g_cfg.typing_pulse_ms);
    SendMessageW(g_sld_pat_freq,     TBM_SETPOS, TRUE, (LPARAM)g_cfg.pattern_freq_tenths);
    SendMessageW(g_sld_pat_duty,     TBM_SETPOS, TRUE, (LPARAM)g_cfg.pattern_duty_pct);
    g_updating_ui = 0;

    update_effect_value_labels();
}

static void sync_system_controls(void) {
    BOOL cpu_en = g_cfg.cpu_alert_enabled ? TRUE : FALSE;

    g_updating_ui = 1;
    SendMessageW(g_chk_cpu_alert,  BM_SETCHECK, cpu_en ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_sld_cpu_thresh, TBM_SETPOS, TRUE, (LPARAM)g_cfg.cpu_threshold_pct);
    SendMessageW(g_sld_cpu_hold,   TBM_SETPOS, TRUE, (LPARAM)g_cfg.cpu_hold_sec);
    SendMessageW(g_sld_timer,      TBM_SETPOS, TRUE, (LPARAM)g_cfg.timer_minutes);
    EnableWindow(g_sld_cpu_thresh, cpu_en);
    EnableWindow(g_sld_cpu_hold,   cpu_en);
    g_updating_ui = 0;

    update_system_value_labels();
    sync_timer_ui();
}

static int find_idle_preset_index(int sec) {
    int best_idx = 0;
    int best_diff = 100000;
    int i;

    for (i = 0; i < IDLE_PRESET_COUNT; ++i) {
        int diff = g_idle_presets[i] - sec;
        if (diff < 0) {
            diff = -diff;
        }
        if (diff < best_diff) {
            best_diff = diff;
            best_idx  = i;
        }
    }
    return best_idx;
}

static void populate_mode_combo(void) {
    if (!g_cfg.advanced_view && g_cfg.mode > KG_MODE_SMART) {
        g_cfg.mode = KG_MODE_SMART;
    }

    g_updating_ui = 1;
    SendMessageW(g_cmb_mode, CB_RESETCONTENT, 0, 0);
    SendMessageW(g_cmb_mode, CB_ADDSTRING, 0, (LPARAM)lang_str(STR_MODE_MANUAL));
    SendMessageW(g_cmb_mode, CB_ADDSTRING, 0, (LPARAM)lang_str(STR_MODE_SMART));
    if (g_cfg.advanced_view) {
        SendMessageW(g_cmb_mode, CB_ADDSTRING, 0, (LPARAM)lang_str(STR_MODE_AUDIO));
        SendMessageW(g_cmb_mode, CB_ADDSTRING, 0, (LPARAM)lang_str(STR_MODE_TYPING));
        SendMessageW(g_cmb_mode, CB_ADDSTRING, 0, (LPARAM)lang_str(STR_MODE_PATTERN));
    }
    SendMessageW(g_cmb_mode, CB_SETCURSEL, (WPARAM)g_cfg.mode, 0);
    g_updating_ui = 0;
}

static void populate_idle_combo(void) {
    int i;
    WCHAR item[32];

    g_updating_ui = 1;
    SendMessageW(g_cmb_idle, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < IDLE_PRESET_COUNT; ++i) {
        int s = g_idle_presets[i];
        if (s < 60) {
            wsprintfW(item, L"%d %s", s, lang_str(STR_UNIT_SEC));
        } else {
            wsprintfW(item, L"%d %s", s / 60, lang_str(STR_UNIT_MIN));
        }
        SendMessageW(g_cmb_idle, CB_ADDSTRING, 0, (LPARAM)item);
    }
    SendMessageW(g_cmb_idle, CB_SETCURSEL, (WPARAM)find_idle_preset_index(g_cfg.idle_timeout_sec), 0);
    g_updating_ui = 0;
}

static void update_visible_tab_page(void) {
    int sel;
    int i;

    if (!g_tab_adv) {
        return;
    }

    sel = (int)SendMessageW(g_tab_adv, TCM_GETCURSEL, 0, 0);
    if (sel < 0 || sel > 2) {
        sel = 0;
    }

    for (i = 0; i < 3; ++i) {
        if (g_tab_pages[i]) {
            ShowWindow(g_tab_pages[i], (g_cfg.advanced_view && i == sel) ? SW_SHOW : SW_HIDE);
        }
    }
}

static void update_tab_titles(void) {
    TCITEMW tie;

    if (!g_tab_adv) {
        return;
    }

    ZeroMemory(&tie, sizeof(tie));
    tie.mask = TCIF_TEXT;

    tie.pszText = (LPWSTR)lang_str(STR_TAB_PROTECT);
    SendMessageW(g_tab_adv, TCM_SETITEMW, 0, (LPARAM)&tie);

    tie.pszText = (LPWSTR)lang_str(STR_TAB_EFFECTS);
    SendMessageW(g_tab_adv, TCM_SETITEMW, 1, (LPARAM)&tie);

    tie.pszText = (LPWSTR)lang_str(STR_TAB_SYSTEM);
    SendMessageW(g_tab_adv, TCM_SETITEMW, 2, (LPARAM)&tie);
}

static void apply_window_height(HWND hwnd, int recenter_if_clipped) {
    DWORD style = (DWORD)GetWindowLongW(hwnd, GWL_STYLE);
    RECT rc_client;
    RECT rc_win;
    RECT work;
    int win_w;
    int win_h;
    int pos_x;
    int pos_y;

    rc_client.left   = 0;
    rc_client.top    = 0;
    rc_client.right  = CLIENT_WIDTH;
    rc_client.bottom = g_cfg.advanced_view ? CLIENT_HEIGHT_ADV : CLIENT_HEIGHT_SIMPLE;
    AdjustWindowRectEx(&rc_client, style, FALSE, 0);

    win_w = rc_client.right - rc_client.left;
    win_h = rc_client.bottom - rc_client.top;

    GetWindowRect(hwnd, &rc_win);
    pos_x = rc_win.left;
    pos_y = rc_win.top;

    if (recenter_if_clipped) {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        if (pos_y + win_h > work.bottom) {
            pos_y = work.bottom - win_h;
            if (pos_y < work.top) {
                pos_y = work.top;
            }
        }
    }

    ShowWindow(g_tab_adv, g_cfg.advanced_view ? SW_SHOW : SW_HIDE);
    update_visible_tab_page();

    SetWindowPos(hwnd, NULL, pos_x, pos_y, win_w, win_h, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowTextW(g_btn_adv, lang_str(g_cfg.advanced_view ? STR_BTN_ADV_HIDE : STR_BTN_ADV_SHOW));
}

static void sync_schedule_inputs(void) {
    WCHAR t_start[16];
    WCHAR t_end[16];
    BOOL en = g_cfg.schedule_enabled ? TRUE : FALSE;

    config_format_time_min(g_cfg.schedule_start_min, t_start, 16);
    config_format_time_min(g_cfg.schedule_end_min,   t_end,   16);

    g_updating_ui = 1;
    SetWindowTextW(g_edt_sch_start, t_start);
    SetWindowTextW(g_edt_sch_end,   t_end);
    EnableWindow(g_edt_sch_start, en);
    EnableWindow(g_edt_sch_end,   en);
    g_updating_ui = 0;
}

static void sync_all_controls_from_config(void) {
    g_updating_ui = 1;
    SendMessageW(g_chk_schedule,   BM_SETCHECK, g_cfg.schedule_enabled    ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_chk_startup,    BM_SETCHECK, g_cfg.start_with_windows  ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_chk_tray,       BM_SETCHECK, g_cfg.minimize_to_tray    ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_chk_fullscreen, BM_SETCHECK, g_cfg.pause_on_fullscreen ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_chk_wake_mouse, BM_SETCHECK, g_cfg.wake_on_mouse       ? BST_CHECKED : BST_UNCHECKED, 0);
    SetWindowTextW(g_edt_exclude, g_cfg.exclude_processes);
    g_updating_ui = 0;

    sync_schedule_inputs();
    sync_effect_controls();
    sync_system_controls();
}

static void commit_schedule_inputs(void) {
    WCHAR buf[16];

    GetWindowTextW(g_edt_sch_start, buf, 16);
    g_cfg.schedule_start_min = config_parse_time_min(buf, g_cfg.schedule_start_min);

    GetWindowTextW(g_edt_sch_end, buf, 16);
    g_cfg.schedule_end_min = config_parse_time_min(buf, g_cfg.schedule_end_min);

    sync_schedule_inputs();
    config_save(&g_cfg);
    monitor_update_config(&g_cfg);
}

static void commit_exclude_input(void) {
    GetWindowTextW(g_edt_exclude, g_cfg.exclude_processes, KG_EXCLUDE_MAX);
    config_save(&g_cfg);
    monitor_update_config(&g_cfg);
}

static void commit_all_text_inputs(void) {
    commit_schedule_inputs();
    commit_exclude_input();
}

static void apply_language(HWND hwnd) {
    SetWindowTextW(hwnd, lang_str(STR_APP_TITLE));
    SetWindowTextW(g_btn_lang,         lang_str(STR_BTN_LANG));
    SetWindowTextW(g_btn_about,        lang_str(STR_BTN_ABOUT));
    SetWindowTextW(g_btn_toggle,       lang_str(STR_BTN_TOGGLE));
    SetWindowTextW(g_btn_sync,         lang_str(STR_BTN_SYNC));
    SetWindowTextW(g_btn_adv,          lang_str(g_cfg.advanced_view ? STR_BTN_ADV_HIDE : STR_BTN_ADV_SHOW));

    SetWindowTextW(g_grp_mode,         lang_str(STR_GRP_MODE));
    SetWindowTextW(g_grp_simple,       lang_str(STR_GRP_SIMPLE));
    SetWindowTextW(g_lbl_idle,         lang_str(STR_LBL_IDLE_TIMEOUT));
    SetWindowTextW(g_chk_schedule,     lang_str(STR_CHK_SCHEDULE));
    SetWindowTextW(g_grp_system,       lang_str(STR_GRP_SYSTEM));
    SetWindowTextW(g_chk_startup,      lang_str(STR_CHK_STARTUP));
    SetWindowTextW(g_chk_tray,         lang_str(STR_CHK_TRAY));

    SetWindowTextW(g_lbl_exclude,      lang_str(STR_LBL_EXCLUDE));
    SetWindowTextW(g_chk_fullscreen,   lang_str(STR_CHK_FULLSCREEN));
    SetWindowTextW(g_chk_wake_mouse,   lang_str(STR_CHK_WAKE_MOUSE));

    SetWindowTextW(g_lbl_audio_xp,     lang_str(STR_LBL_AUDIO_XP));
    SetWindowTextW(g_lbl_audio_sens,   lang_str(STR_LBL_AUDIO_SENS));
    SetWindowTextW(g_lbl_audio_gate,   lang_str(STR_LBL_AUDIO_GATE));
    SetWindowTextW(g_lbl_audio_hold,   lang_str(STR_LBL_AUDIO_HOLD));
    SetWindowTextW(g_chk_typing_inv,   lang_str(STR_CHK_TYPING_INV));
    SetWindowTextW(g_lbl_typing_pulse, lang_str(STR_LBL_TYPING_PULSE));
    SetWindowTextW(g_lbl_pat_freq,     lang_str(STR_LBL_PATTERN_FREQ));
    SetWindowTextW(g_lbl_pat_duty,     lang_str(STR_LBL_PATTERN_DUTY));

    SetWindowTextW(g_chk_cpu_alert,    lang_str(STR_CHK_CPU_ALERT));
    SetWindowTextW(g_lbl_cpu_thresh,   lang_str(STR_LBL_CPU_THRESH));
    SetWindowTextW(g_lbl_cpu_hold,     lang_str(STR_LBL_CPU_HOLD));
    SetWindowTextW(g_lbl_timer,        lang_str(STR_LBL_TIMER));
    SetWindowTextW(g_btn_hw_test,      lang_str(STR_BTN_HW_TEST));
    SetWindowTextW(g_btn_reset,        lang_str(STR_BTN_RESET));

    populate_mode_combo();
    populate_idle_combo();
    update_tab_titles();
    update_effect_value_labels();
    update_system_value_labels();
    sync_visual_state(hwnd);
}

static void set_active_mode(HWND hwnd, int mode) {
    int max_mode = g_cfg.advanced_view ? KG_MODE_PATTERN : KG_MODE_SMART;

    if (mode < KG_MODE_MANUAL || mode > max_mode) {
        return;
    }
    g_cfg.mode = mode;
    g_updating_ui = 1;
    SendMessageW(g_cmb_mode, CB_SETCURSEL, (WPARAM)g_cfg.mode, 0);
    g_updating_ui = 0;

    config_save(&g_cfg);
    sync_raw_input_registration(hwnd);
    monitor_update_config(&g_cfg);
    monitor_reset_activity();
    sync_visual_state(hwnd);
}

static void perform_manual_toggle(HWND hwnd) {
    if (g_cfg.mode != KG_MODE_MANUAL) {
        g_cfg.mode = KG_MODE_MANUAL;
        g_updating_ui = 1;
        SendMessageW(g_cmb_mode, CB_SETCURSEL, (WPARAM)KG_MODE_MANUAL, 0);
        g_updating_ui = 0;
        config_save(&g_cfg);
        sync_raw_input_registration(hwnd);
        monitor_update_config(&g_cfg);
    }
    led_toggle();
    sync_visual_state(hwnd);
}

static void show_tray_menu(HWND hwnd) {
    HMENU hMenu;
    HMENU hModes;
    POINT pt;
    int i;
    int mode_count = g_cfg.advanced_view ? 5 : 2;
    static const LangStrId mode_strs[5] = {
        STR_MODE_MANUAL,
        STR_MODE_SMART,
        STR_MODE_AUDIO,
        STR_MODE_TYPING,
        STR_MODE_PATTERN
    };

    hMenu  = CreatePopupMenu();
    hModes = CreatePopupMenu();
    if (!hMenu || !hModes) {
        if (hMenu)  DestroyMenu(hMenu);
        if (hModes) DestroyMenu(hModes);
        return;
    }

    for (i = 0; i < mode_count; ++i) {
        UINT flags = MF_STRING | ((g_cfg.mode == i) ? MF_CHECKED : 0);
        AppendMenuW(hModes, flags, (UINT_PTR)(IDM_TRAY_MODE_BASE + i), lang_str(mode_strs[i]));
    }

    AppendMenuW(hMenu, MF_STRING, IDM_TRAY_SHOW,   lang_str(STR_TRAY_SHOW));
    AppendMenuW(hMenu, MF_STRING, IDM_TRAY_TOGGLE, lang_str(STR_TRAY_TOGGLE));
    AppendMenuW(hMenu, MF_POPUP,  (UINT_PTR)hModes, lang_str(STR_TRAY_MODES));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, IDM_TRAY_EXIT,   lang_str(STR_TRAY_EXIT));

    SetMenuDefaultItem(hMenu, IDM_TRAY_SHOW, FALSE);

    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0);

    DestroyMenu(hMenu);
}

static HWND create_slider_row(
    HWND parent, HINSTANCE hInst, int y, int page_w,
    int id_lbl, int id_sld, int id_val,
    int min_v, int max_v, int page_step,
    HWND *out_lbl, HWND *out_val
) {
    int lbl_w = 132;
    int val_w = 50;
    int sld_x = 142;
    int sld_w = page_w - sld_x - val_w - 12;
    HWND sld;

    *out_lbl = CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_ENDELLIPSIS,
        8, y + 2, lbl_w, 18, parent, (HMENU)(INT_PTR)id_lbl, hInst, NULL
    );
    sld = CreateWindowExW(
        0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_NOTICKS,
        sld_x, y, sld_w, 20, parent, (HMENU)(INT_PTR)id_sld, hInst, NULL
    );
    *out_val = CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_RIGHT,
        sld_x + sld_w + 4, y + 2, val_w, 18, parent, (HMENU)(INT_PTR)id_val, hInst, NULL
    );

    SendMessageW(sld, TBM_SETRANGE, TRUE, MAKELONG(min_v, max_v));
    SendMessageW(sld, TBM_SETPAGESIZE, 0, (LPARAM)page_step);
    set_ctrl_font(*out_lbl, g_ui_font);
    set_ctrl_font(*out_val, g_ui_font);
    return sld;
}

static void create_controls(HWND hwnd, HINSTANCE hInst) {
    HWND sep;
    TCITEMW tie;
    RECT rc_tab;
    int i;
    int page_w;
    int page_h;
    int show_audio;
    int btn_w;

    g_lbl_status = CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT,
        12, 14, 252, 18, hwnd, (HMENU)(INT_PTR)IDC_LBL_STATUS, hInst, NULL
    );
    g_btn_lang = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        274, 10, 58, 24, hwnd, (HMENU)(INT_PTR)IDC_BTN_LANG, hInst, NULL
    );
    g_btn_about = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        338, 10, 30, 24, hwnd, (HMENU)(INT_PTR)IDC_BTN_ABOUT, hInst, NULL
    );
    g_btn_toggle = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        12, 40, 118, 28, hwnd, (HMENU)(INT_PTR)IDC_BTN_TOGGLE, hInst, NULL
    );
    g_btn_sync = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        136, 40, 96, 28, hwnd, (HMENU)(INT_PTR)IDC_BTN_SYNC, hInst, NULL
    );
    g_btn_adv = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        242, 40, 126, 28, hwnd, (HMENU)(INT_PTR)IDC_BTN_ADV, hInst, NULL
    );

    sep = CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ,
        12, 76, 356, 2, hwnd, NULL, hInst, NULL
    );
    (void)sep;

    g_grp_mode = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
        12, 84, 356, 56, hwnd, (HMENU)(INT_PTR)IDC_GRP_MODE, hInst, NULL
    );
    g_cmb_mode = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        24, 104, 180, 150, hwnd, (HMENU)(INT_PTR)IDC_CMB_MODE, hInst, NULL
    );
    g_lbl_mon_status = CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_ENDELLIPSIS,
        210, 108, 148, 18, hwnd, (HMENU)(INT_PTR)IDC_LBL_MON_STATUS, hInst, NULL
    );

    g_grp_simple = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
        12, 146, 356, 78, hwnd, (HMENU)(INT_PTR)IDC_GRP_SIMPLE, hInst, NULL
    );
    g_lbl_idle = CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT,
        24, 170, 146, 18, hwnd, (HMENU)(INT_PTR)IDC_LBL_IDLE, hInst, NULL
    );
    g_cmb_idle = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        176, 166, 180, 160, hwnd, (HMENU)(INT_PTR)IDC_CMB_IDLE, hInst, NULL
    );
    g_chk_schedule = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        24, 197, 146, 20, hwnd, (HMENU)(INT_PTR)IDC_CHK_SCHEDULE, hInst, NULL
    );
    g_edt_sch_start = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_CENTER | ES_AUTOHSCROLL,
        176, 195, 58, 21, hwnd, (HMENU)(INT_PTR)IDC_EDT_SCH_START, hInst, NULL
    );
    g_lbl_sch_dash = CreateWindowExW(
        0, L"STATIC", L"-", WS_CHILD | WS_VISIBLE | SS_CENTER,
        238, 198, 14, 18, hwnd, (HMENU)(INT_PTR)IDC_LBL_SCH_DASH, hInst, NULL
    );
    g_edt_sch_end = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_CENTER | ES_AUTOHSCROLL,
        256, 195, 58, 21, hwnd, (HMENU)(INT_PTR)IDC_EDT_SCH_END, hInst, NULL
    );

    g_grp_system = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
        12, 230, 356, 60, hwnd, (HMENU)(INT_PTR)IDC_GRP_SYSTEM, hInst, NULL
    );
    g_chk_startup = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        24, 248, 332, 18, hwnd, (HMENU)(INT_PTR)IDC_CHK_STARTUP, hInst, NULL
    );
    g_chk_tray = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        24, 268, 332, 18, hwnd, (HMENU)(INT_PTR)IDC_CHK_TRAY, hInst, NULL
    );

    g_tab_adv = CreateWindowExW(
        0, WC_TABCONTROLW, L"", WS_CHILD | WS_CLIPSIBLINGS | WS_TABSTOP,
        12, 298, 356, 230, hwnd, (HMENU)(INT_PTR)IDC_TAB_ADV, hInst, NULL
    );
    set_ctrl_font(g_tab_adv, g_ui_font);

    ZeroMemory(&tie, sizeof(tie));
    tie.mask    = TCIF_TEXT;
    tie.pszText = L"";
    SendMessageW(g_tab_adv, TCM_INSERTITEMW, 0, (LPARAM)&tie);
    SendMessageW(g_tab_adv, TCM_INSERTITEMW, 1, (LPARAM)&tie);
    SendMessageW(g_tab_adv, TCM_INSERTITEMW, 2, (LPARAM)&tie);

    rc_tab.left   = 12;
    rc_tab.top    = 298;
    rc_tab.right  = 12 + 356;
    rc_tab.bottom = 298 + 230;
    SendMessageW(g_tab_adv, TCM_ADJUSTRECT, FALSE, (LPARAM)&rc_tab);

    page_w = rc_tab.right - rc_tab.left;
    page_h = rc_tab.bottom - rc_tab.top;

    for (i = 0; i < 3; ++i) {
        g_tab_pages[i] = CreateWindowExW(
            WS_EX_CONTROLPARENT, TAB_PAGE_CLASS_NAME, L"",
            WS_CHILD | WS_CLIPSIBLINGS,
            rc_tab.left, rc_tab.top, page_w, page_h,
            hwnd, NULL, hInst, NULL
        );
        if (g_tab_pages[i]) {
            if (g_pfn_etdt) {
                g_pfn_etdt(g_tab_pages[i], 6);
            }
            SetWindowPos(g_tab_pages[i], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    }

    /* Sekme 0: Koruma */
    g_lbl_exclude = CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT,
        12, 14, page_w - 24, 18, g_tab_pages[0], (HMENU)(INT_PTR)IDC_LBL_EXCLUDE, hInst, NULL
    );
    g_edt_exclude = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        12, 36, page_w - 24, 22, g_tab_pages[0], (HMENU)(INT_PTR)IDC_EDT_EXCLUDE, hInst, NULL
    );
    g_chk_fullscreen = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        12, 74, page_w - 24, 20, g_tab_pages[0], (HMENU)(INT_PTR)IDC_CHK_FULLSCREEN, hInst, NULL
    );
    g_chk_wake_mouse = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        12, 102, page_w - 24, 20, g_tab_pages[0], (HMENU)(INT_PTR)IDC_CHK_WAKE_MOUSE, hInst, NULL
    );

    /* Sekme 1: Efektler */
    g_lbl_audio_xp = CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | SS_CENTER,
        8, 28, page_w - 16, 20, g_tab_pages[1], (HMENU)(INT_PTR)IDC_LBL_AUDIO_XP, hInst, NULL
    );
    g_sld_audio_sens = create_slider_row(
        g_tab_pages[1], hInst, 6, page_w,
        IDC_LBL_AUDIO_SENS, IDC_SLD_AUDIO_SENS, IDC_VAL_AUDIO_SENS,
        105, 220, 10, &g_lbl_audio_sens, &g_val_audio_sens
    );
    g_sld_audio_gate = create_slider_row(
        g_tab_pages[1], hInst, 28, page_w,
        IDC_LBL_AUDIO_GATE, IDC_SLD_AUDIO_GATE, IDC_VAL_AUDIO_GATE,
        0, 20, 2, &g_lbl_audio_gate, &g_val_audio_gate
    );
    g_sld_audio_hold = create_slider_row(
        g_tab_pages[1], hInst, 50, page_w,
        IDC_LBL_AUDIO_HOLD, IDC_SLD_AUDIO_HOLD, IDC_VAL_AUDIO_HOLD,
        80, 300, 20, &g_lbl_audio_hold, &g_val_audio_hold
    );

    show_audio = g_audio_supported ? SW_SHOW : SW_HIDE;
    ShowWindow(g_lbl_audio_xp,   g_audio_supported ? SW_HIDE : SW_SHOW);
    ShowWindow(g_lbl_audio_sens, show_audio);
    ShowWindow(g_sld_audio_sens, show_audio);
    ShowWindow(g_val_audio_sens, show_audio);
    ShowWindow(g_lbl_audio_gate, show_audio);
    ShowWindow(g_sld_audio_gate, show_audio);
    ShowWindow(g_val_audio_gate, show_audio);
    ShowWindow(g_lbl_audio_hold, show_audio);
    ShowWindow(g_sld_audio_hold, show_audio);
    ShowWindow(g_val_audio_hold, show_audio);

    CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ,
        8, 76, page_w - 16, 2, g_tab_pages[1], NULL, hInst, NULL
    );

    g_chk_typing_inv = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        8, 82, page_w - 16, 18, g_tab_pages[1], (HMENU)(INT_PTR)IDC_CHK_TYPING_INV, hInst, NULL
    );
    g_sld_typing_pulse = create_slider_row(
        g_tab_pages[1], hInst, 104, page_w,
        IDC_LBL_TYPING_PULSE, IDC_SLD_TYPING_PULSE, IDC_VAL_TYPING_PULSE,
        50, 400, 25, &g_lbl_typing_pulse, &g_val_typing_pulse
    );

    CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ,
        8, 130, page_w - 16, 2, g_tab_pages[1], NULL, hInst, NULL
    );

    g_sld_pat_freq = create_slider_row(
        g_tab_pages[1], hInst, 136, page_w,
        IDC_LBL_PAT_FREQ, IDC_SLD_PAT_FREQ, IDC_VAL_PAT_FREQ,
        5, 80, 5, &g_lbl_pat_freq, &g_val_pat_freq
    );
    g_sld_pat_duty = create_slider_row(
        g_tab_pages[1], hInst, 158, page_w,
        IDC_LBL_PAT_DUTY, IDC_SLD_PAT_DUTY, IDC_VAL_PAT_DUTY,
        10, 90, 10, &g_lbl_pat_duty, &g_val_pat_duty
    );

    /* Sekme 2: Sistem ve Test */
    g_chk_cpu_alert = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        8, 6, page_w - 16, 18, g_tab_pages[2], (HMENU)(INT_PTR)IDC_CHK_CPU_ALERT, hInst, NULL
    );
    g_sld_cpu_thresh = create_slider_row(
        g_tab_pages[2], hInst, 28, page_w,
        IDC_LBL_CPU_THRESH, IDC_SLD_CPU_THRESH, IDC_VAL_CPU_THRESH,
        70, 95, 5, &g_lbl_cpu_thresh, &g_val_cpu_thresh
    );
    g_sld_cpu_hold = create_slider_row(
        g_tab_pages[2], hInst, 50, page_w,
        IDC_LBL_CPU_HOLD, IDC_SLD_CPU_HOLD, IDC_VAL_CPU_HOLD,
        5, 60, 5, &g_lbl_cpu_hold, &g_val_cpu_hold
    );

    CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ,
        8, 76, page_w - 16, 2, g_tab_pages[2], NULL, hInst, NULL
    );

    g_sld_timer = create_slider_row(
        g_tab_pages[2], hInst, 84, page_w,
        IDC_LBL_TIMER, IDC_SLD_TIMER, IDC_VAL_TIMER,
        1, 120, 5, &g_lbl_timer, &g_val_timer
    );
    g_btn_timer_toggle = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        8, 108, 108, 24, g_tab_pages[2], (HMENU)(INT_PTR)IDC_BTN_TIMER_TOGGLE, hInst, NULL
    );
    g_lbl_timer_rem = CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_RIGHT,
        124, 111, page_w - 132, 18, g_tab_pages[2], (HMENU)(INT_PTR)IDC_LBL_TIMER_REM, hInst, NULL
    );

    CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ,
        8, 140, page_w - 16, 2, g_tab_pages[2], NULL, hInst, NULL
    );

    btn_w = (page_w - 28) / 2;
    g_btn_hw_test = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        8, 150, btn_w, 28, g_tab_pages[2], (HMENU)(INT_PTR)IDC_BTN_HW_TEST, hInst, NULL
    );
    g_btn_reset = CreateWindowExW(
        0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        8 + btn_w + 12, 150, btn_w, 28, g_tab_pages[2], (HMENU)(INT_PTR)IDC_BTN_RESET, hInst, NULL
    );

    SendMessageW(g_edt_sch_start, EM_SETLIMITTEXT, 5, 0);
    SendMessageW(g_edt_sch_end,   EM_SETLIMITTEXT, 5, 0);
    SendMessageW(g_edt_exclude,   EM_SETLIMITTEXT, KG_EXCLUDE_MAX - 1, 0);

    set_ctrl_font(g_lbl_status,       g_ui_font_bold);
    set_ctrl_font(g_btn_lang,         g_ui_font);
    set_ctrl_font(g_btn_about,        g_ui_font_bold);
    set_ctrl_font(g_btn_toggle,       g_ui_font);
    set_ctrl_font(g_btn_sync,         g_ui_font);
    set_ctrl_font(g_btn_adv,          g_ui_font);
    set_ctrl_font(g_grp_mode,         g_ui_font);
    set_ctrl_font(g_cmb_mode,         g_ui_font);
    set_ctrl_font(g_lbl_mon_status,   g_ui_font);
    set_ctrl_font(g_grp_simple,       g_ui_font);
    set_ctrl_font(g_lbl_idle,         g_ui_font);
    set_ctrl_font(g_cmb_idle,         g_ui_font);
    set_ctrl_font(g_chk_schedule,     g_ui_font);
    set_ctrl_font(g_edt_sch_start,    g_ui_font);
    set_ctrl_font(g_lbl_sch_dash,     g_ui_font);
    set_ctrl_font(g_edt_sch_end,      g_ui_font);
    set_ctrl_font(g_grp_system,       g_ui_font);
    set_ctrl_font(g_chk_startup,      g_ui_font);
    set_ctrl_font(g_chk_tray,         g_ui_font);
    set_ctrl_font(g_lbl_exclude,      g_ui_font);
    set_ctrl_font(g_edt_exclude,      g_ui_font);
    set_ctrl_font(g_chk_fullscreen,   g_ui_font);
    set_ctrl_font(g_chk_wake_mouse,   g_ui_font);
    set_ctrl_font(g_lbl_audio_xp,     g_ui_font);
    set_ctrl_font(g_chk_typing_inv,   g_ui_font);
    set_ctrl_font(g_chk_cpu_alert,    g_ui_font);
    set_ctrl_font(g_btn_timer_toggle, g_ui_font);
    set_ctrl_font(g_lbl_timer_rem,    g_ui_font_bold);
    set_ctrl_font(g_btn_hw_test,      g_ui_font);
    set_ctrl_font(g_btn_reset,        g_ui_font);

    sync_all_controls_from_config();
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == g_msg_show && g_msg_show != 0) {
        show_main_window(hwnd);
        return 0;
    }
    if (msg == g_msg_taskbar && g_msg_taskbar != 0) {
        g_tray_added = 0;
        tray_add(hwnd);
        return 0;
    }

    switch (msg) {
        case WM_CREATE: {
            HINSTANCE hInst = ((CREATESTRUCTW *)lParam)->hInstance;

            init_uxtheme();
            create_ui_fonts();
            g_audio_supported = audio_is_supported();
            g_ico_on_l  = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ON),  IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
            g_ico_on_s  = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ON),  IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
            g_ico_off_l = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_OFF), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
            g_ico_off_s = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_OFF), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);

            config_init_path();
            config_load(&g_cfg);
            if (!g_cfg.advanced_view && g_cfg.mode > KG_MODE_SMART) {
                g_cfg.mode = KG_MODE_SMART;
            }
            lang_init(g_cfg.language);
            led_init(g_cfg.invert_sync);

            create_controls(hwnd, hInst);
            apply_language(hwnd);
            apply_window_height(hwnd, 0);
            tray_add(hwnd);
            monitor_start(hwnd, &g_cfg);
            sync_raw_input_registration(hwnd);
            return 0;
        }

        case WM_INPUT:
            if (g_raw_input_on) {
                handle_raw_input(lParam);
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);

        case WM_APP_MONITOR_SYNC:
            sync_visual_state(hwnd);
            return 0;

        case WM_APP_TRAY:
            switch ((UINT)lParam) {
                case WM_LBUTTONDBLCLK:
                    show_main_window(hwnd);
                    return 0;
                case WM_MBUTTONUP:
                    perform_manual_toggle(hwnd);
                    return 0;
                case WM_RBUTTONUP:
                    show_tray_menu(hwnd);
                    return 0;
                default:
                    return 0;
            }

        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_MINIMIZE && g_cfg.minimize_to_tray) {
                commit_all_text_inputs();
                ShowWindow(hwnd, SW_HIDE);
                return 0;
            }
            break;

        case WM_CLOSE:
            commit_all_text_inputs();
            if (g_cfg.minimize_to_tray && !g_force_exit) {
                ShowWindow(hwnd, SW_HIDE);
                return 0;
            }
            DestroyWindow(hwnd);
            return 0;

        case WM_HSCROLL: {
            HWND sld = (HWND)lParam;
            int pos;
            int matched = 1;

            if (g_updating_ui || !sld) {
                return 0;
            }

            pos = (int)SendMessageW(sld, TBM_GETPOS, 0, 0);
            if (sld == g_sld_audio_sens) {
                g_cfg.audio_sensitivity = pos;
            } else if (sld == g_sld_audio_gate) {
                g_cfg.audio_noise_gate = pos;
            } else if (sld == g_sld_audio_hold) {
                g_cfg.audio_hold_ms = pos;
            } else if (sld == g_sld_typing_pulse) {
                g_cfg.typing_pulse_ms = pos;
            } else if (sld == g_sld_pat_freq) {
                g_cfg.pattern_freq_tenths = pos;
            } else if (sld == g_sld_pat_duty) {
                g_cfg.pattern_duty_pct = pos;
            } else if (sld == g_sld_cpu_thresh) {
                g_cfg.cpu_threshold_pct = pos;
            } else if (sld == g_sld_cpu_hold) {
                g_cfg.cpu_hold_sec = pos;
            } else if (sld == g_sld_timer) {
                g_cfg.timer_minutes = pos;
            } else {
                matched = 0;
            }

            if (matched) {
                update_effect_value_labels();
                update_system_value_labels();
                sync_timer_ui();
                monitor_update_config(&g_cfg);
                if (LOWORD(wParam) == TB_ENDTRACK) {
                    config_save(&g_cfg);
                }
            }
            return 0;
        }

        case WM_NOTIFY: {
            NMHDR *nm = (NMHDR *)lParam;
            if (nm && nm->idFrom == IDC_TAB_ADV && nm->code == TCN_SELCHANGE) {
                commit_exclude_input();
                update_visible_tab_page();
                return 0;
            }
            break;
        }

        case WM_COMMAND: {
            WORD id   = LOWORD(wParam);
            WORD code = HIWORD(wParam);

            if (g_updating_ui) {
                return 0;
            }

            if (code == BN_CLICKED) {
                if (id >= IDM_TRAY_MODE_BASE && id < IDM_TRAY_MODE_BASE + 5) {
                    set_active_mode(hwnd, (int)(id - IDM_TRAY_MODE_BASE));
                    return 0;
                }

                switch (id) {
                    case IDC_BTN_TOGGLE:
                    case IDM_TRAY_TOGGLE:
                        perform_manual_toggle(hwnd);
                        return 0;

                    case IDC_BTN_SYNC:
                        g_cfg.invert_sync = led_invert_sync();
                        config_save(&g_cfg);
                        sync_visual_state(hwnd);
                        return 0;

                    case IDC_BTN_LANG:
                        g_cfg.language = lang_toggle();
                        config_save(&g_cfg);
                        apply_language(hwnd);
                        return 0;

                    case IDC_BTN_ABOUT:
                        MessageBoxW(
                            hwnd,
                            lang_str(STR_ABOUT_BODY),
                            lang_str(STR_ABOUT_TITLE),
                            MB_OK | MB_ICONINFORMATION
                        );
                        return 0;

                    case IDC_BTN_ADV:
                        commit_all_text_inputs();
                        g_cfg.advanced_view = g_cfg.advanced_view ? 0 : 1;
                        if (!g_cfg.advanced_view) {
                            monitor_timer_stop();
                            if (g_cfg.mode > KG_MODE_SMART) {
                                g_cfg.mode = KG_MODE_SMART;
                            }
                        }
                        populate_mode_combo();
                        config_save(&g_cfg);
                        sync_raw_input_registration(hwnd);
                        monitor_update_config(&g_cfg);
                        monitor_reset_activity();
                        apply_window_height(hwnd, 1);
                        sync_visual_state(hwnd);
                        return 0;

                    case IDC_CHK_SCHEDULE:
                        g_cfg.schedule_enabled =
                            (SendMessageW(g_chk_schedule, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
                        commit_schedule_inputs();
                        return 0;

                    case IDC_CHK_STARTUP:
                        g_cfg.start_with_windows =
                            (SendMessageW(g_chk_startup, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
                        config_sync_startup(&g_cfg);
                        config_save(&g_cfg);
                        return 0;

                    case IDC_CHK_TRAY:
                        g_cfg.minimize_to_tray =
                            (SendMessageW(g_chk_tray, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
                        config_save(&g_cfg);
                        return 0;

                    case IDC_CHK_FULLSCREEN:
                        g_cfg.pause_on_fullscreen =
                            (SendMessageW(g_chk_fullscreen, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
                        config_save(&g_cfg);
                        monitor_update_config(&g_cfg);
                        return 0;

                    case IDC_CHK_WAKE_MOUSE:
                        g_cfg.wake_on_mouse =
                            (SendMessageW(g_chk_wake_mouse, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
                        config_save(&g_cfg);
                        sync_raw_input_registration(hwnd);
                        monitor_update_config(&g_cfg);
                        monitor_reset_activity();
                        return 0;

                    case IDC_CHK_TYPING_INV:
                        g_cfg.typing_inverted =
                            (SendMessageW(g_chk_typing_inv, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
                        config_save(&g_cfg);
                        monitor_update_config(&g_cfg);
                        return 0;

                    case IDC_CHK_CPU_ALERT:
                        g_cfg.cpu_alert_enabled =
                            (SendMessageW(g_chk_cpu_alert, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
                        sync_system_controls();
                        config_save(&g_cfg);
                        monitor_update_config(&g_cfg);
                        return 0;

                    case IDC_BTN_TIMER_TOGGLE: {
                        int running = 0;
                        monitor_timer_get_remaining(&running);
                        if (running) {
                            monitor_timer_stop();
                        } else {
                            monitor_timer_start(g_cfg.timer_minutes);
                        }
                        sync_timer_ui();
                        return 0;
                    }

                    case IDC_BTN_HW_TEST:
                        if (MessageBoxW(
                                hwnd,
                                lang_str(STR_MSG_HW_TEST_INFO),
                                lang_str(STR_BTN_HW_TEST),
                                MB_OKCANCEL | MB_ICONINFORMATION
                            ) == IDOK) {
                            monitor_trigger_hw_test();
                        }
                        return 0;

                    case IDC_BTN_RESET:
                        if (MessageBoxW(
                                hwnd,
                                lang_str(STR_MSG_RESET_CONFIRM),
                                lang_str(STR_APP_TITLE),
                                MB_YESNO | MB_ICONQUESTION
                            ) == IDYES) {
                            monitor_timer_stop();
                            config_defaults(&g_cfg);
                            config_sync_startup(&g_cfg);
                            config_save(&g_cfg);
                            led_set_inverted(g_cfg.invert_sync);
                            lang_set(g_cfg.language);
                            sync_all_controls_from_config();
                            apply_language(hwnd);
                            apply_window_height(hwnd, 0);
                            sync_raw_input_registration(hwnd);
                            monitor_update_config(&g_cfg);
                            monitor_reset_activity();
                            sync_visual_state(hwnd);
                        }
                        return 0;

                    case IDM_TRAY_SHOW:
                        show_main_window(hwnd);
                        return 0;

                    case IDM_TRAY_EXIT:
                        g_force_exit = 1;
                        PostMessageW(hwnd, WM_CLOSE, 0, 0);
                        return 0;

                    default:
                        break;
                }
            } else if (code == CBN_SELCHANGE) {
                if (id == IDC_CMB_MODE) {
                    int sel = (int)SendMessageW(g_cmb_mode, CB_GETCURSEL, 0, 0);
                    if (sel >= 0) {
                        set_active_mode(hwnd, sel);
                    }
                    return 0;
                }
                if (id == IDC_CMB_IDLE) {
                    int sel = (int)SendMessageW(g_cmb_idle, CB_GETCURSEL, 0, 0);
                    if (sel >= 0 && sel < IDLE_PRESET_COUNT) {
                        g_cfg.idle_timeout_sec = g_idle_presets[sel];
                        config_save(&g_cfg);
                        monitor_update_config(&g_cfg);
                        monitor_reset_activity();
                    }
                    return 0;
                }
            } else if (code == EN_KILLFOCUS) {
                if (id == IDC_EDT_SCH_START || id == IDC_EDT_SCH_END) {
                    commit_schedule_inputs();
                    return 0;
                }
                if (id == IDC_EDT_EXCLUDE) {
                    commit_exclude_input();
                    return 0;
                }
            }
            break;
        }

        case WM_DESTROY:
            set_raw_input_enabled(hwnd, 0);
            monitor_stop();
            tray_remove(hwnd);
            led_shutdown();
            if (g_ico_on_l)  DestroyIcon(g_ico_on_l);
            if (g_ico_on_s)  DestroyIcon(g_ico_on_s);
            if (g_ico_off_l) DestroyIcon(g_ico_off_l);
            if (g_ico_off_s) DestroyIcon(g_ico_off_s);
            destroy_ui_fonts();
            free_uxtheme();
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmdLine, int nCmdShow) {
    HANDLE hMutex;
    INITCOMMONCONTROLSEX icc;
    WNDCLASSEXW wc;
    WNDCLASSEXW wc_page;
    DWORD style;
    RECT rc;
    RECT work;
    int win_w;
    int win_h;
    int pos_x;
    int pos_y;
    int start_hidden;
    HWND hwnd;
    MSG msg;

    (void)hPrev;
    (void)lpCmdLine;

    g_msg_show    = RegisterWindowMessageW(L"KeyGlow_RestoreInstance");
    g_msg_taskbar = RegisterWindowMessageW(L"TaskbarCreated");

    hMutex = CreateMutexW(NULL, FALSE, APP_MUTEX_NAME);
    if (!hMutex) {
        return 1;
    }

    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(APP_CLASS_NAME, NULL);
        if (existing) {
            PostMessageW(existing, g_msg_show, 0, 0);
        }
        CloseHandle(hMutex);
        return 0;
    }

    icc.dwSize = sizeof(icc);
    icc.dwICC  = ICC_STANDARD_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES;
    InitCommonControlsEx(&icc);

    ZeroMemory(&wc_page, sizeof(wc_page));
    wc_page.cbSize        = sizeof(wc_page);
    wc_page.lpfnWndProc   = tab_page_proc;
    wc_page.hInstance     = hInst;
    wc_page.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc_page.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc_page.lpszClassName = TAB_PAGE_CLASS_NAME;
    if (!RegisterClassExW(&wc_page)) {
        CloseHandle(hMutex);
        return 1;
    }

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = wnd_proc;
    wc.hInstance     = hInst;
    wc.hIcon         = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ON), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
    wc.hIconSm       = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = APP_CLASS_NAME;

    if (!RegisterClassExW(&wc)) {
        CloseHandle(hMutex);
        return 1;
    }

    style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    rc.left   = 0;
    rc.top    = 0;
    rc.right  = CLIENT_WIDTH;
    rc.bottom = CLIENT_HEIGHT_SIMPLE;
    AdjustWindowRectEx(&rc, style, FALSE, 0);

    win_w = rc.right - rc.left;
    win_h = rc.bottom - rc.top;

    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    pos_x = work.left + ((work.right - work.left) - win_w) / 2;
    pos_y = work.top  + ((work.bottom - work.top) - win_h) / 2;

    hwnd = CreateWindowExW(
        WS_EX_CONTROLPARENT,
        APP_CLASS_NAME,
        L"KeyGlow",
        style,
        pos_x, pos_y, win_w, win_h,
        NULL, NULL, hInst, NULL
    );

    if (!hwnd) {
        CloseHandle(hMutex);
        return 1;
    }

    start_hidden = (wcsstr(GetCommandLineW(), L"--minimized") != NULL) ? 1 : 0;
    if (!start_hidden) {
        ShowWindow(hwnd, nCmdShow);
        UpdateWindow(hwnd);
    }

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    CloseHandle(hMutex);
    return (int)msg.wParam;
}