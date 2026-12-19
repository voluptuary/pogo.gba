#include "../2600gba/tia_audio.c"
#include "../2600gba/address.h" /* AUDC0/AUDF0/AUDV0 register offsets */
/* tia_audio_write takes a register offset from AUDC0 (see tia_audio.h). */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct resource app_data;
CLOCK clk;
struct CpuState a26_cpu_state; /* referenced by tia_audio_reset_phase/refill */

/* Measured golden fingerprint; regenerate only for an intended audio change. */
#define TIA_AUDIO_FINGERPRINT UINT64_C(0x80946ED1EEF5813E)

static void render_channels(unsigned volume0, unsigned volume1,
                            unsigned *out, unsigned count)
{
    tia_audio_init();
    tia_audio_write(AUDC0 - AUDC0, 12);
    tia_audio_write(AUDF0 - AUDC0, 5);
    tia_audio_write(AUDV0 - AUDC0, volume0);
    tia_audio_write(AUDC1 - AUDC0, 4);
    tia_audio_write(AUDF1 - AUDC0, 3);
    tia_audio_write(AUDV1 - AUDC0, volume1);
    for (unsigned i = 0; i < count; ++i) out[i] = tia_audio_mix();
}

int main(void) {
    assert(tia_audio_next_mode(A26_AUDIO_OFF) == A26_AUDIO_PSG);
    assert(tia_audio_next_mode(A26_AUDIO_PSG) == A26_AUDIO_PCM);
    assert(tia_audio_next_mode(A26_AUDIO_PCM) == A26_AUDIO_OFF);
    assert(tia_audio_next_mode(99) == A26_AUDIO_OFF);

    tia_audio_select_mode(A26_AUDIO_PCM);
    assert(tia_audio_mix() == 0);

    tia_audio_write(AUDV0 - AUDC0, 8);
    assert(tia_audio_mix() == 8);

    tia_audio_write(AUDV0 - AUDC0, 0);
    assert(tia_audio_mix() == 0);

    tia_audio_init();
    tia_audio_write(AUDF0 - AUDC0, 1);
    tia_audio_write(AUDV0 - AUDC0, 15);
    unsigned first = tia_audio_mix();
    unsigned second = tia_audio_mix();
    assert(first <= 15);
    assert(second <= 15);

    tia_audio_write(AUDF1 - AUDC0, 3);
    tia_audio_write(AUDV1 - AUDC0, 7);
    assert(tia_audio_mix() <= 22);

    tia_audio_init();
    tia_audio_write(AUDC0 - AUDC0, 0);
    tia_audio_write(AUDV0 - AUDC0, 12);
    assert(tia_audio_mix() == 12);

    tia_audio_init();
    tia_audio_write(AUDC0 - AUDC0, 12);
    tia_audio_write(AUDF0 - AUDC0, 1);
    tia_audio_write(AUDV0 - AUDC0, 10);
    for (unsigned i = 0; i < 20; ++i)
        (void)tia_audio_mix();

    assert(direct_sample(0) == 0);
    assert(direct_sample(15) == 60);
    assert(direct_sample(-15) == 0xC4);
    assert(psg_volume_control_address(0) == 0x04000062u);
    assert(psg_volume_control_address(1) == 0x04000068u);

    tia_audio_select_mode(A26_AUDIO_PCM);
    tia_audio_refill();
    /* Tone 0 (control 12, volume 10) at phase 0 sits at level 0, so the
   first refill word is four samples of -10 (direct_sample(-10) == 0xD8). */
    assert(tia_fifo_ring[1][0] == 0xD8D8D8D8u);

    tia_audio_write(AUDC0 - AUDC0, 4);
    tia_audio_write(AUDV0 - AUDC0, 15);
    tone[0].phase = 0;
    tone[0].divider = tone[0].divider_max = 1; /* reset_phase() would also reset the ring buffer index */
    tia_audio_refill();
    assert((tia_fifo_ring[0][0] & 0xFFu) == 0x3Cu);
    assert(((tia_fifo_ring[0][0] >> 8) & 0xFFu) == 0xC4u);

    /* Deterministic stimulus helpers for the invariants and fingerprint. */
    enum { STREAM = 512 };
    static unsigned mixed[STREAM], solo0[STREAM], solo1[STREAM];

    render_channels(9, 6, mixed, STREAM);
    render_channels(9, 0, solo0, STREAM);
    render_channels(0, 6, solo1, STREAM);
    for (unsigned i = 0; i < STREAM; ++i) {
        assert(mixed[i] <= 9u + 6u);            /* bounded by the volumes */
        assert(mixed[i] == solo0[i] + solo1[i]); /* mixer is linear */
    }
    render_channels(0, 0, solo0, STREAM);
    for (unsigned i = 0; i < STREAM; ++i) assert(solo0[i] == 0);
    render_channels(9, 6, solo1, STREAM);
    assert(memcmp(mixed, solo1, sizeof(mixed)) == 0); /* deterministic */

    /* Broad regression fingerprint over pseudo-random register writes.
     * This is a golden hash, not an independent hardware oracle: it catches
     * unintended changes across all AUDC/AUDF/AUDV paths. */
    uint32_t state = 0x12345678u;
    uint64_t fingerprint = UINT64_C(14695981039346656037);
    tia_audio_init();
    for (int round = 0; round < 256; ++round) {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        unsigned reg = state % 6u;
        unsigned offset = reg == 0 ? AUDC0 - AUDC0 :
                          reg == 1 ? AUDF0 - AUDC0 :
                          reg == 2 ? AUDV0 - AUDC0 :
                          reg == 3 ? AUDC1 - AUDC0 :
                          reg == 4 ? AUDF1 - AUDC0 : AUDV1 - AUDC0;
        tia_audio_write(offset, (state >> 8) & 0x1Fu);
        for (int sample = 0; sample < 8; ++sample) {
            uint32_t value = tia_audio_mix();
            for (int byte = 0; byte < 4; ++byte) {
                fingerprint ^= (value >> (byte * 8)) & 0xFFu;
                fingerprint *= UINT64_C(1099511628211);
            }
        }
    }
    if (fingerprint != TIA_AUDIO_FINGERPRINT) {
        fprintf(stderr, "TIA audio fingerprint 0x%016llX (expected 0x%016llX)\n",
                (unsigned long long)fingerprint,
                (unsigned long long)TIA_AUDIO_FINGERPRINT);
        assert(0 && "TIA audio fingerprint changed");
    }

    puts("TIA audio state/divider smoke tests passed");
    return 0;
}
