/* Modified in this repository; see Git history for details. */
/* Dynarec block entry/exit trampolines. Blocks run with the register
 * allocation in dynarec.h (r4 = state, r5 = PC, r6 = A, r7 = X, r8 = Y,
 * r9 = SP, r10 = theRom, r11 = clk, r12 = beam_offset countdown) and
 * exit by jumping to dyn_exit, which syncs registers back to
 * a26_cpu_state and returns to the C dispatcher. */
	.syntax unified
	.thumb
	.section .iwram,"ax",%progbits
	.global dyn_enter
	.global dyn_exit
	.thumb_func
	.extern a26_cpu_state, theRom, beam_offset

	.equ ST_PC, 0
	.equ ST_A, 2
	.equ ST_X, 3
	.equ ST_Y, 4
	.equ ST_SP, 5
	.equ ST_CLK, 8

dyn_enter:
	push {r4-r7, lr}
	sub sp, #24
	str r0, [sp, #0]
	str r1, [sp, #4]
	mov r12, r8
	mov r0, r12
	str r0, [sp, #8]
	mov r12, r9
	mov r0, r12
	str r0, [sp, #12]
	mov r12, r10
	mov r0, r12
	str r0, [sp, #16]
	mov r12, r11
	mov r0, r12
	str r0, [sp, #20]
	ldr r4, =a26_cpu_state
	ldr r5, [sp, #4]
	ldrb r6, [r4, #ST_A]
	ldrb r7, [r4, #ST_X]
	ldrb r0, [r4, #ST_Y]
	mov r8, r0
	ldrb r0, [r4, #ST_SP]
	mov r9, r0
	ldr r0, =theRom
	mov r10, r0
	ldr r0, [r4, #ST_CLK]
	mov r11, r0
	ldr r0, =beam_offset
	ldr r1, [r0]
	mov r12, r1
	ldr r3, [sp, #0]
	mov pc, r3

	.thumb_func
dyn_exit:
	strh r5, [r4, #ST_PC]
	strb r6, [r4, #ST_A]
	strb r7, [r4, #ST_X]
	mov r0, r8
	strb r0, [r4, #ST_Y]
	mov r0, r9
	strb r0, [r4, #ST_SP]
	mov r0, r11
	str r0, [r4, #ST_CLK]
	mov r0, r12
	ldr r1, =beam_offset
	str r0, [r1]
	ldr r0, [sp, #8]
	mov r8, r0
	ldr r0, [sp, #12]
	mov r9, r0
	ldr r0, [sp, #16]
	mov r10, r0
	ldr r0, [sp, #20]
	mov r11, r0
	add sp, #24
	pop {r4-r7, pc}
