# Current handoff

One Main owns native Replay, gameplay and integration. Apply AGENTS,
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md) and
[plan](../knowledge/Development%20plan.md). Local commits authorized. Settings/
widescreen branch active; PR #2 merged. Uber deferred. No fresh game run scoped.

## Current checkpoint

Owner requests identifying and removing Metro City slowdown causes. One approved
profiling pass is complete through 98.8%; ordinary close/retirement exited 0.
Current capture settings: 1080p borderless, SSAA 3840×2160, High terrain, 16× AF,
FIFO. Source/executable stayed frozen. Original media, saves/config and profiled
binary are preserved; raw captures/receipts/hashes are in ignored local context.

At 10.2–22.5%, runtime original-policy activation and 1,928 bypasses confirm the
retail two-update draw gate. Removing it restores about 30→59.9 FPS while keeping
60 Hz simulation, catch-up and real readiness/declines. At 93–98.5%, about 35
immediate lens-flare queries/frame dominate early command time; about 40.8 FPS
remains before batching. Cache eviction/capacity flushes are zero, peak entries 221.
See [performance evidence](../knowledge/Graphics%20presentation.md#metro-city-performance-evidence).

Ordered query batching is now integrated across copied Source packets, Main image
transport, actual Vulkan query results and captured-frame Replay. Review covers
partial prefixes, first errors, cancel, same-slot reuse, reentrant admission and
retirement. Title/lifecycle compilation and offscreen real 16/8 counts, committed
prefix, repeated per-query Replay and retirement pass. The existing test fixture's
stale detail assertion now checks the actual weather collection. The updated
manual executable is built; post-batching gameplay FPS is unqualified.

## Next work

No further game/window run is scoped. A future approved manual/profile route should
measure late FPS and real Source/Main visibility batching; offscreen acceptance
covers backend/capture/Replay only. Keep maintained checklist/known behavior and
preserve unrelated static sky audit unstaged. Broader 90 Hz/LOD/distance/input,
seams/fireworks, finish/ice-tunnel, lifecycle/audio and sky parity remain open.
Evidence, builds, saves and media stay outside Git.
