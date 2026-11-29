# Session kickoff

When the owner says "Read AGENTS.md," treat it as the kickoff: read `AGENTS.md`, this file, `PROGRESS.md`, `WORKSPACE.md`; then `git status --short --branch` and `git log -5 --oneline`. Resume `PROGRESS.md` §1 without re-asking for context; reconcile stale state with the checkout.

## Current checkpoint

- **Goal/rules:** `AGENTS.md` (testing and development platform for emulation plugins for the GBA; currently Atari 2600). **State/evidence:** `PROGRESS.md`.
- **Next task:** continue the measured Atari optimization pass (`PROGRESS.md` §4): profile the current single-pass scaler and other raster hot paths for bounded changes; preserve output/state and the sampled IWRAM stack margin. Re-test `00 00` and console B/W on physical hardware when available.
- **Candidate:** `candidate/a26.gba` SHA-256 `8a50136003f0f8b48ccc3791b584aa0eb3cdc8eafa97c62bce88bf9fdfe30404` (= HEAD `e0ef3ca`; release `0.1.12` asset replaced in place, `0.1.13` holds the prior fast-path build). Scaling On = k=5→4 + `line<195` + centered (+2) + skip output line 157, cols 40..199, ~156 rows; Off = native 1:1. Menu: no Resume; Restart reloads game with current settings; scaling/BW toggles clear screen + cache. Console B/W renders grayscale luma.
- **Latest gates:** `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and `scripts/verify-harness.sh` pass at HEAD; the six-profile exFAT gate passed on earlier accepted builds; mGBA shows no trailing junk line and full bottom `00 00`; color path unchanged; forced-B/W capture is all grayscale. Releases: `a26-prerelease-2026-11-28-v4/v5/v6`, `0.1.0`–`0.1.13` (`0.1.12` replaced in place).
- **Renderer check:** Chis mGBA TV10→41 matrix (run twice, identical) shows the `do_screen` shortcut improves Accurate/Fast/Turbo by 1.43%/1.70%/2.24%; current Fast/Turbo remain 16.16%/36.66% below current Accurate. Physical feel remains `UNVERIFIED`; details in `docs/provenance/atari-performance-baseline.md`.
- **Limits:** mGBA/Stella are diagnostics. Physical GBA speed/input/audio remain `UNVERIFIED`; owner confirmed `00 00` good on hardware for `0.1.1`. Source on this port is `tv_height=192`; `line<195` exposes VBLANK lines, hence the output-157 skip.
- **Shared context:** six DSSMM profiles in `harnesses/cards.json` / `harnesses/README.md`; setup in `WORKSPACE.md`; measurement history in `docs/provenance/`.

This file is only the recovery index; rules → `AGENTS.md`, status → `PROGRESS.md`, setup → `WORKSPACE.md`.
