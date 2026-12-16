#!/usr/bin/env python3
"""Assemble a plugin release zip with only plugin-relevant licenses.

Repo-wide license docs live at the repository root (LICENSE,
THIRD_PARTY_NOTICES.md); plugin-specific license texts stay in each
plugin's folder at their in-tree locations. A release zip contains:
the plugin binary(ies), LICENSES/LICENSE (repo GPL text, covering this
repository's modifications), LICENSES/NOTICES.md (the excerpt of
THIRD_PARTY_NOTICES.md for this plugin, generated here so it cannot
drift from the master record), and this plugin's component license
texts. No other plugins' notices are included.

Usage: python3 scripts/package-plugin-release.py <key> <out.zip>
Keys: a26 gbamp3 gbavid gbatxt image ngpgba pceadvance pocketnes s8gba satoru
Binaries come from current/ (the tracked release binaries).
"""
import re
import sys
import zipfile

ROOT = "."
GBASD = "gbavid/gbaSD/LICENSE"
SHARED = "ngpgba/source/Shared/LICENSE.txt"

# key -> (binary arcname pairs from current/, license file pairs
# (in-tree path, zip arcname), THIRD_PARTY_NOTICES section headings)
PLUGINS = {
    "a26": (
        [("current/a26.gba", "a26.gba")],
        [("2600gba/COPYING", "LICENSES/a26-COPYING-GPL-3.0.txt"),
         ("2600gba/NOTICE.txt", "LICENSES/a26-NOTICE.txt")],
        ["a26 / Atari 2600"],
    ),
    "gbatxt": (
        [("current/txt.gba", "txt.gba")],
        [(GBASD, "LICENSES/gbaSD-LICENSE-GPL-3.0.txt"),
         ("gbatxt/LICENSE-dssmm-font-apache-2.0.txt", "LICENSES/dssmm-font-LICENSE-APACHE-2.0.txt")],
        ["gbaSD (SD card access", "GBAtxt (text/.md"],
    ),
    "gbamp3": (
        [("current/mp3.gba", "mp3.gba")],
        [(GBASD, "LICENSES/gbaSD-LICENSE-GPL-3.0.txt"),
         ("gbamp3/helix/LICENSE", "LICENSES/helix-LICENSE-GPL-3.0.txt")],
        ["Helix MP3 decoder", "gbaSD"],
    ),
    "gbavid": (
        [("current/agv.gba", "agv.gba")],
        [(GBASD, "LICENSES/gbaSD-LICENSE-GPL-3.0.txt")],
        ["gbaSD (SD card access", "argie EZ-FLASH", "AGV offline converter"],
    ),
    "image": (
        [("current/jpg.gba", "jpg.gba"), ("current/jpeg.gba", "jpeg.gba"),
         ("current/png.gba", "png.gba"), ("current/gif.gba", "gif.gba"),
         ("current/bmp.gba", "bmp.gba")],
        [(GBASD, "LICENSES/gbaSD-LICENSE-GPL-3.0.txt"),
         ("image/plugin/tjpgd-LICENSE.txt", "LICENSES/tjpgd-LICENSE.txt"),
         ("gen:picojpeg", "LICENSES/picojpeg-LICENSE.txt")],
        ["gbaSD (SD card access", "picojpeg (JPEG", "AGoodShell PNG",
         "TJpgDec (JPEG"],
    ),
    "ngpgba": (
        [("current/ngc.gba", "ngc.gba"), ("current/ngp.gba", "ngp.gba")],
        [(SHARED, "LICENSES/GBA_Shared-LICENSE.txt"),
         ("ngpgba/source/Shared/ECL/COPYING", "LICENSES/ECL-COPYING.txt")],
        ["NGPGBA (Neo Geo Pocket"],
    ),
    "pceadvance": (
        [("current/pce.gba", "pce.gba")],
        [("pceadvance/src/SOURCE.TXT", "LICENSES/SOURCE.TXT")],
        ["PCEAdvance (PC Engine"],
    ),
    "pocketnes": (
        [("current/nes.gba", "nes.gba")],
        [],
        ["PocketNES (NES emulator"],
    ),
    "s8gba": (
        [("current/sms.gba", "sms.gba"), ("current/gg.gba", "gg.gba"),
         ("current/sg.gba", "sg.gba"), ("current/sc.gba", "sc.gba"),
         ("current/rom.gba", "rom.gba")],
        [("s8gba/source/Shared/LICENSE.txt", "LICENSES/GBA_Shared-LICENSE.txt")],
        ["S8GBA (Sega 8-bit"],
    ),
    "satoru": (
        [("current/satoru_ezflash.gba", "satoru_ezflash.gba"),
         ("current/satoru_supercard.gba", "satoru_supercard.gba")],
        [("2600gba/COPYING", "LICENSES/a26-COPYING-GPL-3.0.txt"),
         ("2600gba/NOTICE.txt", "LICENSES/a26-NOTICE.txt"),
         ("satoru/src/minilzo.107/COPYING", "LICENSES/minilzo-COPYING-GPL-2.0.txt"),
         ("satoru/LICENSE", "LICENSES/satoru-LICENSE-GPL-2.0.txt")],
        ["Satoru", "miniLZO", "a26 / Atari 2600"],
    ),
}


def picojpeg_license():
    for line in open("image/plugin/picojpeg.h", encoding="utf-8", errors="replace"):
        if "Public domain" in line:
            return (line.strip().strip("/") + "\n\n").encode()
    raise SystemExit("picojpeg public-domain line not found")


def notices_excerpt(key, headings):
    text = open("THIRD_PARTY_NOTICES.md", encoding="utf-8").read()
    parts = re.split(r"(?m)^(## .*)$", text)
    want = {}
    counts = {}
    for i in range(1, len(parts), 2):
        head = parts[i][3:]
        body = parts[i] + (parts[i + 1] if i + 1 < len(parts) else "")
        for h in headings:
            # Prefix match, not substring: a heading such as
            # "miniLZO (bundled in Satoru)" must not shadow the
            # section it merely mentions ("Satoru").
            if head.startswith(h):
                counts[h] = counts.get(h, 0) + 1
                want[h] = body
    missing = [h for h in headings if counts.get(h, 0) != 1]
    if missing:
        raise SystemExit(
            f"{key}: notices sections must match exactly one heading each: {missing}")
    header = (
        f"# Third-party notices — {key}\n\n"
        "Excerpted from THIRD_PARTY_NOTICES.md in "
        "https://github.com/voluptuary/pogo.gba (the full repo-wide record). "
        "Repository-authored code and modifications are GPL-2.0 (see "
        "LICENSE in this archive); upstream components remain under their "
        "own terms below.\n\n"
    )
    return (header + "".join(want[h] for h in headings)).encode()


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in PLUGINS:
        raise SystemExit(__doc__)
    key, out = sys.argv[1], sys.argv[2]
    binaries, licenses, headings = PLUGINS[key]
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for src, arc in binaries:
            z.write(src, arc)
        z.write("LICENSE", "LICENSES/LICENSE")
        z.writestr("LICENSES/NOTICES.md", notices_excerpt(key, headings))
        for src, arc in licenses:
            if src.startswith("gen:picojpeg"):
                z.writestr(arc, picojpeg_license())
            else:
                z.write(src, arc)
    with zipfile.ZipFile(out) as z:
        bad = z.testzip()
        if bad is not None:
            raise SystemExit(f"{out}: corrupt zip member: {bad}")
        print(out, z.namelist())


if __name__ == "__main__":
    main()
