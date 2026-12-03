# Replay native contract

Active implementation responsibility; the service remains incomplete and unverified.
This map covers the service boundary. Remaining original variants and producer
coverage must be resolved before R1 is checked. See [Replay](Replay.md).

## Production entry and owners

| Responsibility | Real owner/caller | Required native behavior |
| --- | --- | --- |
| Construction/load | GameModule roster → gameplay owner → recording initialization | Replay outlives Humans; ten frame allocations, actual channels and failed-load retirement |
| Input history | Human Player → Replay input/history | Original run compression, seek/truncate/exhaustion and capacity stop; two actual channels |
| Recording | Simulation frame → Replay owner → snapshot writer | Original state/counter order, keyframes, actor identity and retained program references |
| Snapshot payload | Services, module, Players, Avalanche, World Script, crowds, effects, actors and Focus | Typed paired codecs in original stream order, all required variants and restore-only side effects |
| Statistics/checkpoints | Real rider metrics/events → Replay owner | Actual participant lookup, retained frame bits/weights, checkpoint masks and highlight selection |
| Reset/reentry | Course phases, state transitions, restart/choices, challenges and missions | Reset internal associations and recording lists while preserving live external borrowers |
| Restore/recovery | Saved-frame and timeline seek → restore orchestrator | Owned continuation, original retirement/reconstruction order, stable frame loan and recoverable partial children |
| Timeline/stop | Simulation, result screens, choices, profile return and Lodge | Real frame selection, controls/music/cameras/triggers, saved return and complete stop/cancel |
| File/capture playback | Original playback producers and normal roster admission | Real versioned data/reference ownership and authentic capture; currently guarded |
| Shutdown | Roster retirement → gameplay owner → Replay close | Retire Human borrowers, timeline/restore children, channels, program references and frames in order |

## Frame ownership and reset

Statistics associations, saved-frame and selected-frame pointers belong to Replay.
They are distinct from external read views and asynchronous restore ownership.
External views retain frame borrower counts; restore and timeline operations retain
explicit owners/continuations. Reset must reject those live operations before any
mutation. A retained statistics association alone cannot permanently prevent reset.

Original reset is a no-op in the two inactive states. Other states select recording
readiness, clear internal pointers/statistics, reset actual channel cursors and
rebuild the available-frame list. Native frame metadata retirement also releases
retained program references. All allocation and borrower checks precede mutation.
The source correction is integrated on the work branch; it has no runtime acceptance.

## Remaining connected implementation

- Establish every required actor/controller codec, including real producer coverage.
- Resolve class 0 restore/recovery continuation and all partial actor cleanup paths.
- Complete review of the new metric-reset/frame execution coordination across
  event-start callbacks, errors and abort. The private exact-scenario admission is excluded.
- Complete remaining highlight/manual-control/music states and statistics requests.
- Complete original playback/file/capture producers and their native reference format.
- Review every caller's pending/error/cancellation semantics through full reuse.

## Readiness checkpoint

Finish the complete native contract and all dependent services, review original
ordering and all callers, then define one minimal integrated verification package.
Do not run incomplete owners to discover their next missing implementation.
No component or parent checkpoint is closed by this map or the reset correction.

Code: [owner](../ports/xbox/native/game/native_replay_owner.c),
[frames](../ports/xbox/native/game/native_replay_frames.c),
[snapshot](../ports/xbox/native/game/native_replay_snapshot.c),
[restore](../ports/xbox/native/game/native_replay_restore.c),
[timeline](../ports/xbox/native/game/native_replay_timeline.c).
