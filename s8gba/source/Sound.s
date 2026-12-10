#ifdef __arm__

#include "Equates.h"
#include "Shared/gba_asm.h"
#include "SN76496/SN76496.i"

// Low (18157Hz) is 304, high (31536Hz) is 528
#define MIX_LEN (528)
#define PSGQ_SIZE (2048)	;@ Modified in this repository: DAC write queue entries

	.global soundMode
	.global SN76496_0

	.global soundInit
	.global soundReset
	.global soundSwapBuffers
	.global soundRender
	.global soundSetMuteGUI
	.global soundSetMuteGame
	.global SN76496_W
	.global GG_Stereo_W
	.global psgQueueReset
	.global gRenderMode

	.extern pauseEmulation

;@----------------------------------------------------------------------------
	.syntax unified
	.arm

	.section .ewram, "ax", %progbits
	.align 2
;@----------------------------------------------------------------------------
soundInit:
	.type soundInit STT_FUNC
;@----------------------------------------------------------------------------
	stmfd sp!,{r4-r5,lr}
	mov r5,#REG_BASE

;@	ldrh r0,[r5,#REG_SGBIAS]
;@	bic r0,r0,#0xc000			;@ Just change bits we know about.
;@	orr r0,r0,#0x8000			;@ PWM 7-bit 131.072kHz
;@	strh r0,[r5,#REG_SGBIAS]

	ldrb r4,soundMode
	cmp r4,#1					;@ If r4=0, no sound.

	movmi r0,#0
//	ldreq r0,=0x0b040000		;@ Stop all channels, output ratio=100% dsA.  use directsound A for L&R, timer 0
	ldreq r0,=0x9a0c0000		;@ use directsound A & B, timer 0
	str r0,[r5,#REG_SGCNT_L]

	moveq r0,#0x80
	strh r0,[r5,#REG_SGCNT_X]	;@ Sound master enable

	mov r0,#0					;@ Triangle reset
	str r0,[r5,#REG_SG3CNT_L]	;@ Sound3 disable, mute, write bank 0

								;@ Mixer channels
	strh r5,[r5,#REG_DMA1CNT_H]	;@ DMA1 stop, Left channel
	strh r5,[r5,#REG_DMA2CNT_H]	;@ DMA2 stop, Right channel
	add r2,r5,#REG_FIFO_A_L		;@ DMA1 destination..
	str r2,[r5,#REG_DMA1DAD]
	add r2,r5,#REG_FIFO_B_L		;@ DMA2 destination..
	str r2,[r5,#REG_DMA2DAD]
	ldr r2,pcmPtr0
	str r2,[r5,#REG_DMA1SAD]	;@ DMA1 src=..
	add r2,r2,#MIX_LEN*2
	str r2,[r5,#REG_DMA2SAD]	;@ DMA2 src=..

	ldr r0,=SN76496_0
	mov r1,#1
	bl sn76496SetMixrate		;@ Sound, 0=low, 1=high mixrate
	ldr r1,=3579545				;@ NTSC
//	ldr r1,=3546893				;@ PAL
	bl sn76496SetFrequency		;@ Sound, chip frequency
	ldr r1,=FREQTBL
	bl sn76496Init				;@ Sound


	cmp r4,#1					;@ If r4=0, no sound.

	mov r2,#0					;@ Timer 0 controls sample rate:
	str r2,[r5,#REG_TM0CNT_L]	;@ Stop timer 0
	ldreq r1,[r0,#mixRate]		;@ 924=Low, 532=High.
	rsbeq r2,r1,#0x810000		;@ Timer 0 on. Frequency = 0x1000000/r3 Hz
	streq r2,[r5,#REG_TM0CNT_L]

	ldmfd sp!,{r4-r5,lr}
	bx lr

;@----------------------------------------------------------------------------
soundReset:
;@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	ldr r1,=gMachine
	ldrb r1,[r1]
	cmp r1,#HW_SG1000
	cmpne r1,#HW_SGAC
	cmpne r1,#HW_SC3000
	cmpne r1,#HW_OMV
	cmpne r1,#HW_SG1000II	;@ ?
	cmpne r1,#HW_COLECO
	mov r0,#0					;@ SN76496 type
	movne r0,#1					;@ SMS chip type

	ldr r1,=SN76496_0
	bl sn76496Reset				;@ Sound
	bl psgQueueReset			;@ Modified in this repository: clear DAC queue/counters
	ldmfd sp!,{lr}
	bx lr

;@----------------------------------------------------------------------------
soundSetMuteGUI:
	.type   soundSetMuteGUI STT_FUNC
;@----------------------------------------------------------------------------
	ldr r1,=pauseEmulation		;@ Output silence when emulation paused.
	ldrb r0,[r1]
	strb r0,muteSoundGUI
	bx lr
;@----------------------------------------------------------------------------
soundSetMuteGame:			;@ For System E ?
;@----------------------------------------------------------------------------
	strb r0,muteSoundGame
	bx lr
;@----------------------------------------------------------------------------
soundSwapBuffers:
;@----------------------------------------------------------------------------
	ldrb r0,soundMode			;@ If r0=0, no sound.
	cmp r0,#0
	bxeq lr

	mov r1,#REG_BASE
	strh r1,[r1,#REG_DMA1CNT_H]	;@ DMA1 stop
	strh r1,[r1,#REG_DMA2CNT_H]	;@ DMA2 stop
	ldr r2,pcmPtr0
	str r2,[r1,#REG_DMA1SAD]	;@ DMA1 src=..
	add r0,r2,#MIX_LEN*2
	str r0,[r1,#REG_DMA2SAD]	;@ DMA2 src=..
	ldr r0,=0xB640				;@ noIRQ fifo 32bit repeat incsrc fixeddst
	strh r0,[r1,#REG_DMA1CNT_H]	;@ DMA1 go
	strh r0,[r1,#REG_DMA2CNT_H]	;@ DMA2 go

	ldr r1,pcmPtr1
	str r1,pcmPtr0
	str r2,pcmPtr1

	bx lr
;@----------------------------------------------------------------------------
;@----------------------------------------------------------------------------
;@ PSG DAC write queue (modified in this repository).
;@ Guest PSG writes are timestamped with the scanline cycle counter
;@ and applied by soundRender at their sample positions, so DAC
;@ playback (e.g. the SEGA chant) renders instead of collapsing to
;@ the last write of the frame. Queue entry (8 bytes):
;@   word0 = cycle stamp, word1 = value | (port<<8)  (0=PSG, 1=GG stereo)
;@----------------------------------------------------------------------------
;@----------------------------------------------------------------------------
psgEnqueue:				;@ in r0=value, r1=port (0=PSG, 1=stereo)
;@ preserves r0-r5,lr (callers: SN76496_W entry state r0=value)
;@----------------------------------------------------------------------------
	stmfd sp!,{r0-r5}
	ldr r2,=psgQState			;@ [head, tail, cycleCount] packed block
	ldmia r2,{r3-r5}			;@ r3=head r4=tail r5=cycleCount
	subs r4,r3,r4
	cmp r4,#PSGQ_SIZE-1
	bhs psgQFull
	ldr r2,=psgQueue
	mov r3,r3,lsl#3
	add r2,r2,r3
	str r5,[r2]					;@ stamp = cycleCount
	orr r0,r0,r1,lsl#8
	str r0,[r2,#4]
	ldr r2,=psgQHead
	ldr r3,[r2]
	add r3,r3,#1
	mov r3,r3,lsl#21
	mov r3,r3,lsr#21
	str r3,[r2]
	b psgQDone
psgQFull:
;@ queue full: apply immediately (keeps final state correct)
	ldr r2,=SN76496_0
	tst r1,#1
	bne psgQFullStereo
	mov r3,r0
	mov r0,r3
	ldr r1,=SN76496_0
	bl sn76496W
	b psgQDone
psgQFullStereo:
	mov r3,r0
	mov r0,r3
	ldr r1,=SN76496_0
	bl sn76496GGW
psgQDone:
	ldmfd sp!,{r0-r5}
	bx lr
;@----------------------------------------------------------------------------
psgQueueReset:
	mov r0,#0
	ldr r1,=psgQHead
	str r0,[r1]
	ldr r1,=psgQTail
	str r0,[r1]
	ldr r1,=psgCycleCount
	str r0,[r1]
	ldr r1,=psgRenderCycle
	str r0,[r1]
	bx lr
;@----------------------------------------------------------------------------
soundRender:
;@----------------------------------------------------------------------------
	;@ Update DMA buffer for PCM
	ldrb r0,soundMode			;@ If r0=0, no sound.
	cmp r0,#0
	bxeq lr

	ldrb r0,muteSound
	cmp r0,#0
	bne silenceMixEntry
;@ Modified: render in chunks, applying queued PSG writes at their
;@ sample positions. Timebase: half-cycles (2 per Z80 cycle).
;@ 31536 Hz from 3579545 Hz = 227 half-cycles per output sample.
;@ soundRender renders MIX_LEN(528) samples = 119856 half-cycles.
;@ Render time must never race guest time (menu pauses, mode switches):
;@ clamp it to the guest cycle counter at entry.
	ldr r0,=psgRenderCycle
	ldr r1,[r0]
	ldr r2,=psgCycleCount
	ldr r2,[r2]
	mov r2,r2,lsl#1
	cmp r1,r2
	movhi r1,r2
	str r1,[r0]
	stmfd sp!,{r4-r11,lr}
	ldr r4,pcmPtr0				;@ dest cursor (bytes)
	ldr r5,=119856				;@ half-cycles remaining this render
;@ Fast path: empty queue -> single mixer call (normal music cost).
	ldr r9,=psgQTail
	ldr r10,[r9]
	ldr r11,=psgQHead
	ldr r11,[r11]
	cmp r10,r11
	beq psgRenderRestEarly
	ldr r6,=psgRenderCycle
	ldr r7,[r6]					;@ render time (half-cycles)
	ldr r8,=SN76496_0
psgChunkLoop:
	cmp r5,#0
	ble psgRenderDone
	ldr r9,=psgQTail
	ldr r10,[r9]				;@ tail
	ldr r11,=psgQHead
	ldr r11,[r11]				;@ head
	cmp r10,r11
	beq psgRenderRest			;@ queue drained
;@ Coarse gate: if the oldest queued write is not due within this
;@ render's remaining span, render the rest in one call.
	ldr r3,=psgQueue
	mov r10,r10,lsl#3
	add r3,r3,r10
	ldr r11,[r3]				;@ write stamp (full cycles)
	mov r11,r11,lsl#1			;@ -> half-cycles
	subs r11,r11,r7				;@ delta to write (signed)
	bmi psgApplyWrite			;@ due/overdue: apply now
;@ samples before this write = delta / 227 (cap at remaining)
	cmp r11,r5
	movhi r11,r5
	mov r0,r11
	mov r1,#227
	bl psgDivMod				;@ r0 = samples
	cmp r0,#0
	beq psgApplyWrite
	mov r11,r0					;@ chunk samples
	mov r1,r11
	mov r0,r4
	mov r2,r8
	bl sn76496Mixer
	add r4,r4,r11,lsl#1			;@ dest += samples*2 (stereo 8-bit = 2 bytes/sample)
;@ advance = samples*227 = (s<<8)-(s<<5)+(s<<2)-s
	mov r10,r11,lsl#8
	mov r0,r11,lsl#5
	sub r10,r10,r0
	mov r0,r11,lsl#2
	add r10,r10,r0
	sub r10,r10,r11
	sub r5,r5,r10
	add r7,r7,r10
	b psgChunkLoop
psgRenderRest:
	mov r0,r5
	mov r1,#227
	bl psgDivMod				;@ r0 = samples left in this render
	mov r1,r0
	mov r0,r4
	mov r2,r8
	bl sn76496Mixer
	add r7,r7,r5
	mov r5,#0
	b psgRenderDone
psgRenderRestEarly:
	mov r1,#MIX_LEN
	mov r0,r4
	ldr r2,=SN76496_0
	bl sn76496Mixer
	ldr r6,=psgRenderCycle
	ldr r7,[r6]
	ldr r0,=119856
	add r7,r7,r0
	str r7,[r6]
	ldmfd sp!,{r4-r11,lr}
	bx lr
psgApplyWrite:
	ldr r11,[r3,#4]
	mov r0,r11
	and r0,r0,#0xFF
	mov r1,r8
	tst r11,#0x100
	bne psgApplyStereo
	bl sn76496W
	b psgWriteDone
psgApplyStereo:
	bl sn76496GGW
psgWriteDone:
	ldr r9,=psgQTail
	ldr r10,[r9]
	add r10,r10,#1
	mov r10,r10,lsl#21
	mov r10,r10,lsr#21
	str r10,[r9]
	b psgChunkLoop
psgRenderDone:
	str r7,[r6]
	ldmfd sp!,{r4-r11,lr}
	bx lr
;@----------------------------------------------------------------------------
psgDivMod:					;@ in r0=num, r1=den; out r0=num/den (num<2^31, den=227)
;@----------------------------------------------------------------------------
	mov r2,#0
psgDivL1:
	subs r0,r0,r1
	bmi psgDivL2
	add r2,r2,#1
	b psgDivL1
psgDivL2:
	mov r0,r2
	bx lr
silenceMixEntry:
	mov r1,#MIX_LEN
	ldr r0,pcmPtr0
	b silenceMix

;@----------------------------------------------------------------------------
silenceMix:					;@ r0=destination, r1=len
;@----------------------------------------------------------------------------
	mov r2,#0
silenceLoop:
	subs r1,r1,#4
	strpl r2,[r0,#MIX_LEN*2]
	strpl r2,[r0],#4
	bhi silenceLoop

	bx lr
;@----------------------------------------------------------------------------
GG_Stereo_W:
;@----------------------------------------------------------------------------
;@ Modified in this repository: enqueue with timestamp (see psgEnqueue).
;@ Performance mode applies immediately (published v1.1.9 behavior).
	ldr r1,=gRenderMode
	ldrb r1,[r1]
	cmp r1,#0
	ldreq r1,=SN76496_0
	beq sn76496GGW
	mov r1,#1
	b psgEnqueue
;@----------------------------------------------------------------------------
SN76496_W:
SN_0_W:
;@----------------------------------------------------------------------------
	ldr r1,=gRenderMode
	ldrb r1,[r1]
	cmp r1,#0
	ldreq r1,=SN76496_0
	beq sn76496W
	mov r1,#0
	b psgEnqueue

;@----------------------------------------------------------------------------
pcmPtr0:	.long WAVBUFFER
pcmPtr1:	.long WAVBUFFER+MIX_LEN

muteSound:
muteSoundGUI:
	.byte 0
muteSoundGame:
	.byte 0
	.space 2
soundMode:
	.byte 1
	.space 3

#ifdef NDS
	.section .sbss				;@ This is DTCM on NDS with devkitARM
#else
	.section .bss				;@ This is IWRAM on GBA with devkitARM
#endif
	.align 2
SN76496_0:
	.space snSize
;@ Modified in this repository: DAC write-queue state.
;@ Modified in this repository: Renderer mode (0=Performance, 1=Accurate).
;@ Accurate: timestamped DAC queue + pixel sprite collision/overflow.
;@ Performance: direct PSG writes + no sprite parser (v1.1.9 behavior).
gRenderMode:	.byte 0			;@ Performance is the default (owner direction)
	.space 3
psgQState:			;@ Modified in this repository: packed queue state block
psgQHead:	.long 0
psgQTail:	.long 0
	.global psgCycleCount
psgCycleCount:	.long 0
psgRenderCycle:	.long 0

#ifdef GBA
	.section .sbss				;@ This is EWRAM on GBA with devkitARM
#else
	.section .bss
#endif
	.align 2
FREQTBL:
	.space 1024*2
WAVBUFFER:
	.space MIX_LEN*2*2
psgQueue:			;@ Modified in this repository: DAC write queue (2048*8B)
	.space PSGQ_SIZE*8
;@----------------------------------------------------------------------------
	.end
#endif // __arm__
