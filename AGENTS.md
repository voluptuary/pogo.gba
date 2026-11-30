# Instructions for repository agents

If the owner says “Read AGENTS.md,” treat it as the kickoff: read this file, then `HANDOFF.md`, `PROGRESS.md`, `WORKSPACE.md`; check `git status --short --branch` and `git log -5 --oneline`. Resume `PROGRESS.md` §1 autonomously; do not ask the owner to repeat repository state or approve ordinary implementation decisions.

## Goal

This repository is a **testing and development platform for emulation plugins for the GBA** (current work: PogoShell plugins). Current focus: the Atari 2600 plugin (`a26.gba`), developed toward PocketNES-class gameplay (speed, input, framerate, audio). Keep the reproducible offline build/test base and six-profile DSSMM SuperCard/EZ-Flash Omega harness reliable. PocketNES is the PogoShell control; desktop Stella and mGBA are diagnostic/visual references only — never real GBA timing evidence. State only measured results; mark unknowns `UNVERIFIED`. For Atari, target accurate native game time, responsive input, smooth rendering, and synchronized TIA audio; smooth 30 fps is a working target, not achieved. Preserve emulated time/audio if frames are dropped. `PROGRESS.md` is the concise current-state/evidence index.

## Priorities

1. Keep the offline workspace, clean plugin baseline, and six-profile DSSMM/mGBA harness reliable; reuse existing tests, don't duplicate them. Keep GBA, card/kernel, and SD-storage evidence separate; mark physical unknowns `UNVERIFIED`.
2. Develop the Atari 2600 GBA emulator toward PocketNES-class gameplay. After harness gates, measure comparable game-time/rendering/input workloads before and after each change (CPU/TIA scheduling, memory placement, instruction mode, rendering, DMA). Never alter a hardware model to hide an emulator defect.
3. Synchronize TIA audio with emulated time; compare Atari menu behavior with PocketNES and record gaps.
4. Expand bankswitching, video standards, controls, per-game settings, and saves once the shared plugin/harness paths are stable.

## Non-negotiable rules

- **Use the existing harness:** before adding measurement/capture/launch/comparison tools, read `harnesses/README.md`, `WORKSPACE.md`, and relevant scripts; extend existing DSSMM fixtures and layered mGBA runners, avoid parallel test systems.
- **Hardware fidelity:** never change the GBA/card harness to accommodate an emulator defect. Real hardware outranks mGBA; the harness must reproduce evidence-backed behavior, even when inconvenient to the emulator. Keep GBA, each card/kernel, and each SD image as distinct layers. A harness mock is not physical proof.
- **Evidence:** don't guess about PogoShell, EZ-FLASH, SuperCard, DSSMM, or timings. Inspect pinned primary docs or design a safe experiment. Current results → `PROGRESS.md`; durable details → `harnesses/README.md` or `docs/provenance/`; unknowns → `UNVERIFIED`.
- **Measurement:** no performance claim without repeatable before/after measurements; synchronize game state before comparing frames. mGBA/Stella are diagnostics.
- **Atari image comparisons:** 160x190 Atari output / 40x192 TIA playfield mapped to GBA 240x160. Preserve the playfield's 40-bit horizontal structure (four Atari pixels per bit; six GBA columns/bit without side crop) and all active scanlines when choosing a vertical crop. CRT overscan masks ~10–12 pixels/side; Stella capture defaults to no crop and accepts an explicit per-ROM crop (including 0). Check each game's edges (scores/gameplay use them), record the crop. Never scale the whole Stella desktop window. Reproducible transform: `WORKSPACE.md` and `scripts/capture-stella-reference.sh`.
- **Homebrew ROMs:** `reference/repositories.txt` lists the RetroBrew 2600 catalog; per-game rights vary — do not redistribute/commit its binaries. Stage licensed images by copying `.bin` → `.a26` with `scripts/stage-homebrew-rom.sh` under ignored `work/`; inspect matching `.txt` metadata.
- **Build hygiene:** small verified changes; run relevant checks; record failures and commands; commit and push each completed step; never rewrite shared history; leave the tree buildable or record why not.
- **Release notes:** public notes contain only user-visible features, fixes, and performance gains (a measured speedup counts as a feature). No hashes, asset/tag/source bookkeeping, harness/card/kernel/SD details, test status, or diagnostic logs; keep that evidence in `PROGRESS.md` and `docs/provenance/`.
- **SuperFW boards:** `chis`, `sd`, `lite` share generated filenames. `make clean` before switching `BOARD`; verify `SUPERCHIS_IO` / `SUPERCARD_FLASH_ADDRPERM` / `SUPERCARD_LITE_IO`.
- **mGBA ABI:** static-core consumers inherit `$<TARGET_PROPERTY:mgba,COMPILE_DEFINITIONS>`; `struct mCore` has conditional fields. Card hooks must preserve upstream callback timing/results and cover `ARMCore.memory.loadMultiple`/`storeMultiple` (ARM LDM/STM), not just scalar access.
- **Code-use authorization:** the owner permits code from any GitHub repository under GPL-2.0 without extra permission requests; keep attribution/provenance/notices. This does not authorize redistributing commercial ROMs, copyrighted BIOS files, or proprietary kernels/firmware; use provided open-source homebrew.
- **Documentation pointers stay current:** when editing `.md` files, update every in-file reference (backticked paths, “see …”, arrows, `→`) that points to files, headings moved/renamed, or scripts/docs you changed. Prefer repo-root-relative paths in backticks from repo docs unless the surrounding doc states otherwise; for docs under `harnesses/README.md` referencing `docs/provenance/*`, use `../docs/provenance/...` as written there. After doc edits, quickly verify links by checking targets exist (or `grep` the referenced names) before committing.
- **Autonomy:** don't pause for routine clarification. Resolve choices with repository evidence; if a hardware-only fact is unavailable, record the blocker and proceed with other tasks. Ask only when the owner's observation/decision is truly required.

