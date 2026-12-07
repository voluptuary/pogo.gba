#include "audio_capture.h"

#include <inttypes.h>
#include <string.h>

#include <mgba-util/audio-buffer.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/io.h>

#ifndef UINT16_MAX
#define UINT16_MAX 65535u
#endif
#ifndef UINT32_MAX
#define UINT32_MAX 4294967295u
#endif

static void put_le16(uint8_t *out, uint16_t value) {
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)(value >> 8);
}

static void put_le32(uint8_t *out, uint32_t value) {
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8) & 0xFFu);
    out[2] = (uint8_t)((value >> 16) & 0xFFu);
    out[3] = (uint8_t)(value >> 24);
}

void audio_capture_init(AudioWavCapture *capture) {
    memset(capture, 0, sizeof(*capture));
}

int audio_capture_begin(struct mCore *core, const char *path,
                        AudioWavCapture *capture) {
    struct mAudioBuffer *audio = core->getAudioBuffer(core);
    audio_capture_init(capture);
    capture->path = path && *path ? path : NULL;
    capture->recording = 1;
    capture->channels = audio->channels;
    capture->sample_rate = core->audioSampleRate(core);
    if (!capture->channels || capture->channels > 8 ||
        !capture->sample_rate) {
        fputs("invalid mGBA audio buffer metadata\n", stderr);
        return 0;
    }
    if (!capture->path) return 1;

    capture->file = fopen(capture->path, "wb+");
    if (!capture->file) {
        fprintf(stderr, "could not open WAV capture %s\n", capture->path);
        return 0;
    }
    uint8_t header[44] = {0};
    memcpy(header, "RIFF", 4);
    memcpy(header + 8, "WAVEfmt ", 8);
    put_le32(header + 16, 16);
    put_le16(header + 20, 1);
    put_le16(header + 22, (uint16_t)capture->channels);
    put_le32(header + 24, capture->sample_rate);
    put_le32(header + 28, capture->sample_rate * capture->channels * 2u);
    put_le16(header + 32, (uint16_t)(capture->channels * 2u));
    put_le16(header + 34, 16);
    memcpy(header + 36, "data", 4);
    if (fwrite(header, sizeof(header), 1, capture->file) != 1) {
        audio_capture_abort(capture);
        fprintf(stderr, "could not initialize WAV capture %s\n", capture->path);
        return 0;
    }
    return 1;
}

int audio_capture_drain(struct mCore *core, AudioWavCapture *capture) {
    if (!capture->recording) return 1;
    struct mAudioBuffer *audio = core->getAudioBuffer(core);
    int16_t samples[4096];
    size_t frames_available = mAudioBufferAvailable(audio);
    while (frames_available) {
        size_t max_frames = 4096 / capture->channels;
        size_t chunk = frames_available > max_frames ? max_frames : frames_available;
        size_t frames = mAudioBufferRead(audio, samples, chunk);
        if (!frames) {
            fputs("mGBA audio buffer drain made no progress\n", stderr);
            return 0;
        }
        size_t sample_count = frames * capture->channels;
        size_t bytes = sample_count * sizeof(*samples);
        if (capture->file &&
            (capture->data_bytes > UINT32_MAX - bytes ||
             capture->data_bytes + bytes > UINT32_MAX - 36u ||
             fwrite(samples, sizeof(*samples), sample_count,
                    capture->file) != sample_count)) {
            fprintf(stderr, "WAV capture %s exceeded RIFF limits or write failed\n",
                    capture->path ? capture->path : "(memory)");
            return 0;
        }
        for (size_t i = 0; i < sample_count; ++i) {
            int32_t sample = samples[i];
            int32_t magnitude = sample < 0 ? -sample : sample;
            if ((uint32_t)magnitude > capture->peak) {
                capture->peak = (uint32_t)magnitude;
            }
            capture->sum_squares += (uint64_t)(sample * sample);
        }
        capture->frames += frames;
        capture->data_bytes += (uint32_t)bytes;
        frames_available -= frames;
    }
    return 1;
}

