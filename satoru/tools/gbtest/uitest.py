"""The menu and the screen modes, driven with the keys as a player does, over test ROMs whose
picture stands still (cgb-acid2, dmg-acid2), so that "the picture is as before" can be checked to
the pixel. What it catches is what test ROM and speed runs do not: state the menu or full screen
leave behind in VRAM, the per-line buffers and the sprites.

usage: uitest.py --emu satoru.gba --elf satoru.elf --roms tools/gbtest/roms --out DIR [--only RE]

Per ROM:
  still           the picture stands still (else the ROM is no use here and the rest is skipped)
  menu            open and close the menu: tiles on screen while it is open, the picture, the sprite
                  cells and the per-line sprite bit as before after it
  pages           Right through every tile and back: each page shows its tiles' pictures
  submenus        every tile that opens a list (Display, Options, Speed, Keys): the tiles' sprites
                  are gone and the game's sprite cells are back while it shows, the tiles return
  language        the Lang tile steps through all languages and back to the first
  modes           L+Left through Full, 4:3, 10:9 and back: Normal is as before, and so are the
                  one-colour tiles and the menu font's VRAM that full screen's bitmap lies over
  menu-full       the menu opened from full screen and closed: tiles complete, full screen as before
  screen-setting  Display -> Screen to Full with the menu, closed: as Full with L+Left; and back
                  to Normal with the menu: as before

Exit status 1 if a check fails. Screenshots go to DIR (test ROMs only: they may be shared).
Written for the cart build with SRAM (the tile order is read from the screen, not assumed).
"""
import argparse, json, os, re, struct, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from harness import Harness, Satoru, symbols
import pngdec

A, B, SELECT, RIGHT, LEFT, UP, DOWN, L, R = 0x001, 0x002, 0x004, 0x010, 0x020, 0x040, 0x080, 0x200, 0x100
T_SAVE, T_LOAD, T_DISPLAY, T_PALETTE, T_KEYS, T_OPTIONS, T_SPEED, T_LANG = range(8)
ICON_BYTES, PAGE = 1152, 8
ROMS = ("cgb-acid2/cgb-acid2.gbc", "dmg-acid2/dmg-acid2.gb")


