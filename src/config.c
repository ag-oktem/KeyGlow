#include "config.h"
#include <shlobj.h>

#define REG_RUN_PATH L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define REG_RUN_NAME L"KeyGlow"

static WCHAR g_ini_path[MAX_PATH];
static int   g_path_ready = 0;

static int clamp_int(int val, int lo, int hi) {
    if (val < lo) {
        return lo;
    }
    if (val > hi) {
        return hi;
    }
    return val;
}

static int test_dir_writable(const WCHAR *dir) {
    WCHAR path[MAX_PATH];
    DWORD attr;
    HANDLE h;

    if (lstrlenW(dir) + 24 >= MAX_PATH) {
        return 0;
    }

    wsprintfW(path, L"%s\\settings.ini", dir);
    attr = GetFileAttributesW(path);
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        h = CreateFileW(
            path, GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL
        );
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            return 1;
        }
        return 0;
    }

    wsprintfW(path, L"%s\\.kg_probe.tmp", dir);
    h = CreateFileW(
        path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
        FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY, NULL
    );
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
        DeleteFileW(path);
        return 1;
    }
    return 0;
}

static int write_ini_int(const WCHAR *section, const WCHAR *key, int val) {
    WCHAR buf[16];
    wsprintfW(buf, L"%d", val);
    return WritePrivateProfileStringW(section, key, buf, g_ini_path) ? 1 : 0;
}

void config_defaults(AppConfig *cfg) {
    ZeroMemory(cfg, sizeof(*cfg));

    cfg->language            = KG_LANG_AUTO;
    cfg->advanced_view       = 0;
    cfg->start_with_windows  = 0;
    cfg->start_minimized     = 1;
    cfg->minimize_to_tray    = 1;
    cfg->mode                = KG_MODE_SMART;
    cfg->invert_sync         = 0;

    cfg->idle_timeout_sec    = 60;
    cfg->schedule_enabled    = 0;
    cfg->schedule_start_min  = 19 * 60;
    cfg->schedule_end_min    = 7 * 60;

    lstrcpynW(cfg->exclude_processes, L"EXCEL.EXE;CALC.EXE;Calculator.exe;CalculatorApp.exe", KG_EXCLUDE_MAX);
    cfg->pause_on_fullscreen = 1;
    cfg->wake_on_mouse       = 1;

    cfg->audio_sensitivity   = 135;
    cfg->audio_noise_gate    = 2;
    cfg->audio_hold_ms       = 130;
    cfg->typing_inverted     = 0;
    cfg->typing_pulse_ms     = 120;
    cfg->pattern_freq_tenths = 20;
    cfg->pattern_duty_pct    = 50;

    cfg->cpu_alert_enabled   = 0;
    cfg->cpu_threshold_pct   = 90;
    cfg->cpu_hold_sec        = 15;
    cfg->timer_minutes       = 25;
}

void config_init_path(void) {
    WCHAR exe_dir[MAX_PATH];
    WCHAR appdata[MAX_PATH];
    WCHAR fallback_dir[MAX_PATH];
    DWORD len;
    int i;

    if (g_path_ready) {
        return;
    }

    len = GetModuleFileNameW(NULL, exe_dir, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        for (i = (int)len - 1; i >= 0; --i) {
            if (exe_dir[i] == L'\\' || exe_dir[i] == L'/') {
                exe_dir[i] = L'\0';
                break;
            }
        }
        if (exe_dir[0] != L'\0' && test_dir_writable(exe_dir)) {
            wsprintfW(g_ini_path, L"%s\\settings.ini", exe_dir);
            g_path_ready = 1;
            return;
        }
    }

    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0, appdata))) {
        if (lstrlenW(appdata) + 28 < MAX_PATH) {
            wsprintfW(fallback_dir, L"%s\\KeyGlow", appdata);
            CreateDirectoryW(fallback_dir, NULL);
            wsprintfW(g_ini_path, L"%s\\settings.ini", fallback_dir);
            g_path_ready = 1;
            return;
        }
    }

    lstrcpynW(g_ini_path, L"settings.ini", MAX_PATH);
    g_path_ready = 1;
}

