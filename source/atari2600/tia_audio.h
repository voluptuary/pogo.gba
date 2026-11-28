#ifndef DSSMM_TIA_AUDIO_H
#define DSSMM_TIA_AUDIO_H
#include "types.h"

void tia_audio_init(void);
void tia_audio_write(unsigned address, BYTE value);
unsigned tia_audio_mix(void);
void tia_audio_refill(void);
void tia_audio_enable(void);
void tia_audio_disable(void);
void tia_audio_suspend(void);
void tia_audio_resume(void);
#endif
