# Current handoff

One Main owns native Replay, gameplay, software input and runtime integration.
Apply [workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md),
[plan](../knowledge/Development%20plan.md) and AGENTS. Local commits authorized.
PR #2 is merged; Settings/widescreen/timing branch remains active.
No game/window/native test execution or image inspection; Uber remains deferred.

## Active implementation

[Live VSync](../knowledge/Graphics%20presentation.md#live-vsync-selection) joins
actual Vulkan surface capabilities, FIFO/immediate/mailbox/relaxed swapchain modes,
the native controller VSync selector and version-3 host preferences. Exact v1/v2
layouts migrate in memory with FIFO; only Keep writes. Pending request identity,
actual applied mode, rollback and 15-second defined-present confirmation include
presentation mode. Partial creation, real GPU/frame/input owners, fallback, cancel
and close remain connected; incomplete capability queries retry without publication.
First-start output-limit checks now follow actual physical-device initialization.
Main and independent connected source reviews and production-title compilation
passed. No runtime/visual/controller/driver qualification is claimed.

The prior monitor/windowed/borderless/fullscreen/refresh implementation is compiled;
checked output budgets admit 4K while internal rendering stays 1280×960 at 4:3.
Next checkpoint is independent internal render targets: coordinate Source default
color/depth/front adoption, logical viewport/scissor/loading, captures and retained
frame versions through real reset/retirement before exposing render scale.
Then widescreen and quality controls. Keyboard/mouse and translations remain open.
PC0–PC14 retain full scope. [Timing research](../knowledge/Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
defines future fixed 90 Hz physics; source frame pacing/simulation remain 60 Hz.

## Preserve

Prior tint/clone, Autoload, Script/camera/radio, particle, safe track, profiling,
numeric/query/mesh and 2× 4:3 work retain their evidence limits. Tiling, sparse seams,
ramp joins, saved physics child, unidentified HUD senders, secondary curve backing
and finish/Replay/return/Career/audio remain open. Keep unknown paths guarded;
media/builds/saves/raw evidence stay outside Git. No further publishing requested.
