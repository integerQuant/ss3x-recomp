# Current handoff

Owner direction, 2026-12-03: maintain a checklist of completed, current and foreseen
work. Implement complete native dependencies before substantial verification.
The owner has resumed port implementation. Main owns the complete native Replay
responsibility on `work/native-replay`; verification awaits service readiness.

## Start here

Read [AGENTS](../AGENTS.md), [workflow](active-workflow.md) and the
[work checklist](../knowledge/Work%20checklist.md). The
[development plan](../knowledge/Development%20plan.md) defines production checkpoints;
[port backlog](../knowledge/Port%20backlog.md) tracks later work and dependencies.

Active responsibility: **R1–R6, complete native Replay**, used by event startup,
rider frames and course changes. Follow dependencies through their full contracts.

## Current facts

- Rider speed limits now receive production initialization; real movement and an
  active trick are observed. Full visible/banked trick acceptance remains open.
- Class 0 Replay and timeline work are integrated; restore/recovery is unverified.
- Frame execution now admits nested actor-owned metric reset while retaining
  suspension/abort guards; pending course return has simulation-abort retirement.
  These source changes are unverified.
- Recording reset now clears internal frame selections/statistics after external-loan
  preflight; source change is unverified. Course-change behavior needs later qualification.
- Private Replay, result-screen and equipment proposals remain unintegrated/incomplete.

Canonical source is preserved and published in the clean checkpoint. Machine setup,
prior history, candidate inventory and historical checklists are in ignored
`.local/context/`. Old checked components retain their recorded limits; all old
unfinished scopes map into the maintained tracker. See [evidence](../knowledge/Evidence.md).
