# Session kickoff

When the owner says “Read AGENTS.md,” treat it as the task kickoff. Read `AGENTS.md`, this file, `PROGRESS.md`, and `WORKSPACE.md` in that order; then check `git status --short --branch` and `git log -5 --oneline`. Resume `PROGRESS.md` §1 without asking the owner to repeat context. Reconcile stale state against the checkout before acting.

## Current checkpoint

- **Goal/rules:** `AGENTS.md`. **State/evidence:** `PROGRESS.md`.
- **Next task:** Continue the measured Atari optimization pass in `PROGRESS.md` §1. Inspect `draw_vector1()` for one bounded local/table change that preserves the 44-byte sampled IWRAM stack margin, or profile full-screen scaling On.
- **Candidate:** `candidate/a26.gba`, SHA-256 `4439b5d08c65bbac0a02f2997966de8d4a46d717366a57ad60466064571ce4ce`. Scaling default is now On (high-quality 192-to-160 resample); Off remains native 1:1. HQ On exact gate: 870,705,686 cycles. Published pre-release remains `a26-prerelease-2026-11-28-optimization`.
- **Latest gates:** On 2026-11-28, `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and exact-state Chis runs passed for `9a04be84...` (112,217,288 cycles, matching state/output hashes). Published as pre-release `a26-prerelease-2026-11-28-optimization`. The four-color-local candidate was rejected.
- **Limits:** mGBA timing is diagnostic only. Physical GBA timing, input latency, and sound are `UNVERIFIED`. The optimization candidate has no prerelease; the published scaling prerelease contains an earlier binary. Check `PROGRESS.md` and linked provenance for details.
- **Shared context:** Six DSSMM profiles and their evidence are in `harnesses/cards.json` and `harnesses/README.md`. Offline setup and commands are in `WORKSPACE.md`.

This file is only the recovery index. Durable project rules belong in `AGENTS.md`, current status/evidence pointers in `PROGRESS.md`, and setup instructions in `WORKSPACE.md`.
