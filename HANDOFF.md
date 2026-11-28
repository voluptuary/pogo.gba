# Session kickoff

When the owner says "Read AGENTS.md," treat it as the task kickoff. Read `AGENTS.md`, this file, `PROGRESS.md`, and `WORKSPACE.md` in that order; then check `git status --short --branch` and `git log -5 --oneline`. Resume `PROGRESS.md` §1 without asking the owner to repeat context. Reconcile stale state against the checkout before acting.

## Current checkpoint

- **Goal/rules:** `AGENTS.md`. **State/evidence:** `PROGRESS.md`.
- **Next task:** Continue the measured Atari optimization pass in `PROGRESS.md` §1. Inspect `draw_vector1()` for one bounded local/table change that preserves the 44-byte sampled IWRAM stack margin, or profile line-selection scaling On.
- **Candidate:** `candidate/a26.gba`, SHA-256 `38abfbed7115944cb7ec85257ecc05ebaccda7464c57c7e39a2a976fd7679488`. Scaling default is now On (simple line-selection, no filtering); Off remains native 1:1. HQ On exact gate: 174,982,738 cycles. Published pre-release: `a26-prerelease-2026-11-28-default-on`.
- **Latest gates:** On 2026-11-28, `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and exact-state Chis runs passed for the line-selection candidate (174,982,738 cycles, matching state/output hashes). Published as pre-release `a26-prerelease-2026-11-28-default-on`. The earlier HQ resample candidate was replaced by the simpler line-selection approach.
- **Limits:** mGBA timing is diagnostic only. Physical GBA timing, input latency, and sound are `UNVERIFIED`. The optimization candidate has no prerelease; the published scaling prerelease contains an earlier binary. Check `PROGRESS.md` and linked provenance for details.
- **Shared context:** Six DSSMM profiles and their evidence are in `harnesses/cards.json` and `harnesses/README.md`. Offline setup and commands are in `WORKSPACE.md`.

This file is only the recovery index. Durable project rules belong in `AGENTS.md`, current status/evidence pointers in `PROGRESS.md`, and setup instructions in `WORKSPACE.md`.
