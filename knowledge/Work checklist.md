# Work checklist

Track work here; use the [development plan](Development%20plan.md) for checkpoint
boundaries and the [handoff](../docs/next-agent-handoff.md) for current authorization.
Implementation resumed. **Active responsibility: complete native Replay** on
`work/native-replay`, owned by Main.

## How to update

`[x]` means the named deliverable is complete within its stated boundary.
Unchecked items use **Active**, **Next**, **Partial**, **Blocked**, **Open** or **Deferred**.
Partial means native work exists and completion remains open. Open means queued,
with no readiness claim. Keep IDs stable; add dependencies as they are discovered.
Each component includes initialization, required variants, real callers, failures,
cancellation, shutdown and reuse. Review the complete component before minimal
verification. Commit substantial work and update its status and linked system note.
Completed subitems do not close the enclosing checkpoint. No checkbox percentages.

## Baseline and completed work

- [x] B1 — Canonical game/runtime, harness and tooling preserved in Git.
- [x] B2 — Machine setup, private paths and previous history separated from tracked source.
- [x] B3 — Concise knowledge vault and production-first workflow established.
- [x] B4 — Public remote established and the clean source checkpoint pushed.

Earlier accepted native components are retained in [component history](Component%20history.md).
The unchanged original checklist is indexed under ignored `.local/context/checklists/`.
Their original acceptance limits remain in force; whole services remain incomplete.

## 1. Complete native Replay

Details and current defects: [Replay](Replay.md).

- [ ] R1 — **Active:** establish the full native contract and caller map; reconcile private proposals against canonical code and original evidence.
- [ ] R2 — **Partial:** recording/input history, frame capture and every required Player, actor and controller codec.
- [ ] R3 — **Partial:** statistics/checkpoint ownership, reset and active-frame coordination; reset/execution-scope changes are integrated on the work branch, unverified.
- [ ] R4 — **Partial:** restoration, saved-frame return, interrupted recovery and full reference retirement.
- [ ] R5 — **Partial:** timeline/highlights, real controls, music, counters, stop and dependent playback/file operations.
- [ ] R6 — **Open:** complete-service readiness review, then planned integrated verification through real callers, cancellation and reuse.

## 2. Normal title entry and rider runtime

Details: [runtime](Runtime%20and%20startup.md), [riders/world](Riders%20and%20world.md).

- [ ] T1 — **Partial:** genuine frontend profile/rider/device selection, character confirmation and transfer into the game module.
- [ ] T2 — **Partial:** complete GameModule construction/load, production roster, service readiness and publication.
- [ ] T3 — **Partial:** every selected Player/Focus/Danger phase in original order, with correct start state and real tick advancement.
- [ ] T4 — **Open:** natural pre-event/countdown progression into gameplay through complete production frames.
- [ ] T5 — **Partial:** sustained riding with genuine input, animation, physics, contacts, cameras, Script, Sound and effects.
- [ ] T6 — **Partial:** moving-rider course streaming/transitions and complete module abort, return, shutdown and reentry.
- [ ] T7 — **Open:** reviewed title checkpoint through normal character selection → event → sustained riding → return, explicitly establishing the old crash frontier's status.

## 3. Complete event loop and presentation

Details: [HUD/frontend](HUD%20and%20frontend.md) and [riders/world](Riders%20and%20world.md).

- [ ] E1 — **Partial:** required HUD effects/draw, real text senders, formatting and payload lifetimes.
- [ ] E2 — **Partial:** genuine trick completion, landing/banked score and complete Player effect update/draw.
- [ ] E3 — **Partial:** required event/mode handlers, real finish/results, records, awards and their screen selection.
- [ ] E4 — **Partial:** remaining Pause/options, restart/quit choices, Lodge and transport actions with real commit/cancel behavior.
- [ ] E5 — **Partial:** progression, authentic personal-best production, equipment/catalog reload and retained profile ownership.
- [ ] E6 — **Partial:** save/load and file/signing failures through real frontend/game callers without altering preserved saves.
- [ ] E7 — **Deferred:** genuine physical-controller delivery and interaction; software-input evidence remains separately scoped.
- [ ] E8 — **Open:** reviewed full event/results/save/load/return loop, including failure, cancellation and reentry.

## Foreseen work

[Port backlog](Port%20backlog.md) tracks remaining engine/content dependencies,
whole-port qualification and release preparation. Required dependencies are picked
up immediately, even when listed under a later checkpoint. Add newly found work
before leaving it deferred; record its owner/system and dependent item.

## Historical open-scope mapping

| Earlier scope | Maintained items |
| --- | --- |
| 2.1.3.28 / 29 | T3 / T4 |
| 2.1.3.31 / 42 | D1 / D2 in the backlog |
| 2.1.3.32 / 38 / 45 | D3 / D4 / D5 in the backlog |
| 2.1.3.40 / 41 | R2–R6; D4 and D10 in the backlog |
| 2.1.3.47 | E1–E8 |
| 2.1.3.48 and remaining Player/Manager/Module parents | T1–T7, E2 and qualification gates |
