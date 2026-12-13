#ifndef KEYGLOW_CONFIG_H
#define KEYGLOW_CONFIG_H

#include <windows.h>

enum {
    KG_LANG_AUTO = 0,
    KG_LANG_TR   = 1,
    KG_LANG_EN   = 2
};

enum {
    KG_MODE_MANUAL  = 0,
    KG_MODE_SMART   = 1,
    KG_MODE_AUDIO   = 2,
    KG_MODE_TYPING  = 3,
    KG_MODE_PATTERN = 4
};

#define KG_EXCLUDE_MAX 256

typedef struct {
    int   language;
    int   advanced_view;
    int   start_with_windows;
    int   start_minimized;
    int   minimize_to_tray;
    int   mode;
    int   invert_sync;

    int   idle_timeout_sec;
    int   schedule_enabled;
    int   schedule_start_min;
    int   schedule_end_min;

    WCHAR exclude_processes[KG_EXCLUDE_MAX];
    int   pause_on_fullscreen;
    int   wake_on_mouse;

    int   audio_sensitivity;
    int   audio_noise_gate;
    int   audio_hold_ms;
    int   typing_inverted;
    int   typing_pulse_ms;
    int   pattern_freq_tenths;
    int   pattern_duty_pct;

    int   cpu_alert_enabled;
    int   cpu_threshold_pct;
    int   cpu_hold_sec;
    int   timer_minutes;
} AppConfig;

void         config_defaults(AppConfig *cfg);
void         config_init_path(void);
const WCHAR *config_get_path(void);

int          config_load(AppConfig *cfg);
int          config_save(const AppConfig *cfg);

int          config_sync_startup(const AppConfig *cfg);
int          config_is_startup_enabled(void);

int          config_parse_time_min(const WCHAR *text, int fallback_min);
void         config_format_time_min(int minutes, WCHAR *out, int out_chars);

#endif