/*
 * TIA sound timing/register model adapted from StellaDS TIASound.
 * StellaDS Copyright (c) 2020-2026 Dave Bernazzani and Stella Team.
 * Licensed GPL-2.0; see StellaDS LICENSE/Copyright.txt.
 * Modified in this repository; see Git history.
 */
#include "tia_audio.h"
#include "extern.h"
#include "resource.h"
#include <stdint.h>

static void tia_audio_psg_setup(void);
static void tia_audio_psg_silence(void);
static void tia_audio_psg_apply(unsigned channel);

/* Palette storage lives after the raster buffers in .sbss so the existing
 * bscreen/out_color addresses (and state-hash layout) stay unchanged. */
uint16_t color[256] __attribute__((section(".sbss")));

typedef struct {
    BYTE control;
    BYTE frequency;
    BYTE volume;
} TiaTone;

static TiaTone tone[2];
#ifndef PSG_REG
#define PSG_REG(offset) (*(volatile uint16_t *)(uintptr_t)(0x04000000u + (offset)))
#endif
static uint16_t psg_voice[2];
static uint16_t psg_noise_voice;
static unsigned psg_noise_owner;
static unsigned psg_noise_kind;
enum { PSG_NO_NOISE_OWNER = 2 };

static void tia_audio_silence(void) {
    PSG_REG(0xc6) = 0;
    PSG_REG(0x84) = 0;
    PSG_REG(0x82) = 0;
    PSG_REG(0x80) = 0;
    tia_audio_psg_silence();
}

static void tia_audio_psg_setup(void) {
    PSG_REG(0x84) = 0x0080;
    psg_voice[0] = psg_voice[1] = 0;
    psg_noise_voice = 0;
    psg_noise_owner = PSG_NO_NOISE_OWNER;
    psg_noise_kind = 0;
    /* Full PSG volume on both sides; connect each route when it has a tone. */
    PSG_REG(0x80) = 0x0077;
    /* 50% master volume doubles the previous 25% PSG setting. */
    PSG_REG(0x82) = 0x0001;
    PSG_REG(0x60) = 0x0000;
    PSG_REG(0x62) = 0x0080;
    PSG_REG(0x64) = 0x0000;
    PSG_REG(0x68) = 0x0080;
    PSG_REG(0x6C) = 0x0000;
}

static void tia_audio_psg_silence(void) {
    PSG_REG(0x62) = 0x0080;
    PSG_REG(0x68) = 0x0080;
    PSG_REG(0x60) = 0x0000;
}

/* A pure TIA tone completes a period in two ticks (six with the /3 divider).
 * Modes 6/A and E complete a period in 31 and 93 ticks. The GBA square
 * approximates their duty cycle and clamps periods below its pitch range. */
#define PSG_PITCH(divisor) (2048u - 131072u / (31400u / (divisor)))
#define PSG_PERIOD(divisor) ((131072u * (divisor) + 15700u) / 31400u)
#define PSG_TONE_PITCH(divisor) (PSG_PERIOD(divisor) < 2048u ? 2048u - PSG_PERIOD(divisor) : 0u)
#define PSG_PITCHES(pitch, step, n) \
    pitch((n + 1) * step), pitch((n + 2) * step), \
    pitch((n + 3) * step), pitch((n + 4) * step), \
    pitch((n + 5) * step), pitch((n + 6) * step), \
    pitch((n + 7) * step), pitch((n + 8) * step)
#define PSG_PITCH_ROW(pitch, step) \
    {PSG_PITCHES(pitch, step, 0), PSG_PITCHES(pitch, step, 8), \
     PSG_PITCHES(pitch, step, 16), PSG_PITCHES(pitch, step, 24)}
enum { PSG_NO_TONE = 6 };
static const uint8_t psg_pitch_row[16] = {
    PSG_NO_TONE, 0, 0, 0, 2, 2, 4, 0,
    0, 0, 4, PSG_NO_TONE, 3, 3, 5, 1
};
static const uint16_t psg_pitch[PSG_NO_TONE][32] = {
    PSG_PITCH_ROW(PSG_PITCH, 1), PSG_PITCH_ROW(PSG_PITCH, 3),
    PSG_PITCH_ROW(PSG_TONE_PITCH, 2), PSG_PITCH_ROW(PSG_TONE_PITCH, 6),
    PSG_PITCH_ROW(PSG_TONE_PITCH, 31), PSG_PITCH_ROW(PSG_TONE_PITCH, 93)
};
#undef PSG_TONE_PITCH
#undef PSG_PERIOD
#undef PSG_PITCH_ROW
#undef PSG_PITCHES
#undef PSG_PITCH

