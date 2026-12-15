# Upstream patches for FluBBa's NGPGBA components

Current as of NGPGBA v0.6.4 downstream (2026-12-15). Linked from
FluBBaOfWard/NGPGBA#6. Each patch applies to its component's pristine
base below (verified by applying all five to fresh checkouts and
building upstream NGPGBA standalone):

- `main.patch` — NGPGBA `b7155bb` (v0.6.0): apply in the repo root
- `TLCS900H.patch` — TLCS900H `d5884bd`: apply in the submodule root
- `ARMZ80.patch` — ARMZ80 `920a177`: apply in the submodule root
- `GBA_Shared.patch` — GBA_Shared `1778b1b`: apply in the submodule root
- `NGPFlash.patch` — NGPFlash `be56050`: apply in the submodule root

Contents are fixes to upstream code only (flash/BIOS/SRAM/RTC bugs,
HI-chip flash completion, word-program path, timer fixes, GAS section
attributes, `encode_r0_pc` fast path). Downstream-only work is excluded
(PocketNES menu standardization, personal defaults, Z80 poll-slice skip,
flash overlay/MB layout, DSSMM plugin wiring, crt0 hook, version
strings) and remains in this repository. For licenses see
`THIRD_PARTY_NOTICES.md` in the repository root (NGPGBA entry); the
patch files themselves carry per-file "Modified in this repository"
notices matching the downstream tree.
