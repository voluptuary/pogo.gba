#!/usr/bin/env python3
"""Generate an animated Game Boy test ROM for savestate round-trip checks.

The ROM increments a counter every VBlank and copies it into tile 0's first
two rows, so the whole screen changes every frame deterministically. A
savestate that is not restored exactly produces a different frame sequence.

Writes work/gb-state/gb-state-test.gb by default (ignored); pass another path
to override. GPL-2.0-or-later, part of this repository; no commercial code or
data (the standard header logo bytes are the hardware-required header field).
"""
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GB_LOGO = bytes.fromhex(
    'CEED6666CC0D000B03730083000C000D0008111F8889000EDCCC6EE6DDD999'
    'BBBB67636E0EECCCDDDC9999BB9B333E')


def build():
    rom = bytearray(32768)
    rom[0x100:0x104] = bytes.fromhex('c3500100')  # nop; jp $0150
    rom[0x104:0x134] = GB_LOGO
    rom[0x134:0x143] = b'STATE TEST'.ljust(15, b' ')
    rom[0x147] = 0x03  # MBC1+RAM+BATTERY: real games have cart RAM, and
    rom[0x149] = 0x03  # Satoru's loader only accepts states with an SRAM part.
    code = bytearray()
    code += bytes([0xF3])                    # di
    code += bytes([0x31, 0xFE, 0xFF])        # ld sp,$FFFE
    code += bytes([0x3E, 0x91, 0xE0, 0x40])  # ld a,$91; ldh ($40),a (LCD on)
    code += bytes([0x3E, 0xE4, 0xE0, 0x47])  # ld a,$E4; ldh ($47),a (BGP)
    main = len(code)
    vbl = len(code)
    code += bytes([0xF0, 0x44, 0xFE, 0x90])  # ldh a,($44); cp 144
    at = len(code)
    code += bytes([0x20, 0x00])              # jr nz, vbl
    code[at + 1] = (vbl - (at + 2)) & 0xFF
    # Rolling checksum in HRAM $FF81/$FF82 so the screen depends on the whole
    # frame history (a plain counter would repeat every 256 frames):
    #   counter++, lo += counter, hi = (hi + carry) ^ counter
    code += bytes([0x21, 0x80, 0xFF])        # ld hl,$FF80
    code += bytes([0x34])                    # inc (hl)
    code += bytes([0x46])                    # ld b,(hl)      ; counter
    code += bytes([0x21, 0x81, 0xFF])        # ld hl,$FF81
    code += bytes([0x7E])                    # ld a,(hl)      ; lo
    code += bytes([0x80])                    # add a,b
    code += bytes([0x22])                    # ld (hl+),a     ; lo, hl -> hi
    code += bytes([0x7E])                    # ld a,(hl)      ; hi
    code += bytes([0xCE, 0x00])              # adc a,0
    code += bytes([0xA8])                    # xor b
    code += bytes([0x77])                    # ld (hl),a
    code += bytes([0xF0, 0x81])              # ldh a,($81)
    code += bytes([0xEA, 0x00, 0x80])        # ld ($8000),a (tile 0 row 0)
    code += bytes([0xF0, 0x82])              # ldh a,($82)
    code += bytes([0xEA, 0x01, 0x80])        # ld ($8001),a (tile 0 row 1)
    line0 = len(code)
    code += bytes([0xF0, 0x44, 0xA7])        # ldh a,($44); and a
    at = len(code)
    code += bytes([0x20, 0x00])              # jr nz, line0
    code[at + 1] = (line0 - (at + 2)) & 0xFF
    at = len(code)
    code += bytes([0x18, 0x00])              # jr main
    code[at + 1] = (main - (at + 2)) & 0xFF
    rom[0x150:0x150 + len(code)] = code
    checksum = 0
    for value in rom[0x134:0x14d]:
        checksum = (checksum - value - 1) & 255
    rom[0x14d] = checksum
    struct.pack_into('>H', rom, 0x14E,
                     (sum(rom[:0x14E]) + sum(rom[0x150:])) & 0xFFFF)
    return bytes(rom)


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else (
        ROOT / 'work' / 'gb-state' / 'gb-state-test.gb')
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(build())
    print(out)


if __name__ == '__main__':
    main()
