#!/usr/bin/env python3
"""Generate sms-sprite-collision.sms: SMS sprite collision/overflow test.

Original Z80 code (mode 4). Sets up four scenarios on separate
scanline bands and displays the latched VDP status bits (collision
$20, overflow $40) read at frame end, as tiles:

  band A (y=16):  two sprites at x=32 and x=36 (X-overlap), patterns
                 with NO common opaque pixel -> collision must stay 0
  band B (y=40):  two sprites at x=32 and x=36, patterns sharing an
                 opaque pixel -> collision must set
  band C (y=64):  9 sprites on one line -> overflow must set
  (bands read at different frames via VDP status timing: the ROM
  reads status #0 bit6 at end of band C's frame... simpler: it
  polls status during vblank and uses the latched bits per band
  by re-reading after each band's lines have passed.)

Display: row0 = band A result tile (1=set/red, 2=clear/green... see
code), row1 = band B, row2 = band C overflow. Expected all-correct:
row0 green(clear), row1 red(set), row2 red(set).

Header: plain SMS ROM (no TMS SEGA needed by our emulator; Gearsystem
detects by size/header at $7FF0 — included anyway).
CRC32 printed for reference.
"""
import pathlib
import binascii

code = bytearray()
labels = {}
fixups = []

def emit(*b):
    code.extend(b)

def label(name):
    labels[name] = len(code)

def jr(target, op=0x20):
    emit(op, 0x00); fixups.append((len(code) - 1, target, 2))

def reg(val, r):
    emit(0x3E, val, 0xD3, 0xBF, 0x3E, 0x80 | r, 0xD3, 0xBF)

def vram_addr(addr):
    emit(0x3E, addr & 0xFF, 0xD3, 0xBF, 0x3E, ((addr >> 8) | 0x40) & 0xFF, 0xD3, 0xBF)

def vram_write_byte(b):
    emit(0x3E, b, 0xD3, 0xBE)

emit(0xF3)                    # di
emit(0x31, 0xF0, 0xDF)        # ld sp,$DFF0
emit(0xC3, 0x00, 0x00); fixups.append((len(code) - 2, "main_entry", 3))  # jp main (skip vector pad)
# Reserve $0038 IRQ vector: JP handler (patched after handler is emitted)
while len(code) < 0x38:
    emit(0x00)
emit(0xC3, 0x00, 0x00); fixups.append((len(code) - 2, "irq_handler", 3))
emit(0x18, 0xFE)  # safety loop if execution falls through (never)
label("main_entry")

# VDP regs: R0=$06 (no ext), R1=$E0 (display on, sprites on, 8x8, frame irq on)
reg(0x06, 0); reg(0xE0, 1); reg(0xFF, 2); reg(0xFF, 5); reg(0xFF, 6); reg(0x00, 7)

# Tiles: 0=empty, 1=solid plane0, 2=solid plane1 (green via CRAM2? use palette idx2)
def upload_tile(idx, planes):
    vram_addr(idx * 32)
    for _ in range(8):
        for p in planes:
            vram_write_byte(p)

upload_tile(0, (0x00, 0x00, 0x00, 0x00))
upload_tile(1, (0xFF, 0x00, 0x00, 0x00))   # color1
upload_tile(2, (0x00, 0xFF, 0x00, 0x00))   # color2
# Sprite patterns (in second half VRAM $2000 via R6=$04):
# tile $10: left half opaque (bits 7..4 set => cols 0..3)
def upload_spr_tile(idx, rows):
    vram_addr(0x2000 + idx * 32)
    for r in rows:
        for p in r:
            vram_write_byte(p)

upload_spr_tile(0x10, [(0xF0, 0, 0, 0)] * 8)          # left half
upload_spr_tile(0x11, [(0x0F, 0, 0, 0)] * 8)          # right half
upload_spr_tile(0x12, [(0xFF, 0, 0, 0)] * 8)          # solid

# CRAM (SMS): idx0=$000F? SMS CRAM byte: %00BBGGRR. idx0 black $00,
# idx1 red $0F (00001111 -> R=15), idx2 green $3C... use $30 (G=12)? keep simple:
# idx1 = $0F (red), idx2 = $30 (green), idx16 (sprite color1) = $0F, idx17=$30.
emit(0x3E, 0x00, 0xD3, 0xBF, 0x3E, 0xC0, 0xD3, 0xBF)
for b in (0x00, 0x0F, 0x30) + (0x00,) * 13 + (0x0F, 0x30):
    vram_write_byte(b)

