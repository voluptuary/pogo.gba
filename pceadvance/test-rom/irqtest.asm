; PCEAdvance IRQ/status delivery test HuCARD program.
;
; Minimal bank-0 program for diagnosing VDC interrupt/status paths
; in the PCEAdvance plugin adaptation: phases record progress in
; RAM $2010-$2014 (read back via harness IWRAM dump of PCE_RAM):
;   $2011 = $11  status-poll phase passed (vsync bit seen, CR=0x00)
;   $2010 = count of VBlank IRQs delivered (handler increments)
;   $2011 = $22  VBlank IRQ phase passed (CR=0xA0, burst off)
;   $2012 = count of raster IRQs delivered
;   $2011 = $33  raster IRQ phase passed (RCR=100, CR=0xB0)
;   $2013 = free-running liveness counter after all phases
;   $2014 = last VDC status byte seen by the IRQ handler
;
; Written for this repository (GPL-2.0-or-later, see test-roms/).
; Assembled with pceas (see make_irqtest.py). Memory map mirrors
; smoke.asm: code in bank 0 at $E000, RAM window at $2000 (MPR1),
; vectors at $FFF6.

        .bank   0
        .org    $e010
reset:
        sei
        csh
        cld
        ldx     #$ff
        txs
        txa
        tam     #0              ; MPR0 = $FF (I/O)
        lda     #$f8
        tam     #1              ; MPR1 = $F8 (RAM at $2000)
        lda     #$00
        tam     #2
        lda     #$01
        tam     #3
        lda     #$02
        tam     #4
        lda     #$03
        tam     #5
        lda     #$04
        tam     #6
        stz     $2000
        tii     $2000,$2001,$1fff

        ; VDC CR (reg5) = $00: everything off (burst off, IRQs off)
        st0     #5
        stz     $0002
        stz     $0003

        ; Phase 0: poll VDC status (port $0000) for vsync bit $20.
        ; Bounded spin counter at $2015/$2016 (low/high) so a hang
        ; here is distinguishable from a pass.
        stz     $2015
        stz     $2016
poll0:
        lda     $0000
        and     #$20
        bne     phase0_ok
        inc     $2015
        bne     poll0
        inc     $2016
        bne     poll0
        jmp     phase0_ok       ; counter overflowed: still record below
phase0_ok:
        lda     #$11
        sta     $2011

        ; Phase 1: VBlank IRQ. CR=$A0 (BG on + VSYNC IRQ on, burst off).
        st0     #5
        lda     #$a0
        sta     $0002
        stz     $0003
        cli
wait1:
        lda     $2010
        beq     wait1
        lda     #$22
        sta     $2011

        ; Phase 2: raster IRQ at line 100. RCR (reg6) = 100.
        st0     #6
        lda     #100
        sta     $0002
        stz     $0003
        ; CR=$B0 (BG + VSYNC IRQ + RCR IRQ, burst off)
        st0     #5
        lda     #$b0
        sta     $0002
        stz     $0003
wait2:
        lda     $2012
        beq     wait2
        lda     #$33
        sta     $2011

        ; Phase 3: liveness loop
live:
        inc     $2013
        bne     live
        inc     $2014
        bra     live

irq1_handler:
        pha
        lda     $0000           ; status (read clears bits)
        sta     $2014
        and     #$10
        bne     irq_raster
        inc     $2010
        pla
        rti
irq_raster:
        inc     $2012
        pla
        rti

irqstub:
        rti

        .org    $fff6
        .dw     irqstub         ; IRQ2 (BRK/external)
        .dw     irq1_handler    ; IRQ1 (VDC)
        .dw     irqstub         ; TIMER
        .dw     irq1_handler    ; NMI (unused by tests; same handler)
        .dw     reset           ; RESET
