# Current handoff

One Main owns Replay, gameplay and integration. Read AGENTS, the
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md)
and [plan](../knowledge/Development%20plan.md). The owner handles gameplay.
The single permitted menu inspection is spent. No more launches are authorized.
Handle frontend work personally. Preserve media, actual saves, the installed
title, recovery and unrelated sky documentation. Local commits only.

## Current checkpoint

Settings → Performance stores 60 or 90 Hz physics separately from the gameplay
frame limit, including 180 FPS. Older configurations use the original pair.
[Gameplay frames](../knowledge/Gameplay%20frames.md) describes activation,
regular-step sampling and profiling. [Replay](../knowledge/Replay.md) covers
clean recording entry, input grouping and unsupported timed file import.
Native storage keeps the 512 KiB tier, exact larger lengths and 8 MiB ceiling.
The owner's 2–6 MiB range is a guideline.

The owner reached another race after stopping results playback for the map.
The run ended on [SDL queue exhaustion](../knowledge/Known%20behavior.md#input-queue-exhaustion-during-racing).
Main now drains redundant reports. [Trick exits](../knowledge/Gameplay%20frames.md#airborne-presentation)
carry the composed pose through clip and stance changes. [High-rate output](../knowledge/Graphics%20presentation.md#air-motion-and-vulkan-pacing)
can submit GPU work during the clock wait. Both builds, six CPU checks and
offscreen Vulkan passed. The debug launcher keeps MangoHud and reports actual
source dimensions, frame timing, input queue depth and board motion.
Recovery and evidence remain in ignored local context.

## Next checkpoint

Use the next owner report for PC13x and T7p1. Check a long run through
results and the next event for retained queue growth, wake failures and
board flips. Compare frame deadlines and GPU waits at matched settings.
Check physical controls, pause, restart, intro visibility, HUD clearance
and display rollback. Preserve roster and timed Autoload guards. The host
library versions differ from the saved Vulkan record. See backlog L1.
