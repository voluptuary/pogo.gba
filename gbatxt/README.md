# GBAtxt — lightweight text/.md viewer & editor for DSSMM kernels

GBAtxt is a deliberately tiny PogoShell plugin (stage name `txt.gba`) for
viewing and editing `.txt` and `.md` files on the SD card. It opens the
kernel-selected file directly (SuperCard path string, or the EZ-Flash
staged copy at the ABI address — the same direct-open pattern as GBAvid),
with a minimal file browser only as fallback when launched without a
file. Target: small binary, fast load, instant key response.

## Controls

| Input | Editor | Browser / menus |
|---|---|---|
| D-pad | Move cursor (visual rows; soft-wrapped) | Select entry |
| A + Up/Down (hold A) | Cycle character (space → a–z → A–Z → 0–9 → punctuation → newline) | — |
| A (tap) | Insert space at cursor | Open / confirm |
| B | Delete character at cursor (at end of line: join next line) | Back / exit menu |
| L / R | Page up / page down | Page up/down |
| SELECT | Undo last edit | — |
| START | Save menu (Save / Save and exit / Resume) | — |
| L+R | Main menu (Resume / Save / Controls / About / Exit) | Main menu |

Menus follow the repository's PocketNES style shared with GBAvid/GBAmp3
(`*` marker, gray/light-blue text, `Controls`/`About` submenus, centered
`GBAtxt v<version>` footer, mixed-case two-column Controls pages).

## Behavior & limitations

- Files up to 64 KiB; larger files load truncated (status shown).
- CRLF/CR normalize to LF on load; tabs expand to the next multiple of
  4 columns. Saving writes the normalized text.
- Non-ASCII bytes are preserved on save but displayed as `?`
  (the character cycle set is printable ASCII plus newline).
- Display soft-wraps lines at 30 columns (break at last space, else hard).
- Undo is a 128-operation stack (insert/delete/replace/join/split).
- Save overwrites the opened file in place; there is no Save-As in v1.

## Build

```sh
source work/offline/devkitpro/devkitarm.sh
make -C gbatxt -j4        # -> gbatxt/txt.gba
```

Stage as `SYSTEM\PLUG\txt.gba` (and a copy named `md.gba` for `.md`
association). SD/FatFs layer is the shared gbaSD tree from
`../gbavid/gbaSD` (GPL-3.0-or-later); `ffconf.h` locally enables writes
(`FF_FS_READONLY 0`, minimize level 1) and `sc_disk.c` locally adds a
runtime-port `disk_write`. The EverDrive driver is stubbed out
(`edgba_stub.c`): DSSMM kernels are EZ-Flash/SuperCard only.

## Font note

The DSSMM kernels embed their own UI font (SuperFW `font_ascii_embedded`,
DE `asc126_new.h`: 12-row glyphs, 6 px advance) at build-specific ROM
addresses with no plugin-facing ABI, so GBAtxt keeps the embedded
PocketNES 8×8 font shared with GBAvid/GBAmp3 (~2.7 KB) for a stable
30×20 text grid on every kernel. Revisit only if DSSMM exposes a stable
plugin font pointer.
