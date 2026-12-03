# Session kickoff

When the owner says "Read AGENTS.md," treat it as the kickoff: read `AGENTS.md`, this file, `PROGRESS.md`, `WORKSPACE.md`; then `git status --short --branch` and `git log -5 --oneline`. Resume `PROGRESS.md` §1 without re-asking for context; reconcile stale state with the checkout.

## Current checkpoint

- **Goal/rules:** `AGENTS.md` (testing and development platform for emulation plugins for the GBA; currently Atari 2600). **State/evidence:** `PROGRESS.md`.
- **Next task:** continue measured optimization, then investigate PCM ticking and PSG synchronization/fidelity. Paddle reads now derive elapsed instruction clocks while preserving the legacy `WSYNC` and restart behavior. The production binary used 1.52% fewer mGBA cycles than `0.2.8` on the matched Accurate/Off/scaling-On TV10→41 replay. For comparisons that differ at scheduler boundaries, use `A26_PROFILE_GUEST_PC=1` with explicit Atari PC and clock constraints, then check state and output as usual. Earlier attribution found the interpreter and `do_screen` account for about 61% of the Accurate/PCM/scaling-On workload.
- **Published build:** release [`0.2.9`](https://github.com/voluptuary/pogo.gba/releases/tag/0.2.9), at `9343709`, contains the paddle optimization. The re-downloaded `a26-0.2.9.zip` and embedded plugin matched the staged files; the archive contains seven license/notice files. Scaling On = k=5→4 + `line<195` + centered (+2) + skip output line 157, cols 40..199, ~156 rows; Off = native 1:1. Menu: no Resume; Restart reloads game with current settings; scaling/BW toggles clear screen + cache; renderer cycles Normal → Fast → Turbo → Plaid. Console B/W renders grayscale luma; audio defaults Off.
- **Latest gates:** `scripts/build-plugin.sh`, `scripts/test-baseline.sh` and `scripts/verify-harness.sh` passed for the paddle optimization (plugin SHA-256 `852cadd74e0c20dfd4c6c7524ba01a5ee9769a96f4a646dca69b48140e761f25`). The SD-observed hash matched the build. Physical GBA timing/audio remain `UNVERIFIED`. Evidence: `PROGRESS.md` §1, `docs/provenance/atari-performance-baseline.md`, and `docs/provenance/tia-audio.md`.
- **Kernel re-qual (2026-12-03):** `0.2.9` passed all six profiles of `scripts/verify-six-profile-image.sh` using bundled v8.4.2 kernels and one pristine 4 GiB image restored before each run. See `PROGRESS.md` §1 and `work/six-profile-029/qualification.log`.
- **Limits:** mGBA/Stella are diagnostics. Physical GBA speed/input/audio, PocketNES-class feel and hardware card behavior remain `UNVERIFIED`; owner confirmed `00 00` good on hardware for `0.1.1`. Source port has `tv_height=192`; `line<195` exposes VBLANK lines, hence output-row-157 skip.
- **Shared context:** six DSSMM profiles in `harnesses/cards.json` / `harnesses/README.md`; setup in `WORKSPACE.md`; measurement history in `docs/provenance/`.

This file is only the recovery index; rules → `AGENTS.md`, status → `PROGRESS.md`, setup → `WORKSPACE.md`.
