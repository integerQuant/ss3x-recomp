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

The previous run reached a second race and ended on [SDL queue exhaustion](../knowledge/Known%20behavior.md#input-queue-exhaustion-during-racing).
The owner has yet to run the drain, airborne blends and earlier GPU output.
[Starting wall riders](../knowledge/Known%20behavior.md#starting-wall-riders)
now apply heading on the correct axis. [Wide loading](../knowledge/Graphics%20presentation.md#widescreen-layout)
keeps progress and art together. [Direct rendering](../knowledge/Graphics%20presentation.md#air-motion-and-vulkan-pacing)
can leave one ordinary batch in flight during CPU work. Both builds,
CPU pose and clock checks and offscreen Vulkan passed. The debug launcher
uses private hardware labels and reports overlap, rider heights and actual
render dimensions. Evidence and recovery stay in ignored local context.

## Next checkpoint

Use the next owner report to check Snow Jam visibility and Metro City
floor clearance against intro pose data. Check wide loading screens.
Compare deferred batch counts and waits, render dimensions and deadlines
at matched settings. Check queue growth and airborne transitions across
results and the next event. Confirm physical controls, pause, restart,
HUD clearance and display rollback. Preserve roster and timed Autoload
guards. Host library versions differ from the saved Vulkan record. See L1.
