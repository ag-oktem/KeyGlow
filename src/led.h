#ifndef KEYGLOW_LED_H
#define KEYGLOW_LED_H

#include <windows.h>

void led_init(int inverted);
void led_shutdown(void);

int  led_set(int on);
int  led_toggle(void);
int  led_get_state(void);

int  led_invert_sync(void);
void led_set_inverted(int inverted);
int  led_is_inverted(void);

int  led_is_self_input(DWORD input_tick);

#endif