# StellaDS architecture audit for GBA optimization (2026-11-26, historical)

Source review of StellaDS Phoenix Edition commit `50dbad2f...` (GPL-2.0, ignored `work/ref-stellads/`). StellaDS targets DS ARM9 (different clock/caches/TCM/display/audio); none of this proves GBA behavior. Accepted/rejected outcomes are recorded here; current candidate: `PROGRESS.md`.

## Relevant ideas and what happened here

- **Local 6502 PC / per-cartridge dispatch:** StellaDS keeps `PC` local and has 4K/F8/F6/F4 drivers sharing opcode bodies. The port's `program_counter` is global (387 refs). A local-PC substitution overflowed IWRAM (static end `0x3009524`, ~5 KiB past the region) and was reverted. Per-cartridge fast paths remain a future option; StellaDS's 4K ROM-write/open-bus shortcut must not be applied globally.
- **Direct memory stores:** StellaDS `PageAccess`/`poke_small()` bypass the bus for known RAM. The port's `fast_store()` inline version crowded sampled stack; a shared IWRAM helper was 0.111% slower (153,937,508 → 154,107,903 cycles, TV10→41, identical captures `c11fdf92…`). Both reverted.
- **Code/data placement:** StellaDS uses ITCM/DTCM; on GBA, IWRAM is much tighter. `mainloop()`≈21.5 KB, `decWrite()`≈1.6 KB in ROM; moving it wholesale is unjustified without a full IWRAM/stack map.
- **Rendering/TIA pacing:** StellaDS is cycle-timestamped with DMA/affine scaling; this port composes TIA in `tv_raster1()` and writes Mode 3 VRAM pixels directly (`put_image()` is a no-op, so DMA alone adds a staging copy). GBA PPU is a fixed-function display engine, not a programmable GPU: it cannot run CPU/TIA state machines.
- **Audio:** StellaDS polynomial tables informed TIA audio work; its DS sound path cannot fix the measured emulation/audio clock mismatch (see `tia-audio.md`).

## Rejected offload experiments

- **Mode 4 packed-index prototype:** PPU palette does RGB lookup; index buffer matched the EWRAM cache (38,400 bytes) and start/stop state, and cycles fell 116,380,800 → 113,108,737 (2.81%). **Rejected**: scanout differed from Mode 3 by 32 pixels on one scanline (`POGO_TRACE_ATARI_INDEXED_VIDEO=1` traced zero cache mismatches, 32 RGB scanout mismatches), cause not isolated. A separate non-paired diagnostic found 184 mismatches first at `(47,112)`; do not combine counts across different image/storage setups — mGBA samples scanout after a whole GBA frame, so VRAM can be newer than rendered lines. `A26_RENDER_MODE=mode4` remains opt-in; default Mode 3.
- **Earlier Mode 4 pair-packed attempt:** 153,937,508 → 164,696,222 cycles (~7% slower) with mismatch; reverted.
- **GBA OBJ compositor / BG-assisted compositor:** plausible but unsafe without time-stamped TIA events synchronized to the LCD beam, collision latches, and 40-bit playfield preservation; H-Blank OAM restrictions make OBJ riskiest. No validated implementation.
- **`CTRLPF` line-start hoist:** state matched but pixel-cache/VRAM hashes diverged because `CTRLPF` can change mid-line; reverted. Event-aware refresh (see performance baseline) is the accepted version.

## Source pointers (pinned revision)

[M6502Low.cpp](https://github.com/wavemotion-dave/StellaDS/blob/50dbad2f068364f6c3892f379ac4212803784607/arm9/source/emucore/M6502Low.cpp) · [System.hxx](https://github.com/wavemotion-dave/StellaDS/blob/50dbad2f068364f6c3892f379ac4212803784607/arm9/source/emucore/System.hxx) · [TIA.cpp](https://github.com/wavemotion-dave/StellaDS/blob/50dbad2f068364f6c3892f379ac4212803784607/arm9/source/emucore/TIA.cpp) · [StellaDS.cpp](https://github.com/wavemotion-dave/StellaDS/blob/50dbad2f068364f6c3892f379ac4212803784607/arm9/source/StellaDS.cpp) · [Nintendo AGB Programming Manual](https://mutantstargoat.com/~nuclear/tmp/gba_prog_manual.pdf). All measurements above are mGBA diagnostics; physical GBA PPU timing `UNVERIFIED`.
