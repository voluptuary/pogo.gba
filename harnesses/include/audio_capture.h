#ifndef POGO_AUDIO_CAPTURE_H
#define POGO_AUDIO_CAPTURE_H

#include <stdint.h>
#include <stdio.h>

#include <mgba/core/core.h>

/* Streaming stereo/mono PCM capture shared by the mGBA card runners. */
typedef struct AudioWavCapture {
    FILE *file;
    const char *path;
    unsigned channels;
    unsigned sample_rate;
    uint64_t frames;
    uint64_t sum_squares;
    uint32_t peak;
    uint32_t data_bytes;
    int recording;
} AudioWavCapture;

void audio_capture_init(AudioWavCapture *capture);

/* path may be NULL to collect diagnostics without writing a WAV file. */
int audio_capture_begin(struct mCore *core, const char *path,
                        AudioWavCapture *capture);
int audio_capture_drain(struct mCore *core, AudioWavCapture *capture);
int audio_capture_finish(struct mCore *core, AudioWavCapture *capture);
void audio_capture_abort(AudioWavCapture *capture);

int audio_capture_is_active(const struct mCore *core);
void audio_capture_print_state(const struct mCore *core);
uint64_t audio_capture_rms_squared(const AudioWavCapture *capture);
int audio_capture_is_nonsilent(const AudioWavCapture *capture);

/* Prints audio_verification=... and returns nonzero only when all checks pass. */
int audio_capture_verify(const struct mCore *core,
                         const AudioWavCapture *capture,
                         int require_active, int require_nonsilent);

#endif
