# Session kickoff

On a cold start, saying “Read AGENTS.md” is sufficient. Follow the instructions there without waiting for another prompt.

1. Read `AGENTS.md`, this file, `PROGRESS.md`, then `WORKSPACE.md` completely.
2. Run `git status --short --branch` and `git log -5 --oneline`; reconcile repository state with `PROGRESS.md`.
3. Confirm the host matches `WORKSPACE.md`. If tools or pinned clones are missing, follow its host setup and run the baseline. Do not use `.devcontainer` or Docker-in-Docker.
4. Resume the exact **Current task / Next action** in `PROGRESS.md`. Update that file before and after each step. Continue autonomously; do not ask the owner to restate context.

## Current checkpoint

- Current task and next action: `PROGRESS.md` §1. The owner's Display scaling request is complete in production candidate SHA-256 `be4757f2a41a0bc218e09256feeb7d2afa24c59092135c2290ec0ff860cd42d1`: Display-page `Scaling: On/Off`, default Off, full-screen resampled On, and native 1:1 centered Off. `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and the six-profile exFAT gate pass on this binary; menu captures were decoded and show Off then On with the exact credits. Precise mGBA windows show 114,215,730 cycles for the old squashed path, 130,890,554 for Off, and 914,630,511 for On at identical Atari state. Next decide whether to keep On as-is or profile its resample pass; physical GBA timing remains UNVERIFIED. Details: `docs/provenance/display-scaling.md`.
- Build environment and exact commands: `WORKSPACE.md`.
- Latest generated plugin copy: `candidate/a26.gba`; it is versioned and `scripts/build-plugin.sh` refreshes it after each production build.
- Current candidate SHA-256: `be4757f2a41a0bc218e09256feeb7d2afa24c59092135c2290ec0ff860cd42d1`; `scripts/test-baseline.sh` and `scripts/verify-six-profile-image.sh` passed on 2026-11-28. EZ plugin handoff and physical behavior remain UNVERIFIED.
- Card profiles and harness evidence: `harnesses/cards.json`, `harnesses/README.md`, `docs/provenance/`.
- Latest commit and verified/unverified results: run `git log`; see `PROGRESS.md`.
- Offline workspace cleanup and baseline passed in `114f259`. Current scaling, menu, and audio state are tracked in `PROGRESS.md` §1. The accepted event-aware candidate measured 31 Atari frames per 407 mGBA GBA frames (about 4.55 Atari fps, roughly 68% above the historical 2.71 fps baseline); this is diagnostic mGBA evidence, not physical timing. A 30 fps target is still far away, and the new full-screen On path is much more expensive in mGBA. Audio remains unsynchronized and physical timing/sound remain UNVERIFIED. Full offline commands are in `WORKSPACE.md`.

This file is intentionally a short recovery index. Project requirements belong in `AGENTS.md`; detailed current state and evidence belong in `PROGRESS.md`; environment setup belongs in `WORKSPACE.md`.
