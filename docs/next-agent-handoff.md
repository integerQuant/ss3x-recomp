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

[Owner timing](../knowledge/Gameplay%20status.md#independent-timing) covers
the restart failure and the measured 60 FPS ceiling. [Restart and pacing](../knowledge/Known%20behavior.md#course-restart-and-frame-pacing)
changes passed both optimized Debug builds and scoped CPU checks. The
manual launcher enables MangoHud and summarizes Vulkan acceptance, camera
fallbacks and intro visibility. [Draw optimizations](../knowledge/Graphics%20presentation.md#high-refresh-draw-costs)
and [restore guards](../knowledge/Known%20behavior.md#replay-restore-and-draw-storage)
passed scoped verification. Host library versions differ from the saved Vulkan
record. See backlog L1. Recovery and reports stay in local context.

## Next checkpoint

Use the next owner report to qualify restart through a second countdown,
camera stability, menu captures and course throughput. Check `NATIVE_INTRO_RIDER`
against script flags and culling. The missing intro characters still need
a demonstrated cause. Verify board transitions, contacts, finish and Replay
at both rates. Keep guards for incompatible roster changes and timed Autoload.
Check widescreen geometry and display rollback with owner evidence.
