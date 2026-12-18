# Merkin's Mix patches for Satoru

These files are the upstream-facing part of the Merkin's Mix delta: reapply
(or re-resolve) them whenever an upstream Satoru release is subtree-merged
into `satoru/`. They are reference diffs against the imported upstream tree,
not a replacement for the merge. Downstream-only work (DSSMM plugin wiring,
PocketNES-style text menu, variant builds, slimming) stays in this repository
and is not in these patches.

- `main-pogoshell-romname.patch` - applies to upstream `src/main.c` at Satoru
  v1.13 as imported (tree commit `93e7a67` in this repository). It bounds the
  PogoShell ABI string walk, advances past the plugin name's NUL before
  backtracking to the ROM basename, and replaces the fixed 32-byte `memcpy`
  with a terminated 31-char copy. The NUL advance fixes the 2026-12-17 finding
  (`6775d67`): a `while(*d)` scan leaves `d` on the NUL, so the second scan was
  a no-op, the backtrack stayed inside the plugin name, and every game was
  titled with the plugin name. The bounded walk and copy guard come from the
  earlier second-pass audit (`b16906e`).

Apply from the upstream repository root:

    patch -p1 < main-pogoshell-romname.patch

or to the imported subtree from this repository root:

    git apply --directory=satoru main-pogoshell-romname.patch

After a new upstream import, re-read the resulting block: the walk must
advance past both NUL-terminated strings before backtracking, stay inside
`[0x203fc08, 0x02040000)`, and always terminate `pogoshell_romname`.
