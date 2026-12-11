#include "../2600gba/tia_audio.c"
#include <assert.h>
#include <stdio.h>

struct resource app_data;
CLOCK clk;

int main(void) {
    assert(tia_audio_next_mode(A26_AUDIO_OFF) == A26_AUDIO_PSG);
    assert(tia_audio_next_mode(A26_AUDIO_PSG) == A26_AUDIO_PCM);
    assert(tia_audio_next_mode(A26_AUDIO_PCM) == A26_AUDIO_OFF);
    assert(tia_audio_next_mode(99) == A26_AUDIO_OFF);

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
    assert(psg_volume_control_address(0) == 0x04000062u);
    assert(psg_volume_control_address(1) == 0x04000068u);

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
