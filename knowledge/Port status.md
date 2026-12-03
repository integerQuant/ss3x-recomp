# Port status

The project has substantial native infrastructure and partially integrated gameplay.
A reliable complete game session has not been demonstrated. No overall completion
percentage is justified by the available evidence.

## What exists

Native rendering, audio, input, files, threading, animation and resource ownership
have substantial implementations. Real-resource runs have exercised riders,
contacts, HUD/scoring, course changes, Replay operations and cleanup/reuse.
These results qualify their recorded paths; they do not establish full services.

## What still matters

- Complete production initialization and dependency contracts.
- Reliable PlayerManager frames, event startup and course transitions.
- Complete Replay actor coverage, restore recovery, statistics and timeline.
- Remaining camera, Script, effects, HUD and frontend behavior.
- The normal event/results/save/load/return loop across courses and modes.
- Native ABI, pointers, ownership, FP and service coverage across the whole game.
- Compatibility retirement, sustained stability and measured presentation/audio timing.

The old character-selection frontier has not been requalified through a newly
linked title's complete user path. Test-harness gameplay is not proof that it moved.
The preserved installed title and latest built title both predate current source.

## Integration checkpoint

The canonical game/runtime, harness and tooling are consolidated in Git. The
title source list includes the latest rider initialization and Replay files.
This establishes source inclusion, not complete production caller coverage.

Private Replay reentrancy/recovery, Peak Challenge results and equipment proposals
remain unintegrated or incomplete. Earlier private snapshots can overlap canonical
work; review them against current source before reuse. The local context inventory
records their locations and disposition. Do not apply private drafts wholesale.

## Recent integration lesson

The rider speed table had a native implementation but lacked its production
startup initializer. Restoring the original initializer enabled real motion and
trick progression, exposing additional Replay dependencies. This is why a service
must be followed through startup, callers, consumers and retirement before testing.

See the [work checklist](Work%20checklist.md), [backlog](Port%20backlog.md),
[development plan](Development%20plan.md) and [evidence](Evidence.md).
