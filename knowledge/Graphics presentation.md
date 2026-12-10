# Graphics presentation

Native Source rendering and MAIN window presentation share typed queue, Vulkan
and captured-frame owners. [Gameplay status](Gameplay%20status.md) owns observed
progress; this note owns the presentation responsibility.

## Ownership

[Renderer frames](../ports/xbox/native/game/native_renderer_frame.c) execute the
prior command-bank tail, present, begin capture, clear, rotate/sort, execute early
commands and flush. Actual submission/retirement precedes texture-reader release.
[Graphics](../ports/xbox/native/game/native_graphics_owner.c) retains queued draws,
targets and image operations through completion or cancellation.

[The graphics core](../ports/xbox/native/game/startup_native_graphics.c) submits
Source jobs and retains the exact presentation ticket. MAIN pumps actual window
and GPU work, publishes the genuine presentation receipt and acknowledges it.
Failed candidates follow actual disposal rules; an already presented nonterminal
frame must finish its acknowledgement. Title entry retains MAIN, Source and cleanup
failures separately; its report now includes the original MAIN cause.

## Render resolution

The owner-requested title default is 1280×960 internally and in the initial
window, preserving 4:3. Cameras, projection and UI retain the original 640×480
logical coordinates. Default attachments, Vulkan viewport/scissor and point sizes
scale by two; authored offscreen targets retain their own dimensions.

Loading UI, physical surface configuration, memory budgets, readback metadata and
fullscreen capture sampling follow the actual extent. Stream-pause captures retain
the original logical crop. Native Replay image versions already carry actual image
dimensions; their representation is unchanged. Other window sizes preserve aspect
with nearest-neighbor sampling. These changes passed the combined production-title build and have
no new runtime or visible acceptance.

Static review found no demonstrated presentation/resize synchronization defect
that explains the reported square tiling. FIFO presentation and the 60 Hz frame
clock remain active; window scaling alone has not been established as its cause.

## Snapshot preparation and retirement

[Surface acquisition](../ports/xbox/native/game/gpu_gl_surface.c) now retains an
exact partial image loan and resource view while its captured output copy waits.
Only that owner may resume through its own in-flight command. Image readiness is
published after preparation and sealing; Vulkan refuses an unfinished loan.

[The service job](../ports/xbox/native/game/host_graphics_service.c) retains the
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
Source presentation abort followed it. [Controller input](Controller%20input.md)
owns the concrete capability/lifetime correction. This does not qualify every
snapshot timeout, native failure, cancellation or replay variant.

New game runs are stopped. The specifically necessary MAIN-cause capture is complete;
routine gameplay qualification remains deferred.
Sustained riding, successful return/reentry and correct geometry remain open.
