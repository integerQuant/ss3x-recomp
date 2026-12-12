# Current handoff

One Main owns Replay, gameplay and integration. Read AGENTS, the
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md)
and [plan](../knowledge/Development%20plan.md). The owner handles gameplay.
The authorized widescreen menu passes are complete. Handle frontend work
personally. Preserve media, actual saves, the installed title, recovery
and unrelated sky documentation. Local commits only.

## Current checkpoint

All 22 [chase selections](../knowledge/Implementation%20gaps.md#replay-cameras)
and [Xbox fade cleanup](../knowledge/Replay%20actors.md#original-fade-records)
are integrated. Both optimized builds passed with scoped camera, actor,
statistics and signed storage checks. No gameplay was run.
No missing shader was tied to a draw in the [renderer review](../knowledge/Implementation%20gaps.md#shader-coverage).

## Next checkpoint

Check Look Back and Idle on Snow Jam, including overrides and return to
preferred view. Check Lazy and Direction N where those triggers occur.
Qualify original class 22 import, re-save and reload with an authentic file.
Trace [player statistics](../knowledge/Known%20behavior.md#world-script-player-statistics)
and check interrupted streaming capture.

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
