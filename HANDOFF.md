# Session kickoff

When the owner says "Read AGENTS.md," treat it as the task kickoff. Read `AGENTS.md`, this file, `PROGRESS.md`, and `WORKSPACE.md` in that order; then check `git status --short --branch` and `git log -5 --oneline`. Resume `PROGRESS.md` §1 without asking the owner to repeat context. Reconcile stale state against the checkout before acting.

## Current checkpoint

- **Goal/rules:** `AGENTS.md`. **State/evidence:** `PROGRESS.md`.
- **Next task:** Profile the restored squash scaling path (On) for one bounded local/table change that preserves the 44-byte sampled IWRAM stack margin, then continue the measured Atari optimization pass in `PROGRESS.md` §4.
- **Candidate:** `candidate/a26.gba`, SHA-256 `6b7d2b2273579c0e5435d2d9548851d4a64b18af1d68ae9bb1f9db00e6e6e754`. Scaling default On = the `e25691a` squash renderer stretched to all 160 GBA rows (192 lines -> 160 rows, one pass, direct 240-wide stores at column 35); Off remains native 1:1. Redraw of the repeating line measured 335,095,367 mGBA master cycles versus 323,191,400 for skipping it (TV counter 10 to 101, 3/3 identical); skip kept. Published pre-release: `a26-prerelease-2026-11-28-v4`.
- **Latest gates:** On 2026-11-28, `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and the six-profile exFAT gate passed for the restored scaler (pristine image hash restored before all six runs, Chis `load_failures=0`). Fixture captures cover rows 0..159 at columns 35..194 with no skew; the desktop Stella reference matches the composition. Details: `docs/provenance/squash-scaling-restore.md`.
- **Limits:** mGBA timing is diagnostic only. Physical GBA timing, input latency, and sound are `UNVERIFIED`. The 192 -> 160 reduction drops 32 source lines per frame; a raster effect on one of those lines is delayed by one output row. Check `PROGRESS.md` and linked provenance for details.
- **Shared context:** Six DSSMM profiles and their evidence are in `harnesses/cards.json` and `harnesses/README.md`. Offline setup and commands are in `WORKSPACE.md`.

This file is only the recovery index. Durable project rules belong in `AGENTS.md`, current status/evidence pointers in `PROGRESS.md`, and setup instructions in `WORKSPACE.md`.
