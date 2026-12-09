@ Modified in this repository: converted from ARM SDT assembly to
@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).
	.syntax unified
	.arm
	.include "equates.h"
	.include "io.h"
	.include "memory.h"

	.global CD_reset_
	.global CDROM_R
	.global CDROM_W
	.global updatecdrom
	.global cdirqreq
	.global TGCD_D_Header
	.global TGCD_M_Header

	.macro vbadebugg
 @ 	swi 0xFF0000		;!!!!!!! Doesn't work on hardware !!!!!!!
	.endm

	.section .text,"ax",%progbits @ -- - - - - - - - - - - - - - - - - - - - - -

 @ ----------------------------------------------------------------------------
	.type CD_reset_,%function
CD_reset_:
 @ ----------------------------------------------------------------------------

	mov r0,#0
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=cdirqmask
	strb r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=cdaudioplaying
	strb r0,[r2]
	ldmfd sp!,{r2}

	mov r3,lr
	ldr r1,[globalptr,#1356]
	ldrb r0,[r1,#12] @ Last Track
	bl Track2LBA
	mov r0,r0,lsl#2 @ 2 extra bits for the cd frame vs gba frame.
	stmfd sp!,{r2}
	ldr r2,=sectorend
	str r0,[r2]
	ldmfd sp!,{r2}

	bx r3
 @ ----------------------------------------------------------------------------
	.type updatecdrom,%function
updatecdrom: @ called every frame
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=cdaudioplaying
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	tst r0,#0xff
	stmfd sp!,{r2}
	ldreq r2,=amplitude
	streq r0,[r2]
	ldmfd sp!,{r2}
	beq NoCDEnd
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	orr r0,r0,#0x10 @ Set Sub Q-Channel ready.
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	strb r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=amplitude
	ldr r0,[r2]
	ldmfd sp!,{r2}
	adds r0,r0,r0,lsr#1
	addeq r0,r0,#0x45000
	stmfd sp!,{r2}
	ldr r2,=amplitude
	str r0,[r2]
	ldmfd sp!,{r2}

	stmfd sp!,{r2}
	ldr r2,=sectorptr
	ldr r0,[r2]
	ldmfd sp!,{r2}
	add r0,r0,#5
	stmfd sp!,{r2}
	ldr r2,=sectorptr
	str r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=sectorend
	ldr r1,[r2]
	ldmfd sp!,{r2}
	cmp r0,r1
	bmi NoCDEnd

 @ 	mov r11,r11				;No$GBA Debugg
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	orr r0,r0,#0x20 @ CD Audio finnished playing
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov r0,#0
	stmfd sp!,{r2}
	ldr r2,=cdaudioplaying
	strb r0,[r2]
	ldmfd sp!,{r2}

NoCDEnd:
	stmfd sp!,{r2}
	ldr r2,=adplaytime
	ldr r0,[r2]
	ldmfd sp!,{r2}
	cmp r0,#0
	stmfd sp!,{r2}
	ldr r2,=adpcmrate
	ldrb r1,[r2]
	ldmfd sp!,{r2}
	subpls r0,r0,r1
	stmfd sp!,{r2}
	ldr r2,=adplaytime
	str r0,[r2]
	ldmfd sp!,{r2}
 @ 	bxcs lr
	bcs Check_CD_IRQ
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	orr r0,r0,#0x08 @ ADPCM finnished playing
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	strb r0,[r2]
	ldmfd sp!,{r2}

 @ ----------------------------------------------------------------------------
Check_CD_IRQ: @ don't use r0 as it may be used as return data.
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r1}
	ldr r1,=cdirqmask
	ldrb r2,[r1]
	ldmfd sp!,{r1}
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r1,[r2]
	ldmfd sp!,{r2}
	ands r2,r2,r1
	ldrb r1,[globalptr,#1315]
	bic r1,r1,#1 @ clear CD IRQ
	orrne r1,r1,#1 @ set CD IRQ if appropriate
	strb r1,[globalptr,#1315]

	bx lr
 @ ----------------------------------------------------------------------------
	.type CDROM_R,%function
CDROM_R:
 @ ----------------------------------------------------------------------------
	tst addy,#0x7F0
	andeq r1,addy,#0x0F
	ldreq pc,[pc,r1,lsl#2]
	b more_CD_R @ anything else than 0x1800-0x180f
 @ ---------------------------
cd_read_tbl:
.word CD00_R @ CDC status
.word CD01_R @ CDC command / status / data
.word CD02_R @ ADPCM / CD control
.word CD03_R @ BRAM lock / CD status
.word CD04_R @ CD reset
.word CD05_R @ Convert PCM data / PCM data
.word CD06_R @ PCM data
.word CD07_R @ BRAM unlock / CD status
.word CD08_R @ ADPCM address (LSB) / CD data
.word CD09_R @ ADPCM address (MSB)
.word CD0A_R @ ADPCM RAM data port
.word CD0B_R @ ADPCM DMA control
.word CD0C_R @ ADPCM status
.word CD0D_R @ ADPCM address control
.word CD0E_R @ ADPCM playback rate
.word CD0F_R @ ADPCM and CD audio fade timer
 @ ----------------------------------------------------------------------------
more_CD_R:
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	ldr r0,[globalptr,#1364] @ EZ3 PSRAM
	cmp r0,#0
	beq empty_R
	andne r0,addy,#0x7F0
	cmpne r0,#0xC0
	bne empty_R

	ldrb r0,[globalptr,#1340]
	tst r0,#USCOUNTRY
	ldreq r1,=SCD_J
	ldrne r1,=SCD_U
	and r0,addy,#0x0F
	ldrb r0,[r1,r0]
	mov pc,lr
 @ ---------------------------
SCD_J: .byte 0 @ Super CDROM check (J)
.byte 0xAA @ Super CDROM check (J)
.byte 0x55 @ Super CDROM check (J)
.byte 0 @ Super CDROM check (J)
.byte 0 @ Super CDROM check (J)
.byte 0xAA @ Super CDROM check (J)
.byte 0x55 @ Super CDROM check (J)
.byte 0x03 @ Super CDROM check (J)
.byte 0 @ Super CDROM check (J)
.byte 0 @ Super CDROM check (J)
.byte 0 @ Super CDROM check (J)
.byte 0 @ Super CDROM check (J)
.byte 0 @ Super CDROM check (J)
.byte 0 @ Super CDROM check (J)
.byte 0 @ Super CDROM check (J)
.byte 0 @ Super CDROM check (J)
SCD_U: .byte 0 @ Super CDROM check (U)
.byte 0xAA @ Super CDROM check (U)
.byte 0x55 @ Super CDROM check (U)
.byte 0 @ Super CDROM check (U)
.byte 0 @ Super CDROM check (U)
.byte 0x55 @ Super CDROM check (U)
.byte 0xAA @ Super CDROM check (U)
.byte 0x03 @ Super CDROM check (U)
.byte 0 @ Super CDROM check (U)
.byte 0 @ Super CDROM check (U)
.byte 0 @ Super CDROM check (U)
.byte 0 @ Super CDROM check (U)
.byte 0 @ Super CDROM check (U)
.byte 0 @ Super CDROM check (U)
.byte 0 @ Super CDROM check (U)
.byte 0 @ Super CDROM check (U)

 @ ----------------------------------------------------------------------------
	.type CDROM_W,%function
CDROM_W:
 @ ----------------------------------------------------------------------------
	tst addy,#0x7F0
	andeq r1,addy,#0x0F
	ldreq pc,[pc,r1,lsl#2]
	b more_CD_W @ anything else than 0x1800-0x180f
 @ ---------------------------
cd_write_tbl:
.word CD00_W @ CDC status
.word CD01_W @ CDC command / status / data
.word CD02_W @ ADPCM / CD control
.word CD03_W @ BRAM lock / CD status
.word CD04_W @ CD reset
.word CD05_W @ Convert PCM data / PCM data
.word CD06_W @ PCM data
.word CD07_W @ BRAM unlock / CD status
.word CD08_W @ ADPCM address (LSB) / CD data
.word CD09_W @ ADPCM address (MSB)
.word CD0A_W @ ADPCM RAM data port
.word CD0B_W @ ADPCM DMA control
.word CD0C_W @ ADPCM status
.word CD0D_W @ ADPCM address control
.word CD0E_W @ ADPCM playback rate
.word CD0F_W @ ADPCM and CD audio fade timer
 @ ----------------------------------------------------------------------------
more_CD_W:
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	and r1,addy,#0x7F0
	cmp r1,#0xC0
	bne empty_W
	cmp r0,#0xAA @ Enable Super CD-Rom?
	cmp r0,#0x55 @ Enable Super CD-Rom?
	mov pc,lr

 @ ----------------------------------------------------------------------------
CD00_R: @  SCSI BUS SIGNALS
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=cdirqmask
	ldrb r1,[r2]
	ldmfd sp!,{r2}
	and r1,r1,#0x80
	bic r0,r0,r1,lsr#1
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD01_R: @  SCSI BUS DATA
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=scsidata
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD02_R: @  IRQ mask & SCSI ACK
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=cdirqmask
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD03_R: @  IRQ request
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	bic r1,r0,#0xfc
	stmfd sp!,{r2} @ L/R bit should not be cleared.
	ldr r2,=cdirqreq @ L/R bit should not be cleared.
	strb r1,[r2] @ L/R bit should not be cleared.
	ldmfd sp!,{r2} @ L/R bit should not be cleared.
	mov r1,#0
	strb r1,[globalptr,#1319] @ BRAM is locked if 0x1803 is read
	ldrb r1,[globalptr,#1315]
	bic r1,r1,#1 @ clear CD IRQ
	strb r1,[globalptr,#1315]
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD04_R: @  SCSI reset reg?
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=scsireset
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD05_R: @  CD sound low(?) byte
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	stmfd sp!,{r2}
	ldr r2,=amplitude+2
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD06_R: @  CD sound high(?) byte
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	stmfd sp!,{r2}
	ldr r2,=amplitude+3
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD07_R: @  Read Sub Q-Channel, clear
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	bic r0,r0,#0x10 @ Clear Sub Q-Channel ready.
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	strb r0,[r2]
	ldmfd sp!,{r2}

	mov r0,#0
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD08_R:
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	cmp r0,#0xC8 @ Data out?
	bne NoRead08
Read08:
	stmfd sp!,{r2}
	ldr r2,=dataoutptr
	ldr r0,[r2]
	ldmfd sp!,{r2}
	ldrb r1,[r0,#1]!
	stmfd sp!,{r2}
	ldr r2,=dataoutptr
	str r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=scsidata
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r1,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=datalen
	ldr r1,[r2]
	ldmfd sp!,{r2}
	subs r1,r1,#1
	stmfd sp!,{r2}
	ldr r2,=datalen
	str r1,[r2]
	ldmfd sp!,{r2}
	movgt pc,lr

	mov r1,#0xD8 @ Status out.
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r1,[r2]
	ldmfd sp!,{r2}
	mov r1,#0
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r1,[r2]
	ldmfd sp!,{r2}

	ldr r1,=scsicmd
	ldrb r1,[r1]
	cmp r1,#0x08
 @ 	cmpne r1,#0xD8
 @ 	cmpne r1,#0xD9
	stmfd sp!,{r2}
	ldreq r2,=cdirqreq
	ldreqb r1,[r2]
	ldmfd sp!,{r2}
	orreq r1,r1,#0x20 @ CD Read finnished
	stmfd sp!,{r2}
	ldreq r2,=cdirqreq
	streqb r1,[r2]
	ldmfd sp!,{r2}
	b Check_CD_IRQ
 @ 	mov pc,lr

NoRead08:
	ldr r0,=RD_txt + 8*8
	vbadebugg
	mov r0,#0
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD09_R:
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	mov r0,#0
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD0A_R: @  ADPCM data read
 @ ----------------------------------------------------------------------------
 @ 	adr r0,RD_txt + 80
 @ 	vbadebugg

	stmfd sp!,{r2}
	ldr r2,=adrdptr
	ldr r0,[r2]
	ldmfd sp!,{r2}
	add r1,r0,#0x10000
	stmfd sp!,{r2}
	ldr r2,=adrdptr
	str r1,[r2]
	ldmfd sp!,{r2}
	ldr r1,=CD_PCM_RAM
	ldrb r1,[r1,r0,lsr#16]
	stmfd sp!,{r2}
	ldr r2,=adlatch
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=adlatch
	strb r1,[r2]
	ldmfd sp!,{r2}

	mov pc,lr
 @ ----------------------------------------------------------------------------
CD0B_R:
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	stmfd sp!,{r2}
	ldr r2,=addma
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD0C_R: @  ADPCM Status
 @ ----------------------------------------------------------------------------
 @ 	adr r0,RD_txt + 96
 @ 	vbadebugg
 @ 	mov r11,r11				;No$GBA Debugg
	stmfd sp!,{r2}
	ldr r2,=adplaytime
	ldr r0,[r2]
	ldmfd sp!,{r2}
	cmp r0,#0
	movle r0,#1
	movhi r0,#0
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD0D_R:
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	stmfd sp!,{r2}
	ldr r2,=adadrctrl
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD0E_R:
 @ ----------------------------------------------------------------------------
 @ ----------------------------------------------------------------------------
CD0F_R:
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	mov r0,#0
	mov pc,lr


 @ ----------------------------------------------------------------------------
 @ ----------------------------------------------------------------------------
CD00_W: @  SCSI BUS SIGNALS
 @ ----------------------------------------------------------------------------
	cmp r0,#0x60
	moveq r1,#0
	stmfd sp!,{r2}
	ldreq r2,=scsisignal
	streqb r1,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	ldrb r1,[r2]
	ldmfd sp!,{r2}
	cmp r1,#0
	cmpeq r0,#0x81
	moveq r1,#0xD0
	stmfd sp!,{r2}
	ldreq r2,=scsisignal
	streqb r1,[r2]
	ldmfd sp!,{r2}
	moveq r1,#0
	stmfd sp!,{r2}
	ldreq r2,=scsiptr
	streqb r1,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD01_W: @  SCSI BUS DATA
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	ldrb r1,[r2]
	ldmfd sp!,{r2}
	tst r1,#0x08
	stmfd sp!,{r2}
	ldreq r2,=scsidata
	streqb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
WR_txt:
	.ascii "W$1800"
.byte 10
.byte 0
	.ascii "W$1801"
.byte 10
.byte 0
	.ascii "W$1802"
.byte 10
.byte 0
	.ascii "W$1803"
.byte 10
.byte 0
	.ascii "W$1804"
.byte 10
.byte 0
	.ascii "W$1805"
.byte 10
.byte 0
	.ascii "W$1806"
.byte 10
.byte 0
	.ascii "W$1807"
.byte 10
.byte 0
	.ascii "W$1808"
.byte 10
.byte 0
	.ascii "W$1809"
.byte 10
.byte 0
	.ascii "W$180A"
.byte 10
.byte 0
	.ascii "W$180B"
.byte 10
.byte 0
	.ascii "W$180C"
.byte 10
.byte 0
	.ascii "W$180D"
.byte 10
.byte 0
	.ascii "W$180E"
.byte 10
.byte 0
	.ascii "W$180F"
.byte 10
.byte 0
RD_txt:
	.ascii "R$1800"
.byte 10
.byte 0
	.ascii "R$1801"
.byte 10
.byte 0
	.ascii "R$1802"
.byte 10
.byte 0
	.ascii "R$1803"
.byte 10
.byte 0
	.ascii "R$1804"
.byte 10
.byte 0
	.ascii "R$1805"
.byte 10
.byte 0
	.ascii "R$1806"
.byte 10
.byte 0
	.ascii "R$1807"
.byte 10
.byte 0
	.ascii "R$1808"
.byte 10
.byte 0
	.ascii "R$1809"
.byte 10
.byte 0
	.ascii "R$180A"
.byte 10
.byte 0
	.ascii "R$180B"
.byte 10
.byte 0
	.ascii "R$180C"
.byte 10
.byte 0
	.ascii "R$180D"
.byte 10
.byte 0
	.ascii "R$180E"
.byte 10
.byte 0
	.ascii "R$180F"
.byte 10
.byte 0
 @ ----------------------------------------------------------------------------
CD02_W: @  IRQ2 Mask & SCSI ACK
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=cdirqmask
	ldrb r1,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=cdirqmask
	strb r0,[r2]
	ldmfd sp!,{r2}
	eor r1,r1,r0
	and r1,r1,r0
 @ ---------------------
	stmfd sp!,{r1}
	ldr r1,=cdirqreq
	ldrb r2,[r1]
	ldmfd sp!,{r1}
	and r2,r2,r0
	tst r2,#0x7C
	ldrb r2,[globalptr,#1315]
	bic r2,r2,#1 @ clear CD IRQ
	orrne r2,r2,#1 @ set CD IRQ if appropriate
	strb r2,[globalptr,#1315]
 @ ---------------------
	tst r1,#0x80 @ cd-ack?
	moveq pc,lr @ no.

	stmfd sp!,{r2}
	ldr r2,=scsisignal
	ldrb r1,[r2]
	ldmfd sp!,{r2}
	cmp r1,#0xD0
	beq GetCommand
	cmp r1,#0xC8
	beq SendData
	cmp r1,#0xD8
	beq SendStatus
	cmp r1,#0xF8
	beq SendMessage
	mov pc,lr @ zero or unknown.

GetCommand:
	ldr r1,=scsicmd
	stmfd sp!,{r1}
	ldr r1,=scsiptr
	ldrb r2,[r1]
	ldmfd sp!,{r1}
	stmfd sp!,{r2}
	ldr r2,=scsidata
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	strb r0,[r1,r2]
	add r2,r2,#1
	cmp r2,#10 @ maybe even 6?
	moveq r2,#0
	stmfd sp!,{r1}
	ldr r1,=scsiptr
	strb r2,[r1]
	ldmfd sp!,{r1}
	movne pc,lr @ exit
	mov r0,#0xC8
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r0,[r2]
	ldmfd sp!,{r2}
	ldrb r0,[r1] @ Get command
	cmp r0,#0x00 @ Test Unit Ready
	beq CMD_TestUnitReady
	cmp r0,#0x03 @ Request Sense
	beq CMD_RequestSense
	cmp r0,#0x08 @ Read 6
	beq CMD_Read6
	cmp r0,#0xD8 @ Play CD, set start time, play & search
	beq CMD_PlayCD
	cmp r0,#0xD9 @ Play CD, set end time
	beq CMD_PlayCD2
	cmp r0,#0xDA @ Paus CD
	beq CMD_PausCD
	cmp r0,#0xDD @ Read SubChannel?
	beq CMD_SubQ
	cmp r0,#0xDE @ Get Info
	beq CMD_GetInfo
	b CMD_Unknown

SendData:
	stmfd sp!,{r2}
	ldr r2,=datalen
	ldr r1,[r2]
	ldmfd sp!,{r2}
	subs r1,r1,#1
	stmfd sp!,{r2}
	ldr r2,=datalen
	str r1,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r1}
	ldr r1,=dataoutptr
	ldr r2,[r1]
	ldmfd sp!,{r1}
	ldrb r0,[r2,#1]!
	movle r0,#0 @ Scsidata should be clear if we have sent all the data
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r1}
	ldr r1,=dataoutptr
	str r2,[r1]
	ldmfd sp!,{r1}
	movle r0,#0xD8
	stmfd sp!,{r2}
	ldrle r2,=scsisignal
	strleb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
SendStatus:
	mov r0,#0
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov r0,#0xF8
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
SendMessage:
	mov r0,#0x00
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD03_W:
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD04_W: @  SCSI reset?
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=scsireset
	strb r0,[r2]
	ldmfd sp!,{r2}
	tst r0,#2
	moveq pc,lr
	mov r1,#0
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r1,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r1,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=cdaudioplaying
	strb r1,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD05_W: @  start CD sound fetching, toggle L/R bit in $1803
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	eor r0,r0,#2
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD06_W:
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD07_W:
 @ ----------------------------------------------------------------------------
	tst r0,#0x80 @ unlock BRAM if bit 7 is set when writing to 0x1807
	movne r1,#1
	strneb r1,[globalptr,#1319]
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD08_W: @  ADPCM read/write adr low
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=adptr+2
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD09_W: @  ADPCM read/write adr high
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=adptr+3
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD0A_W: @  ADPCM-RAM write
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=adwrptr
	ldr r1,[r2]
	ldmfd sp!,{r2}
	ldr r2,=CD_PCM_RAM
	strb r0,[r2,r1,lsr#16]
	add r1,r1,#0x10000
	stmfd sp!,{r2}
	ldr r2,=adwrptr
	str r1,[r2]
	ldmfd sp!,{r2}
	mov pc,lr
	.ltorg
 @ ----------------------------------------------------------------------------
CD0B_W: @  CD-ROM to ADPCM-RAM DMA
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=addma
	strb r0,[r2]
	ldmfd sp!,{r2}
	tst r0,#0x02
	moveq pc,lr
 @ -------------------------
	stmfd sp!,{r3-r6}

	stmfd sp!,{r1} @ CD sector pointer
	ldr r1,=dataoutptr @ CD sector pointer
	ldr r2,[r1] @ CD sector pointer
	ldmfd sp!,{r1} @ CD sector pointer
	stmfd sp!,{r1} @ CD sector pointer
	ldr r1,=dmaoutptr @ CD sector pointer
	str r2,[r1] @ CD sector pointer
	ldmfd sp!,{r1} @ CD sector pointer
	stmfd sp!,{r2} @ CD transfer length
	ldr r2,=datalen @ CD transfer length
	ldr r1,[r2] @ CD transfer length
	ldmfd sp!,{r2} @ CD transfer length
	stmfd sp!,{r2} @ ADPCM write pointer
	ldr r2,=adwrptr @ ADPCM write pointer
	ldr r3,[r2] @ ADPCM write pointer
	ldmfd sp!,{r2} @ ADPCM write pointer
	ldr r4,=CD_PCM_RAM @ ADPCM-RAM base
dmaloop:
	ldrb r0,[r2],#1
	strb r0,[r4,r3,lsr#16]
	add r3,r3,#0x10000
	subs r1,r1,#1
	bhi dmaloop
	stmfd sp!,{r2}
	ldr r2,=adwrptr
	str r3,[r2]
	ldmfd sp!,{r2}


	ldmfd sp!,{r3-r6}
 @ -------------------------
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r1,[r2]
	ldmfd sp!,{r2}
	orr r1,r1,#0x20
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	strb r1,[r2]
	ldmfd sp!,{r2}
	mov r1,#0xD8 @ no data only status
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r1,[r2]
	ldmfd sp!,{r2}
	mov r1,#0
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r1,[r2]
	ldmfd sp!,{r2}
	ldr r0,=CDMA_txt
	vbadebugg
	and cycles,cycles,#CYC_MASK @ Save CPU bits
	b Check_CD_IRQ
CDMA_txt:
	.ascii "CD DMA"
.byte 10
.byte 0
 @ ----------------------------------------------------------------------------
CD0C_W: @  ADPCM status (Read Only?)
 @ ----------------------------------------------------------------------------
 @ 	mov r11,r11				;No$GBA Debugg
	mov pc,lr
 @ ----------------------------------------------------------------------------
CD0D_W: @  ADPCM adr control
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=adadrctrl
	ldrb r1,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=adadrctrl
	strb r0,[r2]
	ldmfd sp!,{r2}
	eor r1,r0,r1
	and r0,r0,r1 @ r0=bits set this time
	bic r1,r1,r0 @ r1=bits reset this time
	stmfd sp!,{r1}
	ldr r1,=adptr
	ldr r2,[r1]
	ldmfd sp!,{r1}

	tst r1,#0x03
	stmfd sp!,{r1}
	ldrne r1,=adwrptr
	strne r2,[r1]
	ldmfd sp!,{r1}
	tst r1,#0x0C
	stmfd sp!,{r1}
	ldrne r1,=adrdptr
	strne r2,[r1]
	ldmfd sp!,{r1}
	tst r1,#0x10
	stmfd sp!,{r1}
	ldrne r1,=adlen
	strne r2,[r1]
	ldmfd sp!,{r1}
	tst r0,#0x80
	movne r2,#0
	stmfd sp!,{r1}
	ldrne r1,=adlen
	strne r2,[r1]
	ldmfd sp!,{r1}
	stmfd sp!,{r1}
	ldrne r1,=adptr
	strne r2,[r1]
	ldmfd sp!,{r1}
	stmfd sp!,{r1}
	ldrne r1,=adwrptr
	strne r2,[r1]
	ldmfd sp!,{r1}
	stmfd sp!,{r1}
	ldrne r1,=adrdptr
	strne r2,[r1]
	ldmfd sp!,{r1}
	tst r0,#0x60 @ was r1
	stmfd sp!,{r2}
	ldrne r2,=adlen
	ldrne r0,[r2]
	ldmfd sp!,{r2}
	movne r0,r0,lsr#20 @ just a made up number to count.
	stmfd sp!,{r2}
	ldrne r2,=adplaytime
	strne r0,[r2]
	ldmfd sp!,{r2}
	moveq pc,lr
	ldr r0,=PS_txt
	vbadebugg
	mov pc,lr

PS_txt:
	.ascii "PlaybackStart"
.byte 10
.byte 0
.byte 0
 @ ----------------------------------------------------------------------------
CD0E_W: @  ADPCM playback rate
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=adpcmrate
	strb r0,[r2]
	ldmfd sp!,{r2}
	ldr r0,=PB_txt
	vbadebugg
	mov pc,lr
PB_txt:
	.ascii "PlaybackRate"
.byte 10
.byte 0
.byte 0
.byte 0
 @ ----------------------------------------------------------------------------
CD0F_W: @  CD Audio fade
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r2}
	ldr r2,=cdaudiofade
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov pc,lr

 @ ----------------------------------------------------------------------------
dmaoutptr:
.word 0 @ dma data byte ptr
dataoutptr:
.word 0 @ scsi data byte ptr
datalen:
.word 0 @ scsi data length in bytes
sectorptr:
.word 0 @ audio sector pointer, shift 2 right to get real value.
sectorend:
.word 0 @ audio end sector pointer, shift 2 right to get real value.
adptr:
.word 0 @ ADPCM ptr
adlen:
.word 0 @ ADPCM length
adwrptr:
.word 0 @ ADPCM write ptr
adrdptr:
.word 0 @ ADPCM read ptr
adplaytime:
.word 0 @ ADPCM play timer (for emulation)
amplitude:
.word 0 @ CD Audio amplitude

scsisignal:
.byte 0 @ bit7-3		($1800)
scsidata:
.byte 0 @ 				($1801)
cdirqmask:
.byte 0 @ bit7=cd-ack?	($1802)
	.type cdirqreq,%function
cdirqreq:
.byte 0 @ 				($1803)
scsireset:
.byte 0 @ 				($1804)
adlatch:
.byte 0 @ ADPCM read latch ($180A)
addma:
.byte 0 @ ADPCM DMA ctrl ($180B)
adadrctrl:
.byte 0 @ ADPCM address control ($180D)
adpcmrate:
.byte 0 @ ADPCM playback rate ($180E)
cdaudiofade:
.byte 0 @ CD Audio fade ($180F)
cdaudioplaying:
.byte 0 @ is cd audio playing?
scsiptr:
.byte 0 @ which byte of the command
scsicmd:
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
scsiresponse:
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
d8cmd:
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0
.byte 0

	.balign 4

 @ ----------------------------------------------------------------------------
 @ ----------------------------------------------------------------------------
CMD_TestUnitReady:
	mov r0,#0xD8 @ no data only status
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov r0,#0
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r0,[r2]
	ldmfd sp!,{r2}
	ldr r0,=TUR_txt
	vbadebugg
	mov pc,lr
TUR_txt:
	.ascii "TestUnitReady"
.byte 10
.byte 0
.byte 0
 @ ----------------------------------------------------------------------------
CMD_RequestSense:
	ldr r0,=RS_txt
	vbadebugg
	mov pc,lr
RS_txt:
	.ascii "RequestSense"
.byte 10
.byte 0
.byte 0
.byte 0
 @ ----------------------------------------------------------------------------
CMD_Read6:
	stmfd sp!,{r3-r5,lr}

	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	bic r0,r0,#0x20 @ Clear CD Read finnished.
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov r0,#0 @ Audio isn't playing anymore
	stmfd sp!,{r2}
	ldr r2,=cdaudioplaying
	strb r0,[r2]
	ldmfd sp!,{r2}
	ldr r2,=scsicmd
	ldrb r0,[r2,#4] @ number of sectors
	mov r0,r0,lsl#11 @ 0x800
	stmfd sp!,{r2}
	ldr r2,=datalen
	str r0,[r2]
	ldmfd sp!,{r2}

	ldrb r0,[r2,#1] @ LBA1
	and r0,r0,#0x1F
	ldrb r1,[r2,#2] @ LBA2
	orr r0,r1,r0,lsl#8
	ldrb r1,[r2,#3] @ LBA3
	orr r0,r1,r0,lsl#8
	mov r4,r0 @ Save LBA
	bl LBA2Track @ Figure out which track it tries to read from
	mov r5,r0 @ Save track
	bl Track2LBA @ Get first sector of this track

	sub r4,r4,r0
	mov r0,r5
	bl Track2Offset

	ldr r1,[globalptr,#1352]
	add r1,r1,r0
	add r0,r1,r4,lsl#11 @ 0x800
	stmfd sp!,{r2}
	ldr r2,=dataoutptr
	str r0,[r2]
	ldmfd sp!,{r2}
	ldrb r0,[r0]
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r0,[r2]
	ldmfd sp!,{r2}

	ldmfd sp!,{r3-r5,lr}

	ldr r0,=R6_txt
	vbadebugg
	mov pc,lr
R6_txt:
	.ascii "Read6"
.byte 10
.byte 0
.byte 0
 @ ----------------------------------------------------------------------------
CMD_PlayCD:
	stmfd sp!,{r3-r5,lr}
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	bic r0,r0,#0x20 @ Clear CD Read finnished.
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	strb r0,[r2]
	ldmfd sp!,{r2}

	ldr r4,=scsicmd
	ldrb r0,[r4,#9] @ Tracks or MSF
	cmp r0,#0x40 @ MSF
	bne notMSF
	ldrb r0,[r4,#2] @ Min
	ldrb r1,[r4,#3] @ Sec
	orr r0,r1,r0,lsl#8
	ldrb r1,[r4,#4] @ Fra
	orr r0,r1,r0,lsl#8
	bl MSF2LBA
	b  writeSec
notMSF:
	cmp r0,#0x80 @ Tracks
	bne notTrack
	ldrb r0,[r4,#2] @ Track
	bl Bcd2Hex
	bl Track2LBA
writeSec:
	mov r0,r0,lsl#2 @ 2 extra bits for the cd frame vs gba frame.
	stmfd sp!,{r2}
	ldr r2,=sectorptr
	str r0,[r2]
	ldmfd sp!,{r2}

notTrack:
	ldrb r0,[r4,#1] @ To play or not.
	stmfd sp!,{r2}
	ldr r2,=cdaudioplaying
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov r1,#0xD8 @ no data only status
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r1,[r2]
	ldmfd sp!,{r2}
	mov r1,#0
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r1,[r2]
	ldmfd sp!,{r2}

	mov r0,#10
d8loop:
	ldrb r1,[r4],#1
	strb r1,[r4,#19]
	subs r0,r0,#1
	bne d8loop

	ldmfd sp!,{r3-r5,lr}
	ldr r0,=PC_txt
	vbadebugg
	mov pc,lr
PC_txt:
	.ascii "PlayCD_D8"
.byte 10
.byte 0
.byte 0
 @ ----------------------------------------------------------------------------
CMD_PlayCD2:
	stmfd sp!,{r3-r5,lr}
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	bic r0,r0,#0x20 @ Clear CD Read finnished.
	stmfd sp!,{r2}
	ldr r2,=cdirqreq
	strb r0,[r2]
	ldmfd sp!,{r2}

	ldr r4,=scsicmd
	ldrb r0,[r4,#9] @ Tracks or MSF
	cmp r0,#0x40 @ MSF
	bne notMSF2
	ldrb r0,[r4,#2] @ Min
	ldrb r1,[r4,#3] @ Sec
	orr r0,r1,r0,lsl#8
	ldrb r1,[r4,#4] @ Fra
	orr r0,r1,r0,lsl#8
	bl MSF2LBA
	b  writeSec2
notMSF2:
	cmp r0,#0x80 @ Tracks
	bne notTrack2
	ldrb r0,[r4,#2] @ Track
	bl Bcd2Hex
	bl Track2LBA
writeSec2:
	mov r0,r0,lsl#2 @ 2 extra bits for the cd frame vs gba frame.
	stmfd sp!,{r2}
	ldr r2,=sectorend
	str r0,[r2]
	ldmfd sp!,{r2}

notTrack2:
	ldrb r0,[r4,#1] @ To play or not.
	stmfd sp!,{r2}
	ldr r2,=cdaudioplaying
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov r1,#0xD8 @ no data only status
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r1,[r2]
	ldmfd sp!,{r2}
	mov r1,#0
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r1,[r2]
	ldmfd sp!,{r2}

	ldmfd sp!,{r3-r5,lr}
	ldr r0,=PC2_txt
	vbadebugg
	mov pc,lr
PC2_txt:
	.ascii "PlayCD_D9"
.byte 10
.byte 0
.byte 0
 @ ----------------------------------------------------------------------------
CMD_PausCD:
	mov r0,#0xD8 @ no data only status
	stmfd sp!,{r2}
	ldr r2,=scsisignal
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov r0,#0
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=cdaudioplaying
	strb r0,[r2]
	ldmfd sp!,{r2}
	ldr r0,=PA_txt
	vbadebugg
	mov pc,lr
PA_txt:
	.ascii "PauseCD"
.byte 10
.byte 0
.byte 0
.byte 0
.byte 0
 @ ----------------------------------------------------------------------------
CMD_SubQ:
 @ 	mov r11,r11				;No$GBA Debugg
	stmfd sp!,{r3-r5,lr}
	ldr r5,=scsiresponse
	stmfd sp!,{r2}
	ldr r2,=cdaudioplaying
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	cmp r0,#0
	movne r0,#0 @ 0 if playing.
	moveq r0,#0x03 @ 3 if not playing.
	strb r0,[r5] @ CTRL & ADR, BIOS want's this to be 0 before a Pause.
	mov r0,#0x00
	strb r0,[r5,#1] @ ????

	stmfd sp!,{r2}
	ldr r2,=sectorptr
	ldr r0,[r2]
	ldmfd sp!,{r2}
	mov r0,r0,lsr#2 @ Throw away the lowest bits.
	bl LBA2Track @ r0 in & out
	mov r4,r0
	bl Hex2Bcd
	strb r0,[r5,#2] @ Track in BCD
	mov r1,#0x01
	strb r1,[r5,#3] @ Index (allways 1 for data track)

	mov r0,r4
	bl Track2LBA @ r0 in & out
	stmfd sp!,{r2}
	ldr r2,=sectorptr
	ldr r4,[r2]
	ldmfd sp!,{r2}
	rsb r0,r0,r4,lsr#2 @ calculate sectors into this track.
	sub r0,r0,#150 @ As this is only relative.
	bl LBA2MSF @ r0 in & out
	strb r0,[r5,#6] @ Track Frames
	mov r0,r0,lsr#8
	strb r0,[r5,#5] @ Track Seconds
	mov r0,r0,lsr#8
	strb r0,[r5,#4] @ Track Minutes

	stmfd sp!,{r2}
	ldr r2,=sectorptr
	ldr r0,[r2]
	ldmfd sp!,{r2}
	mov r0,r0,lsr#2 @ Throw away the lowest bits.
	bl LBA2MSF @ r0 in & out
	strb r0,[r5,#9] @ Absolute Frames
	mov r0,r0,lsr#8
	strb r0,[r5,#8] @ Absolute Seconds
	mov r0,r0,lsr#8
	strb r0,[r5,#7] @ Absolute Minutes

	stmfd sp!,{r2}
	ldr r2,=dataoutptr
	str r5,[r2]
	ldmfd sp!,{r2}
	ldrb r0,[r5]
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov r0,#10
	stmfd sp!,{r2}
	ldr r2,=datalen
	str r0,[r2]
	ldmfd sp!,{r2}

	ldmfd sp!,{r3-r5,lr}
	ldr r0,=SQ_txt
	vbadebugg
	mov pc,lr
SQ_txt:
	.ascii "SubQ"
.byte 10
.byte 0
.byte 0
.byte 0
 @ ----------------------------------------------------------------------------
CMD_GetInfo:
	mov r0,#0
	mov r2,#4
	stmfd sp!,{r1}
	ldr r1,=datalen
	str r2,[r1]
	ldmfd sp!,{r1}
	ldr r1,=scsiresponse
	stmfd sp!,{r2}
	ldr r2,=dataoutptr
	str r1,[r2]
	ldmfd sp!,{r2}
GIloop:
	subs r2,r2,#1
	strneb r0,[r1,r2]
	bne GIloop

	ldr r2,=scsicmd
	ldrb r0,[r2,#1]
	cmp r0,#0
	beq firstlasttrack
	cmp r0,#1
	beq totaltime
	cmp r0,#2
	beq trackinfo
	ldr r1,=GIUK_txt
GIback:
	stmfd sp!,{r2}
	ldr r2,=scsiresponse
	ldrb r0,[r2]
	ldmfd sp!,{r2}
	stmfd sp!,{r2}
	ldr r2,=scsidata
	strb r0,[r2]
	ldmfd sp!,{r2}
	mov r0,r1
	vbadebugg
	mov pc,lr

 @ --------------------------------
firstlasttrack:
	stmfd sp!,{r3-r4,lr}
	ldr r4,[globalptr,#1356]
	mov r0,#0x01 @ First Track
	stmfd sp!,{r2}
	ldr r2,=scsiresponse
	strb r0,[r2]
	ldmfd sp!,{r2}
	ldrb r0,[r4,#12] @ Last Track
	bl Hex2Bcd
	stmfd sp!,{r2}
	ldr r2,=scsiresponse+1
	strb r0,[r2]
	ldmfd sp!,{r2}
	ldr r1,=GIFL_txt
	ldmfd sp!,{r3-r4,lr}
	b GIback
 @ --------------------------------
totaltime:
	stmfd sp!,{r3,r4,lr}

	ldr r4,[globalptr,#1356]
	ldrb r0,[r4,#13] @ Total len, LBA
	ldrb r2,[r4,#14]
	orr r0,r2,r0,lsl#8
	ldrb r2,[r4,#15]
	orr r0,r2,r0,lsl#8

	bl LBA2MSF

	stmfd sp!,{r2} @ frames
	ldr r2,=scsiresponse+2 @ frames
	strb r0,[r2] @ frames
	ldmfd sp!,{r2} @ frames
	mov r0,r0,lsr#8
	stmfd sp!,{r2} @ seconds (2=150 frames/sectors)
	ldr r2,=scsiresponse+1 @ seconds (2=150 frames/sectors)
	strb r0,[r2] @ seconds (2=150 frames/sectors)
	ldmfd sp!,{r2} @ seconds (2=150 frames/sectors)
	mov r0,r0,lsr#8
	stmfd sp!,{r2} @ total minutes
	ldr r2,=scsiresponse @ total minutes
	strb r0,[r2] @ total minutes
	ldmfd sp!,{r2} @ total minutes

	ldmfd sp!,{r3,r4,lr}
	ldr r1,=GITT_txt
	b GIback
	.ltorg
 @ --------------------------------
trackinfo:
	ldrb r0,[r2,#2] @ track number
	ldr r1,=GITI_txt
	and r2,r0,#0xf
	add r2,r2,#0x30
	strb r2,[r1,#19]
	mov r2,r0,lsr#4
	add r2,r2,#0x30
	strb r2,[r1,#18]

	stmfd sp!,{r3,lr}

	bl Bcd2Hex @ r0 in & out

	ldr r2,[globalptr,#1356]
	add r2,r2,r0,lsl#3 @ (Track number x 8)
	ldrb r1,[r2,#8] @ Mode for this track
	stmfd sp!,{r2}
	ldr r2,=scsiresponse+3
	strb r1,[r2]
	ldmfd sp!,{r2}

	bl Track2LBA @ r0 in & out
	bl LBA2MSF @ r0 in & out

	stmfd sp!,{r2} @ frames
	ldr r2,=scsiresponse+2 @ frames
	strb r0,[r2] @ frames
	ldmfd sp!,{r2} @ frames
	mov r0,r0,lsr#8
	stmfd sp!,{r2} @ seconds (2=150 frames/sectors)
	ldr r2,=scsiresponse+1 @ seconds (2=150 frames/sectors)
	strb r0,[r2] @ seconds (2=150 frames/sectors)
	ldmfd sp!,{r2} @ seconds (2=150 frames/sectors)
	mov r0,r0,lsr#8
	stmfd sp!,{r2} @ track starting minutes
	ldr r2,=scsiresponse @ track starting minutes
	strb r0,[r2] @ track starting minutes
	ldmfd sp!,{r2} @ track starting minutes

	ldmfd sp!,{r3,lr}
	ldr r1,=GITI_txt
	b GIback

 @ ----------------------------------------------------------------------------
LBA2MSF: @ r0 input & output, uses r1-r3.
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r4-r5,lr}

	add r0,r0,#150 @ MSF is 150 more than LBA

	ldr r1,=4500 @ number of frames in a minute
	swi 0x060000 @ Division r0/r1, r0=result, r1=remainder.
	mov r4,r1
	bl Hex2Bcd
	mov r5,r0 @ track starting minutes

	mov r0,r4
	mov r1,#75 @ number of frames in a second
	swi 0x060000 @ Division r0/r1, r0=result, r1=remainder.
	mov r4,r1
	bl Hex2Bcd
	orr r5,r0,r5,lsl#8 @ seconds (2=150 frames/sectors)
	mov r0,r4
	bl Hex2Bcd
	orr r0,r0,r5,lsl#8 @ frames

	ldmfd sp!,{r4-r5,pc}
 @ ----------------------------------------------------------------------------
MSF2LBA: @ r0 input & output, uses r1-r3.
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r4,lr}

	mov r4,r0 @ save MSF to r4
	mov r0,r0,lsr#16
	bl Bcd2Hex
	ldr r1,=4500 @ number of frames in a minute
	mul r3,r1,r0

	mov r0,r4,lsr#8
	and r0,r0,#0xFF
	bl Bcd2Hex
	mov r1,#75 @ number of frames in a second
	mla r3,r1,r0,r3

	and r0,r4,#0xFF
	bl Bcd2Hex
	add r0,r3,r0

	sub r0,r0,#150 @ LBA is 150 less than MSF

	ldmfd sp!,{r4,pc}
 @ ----------------------------------------------------------------------------
LBA2Track: @ r0 input & output, uses r1-r3.
 @ ----------------------------------------------------------------------------
	stmfd sp!,{r4-r5,lr}

	mov r4,r0 @ Save LBA to compare.
	ldr r1,[globalptr,#1356]
	ldrb r5,[r1,#12] @ How many tracks
TrLoop:
	mov r0,r5
	bl Track2LBA @ r0 in & out
	cmp r4,r0
	submi r5,r5,#1
	bmi TrLoop
	mov r0,r5

	ldmfd sp!,{r4-r5,pc}
 @ ----------------------------------------------------------------------------
Track2LBA: @ r0 input & output, uses r1-r2.
 @ ----------------------------------------------------------------------------
	ldr r2,[globalptr,#1356]
	add r2,r2,r0,lsl#3 @ (Track number x 8)

	ldrb r0,[r2,#9] @ LBA for this track
	ldrb r1,[r2,#10]
	orr r0,r1,r0,lsl#8
	ldrb r1,[r2,#11]
	orr r0,r1,r0,lsl#8

	bx lr
 @ ----------------------------------------------------------------------------
Track2Offset: @ r0 input & output, uses r1. Gives the offset from the iso start.
 @ ----------------------------------------------------------------------------
	ldr r1,[globalptr,#1356]
	add r1,r1,r0,lsl#3 @ (Track number x 8)
	ldr r0,[r1,#12] @ Offset for this track
	bx lr
 @ ----------------------------------------------------------------------------
Hex2Bcd: @ r0 input & output, uses r1-r3.
 @ ----------------------------------------------------------------------------
	mov r1,#10
	swi 0x060000 @ Division r0/r1, r0=result, r1=remainder.
	add r0,r1,r0,lsl#4 @ (result x 16)+Remainder.
	bx lr
 @ ----------------------------------------------------------------------------
Bcd2Hex: @ r0 input & output, uses r1.
 @ ----------------------------------------------------------------------------
	mov r1,r0,lsr#4
	and r0,r0,#0xf
	add r1,r1,r1,lsl#2 @ multiply by 5
	add r0,r0,r1,lsl#1 @ multiply by 2 and add low
	bx lr
 @ ----------------------------------------------------------------------------
CMD_Unknown:
 @ 	mov r11,r11				;No$GBA Debugg
	ldr r0,=UK_txt
	vbadebugg
	mov pc,lr
 @ ----------------------------------------------------------------------------
	.type TGCD_D_Header,%function
TGCD_D_Header:
	.incbin "Default.tcd"
	.type TGCD_M_Header,%function
TGCD_M_Header:
	.incbin "MusicCD.tcd"

GIFL_txt:
	.ascii "GetInfo FirstLast"
.byte 10
.byte 0
GITT_txt:
	.ascii "GetInfo TotalTime"
.byte 10
.byte 0
GITI_txt:
	.ascii "GetInfo TrackInfo   "
.byte 10
.byte 0
GIUK_txt:
	.ascii "GetInfo "
UK_txt:
	.ascii "Unknown"
.byte 10
.byte 0

 @ ----------------------------------------------------------------------------
 @ ----------------------------------------------------------------------------
