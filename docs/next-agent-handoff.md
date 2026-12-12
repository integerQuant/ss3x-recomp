# Current handoff

One Main owns Replay, gameplay and integration. Read AGENTS, the
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md)
and [plan](../knowledge/Development%20plan.md). The owner handles gameplay.
The authorized widescreen menu passes are complete. Handle frontend work
personally. Preserve media, actual saves, the installed title, recovery
and unrelated sky documentation. Local commits only.

## Current checkpoint

[Moving object admission](../knowledge/Known%20behavior.md#leaving-a-moving-object-at-90-hz)
and [Vulkan batching](../knowledge/Graphics%20presentation.md#racing-at-a-400-fps-limit)
passed both builds and scoped checks. The exact refusal remains unconfirmed.

## Next checkpoint

Compare a second race past tick 9,121 at 90 Hz, 1080p, no AA and a 400 FPS
limit. Check `NATIVE_SIM_FAILURE`, moving object exits, shadows, combined
clears and frame intervals against the 3.80 ms median.

Check Look Back and Idle on Snow Jam, including overrides and return to
preferred view. Check Lazy and Direction N where those triggers occur.
Qualify original class 22 import, re-save and reload with an authentic file.
Trace [player statistics](../knowledge/Known%20behavior.md#world-script-player-statistics)
and check interrupted streaming capture.

Check [Snow Jam fireworks](../knowledge/Known%20behavior.md#audible-fireworks-without-a-visible-burst)
at the first ramp and after restart. Inspect lights behind scenery, shadows
at a distance and under bridges. Compare the intro and countdown with
143.5 and 143.7 FPS at 90 Hz. Check High and Maximum terrain, 4K up to
400 FPS, pause spacing, resume and countdown shutdown.

Check [Next Event](../knowledge/Known%20behavior.md#next-event-during-results-playback)
after timed playback with moving objects. Confirm a second race and cleanup.
Separately let [automatic Replay](../knowledge/Known%20behavior.md#snow-jam-automatic-replay-camera)
cross tick 3,441 and return to results. Compare flight and landings at both
physics rates. Keep unsupported cameras, roster changes and timed
Autoload guarded. Preserve the [Replay storage](../knowledge/Replay.md#replay-storage)
guideline of 2–6 MiB. See L1 for host library differences.
