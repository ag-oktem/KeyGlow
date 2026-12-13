#ifndef KEYGLOW_MONITOR_H
#define KEYGLOW_MONITOR_H

#include <windows.h>
#include "config.h"

#define WM_APP_MONITOR_SYNC (WM_APP + 2)

typedef enum {
    MON_STATUS_ACTIVE = 0,
    MON_STATUS_PAUSED_APP,
    MON_STATUS_PAUSED_FS,
    MON_STATUS_PAUSED_SCH
} MonitorStatus;

int           monitor_start(HWND notify_hwnd, const AppConfig *initial_cfg);
void          monitor_stop(void);
void          monitor_update_config(const AppConfig *cfg);
void          monitor_reset_activity(void);
MonitorStatus monitor_get_status(void);

void          monitor_notify_key_event(int is_new_press);
void          monitor_timer_start(int minutes);
void          monitor_timer_stop(void);
int           monitor_timer_get_remaining(int *out_running);
void          monitor_trigger_hw_test(void);

#endif