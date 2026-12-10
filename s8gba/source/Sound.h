#ifndef SOUND_HEADER
#define SOUND_HEADER

#ifdef __cplusplus
extern "C" {
#endif

#include "SN76496/SN76496.h"

extern SN76496 SN76496_0;
extern u8 soundMode;
extern u8 gRenderMode;		// Modified in this repository: 0=Performance (default), 1=Accurate
void psgQueueReset(void);		// Modified in this repository

void soundInit(void);
void soundSetFrequency(void);
void soundSetMuteGUI(void);

#ifdef __cplusplus
} // extern "C"
#endif

#endif // SOUND_HEADER
