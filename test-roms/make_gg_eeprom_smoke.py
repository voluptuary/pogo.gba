#!/usr/bin/env python3
"""Generate gg-eeprom-smoke.gg: GG EEPROM (93C46) protocol test.

Original Z80 code: enables EEPROM via $FFFC=$08, bitbangs serial
WRITE ENABLE + WRITE word $1234 @ addr5 + READ addr5 (16 bits),
checks direct-access bytes at $8012/$8013, disables EEPROM, then
fills the name table with tile1 (red, PASS) or tile2 (green,
FAIL) and loops. Header byte $60 (GG export), 32K.
CRC32 of the generated ROM is printed for the detector table.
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

def jp(target):
    emit(0xC3, 0x00, 0x00); fixups.append((len(code) - 2, target, 3))

def call(target):
    emit(0xCD, 0x00, 0x00); fixups.append((len(code) - 2, target, 3))

def reg(val, r):
    emit(0x3E, val, 0xD3, 0xBF, 0x3E, 0x80 | r, 0xD3, 0xBF)

def vram_addr(addr):
    emit(0x3E, addr & 0xFF, 0xD3, 0xBF, 0x3E, ((addr >> 8) | 0x40) & 0xFF, 0xD3, 0xBF)

def out8000(a):
    emit(0x3E, a, 0x32, 0x00, 0x80)  # ld a,n; ld ($8000),a

def send_bits(bits):
    for bit in bits:
        emit(0x3E, bit); call("sendbit")

def cmd(opcode_bits, data_bits=()):
    out8000(0x04)                 # CS=1, SK=0, DI=0
    emit(0x3E, 0x01); call("sendbit")   # start bit
    send_bits(opcode_bits)
    send_bits(data_bits)
    out8000(0x00)                 # CS=0

emit(0xF3)                    # di
emit(0x31, 0xF0, 0xDF)        # ld sp,$DFF0
reg(0x16, 0); reg(0xE0, 1); reg(0xFF, 2); reg(0xFF, 5); reg(0xFF, 6); reg(0x00, 7)
# tile1 (color1) at $0020, tile2 (color2) at $0040: per row plane0,plane1,plane2,plane3
vram_addr(0x0020)
for _ in range(8):
    for b in (0xFF, 0x00, 0x00, 0x00):
        emit(0x3E, b, 0xD3, 0xBE)
vram_addr(0x0040)
for _ in range(8):
    for b in (0x00, 0xFF, 0x00, 0x00):
        emit(0x3E, b, 0xD3, 0xBE)
# CRAM: [0]=blue $0F00, [1]=red $000F, [2]=green $00F0 (GG byte pairs)
emit(0x3E, 0x00, 0xD3, 0xBF, 0x3E, 0xC0, 0xD3, 0xBF)
for b in (0x00, 0x0F, 0x0F, 0x00, 0xF0, 0x00):
    emit(0x3E, b, 0xD3, 0xBE)

# --- EEPROM test ---
emit(0x3E, 0x08, 0x32, 0xFC, 0xFF)      # ld a,$08; ld ($FFFC),a (enable)
cmd((0, 0, 1, 1, 0, 0, 0, 0))           # WRITE ENABLE ($30)
cmd((0, 1, 0, 0, 0, 1, 0, 1),           # WRITE addr5 ($45)
    (0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 1, 0, 1, 0, 0))  # $1234 MSB first
# READ addr5 ($85)
out8000(0x04)
emit(0x3E, 0x01); call("sendbit")
send_bits((1, 0, 0, 0, 0, 1, 0, 1))
emit(0x21, 0x00, 0x00)                  # ld hl,0
emit(0x06, 0x10)                        # ld b,16
label("rdloop")
out8000(0x06)                            # SK=1, DI=0 -> DO valid
emit(0x3A, 0x00, 0x80)                   # ld a,($8000)
emit(0xE6, 0x01)                         # and 1
emit(0x5F)                               # ld e,a
emit(0xCB, 0x25)                         # sla l
emit(0xCB, 0x14)                         # rl h
emit(0x7B)                               # ld a,e
emit(0xB5)                               # or l
emit(0x6F)                               # ld l,a
out8000(0x04)                            # SK=0
emit(0x05)                               # dec b
jr("rdloop")
out8000(0x00)                            # CS=0
# pass/fail: fill whole NT with tile1 (red) if HL==$1234 and direct bytes match, else tile2 (green)
emit(0x0E, 0x02)                         # ld c,2 (FAIL tile)
emit(0x7D)                               # ld a,l
emit(0xFE, 0x34); jr("fail")             # cp $34
emit(0x7C)                               # ld a,h
emit(0xFE, 0x12); jr("fail")             # cp $12
emit(0x3A, 0x12, 0x80)                   # ld a,($8012) direct lo
emit(0xFE, 0x34); jr("fail")
emit(0x3A, 0x13, 0x80)                   # ld a,($8013) direct hi
emit(0xFE, 0x12); jr("fail")
emit(0x0E, 0x01)                         # ld c,1 (PASS tile)
label("fail")
emit(0x3E, 0x00, 0x32, 0xFC, 0xFF)      # disable EEPROM
vram_addr(0x3800)
emit(0x11, 0x80, 0x03)                   # ld de,896 entries
label("ntloop")
emit(0x79)                               # ld a,c
emit(0xD3, 0xBE)
emit(0x3E, 0x00, 0xD3, 0xBE)
emit(0x1B); emit(0x7A, 0xB3)
jr("ntloop")
label("hang")
emit(0x18, 0xFE)                         # jr hang

# sendbit subroutine: A=bit; writes CS=1,SK=0 / SK=1 / SK=0 with DI=bit
label("sendbit")
emit(0xF5)                               # push af
emit(0xF6, 0x04)                         # or 4
emit(0x32, 0x00, 0x80)                   # ld ($8000),a
emit(0xF1)                               # pop af
emit(0xF5)
emit(0xF6, 0x06)                         # or 6 (SK=1)
emit(0x32, 0x00, 0x80)
emit(0xF1)
emit(0xF6, 0x04)                         # or 4 (SK=0)
emit(0x32, 0x00, 0x80)
emit(0xC9)                               # ret

for pos, target, size in fixups:
    if size == 2:
        disp = labels[target] - (pos + 1)
        assert -128 <= disp <= 127, (target, disp)
        code[pos] = disp & 0xFF
    else:
        addr = labels[target]
        code[pos] = addr & 0xFF
        code[pos+1] = (addr >> 8) & 0xFF

rom = bytearray([0xFF] * 0x8000)
rom[0:len(code)] = code
rom[0x7FF0:0x7FF8] = b"TMR SEGA"
rom[0x7FFF] = 0x60
out = pathlib.Path(__file__).with_name("gg-eeprom-smoke.gg")
out.write_bytes(bytes(rom))
print(out, len(rom), "crc32=%08X" % (binascii.crc32(bytes(rom)) & 0xFFFFFFFF), "code", len(code))
