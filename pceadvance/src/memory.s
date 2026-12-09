@ Modified in this repository: converted from ARM SDT assembly to
@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).
	.syntax unified
	.arm

	.include "equates.h"
	.include "h6280.h"
	.include "vdc.h"

	.global void
	.global empty_R
	.global empty_W
	.global empty_IO_W
	.global ram_R
	.global ram_W
	.global sram_R
	.global sram_W
	.global cdram_W
	.global scdram_W
	.global rom_R0
	.global rom_W
	.global bytecopy_
	.global memset_
	.global memorr_
 @ ----------------------------------------------------------------------------
	.section .text,"ax",%progbits
 @ ----------------------------------------------------------------------------
 @ ----------------------------------------------------------------------------
	.type bytecopy_,%function
bytecopy_: @ void bytecopy(u8 *dst,u8 *src,int count)
 @ ----------------------------------------------------------------------------
	subs r2,r2,#1
	ldrplb r3,[r1,r2]
	strplb r3,[r0,r2]
	bhi bytecopy_
	bx lr

 @ ----------------------------------------------------------------------------
	.type empty_R,%function
empty_R: @ read bad address (error)
 @ ----------------------------------------------------------------------------
	.if DEBUG
	mov r0,addy
	mov r1,#0
	b debug_
	.endif

	.type void,%function
void: @ - - - - - - - - -empty function
	mov r11,r11 @ No$GBA debugg
	mov r0,#0xff @ seems to be the standard on PCE
	mov pc,lr
 @ ----------------------------------------------------------------------------
	.type empty_W,%function
empty_W: @ write bad address (error)
 @ ----------------------------------------------------------------------------
	.if DEBUG
	mov r0,addy
	mov r1,#0
	b debug_
	.else
	mov r11,r11 @ No$GBA debugg
	mov pc,lr
	.endif
 @ ----------------------------------------------------------------------------
	.type empty_IO_W,%function
empty_IO_W: @ write bad IO address (error)
 @ ----------------------------------------------------------------------------
 @ 		mov r11,r11			;No$GBA debugg
	mov pc,lr
 @ ----------------------------------------------------------------------------
	.type rom_W,%function
