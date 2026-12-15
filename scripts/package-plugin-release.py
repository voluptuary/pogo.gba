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
Keys: gbamp3 gbavid image ngpgba pceadvance pocketnes s8gba satoru
Binaries come from candidate/ (the tracked release binaries).
"""
import re
import sys
import zipfile

ROOT = "."
GBASD = "gbavid/gbaSD/LICENSE"
SHARED = "ngpgba/source/Shared/LICENSE.txt"

# key -> (binary arcname pairs from candidate/, license file pairs
# (in-tree path, zip arcname), THIRD_PARTY_NOTICES section headings)
PLUGINS = {
    "gbamp3": (
        [("candidate/mp3.gba", "mp3.gba")],
        [(GBASD, "LICENSES/gbaSD-LICENSE-GPL-3.0.txt"),
         ("gbamp3/helix/LICENSE", "LICENSES/helix-LICENSE-GPL-3.0.txt")],
        ["Helix MP3 decoder", "gbaSD"],
    ),
    "gbavid": (
        [("candidate/agv.gba", "agv.gba")],
        [(GBASD, "LICENSES/gbaSD-LICENSE-GPL-3.0.txt")],
        ["gbaSD (SD card access", "argie EZ-FLASH", "AGV offline converter"],
    ),
    "image": (
        [("candidate/jpg.gba", "jpg.gba"), ("candidate/jpeg.gba", "jpeg.gba"),
         ("candidate/png.gba", "png.gba"), ("candidate/gif.gba", "gif.gba"),
         ("candidate/bmp.gba", "bmp.gba")],
        [(GBASD, "LICENSES/gbaSD-LICENSE-GPL-3.0.txt"),
         ("image/plugin/tjpgd-LICENSE.txt", "LICENSES/tjpgd-LICENSE.txt"),
         ("gen:picojpeg", "LICENSES/picojpeg-LICENSE.txt")],
        ["gbaSD (SD card access", "picojpeg (JPEG", "AGoodShell PNG",
         "TJpgDec (JPEG"],
    ),
    "ngpgba": (
        [("candidate/ngc.gba", "ngc.gba"), ("candidate/ngp.gba", "ngp.gba")],
        [(SHARED, "LICENSES/GBA_Shared-LICENSE.txt"),
         ("ngpgba/source/Shared/ECL/COPYING", "LICENSES/ECL-COPYING.txt")],
        ["NGPGBA (Neo Geo Pocket"],
    ),
    "pceadvance": (
        [("candidate/pce.gba", "pce.gba")],
        [("pceadvance/src/SOURCE.TXT", "LICENSES/SOURCE.TXT")],
        ["PCEAdvance (PC Engine"],
    ),
    "pocketnes": (
        [("candidate/nes.gba", "nes.gba")],
        [],
        ["PocketNES (NES emulator"],
    ),
    "s8gba": (
        [("candidate/sms.gba", "sms.gba"), ("candidate/gg.gba", "gg.gba"),
         ("candidate/sg.gba", "sg.gba"), ("candidate/sc.gba", "sc.gba"),
         ("candidate/rom.gba", "rom.gba")],
        [("s8gba/source/Shared/LICENSE.txt", "LICENSES/GBA_Shared-LICENSE.txt")],
        ["S8GBA (Sega 8-bit"],
    ),
    "satoru": (
        [("candidate/satoru_ezflash.gba", "satoru_ezflash.gba"),
         ("candidate/satoru_supercard.gba", "satoru_supercard.gba")],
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
    for i in range(1, len(parts), 2):
        head = parts[i][3:]
        body = parts[i] + (parts[i + 1] if i + 1 < len(parts) else "")
        for h in headings:
            if h in head:
                want[h] = body
    missing = [h for h in headings if h not in want]
    if missing:
        raise SystemExit(f"{key}: notices sections not found: {missing}")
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
    z = zipfile.ZipFile(out)
    print(out, z.namelist())


if __name__ == "__main__":
    main()
