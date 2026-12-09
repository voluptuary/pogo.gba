/* SPDX-License-Identifier: GPL-2.0-or-later */
/* PCEAdvance PogoShell plugin: DSSMM kernel return paths, adapted
 * from gbavid/plugin/main.c in this repository (SuperCard return
 * stub with firmware-NOR remap fallback, EZ-Flash kernel trampoline).
 * Modified in this repository; see Git history for details. */
#include <stdint.h>
#include "cart_io.h"

#define REG_SOUNDCNT_L (*(volatile uint16_t *)0x04000080)
#define REG_SOUNDCNT_H (*(volatile uint16_t *)0x04000082)
#define REG_SOUNDCNT_X (*(volatile uint16_t *)0x04000084)
#define REG_DMA1CNT (*(volatile uint32_t *)0x040000C4)
#define REG_DMA2CNT (*(volatile uint32_t *)0x040000CC)
#define REG_DMA3CNT (*(volatile uint32_t *)0x040000D4)
#define VRAM_FB ((uint16_t *)0x06000000)

__attribute__((section(".iwram"), target("arm"), noinline))
static void ez_return_to_kernel(void)
{
    volatile uint16_t *reg16;
    reg16 = (volatile uint16_t *)0x04000208; *reg16 = 0;      /* IME */
    reg16 = (volatile uint16_t *)0x04000200; *reg16 = 0;      /* IE */
    reg16 = (volatile uint16_t *)0x040000BA; *reg16 = 0;      /* DMA0CNT_H */
    reg16 = (volatile uint16_t *)0x040000C6; *reg16 = 0;      /* DMA1CNT_H */
    reg16 = (volatile uint16_t *)0x040000D2; *reg16 = 0;      /* DMA2CNT_H */
    reg16 = (volatile uint16_t *)0x040000DE; *reg16 = 0;      /* DMA3CNT_H */
    reg16 = (volatile uint16_t *)0x09FE0000; *reg16 = 0xD200;
    reg16 = (volatile uint16_t *)0x08000000; *reg16 = 0x1500;
    reg16 = (volatile uint16_t *)0x08020000; *reg16 = 0xD200;
    reg16 = (volatile uint16_t *)0x08040000; *reg16 = 0x1500;
    reg16 = (volatile uint16_t *)0x09880000; *reg16 = 0x8002; /* kernel page */
    reg16 = (volatile uint16_t *)0x09FC0000; *reg16 = 0x1500;
    ((void (*)(void))0x08000000)();
    for (;;) {}
}

__attribute__((section(".iwram"), target("arm"), noinline))
static void sc_return_via_firmware_map(void)
{
    volatile uint16_t *reg16;
    reg16 = (volatile uint16_t *)0x04000208; *reg16 = 0;      /* IME */
    reg16 = (volatile uint16_t *)0x04000200; *reg16 = 0;      /* IE */
    reg16 = (volatile uint16_t *)0x040000BA; *reg16 = 0;      /* DMA0CNT_H */
    reg16 = (volatile uint16_t *)0x040000C6; *reg16 = 0;      /* DMA1CNT_H */
    reg16 = (volatile uint16_t *)0x040000D2; *reg16 = 0;      /* DMA2CNT_H */
    reg16 = (volatile uint16_t *)0x040000DE; *reg16 = 0;      /* DMA3CNT_H */
    reg16 = (volatile uint16_t *)0x09FFFFFE;                  /* SC mode register */
    *reg16 = 0xA55A; *reg16 = 0xA55A;
    *reg16 = 0x0000; *reg16 = 0x0000;
    ((void (*)(void))0x08000000)();
    for (;;) {}
}

void pce_exit(void)
{
    int i;
    /* Silence PSG/DirectSound mixing the emulator may have running. */
    REG_DMA1CNT = 0;
    REG_DMA2CNT = 0;
    REG_DMA3CNT = 0;
    REG_SOUNDCNT_L = 0;
    REG_SOUNDCNT_H = 0;
    REG_SOUNDCNT_X = 0;
    {
        const volatile uint32_t *image = (const volatile uint32_t *)0x09800000;
        const volatile uint32_t *stub = (const volatile uint32_t *)0x09a00000;
        uint32_t size = image[0xcc / 4];
        if (image[0xa0 / 4] == 0x45505553 && image[0xa4 / 4] == 0x00574652 &&
            size >= 256 && size <= 0x200000 && !(size & 511) && stub[1] == 0x54525344)
            ((void (*)(void))0x09a00000)();
    }
    if (cart_kind == CART_EZFO || cart_kind == CART_EZFO_NO_CARD ||
        (cart_kind == CART_UNKNOWN &&
         (cart_detect() == CART_EZFO || cart_detect() == CART_EZFO_NO_CARD)))
        ez_return_to_kernel();
    if (cart_kind == CART_SUPERCARD ||
        (cart_kind == CART_UNKNOWN && cart_detect() == CART_SUPERCARD))
        sc_return_via_firmware_map();
    for (i = 0; i < 240 * 160; i++) VRAM_FB[i] = 0;
    for (;;) {}
}
