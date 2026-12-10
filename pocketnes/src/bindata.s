#include "equates.h"

	.global font
	.global fontpal
	.text
 .align
 .pool

@This is removed from memory after it's loaded in Multiboot builds (except for builds including Link Transfer)
#if MULTIBOOT && COMPY
 .section .rdata, "ax", %progbits
#else
 .section .append, "ax", %progbits
#endif


font:
	.incbin "../src/font2.lz77"
fontpal:
	.incbin "../src/fontpal.bin"

@The multiboot image is intentionally NOT embedded in the cartridge
@build (owner direction 2026-12-10, matching GamingFanboy365's layout):
@the 76KB image only pushed the appended ROM further into the cartridge
@window and broke its load on RAM-window flash carts.  The standalone
@multiboot build (Makefile_mb) is unaffected.
