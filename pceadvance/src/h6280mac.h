@ Modified in this repository: converted from ARM SDT assembly to
@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).
	.equ PSR_N, 0x80000000 @ ARM flags
	.equ PSR_Z, 0x40000000
	.equ PSR_C, 0x20000000
	.equ PSR_V, 0x10000000

	.equ C, 0b00000001 @ HuC6280 flags
	.equ Z, 0b00000010
	.equ I, 0b00000100
	.equ D, 0b00001000
	.equ B, 0b00010000
 @ T EQU 2_00100000
	.equ V, 0b01000000
	.equ N, 0b10000000

	.macro encodePC
	and r1,pce_pc,#0xe000
	add r2,globalptr,#1088
	ldr r0,[r2,r1,lsr#11]
	str r0,[globalptr,#1160]
	add pce_pc,pce_pc,r0
	.endm

	.macro encodeP extra
	and r0,cycles,#CYC_D+CYC_I+CYC_C+CYC_V
	tst pce_nz,#PSR_N
	orrne r0,r0,#N @ N
	tst pce_nz,#0xff
	orreq r0,r0,#Z @ Z
	orr r0,r0,#\extra @ B...
	.endm

	.macro decodePF
	bic cycles,cycles,#CYC_D+CYC_I+CYC_C+CYC_V
	and r1,r0,#D+I+C+V
	orr cycles,cycles,r1 @ DICV
	bic pce_nz,r0,#0xFD @ r0 is signed
	eor pce_nz,pce_nz,#Z
	.endm

	.macro fetch count
	subs cycles,cycles,#\count*3*CYCLE
	ldrplb r0,[pce_pc],#1
	ldrpl pc,[pce_optbl,r0,lsl#2]
	ldr pc,[globalptr,#1164]
	.endm

	.macro fetch_c count
	sbcs cycles,cycles,#\count*3*CYCLE
	ldrplb r0,[pce_pc],#1
	ldrpl pc,[pce_optbl,r0,lsl#2]
	ldr pc,[globalptr,#1164]
	.endm

	.macro clearcycles
	and cycles,cycles,#CYC_MASK @ Save CPU bits
	.endm

	.macro readmemabs
	and r1,addy,#0xe000
	ldr lr,=0f
	ldr pc,[pce_rmem,r1,lsr#11] @ in: addy,r1=addy&0xe000
0: @ out: r0=val (bits 8-31=0 (LSR,ROR,INC,DEC,ASL)), addy preserved for RMW instructions
	.endm

	.macro readmemzp
	ldrb r0,[pce_zpage,addy]
	.endm

	.macro readmemzpi
	ldrb r0,[pce_zpage,addy,lsr#24]
	.endm

	.macro readmemzps
	ldrsb pce_nz,[pce_zpage,addy]
	.endm

	.macro readmemimm
	ldrb r0,[pce_pc],#1
	.endm

	.macro readmemimms
	ldrsb pce_nz,[pce_pc],#1
	.endm

	.macro readmem
	.if _type == _ABS
	readmemabs
	.endif
	.if _type == _ZP
	readmemzp
	.endif
	.if _type == _ZPI
	readmemzpi
	.endif
	.if _type == _IMM
	readmemimm
	.endif
	.endm

	.macro readmems
	.if _type == _ABS
	readmemabs
	orr pce_nz,r0,r0,lsl#24
	.endif
	.if _type == _ZP
	readmemzps
	.endif
	.if _type == _IMM
	readmemimms
	.endif
	.endm


	.macro writememabs
	and r1,addy,#0xe000
	add r2,globalptr,#1056
	ldr lr,=0f
	ldr pc,[r2,r1,lsr#11] @ in: addy,r0=val(bits 8-31=?),r1=addy&0xe000(for CDRAM_W)
0: @ out: r0,r1,r2,addy=?
	.endm

	.macro writememzp
	strb r0,[pce_zpage,addy]
	.endm

	.macro writememzpi
	strb r0,[pce_zpage,addy,lsr#24]
	.endm

	.macro writemem
	.if _type == _ABS
	writememabs
	.endif
	.if _type == _ZP
	writememzp
	.endif
	.if _type == _ZPI
	writememzpi
	.endif
	.endm
 @ ----------------------------------------------------------------------------

	.macro push16
	mov r1,r0,lsr#8
	ldr r2,[globalptr,#1156]
	strb r1,[r2],#-1
	orr r2,r2,#0x100
	strb r0,[r2],#-1
	strb r2,[globalptr,#1156]
	.endm @ r1,r2=?

	.macro push8 x
	ldr r2,[globalptr,#1156]
	strb \x,[r2],#-1
	strb r2,[globalptr,#1156]
	.endm @ r2=?

	.macro pop16
	ldrb r2,[globalptr,#1156]
	add r2,r2,#2
	strb r2,[globalptr,#1156]
	ldr r2,[globalptr,#1156]
	ldrb r0,[r2],#-1
	orr r2,r2,#0x100
	ldrb pce_pc,[r2]
	orr pce_pc,pce_pc,r0,lsl#8
	.endm @ r0,r1=?

	.macro pop8 x
	ldrb r2,[globalptr,#1156]
	add r2,r2,#1
	strb r2,[globalptr,#1156]
	orr r2,r2,#0x100
	ldrsb \x,[r2,pce_zpage] @ signed for PLA, PLX & PLY
	.endm @ r2=?

 @ ----------------------------------------------------------------------------
 @ doXXX: load addy, increment pce_pc

	.set _type, 0

	.equ _IMM, 1 @ immediate
	.equ _ZP, 2 @ zero page
	.equ _ZPI, 3 @ zero page indexed
	.equ _ABS, 4 @ absolute

	.macro doABS
	.set _type, _ABS
	ldrb addy,[pce_pc],#1
	ldrb r0,[pce_pc],#1
	orr addy,addy,r0,lsl#8
	.endm

	.macro doAIX
	.set _type, _ABS
	ldrb addy,[pce_pc],#1
	ldrb r0,[pce_pc],#1
	orr addy,addy,r0,lsl#8
	add addy,addy,pce_x,lsr#24
 @ 	bic addy,addy,#0xff0000
	.endm

	.macro doAIY
	.set _type, _ABS
	ldrb addy,[pce_pc],#1
	ldrb r0,[pce_pc],#1
	add addy,addy,r0,lsl#8
	add addy,addy,pce_y,lsr#24
 @ 	bic addy,addy,#0xff0000
	.endm

	.macro doIMM
	.set _type, _IMM
	.endm

	.macro doIIX
	.set _type, _ABS
	ldrb r0,[pce_pc],#1
	add r0,pce_x,r0,lsl#24
	ldrb addy,[pce_zpage,r0,lsr#24]
	add r0,r0,#0x01000000
	ldrb r1,[pce_zpage,r0,lsr#24]
	orr addy,addy,r1,lsl#8
	.endm

	.macro doIIY
	.set _type, _ABS
	ldrb r0,[pce_pc],#1
	ldrb addy,[r0,pce_zpage]!
	ldrb r1,[r0,#1]
	add addy,addy,r1,lsl#8
	add addy,addy,pce_y,lsr#24
 @ 	bic addy,addy,#0xff0000
	.endm

	.macro doZPI
	.set _type, _ABS
	ldrb r0,[pce_pc],#1
	ldrb addy,[r0,pce_zpage]!
	ldrb r1,[r0,#1]
	orr addy,addy,r1,lsl#8
	.endm

	.macro doZ
	.set _type, _ZP
	ldrb addy,[pce_pc],#1
	.endm

	.macro doZ2
	.set _type, _ZP
	ldrb addy,[pce_pc],#2 @ ugly thing for bbr/bbs
	.endm

	.macro doZIX
	.set _type, _ZP
	ldrb addy,[pce_pc],#1
	add addy,addy,pce_x,lsr#24
	and addy,addy,#0xff
	.endm

	.macro doZIXf
	.set _type, _ZPI
	ldrb addy,[pce_pc],#1
	add addy,pce_x,addy,lsl#24
	.endm

	.macro doZIY
	.set _type, _ZP
	ldrb addy,[pce_pc],#1
	add addy,addy,pce_y,lsr#24
	and addy,addy,#0xff
	.endm

	.macro doZIYf
	.set _type, _ZPI
	ldrb addy,[pce_pc],#1
	add addy,pce_y,addy,lsl#24
	.endm

 @ ----------------------------------------------------------------------------

	.macro opADC
	readmem
	tst cycles,#CYC_D
	bne opADC_Dec

	movs r1,cycles,lsr#1 @ get C
	subcs r0,r0,#0x00000100
	adcs pce_a,pce_a,r0,ror#8
	mov pce_nz,pce_a,asr#24 @ NZ
	orr cycles,cycles,#CYC_C+CYC_V @ Prepare C & V
	bicvc cycles,cycles,#CYC_V @ V
	.endm

	.macro opADCD
 @ 	mov r11,r11					;No$GBA debugg! inget i Valis2 iaf.
	movs r1,cycles,lsr#1 @ get C
	and r1,r0,#0xF
	subcs r1,r1,#0x10
	mov r1,r1,ror#4
	adcs r1,r1,pce_a,lsl#4
	cmncc r1,#0x60000000
	addcs r1,r1,#0x60000000

	mov r2,pce_a,lsr#28
	adc r0,r2,r0,lsr#4
	movs r0,r0,lsl#28 @ Set C
	cmncc r0,#0x60000000
	addcs r0,r0,#0x60000000
	orr pce_a,r0,r1,lsr#4

	mov pce_nz,pce_a,asr#24 @ NZ
	orr cycles,cycles,#CYC_C @ Prepare C
	.endm


	.macro opADCT
	readmem
	tst cycles,#CYC_D
	bne opADCT_Dec

	ldrb r2,[pce_zpage,pce_x,lsr#24]
	mov r2,r2,lsl#24

	movs r1,cycles,lsr#1 @ get C
	subcs r0,r0,#0x00000100
	adcs r2,r2,r0,ror#8
	mov pce_nz,r2,asr#24 @ NZ
	orr cycles,cycles,#CYC_C+CYC_V @ Prepare C & V
	bicvc cycles,cycles,#CYC_V @ V

	mov r2,r2,lsr#24
	strb r2,[pce_zpage,pce_x,lsr#24]
	.endm

	.macro opADCTD
 @ 	mov r11,r11					;No$GBA debugg! inget i Valis2 iaf.
	ldrb r2,[pce_zpage,pce_x,lsr#24]

	movs r1,cycles,lsr#1 @ get C
	and r1,r0,#0xF
	subcs r1,r1,#0x10
	mov r1,r1,ror#4
	adcs r1,r1,r2,lsl#28
	cmncc r1,#0x60000000
	addcs r1,r1,#0x60000000

	mov r2,r2,lsr#4
	adc r0,r2,r0,lsr#4
	movs r0,r0,lsl#28 @ Set C
	cmncc r0,#0x60000000
	addcs r0,r0,#0x60000000
	orr r2,r0,r1,lsr#4

	mov pce_nz,r2,asr#24 @ NZ
	orr cycles,cycles,#CYC_C @ Prepare C

	strb pce_nz,[pce_zpage,pce_x,lsr#24]
	.endm


	.macro opAND
	readmem
	and pce_a,pce_a,r0,lsl#24
	mov pce_nz,pce_a,asr#24 @ NZ
	.endm

	.macro opANDT
	readmem
	ldrb r2,[pce_zpage,pce_x,lsr#24]
	and r2,r2,r0
	orr pce_nz,r2,r2,lsl#24 @ NZ
	strb r2,[pce_zpage,pce_x,lsr#24]
	.endm


	.macro opASL
	readmem
	add r0,r0,r0
	orrs pce_nz,r0,r0,lsl#24 @ NZ
	orr cycles,cycles,#CYC_C @ Prepare C
	writemem
	.endm


	.macro opBBR x
	doZ2
	readmemzp
	tst r0,#1<<\x
	bne nobbranch
	ldreqsb r0,[pce_pc,#-1]
	addeq pce_pc,pce_pc,r0
	fetch 8
	.endm

	.macro opBBRx x
	doZ2
	readmemzp
	tst r0,#1<<\x
	bne nobbranch
	ldreqsb r0,[pce_pc,#-1]
	addeq pce_pc,pce_pc,r0
	cmp r0,#-3 @ Ninja Spirit/Impossamole speed hack.
	andeq cycles,cycles,#CYC_MASK @ Save CPU bits
	fetch 8
	.endm

	.macro opBBS x
	doZ2
	readmemzp
	tst r0,#1<<\x
	beq nobbranch
	ldrnesb r0,[pce_pc,#-1]
	addne pce_pc,pce_pc,r0
	fetch 8
	.endm

	.macro opBBSx x
	doZ2
	readmemzp
	tst r0,#1<<\x
	beq nobbranch
	ldrnesb r0,[pce_pc,#-1]
	addne pce_pc,pce_pc,r0
	cmp r0,#-3 @ Bloody Wolf speed hack.
	andeq cycles,cycles,#CYC_MASK @ Save CPU bits
	fetch 8
	.endm

	.macro opBIT
	readmem
	bic cycles,cycles,#CYC_V @ reset V
	tst r0,#V
	orrne cycles,cycles,#CYC_V @ V
	and pce_nz,r0,pce_a,lsr#24 @ Z
	orr pce_nz,pce_nz,r0,lsl#24 @ N
	.endm

	.macro opCOMP x
	readmem
	subs pce_nz,\x,r0,lsl#24
	mov pce_nz,pce_nz,asr#24 @ NZ
	orr cycles,cycles,#CYC_C @ Prepare C
	.endm

	.macro opDEC
	readmem
	sub r0,r0,#1
	orr pce_nz,r0,r0,lsl#24 @ NZ
	writemem
	.endm

	.macro opEOR
	readmem
	eor pce_a,pce_a,r0,lsl#24
	mov pce_nz,pce_a,asr#24 @ NZ
	.endm

	.macro opEORT
	readmem
	ldrb r2,[pce_zpage,pce_x,lsr#24]
	eor r2,r2,r0
	orr pce_nz,r2,r2,lsl#24
	strb r2,[pce_zpage,pce_x,lsr#24]
	.endm


	.macro opINC
	readmem
	add r0,r0,#1
	orr pce_nz,r0,r0,lsl#24 @ NZ
	writemem
	.endm

	.macro opLOAD x
	readmems
	mov \x,pce_nz,lsl#24
	.endm

	.macro opLSR
	.if _type == _ABS
	readmemabs
	.ltorg
	movs r0,r0,lsr#1
	orr cycles,cycles,#CYC_C @ Prepare C
	mov pce_nz,r0 @ Z, (N=0)
	writememabs
	.endif
	.if _type == _ZP
	ldrb pce_nz,[pce_zpage,addy]
	movs pce_nz,pce_nz,lsr#1 @ Z, (N=0)
	orr cycles,cycles,#CYC_C @ Prepare C
	strb pce_nz,[pce_zpage,addy]
	.endif
	.if _type == _ZPI
	ldrb pce_nz,[pce_zpage,addy,lsr#24]
	movs pce_nz,pce_nz,lsr#1 @ Z, (N=0)
	orr cycles,cycles,#CYC_C @ Prepare C
	strb pce_nz,[pce_zpage,addy,lsr#24]
	.endif
	.endm

	.macro opORA
	readmem
	orr pce_a,pce_a,r0,lsl#24
	mov pce_nz,pce_a,asr#24
	.endm

	.macro opORAT
	readmem
	ldrb r2,[pce_zpage,pce_x,lsr#24]
	orr r2,r2,r0
	orr pce_nz,r2,r2,lsl#24
	strb r2,[pce_zpage,pce_x,lsr#24]
	.endm

	.macro opRMB x
	doZ
	readmemzp
	bic r0,r0,#1<<\x
	writememzp
	fetch 7
	.endm

	.macro opROL
	readmem
	movs cycles,cycles,lsr#1 @ get C
	adc r0,r0,r0
	orrs pce_nz,r0,r0,lsl#24 @ NZ
	adc cycles,cycles,cycles @ Set C
	writemem
	.endm

	.macro opROR
	readmem
	movs cycles,cycles,lsr#1 @ get C
	orrcs r0,r0,#0x100
	movs r0,r0,lsr#1
	orr pce_nz,r0,r0,lsl#24 @ NZ
	adc cycles,cycles,cycles @ Set C
	writemem
	.endm

	.macro opSBC
	readmem
	tst cycles,#CYC_D
	bne opSBC_Dec

	movs r1,cycles,ror#1 @ get C
	sbcs pce_a,pce_a,r0,lsl#24
	and pce_a,pce_a,#0xff000000
	mov pce_nz,pce_a,asr#24 @ NZ
	orr cycles,cycles,#CYC_C+CYC_V @ Prepare C & V
	bicvc cycles,cycles,#CYC_V @ V
	.endm

	.macro opSBCD
	movs r1,cycles,ror#1 @ get C
	mov r2,pce_a,lsl#4
	sbcs r1,r2,r0,lsl#28
	and r1,r1,#0xf0000000
	subcc r1,r1,#0x60000000

	mov r2,pce_a,lsr#28
	sbcs r0,r2,r0,lsr#4
	mov r0,r0,lsl#28
	subcc r0,r0,#0x60000000
	orr pce_a,r0,r1,lsr#4

	mov pce_nz,pce_a,asr#24 @ NZ
	orr cycles,cycles,#CYC_C @ Prepare C
	.endm

	.macro opSMB x
	doZ
	readmemzp
	orr r0,r0,#1<<\x
	writememzp
	fetch 7
	.endm

	.macro opSTORE x
	mov r0,\x,lsr#24
	writemem
	.endm

	.macro opSTZ
	mov r0,#0
	writemem
	.endm

	.macro opSWAP x, y
	eor \x,\x,\y
	eor \y,\y,\x
	eor \x,\x,\y
	.endm

	.macro opTRB
	readmem
	bic cycles,cycles,#CYC_V @ reset V
	tst r0,#V
	orrne cycles,cycles,#CYC_V @ V
	bic pce_nz,r0,pce_a,lsr#24 @ Z
	orr pce_nz,pce_nz,r0,lsl#24 @ N
	bic r0,r0,pce_a,lsr#24 @ result
	writemem
	.endm

	.macro opTSB
	readmem
	bic cycles,cycles,#CYC_V @ reset V
	tst r0,#V
	orrne cycles,cycles,#CYC_V @ V
	orr pce_nz,r0,pce_a,lsr#24 @ Z
	orr pce_nz,pce_nz,r0,lsl#24 @ N
	orr r0,r0,pce_a,lsr#24 @ result
	writemem
	.endm

	.macro opTST
	readmem
	bic cycles,cycles,#CYC_V @ reset V
	tst r0,#V
	orrne cycles,cycles,#CYC_V @ V
	and pce_nz,r0,pce_nz @ Z
	orr pce_nz,pce_nz,r0,lsl#24 @ N
	.endm


	.macro doTAI
	stmfd sp!,{r3-r7,r9}

	ldrb r3,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orr r3,r3,r1,lsl#8 @ load r3 = source
	ldrb r4,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orr r4,r4,r1,lsl#8 @ load r4 = destination
	ldrb r5,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orrs r5,r5,r1,lsl#8 @ load r5 = length
	str r9,[sp,#20] @ store r9(pce_pc) on stack again

	moveq r5,#0x10000
	mov r1,#6*3*CYCLE
	mul r1,r5,r1
	sub cycles,cycles,r1 @ cycles=r8

	mov r4,r4,lsl#16
	add r6,globalptr,#1024
	add r7,globalptr,#1056

	and r1,r3,#0xe000
	ldr r6,[r6,r1,lsr#11] @ in: addy,r0=val(bits 8-31=?)
	mov r9,#1
0:
	mov addy,r3
	ldr lr,=1f
	mov pc,r6 @ in: addy,r0=val(bits 8-31=?)
1: @ out: r0,r1,r2=?
	mov addy,r4,lsr#16
	and r1,addy,#0xe000
	ldr lr,=2f
	ldr pc,[r7,r1,lsr#11]
2:
	add r3,r3,r9
	add r4,r4,#0x00010000
	rsb r9,r9,#0
	subs r5,r5,#1
	bne 0b @ in: addy,r0=val(bits 8-31=?)
 @ out: r0,r1,r2=?
	ldmfd sp!,{r3-r7,r9}
	fetch 17
	.endm


	.macro doTDD
	stmfd sp!,{r3-r7}

	ldrb r3,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orr r3,r3,r1,lsl#8 @ load r3 = source
	ldrb r4,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orr r4,r4,r1,lsl#8 @ load r4 = destination
	ldrb r5,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orrs r5,r5,r1,lsl#8 @ load r5 = length

	moveq r5,#0x10000
	mov r1,#6*3*CYCLE
	mul r1,r5,r1
	sub cycles,cycles,r1 @ cycles=r8

	mov r3,r3,lsl#16
	mov r4,r4,lsl#16
	add r6,globalptr,#1088
	add r7,globalptr,#1056
	ldr lr,=1f
0:
	and r1,r3,#0xe0000000
	ldr r1,[r6,r1,lsr#27]
	ldrb r0,[r1,r3,lsr#16]

	mov addy,r4,lsr#16
	and r1,addy,#0xe000
	ldr pc,[r7,r1,lsr#11] @ in: addy,r0=val(bits 8-31=?)
1:
	sub r3,r3,#0x10000
	sub r4,r4,#0x10000
	subs r5,r5,#1
	bne 0b

	ldmfd sp!,{r3-r7}
	fetch 17
	.endm


	.macro doTIA
	stmfd sp!,{r3-r7,r9}

	ldrb r3,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orr r3,r3,r1,lsl#8 @ load r3 = source
	ldrb r4,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orr r4,r4,r1,lsl#8 @ load r4 = destination
	ldrb r5,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orrs r5,r5,r1,lsl#8 @ load r5 = length
	str r9,[sp,#20] @ store r9(pce_pc) on stack again

	moveq r5,#0x10000
	mov r1,#6*3*CYCLE
	mul r1,r5,r1
	sub cycles,cycles,r1 @ cycles=r8

	mov r3,r3,lsl#16
	add r6,globalptr,#1088
	add r7,globalptr,#1056

	and r1,r4,#0xe000
	ldr lr,=1f
	ldr r7,[r7,r1,lsr#11] @ in: addy,r0=val(bits 8-31=?)
	mov r9,#1
0:
	and r1,r3,#0xE0000000
	ldr r1,[r6,r1,lsr#27] @ r1=addy & 0xE0000000
	ldrb r0,[r1,r3,lsr#16]

	mov addy,r4
	and r1,r4,#0xe000 @ not needed!?!
	mov pc,r7 @ in: addy,r0=val(bits 8-31=?)
1: @ out: r0,r1,r2,addy=?
	add r3,r3,#0x10000
	add r4,r4,r9
	rsb r9,r9,#0
	subs r5,r5,#1
	bne 0b

	ldmfd sp!,{r3-r7,r9}
	fetch 17
	.endm


	.macro doTII
	stmfd sp!,{r3-r7}

	ldrb r3,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orr r3,r3,r1,lsl#8 @ load r3 = source
	ldrb r4,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orr r4,r4,r1,lsl#8 @ load r4 = destination
	ldrb r5,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orrs r5,r5,r1,lsl#8 @ load r5 = length

	moveq r5,#0x10000
	mov r1,#6*3*CYCLE
	mul r1,r5,r1
	sub cycles,cycles,r1 @ cycles=r8

	mov r3,r3,lsl#16
	mov r4,r4,lsl#16
	add r6,globalptr,#1088
	add r7,globalptr,#1056
	ldr lr,=1f
0:
	and r1,r3,#0xe0000000
	ldr r1,[r6,r1,lsr#27]
	ldrb r0,[r1,r3,lsr#16]

	mov addy,r4,lsr#16
	and r1,addy,#0xe000
	ldr pc,[r7,r1,lsr#11] @ in: addy,r0=val(bits 8-31=?)
1:
	add r3,r3,#0x10000
	add r4,r4,#0x10000
	subs r5,r5,#1
	bne 0b

	ldmfd sp!,{r3-r7}
	fetch 17
	.ltorg
	.endm


	.macro doTIN
	stmfd sp!,{r3-r7}

	ldrb r3,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orr r3,r3,r1,lsl#8 @ load r3 = source
	ldrb r4,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orr r4,r4,r1,lsl#8 @ load r4 = destination
	ldrb r5,[pce_pc],#1
	ldrb r1,[pce_pc],#1
	orrs r5,r5,r1,lsl#8 @ load r5 = length

	moveq r5,#0x10000
	mov r1,#6*3*CYCLE
	mul r1,r5,r1
	sub cycles,cycles,r1 @ cycles=r8

	mov r3,r3,lsl#16
	add r6,globalptr,#1088
	add r7,globalptr,#1056

	and r1,r4,#0xe000
	ldr lr,=1f
	ldr r7,[r7,r1,lsr#11] @ in: addy,r0=val(bits 8-31=?)
0:
	and r1,r3,#0xE0000000
	ldr r1,[r6,r1,lsr#27]
	ldrb r0,[r1,r3,lsr#16]

	mov addy,r4
	mov pc,r7 @ in: addy,r0=val(bits 8-31=?)
1: @ out: r0,r1,r2,addy=?
	add r3,r3,#0x10000
	subs r5,r5,#1
	bne 0b

	ldmfd sp!,{r3-r7}
	fetch 17
	.endm

 @ ----------------------------------------------------
