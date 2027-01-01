#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static volatile uint16_t regs[0x100 / 2];
#define PSG_REG(offset) regs[(offset) / 2]
#include "../2600gba/tia_audio.c"
#include "../2600gba/address.h"

struct resource app_data;

int main(void) {
    assert(tia_audio_next_mode(A26_AUDIO_OFF) == A26_AUDIO_PSG);
    assert(tia_audio_next_mode(A26_AUDIO_PSG) == A26_AUDIO_OFF);
    assert(tia_audio_next_mode(99) == A26_AUDIO_OFF);
    tia_audio_select_mode(1);
    assert(app_data.audio == A26_AUDIO_OFF);
    tia_audio_init();
    assert(PSG_REG(0x84) == 0);
    tia_audio_write(AUDC0 - AUDC0, 0x14);
    tia_audio_write(AUDF0 - AUDC0, 0x20);
    tia_audio_write(AUDV0 - AUDC0, 0x1a);
    tia_audio_select_mode(A26_AUDIO_PSG);
    assert(PSG_REG(0x84) == 0);
    tia_audio_resume();
    assert(PSG_REG(0x84) == 0x80 && PSG_REG(0x82) == 1);
    assert(PSG_REG(0x80) == 0x1177);
    assert(PSG_REG(0x62) == 0xa080 && PSG_REG(0x64) == 0x87f8);
    tia_audio_write(AUDF0 - AUDC0, 1);
    assert(PSG_REG(0x64) == 0x07ef);

    tia_audio_write(AUDC1 - AUDC0, 12);
    tia_audio_write(AUDV1 - AUDC0, 6);
    assert(PSG_REG(0x68) == 0x6080 && PSG_REG(0x6c) == 0x87e7);
    assert(PSG_REG(0x80) == 0x3377);
    tia_audio_write(AUDC1 - AUDC0, 9);
    assert(PSG_REG(0x80) == 0x9977 && PSG_REG(0x78) == 0x6080);
    tia_audio_write(AUDC0 - AUDC0, 8);
    assert(PSG_REG(0x80) == 0xaa77 && PSG_REG(0x78) == 0xa080);
    assert(PSG_REG(0x7c) == 0x8024);
    tia_audio_write(AUDV0 - AUDC0, 0);
    assert(PSG_REG(0x80) == 0x8877 && PSG_REG(0x78) == 0x6080);
    tia_audio_suspend();
    assert(PSG_REG(0x84) == 0 && PSG_REG(0x80) == 0);
    tia_audio_resume();
    assert(PSG_REG(0x80) == 0x8877);
    tia_audio_write(AUDV1 - AUDC0, 0);
    assert(PSG_REG(0x80) == 0x0077);
    tia_audio_suspend();
    tia_audio_select_mode(A26_AUDIO_OFF);
    tia_audio_resume();
    assert(PSG_REG(0x84) == 0 && PSG_REG(0x80) == 0);
    puts("TIA PSG pitch, routing, noise priority and mute/resume passed");
    return 0;
}
