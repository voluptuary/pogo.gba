# DSSMM plugin vendoring: the drop-in contract

DSSMM vendors each plugin directory of this repository into
`third_party/<name>` (for example `2600gba/` → `third_party/a26`). The
goal of this contract is that a roll is a **copy**, never a three-way
merge: DSSMM takes the plugin directory at a pogo.gba commit, copies it
over its vendored copy, and builds it with its lane scripts.

## Rules this repository keeps

1. **Self-contained directory.** Every build input (sources, headers,
   Makefile, scripts, assets needed to build) lives inside the plugin
   directory or at a documented sibling path that the `third_party/`
   layout preserves: `gbamp3`, `gbatxt` and `image` build against
   `../gbavid/gbaSD` (one shared gbaSD tree, never a duplicate copy).
   Generated outputs (`*.gba`, `*.elf`, objects) are never
   committed; `current/` at the repository root holds the published
   release binaries and `pceadvance/pce.gba` was removed as a stale
   generated payload (2026-12-22).
2. **LF line endings.** `.gitattributes` sets `text=auto eol=lf` for the
   whole repository (binary and vendored trees excluded). Do not
   reintroduce CRLF in a plugin tree: a mixed-ending tree turns the next
   roll into a full-tree diff.
3. **No DSSMM-only edits inside the tree.** Kernel-specific behaviour is
   selected by the documented switches below, never by editing the
   vendored copy. If a lane needs something new, it is added here first
   as a switch.
4. **Stock EZ-Flash kernel compatibility.** DSSMM is a fork of the
   EZ-Flash kernels, and the same plugin binaries run on both. Card code
   detects the environment at runtime (for example `sc_disk.c`'s
   SuperCard/Lite/Chis port probe and the EZ-Flash staged-copy launch
   path); never assume a DSSMM-only ABI feature unconditionally.
5. **Version strings** follow `AGENTS.md`: upstream-tracked plugins carry
   the pinned upstream version (`NGPGBA V0.6.0`, `S8GBA V1.1.9`,
   `PocketNES 9.98`, `Satoru v1.20`); plugins without an active upstream
   increment normally.

## Switches available to DSSMM lanes

| Plugin | Interface |
|---|---|
| Satoru | `make -C satoru VARIANT=ezflash` (EZ-Flash family) or `VARIANT=supercard` (SuperCard family, sets `SLOW_ROM_CART=1`); `RTCSUPPORT=0` builds for carts without a clock |
| 2600 GBA | `2600gba/build.sh` (honours `A26_OPT_LEVEL`, `A26_LTO`, `A26_RENDER_MODE`, `A26_FIXTURE`) |
| GBAmp3 | `make -C gbamp3` (SD layer shared with `gbavid/gbaSD`) |
| GBAtxt | `make -C gbatxt` |
| GBAvid | `make -C gbavid/plugin` |
| Image | `make -C image/plugin` |
| NGPGBA | `make -C ngpgba` (cartridge) or `TARGET=ngpgba_mb BUILD=build_mb` (multiboot) |
| PCEAdvance | `make -C pceadvance` (ARM SDT 2.51 under Wine) |
| PocketNES | `make -C pocketnes` (the lanes normally stage the release `nes.gba` instead) |
| S8GBA | `make -C s8gba` |

## The roll, on the DSSMM side

1. Copy `third_party/<name>` from this repository at the chosen commit.
2. Apply **no local edits** inside the vendored tree: no per-file charter
   headers, no per-lane patches. Provenance lives in DSSMM's
   `third_party/<name>/UPSTREAM.md` and its LICENSES directory, outside
   the copied files.
3. Build with the lane script; see the table above for the entry point.

If a lane genuinely needs different behaviour, the change belongs in
this repository behind a switch (and is documented in the plugin's
README), so the next roll picks it up.

## Per-plugin notes

- **PocketNES**: the lanes stage the release `nes.gba` binary; the source
  tree is the provenance/rebuild input.
- **PCEAdvance**: the build needs the proprietary ARM SDT 2.51 toolchain;
  `pce.gba` is a generated payload, not a source file.
- **Satoru**: `VARIANT` selects the flash-cart family; `RTCSUPPORT=0`
  covers clockless carts and links (verified 2026-12-22).
