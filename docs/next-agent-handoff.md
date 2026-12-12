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

The owner reached tick 180 at 90 Hz with a 144 FPS limit. The first effects
bucket refused a BASIC object without a prior step. The [gate correction](../knowledge/Known%20behavior.md#countdown-exit-at-90-hz)
passed both optimized Debug builds, World deadline and signed Replay CPU
checks. The manual command selects this build. Receipts, profile and recovery
are in local context. The final widescreen pass has component evidence only.

## Next checkpoint

Check the owner's next log for `NATIVE_START_GATE_EFFECTS`, sustained riding
and retirement. [Gameplay status](../knowledge/Gameplay%20status.md) records
the baseline. Investigate the absence of extra frames through the countdown.
Verify original behavior, populated World, AI, Mission, contacts, finish,
pause, reset and Replay at both rates. Keep guards for incompatible roster
changes and timed Autoload. Check final widescreen geometry and display
rollback with owner evidence.
