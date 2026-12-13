#ifndef KEYGLOW_AUDIO_H
#define KEYGLOW_AUDIO_H

#include <windows.h>

int  audio_is_supported(void);
int  audio_init(void);
void audio_shutdown(void);
int  audio_get_peak(float *out_peak);

#endif