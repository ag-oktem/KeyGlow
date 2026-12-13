#include "led.h"

#define KEYGLOW_INPUT_TAG  ((ULONG_PTR)0x4B474C57UL)
#define SELF_INPUT_PRE_MS  20UL
#define SELF_INPUT_POST_MS 250UL

static CRITICAL_SECTION g_cs;
static int   g_ready = 0;
static int   g_hw_state = 0;
static int   g_inverted = 0;
static int   g_has_toggled = 0;
static DWORD g_win_start = 0;
static DWORD g_win_len = 0;

static int send_scroll_toggle(void) {
    INPUT in[2];
    WORD scan;
    DWORD t0;
    DWORD t1;
    UINT sent;

    ZeroMemory(in, sizeof(in));
    scan = (WORD)MapVirtualKeyW(VK_SCROLL, 0);
    if (scan == 0) {
        scan = 0x46;
    }

    in[0].type           = INPUT_KEYBOARD;
    in[0].ki.wVk         = VK_SCROLL;
    in[0].ki.wScan       = scan;
    in[0].ki.dwFlags     = 0;
    in[0].ki.dwExtraInfo = KEYGLOW_INPUT_TAG;

    in[1].type           = INPUT_KEYBOARD;
    in[1].ki.wVk         = VK_SCROLL;
    in[1].ki.wScan       = scan;
    in[1].ki.dwFlags     = KEYEVENTF_KEYUP;
    in[1].ki.dwExtraInfo = KEYGLOW_INPUT_TAG;

    t0 = GetTickCount();
    sent = SendInput(2, in, sizeof(INPUT));
    t1 = GetTickCount();

    if (sent == 2) {
        g_win_start   = t0 - SELF_INPUT_PRE_MS;
        g_win_len     = (t1 - t0) + SELF_INPUT_PRE_MS + SELF_INPUT_POST_MS;
        g_has_toggled = 1;
        return 1;
    }
    return 0;
}

void led_init(int inverted) {
    if (g_ready) {
        return;
    }
    InitializeCriticalSection(&g_cs);
    g_hw_state    = (GetKeyState(VK_SCROLL) & 1) ? 1 : 0;
    g_inverted    = inverted ? 1 : 0;
    g_has_toggled = 0;
    g_win_start   = 0;
    g_win_len     = 0;
    g_ready       = 1;
}

void led_shutdown(void) {
    if (!g_ready) {
        return;
    }
    g_ready = 0;
    DeleteCriticalSection(&g_cs);
}

int led_set(int on) {
    int target_hw;
    int changed = 0;

    if (!g_ready) {
        return 0;
    }

    EnterCriticalSection(&g_cs);
    target_hw = (on ? 1 : 0) ^ g_inverted;
    if (g_hw_state != target_hw) {
        if (send_scroll_toggle()) {
            g_hw_state = target_hw;
            changed = 1;
        }
    }
    LeaveCriticalSection(&g_cs);

    return changed;
}

int led_toggle(void) {
    int next_state;

    if (!g_ready) {
        return 0;
    }

    EnterCriticalSection(&g_cs);
    next_state = (g_hw_state ^ g_inverted) ? 0 : 1;
    if (send_scroll_toggle()) {
        g_hw_state = next_state ^ g_inverted;
    }
    next_state = g_hw_state ^ g_inverted;
    LeaveCriticalSection(&g_cs);

    return next_state;
}

int led_get_state(void) {
    int state;

    if (!g_ready) {
        return 0;
    }

    EnterCriticalSection(&g_cs);
    state = g_hw_state ^ g_inverted;
    LeaveCriticalSection(&g_cs);

    return state;
}

int led_invert_sync(void) {
    int inv;

    if (!g_ready) {
        return 0;
    }

    EnterCriticalSection(&g_cs);
    g_inverted = !g_inverted;
    inv = g_inverted;
    LeaveCriticalSection(&g_cs);

    return inv;
}

void led_set_inverted(int inverted) {
    if (!g_ready) {
        return;
    }

    EnterCriticalSection(&g_cs);
    g_inverted = inverted ? 1 : 0;
    LeaveCriticalSection(&g_cs);
}

int led_is_inverted(void) {
    int inv;

    if (!g_ready) {
        return 0;
    }

    EnterCriticalSection(&g_cs);
    inv = g_inverted;
    LeaveCriticalSection(&g_cs);

    return inv;
}

int led_is_self_input(DWORD input_tick) {
    int match = 0;

    if (!g_ready) {
        return 0;
    }

    EnterCriticalSection(&g_cs);
    if (g_has_toggled) {
        if ((DWORD)(input_tick - g_win_start) <= g_win_len) {
            match = 1;
        }
    }
    LeaveCriticalSection(&g_cs);

    return match;
}