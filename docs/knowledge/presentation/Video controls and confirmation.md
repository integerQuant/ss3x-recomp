# Video controls and confirmation

[Graphics presentation](Graphics%20presentation.md)

## Live VSync selection

The native VSync row cycles only complete, current-surface Vulkan capabilities:
On uses FIFO, Off uses immediate presentation, On (latest frame) uses mailbox and
Adaptive uses relaxed FIFO. These correspond to the actual
[Vulkan presentation modes](https://docs.vulkan.org/refpages/latest/refpages/source/VkPresentModeKHR.html).
Availability is queried on MAIN from the real surface and copied to Source with
the same owned capability generation. Incomplete queries retain the old snapshot
and retry; metadata queries do not drain or discard an active frame.

Presentation mode is part of the immutable pending request, actual applied state,
confirmation matching and saved configuration. Apply recreates the swapchain through
real disposal, rechecks support on the replacement surface and selects exactly the
requested mode. A rejected mode restores the previous configuration; unavailable
recovery can choose a supported window with FIFO. No optional mode is silently
substituted during a successful Apply. Source/frame/media clocks stay unchanged.
The existing FIFO API remains for other callers. Acquire, semaphores, command and
maintenance retirement fences, image capture, repaint, cancel and close retain
their existing real ownership in every mode. This does not claim scanout completion,
a performance improvement, unlimited rendering or 90 Hz simulation.

The connected VSync source passed Main and independent review and optimized Debug
production-title compilation. The finite 1080p route retained FIFO; alternative
mode changes, timeout, failure, reuse and driver behavior remain unqualified.

## Settings confirmation and UI

The owned sixth **Settings** main-menu row opens a native modal Video screen using
the original Options page, fonts, sounds, focus mesh and button glyphs. Controller
rows select **Display**, **Window mode**, **Display resolution**, **Refresh rate**,
**VSync**, **Render resolution**, **Aspect ratio**, **Apply** and **Back**. Windowed sizes include
1080p/1440p/4K when admitted; fullscreen choices come from actual mode tuples.
Borderless resolution and windowed/borderless refresh describe the desktop.
English fallback strings and sanitized display labels are integrated. Keyboard/mouse,
translations and quality controls remain open.
New nodes, cached text, capability clones, activation failure and normal/forced
frontend retirement retain their actual owners. The rebuilt 1080p page and controller paths have the scoped evidence above; broader
keyboard/mouse input remains open.

[The settings owner](../../../src/platform/common/video_settings.c) separates
edited, requested, applied and confirmed configuration with generation-checked
actions. MAIN reserves the full mode request while Source waits at a real completed
frame; lower pending work retains its identity through cancellation and shutdown.
Source resumes after completion or the actual host-close handoff. Cold startup
applies saved modes through this same owner without rewriting preferences.

A newer defined accepted presentation of the requested configuration starts
**15 seconds** of host-monotonic confirmation. Late/stale Keep is refused. Back,
Revert or timeout restores confirmed configuration. The edited values now follow
the actual successful restoration, including cancellation that proves the mode never
changed; previously rejected values could remain displayed as dirty. Pending or failed
restoration retains its real state. Recovery revalidates a removed
monitor and can choose a supported visible fallback. That fallback needs a new
defined accepted frame before recovery is declared successful. Further display
loss restarts recovery. Earlier recovery errors are archived separately when
restoration succeeds. A separate activation deadline handles no new frame.
Minimization/stalls do not pause the clock; real SDK/GPU waits can delay service or
restoration. This is a software deadline, not hard real-time hardware recovery.
Keep alone writes preferences; failed persistence retains the chosen runtime mode
and reports that it could not be saved.

Real window close behind pending resize facts is observed without consuming or
reordering them. MAIN wakes Source for actual closure and retains the native window
until cleanup; captured facts cancel only during final retirement. Real image,
surface and frame leases survive through their consumers. The settings owner
outlives frontend contexts and Source join. Runtime forwarding headers preserve
canonical native Core/window/image-call layouts.

## Artifact evidence

The owner locates the square pattern across the frame, especially on the red HUD
progress arrow. That arrow is one textured strip, using the original one-mip BC3
HUD atlas. An independent decode of the original asset contains the same pale
notch and darker red blocks visible in the supplied arrow crop. This identifies
that particular feature as authored texture content; the reported whole-screen
pattern remains unattributed. A sampled vertical line through the separate solid
red progress fill is uniform in the controlled captures, a narrow observation
that does not exclude artifacts elsewhere or at other times.

The controlled captures include fractional window scaling. The previous native
resize path recreated the SDL window and lost its window-manager placement, so an
exact 1280×960 client size did not persist during capture. The source now preserves
the SDL window while settling and rebuilding its presenter. Partial close/open
retains a resize continuation; ordinary image/gamma work waits, while minimize,
restore and shutdown remain available. Same-window event binding and queued facts
survive, with superseded resize facts following the current actual extent. This
connected implementation passed source review and production compilation; its
window/runtime variants remain unqualified. The mirrored presenter-state headers now
also include the same candidate-acceptance field, avoiding divergent native ABI
offsets. Saved client captures do not isolate the internal 1280×960 image from
presentation sampling. Genuine internal-frame capture and runtime qualification
of resizing remain open; neither establishes the cause of the reported tiles.
The owner subsequently reported no tiling during a complete Snow Jam circuit at
1080p fullscreen on this recovery baseline. That is a scoped owner observation,
not proof of a universal window-scaling cause. Residual sparse gray pixels at ground joins are tracked
separately in [terrain rendering](Terrain%20rendering.md#evidence-and-remaining-work).