## New-build harness checklist

Before testing or measuring a new build, follow `harnesses/README.md` → **New-build test playbook (first-try checklist)**. Minimum sequence:

1. `source work/offline/devkitpro/devkitarm.sh` in the shell; otherwise `test-baseline.sh` fails on the missing host toolchain.
2. `bash scripts/build-plugin.sh`, then `bash scripts/test-baseline.sh` and `bash scripts/verify-harness.sh`. The latter prints the **actual** plugin SHA read from the SD image.
3. Build direct mGBA runner targets if needed, then make a fresh SD image from the exact `source/atari2600/prototype.gba` under test. Qualification kernels come from `vendor/offline/kernels/` (SuperFW `.fw` as runner arg, EZ via `EZ_*_KERNEL_GBA` with `scripts/verify-ezflash-mgba.sh`); source-built DSSMM kernels are only for source-era comparisons.
4. **Re-read observer offsets after every relink** with `arm-none-eabi-nm`; the runner's `A26_ATARI_*_OFFSET` values are 15-bit IWRAM offsets (`0x03006154` → `0x6154`), not full addresses. Passing full addresses silently uses stale defaults and produces garbage with no precise gate.
5. A useful measurement requires `atari_start precise=1`, `atari_stop precise=1`, cartridge-range PC, plausible clock, zero `load_failures`, identical inputs before the start gate, and repeated runs. Fixed-frame captures are smoke tests, not synchronized comparisons.
6. Compare before/after only at the same state and renderer mode; render-skip modes legitimately have different capture hashes. Record physical GBA results as `UNVERIFIED`.
7. The six-profile exFAT gate is separate: build both runners, provide the licensed control inputs, restore one pristine image hash, and use the default 4 GiB image for qualification (`SIX_PROFILE_IMAGE_MIB=64` is debug only). Qualify with the same bundled prebuilt kernels via `EZ_*_KERNEL_GBA` and `SUPERFW_*_FW` overrides; the script prints each `kernel_sha256`.

## Workspace contract

`HANDOFF.md` is the cold-start pointer; `PROGRESS.md` is the source of truth for current objectives/state/evidence; `WORKSPACE.md` owns setup, restore, build, and checks for a fresh unrestricted Ubuntu 24.04 Codespace. No `.devcontainer` or Docker-in-Docker (nested Docker failed in restricted Codespaces); build scripts use host devkitARM. Reconcile handoff/progress with the checkout at session start; update `PROGRESS.md` at task boundaries, not with duplicated logs; at session end keep artifacts ignored, run checks, refresh the handoff.

Canonical plugin source: the current plugin's source directory (default `source/atari2600/`, selectable via `PLUGIN_SOURCE_DIR`); prepared artifacts: `dist/`; open-source test ROM: `test-roms/`. Harness profiles/evidence: `harnesses/cards.json`, `harnesses/README.md`, `docs/provenance/`. Generated binaries, ROMs, firmware, SD images, and build outputs are not committed. Pinned offline inputs may live under `vendor/offline/` with revision/license/hash/purpose documented; never add proprietary firmware or copyrighted ROMs there. Setup, build, and verification commands are plugin-agnostic: `PLUGIN_NAME` (default `a26`) and `PLUGIN_SOURCE_DIR` (default `source/atari2600`) select the plugin under test.
