# Current handoff

One Main owns Replay, gameplay and integration. Read AGENTS, the
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md)
and [plan](../knowledge/Development%20plan.md). The owner handles gameplay.
The authorized widescreen menu passes are complete. Handle frontend work
personally. Preserve media, actual saves, the installed title, recovery
and unrelated sky documentation. Local commits only.

## Current checkpoint

The owner reports smooth play at the latest [timing checkpoint](../knowledge/Gameplay%20status.md#independent-timing).
The optimized Debug build extends [shadow reach](../knowledge/Graphics%20presentation.md#rider-shadow-distance),
tests world lights against depth and corrects the animated particle
trajectory. Both builds and scoped pose and Vulkan checks passed.
The debug summary includes projected patches, billboards and animated
points. No gameplay was run for this change.

## Next checkpoint

Check [Snow Jam fireworks](../knowledge/Known%20behavior.md#audible-fireworks-without-a-visible-burst)
at the first ramp and after restart. Check lights behind scenery as the camera
moves. Check distant and airborne shadows, including below bridges.
Compare the intro and countdown with 143.5 and 143.7 FPS at 90 Hz.
Review High and Maximum terrain, 4K deadlines up to 400 FPS, pause
spacing, resume and paused countdown shutdown.

Check [Next Event](../knowledge/Known%20behavior.md#next-event-during-results-playback)
after timed playback with moving objects. Confirm a second race and cleanup.
Separately let [automatic Replay](../knowledge/Known%20behavior.md#snow-jam-automatic-replay-camera)
cross tick 3,441 and return to results. Compare flight and landings at both
physics rates. Keep distinct camera classes, roster changes and timed
Autoload guarded. Preserve the [Replay storage](../knowledge/Replay.md#replay-storage)
guideline of 2–6 MiB. See L1 for host library differences.
