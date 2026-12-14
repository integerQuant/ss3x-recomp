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

The old character-selection frontier is cleared. The current production build
reaches brief responsive gameplay, confirmed by the owner, with broken geometry
and an unresolved native error. [Gameplay status](gameplay/Gameplay%20status.md) records the
exact observed boundaries and the separate career loading failure. Sustained
riding, event completion and return remain open. Runtime launches are stopped
until the owner asks; source development can continue.

## Integration checkpoint

The stopped sessions’ current implementation has been consolidated into production,
including Replay and native cancellation dependencies. The production title builds
and runs beyond normal selection. Integration and scoped runtime progress do not
qualify every native service or variant. Historical private drafts remain evidence,
not an additional accepted implementation. The installed title was preserved;
the observed gameplay used the rebuilt production executable.

## Recent integration lesson

The rider speed table had a native implementation but lacked its production
startup initializer. Restoring the original initializer enabled real motion and
trick progression, exposing additional Replay dependencies. This is why a service
must be followed through startup, callers, consumers and retirement before testing.

See the [work checklist](Work%20checklist.md), [backlog](Port%20backlog.md),
[development plan](Development%20plan.md) and [evidence](Evidence.md).
