# Current handoff

One Main owns Replay, gameplay and integration. Read AGENTS, the
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md)
and [plan](../knowledge/Development%20plan.md). The owner handles gameplay.
The authorized widescreen menu passes are complete. Handle frontend work
personally. Preserve media, actual saves, the installed title, recovery
and unrelated sky documentation. Local commits only.

## Current checkpoint

The [static audit](../knowledge/Implementation%20gaps.md) found four unsupported
Replay cameras in 19 authored triggers. All 52 shader slots with direct reads
have native draw families. Indirect use of 11 distinct definitions remains open.

The owner reports smooth play at the latest [timing checkpoint](../knowledge/Gameplay%20status.md#independent-timing).
The optimized Debug build extends [shadow reach](../knowledge/Graphics%20presentation.md#rider-shadow-distance),
tests world lights against depth and corrects the animated particle
trajectory. Both builds and scoped pose and Vulkan checks passed.
The audit changed documentation only. No gameplay was run.

## Next checkpoint

Prioritize [Look Back](../knowledge/Implementation%20gaps.md#replay-cameras)
for 16 entries, then Idle, Lazy and Direction N. Preserve standard chase
aliases and recover each camera’s motion, blend and lifetime from Xbox.

Check [Snow Jam fireworks](../knowledge/Known%20behavior.md#audible-fireworks-without-a-visible-burst)
at the first ramp and after restart. Check lights behind scenery as the camera
moves. Check distant and airborne shadows, including below bridges.
Compare the intro and countdown with 143.5 and 143.7 FPS at 90 Hz.
Check High and Maximum terrain, 4K up to 400 FPS, pause spacing, resume and countdown shutdown.

Check [Next Event](../knowledge/Known%20behavior.md#next-event-during-results-playback)
after timed playback with moving objects. Confirm a second race and cleanup.
Separately let [automatic Replay](../knowledge/Known%20behavior.md#snow-jam-automatic-replay-camera)
cross tick 3,441 and return to results. Compare flight and landings at both
physics rates. Keep unsupported cameras, roster changes and timed
Autoload guarded. Preserve the [Replay storage](../knowledge/Replay.md#replay-storage)
guideline of 2–6 MiB. See L1 for host library differences.
