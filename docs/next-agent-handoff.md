# Current handoff

One Main owns native Replay, gameplay, software input and runtime integration.
Apply [workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md),
[plan](../knowledge/Development%20plan.md) and AGENTS. Local commits authorized.
PR #2 is merged; Settings/widescreen/timing branch remains active.
No game/window/native test execution or image inspection; Uber remains deferred.

## Active implementation

[Independent render resolution](../knowledge/Graphics%20presentation.md#independent-render-resolution)
now joins the native 640×480–2560×1920 selector, v4 preferences/v1–v3 migration,
Source frame-boundary rendezvous and recoverable replacement of actual default
front/back/depth resources. Two stable original owner slots preserve prior backing
until actual rebind/initialization succeeds; partial candidates and failed callbacks
retain cleanup. Real GPU initialization clears cover both color images and depth.
Physical scissor, loading/readback, capture UV/crops, frame versions and presenter
fit dimensions use selected extents. Cancel/shutdown keep pending target identity;
callback unbind is owner-checked and retryable. Cold startup waits for real renderer
readiness. Main and independent source reviews and production-title compilation
passed. No runtime, visual, capture, memory or driver qualification is claimed.

Earlier monitor/window/fullscreen/refresh, VSync modes and 15-second Keep/Revert
remain compiled. Output budgets admit 4K; internal rendering still defaults to
1280×960 and every exposed render size preserves 4:3 and original logical640×480.
Next checkpoint: actual widescreen projection/frustum and separate
HUD/menu/movie/capture layout before quality.
Keyboard/mouse and translations remain open. PC0–PC14 retain full scope.
[Timing research](../knowledge/Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
defines future fixed 90 Hz physics; source pacing/simulation remain 60 Hz.

## Preserve

Prior tint/clone, Autoload, Script/camera/radio, particle, safe track, profiling,
numeric/query/mesh and 2× 4:3 work retain their evidence limits. Tiling, sparse seams,
ramp joins, saved physics child, unidentified HUD senders, secondary curve backing
and finish/Replay/return/Career/audio remain open. Keep unknown paths guarded;
media/builds/saves/raw evidence stay outside Git. No further publishing requested.