const WCHAR *config_get_path(void) {
    if (!g_path_ready) {
        config_init_path();
    }
    return g_ini_path;
}

int config_parse_time_min(const WCHAR *text, int fallback_min) {
    int h = 0;
    int m = 0;
    int h_digits = 0;
    int m_digits = 0;
    const WCHAR *p = text;

    if (!p) {
        return fallback_min;
    }

    while (*p == L' ' || *p == L'\t') {
        ++p;
    }
    while (*p >= L'0' && *p <= L'9' && h_digits < 2) {
        h = h * 10 + (*p - L'0');
        ++h_digits;
        ++p;
    }
    if (h_digits == 0 || *p != L':') {
        return fallback_min;
    }
    ++p;
    while (*p >= L'0' && *p <= L'9' && m_digits < 2) {
        m = m * 10 + (*p - L'0');
        ++m_digits;
        ++p;
    }
    if (m_digits != 2 || h < 0 || h > 23 || m < 0 || m > 59) {
        return fallback_min;
    }
    return h * 60 + m;
}

void config_format_time_min(int minutes, WCHAR *out, int out_chars) {
    int clamped;
    if (!out || out_chars < 6) {
        return;
    }
    clamped = clamp_int(minutes, 0, 1439);
    wsprintfW(out, L"%02d:%02d", clamped / 60, clamped % 60);
}

int config_is_startup_enabled(void) {
    HKEY hKey = NULL;
    WCHAR val[MAX_PATH + 32];
    DWORD type = 0;
    DWORD cb = sizeof(val);
    LONG rc;

    rc = RegOpenKeyExW(HKEY_CURRENT_USER, REG_RUN_PATH, 0, KEY_QUERY_VALUE, &hKey);
    if (rc != ERROR_SUCCESS) {
        return 0;
    }

    rc = RegQueryValueExW(hKey, REG_RUN_NAME, NULL, &type, (LPBYTE)val, &cb);
    RegCloseKey(hKey);

    return (rc == ERROR_SUCCESS && type == REG_SZ && cb > sizeof(WCHAR)) ? 1 : 0;
}

int config_sync_startup(const AppConfig *cfg) {
    HKEY hKey = NULL;
    LONG rc;
    WCHAR exe_path[MAX_PATH];
    WCHAR cmd[MAX_PATH + 32];
    DWORD len;

    rc = RegCreateKeyExW(
        HKEY_CURRENT_USER, REG_RUN_PATH, 0, NULL, 0,
        KEY_SET_VALUE, NULL, &hKey, NULL
    );
    if (rc != ERROR_SUCCESS) {
        return 0;
    }

    if (cfg->start_with_windows) {
        len = GetModuleFileNameW(NULL, exe_path, MAX_PATH);
        if (len == 0 || len >= MAX_PATH) {
            RegCloseKey(hKey);
            return 0;
        }
        if (cfg->start_minimized) {
            wsprintfW(cmd, L"\"%s\" --minimized", exe_path);
        } else {
            wsprintfW(cmd, L"\"%s\"", exe_path);
        }
        rc = RegSetValueExW(
            hKey, REG_RUN_NAME, 0, REG_SZ,
            (const BYTE *)cmd,
            (DWORD)((lstrlenW(cmd) + 1) * sizeof(WCHAR))
        );
    } else {
        rc = RegDeleteValueW(hKey, REG_RUN_NAME);
        if (rc == ERROR_FILE_NOT_FOUND) {
            rc = ERROR_SUCCESS;
        }
    }

    RegCloseKey(hKey);
    return (rc == ERROR_SUCCESS) ? 1 : 0;
}

