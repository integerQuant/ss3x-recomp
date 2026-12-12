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

The latest owner run passed three countdowns, then stopped at circuit end.
Read [Replay recovery](../knowledge/Known%20behavior.md#circuit-finish-and-automatic-replay)
and the [profile](../knowledge/Graphics%20presentation.md#circuit-profile-and-render-targets).
Timed actor order, automatic seek recovery, graphics target changes, pause
redraws and single-view HUD spacing passed both builds and eight scoped checks.
The local `ssx3-recomp-debug` command uses MangoHud and separates pause and
racing costs. [Controller mappings](../knowledge/Controller%20mappings.md)
covers both presets. Recovery and reports stay in local context. Host library
versions differ from the saved Vulkan record. See backlog L1.

## Next checkpoint

Use the next owner report for PC13x. Confirm normal automatic Replay at the
finish and return to results. Check rollback markers, paused redraws,
restart, rider stability, intro culling, corner HUD clearance and display
rollback. Compare draw costs in crowded starts at the same settings. Verify
both rates and preserve guards for roster changes and timed Autoload.
