#!/usr/bin/env python3
"""Generate sms-psgdac.sms: SN76496 DAC playback test.

Original Z80 code. Plays a deterministic waveform by writing the
noise-channel attenuation ($E0|att) at a steady busy-loop rate,
stepping through a 32-entry table approximating one sine period,
then repeats forever. At ~6 kHz update rate with a 32-step table
the fundamental is ~195 Hz; a sample-accurate emulator renders a
clean periodic waveform, while frame-collapsed rendering (only
the last write per frame reaching the mixer) yields a held-value
mess — the classic "speech samples don't work" symptom.

Also enables tone channel 0 at a fixed pitch as a control.

Header: plain SMS ROM with TMR SEGA header. CRC32 printed.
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

def psg(val):
    emit(0x3E, val, 0xD3, 0x7F)   # out ($7F),a -- SMS PSG port

emit(0xF3)                    # di
emit(0x31, 0xF0, 0xDF)        # ld sp,$DFF0
reg(0x06, 0); reg(0xE0, 1); reg(0xFF, 2); reg(0xFF, 5); reg(0xFF, 6); reg(0x00, 7)
psg(0x81)   # tone0 freq low = 1 (period 1: DAC carrier)
psg(0x80)   # tone0 freq high = 0
psg(0x9F)   # tone1 att 15 (off)
psg(0xBF)   # tone2 att 15 (off)
psg(0xFF)   # noise att 15 (off) -- DAC loop writes tone0 att ($90|att)

label("playloop")
emit(0x21, 0x00, 0x00); fixups.append((len(code) - 2, "wavtab", 3))  # ld hl,wavtab
label("periodloop")
emit(0x06, 0x20)        # ld b,32 (steps per period)
label("steploop")
emit(0x7E)              # ld a,(hl)      table byte = $E0|att
emit(0xD3, 0x7F)        # out ($7F),a
emit(0x23)              # inc hl
emit(0x0E, 0x2C)        # ld c,44        delay count
label("delayloop")
emit(0x0D)              # dec c
jr("delayloop", 0x20)   # jr nz,delayloop  (13cy per iter; 44*13+overhead ~ 600cy/step)
emit(0x05)              # dec b
jr("steploop")
# after 32 steps HL = wavtab+32: reset HL (cheap: ld hl,wavtab again)
emit(0x21, 0x00, 0x00); fixups.append((len(code) - 2, "wavtab", 3))
jr("periodloop")
label("wavtab")
# sine-ish attenuation table: att 15..0 by |sin| (loud at peaks, silent at crossings)
import math
tab = []
for i in range(32):
    s = abs(math.sin(2 * math.pi * i / 32))
    att = round(15 - 15 * s)
    tab.append(0x90 | att)
emit(*tab)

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
out = pathlib.Path(__file__).with_name("sms-psgdac.sms")
out.write_bytes(bytes(rom))
print(out, len(rom), "crc32=%08X" % (binascii.crc32(bytes(rom)) & 0xFFFFFFFF), "code", len(code))