int audio_capture_finish(struct mCore *core, AudioWavCapture *capture) {
    int ok = audio_capture_drain(core, capture);
    if (capture->file) {
        uint8_t header[44] = {0};
        memcpy(header, "RIFF", 4);
        put_le32(header + 4, 36u + capture->data_bytes);
        memcpy(header + 8, "WAVEfmt ", 8);
        put_le32(header + 16, 16);
        put_le16(header + 20, 1);
        put_le16(header + 22, (uint16_t)capture->channels);
        put_le32(header + 24, capture->sample_rate);
        put_le32(header + 28, capture->sample_rate * capture->channels * 2u);
        put_le16(header + 32, (uint16_t)(capture->channels * 2u));
        put_le16(header + 34, 16);
        memcpy(header + 36, "data", 4);
        put_le32(header + 40, capture->data_bytes);
        int file_ok = fseek(capture->file, 0, SEEK_SET) == 0 &&
                      fwrite(header, sizeof(header), 1, capture->file) == 1;
        if (fclose(capture->file) != 0) file_ok = 0;
        capture->file = NULL;
        if (!file_ok) ok = 0;
        if (!file_ok) {
            fprintf(stderr, "could not finalize WAV capture %s\n", capture->path);
        }
    }
    capture->recording = 0;
    printf("audio_capture=%s frames=%" PRIu64 " sample_rate=%u channels=%u"
           " peak=%" PRIu32 " rms_squared=%" PRIu64
           " audio_active=%d non_silent=%d\n",
           capture->path ? capture->path : "(none)", capture->frames,
           capture->sample_rate, capture->channels, capture->peak,
           audio_capture_rms_squared(capture), audio_capture_is_active(core),
           audio_capture_is_nonsilent(capture));
    return ok;
}

void audio_capture_abort(AudioWavCapture *capture) {
    if (capture->file) fclose(capture->file);
    capture->file = NULL;
    capture->recording = 0;
}

void audio_capture_print_state(const struct mCore *core) {
    const struct GBA *gba = core->board;
    printf("audio_state enabled=%u soundcnt_l=0x%04X soundcnt_h=0x%04X"
           " soundcnt_x=0x%04X"
           " sound1cnt_h=0x%04X sound1cnt_x=0x%04X"
           " sound2cnt_l=0x%04X sound2cnt_h=0x%04X"
           " timer0_reload=0x%04X timer0_control=0x%04X"
           " dma1_source=0x%08" PRIX32 " dma1_next_source=0x%08" PRIX32
           " dma1_control=0x%04X fifo_a_read=%d fifo_a_write=%d"
           " fifo_a_remaining=%d left=%u right=%u audio_active=%d\n",
           gba->audio.enable,
           gba->memory.io[GBA_REG_SOUNDCNT_LO >> 1],
           gba->memory.io[GBA_REG_SOUNDCNT_HI >> 1],
           gba->memory.io[GBA_REG_SOUNDCNT_X >> 1],
           gba->memory.io[0x62u >> 1], gba->memory.io[0x64u >> 1],
           gba->memory.io[0x68u >> 1], gba->memory.io[0x6Cu >> 1],
           gba->memory.io[GBA_REG_TM0CNT_LO >> 1],
           gba->memory.io[GBA_REG_TM0CNT_HI >> 1],
           gba->memory.dma[1].source, gba->memory.dma[1].nextSource,
           gba->memory.dma[1].reg, gba->audio.chA.fifoRead,
           gba->audio.chA.fifoWrite, gba->audio.chA.internalRemaining,
           gba->audio.chALeft, gba->audio.chARight, audio_capture_is_active(core));
}

int audio_capture_is_active(const struct mCore *core) {
    if (!core || !core->board) return 0;
    const struct GBA *gba = core->board;
    return gba->audio.enable &&
           (gba->memory.io[GBA_REG_SOUNDCNT_X >> 1] & 0x0080u) &&
           (gba->memory.io[GBA_REG_SOUNDCNT_HI >> 1] ||
            gba->memory.io[GBA_REG_SOUNDCNT_LO >> 1]);
}

uint64_t audio_capture_rms_squared(const AudioWavCapture *capture) {
    uint64_t samples = capture->frames * capture->channels;
    return samples ? capture->sum_squares / samples : 0;
}

int audio_capture_is_nonsilent(const AudioWavCapture *capture) {
    return capture->peak > 0 && capture->sum_squares > 0;
}

int audio_capture_verify(const struct mCore *core,
                         const AudioWavCapture *capture,
                         int require_active, int require_nonsilent) {
    int active = audio_capture_is_active(core);
    int nonsilent = audio_capture_is_nonsilent(capture);
    int passed = capture->frames > 0 &&
                 (!require_active || active) &&
                 (!require_nonsilent || nonsilent);
    printf("audio_verification=%s active=%d non_silent=%d frames=%" PRIu64
           " peak=%" PRIu32 " rms_squared=%" PRIu64 "\n",
           passed ? "passed" : "failed", active, nonsilent, capture->frames,
           capture->peak, audio_capture_rms_squared(capture));
    return passed;
}
