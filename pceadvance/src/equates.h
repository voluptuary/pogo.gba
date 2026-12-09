@ Modified in this repository: converted from ARM SDT assembly to
@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).
	.set DEBUG, 0
	.set SAFETY, 0

	.set DEBUG, 0

 @ BUILD		SETS "DEBUG"/"GBA"	(defined at cmdline)
 @ ----------------------------------------------------------------------------

 @ Modified in this repository: PCE_RAM moved up (IWRAM code grew in the
 @ GAS conversion) and the oam_buffer3/yscale tail buffers moved to EWRAM
 @ to fit the budget. PCE_RAM moved up a further $200 when the chrfinish
 @ tslo2/trloop cluster moved to IWRAM (wram_code2). See ../ADAPTATION.md.
	.equ ch0waveform, 0x3005D00 @ = PCE_RAM-0x100
	.equ PCE_RAM, 0x3005E00 @ keep $200 byte aligned for h6280 stack shit
	.equ CHR_DECODE, 0x02002600 @ EWRAM (was PCE_RAM+0x2000)
	.equ PCE_PALETTE, 0x02002C00 @ EWRAM (was PCE_RAM+0x2000)
	.equ OAM_BUFFER1, 0x02002A00 @ EWRAM (was PCE_RAM+0x2800)
	.equ OAM_BUFFER2, 0x02002200 @ EWRAM (was PCE_RAM+0x2A00)
	.equ OAM_BUFFER3, 0x02002000 @ EWRAM (was PCE_RAM+0x2C00)
	.equ YSCALE_EXTRA, 0x02002400 @ EWRAM
	.equ YSCALE_LOOKUP, YSCALE_EXTRA+0x50
 @ ?				EQU YSCALE_LOOKUP+0x200		; was 0x100

	.equ PCE_VRAM, 0x2040000-0x10000 @ 64k
	.equ MAPPED_RGB, PCE_VRAM-512*2 @ PCE palette lookup
	.equ MAPPED_BNW, MAPPED_RGB-512*2 @ PCE palette lookup
	.equ PCEPALBUFF, MAPPED_BNW-512*2 @ PCE palette buffer, also in GBA.h
	.equ VDCBUFF1, PCEPALBUFF-240*2
	.equ VDCBUFF2, VDCBUFF1-240*2
	.equ VDCBUFF3, VDCBUFF2-240*2
	.equ BG0CNTBUFF1, VDCBUFF3-240*2
	.equ BG0CNTBUFF2, BG0CNTBUFF1-240*2
	.equ DMA3BUFF, BG0CNTBUFF2-164*2
	.equ SCROLLBUFF1, DMA3BUFF-240*4
	.equ SCROLLBUFF2, SCROLLBUFF1-240*4
	.equ DMA0BUFF, SCROLLBUFF2-164*4
	.equ DIRTYSPRITES, DMA0BUFF-512
	.equ TILEREMAPLUT, DIRTYSPRITES-128
	.equ MEMMAPTBL_, TILEREMAPLUT-256*4
	.equ RDMEMTBL_, MEMMAPTBL_-256*4
	.equ WRMEMTBL_, RDMEMTBL_-256*4
	.equ SPRTILELUT, WRMEMTBL_-768*4
	.equ FREQTBL, SPRTILELUT-4096*2
	.equ PCMWAVSIZE, 528
	.equ PCMWAV, FREQTBL-PCMWAVSIZE*4
	.equ END_OF_EXRAM, PCMWAV-0x2A00 @ -0x2A00 room left for code.
	.equ PCE_CD_RAM, END_OF_EXRAM-0x10000 @ 64k
	.equ CD_PCM_RAM, PCE_CD_RAM-0x10000 @ 64k

	.equ AGB_IRQVECT, 0x3007FFC
	.equ AGB_PALETTE, 0x5000000
	.equ AGB_VRAM, 0x6000000
	.equ AGB_OAM, 0x7000000
	.equ AGB_SRAM, 0xE000000
	.equ AGB_BG, AGB_VRAM+0xe000
	.equ DEBUGSCREEN, AGB_VRAM+0x3800

	.equ REG_BASE, 0x4000000
	.equ REG_DISPCNT, 0x00
	.equ REG_DISPSTAT, 0x04
	.equ REG_VCOUNT, 0x06
	.equ REG_BG0CNT, 0x08
	.equ REG_BG1CNT, 0x0A
	.equ REG_BG2CNT, 0x0C
	.equ REG_BG3CNT, 0x0E
	.equ REG_BG0HOFS, 0x10
	.equ REG_BG0VOFS, 0x12
	.equ REG_BG1HOFS, 0x14
	.equ REG_BG1VOFS, 0x16
	.equ REG_BG2HOFS, 0x18
	.equ REG_BG2VOFS, 0x1A
	.equ REG_BG3HOFS, 0x1C
	.equ REG_BG3VOFS, 0x1E
	.equ REG_WIN0H, 0x40
	.equ REG_WIN1H, 0x42
	.equ REG_WIN0V, 0x44
	.equ REG_WIN1V, 0x46
	.equ REG_WININ, 0x48
	.equ REG_WINOUT, 0x4A
	.equ REG_BLDCNT, 0x50
	.equ REG_BLDALPHA, 0x52
	.equ REG_BLDY, 0x54
	.equ REG_SG1CNT_L, 0x60
	.equ REG_SG1CNT_H, 0x62
	.equ REG_SG1CNT_X, 0x64
	.equ REG_SG2CNT_L, 0x68
	.equ REG_SG2CNT_H, 0x6C
	.equ REG_SG3CNT_L, 0x70
	.equ REG_SG3CNT_H, 0x72
	.equ REG_SG3CNT_X, 0x74
	.equ REG_SG4CNT_L, 0x78
	.equ REG_SG4CNT_H, 0x7c
	.equ REG_SGCNT_L, 0x80
	.equ REG_SGCNT_H, 0x82
	.equ REG_SGCNT_X, 0x84
	.equ REG_SGBIAS, 0x88
	.equ REG_SGWR0_L, 0x90
	.equ REG_FIFO_A_L, 0xA0
	.equ REG_FIFO_A_H, 0xA2
	.equ REG_FIFO_B_L, 0xA4
	.equ REG_FIFO_B_H, 0xA6
	.equ REG_DM0SAD, 0xB0
	.equ REG_DM0DAD, 0xB4
	.equ REG_DM0CNT_L, 0xB8
	.equ REG_DM0CNT_H, 0xBA
	.equ REG_DM1SAD, 0xBC
	.equ REG_DM1DAD, 0xC0
	.equ REG_DM1CNT_L, 0xC4
	.equ REG_DM1CNT_H, 0xC6
	.equ REG_DM2SAD, 0xC8
	.equ REG_DM2DAD, 0xCC
	.equ REG_DM2CNT_L, 0xD0
	.equ REG_DM2CNT_H, 0xD2
	.equ REG_DM3SAD, 0xD4
	.equ REG_DM3DAD, 0xD8
	.equ REG_DM3CNT_L, 0xDC
	.equ REG_DM3CNT_H, 0xDE
	.equ REG_TM0D, 0x100
	.equ REG_TM0CNT, 0x102
	.equ REG_IE, 0x200
	.equ REG_IF, 0x4000202
	.equ REG_P1, 0x4000130
	.equ REG_P1CNT, 0x132
	.equ REG_WAITCNT, 0x4000204

	.equ REG_SIOMULTI0, 0x20 @ +100
	.equ REG_SIOMULTI1, 0x22 @ +100
	.equ REG_SIOMULTI2, 0x24 @ +100
	.equ REG_SIOMULTI3, 0x26 @ +100
	.equ REG_SIOCNT, 0x28 @ +100
	.equ REG_SIOMLT_SEND, 0x2a @ +100
	.equ REG_RCNT, 0x34 @ +100

 @ r0,r1,r2=temp regs
	pce_nz .req r3 @ bit 31=N, Z=1 if bits 0-7=0
	pce_rmem .req r4 @ readmem_tbl
	pce_a .req r5 @ bits 0-23=0, also used to clear bytes in memory (vdc.s)
	pce_x .req r6 @ bits 0-23=0
	pce_y .req r7 @ bits 0-23=0
	cycles .req r8
	pce_pc .req r9
	globalptr .req r10 @ =wram_globals* ptr
	pce_optbl .req r10
	pce_zpage .req r11 @ =PCE_RAM
	addy .req r12 @ keep this at r12 (scratch for APCS)
 @ r13=SP
 @ r14=LR
 @ r15=PC
 @ ----------------------------------------------------------------------------

	.equ pce_ram, 0
	.equ pce_palette, 8192
 @ chr_decode/oam_buffer1 moved to EWRAM (see top).
	.equ chr_decode, CHR_DECODE
	.equ oam_buffer1, OAM_BUFFER1
 @ oam_buffer2 moved to EWRAM (see top).
	.equ oam_buffer2, OAM_BUFFER2
 @ oam_buffer3/yscale_extra/yscale_lookup moved to EWRAM (see top).
	.equ yscale_lookup, YSCALE_LOOKUP

 @ pce_sram # 0x2000
 @ everything in wram_globals* areas:

	.equ opz, 0
	.equ readmem_tbl, 1024
	.equ writemem_tbl, 1056
	.equ memmap_tbl, 1088
	.equ mapperdata, 1120
	.equ cpuregs, 1128
	.equ pce_s, 1156
	.equ lastbank, 1160
	.equ nexttimeout, 1164
	.equ nexttimeout_, 1168
	.equ oldcycles, 1172
	.equ scanline, 1176
	.equ scanlinehook, 1180
	.equ frame, 1184
	.equ cyclesperscanline, 1188
	.equ lastscanline, 1192
	.equ vblscanlinegfx, 1196
	.equ vblscanlinecpu, 1200
	.equ highcycles, 1204
	.equ hackflags, 1208
 @ vdc.s (wram_globals1)
	.equ fpsvalue, 1212
	.equ AGBjoypad, 1216
	.equ PCEjoypad, 1220
	.equ adjustblend, 1224
	.equ windowtop, 1228
	.equ hcenter, 1244
	.equ palettePtr, 1248
	.equ vram_w_adr, 1252
	.equ vram_r_adr, 1256
	.equ readlatch, 1260
	.equ timCycles, 1264
	.equ rasterCompare, 1268
	.equ rasterCompareCPU, 1272
	.equ scrollX, 1276
	.equ scrollY, 1280
	.equ satAddr, 1284
	.equ sprite0y, 1288
	.equ dmasource, 1292
	.equ dmadestination, 1296
	.equ vdcvdw, 1300

	.equ writelatch, 1304
	.equ dmalength, 1305
	.equ sprite0x, 1306
	.equ vdcRegister, 1307
	.equ vramaddrinc, 1308
	.equ vdcstat, 1309
	.equ mwreg, 1310
	.equ vdcburst, 1311
	.equ vdcctrl0frame, 1312
	.equ vdcctrl1, 1313
	.equ irqDisable, 1314
	.equ irqPending, 1315
	.equ timerLatch, 1316
	.equ timerEnable, 1317
	.equ iobuffer, 1318
	.equ bramaccess, 1319
	.equ vdchdw, 1320
	.equ vdcvds, 1321
	.equ vdcvsw, 1322
	.equ vdcvcr, 1323
	.equ ystart, 1324 @ 13 scaled PCE screen starts on this line
	.equ dmacr, 1325
	.equ dmairq, 1326
	.equ dosprdma, 1327
	.equ sprmemalloc, 1328
	.equ sprmemreload, 1329
	.equ chrmemalloc, 1330
	.equ chrmemreload, 1331
 @  # 3 ;align
 @ cart.s (wram_globals2)
	.equ rombase, 1332
	.equ romnumber, 1336
	.equ emuflags, 1340
	.equ BGmirror, 1344

	.equ rommask, 1348
	.equ isobase, 1352
	.equ tgcdbase, 1356
	.equ ACC_RAMp, 1360
	.equ SCD_RAMp, 1364

	.equ BGoffset1, 1368
	.equ BGoffset2, 1372
	.equ BGoffset3, 1376
	.equ cartflags, 1380
	.equ xcentering, 1381

	# 2 @ align
 @ ----------------------------------------------------------------------------
	.equ RES_VECTOR, 0xfffe @  RESET interrupt vector address
	.equ NMI_VECTOR, 0xfffc @  NMI interrupt vector address
	.equ TIM_VECTOR, 0xfffa @  TIMER interrupt vector address
	.equ IRQ_VECTOR, 0xfff8 @  VDC interrupt vector address
	.equ BRK_VECTOR, 0xfff6 @  BRK interrupt vector address
 @ -----------------------------------------------------------cartflags
	.equ SRAM, 0x02 @ save SRAM
 @ -----------------------------------------------------------emuflags
	.equ USEPPUHACK, 1 @ use $2002 hack
	.equ NOCPUHACK, 2 @ don't use JMP hack
	.equ USCOUNTRY, 4 @ 0=JAP 1=US
 @ ?				EQU 16
	.equ FOLLOWMEM, 32 @ 0=follow sprite, 1=follow mem

 @ bits 8-15=scale type

	.equ UNSCALED_NOAUTO, 0 @ display types
	.equ UNSCALED_AUTO, 1
	.equ SCALED, 2
	.equ SCALED_SPRITES, 3

 @ bits 16-31=sprite follow val

 @ ----------------------------------------------------------------------------
	.equ CYC_SHIFT, 8
	.equ CYCLE, 1<<CYC_SHIFT @ one cycle (455*CYCLE cycles per scanline)

 @ cycle flags- (stored in cycles reg for speed)

	.equ CYC_C, 0x01 @ Carry bit
	.equ CYC_I, 0x04 @ IRQ mask
	.equ CYC_D, 0x08 @ Decimal bit
	.equ CYC_V, 0x40 @ Overflow bit
	.equ CYC_MASK, CYCLE-1 @ Mask
 @ ----------------------------------------------------------------------------


