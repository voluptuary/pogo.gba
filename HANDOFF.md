# Session kickoff

When the owner says "Read AGENTS.md," treat it as the kickoff: read `AGENTS.md`, this file, `PROGRESS.md`, `WORKSPACE.md`; then `git status --short --branch` and `git log -5 --oneline`. Resume `PROGRESS.md` §1 without re-asking for context; reconcile stale state with the checkout.

## Current checkpoint

- **Goal/rules:** `AGENTS.md` (testing and development platform for emulation plugins for the GBA; currently Atari 2600). **State/evidence:** `PROGRESS.md`.
- **Next task:** continue the measured Atari optimization pass (`PROGRESS.md` §4): profile the current single-pass scaler and other raster hot paths for bounded changes; preserve output/state and the sampled IWRAM stack margin. Re-test `00 00` and console B/W on physical hardware when available.
- **Candidate:** `candidate/a26.gba` SHA-256 `aab57071ea9b3d22bb3ae02039d52316951044b14890c2884c8008cb8beb9281` (= HEAD `366d817`, Console B/W fix; released `0.1.3` asset matches this SHA; `0.1.2` was `c9e81ca`, SHA `b586b79b…`). Scaling On = k=5→4 + `line<195` + centered (+2) + skip output line 157, cols 40..199, ~156 rows; Off = native 1:1. Menu: no Resume; Restart reloads game with current settings; scaling/BW toggles clear screen + cache. Console B/W renders grayscale luma.
- **Latest gates:** `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and the six-profile exFAT gate pass at HEAD; mGBA shows no trailing junk line and full bottom `00 00`; color path unchanged; forced-B/W capture is all grayscale. Releases: `a26-prerelease-2026-11-28-v4/v5/v6`, `0.1.0`–`0.1.3`.
- **Limits:** mGBA/Stella are diagnostics. Physical GBA speed/input/audio remain `UNVERIFIED`; owner confirmed `00 00` good on hardware for `0.1.1`. Source on this port is `tv_height=192`; `line<195` exposes VBLANK lines, hence the output-157 skip.
- **Shared context:** six DSSMM profiles in `harnesses/cards.json` / `harnesses/README.md`; setup in `WORKSPACE.md`; measurement history in `docs/provenance/`.

This file is only the recovery index; rules → `AGENTS.md`, status → `PROGRESS.md`, setup → `WORKSPACE.md`.
