# Render snapshots and scene costs

[Graphics presentation](Graphics%20presentation.md)

## Snapshot preparation and retirement

[Surface acquisition](../../../src/runtime/vulkan/surface.c) now retains an
exact partial image loan and resource view while its captured output copy waits.
Only that owner may resume through its own in-flight command. Image readiness is
published after preparation and sealing; Vulkan refuses an unfinished loan.

[The service job](../../../src/platform/common/graphics_service.c) retains the
same claimed job and parent/resource through that owned fence timeout. Arbitrary
pre-admission busy refusals remain terminal, allowing earlier queue retirements
to run. Positive queue completion separately enables image exposure or decline.

Capture abort cannot race a loan still owning its slot. Failed partial acquisition
retains its real snapshot until privileged job retirement closes it; Source close
can then consume the empty slot idempotently. Queue cancellation affects queued
work; a claimed copy joins its actual fence or terminal disposal before its result,
then follows decline/acknowledgement/retirement. No successful present is invented.

Retired captured-frame close now preserves busy/timeout as pending and uses its
actual shared-context cause. Presentation-settle timeout keeps the same receipt.
Terminal native refusals, including quarantined state, remain failures.

## Evidence and limits

The recorded race stopped with Source graphics `STATE` and completed retirement;
its original MAIN cause was absent from the log. These concrete source corrections
are not an attribution to that missing cause. Complete caller/lifetime and independent
ownership review passed; production compilation and normal title entry passed.
The essential capture identified MAIN native-window `INPUT` as the primary owner;
Source presentation abort followed it. [Controller input](../input/Controller%20input.md)
owns the concrete capability/lifetime correction. This does not qualify every
snapshot timeout, native failure, cancellation or replay variant.

The single authorized Snow Jam evidence run is complete. Its actual Player
second-physics-phase refusal and cleanup outcome are recorded in
[gameplay status](../gameplay/Gameplay%20status.md). No further game launch is authorized.
Successful return/reentry and correct geometry remain open.

## Circuit profile and render targets

The December 12 owner run at 09:56 used 1920 × 1080, 90 Hz physics and a
144 FPS limit. Counting full seconds with at least 50 completed steps and
50 aligned views, Vulkan accepted 132.9 frames per second on average. The
range was 78–140. These figures precede this change.

| Accepted frames per second | Seconds | Median render time outside present | Median draw batches |
| --- | ---: | ---: | ---: |
| Up to 105 | 12 | 8.52 ms | 11 |
| At least 125 | 228 | 3.42 ms | 4 |

Restricting the slower group to at least 80 steps left 11 seconds. Median
physics step time was 0.36 ms. Median target changes rose from one to six.
Surface retain and release each cost over 0.7 ms per frame on the calling
thread. Batch drawing cost 4.55 ms including the GPU wait.

The [graphics owner](../../../src/game/rendering/startup/graphics_owner.c)
flushes queued draws before a target change. One Main call can now acquire
the next surfaces, read dimensions and release the old pair. A texture
target transfers its level directly. Unchanged bindings can keep their
leases. Normal clears keep the bound pair until completion and close on
Main after capture settles. The explicit live display setup and cleanup
paths retain their separate finish and close steps. The offscreen Vulkan
check exercised repeated changes, same-surface retention and final release.

The [game loop](../../../src/game/services/process/game_loop.c) now schedules
presentation while physics is suspended. The pause screen retains its UI
commands for the current update. Extra frames redraw the world with current
cameras, published rider poses and effect samples. They leave simulation,
input and menu logic on their existing clocks. Movie transitions and
unavailable snapshots can still decline a redraw. The local launcher reports
pause captures, extra submissions and Vulkan acceptance separately. Compare
the next owner profile at the same settings before claiming an FPS gain.

## Starting wall draw cost

The [player renderer](../../../src/game/player/manager/draw.c)
retains each opponent's shadow image and projection at a single-player
wall. An extra view skips preparation and capture only for the same
update, phase, input row, generation, epoch, controller, rider, scene,
cut, mode, renderer and target. Replacement, update and shutdown release
image readers. Visible rider meshes still render on each draw. The
[intro also reuses the human shadow](../behavior/Course%20entry%20and%20rider%20timing.md#rider-motion)
within one update. The human shadow stays live during countdown.
Split views and racing keep independent captures.

In two [owner intros](../gameplay/Gameplay%20status.md#independent-timing), every
extra view reused all five opponent shadows. The first intro still had
a median 1,034 draws and 0.94 ms in Vulkan batch submission per extra
view. Countdown used 651 draws and 0.53 ms. In the second pair the
counts were 975 and 577. The debug summary now separates mesh, shadow,
[grid terrain and model strip draws](Frame%20pacing.md#terrain-and-model-strip-counts)
and reports mesh vertices submitted and skipped.

## Rider shadow distance

The [shared pose calculation](../../../src/game/player/manager/draw.c)
projects from the feet down to 9,000 game units, about 90 metres.
The previous far limit was 3,000. Near contact, texture width, capture
resolution and rider visibility rules are unchanged. The [projected terrain shader](../../../src/runtime/shaders/vulkan/grid.vert)
uses half the camera distance for shadow fading, doubling its range.
Terrain color and the rest of the atmosphere retain their own fog curves.
Only drawn terrain patches can receive a shadow.

## Light visibility

Both regular and sampled [marker draws](../../../src/game/gameplay/session/owner.c)
use less-or-equal depth testing without writing depth. The screen-space
sun overlay retains its own draw state. Each [query slot](../../../src/game/rendering/scene/occlusion.c)
records physical samples per logical pixel from its viewport, horizontal
projection scale and attachment sample count. The resulting fraction
stays between zero and one. Pending markers keep their own brightness
when the list changes order.

## Animated particles

The [emitter](../../../src/game/rendering/effects/particle_emitter_draw.c)
and [grid children](../../../src/game/grid/objects/class0_owner.c)
pass the same curve data to the [animated point shader](../../../src/runtime/shaders/vulkan/animated_points.vert).
Three random inputs vary velocity. Two vary the world position, whose
last basis vector carries the time slope. The trajectory polynomial uses
the difference between destination velocity and sampled velocity.
The previous shader had reversed the two groups. The [CPU bounds](../../../src/game/scene/particles/curve.c)
and separate particle track shaders already used the intended grouping.

An offscreen Vulkan check reads back one translated point at its
expected pixel and counts no samples at expiry. It also checks a
billboard on both sides of a depth surface and the projected terrain
fade. The debug summary counts projected patches, billboards and
animated points per event phase. Other emitters share these draws, so
counts alone cannot establish whether a particular firework appeared.

## Rider mesh uploads

Each part formerly decoded the entire vertex stream up to its highest
index on every draw. A scan of 842 high-detail rider meshes found
428,973 vertices across those prefixes and 206,254 in the actual part
ranges. The [mesh owner](../../../src/game/frontend/scenes/mesh_owner.c)
now prepares [immutable vertices and part ranges](../../../src/game/scene/mesh/decode.c)
once after material and palette resolution. Both the primary and shadow
draws use local strip indices. The original palette and strip remain
intact. A changed stream takes the checked decoder path.

Each animated draw applies the selected morph deltas starting at the
part's first vertex. Packets own the selected data before renderer scratch
or scene storage can retire. An asset scan checked 985,901 index references
across 4,310 high, medium, low and shadow strips. This measures redundant
work in the assets. Frame timings after this change still need an owner run.
