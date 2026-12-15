/* Modified in this repository; see Git history for details. */
/* Assembly threaded interpreter core for the 6507 (see HANDOFF.md).
 *
 * Registers: r4 = &a26_cpu_state, r5 = PC, r6 = A, r7 = X, r8 = Y,
 * r9 = SP, r10 = theRom, r11 = theRam. Flags and clocks stay in the
 * memory struct at the same offsets the C core used, so harness gate
 * sampling (which reads PC/clocks/registers from IWRAM) sees baseline
 * values: registers sync to memory at every loop head and PC before
 * every decWrite call; clkcount is stored by handlers at the same
 * source points the C cases assigned it. */
	.syntax unified
	.thumb
	.section .iwram,"ax",%progbits
	.global mainloop
	.thumb_func
	.extern init_hardware, tv_on, do_screen, atari_menu
	.extern exec_slow_op, load_exec_operand, decRead, decWrite, hotspot_fetch
	.extern a26_cpu_state, theRom, theRam, beam_offset, beam_origin

/* a26_cpu_state offsets */
	.equ ST_PC, 0
	.equ ST_A, 2
	.equ ST_X, 3
	.equ ST_Y, 4
	.equ ST_SP, 5
	.equ ST_CLK, 8
	.equ ST_CLKC, 12
	.equ ST_ZERO, 16
	.equ ST_SIGN, 20
	.equ ST_CARRY, 24
	.equ ST_OVF, 28
	.equ ST_DEC, 32
	.equ ST_BRK, 36
	.equ ST_INT, 40

mainloop:
	push {r4-r7, lr}
	sub sp, #16
	mov r12, r8
	mov r0, r12
	str r0, [sp, #0]
	mov r12, r9
	mov r0, r12
	str r0, [sp, #4]
	mov r12, r10
	mov r0, r12
	str r0, [sp, #8]
	mov r12, r11
	mov r0, r12
	str r0, [sp, #12]
	bl init_hardware
	bl tv_on
	ldr r4, =a26_cpu_state
	movs r0, #1
	str r0, [r4, #ST_ZERO]
	movs r0, #0
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_CARRY]
	str r0, [r4, #ST_OVF]
	str r0, [r4, #ST_DEC]
	str r0, [r4, #ST_BRK]
	str r0, [r4, #ST_INT]
	movs r0, #0xFF
	strb r0, [r4, #ST_SP]
	ldrh r5, [r4, #ST_PC]
	ldrb r6, [r4, #ST_A]
	ldrb r7, [r4, #ST_X]
	ldrb r0, [r4, #ST_Y]
	mov r8, r0
	ldrb r0, [r4, #ST_SP]
	mov r9, r0
	ldr r0, =theRom
	mov r10, r0
	ldr r0, =theRam
	mov r11, r0
	ldr r0, =asm_menu_poll
	movs r1, #0
	str r1, [r0]
	b .Lhead

.Lhead:
	strh r5, [r4, #ST_PC]
	strb r6, [r4, #ST_A]
	strb r7, [r4, #ST_X]
	mov r0, r8
	strb r0, [r4, #ST_Y]
	mov r0, r9
	strb r0, [r4, #ST_SP]
	ldr r1, =beam_offset
	ldr r0, [r1]
	ldr r2, [r4, #ST_CLKC]
	movs r3, r2
	lsls r3, #1
	adds r2, r2, r3
	adds r0, r0, r2
	cmp r0, #0
	blt .Lfast
	ldr r2, =beam_origin
	ldr r2, [r2]
	cmp r2, #0
	bge .Lmenu_keys
	ldr r2, =asm_menu_poll
	ldr r3, [r2]
	adds r3, #1
	str r3, [r2]
	movs r1, #63
	ands r3, r3, r1
	bne .Ldo_screen
.Lmenu_keys:
	ldr r0, =0x04000130
	ldr r0, [r0]
	mvns r0, r0
	movs r1, #0x80
	lsls r1, #2
	tst r0, r1
	beq .Ldo_screen
	bl atari_menu
	cmp r0, #0
	bne .Lexit
.Ldo_screen:
	ldr r0, [r4, #ST_CLKC]
	bl do_screen
	b .Lfetch
.Lfast:
	ldr r1, =beam_offset
	str r0, [r1]
.Lfetch:
	movs r1, r5
	movs r0, #0xFF
	lsls r0, #5
	ands r1, r0
	cmp r1, r0
	beq .Lfetch_hotspot
	movs r0, r5
	movs r1, r0
	lsls r1, #19
	bpl .Lfetch_ram
	mov r2, r10
	ldr r1, =0xFFF
	ands r0, r0, r1
	ldrb r3, [r2, r0]
	b .Ldispatch
.Lfetch_ram:
	mov r2, r11
	movs r1, #0x7F
	ands r0, r0, r1
	ldrb r3, [r2, r0]
.Lfetch_hotspot:
	movs r0, r5
	ldr r1, =0xFFF
	ands r0, r0, r1
	bl hotspot_fetch
	movs r3, r0
.Ldispatch:
	movs r0, r3
	lsls r0, #2
	ldr r1, =asm_dispatch
	ldr r1, [r1, r0]
	mov pc, r1

/* Slow path: sync already done at head; run one C instruction. */
slow_stub:
	movs r0, r3
	bl exec_slow_op
	ldrh r5, [r4, #ST_PC]
	ldrb r6, [r4, #ST_A]
	ldrb r7, [r4, #ST_X]
	ldrb r0, [r4, #ST_Y]
	mov r8, r0
	ldrb r0, [r4, #ST_SP]
	mov r9, r0
	b .Lbottom

.Lbottom:
	ldr r0, [r4, #ST_CLKC]
	ldr r1, [r4, #ST_CLK]
	adds r1, r1, r0
	str r1, [r4, #ST_CLK]
	b .Lhead

.Lexit:
	ldr r0, [sp, #12]
	mov r11, r0
	ldr r0, [sp, #8]
	mov r10, r0
	ldr r0, [sp, #4]
	mov r9, r0
	ldr r0, [sp, #0]
	mov r8, r0
	add sp, #16
	pop {r4-r7, pc}

	.ltorg

	.section .data,"aw",%progbits
	.align 2
asm_dispatch:
	.rept 256
	.word slow_stub
	.endr
asm_menu_poll:
	.word 0
