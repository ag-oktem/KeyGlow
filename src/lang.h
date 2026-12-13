#ifndef KEYGLOW_LANG_H
#define KEYGLOW_LANG_H

#include <windows.h>

typedef enum {
    STR_APP_TITLE = 0,
    STR_LED_ON,
    STR_LED_OFF,
    STR_BTN_TOGGLE,
    STR_BTN_SYNC,
    STR_BTN_LANG,
    STR_BTN_ABOUT,
    STR_BTN_ADV_SHOW,
    STR_BTN_ADV_HIDE,

    STR_GRP_MODE,
    STR_MODE_MANUAL,
    STR_MODE_SMART,
    STR_MODE_AUDIO,
    STR_MODE_TYPING,
    STR_MODE_PATTERN,

    STR_GRP_SIMPLE,
    STR_LBL_IDLE_TIMEOUT,
    STR_UNIT_SEC,
    STR_UNIT_MIN,
    STR_CHK_SCHEDULE,
    STR_GRP_SYSTEM,
    STR_CHK_STARTUP,
    STR_CHK_TRAY,

    STR_TAB_PROTECT,
    STR_TAB_EFFECTS,
    STR_TAB_SYSTEM,

    STR_LBL_EXCLUDE,
    STR_CHK_FULLSCREEN,
    STR_CHK_WAKE_MOUSE,
    STR_STATUS_ACTIVE,
    STR_STATUS_PAUSED_APP,
    STR_STATUS_PAUSED_FS,
    STR_STATUS_PAUSED_SCH,

    STR_LBL_AUDIO_SENS,
    STR_LBL_AUDIO_GATE,
    STR_LBL_AUDIO_HOLD,
    STR_LBL_AUDIO_XP,
    STR_CHK_TYPING_INV,
    STR_LBL_TYPING_PULSE,
    STR_LBL_PATTERN_FREQ,
    STR_LBL_PATTERN_DUTY,

    STR_CHK_CPU_ALERT,
    STR_LBL_CPU_THRESH,
    STR_LBL_CPU_HOLD,
    STR_LBL_TIMER,
    STR_BTN_TIMER_START,
    STR_BTN_TIMER_STOP,
    STR_BTN_HW_TEST,
    STR_BTN_RESET,
    STR_MSG_RESET_CONFIRM,
    STR_MSG_HW_TEST_INFO,

    STR_TRAY_SHOW,
    STR_TRAY_TOGGLE,
    STR_TRAY_MODES,
    STR_TRAY_EXIT,
    STR_TRAY_TIP_ON,
    STR_TRAY_TIP_OFF,

    STR_ABOUT_TITLE,
    STR_ABOUT_BODY,

    STR_COUNT
} LangStrId;

void         lang_init(int configured_lang);
void         lang_set(int lang);
int          lang_get(void);
int          lang_toggle(void);
const WCHAR *lang_str(LangStrId id);

#endif