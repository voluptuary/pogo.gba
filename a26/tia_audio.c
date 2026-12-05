#include "tia_audio.h"
#include "address.h"
#include "extern.h"

static void tia_audio_psg_setup(void);
static void tia_audio_psg_silence(void);
static void tia_audio_psg_apply(unsigned channel);
#include "resource.h"
#include <stdint.h>

/*
 * TIA sound timing/register model adapted from StellaDS TIASound.
 * StellaDS Copyright (c) 2020-2026 Dave Bernazzani and Stella Team.
 * Licensed GPL-2.0; see StellaDS LICENSE/Copyright.txt.
 * Modified in this repository; see Git history.
 */


/* Palette storage lives after the raster buffers in .sbss so the existing
 * bscreen/out_color addresses (and state-hash layout) stay unchanged. */
uint16_t color[256] __attribute__((section(".sbss")));

typedef struct {
    BYTE control;
    BYTE frequency;
    BYTE volume;
    unsigned divider;
    unsigned divider_max;
    unsigned phase;
} TiaTone;

static TiaTone tone[2];
static volatile uint32_t tia_fifo_ring[2][256] __attribute__((section(".sbss")));
static unsigned audio_buffer_index;
static unsigned long last_audio_clk;
static uint8_t poly4[2];
static uint8_t poly5[2];
static uint16_t poly9[2];
#ifdef A26_GBA_BUILD
static uint16_t psg_voice[2];
#endif

/* 15- and 31-step TIA counters; sequences follow StellaDS TIASound. */
static const uint8_t tia_poly4[15] = {
    1,1,0,1,1,1,0,0,0,0,1,0,1,0,0
};
static const uint8_t tia_poly5[31] = {
    0,0,1,0,1,1,0,0,1,1,1,1,1,0,0,0,
    1,1,0,1,1,1,0,1,0,1,0,0,0,0,1
};
static const uint8_t tia_div31[31] = {
    0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,1,0,0,0,0,0,0,0,0,0,0,0
};

static unsigned poly4_bit(unsigned channel) {
    return tia_poly4[poly4[channel] & 15u];
}

static unsigned poly5_bit(unsigned channel) {
    return tia_poly5[poly5[channel]];
}

static unsigned poly9_bit(unsigned channel) {
    poly9[channel] = (poly9[channel] * 73u + 19u) & 0x1ffu;
    return (poly9[channel] & 1u) != 0;
}

static unsigned char direct_sample(int value) {
    return (unsigned char)(int8_t)(value * 4);
}

static unsigned channel_mix(TiaTone *t);

static int channel_mix_signed(TiaTone *t) {
    unsigned level = channel_mix(t);
    return (int)(level * 2u) - (int)t->volume;
}

static uintptr_t psg_volume_control_address(unsigned channel) {
    return channel == 0u ? 0x04000062u : 0x04000068u;
}

static void tia_audio_dma_setup(void) {
#ifdef A26_GBA_BUILD
    *(volatile uint16_t *)0x040000c6 = 0;
    *(volatile uint16_t *)0x04000102 = 0;
    *(volatile uint16_t *)0x04000080 = 0;
    *(volatile uint16_t *)0x04000084 = 0x0080;
    *(volatile uint16_t *)0x04000082 = 0x0b0c;

    *(volatile uint32_t *)0x040000bc = (uint32_t)(uintptr_t)tia_fifo_ring[0];
    *(volatile uint32_t *)0x040000c0 = 0x040000a0u;
    *(volatile uint16_t *)0x040000c4 = 4;
    *(volatile uint16_t *)0x040000c6 = 0xb640;

    *(volatile uint16_t *)0x04000100 = (uint16_t)(0xffffu - 512u);
    *(volatile uint16_t *)0x04000102 = 0x0080;
#endif
}

static void tia_audio_silence(void) {
#ifdef A26_GBA_BUILD
    *(volatile uint16_t *)0x040000c6 = 0;
    *(volatile uint16_t *)0x04000084 = 0;
    *(volatile uint16_t *)0x04000082 = 0;
    *(volatile uint16_t *)0x04000080 = 0;
#endif
    tia_audio_psg_silence();
}


static void tia_audio_psg_setup(void) {
#ifdef A26_GBA_BUILD
    *(volatile uint16_t *)0x04000084 = 0x0080;
    psg_voice[0] = psg_voice[1] = 0;
    /* Full PSG volume on both sides; route TIA channels 0 and 1 to L/R. */
    *(volatile uint16_t *)0x04000080 = 0x3377;
    /* 50% master volume doubles the previous 25% PSG setting. */
    *(volatile uint16_t *)0x04000082 = 0x0001;
    *(volatile uint16_t *)0x04000060 = 0x0000;
    *(volatile uint16_t *)psg_volume_control_address(0) = 0x0080;
    *(volatile uint16_t *)0x04000064 = 0x0000;
    *(volatile uint16_t *)psg_volume_control_address(1) = 0x0080;
    *(volatile uint16_t *)0x0400006C = 0x0000;
#endif
}

