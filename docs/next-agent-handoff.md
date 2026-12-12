# Current handoff

One Main owns Replay, gameplay and integration. Read AGENTS, the
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md)
and [plan](../knowledge/Development%20plan.md). The owner handles gameplay.
The authorized widescreen menu passes are complete. Handle frontend work
personally. Preserve media, actual saves, the installed title, recovery
and unrelated sky documentation. Local commits only.

## Current checkpoint

Settings stores 60 or 90 Hz physics separately from the frame limit
through 400 FPS. Original profiles retain the original pair. Internal
resolution reaches 3840×2160 for 16:9 where supported. The debug launcher
uses the optimized Debug build, private preferences, profiling and MangoHud.
[Menu measurements](../knowledge/Graphics%20presentation.md#air-motion-and-vulkan-pacing)
cover direct queue wakeups at 4K internal resolution. Both builds, scoped
CPU and Vulkan checks and [16:9 menus](../knowledge/HUD%20and%20frontend.md#widescreen-menus)
passed. No gameplay was launched in this pass.

## Next checkpoint

The [owner profiles](../knowledge/Gameplay%20status.md#independent-timing)
precede these fixes. Confirm [automatic Replay](../knowledge/Known%20behavior.md#snow-jam-automatic-replay-camera)
crosses the trigger at tick 3,441 and returns to results and Next Event.
Keep distinct camera classes guarded until their contracts are implemented.
Compare [flight](../knowledge/Gameplay%20frames.md#airborne-presentation),
landing and rotation at both rates. Measure racing deadlines, render sizes,
visibility waits and missed frames at 144 and 400 FPS. Check starting wall
poses, pause and restart in owner runs. Preserve roster and timed Autoload
guards and the [Replay storage](../knowledge/Replay.md#replay-storage)
guideline of 2–6 MiB. See L1 for host library differences.
