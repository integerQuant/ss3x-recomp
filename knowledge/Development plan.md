# Production development plan

These are production restart points. Current work authorization is in the
[handoff](../docs/next-agent-handoff.md). The [work checklist](Work%20checklist.md)
tracks completed/current work; the [backlog](Port%20backlog.md) records foreseen work.
Planning alone does not authorize stopped implementation to resume.

## Pick up work

One Main session owns source, dependencies, integration, verification and publishing.
Use the [handoff](../docs/next-agent-handoff.md) for authorization; no independent
worker or runtime session claims a separate scope. Bounded subagents follow AGENTS.

When implementation resumes, start with the latest normal-run WorldAudio kind4
stop and its complete native dependency contract (T7m). Progressive slowdown is
still unattributed (T7n); collect performance evidence only at a major ready runtime
checkpoint. Use [gameplay status](Gameplay%20status.md) for the observed boundaries.

The State4 restart batch is source-reviewed and compiled. Exact CourseInput
scope/frame ownership, early Module admission and native state binding remain open
(E4d4e/j/k). Separate NPC input, career, geometry and return/reentry work remains;
full Replay, alternate-Pause production and the optional input gate are unfinished.
Game runs and image viewing follow the handoff and workflow checkpoint policy.

For each responsibility: implement → identify missing dependency → implement that
dependency natively → return. Establish its full original contract, not only the
variants needed by a selected test. No preemptive tests or per-helper builds.

Checkpoint order is a starting map. Implement a required native dependency fully
even when it belongs to a later checkpoint; never substitute a fixture to stay
inside a checkpoint boundary.

## Checkpoint 1 — Replay is a complete native dependency

Implement required recording, actor/controller variants, restoration/recovery,
retained statistics, reset, timeline and lifecycle behavior through production
callers. Trace any remaining file/capture dependencies into their actual owners.

Use [Replay](Replay.md#current-checkpoint) and its contract for remaining variants
and Original-data producers. The checklist tracks the active Module-binding
dependency; completing it does not establish whole Replay acceptance.

Ready to verify only after the service contract, all required variants, original
call order, errors, cancellation and reuse are implemented and reviewed together.
Then run one planned integrated verification package through real callers. Do not
use an empty statistics set, prepared actors or forced state to evade those paths.

## Checkpoint 2 — Normal event entry and rider runtime

Connect frontend configuration, character confirmation, World load, authored event
entry, complete PlayerManager phases, real input, animation, motion, contacts,
camera, Script, Sound and effects. Build missing native dependencies in full.

Ready to verify when normal entry reaches sustained gameplay and all required
phase/ownership contracts are implemented. Verify the real user path and shutdown/
reentry together. Explicitly report whether the old character-selection frontier
has moved; a fixture transfer cannot answer that question.

## Checkpoint 3 — Complete event loop and presentation

Connect required HUD/messages, genuine trick completion and banked score, event
completion, results, Pause/Lodge/transport, progression, save/load and return.
Private result-screen candidates require their real mode and State7 callers.

Ready to verify when those native contracts and dependent services are complete.
Exercise the complete user loop and failure/cancel/reentry paths with authentic
state. Physical-device evidence remains distinct from software-input evidence.

## Checkpoint 4 — Whole-port qualification

Cover remaining courses, modes, actor families and frontend flows. Retire only
compatibility whose full native backing and consumers exist. Qualify native ABI,
pointers/ownership, FP, typed services and original presentation/audio/movie timing.
Measure sustained behavior and performance. No fixture count establishes completion.

## Checkpoint record

For each substantial component record: responsibility, production entry, native
dependencies, implementation/review status, planned verification and exact limits.
Keep technical detail in its system note, current responsibility in the handoff and
work status in the checklist. Commit coherent source and knowledge changes locally.
A preservation commit does not mark a checkpoint ready.
