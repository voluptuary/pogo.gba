# Session kickoff

When the owner says "Read AGENTS.md," treat it as the kickoff: read `AGENTS.md`, this file, `PROGRESS.md`, `WORKSPACE.md`; then `git status --short --branch` and `git log -5 --oneline`. Resume `PROGRESS.md` §1 without re-asking for context; reconcile stale state with the checkout.

## Current checkpoint

- **Goal/rules:** `AGENTS.md` (testing and development platform for emulation plugins for the GBA; currently Atari 2600). **State/evidence:** `PROGRESS.md`.
- **Next task:** continue from `0.2.11` on the new Chis Build 1096 benchmark baseline. `harnesses/README.md` documents the precise Atari gate, kernel overrides for historical replays, and generic plugin checkpoints and staging. PCM ticking and PSG synchronization/fidelity remain open. No publishable gain was found in the 2026-12-03 optimization round; next search targets remain interpreter-loop bookkeeping (global `clkcount`/`clk` traffic, dispatch) and per-line composition call placement (IWRAM budget currently blocks ROM→IWRAM moves).
- **Published build:** release [`0.2.11`](https://github.com/voluptuary/pogo.gba/releases/tag/0.2.11), at `a009d52`, streamlines horizontal beam timing. The re-downloaded ZIP and embedded plugin matched the staged files; it contains seven license/notice files. Scaling On = k=5→4 + `line<195` + centered (+2) + skip output line 157, cols 40..199, ~156 rows; Off = native 1:1. Menu: no Resume; Restart reloads game with current settings; scaling/BW toggles clear screen + cache; renderer cycles Normal → Fast → Turbo → Plaid. Console B/W renders grayscale luma; audio defaults Off.
- **Latest gates:** `scripts/build-plugin.sh`, `scripts/test-baseline.sh` and `scripts/verify-harness.sh` passed for `0.2.11` (plugin SHA-256 `e46bdc34607d2cafd4c2fa11444b3b1123a87a024b1075e5fc5407de287e7f6d`). The SD-observed hash matched the build. Physical GBA timing/audio remain `UNVERIFIED`. Evidence: `PROGRESS.md` §1, `docs/provenance/atari-performance-baseline.md`, and `docs/provenance/tia-audio.md`.
- **Kernel re-qual (2026-12-03):** `0.2.11` passed all six profiles of `scripts/verify-six-profile-image.sh` with default DSSMM 8.4.3 (SuperFW Build 1096) and one pristine 4 GiB image restored before each run. See `PROGRESS.md` §1 and `work/dssmm-843/six/qualification.log`.
- **Limits:** mGBA/Stella are diagnostics. Physical GBA speed/input/audio, PocketNES-class feel and hardware card behavior remain `UNVERIFIED`; owner confirmed `00 00` good on hardware for `0.1.1`. Source port has `tv_height=192`; `line<195` exposes VBLANK lines, hence output-row-157 skip.
- **Shared context:** six DSSMM profiles in `harnesses/cards.json` / `harnesses/README.md`; setup in `WORKSPACE.md`; measurement history in `docs/provenance/`.

This file is only the recovery index; rules → `AGENTS.md`, status → `PROGRESS.md`, setup → `WORKSPACE.md`.
