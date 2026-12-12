# Current handoff

One Main owns Replay, gameplay and integration. Read AGENTS, the
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md)
and [plan](../knowledge/Development%20plan.md). The owner handles gameplay.
The authorized widescreen menu passes are complete. Handle frontend work
personally. Preserve media, actual saves, the installed title, recovery
and unrelated sky documentation. Local commits only.

## Current checkpoint

The optimized Debug build includes [Next Event recovery](../knowledge/Known%20behavior.md#next-event-during-results-playback)
for retained motion intervals and [intro shadow reuse](../knowledge/Graphics%20presentation.md#starting-wall-draw-cost).
Both targets and the motion, pose, renderer and Replay storage checks passed.
The debug launcher reports pre-start and countdown shadow reuse separately.
The owner handles the next gameplay check.

## Next checkpoint

Check that Next Event completes after leaving timed playback with moving
course objects. The [owner profile](../knowledge/Gameplay%20status.md#independent-timing)
failed during private recovery at tick 490. Confirm entry into a second
race, the stop result and cleanup. Separately let [automatic Replay](../knowledge/Known%20behavior.md#snow-jam-automatic-replay-camera)
cross tick 3,441 and return to results.

Compare intro frame intervals, shadow reuse and rider placement on Snow Jam
and Metro City. Review High and Maximum at 144 FPS, then 4K deadlines up to
400 FPS. Check pause spacing, resume and paused countdown shutdown.
Compare flight and landings at both physics rates. Keep distinct camera
classes, roster changes and timed Autoload guarded. Preserve the
[Replay storage](../knowledge/Replay.md#replay-storage) guideline of 2–6 MiB.
See L1 for host library differences.
