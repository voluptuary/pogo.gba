# Session kickoff

On a cold start, saying “Read AGENTS.md” is sufficient. Follow the instructions there without waiting for another prompt.

1. Read `AGENTS.md`, this file, `PROGRESS.md`, then `WORKSPACE.md` completely.
2. Run `git status --short --branch` and `git log -5 --oneline`; reconcile repository state with `PROGRESS.md`.
3. Confirm the host matches `WORKSPACE.md`. If tools or pinned clones are missing, follow its host setup and run the baseline. Do not use `.devcontainer` or Docker-in-Docker.
4. Resume the exact **Current task / Next action** in `PROGRESS.md`. Update that file before and after each step. Continue autonomously; do not ask the owner to restate context.

## Current checkpoint

- Current task and next action: `PROGRESS.md` §1. The owner's Display scaling request remains complete, and the accepted video optimization brings the production candidate to SHA-256 `ce7467bef3f848d0dba3f52e1930e4a2b9322c5f1bfff4ac451022499c0bfa8d`: Display-page `Scaling: On/Off`, default Off, full-screen resampled On, native 1:1 centered Off, plus a cached collision mask in `draw_vector1()`. Build, baseline, and six-profile exFAT gates pass. In exact Atari-state Chis mGBA windows, the mask cache reduced Off cycles from 130,890,554 to 118,173,459 (9.72%) with matching state/cache/VRAM/framebuffer/capture hashes. Next test a bounded input-path change: read GBA keys once per Atari scanline for `keyjoy()`, `keytrig()`, and `keycons()` without increasing latency. Full-screen On remains expensive; physical GBA timing remains UNVERIFIED. Details: `docs/provenance/display-scaling.md` and `docs/provenance/atari-performance-baseline.md`.
- Build environment and exact commands: `WORKSPACE.md`.
- Latest generated plugin copy: `candidate/a26.gba`; it is versioned and `scripts/build-plugin.sh` refreshes it after each production build.
- Current candidate SHA-256: `ce7467bef3f848d0dba3f52e1930e4a2b9322c5f1bfff4ac451022499c0bfa8d`; `scripts/test-baseline.sh` and `scripts/verify-six-profile-image.sh` passed on 2026-11-28. EZ plugin handoff and physical behavior remain UNVERIFIED.
- Card profiles and harness evidence: `harnesses/cards.json`, `harnesses/README.md`, `docs/provenance/`.
- Latest commit and verified/unverified results: run `git log`; see `PROGRESS.md`.
- Offline workspace cleanup and baseline passed in `114f259`. Current scaling, menu, and audio state are tracked in `PROGRESS.md` §1. Earlier accepted candidates measured about 4.55 Atari fps on the mGBA GBA-frame timeline; the new mask-cache candidate's exact-window evidence is a 9.72% cycle reduction, not a physical fps measurement. A 30 fps target is still far away, and the full-screen On path is much more expensive in mGBA. Audio remains unsynchronized and physical timing/sound remain UNVERIFIED. Full offline commands are in `WORKSPACE.md`.

This file is intentionally a short recovery index. Project requirements belong in `AGENTS.md`; detailed current state and evidence belong in `PROGRESS.md`; environment setup belongs in `WORKSPACE.md`.
