# Current handoff

One Main owns Replay, gameplay and integration. Read AGENTS, the
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md)
and [plan](../knowledge/Development%20plan.md). The owner handles gameplay.
The authorized widescreen menu passes are complete. Handle frontend work
personally. Preserve media, actual saves, the installed title, recovery
and unrelated sky documentation. Local commits only.

## Current checkpoint

The optimized Debug build restores [rider shadows](../knowledge/Known%20behavior.md#missing-rider-shadows)
and reduces [mesh decoding and uploads](../knowledge/Graphics%20presentation.md#rider-mesh-uploads).
Both builds and scoped pose, morph and renderer checks passed. The
debug launcher reports the draw mix and vertex counts by event phase.
No gameplay was run for this change.

## Next checkpoint

Check body and board shadows on snow and in the air. Compare [intro timings](../knowledge/Gameplay%20status.md#independent-timing)
and rider placement at Snow Jam and Metro City with countdown.
The last two longer intros reused all five opponent shadows per extra
view but remained below 144 FPS. Inspect frame CPU, Vulkan batch time,
draw counts and vertex traffic. Compare High and Maximum, then 4K deadlines
up to 400 FPS. Review pause spacing, resume and paused countdown shutdown.

Check [Next Event](../knowledge/Known%20behavior.md#next-event-during-results-playback)
after timed playback with moving objects. Confirm a second race and cleanup.
Separately let [automatic Replay](../knowledge/Known%20behavior.md#snow-jam-automatic-replay-camera)
cross tick 3,441 and return to results. Compare flight and landings at both
physics rates. Keep distinct camera classes, roster changes and timed
Autoload guarded. Preserve the [Replay storage](../knowledge/Replay.md#replay-storage)
guideline of 2–6 MiB. See L1 for host library differences.