int config_load(AppConfig *cfg) {
    WCHAR buf[32];
    DWORD attr;
    int existed;

    if (!g_path_ready) {
        config_init_path();
    }

    config_defaults(cfg);

    attr = GetFileAttributesW(g_ini_path);
    existed = (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));

    if (!existed) {
        cfg->start_with_windows = config_is_startup_enabled();
        config_save(cfg);
        return 0;
    }

    GetPrivateProfileStringW(L"General", L"Language", L"auto", buf, 16, g_ini_path);
    if (lstrcmpiW(buf, L"tr") == 0) {
        cfg->language = KG_LANG_TR;
    } else if (lstrcmpiW(buf, L"en") == 0) {
        cfg->language = KG_LANG_EN;
    } else {
        cfg->language = KG_LANG_AUTO;
    }

    cfg->advanced_view      = GetPrivateProfileIntW(L"General", L"AdvancedView",     0, g_ini_path) ? 1 : 0;
    cfg->start_with_windows = GetPrivateProfileIntW(L"General", L"StartWithWindows", 0, g_ini_path) ? 1 : 0;
    cfg->start_minimized    = GetPrivateProfileIntW(L"General", L"StartMinimized",   1, g_ini_path) ? 1 : 0;
    cfg->minimize_to_tray   = GetPrivateProfileIntW(L"General", L"MinimizeToTray",   1, g_ini_path) ? 1 : 0;
    cfg->mode               = clamp_int((int)GetPrivateProfileIntW(L"General", L"Mode", KG_MODE_SMART, g_ini_path), KG_MODE_MANUAL, KG_MODE_PATTERN);
    cfg->invert_sync        = GetPrivateProfileIntW(L"General", L"InvertSync",       0, g_ini_path) ? 1 : 0;

    cfg->idle_timeout_sec   = clamp_int((int)GetPrivateProfileIntW(L"Simple", L"IdleTimeoutSec",  60, g_ini_path), 15, 600);
    cfg->schedule_enabled   = GetPrivateProfileIntW(L"Simple", L"ScheduleEnabled", 0, g_ini_path) ? 1 : 0;

    GetPrivateProfileStringW(L"Simple", L"ScheduleStart", L"19:00", buf, 16, g_ini_path);
    cfg->schedule_start_min = config_parse_time_min(buf, 19 * 60);

    GetPrivateProfileStringW(L"Simple", L"ScheduleEnd", L"07:00", buf, 16, g_ini_path);
    cfg->schedule_end_min   = config_parse_time_min(buf, 7 * 60);

    GetPrivateProfileStringW(
        L"Protection", L"ExcludeProcesses",
        L"EXCEL.EXE;CALC.EXE;Calculator.exe;CalculatorApp.exe", cfg->exclude_processes, KG_EXCLUDE_MAX, g_ini_path
    );
    cfg->pause_on_fullscreen = GetPrivateProfileIntW(L"Protection", L"PauseOnFullscreen", 1, g_ini_path) ? 1 : 0;
    cfg->wake_on_mouse       = GetPrivateProfileIntW(L"Protection", L"WakeOnMouse",       1, g_ini_path) ? 1 : 0;

    cfg->audio_sensitivity   = clamp_int((int)GetPrivateProfileIntW(L"Effects", L"AudioSensitivity",  135, g_ini_path), 105, 220);
    cfg->audio_noise_gate    = clamp_int((int)GetPrivateProfileIntW(L"Effects", L"AudioNoiseGate",      2, g_ini_path), 0, 20);
    cfg->audio_hold_ms       = clamp_int((int)GetPrivateProfileIntW(L"Effects", L"AudioHoldMs",       130, g_ini_path), 80, 300);
    cfg->typing_inverted     = GetPrivateProfileIntW(L"Effects", L"TypingInverted",  0, g_ini_path) ? 1 : 0;
    cfg->typing_pulse_ms     = clamp_int((int)GetPrivateProfileIntW(L"Effects", L"TypingPulseMs",     120, g_ini_path), 50, 400);
    cfg->pattern_freq_tenths = clamp_int((int)GetPrivateProfileIntW(L"Effects", L"PatternFreqTenths",  20, g_ini_path), 5, 80);
    cfg->pattern_duty_pct    = clamp_int((int)GetPrivateProfileIntW(L"Effects", L"PatternDutyPct",     50, g_ini_path), 10, 90);

    cfg->cpu_alert_enabled   = GetPrivateProfileIntW(L"Alerts", L"CpuAlertEnabled",  0, g_ini_path) ? 1 : 0;
    cfg->cpu_threshold_pct   = clamp_int((int)GetPrivateProfileIntW(L"Alerts", L"CpuThresholdPct",  90, g_ini_path), 70, 95);
    cfg->cpu_hold_sec        = clamp_int((int)GetPrivateProfileIntW(L"Alerts", L"CpuHoldSec",       15, g_ini_path), 5, 60);
    cfg->timer_minutes       = clamp_int((int)GetPrivateProfileIntW(L"Alerts", L"TimerMinutes",     25, g_ini_path), 1, 120);

    cfg->start_with_windows  = config_is_startup_enabled();
    return 1;
}

