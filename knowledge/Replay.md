# Replay

Replay owns recording, serialized Player/actor state, retained frames, statistics,
restoration, timeline playback and the associated reset/retirement contracts.
Its real consumers include rider frames, event transitions and course changes.

## Current state

Player and several actor codecs have bounded runtime evidence. Additional class 0
support and timeline work are integrated but not production-qualified. A real
class 0 restore/recovery run timed out; the retained continuation is still unknown.

A course-change observation reached Replay reset with a retained statistics frame.
Original reset clears its own statistics and selections. The work branch now permits
that reset after external-frame-loan preflight, rejects an active timeline/restore,
and uses existing metadata retirement to release program references. This source
change is unverified; course-transition acceptance remains open.

Event startup previously reached an authored collision trigger and failed metric
reset inside an active PlayerManager frame. The work branch now tracks actual
frame execution separately from suspended frame ownership, admitting nested metric
work only on the owning actor. Reentrant frame/abort calls still refuse. Simulation
abort retires a pending course-return continuation after Script contact loans end.
These changes remain unverified and require the full service/caller review.

## First implementation responsibility

Maintain the [native contract map](Replay%20contract.md): construction, required
actor/controller variants, frame capture, retained statistics, restore/recovery,
reset, timeline, file-dependent paths, cancellation and shutdown. Trace its real
callers and dependencies. Existing per-actor passes are not service completion.

Private reentrancy and class 0 diagnostic candidates are preserved proposals.
Review them against canonical code and original behavior; neither is validated.

## Ownership

Actor/Player/World identity and frame references must remain valid across failure,
restoration and reset. Return consumed/completed state accurately. Do not release
resources still used by a camera, frame, Script scope or external reader.

Code: [Replay owner](../ports/xbox/native/game/native_replay_owner.c), [frame lifetime](../ports/xbox/native/game/native_replay_frames.c),
[snapshot writer](../ports/xbox/native/game/native_replay_snapshot.c), [restore](../ports/xbox/native/game/native_replay_restore.c),
[event completion](../ports/xbox/native/game/native_gameplay_state_five.c) and typed actor/Player codecs.
See [development plan](Development%20plan.md) and [evidence](Evidence.md).