static void tia_audio_psg_silence(void) {
#ifdef A26_GBA_BUILD
    *(volatile uint16_t *)psg_volume_control_address(0) = 0x0080;
    *(volatile uint16_t *)psg_volume_control_address(1) = 0x0080;
    *(volatile uint16_t *)0x04000060 = 0x0000;
#endif
}

#ifdef A26_GBA_BUILD
/* A pure TIA tone toggles at each divider tick: a full wave takes
 * two ticks. Keep the previous PSG approximation for the other modes. */
#define PSG_PITCH(divisor) (2048u - 131072u / (31400u / (divisor)))
#define PSG_PURE_PITCH(divisor) (2048u - (262144u * (divisor) + 15700u) / 31400u)
#define PSG_PITCHES(pitch, step, n) \
    pitch((n + 1) * step), pitch((n + 2) * step), \
    pitch((n + 3) * step), pitch((n + 4) * step), \
    pitch((n + 5) * step), pitch((n + 6) * step), \
    pitch((n + 7) * step), pitch((n + 8) * step)
#define PSG_PITCH_ROW(pitch, step) \
    {PSG_PITCHES(pitch, step, 0), PSG_PITCHES(pitch, step, 8), \
     PSG_PITCHES(pitch, step, 16), PSG_PITCHES(pitch, step, 24)}
static const uint16_t psg_pitch[4][32] = {
    PSG_PITCH_ROW(PSG_PITCH, 1), PSG_PITCH_ROW(PSG_PITCH, 3),
    PSG_PITCH_ROW(PSG_PURE_PITCH, 1), PSG_PITCH_ROW(PSG_PURE_PITCH, 3)
};
#undef PSG_PITCH_ROW
#undef PSG_PURE_PITCH
#undef PSG_PITCHES
#undef PSG_PITCH
#endif

static void tia_audio_psg_apply(unsigned channel) {
#ifdef A26_GBA_BUILD
    const TiaTone *t = &tone[channel];
    unsigned slow = (t->control & 12u) == 12u;
    /* AUDC 4, 5, 12 and 13 are pure tones. */
    unsigned pure = (t->control & 6u) == 4u;
    unsigned pitch_row = (pure << 1) | slow;
    unsigned volume = t->volume;
    /* The low seven bits identify the pitch. Muted voices have no pitch. */
    unsigned voice = volume ? (volume << 7) | (pitch_row << 5) | t->frequency : 0;
    unsigned previous = psg_voice[channel];
    volatile uint16_t *freq_reg = (channel == 0) ?
        (volatile uint16_t *)0x04000064 : (volatile uint16_t *)0x0400006C;
    volatile uint16_t *ctrl_reg =
        (volatile uint16_t *)psg_volume_control_address(channel);
    if (voice == previous)
        return;
    psg_voice[channel] = voice;
    if ((voice ^ previous) >> 7) {
        volatile uint16_t *route_reg = (volatile uint16_t *)0x04000080;
        unsigned route = 0x1100u << channel;
        /* Disconnect a muted voice even if its last sample is nonzero. */
        if (!volume)
            *route_reg &= (uint16_t)~route;
        *ctrl_reg = (uint16_t)(0x0080u | (volume << 12));
        if (volume) {
            *freq_reg = psg_pitch[pitch_row][t->frequency] | 0x8000u;
            if (!previous)
                *route_reg |= (uint16_t)route;
        }
    } else {
        /* Change pitch without retriggering the sustained square wave. */
        *freq_reg = psg_pitch[pitch_row][t->frequency];
    }
#else
    (void)channel;
#endif
}

void tia_audio_refill(void) {
    unsigned long delta;
    unsigned samples;
    unsigned words;
    unsigned i;
    unsigned byte;
    int sample;
    uint32_t packed;
    delta = clk - last_audio_clk;
    if (delta == 0UL)
        samples = 272u;
    else {
        samples = (unsigned)((delta * 16384UL) / 1193182UL);
        if (samples < 1u)
            samples = 1u;
        if (samples > 1024u)
            samples = 1024u;
    }
    last_audio_clk = clk;
    audio_buffer_index ^= 1u;
    words = samples / 4u;
    if (words == 0u)
        words = 1u;
    if (words > 256u)
        words = 256u;
    samples = words * 4u;
    for (i = 0; i < words; ++i) {
        packed = 0;
        for (byte = 0; byte < 4u; ++byte) {
            sample = channel_mix_signed(&tone[0]) +
                     channel_mix_signed(&tone[1]);
            packed |= (uint32_t)direct_sample(sample) << (byte * 8u);
        }
        tia_fifo_ring[audio_buffer_index][i] = packed;
    }
#ifdef A26_GBA_BUILD
    *(volatile uint16_t *)0x040000c6 = 0;
    *(volatile uint32_t *)0x040000bc =
        (uint32_t)(uintptr_t)tia_fifo_ring[audio_buffer_index];
    *(volatile uint32_t *)0x040000c0 = 0x040000a0u;
    *(volatile uint16_t *)0x040000c4 = 4;
    *(volatile uint16_t *)0x040000c6 = 0xb640;
#endif
}

