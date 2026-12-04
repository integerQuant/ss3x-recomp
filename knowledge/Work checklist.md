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

- [ ] R1 — **Active:** full native contract and real caller map are consolidated into production; Original-data and whole-service qualification remain open.
- [ ] R2 — **Partial:** recording/input history, frame capture and all required Player/actor/controller codecs; [actor coverage](Replay%20actors.md) identifies implemented and missing families.
- [ ] R3 — **Partial:** statistics/checkpoint ownership, reset and active-frame coordination; reset/execution-scope changes are integrated on the work branch, unverified.
- [ ] R4 — **Partial:** restoration, interrupted recovery and native File/stream/Movie/Save, World/Grid/Avalanche, Sound/Script/Player and UI/Module retirement are integrated. Missing child bodies and shared headers are composed; both executables build. Fresh runtime qualification is blocked by Movie retirement EIO.
- [ ] R5 — **Partial:** timeline/highlights, real controls, music, counters and stop are integrated, unverified; manual/orbit/authored cameras, real UI/save UI and native file/playback loading are integrated, unverified; Original typed import and module snapshots are integrated, unverified; Original actors and Roller/query backing are integrated, unverified; saved-order actor initialization and full dynamic Rails are integrated, unverified; functional/history cache ownership and mutation-safe callback traversal are integrated, source-reviewed and unverified.
- [ ] R6 — **Partial:** earlier two92-actor restore lifetimes retain scoped acceptance. The new combined build passes; substantial UI/file lifecycle and actual-title runs fail Movie retirement before gameplay/frontend. Signed UI save/load, final whole-service shutdown and normal-title qualification remain open.

### Current production integration checkpoint

- [x] I1 — Current source snapshots collected from every stopped owner; exact baselines and recovery copies preserved.
- [x] I2 — All current source consolidated into production, shared headers resolved and missing native child bodies implemented; both executables compile and link.
- [ ] I3 — **Partial:** combined optimized Debug build passed. Fresh substantial Replay UI/file lifecycle and separate actual-title checks both fail Movie retirement with EIO before gameplay/frontend. Diagnose the connected cause before another run; no parent qualification.
- [x] I4 — Substantial production source/documentation Git checkpoint with exact build results, observed runtime failures and remaining work; public publishing authorized.

## 2. Normal title entry and rider runtime

Details: [runtime](Runtime%20and%20startup.md), [riders/world](Riders%20and%20world.md).

Third owns the [normal runtime frontier](../docs/runtime-frontier-handoff.md), focusing
on T3–T5/T7. Exact claims live in shared coordination; acceptance stays open.

- [ ] T1 — **Partial:** genuine frontend profile/rider/device selection and confirmation through normal title entry; selection ownership, profile continuation, first-use transfer, full career entry/Script filters and terminal confirmation are integrated, unverified. Remaining normal-path dependencies need readiness review and integrated verification. The separate unbacked circuit branch does not establish a normal-entry blocker. [Frontend selection](Frontend%20selection.md) tracks the boundaries.
- [ ] T2 — **Partial:** GameModule construction/load, production roster, service readiness and publication. Reviewed normal/saved entry, frontend return statistics and loading ownership corrections are integrated, unverified; complete loading operation/cleanup-error provenance is active under Second; actual title loading, return and reentry qualification remain open. [Runtime/startup](Runtime%20and%20startup.md) records the boundary.
- [ ] T3 — **Partial:** every selected Player/Focus/Danger phase in original order, with correct start state and real tick advancement. Third has frozen its private typed Manager/state/simulation/WScript cancellation source through Focus/Danger, real reset, Human/Computer/Mission and their Script, resource, file, scene, texture and animation-source lifetimes for Main integration. Exact absent backing and real caller joins remain integration blockers; no runtime acceptance. [Riders/world](Riders%20and%20world.md) records the boundary.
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