static void tia_audio_psg_square(unsigned channel, unsigned volume) {
    const TiaTone *t = &tone[channel];
    unsigned pitch_row = psg_pitch_row[t->control];
    /* Modes 0/B settle at DC; don't synthesize a square wave for them. */
    if (pitch_row == PSG_NO_TONE)
        volume = 0;
    /* The low eight bits identify the pitch. Muted voices have no pitch. */
    unsigned voice = volume ? (volume << 8) | (pitch_row << 5) | t->frequency : 0;
    unsigned previous = psg_voice[channel];
    volatile uint16_t *freq_reg = &PSG_REG(channel ? 0x6C : 0x64);
    volatile uint16_t *ctrl_reg = &PSG_REG(channel ? 0x68 : 0x62);
    if (voice == previous)
        return;
    psg_voice[channel] = voice;
    if ((voice ^ previous) >> 8) {
        volatile uint16_t *route_reg = &PSG_REG(0x80);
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
}

/* The GBA's polynomials differ from the TIA's 9-bit sequence. Use the
 * native long noise sequence at the closest available divider rate. */
static const uint8_t psg_noise_period[32] = {
    0x14, 0x24, 0x26, 0x34, 0x35, 0x36, 0x37, 0x44,
    0x45, 0x45, 0x46, 0x46, 0x47, 0x47, 0x54, 0x54,
    0x54, 0x55, 0x55, 0x55, 0x55, 0x56, 0x56, 0x56,
    0x57, 0x57, 0x57, 0x57, 0x64, 0x64, 0x64, 0x64,
};

static void tia_audio_psg_noise(const TiaTone *t) {
    unsigned period = psg_noise_period[t->frequency];
    unsigned voice = (t->volume << 8) | period;
    unsigned previous = psg_noise_voice;
    if (voice == previous)
        return;
    psg_noise_voice = voice;
    if ((voice ^ previous) >> 8) {
        PSG_REG(0x78) = (uint16_t)(0x0080u | (t->volume << 12));
        PSG_REG(0x7C) = (uint16_t)(0x8000u | period);
        if (!previous)
            PSG_REG(0x80) |= 0x8800u;
    } else
        PSG_REG(0x7C) = (uint16_t)period;
}

/* Mode 8 is the pure 9-bit noise output; mode 9 outputs the 31-step
 * polynomial directly. Both are broadband, so both can use the single
 * GBA noise channel, with mode 8 taking precedence. */
static unsigned tia_audio_psg_noise_wanted(const TiaTone *t)
{
    if (!t->volume)
        return 0;
    if (t->control == 8)
        return 2;
    if (t->control == 9)
        return 1;
    return 0;
}

static void tia_audio_psg_claim_noise(unsigned channel, unsigned kind)
{
    tia_audio_psg_square(channel, 0);
    psg_noise_owner = channel;
    psg_noise_kind = kind;
    tia_audio_psg_noise(&tone[channel]);
}

/* Only one native noise channel exists. A displaced voice keeps its
 * square approximation until the channel is free or it outranks the
 * current owner's mode. */
static int tia_audio_psg_route_noise(unsigned channel)
{
    const TiaTone *t = &tone[channel];
    unsigned wanted = tia_audio_psg_noise_wanted(t);
    if (wanted) {
        if (psg_noise_owner == PSG_NO_NOISE_OWNER) {
            tia_audio_psg_claim_noise(channel, wanted);
        } else if (psg_noise_owner == channel) {
            psg_noise_kind = wanted;
            tia_audio_psg_noise(t);
        } else if (wanted > psg_noise_kind) {
            unsigned other = channel ^ 1u;
            tia_audio_psg_square(other, tone[other].volume);
            tia_audio_psg_claim_noise(channel, wanted);
        } else {
            return 0;
        }
        return 1;
    }
    if (psg_noise_owner == channel) {
        unsigned other = channel ^ 1u;
        unsigned other_wanted = tia_audio_psg_noise_wanted(&tone[other]);
        PSG_REG(0x80) &= (uint16_t)~0x8800u;
        PSG_REG(0x78) = 0x0080u;
        psg_noise_owner = PSG_NO_NOISE_OWNER;
        psg_noise_kind = 0;
        psg_noise_voice = 0;
        if (other_wanted)
            tia_audio_psg_claim_noise(other, other_wanted);
    }
    return 0;
}

static void tia_audio_psg_apply(unsigned channel) {
    if (__builtin_expect(tone[channel].control == 8 || tone[channel].control == 9 || psg_noise_owner == channel, 0)) {
        if (tia_audio_psg_route_noise(channel))
            return;
    }
    tia_audio_psg_square(channel, tone[channel].volume);
}

/* Changing the selection must not resume audio while the menu is open. */
void tia_audio_select_mode(unsigned mode) {
    app_data.audio = mode == A26_AUDIO_PSG ? A26_AUDIO_PSG : A26_AUDIO_OFF;
}

unsigned tia_audio_next_mode(unsigned mode) {
    if (mode == A26_AUDIO_OFF)
        return A26_AUDIO_PSG;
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
    tia_audio_silence();
    if (app_data.audio == A26_AUDIO_PSG) {
        tia_audio_psg_setup();
        tia_audio_psg_apply(0);
        tia_audio_psg_apply(1);
    }
}

void tia_audio_write(unsigned index, BYTE value) {
    unsigned channel = index & 1u;
    TiaTone *t = &tone[channel];
    if (index < 2u)
        t->control = value & 15u;
    else if (index < 4u)
        t->frequency = value & 31u;
    else
        t->volume = value & 15u;

    /* Preserve register state while muted so enabling audio restores live tones. */
    if (app_data.audio == A26_AUDIO_PSG)
        tia_audio_psg_apply(channel);
}