static void tia_audio_reset_phase(void) {
    unsigned channel;
    for (channel = 0; channel < 2; ++channel) {
        TiaTone *t = &tone[channel];
        unsigned divisor = (unsigned)t->frequency + 1u;
        if ((t->control & 12u) == 12u)
            divisor *= 3u;
        t->divider = t->control ? divisor : 0u;
        t->divider_max = t->control ? divisor : 0u;
        t->phase = 0;
    }
    audio_buffer_index = 0;
    last_audio_clk = clk;
    poly4[0] = poly4[1] = 0;
    poly5[0] = poly5[1] = 0;
    poly9[0] = 137;
    poly9[1] = 271;
}

/* Changing the selection must not resume audio while the menu is open. */
void tia_audio_select_mode(unsigned mode) {
    if (mode > A26_AUDIO_PSG)
        mode = A26_AUDIO_OFF;
    app_data.audio = (char)mode;
    tia_audio_reset_phase();
}

unsigned tia_audio_next_mode(unsigned mode) {
    if (mode == A26_AUDIO_OFF)
        return A26_AUDIO_PSG;
    if (mode == A26_AUDIO_PSG)
        return A26_AUDIO_PCM;
    return A26_AUDIO_OFF;
}

void tia_audio_init(void) {
    tone[0].control = tone[0].frequency = tone[0].volume = 0;
    tone[1].control = tone[1].frequency = tone[1].volume = 0;
    tia_audio_select_mode((unsigned)app_data.audio);
    tia_audio_resume();
}

void tia_audio_suspend(void) {
    tia_audio_silence();
}

void tia_audio_resume(void) {
    if (app_data.audio == A26_AUDIO_PCM)
        tia_audio_dma_setup();
    else if (app_data.audio == A26_AUDIO_PSG) {
        tia_audio_silence();
        tia_audio_psg_setup();
        tia_audio_psg_apply(0);
        tia_audio_psg_apply(1);
    } else
        tia_audio_silence();
}

void tia_audio_write(unsigned address, BYTE value) {
    unsigned channel;
    if (address == AUDC0) channel = 0, tone[channel].control = value & 15;
    else if (address == AUDC1) channel = 1, tone[channel].control = value & 15;
    else if (address == AUDF0) channel = 0, tone[channel].frequency = value & 31;
    else if (address == AUDF1) channel = 1, tone[channel].frequency = value & 31;
    else if (address == AUDV0) channel = 0, tone[channel].volume = value & 15;
    else if (address == AUDV1) channel = 1, tone[channel].volume = value & 15;
    else return;

    /* Preserve register state while muted so enabling audio restores live tones. */
    if (app_data.audio == A26_AUDIO_PSG) {
        tia_audio_psg_apply(channel);
        return;
    }
    if (app_data.audio == A26_AUDIO_OFF)
        return;

    if (tone[channel].control == 0)
        tone[channel].divider = tone[channel].divider_max = 0;
    else {
        unsigned divisor = tone[channel].frequency + 1u;
        if ((tone[channel].control & 12u) == 12u)
            divisor *= 3u;
        tone[channel].divider_max = divisor;
        if (tone[channel].divider == 0)
            tone[channel].divider = divisor;
    }
}

static unsigned channel_mix(TiaTone *t) {
    unsigned channel = t == &tone[0] ? 0 : 1;
    if (t->control == 0)
        return t->volume;
    if (!t->divider_max)
        return 0;
    if (t->divider > 1u) {
        t->divider--;
        return t->phase ? t->volume : 0;
    }
    t->divider = t->divider_max;

    if (++poly5[channel] == sizeof(tia_poly5))
        poly5[channel] = 0;
    unsigned clocked = 1;
    if ((t->control & 2u) == 0)
        clocked = 1;
    else if ((t->control & 1u) == 0)
        clocked = tia_div31[poly5[channel]];
    else
        clocked = (t->control & poly5_bit(channel)) != 0;

    if (!clocked)
        return t->volume ? t->phase : 0;

    if (t->control & 4u) {
        t->phase ^= 1;
        return t->phase ? t->volume : 0;
    }
    if (t->control & 8u) {
        if (t->control == 9u)
            return poly9_bit(channel) ? t->volume : 0;
        return poly5_bit(channel) ? t->volume : 0;
    }
    if (++poly4[channel] == sizeof(tia_poly4))
        poly4[channel] = 0;
    return poly4_bit(channel) ? t->volume : 0;
}

unsigned tia_audio_mix(void) {
    return channel_mix(&tone[0]) + channel_mix(&tone[1]);
}
