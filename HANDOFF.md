# Session kickoff

When the owner says “Read AGENTS.md,” treat it as the task kickoff. Read `AGENTS.md`, this file, `PROGRESS.md`, and `WORKSPACE.md` in that order; then check `git status --short --branch` and `git log -5 --oneline`. Resume `PROGRESS.md` §1 without asking the owner to repeat context. Reconcile stale state against the checkout before acting.

## Current checkpoint

- **Project goal:** Provide a robust PogoShell plugin build/test environment across DSSMM SuperCard and EZ-Flash Omega kernels, and bring `a26.gba` to PocketNES-class real-time Atari 2600 gameplay, input, framerate, and audio performance, with Stella as an additional like-for-like benchmark.
- **Product subgoal:** Develop the Atari 2600 GBA emulator toward PocketNES-class performance; compare matching gameplay, timing, input, and audio rather than treating an isolated emulator score as parity.
- **Next task:** Continue the measured Atari optimization pass in `PROGRESS.md` §1. Inspect `draw_vector1()` for one bounded local/table change that preserves the 44-byte sampled IWRAM stack margin, or profile full-screen scaling On.
- **Candidate:** `candidate/a26.gba`, SHA-256 `1b712e0fd757c2cf6858a281b3604fe6224af94a00a301d0aa2bf3b01fe291e8`. Display scaling Off is the default; On is full-screen resampled, Off is centered 1:1.
- **Latest gates:** On 2026-11-28, `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and `SNAILMAZE_ROM=work/test-roms/minimal.nes scripts/verify-six-profile-image.sh` passed. Accepted raster/input/VRAM-pointer changes reduced the identical-state mGBA window from 130,890,554 to 117,342,823 cycles; state and output hashes matched. The four-color-local candidate was rejected.
- **Limits:** mGBA timing is diagnostic only. Physical GBA timing, input latency, and sound are `UNVERIFIED`. The optimization candidate has no prerelease; the published scaling prerelease contains an earlier binary. Check `PROGRESS.md` and linked provenance for details.
- **Shared context:** Six DSSMM profiles and their evidence are in `harnesses/cards.json` and `harnesses/README.md`. Offline setup and commands are in `WORKSPACE.md`.

This file is only the recovery index. Durable project rules belong in `AGENTS.md`, current status/evidence pointers in `PROGRESS.md`, and setup instructions in `WORKSPACE.md`.
