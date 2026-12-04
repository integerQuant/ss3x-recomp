# Production development plan

These are production restart points. Current work authorization is in the
[handoff](../docs/next-agent-handoff.md). The [work checklist](Work%20checklist.md)
tracks completed/current work; the [backlog](Port%20backlog.md) records foreseen work.
Planning alone does not authorize stopped implementation to resume.

## Pick up work

Resume source development at the actual runtime defects in
[gameplay status](Gameplay%20status.md): the gameplay error, separate career
loading failure and corrupt geometry. Main owns this frontier. Replay remains a
required complete native dependency whenever the connected work reaches it.
The owner stopped new game runs except specifically necessary evidence capture.
Use saved evidence and complete native source responsibilities before checking.

The current package has four production checkpoints:

1. Presentation: finish Source/MAIN candidate, retry, exact receipt, captured-frame
   and Vulkan disposal ownership, retaining the original failure across cancellation.
2. Roster lifetime: finish typed partial-load/Script/Mission quiescence, synchronous
   failure handling, full shutdown and reuse without retrying completed failures.
3. Controller input: complete absent-capability output, typed poll consumption,
   failed retirement, bridge notification, detach/reconnect and shutdown/reuse.
4. World rendering: compare all authored patch shader/combiner and transform/stream
   variants; implement proved differences and preserve unresolved hardware behavior.

Main owns presentation; workers own input/roster lifetime and static World patches.
The one essential capture located MAIN input as primary; its connected lifetime
now takes priority. No further game run is planned for this checkpoint. Once this source package is
compiled/published, recover the optional module input-gate allocation/admission
producer before composing its native synchronized-pad factories and full lifetime.
Review complete connected components, then one combined production build. Do not
launch gameplay for routine checking; an exceptional capture must identify evidence
that saved data and static review cannot supply.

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

The concrete restart issues are maintained in [Replay](Replay.md#current-state):
statistics reset, event-start coordination and class 0 recovery. They are entry
points into the full responsibility, not a three-fix definition of completion.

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
