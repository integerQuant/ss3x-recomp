# Current handoff

One Main owns native Replay, gameplay and integration. Apply AGENTS,
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md) and
[plan](../knowledge/Development%20plan.md). Local commits authorized. Settings/
widescreen branch active; PR #2 merged. Uber deferred. No fresh game run scoped.

## Current checkpoint

Owner requests identifying and removing Metro City slowdown causes. The prior
236-second capture reached 98.4%, then ordinary close exited 0. Current settings:
1080p borderless, SSAA 3840×2160, High terrain, 16× AF, FIFO. Media, saves and
preferences are preserved; native/MangoHud/CPU/GPU/course evidence is retained.

At 10.2–22.5%, every loop consumed two updates, drawing at 30 FPS. Authentic kind-8
map flags cover player positions at 10.08–22.42%. The original camera/view policy
requires two updates before drawing, but runtime policy activation was unlogged.
The native loop now bypasses that restriction while retaining original policy
for observation, 60 Hz updates, catch-up and actual renderer readiness.
At 93.0–98.4%, early commands cost 18.3 ms wall and 2.6 ms Source CPU. Saved core
counter rates imply about 53 submissions per loop versus 6.5 in the fast middle.
The packet/image/cache boundary causing this fragmentation remains unmeasured.

Optional diagnostics cover original policy/value/views, last query coordinates,
current layer, draw attempts/declines, flush reasons, cache activity and separate
Source/Main image-operation costs/status. Image counters aggregate per cycle.
Main and independent reviews, optimized Debug title compilation and twelve offline
analysis checks passed. No FPS benefit is qualified. Raw evidence, exact build
receipt, binary identity and preserved previous executable are in local context.

## Next work

Fresh single-pass Metro profiling approval is pending. Keep source frozen during
qualification. Observe policy/bypass and late image/cache/flush costs, then fix
that demonstrated boundary with full ownership/errors/cancel/reuse preserved.
Do not bypass real GPU waits. Maintain checklist/known behavior and keep unrelated
static sky audit unstaged. Broader 90 Hz/LOD/distance/input, seams/fireworks,
finish/ice-tunnel, lifecycle/audio and sky parity remain open. Evidence, builds,
saves and media stay outside Git.
