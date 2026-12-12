# Current handoff

One Main owns Replay, gameplay and integration. Read AGENTS, the
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md)
and [plan](../knowledge/Development%20plan.md). The owner handles gameplay.
Handle frontend work personally. Menu passes are complete. Preserve media,
saves, installed title, recovery and unrelated sky notes. Local commits only.

## Current checkpoint

[Numbered Replay saves](../knowledge/Known%20behavior.md#numbered-replay-saves)
passed both builds and isolated checks. Test UI overwrites on disposable slots.

## Next checkpoint

Resolve [first-draw rejection](../knowledge/Implementation%20gaps.md#failure-paths-and-timing)
and check pixels, error and retirement. The racing refusal remains unconfirmed.

Compare a second race past tick 9,121 at 90 Hz, 1080p, no AA and a 400 FPS
limit. Check `NATIVE_SIM_FAILURE`, moving object exits, shadows, combined
clears and frame intervals against the 3.80 ms median.

Check Snow Jam Look Back and Idle, overrides, return, Lazy and Direction N.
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
