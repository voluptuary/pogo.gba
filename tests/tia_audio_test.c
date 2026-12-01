#include "../a26/tia_audio.c"
#include <assert.h>
#include <stdio.h>

struct resource app_data;
CLOCK clk;

int main(void) {
    tia_audio_set_mode(A26_AUDIO_PCM);
    assert(tia_audio_mix() == 0);

    tia_audio_write(AUDV0, 8);
    assert(tia_audio_mix() == 8);

    tia_audio_write(AUDV0, 0);
    assert(tia_audio_mix() == 0);

    tia_audio_init();
    tia_audio_write(AUDF0, 1);
    tia_audio_write(AUDV0, 15);
    unsigned first = tia_audio_mix();
    unsigned second = tia_audio_mix();
    assert(first <= 15);
    assert(second <= 15);

    tia_audio_write(AUDF1, 3);
    tia_audio_write(AUDV1, 7);
    assert(tia_audio_mix() <= 22);

    tia_audio_init();
    tia_audio_write(AUDC0, 0);
    tia_audio_write(AUDV0, 12);
    assert(tia_audio_mix() == 12);

    tia_audio_init();
    tia_audio_write(AUDC0, 12);
    tia_audio_write(AUDF0, 1);
    tia_audio_write(AUDV0, 10);
    for (unsigned i = 0; i < 20; ++i)
        (void)tia_audio_mix();

    assert(direct_sample(0) == 0);
    assert(direct_sample(15) == 60);
    assert(direct_sample(-15) == 0xC4);
    assert(psg_volume(0) == 0);
    assert(psg_volume(7) == 14);
    assert(psg_volume(8) == 15);
    assert(psg_volume(15) == 15);

    tia_audio_set_mode(A26_AUDIO_PCM);
    tia_audio_refill();
    assert(tia_fifo_ring[1][0] == 0);

    tia_audio_write(AUDC0, 4);
    tia_audio_write(AUDV0, 15);
    tia_audio_refill();
    assert((tia_fifo_ring[0][0] & 0xFFu) == 0x3Cu);
    assert(((tia_fifo_ring[0][0] >> 8) & 0xFFu) == 0xC4u);

    puts("TIA audio state/divider smoke tests passed");
    return 0;
}
