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
	beq .Lcont
	b .Lexit
.Lcont:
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


/* ---- Group A: implied ops (no memory operand) ---- */
h_tax:	/* AA: X = A, NZ from A */
	movs r7, r6
	str r6, [r4, #ST_SIGN]
	str r6, [r4, #ST_ZERO]
	b h_a1
h_txa:	/* 8A: A = X, NZ from X */
	movs r6, r7
	str r7, [r4, #ST_SIGN]
	str r7, [r4, #ST_ZERO]
	b h_a1
h_tay:	/* A8: Y = A, NZ from A */
	mov r8, r6
	str r6, [r4, #ST_SIGN]
	str r6, [r4, #ST_ZERO]
	b h_a1
h_tya:	/* 98: A = Y, NZ from Y */
	mov r0, r8
	movs r6, r0
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	b h_a1
h_tsx:	/* BA: X = SP, NZ from SP */
	mov r7, r9
	str r7, [r4, #ST_SIGN]
	str r7, [r4, #ST_ZERO]
	b h_a1
h_txs:	/* 9A: SP = X, no flags */
	mov r9, r7
	b h_a1
h_inx:	/* E8: X++, NZ */
	adds r7, #1
	movs r0, #0xFF
	ands r7, r0
	str r7, [r4, #ST_SIGN]
	str r7, [r4, #ST_ZERO]
	b h_a1
h_iny:	/* C8: Y++, NZ */
	mov r0, r8
	adds r0, #1
	movs r1, #0xFF
	ands r0, r1
	mov r8, r0
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	b h_a1
h_dex:	/* CA: X--, NZ */
	movs r0, #0xFF
	subs r7, #1
	ands r7, r0
	str r7, [r4, #ST_SIGN]
	str r7, [r4, #ST_ZERO]
	b h_a1
h_dey:	/* 88: Y--, NZ */
	mov r0, r8
	subs r0, #1
	movs r1, #0xFF
	ands r0, r1
	mov r8, r0
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	b h_a1
h_clc:	/* 18: C = 0 */
	movs r0, #0
	str r0, [r4, #ST_CARRY]
	b h_a1
h_sec:	/* 38: C = 1 */
	movs r0, #1
	str r0, [r4, #ST_CARRY]
	b h_a1
h_cli:	/* 58: I = 0 */
	movs r0, #0
	str r0, [r4, #ST_INT]
	b h_a1
h_sei:	/* 78: I = 1 */
	movs r0, #1
	str r0, [r4, #ST_INT]
	b h_a1
h_cld:	/* D8: D = 0 */
	movs r0, #0
	str r0, [r4, #ST_DEC]
	b h_a1
h_sed:	/* F8: D = 1 */
	movs r0, #1
	str r0, [r4, #ST_DEC]
	b h_a1
h_clv:	/* B8: V = 0 */
	movs r0, #0
	str r0, [r4, #ST_OVF]
	b h_a1
h_nop:	/* EA: nothing */
	b h_a1
h_a1:	/* shared tail: PC++, clkcount = 2 */
	adds r5, #1
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	b .Lbottom


/* ---- Group B: relative branches ---- */
/* r0 = LOADEXEC(PC+1) (window fetch, no hotspot semantics as in C) */
h_fetch1:
	movs r0, r5
	adds r0, #1
	movs r1, r0
	lsls r1, #19
	bmi 1f
	mov r2, r11
	movs r1, #0x7F
	ands r0, r0, r1
	ldrb r0, [r2, r0]
	bx lr
1:	mov r2, r10
	ldr r1, =0xFFF
	ands r0, r0, r1
	ldrb r0, [r2, r0]
	bx lr
/* Taken path shared tail: r2 = sign-extended operand, r5 = PC (pre-add) */
h_branch_taken:
	adds r5, #2
	lsls r5, #16
	lsrs r5, #16
	movs r1, r5
	lsrs r1, #8
	lsls r2, #24
	asrs r2, #24
	adds r5, r2
	lsls r5, #16
	lsrs r5, #16
	movs r0, r5
	lsrs r0, #8
	cmp r0, r1
	beq 1f
	movs r0, #4
	b 2f
1:	movs r0, #3
2:	str r0, [r4, #ST_CLKC]
	b .Lbottom
h_branch_nt:
	adds r5, #2
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	b .Lbottom
h_bpl:	/* 10: sign clear */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_SIGN]
	movs r3, #0x80
	ands r1, r3
	bne h_branch_nt
	b h_branch_taken
h_bmi:	/* 30: sign set */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_SIGN]
	movs r3, #0x80
	ands r1, r3
	beq h_branch_nt
	b h_branch_taken
h_bvc:	/* 50: overflow clear */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_OVF]
	cmp r1, #0
	bne h_branch_nt
	b h_branch_taken
h_bvs:	/* 70: overflow set */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_OVF]
	cmp r1, #0
	beq h_branch_nt
	b h_branch_taken
h_bcc:	/* 90: carry clear */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_CARRY]
	cmp r1, #0
	bne h_branch_nt
	b h_branch_taken
h_bcs:	/* B0: carry set */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_CARRY]
	cmp r1, #0
	beq h_branch_nt
	b h_branch_taken
h_bne:	/* D0: zero clear (zero_result != 0) */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_ZERO]
	cmp r1, #0
	beq h_branch_nt
	b h_branch_taken
h_beq:	/* F0: zero set (zero_result == 0) */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_ZERO]
	cmp r1, #0
	bne h_branch_nt
	b h_branch_taken


/* ---- Group C: immediate loads/ALU/compare + accumulator shifts ---- */
/* NZ store tail: r0 = value (sign_result = zero_result = r0, as C) */
h_nz_tail:
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	b .Lbottom
h_lda_i:	/* A9 */
	bl h_fetch1
	movs r6, r0
	b h_nz_tail
h_ldx_i:	/* A2 */
	bl h_fetch1
	movs r7, r0
	b h_nz_tail
h_ldy_i:	/* A0 */
	bl h_fetch1
	mov r8, r0
	b h_nz_tail
h_ora_i:	/* 09 */
	bl h_fetch1
	orrs r6, r0
	movs r0, r6
	b h_nz_tail
h_and_i:	/* 29 */
	bl h_fetch1
	ands r6, r0
	movs r0, r6
	b h_nz_tail
h_eor_i:	/* 49 */
	bl h_fetch1
	eors r6, r0
	movs r0, r6
	b h_nz_tail
h_cmp_i:	/* C9: C = (A >= op) */
	bl h_fetch1
	cmp r6, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	subs r2, r6, r0
	str r1, [r4, #ST_CARRY]
	movs r0, r2
	str r2, [r4, #ST_SIGN]
	movs r1, #0xFF
	ands r2, r1
	movs r0, r2
	b h_nz_tail
h_cpx_i:	/* E0: C = (X >= op) */
	bl h_fetch1
	cmp r7, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	subs r2, r7, r0
	str r1, [r4, #ST_CARRY]
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	b h_nz_tail
h_cpy_i:	/* C0: C = (Y >= op) */
	bl h_fetch1
	mov r1, r8
	cmp r1, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	mov r2, r8
	subs r2, r0
	str r1, [r4, #ST_CARRY]
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	b h_nz_tail
h_asl_a:	/* 0A */
	movs r1, r6
	lsrs r2, r1, #7
	str r2, [r4, #ST_CARRY]
	lsls r1, #1
	movs r2, #0xFF
	ands r1, r2
	movs r6, r1
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #1
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	b .Lbottom
h_lsr_a:	/* 4A */
	movs r2, r6
	movs r0, #1
	ands r2, r0
	str r2, [r4, #ST_CARRY]
	lsrs r6, #1
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #1
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	b .Lbottom
h_rol_a:	/* 2A */
	movs r1, r6
	lsls r1, #1
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	adds r1, #1
1:	cmp r1, #0xFF
	bls 1f
	movs r2, #1
	b 2f
1:	movs r2, #0
2:	str r2, [r4, #ST_CARRY]
	movs r2, #0xFF
	ands r1, r2
	movs r6, r1
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #1
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	b .Lbottom
h_ror_a:	/* 6A */
	movs r1, r6
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	movs r2, #1
	lsls r2, #8
	orrs r1, r2
1:	movs r3, r1
	movs r2, #1
	ands r3, r2
	str r3, [r4, #ST_CARRY]
	lsrs r1, #1
	movs r6, r1
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #1
	movs r0, #2
	str r0, [r4, #ST_CLKC]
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
	.word slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word slow_stub,h_ora_i,h_asl_a,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_bpl,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_clc,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word slow_stub,h_and_i,h_rol_a,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_bmi,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_sec,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word slow_stub,h_eor_i,h_lsr_a,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_bvc,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_cli,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word slow_stub,slow_stub,h_ror_a,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_bvs,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_sei,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_dey,slow_stub,h_txa,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_bcc,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_tya,slow_stub,h_txs,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_ldy_i,slow_stub,h_ldx_i,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_tay,h_lda_i,h_tax,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_bcs,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_clv,slow_stub,h_tsx,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_cpy_i,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_iny,h_cmp_i,h_dex,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_bne,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_cld,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_cpx_i,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_inx,slow_stub,h_nop,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_beq,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
	.word h_sed,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub,slow_stub
asm_menu_poll:
	.word 0