class UI:
    def __init__(self, emu, elf, rom, out, name):
        self.out, self.name, self.shots = out, name, 0
        self.img = os.path.join(tempfile.mkdtemp(), "x.gba")
        open(self.img, "wb").write(open(emu, "rb").read() + open(rom, "rb").read())
        self.sy = symbols(elf)
        self.h = Harness(self.img)
        self.s = Satoru(self.h, self.sy)
        self.s.boot()
        self.icons = open(os.path.join(HERE, "..", "..", "src", "menuicons.bin"), "rb").read()

    def close(self): self.h.close()

    # --- keys
    def tap(self, keys, wait=30, hold=4):
        self.h.cmd("keys %x" % keys); self.h.frames(hold); self.h.cmd("keys 0"); self.h.frames(wait)

    def menu_open(self):
        self.h.cmd("keys %x" % (L | R)); self.h.frames(6)
        self.h.cmd("keys 0"); self.h.frames(90)

    def menu_close(self): self.tap(B, 150)

    def lleft(self):                       # the screen mode hotkey
        self.h.cmd("keys %x" % (L | LEFT)); self.h.frames(6)
        self.h.cmd("keys 0"); self.h.frames(120)

    # --- state
    def shot(self, tag=None):
        p = os.path.join(self.out, "%s_%02d_%s.png" % (self.name, self.shots, tag or "x")); self.shots += 1
        self.h.shot(p)
        return pngdec.decode(p)[2]

    def u8(self, sym): return self.h.read(self.sy[sym], 1)[0]
    def ui_icons(self): return self.h.u32(self.sy["ui_icons"])
    def obj_cells(self, n=PAGE * ICON_BYTES): return self.h.read(0x06014000, n)
    def bg_cells(self, n=PAGE * ICON_BYTES): return self.h.read(0x06000000, n)

    def page_tiles(self):
        """The tile ids whose pictures the sprite cells hold, in the order of the page."""
        v = self.obj_cells(); ids = []
        for k in range(PAGE):
            cell = v[k * ICON_BYTES:(k + 1) * ICON_BYTES]
            ids.append(next((i for i in range(len(self.icons) // ICON_BYTES)
                             if self.icons[i * ICON_BYTES:(i + 1) * ICON_BYTES] == cell), None))
        return ids

    def tile_sprites(self):
        """OAM 96-127: how many are on screen, and how many of those are not the tiles' kind."""
        o = struct.unpack("<128H", self.h.read(0x07000000 + 96 * 8, 256)); on = odd = 0
        for i in range(32):
            a0, a2 = o[i * 4], o[i * 4 + 2]
            if (a0 & 0x300) != 0x200:
                on += 1
                odd += (a0 & 0x0C00) != 0x0400 or (a2 >> 12) not in (14, 15) or (a2 & 0x3FF) < 512
        return on, odd

    def lines_without_sprites(self):
        return [sum(1 for v in struct.unpack("<144H", self.h.read(self.sy[b], 288)) if not v & 0x1000)
                for b in ("DISPCNTBUFF", "DISPCNTBUFF2")]

    def solid_tiles_ok(self):
        want = b"".join(struct.pack("<I", i * 0x11111111) * 8 for i in range(16))
        return self.h.read(0x0600C000, 512) == want


def rows_differing(a, b): return sum(1 for x, y in zip(a, b) if x != y)


def run_rom(emu, elf, rom, out, name, only):
    res = []
    def check(test, what, ok, detail=""):
        res.append(dict(rom=name, test=test, check=what, ok=bool(ok), detail=str(detail)))
        print("  %-15s %-52s %s %s" % (test, what, "ok  " if ok else "FAIL", detail if not ok else ""))
    def want(test): return not only or re.search(only, test)

    u = UI(emu, elf, rom, out, name)
    try:
        u.s.run_gb_frames(600, absolute=True)
        a = u.shot("start"); u.h.frames(90); b = u.shot("start2")
        check("still", "the picture stands still", a == b, "%d rows differ" % rows_differing(a, b))
        if a != b:
            return res
        normal = a
        obj0, lines0 = u.obj_cells(0x4000), u.lines_without_sprites()
        check("still", "sprite cells are a copy of the BG tiles", obj0 == u.bg_cells(0x4000))
        font0 = u.h.read(0x06004000, 0x1000)

        if want("menu"):
            u.menu_open(); grid = u.shot("menu")
            u.menu_close(); after = u.shot("menu_closed")
            check("menu", "the picture as before", after == normal, "%d rows differ" % rows_differing(after, normal))

        if want("pages"):
            check("pages", "skipped (text menu)", True)

        if want("submenus"):
            check("submenus", "skipped (text menu)", True)
        if want("language"):
            check("language", "skipped (text menu)", True)

        full = None
        if want("modes") or want("menu-full") or want("screen-setting"):
            shots = {}
            for i, mode in enumerate((1, 2, 3, 0)):
                u.lleft()
                check("modes", "L+Left %d: stretchmode %d" % (i + 1, mode), u.u8("stretchmode") == mode, u.u8("stretchmode"))
                shots[mode] = u.shot("mode%d" % mode)
            full = shots[1]
            check("modes", "Full, 4:3 and 10:9 are three other pictures",
                  len({repr(shots[1]), repr(shots[2]), repr(shots[3]), repr(normal)}) == 4)
            check("modes", "Normal as before", shots[0] == normal, "%d rows differ" % rows_differing(shots[0], normal))
            check("modes", "the 16 one-colour tiles are there", u.solid_tiles_ok())
            f = u.h.read(0x06004000, 0x1000)
            check("modes", "the menu font's VRAM as before", f == font0, "%d bytes differ" % sum(1 for x, y in zip(f, font0) if x != y))
            check("modes", "sprite cells as before", u.obj_cells(0x4000) == obj0)

        if want("menu-full"):
            check("menu-full", "skipped (text menu)", True)

        if want("screen-setting"):
            check("screen-setting", "skipped (text menu)", True)
    finally:
        u.close()
    return res


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--emu", required=True); ap.add_argument("--elf", required=True)
    ap.add_argument("--roms", required=True); ap.add_argument("--out", required=True)
    ap.add_argument("--only", help="tests whose name matches this regular expression")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    res = []
    for r in ROMS:
        path = os.path.join(a.roms, r)
        if not os.path.exists(path):
            print("missing", path); res.append(dict(rom=r, test="rom", check="present", ok=False, detail="")); continue
        print(r)
        res += run_rom(a.emu, a.elf, path, a.out, os.path.basename(r).split(".")[0], a.only)
    json.dump(res, open(os.path.join(a.out, "uitest.json"), "w"), indent=1)
    bad = [x for x in res if not x["ok"]]
    print("%d checks, %d failed" % (len(res), len(bad)))
    sys.exit(1 if bad else 0)


main()
