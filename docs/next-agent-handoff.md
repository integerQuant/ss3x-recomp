# Current handoff

Owner direction, 2026-12-03: stop checklist completion. Port implementation,
workers and runtime checks remain stopped. This pass reforms the repository,
workflow, Git history and knowledge base; it does not resume port coding.
Canonical source is consolidated in the preservation checkpoint. Machine setup,
prior history, evidence locations and the candidate inventory are in ignored
`.local/context/`. Private proposals remain separate; this is not a release.

## Start here

Read [AGENTS](../AGENTS.md), [workflow](active-workflow.md), then the
[production development plan](../knowledge/Development%20plan.md).

The next implementation responsibility is the complete native Replay dependency
used by event startup, rider frames and course changes. Build its missing native
contracts before returning to the dependent HUD/event behavior. Do not resume old
per-row or per-fixture campaigns.

## Current facts

- Production startup now initializes rider speed limits; real movement and an
  active trick are observed, with full visible/banked trick acceptance unfinished.
- Class 0 Replay support is integrated but restore recovery is unverified.
- Event startup reaches a real collision trigger, then its metric reset conflicts
  with the active PlayerManager frame.
- Moving-rider course changes wait in Replay reset with a retained statistics frame.
- The renderer was progressing during that wait; it was not a proven GPU deadlock.
- Private reentrancy/restore-diagnostic candidates are unreviewed and unintegrated.
- Peak Challenge results and equipment candidates also remain private/incomplete.

The exact restart points and production checkpoints are in the development plan.
The [evidence index](../knowledge/Evidence.md) retains the useful receipts and
previous handoffs. Historical passes remain scoped evidence, not completion claims.
