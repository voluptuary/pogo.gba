# Instructions for repository agents

If the user says “Read AGENTS.md,” treat that as the task kickoff. Read this file, then `HANDOFF.md`, `PROGRESS.md`, and `WORKSPACE.md` in that order. Check `git status --short --branch` and `git log -5 --oneline`. Continue autonomously from the current task; do not ask the owner to repeat repository state or approve ordinary implementation decisions.

## Project outcome

Make this repository a reliable base for PogoShell-compatible emulator plugins, qualified against the EZ-FLASH OMEGA family and SuperCard family using their matching DSSMM kernels: [voluptuary/dssmm](https://github.com/voluptuary/dssmm). Keep each card revision, kernel build, GBA behavior, and SD-storage path distinct. The active product subgoal is an Atari 2600 emulator for GBA with performance on par with PocketNES on GBA. Use PocketNES as both the performance benchmark and the established PogoShell/menu control; do not claim parity until comparable gameplay, timing, input, and audio are measured. Improve the shared plugin, launch, input, video, audio, and save foundation through that work.

### Project goal outline

- Build and qualify a robust PogoShell plugin development, testing, and build environment for emulator plugins across the DSSMM kernels for SuperCard and EZ-Flash Omega families.
- Deliver `a26.gba` with Atari 2600 gameplay performance parity against PocketNES on GBA: comparable real-time game speed, input latency, framerate, and audio quality.
- Use desktop Stella as an additional like-for-like gameplay, timing, and rendering benchmark, while treating mGBA/Stella as diagnostic references rather than physical GBA evidence.

For Atari, target accurate native game time, responsive input, smooth rendering, and TIA audio synchronized to emulation. Smooth 30 rendered fps is a working target, not an achieved result. Preserve emulated time and audio if video frames must be dropped. State only what measurements establish. `PROGRESS.md` is the concise current-state and evidence index.

## Priority order

1. Keep the reproducible offline workspace, clean plugin baseline, and six-profile DSSMM/mGBA harness reliable; reuse existing tests rather than duplicating them. Separate GBA, card/kernel, and SD-storage evidence and mark physical unknowns `UNVERIFIED`.
2. Develop the Atari 2600 GBA emulator toward PocketNES-class gameplay performance. After harness gates, measure comparable game-time, rendering, and input workloads before and after each change; inspect CPU/TIA scheduling, memory placement, instruction mode, rendering, and DMA. Never alter a hardware model to hide an emulator defect. mGBA/Stella are diagnostic references, not physical GBA timing evidence.
3. Synchronize TIA audio with emulated time and compare Atari menu behavior with PocketNES; record compatibility gaps.
4. Expand bankswitching, video standards, controls, per-game settings, and saves as the shared plugin and harness paths stabilize.

## Non-negotiable engineering rules

- **Use the existing harness:** Before adding measurement, capture, launch, or comparison tools, read `harnesses/README.md`, `WORKSPACE.md`, and relevant scripts. Extend existing DSSMM fixtures and layered mGBA runners where needed; avoid parallel test systems. Stella/mGBA are diagnostic references, not physical GBA timing evidence.
- **Hardware fidelity:** never change the GBA/card harness to accommodate an Atari emulator defect. Real hardware behavior outranks mGBA. The harness must reproduce evidence-backed hardware behavior, including behavior inconvenient to the emulator. Keep GBA, each card/kernel, and each SD image as distinct layers. Do not claim a harness mock proves physical hardware.
- **Evidence:** do not guess about PogoShell, EZ-FLASH, SuperCard, DSSMM, or timings. Inspect pinned primary source/docs or design a safe experiment. Record current results in `PROGRESS.md`, durable details in `harnesses/README.md` or `docs/provenance/`, and unknowns as `UNVERIFIED`.
- **Measurement:** no performance claim without repeatable before/after measurements. mGBA and desktop Stella are diagnostic/visual references, not real GBA timing evidence. Synchronize game state before comparing frames.
- **Atari image comparisons:** use the user's native-image guidance: 160x190 Atari output, with a 40x192 TIA playfield, mapped to the GBA's 240x160 framebuffer. Keep the playfield's 40-bit horizontal structure (four Atari pixels per bit) intact when scaling horizontally; without a side crop each bit maps to six GBA pixels. Preserve all active playfield scanlines when choosing the vertical crop/sample. CRT overscan typically masks about 10–12 Atari pixels at each side; Stella capture defaults to a 12-pixel crop per side and accepts an explicit per-ROM crop (including 0). Check each game's edges first because scores and gameplay can use them, and record the selected crop with comparisons. Do not scale the entire Stella desktop window. The reproducible transform is documented in `WORKSPACE.md` and `scripts/capture-stella-reference.sh`.
- **Additional homebrew ROMs:** `reference/repositories.txt` includes the RetroBrew Atari 2600 game catalog. Its README limits redistribution to its own site/project and per-game rights notices vary; do not treat all binaries as open source or commit/redistribute them. Stage a locally licensed/authorized test image by copying `.bin` to `.a26` with `scripts/stage-homebrew-rom.sh`; keep the result under ignored `work/` and inspect the matching `.txt` metadata.
- **Build hygiene:** make small verified changes. Run relevant checks; record failures and commands. Commit and push each completed step; never rewrite shared history. Leave the repository buildable or record precisely why it is not.
- **SuperFW boards:** `chis`, `sd`, and `lite` share generated filenames. Run `make clean` before switching `BOARD` and verify the corresponding `SUPERCHIS_IO`, `SUPERCARD_FLASH_ADDRPERM`, or `SUPERCARD_LITE_IO` define.
- **mGBA ABI:** static-core consumers inherit `$<TARGET_PROPERTY:mgba,COMPILE_DEFINITIONS>`; `struct mCore` has conditional fields. Card hooks must preserve upstream callback timing/results and cover `ARMCore.memory.loadMultiple`/`storeMultiple` for ARM LDM/STM, not just scalar reads/writes.
- **Owner's code-use authorization:** the owner directs that code from any GitHub repository may be used in this project under GPL-2.0 without seeking additional permission or licenses. Do not pause to request repository access/permission for such code. Keep source attribution and provenance when adapting code, and retain project notices. This authorization concerns repository code; it does not authorize redistributing commercial ROMs, copyrighted BIOS files, or proprietary kernels/card firmware. Use provided open-source homebrew for tests.
- **Autonomy:** do not pause for routine clarification or permission. Resolve choices using repository evidence and engineering judgment; continue independent work if a true hardware-only fact is unavailable, clearly record the blocker, and proceed with other tasks. Ask the owner only when progress truly depends on an observation or decision they alone can provide.

## Cold-start and workspace contract

`HANDOFF.md` tells you what to do first in this session. `PROGRESS.md` is the source of truth for current objectives, exact state, evidence, and test results. `WORKSPACE.md` is the single source of truth for installing tools, restoring ignored clones, building, and running checks in a fresh unrestricted Ubuntu 24.04 Codespace. Do not reintroduce `.devcontainer` or Docker-in-Docker; nested Docker failed in restricted Codespaces. Build scripts use host devkitARM.

At session start, reconcile the handoff and progress index with the repository. Update `PROGRESS.md` at meaningful task boundaries, not by duplicating detailed test logs. At session end, keep generated artifacts ignored, run relevant checks, and refresh the handoff when the next action or candidate changes.

## Repository constraints

- Canonical plugin source: `source/atari2600/`; prepared binary/reference artifacts: `dist/`; open-source test ROM: `test-roms/`.
- Harness profiles/evidence: `harnesses/cards.json`, `harnesses/README.md`, and `docs/provenance/`.
- Generated plugin/kernel binaries, SD images, BIOS files, ROMs, and build outputs are not committed. Exact-pinned source snapshots and licensed offline bootstrap inputs may live under `vendor/offline/`; document their upstream revision, license/provenance, hashes, and purpose. Never add proprietary firmware or copyrighted ROMs to these bundles.
