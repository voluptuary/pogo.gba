# Session kickoff

On a cold start, saying “Read AGENTS.md” is sufficient. Follow the instructions there without waiting for another prompt.

1. Read `AGENTS.md`, this file, `PROGRESS.md`, then `WORKSPACE.md` completely.
2. Run `git status --short --branch` and `git log -5 --oneline`; reconcile repository state with `PROGRESS.md`.
3. Confirm the host matches `WORKSPACE.md`. If tools or pinned clones are missing, follow its host setup and run the baseline. Do not use `.devcontainer` or Docker-in-Docker.
4. Resume the exact **Current task / Next action** in `PROGRESS.md`. Update that file before and after each step. Continue autonomously; do not ask the owner to restate context.

## Current checkpoint

- Current task and next action: `PROGRESS.md` §1. The owner's Display scaling request remains complete; the production candidate is SHA-256 `8ebf9031b18a3cf499b5ca78ced6c6f84ae449ceb1db7f11dfe67f4f09b8293d` with Display-page `Scaling: On/Off`, default Off, full-screen resampled On, native 1:1 centered Off, a cached collision mask, and one keypad snapshot per `keyjoy()`/`keycons()` query. Build, baseline, and six-profile exFAT gates pass. Exact Atari-state Chis mGBA windows went from 130,890,554 to 118,173,459 cycles with the raster cache (9.72%), then to 118,171,704 with the input cleanup (negligible but repeatable); state/cache/VRAM/framebuffer/capture hashes matched. Next test caching resolved TIA colors and the VRAM pointer in `draw_vector1()`, refreshed at every unified event. Full-screen On remains expensive; physical GBA timing and input latency remain UNVERIFIED. Details: `docs/provenance/display-scaling.md` and `docs/provenance/atari-performance-baseline.md`.
- Build environment and exact commands: `WORKSPACE.md`.
- Latest generated plugin copy: `candidate/a26.gba`; it is versioned and `scripts/build-plugin.sh` refreshes it after each production build.
- Current candidate SHA-256: `8ebf9031b18a3cf499b5ca78ced6c6f84ae449ceb1db7f11dfe67f4f09b8293d`; `scripts/test-baseline.sh` and `scripts/verify-six-profile-image.sh` passed on 2026-11-28. EZ plugin handoff and physical behavior remain UNVERIFIED.
- Card profiles and harness evidence: `harnesses/cards.json`, `harnesses/README.md`, `docs/provenance/`.
- Latest commit and verified/unverified results: run `git log`; see `PROGRESS.md`.
- Offline workspace cleanup and baseline passed in `114f259`. Current scaling, menu, and audio state are tracked in `PROGRESS.md` §1. Earlier accepted candidates measured about 4.55 Atari fps on the mGBA GBA-frame timeline; the new mask-cache candidate's exact-window evidence is a 9.72% cycle reduction, not a physical fps measurement. A 30 fps target is still far away, and the full-screen On path is much more expensive in mGBA. Audio remains unsynchronized and physical timing/sound remain UNVERIFIED. Full offline commands are in `WORKSPACE.md`.

This file is intentionally a short recovery index. Project requirements belong in `AGENTS.md`; detailed current state and evidence belong in `PROGRESS.md`; environment setup belongs in `WORKSPACE.md`.
