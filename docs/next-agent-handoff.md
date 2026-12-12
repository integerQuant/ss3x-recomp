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

Both optimized Debug builds passed. CPU checks covered preferences and layout,
clock, pose, decoded controls, input delivery, pause, AI and signed storage.
One isolated menu run confirmed wrapping, Keep and Revert with both pairs,
keyboard and controller navigation and normal close. Window recovery required
floating the title. Subsequent recovery and widescreen changes have build and
component evidence only. See [Known behavior](../knowledge/Known%20behavior.md).
The manual launcher, frozen sources, receipts and screenshots are in local context.

## Next checkpoint

Review the owner's timing logs for course admission, physical steps and extra
draw submissions. Verify actual 60 Hz behavior, populated World, AI, Mission,
contacts, start gate, finish, pause, reset, Replay and retirement at both rates.
Retain guards for incompatible roster changes and timed Autoload. Resolve those
dependencies before expanding coverage. Check final widescreen geometry, display
rollback and overlay behavior with owner evidence. Do not infer gameplay parity,
achieved FPS or full Replay support from clock or menu tests.