# Sprite attribute table at $3C00 (R5=$78). X/T at $3C80; 256 bytes fit below $3E00 (no 14-bit wrap).
reg(0x78, 5)
# SAT: Y table $3C00 (128 bytes), X/tile $3C80.
# Band A y=16: spr0 x=32 tile$10 (left half), spr1 x=36 tile$11 (right half)
#   spr0 opaque cols 32..35, spr1 opaque cols 36+4..39 = 40..43 -> no overlap
# Band B y=40: spr2 x=32 tile$12 solid, spr3 x=36 tile$11 right-half
#   spr3 opaque 40..43 vs spr2 32..39 -> no overlap either! Fix: spr3 x=36 tile$10 (left half, 36..39) overlaps spr2 solid.
# Band C y=64: 9 sprites solid tile at x=16,24,...,80 -> overflow
sat = []
def sat_entry(y, x, tile):
    sat.append((y, x, tile))
# Y table built in index order; entries: A0, A1, B0, B1, C0..C8, terminator $D0
entries = [
    (15, 32, 0x10), (15, 36, 0x11),   # band A (Y stored = line-1)
    (39, 32, 0x12), (39, 36, 0x10),   # band B
] + [(63, 16 + i * 8, 0x12) for i in range(9)] + [(0xD0, 0, 0)]
vram_addr(0x3C00)
vram_write_byte(15); vram_write_byte(15)
for _ in range(126):
    vram_write_byte(0xD0)
vram_addr(0x3C80)
for (y, x, t) in entries:
    vram_write_byte(x); vram_write_byte(t)
for _ in range(128 - len(entries)):
    vram_write_byte(0); vram_write_byte(0)

# Phased test with a frame-IRQ status sampler. Polling $BF during
# active display clears the collision/overflow latches, so status is
# read exactly once per frame, in the vblank IRQ handler, into RAM.
#   $DFF0 = frame counter ; $DFF1 = last vblank status snapshot
# Handler at $0038 (IM1): in a,($BF); ld ($DFF1),a; inc ($DFF0); reti
emit(0x3E, 0xFF); emit(0xED, 0x56)        # ld a,$FF; im 1
emit(0xAF, 0x32, 0xF0, 0xDF)              # xor a; ld ($DFF0),a
emit(0x32, 0xF1, 0xDF)                    # ld ($DFF1),a
emit(0xFB)                                # ei
# HL = results: bit0 bandA coll, bit1 bandB coll, bit2 bandC overflow
emit(0x21, 0x00, 0x00)   # ld hl,0

def wait_frames(n=2):
    # spin until $DFF0 advances n times from captured value (B = target)
    emit(0x3A, 0xF0, 0xDF)   # ld a,($DFF0)
    emit(0x47)               # ld b,a
    emit(0x3C)               # inc a  (x n via caller repeats? single wait = 1 frame)
    for _ in range(n - 1):
        emit(0x3C)
    emit(0x4F)               # ld c,a  (target)
    lbl = "wf" + str(wait_frames.counter); wait_frames.counter += 1
    label(lbl)
    emit(0x3A, 0xF0, 0xDF)   # ld a,($DFF0)
    emit(0xB9)               # cp c
    jr(lbl, 0x20)            # jr nz,lbl
wait_frames.counter = 0

def snapshot_bit(mask, dest, store_addr):
    # store raw ($DFF1) to store_addr, then test bit: if set, HL += dest
    emit(0x3A, 0xF1, 0xDF)   # ld a,($DFF1)
    emit(0x32, store_addr & 0xFF, (store_addr >> 8) & 0xFF)  # ld (store),a
    emit(0xE6, mask)         # and mask
    lbl = "ns" + str(snapshot_bit.counter); snapshot_bit.counter += 1
    jr(lbl, 0x28)            # jr z,skip
    emit(0x7D)               # ld a,l
    for _ in range(dest):
        emit(0x3C)           # inc a (dest times)
    emit(0x6F)               # ld l,a
    label(lbl)
snapshot_bit.counter = 0

# --- Phase A (band A SAT already uploaded): wait 2 frames, sample
wait_frames(2)
snapshot_bit(0x20, 1, 0xDFF3)
# --- Phase B: reprogram (interrupts off so handler status read can't
# desync the VDP address latch), wait 2 frames, sample
emit(0xF3)                 # di
vram_addr(0x3C00)
for b in (39, 39, 0xD0):
    vram_write_byte(b)
vram_addr(0x3C80)
for b in (32, 0x12, 36, 0x10):
    vram_write_byte(b)
emit(0xFB)                 # ei
wait_frames(2)
snapshot_bit(0x20, 2, 0xDFF4)
# --- Phase C: 9 solid sprites
emit(0xF3)
vram_addr(0x3C00)
for _ in range(9):
    vram_write_byte(63)
vram_write_byte(0xD0)
vram_addr(0x3C80)
for i in range(9):
    vram_write_byte(16 + i * 8); vram_write_byte(0x12)