rom_W: @ write ROM address (SF2 needs this)
 @ ----------------------------------------------------------------------------
	mov r11,r11 @ No$GBA debugg
	ldr r1,[globalptr,#1348] @ rommask=romsize-1
	cmp r1,#0x80
	ldr r1,=0x1ffc
	ldr r2,=0x1ff0
	and r1,r1,addy
	cmppl r1,r2
	andeq r1,addy,#3
	ldreq r2,=SF2Mapper
	streq r1,[r2]
	mov pc,lr


 @ ----------------------------------------------------------------------------
	.section .iwram.wram_code2,"ax",%progbits
 @ ----------------------------------------------------------------------------
	.type ram_R,%function
ram_R: @ ram read ($0000-$1FFF)
 @ ----------------------------------------------------------------------------
	bic r1,addy,#0xfe000
	ldrb r0,[pce_zpage,r1]
	mov pc,lr
 @ ----------------------------------------------------------------------------
	.type ram_W,%function
ram_W: @ ram write ($0000-$1FFF)
 @ ----------------------------------------------------------------------------
	bic r1,addy,#0xfe000
	strb r0,[pce_zpage,r1]
	mov pc,lr
 @ ----------------------------------------------------------------------------
	.type rom_R0,%function
rom_R0: @ rom read
 @ ----------------------------------------------------------------------------
	ldr r1,[globalptr,#1088]
	ldrb r0,[r1,addy]
	mov pc,lr
 @ ----------------------------------------------------------------------------
rom_R1: @ rom read
 @ ----------------------------------------------------------------------------
	ldr r1,[globalptr,#1092]
	ldrb r0,[r1,addy]
	mov pc,lr
 @ ----------------------------------------------------------------------------
rom_R2: @ rom read
 @ ----------------------------------------------------------------------------
	ldr r1,[globalptr,#1096]
	ldrb r0,[r1,addy]
	mov pc,lr
 @ ----------------------------------------------------------------------------
rom_R3: @ rom read
 @ ----------------------------------------------------------------------------
	ldr r1,[globalptr,#1100]
	ldrb r0,[r1,addy]
	mov pc,lr
 @ ----------------------------------------------------------------------------
rom_R4: @ rom read
 @ ----------------------------------------------------------------------------
	ldr r1,[globalptr,#1104]
	ldrb r0,[r1,addy]
	mov pc,lr
 @ ----------------------------------------------------------------------------
rom_R5: @ rom read
 @ ----------------------------------------------------------------------------
	ldr r1,[globalptr,#1108]
	ldrb r0,[r1,addy]
	mov pc,lr
 @ ----------------------------------------------------------------------------
rom_R6: @ rom read
 @ ----------------------------------------------------------------------------
	ldr r1,[globalptr,#1112]
	ldrb r0,[r1,addy]
	mov pc,lr
 @ ----------------------------------------------------------------------------
rom_R7: @ rom read
 @ ----------------------------------------------------------------------------
	ldr r1,[globalptr,#1116]
	ldrb r0,[r1,addy]
	mov pc,lr
 @ ----------------------------------------------------------------------------
 @ rom_R	;rom read
 @ ----------------------------------------------------------------------------
 @ 	adr r2,memmap_tbl
 @ 	ldr r1,[r2,r1,lsr#11]	;r1=addy & 0xe000
 @ 	ldrb r0,[r1,addy]
 @ 	mov pc,lr
 @ ----------------------------------------------------------------------------
	.type cdram_W,%function
cdram_W: @ CD Ram write
 @ ----------------------------------------------------------------------------
	add r2,globalptr,#1088
	ldr r1,[r2,r1,lsr#11] @ r1=addy & 0xe000
	strb r0,[r1,addy]
	mov pc,lr
 @ ----------------------------------------------------------------------------
	.type scdram_W,%function
scdram_W: @ Super-CD Ram write
 @ ----------------------------------------------------------------------------
	and r0,r0,#0xFF @ ROL & ASL can set bit 8 of r0.
	add r2,globalptr,#1088
	ldr r1,[r2,r1,lsr#11] @ r1=addy & 0xe000
	eor r2,addy,#1 @ switch lowest bit
	ldrb r2,[r1,r2]
	tst addy,#1
	orreq r0,r0,r2,lsl#8
	orrne r0,r2,r0,lsl#8
	bic r2,addy,#1
	strh r0,[r1,r2]
	mov pc,lr
 @ ----------------------------------------------------------------------------
	.type sram_R,%function
sram_R: @ sram read
 @ ----------------------------------------------------------------------------
	bic r1,addy,#0xfe000
	mov r0,#AGB_SRAM
	ldrb r0,[r0,r1]
	ldrb r1,[globalptr,#1319]
	cmp r1,#0
	moveq r0,#0xff

	mov pc,lr
 @ ----------------------------------------------------------------------------
	.type sram_W,%function
sram_W: @ sram write
 @ ----------------------------------------------------------------------------
	ldrb r1,[globalptr,#1319]
	cmp r1,#0

	bicne r2,addy,#0xfe000
	orrne r1,r2,#AGB_SRAM @ r1=e000000+
	strneb r0,[r1]
	mov pc,lr
 @ ----------------------------------------------------------------------------
 @ Modified in this repository: memset_/memorr_ stay in rom_code
 @ (ROM): ROM-resident callers (vdc_init, chrfinish setup) use bl,
 @ which cannot reach IWRAM. The dispatch trampolines above
 @ (ram_R/W, rom_R0-7, cdram/scdram/sram) moved to IWRAM by
 @ removing the memory.s wram_code2->ROM converter override.
	.section .text,"ax",%progbits
	.type memset_,%function
memset_: @ r0=dest r1=data r2=word count
 @ 	exit with r0 & r1 unchanged, r2=0
 @ ----------------------------------------------------------------------------
	subs r2,r2,#1
	strpl r1,[r0,r2,lsl#2]
	bhi memset_
	bx lr
 @ ----------------------------------------------------------------------------
	.type memorr_,%function
memorr_: @ r0=dest r1=data r2=word count
 @ 	exit with r0 & r1 unchanged, r2=0, r3 trashed
 @ ----------------------------------------------------------------------------
	subs r2,r2,#1
	ldrpl r3,[r0,r2,lsl#2]
	orrpl r3,r3,r1
	strpl r3,[r0,r2,lsl#2]
	bhi memorr_
	bx lr
 @ ----------------------------------------------------------------------------