int config_save(const AppConfig *cfg) {
    const WCHAR *lang_str;
    WCHAR t_start[16];
    WCHAR t_end[16];
    int ok = 1;

    if (!g_path_ready) {
        config_init_path();
    }

    if (cfg->language == KG_LANG_TR) {
        lang_str = L"tr";
    } else if (cfg->language == KG_LANG_EN) {
        lang_str = L"en";
    } else {
        lang_str = L"auto";
    }

    ok &= WritePrivateProfileStringW(L"General", L"Language", lang_str, g_ini_path) ? 1 : 0;
    ok &= write_ini_int(L"General", L"AdvancedView",     cfg->advanced_view ? 1 : 0);
    ok &= write_ini_int(L"General", L"StartWithWindows", cfg->start_with_windows ? 1 : 0);
    ok &= write_ini_int(L"General", L"StartMinimized",   cfg->start_minimized ? 1 : 0);
    ok &= write_ini_int(L"General", L"MinimizeToTray",   cfg->minimize_to_tray ? 1 : 0);
    ok &= write_ini_int(L"General", L"Mode",             cfg->mode);
    ok &= write_ini_int(L"General", L"InvertSync",       cfg->invert_sync ? 1 : 0);

    ok &= write_ini_int(L"Simple", L"IdleTimeoutSec",  cfg->idle_timeout_sec);
    ok &= write_ini_int(L"Simple", L"ScheduleEnabled", cfg->schedule_enabled ? 1 : 0);
    config_format_time_min(cfg->schedule_start_min, t_start, 16);
    config_format_time_min(cfg->schedule_end_min,   t_end,   16);
    ok &= WritePrivateProfileStringW(L"Simple", L"ScheduleStart", t_start, g_ini_path) ? 1 : 0;
    ok &= WritePrivateProfileStringW(L"Simple", L"ScheduleEnd",   t_end,   g_ini_path) ? 1 : 0;

    ok &= WritePrivateProfileStringW(L"Protection", L"ExcludeProcesses", cfg->exclude_processes, g_ini_path) ? 1 : 0;
    ok &= write_ini_int(L"Protection", L"PauseOnFullscreen", cfg->pause_on_fullscreen ? 1 : 0);
    ok &= write_ini_int(L"Protection", L"WakeOnMouse",       cfg->wake_on_mouse ? 1 : 0);

    ok &= write_ini_int(L"Effects", L"AudioSensitivity",  cfg->audio_sensitivity);
    ok &= write_ini_int(L"Effects", L"AudioNoiseGate",    cfg->audio_noise_gate);
    ok &= write_ini_int(L"Effects", L"AudioHoldMs",       cfg->audio_hold_ms);
    ok &= write_ini_int(L"Effects", L"TypingInverted",    cfg->typing_inverted ? 1 : 0);
    ok &= write_ini_int(L"Effects", L"TypingPulseMs",     cfg->typing_pulse_ms);
    ok &= write_ini_int(L"Effects", L"PatternFreqTenths", cfg->pattern_freq_tenths);
    ok &= write_ini_int(L"Effects", L"PatternDutyPct",    cfg->pattern_duty_pct);

    ok &= write_ini_int(L"Alerts", L"CpuAlertEnabled", cfg->cpu_alert_enabled ? 1 : 0);
    ok &= write_ini_int(L"Alerts", L"CpuThresholdPct", cfg->cpu_threshold_pct);
    ok &= write_ini_int(L"Alerts", L"CpuHoldSec",      cfg->cpu_hold_sec);
    ok &= write_ini_int(L"Alerts", L"TimerMinutes",    cfg->timer_minutes);
	
	WritePrivateProfileStringW(NULL, NULL, NULL, g_ini_path);

    return ok;
}