emit(0xFB)
wait_frames(2)
snapshot_bit(0x40, 4, 0xDFF5)
emit(0xF3)                 # di (stop sampler)
# Display: NT row0 entries 0,1,2 = HL bits 0,1,2. tile2=set(green?) --
# code: bit set -> tile2, bit clear -> tile1. Expected (A clear,B set,C set): 1,2,2.
vram_addr(0x3800)
emit(0x06, 0x03)         # ld b,3
label("disploop")
emit(0x7D)               # ld a,l
emit(0xCB, 0x3F)         # srl a (carry = bit0)
emit(0x6F)               # ld l,a (shifted)
emit(0x3E, 0x01)         # ld a,1 (clear tile)
jr("dispout", 0x30)      # jr nc,dispout
emit(0x3C)               # inc a -> tile2 (set)
label("dispout")
emit(0xD3, 0xBE)         # out ($BE),tile
emit(0x3E, 0x00, 0xD3, 0xBE)  # attr 0
emit(0x05)               # dec b
jr("disploop")
# second loop: entries 3,4,5 = last snapshot ($DFF1) bits 7,6,5 (tile1=clear, tile2=set)
emit(0x3A, 0xF1, 0xDF)     # ld a,($DFF1)
emit(0x06, 0x03)           # ld b,3
label("disploop2")
emit(0xCB, 0x27)           # sla a (carry = next bit 7,6,5)
emit(0x5F)                 # ld e,a (save shifted status)
emit(0x3E, 0x01)           # ld a,1 (clear tile)
jr("dispout2", 0x30)       # jr nc,dispout2
emit(0x3C)                 # inc a -> tile2 (set)
label("dispout2")
emit(0xD3, 0xBE)           # out ($BE),tile
emit(0x3E, 0x00, 0xD3, 0xBE)  # attr 0
emit(0x7B)                 # ld a,e (restore shifted status in A; loop shifts again)
emit(0x05)                 # dec b
jr("disploop2")
# third loop: entries 6,7,8 = raw phase snapshots bits (A5, B5, C6)
for (addr, shifts) in ((0xDFF3, 3), (0xDFF4, 3), (0xDFF5, 2)):
    emit(0x3A, addr & 0xFF, (addr >> 8) & 0xFF)  # ld a,(addr)
    for _ in range(shifts):
        emit(0xCB, 0x27)   # sla a
    emit(0x5F)             # ld e,a
    emit(0x3E, 0x01)       # ld a,1 (clear tile)
    lbl = "d3_%d" % addr
    jr(lbl, 0x30)          # jr nc,lbl
    emit(0x3C)             # inc a -> tile2 (set)
    label(lbl)
    emit(0xD3, 0xBE)       # out ($BE),tile
    emit(0x3E, 0x00, 0xD3, 0xBE)  # attr 0
    emit(0x7B)             # ld a,e
emit(0x11, 0x77, 0x03)   # ld de,887 (remaining NT entries after 9)
label("ntloop")
emit(0x3E, 0x00, 0xD3, 0xBE, 0x3E, 0x00, 0xD3, 0xBE)
emit(0x1B); emit(0x7A, 0xB3)
jr("ntloop")
label("hang")
emit(0x18, 0xFE)
# IRQ handler (IM1, vector $0038): snapshot status once per vblank.
label("irq_handler")
emit(0xF5)                    # push af
emit(0xDB, 0xBF)              # in a,($BF)  (clears latches; returns this frame's bits)
emit(0x32, 0xF1, 0xDF)        # ld ($DFF1),a
emit(0x3A, 0xF0, 0xDF)        # ld a,($DFF0)
emit(0x3C)                    # inc a
emit(0x32, 0xF0, 0xDF)        # ld ($DFF0),a
emit(0xF1)                    # pop af
emit(0xFB)                    # ei
emit(0xED, 0x4D)              # reti

for pos, target, size in fixups:
    if size == 2:
        disp = labels[target] - (pos + 1)
        assert -128 <= disp <= 127, (target, disp)
        code[pos] = disp & 0xFF
    else:
        addr = labels[target]
        code[pos] = addr & 0xFF
        code[pos + 1] = (addr >> 8) & 0xFF

rom = bytearray([0xFF] * 0x8000)
rom[0:len(code)] = code
rom[0x7FF0:0x7FF8] = b"TMR SEGA"
rom[0x7FFF] = 0x40
out = pathlib.Path(__file__).with_name("sms-sprite-collision.sms")
out.write_bytes(bytes(rom))
print(out, len(rom), "crc32=%08X" % (binascii.crc32(bytes(rom)) & 0xFFFFFFFF), "code", len(code))
