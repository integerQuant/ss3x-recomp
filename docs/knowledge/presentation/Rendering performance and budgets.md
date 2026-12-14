# Rendering performance and budgets

[Graphics presentation](Graphics%20presentation.md)

## CPU performance

The route-confirmed moving Snow Jam interval attributes about 38% of sampled
user CPU work to `feraiseexcept` and 10% to full scene-tree counting for nearby
queries. Coarse device-wide GPU utilization averaged 15% during that interval.
These are neither frame-time shares nor a measurement of the specific slow
sections; no Metro profile or per-frame CPU/GPU timings were captured.

The [numeric implementation](../../../src/game/services/numeric/renderer_numeric.c)
now checks the actual x87 state before repeating an inexact exception raise. On
glibc x86, an already-set precision flag with no pending unmasked exception needs
no additional library call. On Windows the [MinGW path](../behavior/Host%20and%20installation%20fixes.md#windows-frame-time)
checks both x87 and SSE status under the title controls. Other environments
retain the existing raise. Arithmetic, rounding, MXCSR and per-thread policy stay
unchanged. Production compilation passed with no warnings. Both native numeric
copies match the previous implementation across 25,088 public-API cases each; a
192-case six-class exception matrix also matches normal and SIGFPE context. The
representative five-million-call multiplication workload fell from about 273 ms
to 33–35 ms with the same result checksum. This is an isolated numeric benchmark;
any game-level performance gain remains unmeasured. Nearby refresh now replaces
whole-scene temporary allocations with scratch matching the original result caps;
it still traverses every selected item and validates all counts before retaining
or publishing anything. Whole-tree counting remains only for overflow diagnostics.
The mesh decoder normalizes integers with a bounded bit-count step and keeps its
exact integer RNE calculation. These additional changes passed production compilation. The decoder matched the
previous implementation in 1,048,576 cases across raw component codes, four
rounding modes, sticky/clear flags and both morph strides, plus 3,430 input-boundary
cases. A representative decode workload improved from about 32.8 ms to 28.6 ms;
this is component timing, not a gameplay FPS result. Native query
boundary/retirement variants and gameplay performance remain unqualified.

## Resource use and budgets

The saved moving-race interval, before the latest numeric optimization, averages
about 0.39 CPU cores across all title threads and 15% device-wide GPU activity
(2–22% sampled range). These interval averages do not measure the slow sections,
prove frame headroom or describe the latest binary's CPU/GPU utilization. Low
aggregate utilization can coexist with serialized work and genuine waits.

The later brief 1080p startup/menu/Snow Jam/Pause route reported about 233 MiB peak
process RSS, 132 MiB sampled per-process resident VRAM and 18 MiB GTT, with no swap.
Tracked Vulkan reservations peaked near 108 MiB with no arena fallbacks or budget
refusals. These different memory categories must not be summed as unique memory.
This short route does not measure the sustained slow sections or establish a
performance gain or whole-game memory bound.

The title and manual launcher impose no process RAM limit or CPU affinity cap.
The [Vulkan context](../../../src/runtime/vulkan/device.h) does cap its tracked
device-memory allocations at 1 GiB per context, including buffers and images;
this is neither total process RAM nor measured dedicated VRAM. Normal title
rendering and presentation share that context through the graphics service and
window owner; this is not a separate allowance per frame or draw. Reusable geometry
and uniform arenas check remaining allowance before allocation. Budget pressure
could therefore affect that reuse even without an explicit allocation refusal;
the saved run did not record reservation peaks or arena admission/fallback counts.

Title validation records actual executable-matched PID CPU ticks,
resident/high-water RAM and deduplicated DRM clients at half-second intervals.
Each client retains its own memory regions and engine counters; shared buffers,
CPU mappings and GPU regions must not be summed as unique game memory. Missing
measurements remain unknown, and monitoring errors preserve the command's real
exit and timeout. `--no-resource-sampling` disables this diagnostic sampling.
The [kernel format](https://docs.kernel.org/gpu/drm-usage-stats.html) defines DRM
identity, units and AMDGPU's deprecated resident-memory alias.

The Vulkan context also reports its reservation high-water and per-buffer arena
fallback counts at device close. Reservations precede actual allocation and can
briefly include a failed allocation; they are not committed/resident VRAM peaks.
Fallback counts include pooled-buffer reuse and do not count missed frames.
Production compilation and pure monitoring checks passed: unit-labelled DRM
parsing/deduplication, actual process RSS collection, preserved zero/nonzero exits,
timeout cleanup and nonfatal log I/O failure. No new game resource measurements
or exact game-frame GPU timings are established by those monitoring checks.

The later frame time-series Metro City route has complete half-second process/DRM
sampling: reported process RSS high-water about 284 MiB, sampled per-process
resident VRAM about 257 MiB and GTT about 19 MiB, with no swap. Vulkan tracked
reservations peaked near 254 MiB with no budget refusals or arena fallbacks.
These are finite-run measurements, include overlay/profiling overhead, and remain
distinct categories rather than additive unique memory. They do not establish a
whole-game memory bound or exclude short-lived pressure between samples.

The owner proposes a 2 GB RAM target. Treat it as a provisional working-set goal
pending representative course measurements. Before changing allocation budgets,
measure process resident/peak memory, Vulkan live/peak reservations, per-process
VRAM and arena reuse/fallback alongside frame times. Extra capacity helps only
when it supports useful retained work or removes demonstrated allocation/streaming
pressure; it does not remove arithmetic or synchronization costs by itself.

## Optional detailed timing

`SSX3_PROFILE_FRAMES=1` enables host simulation-stage/call timing and timestamp
queries for the renderer and presenter command streams. Normal play leaves these
diagnostics disabled. Host wall-time logs preserve the existing frame counter, stage and
completion outcome, including pending/error returns; time between separate calls
is not charged to a stage; synchronous waits inside a call are included. Slow/error
calls and roughly one call per wall-clock second are sampled. The
logged update counter resets after each scene draw and is not a global frame ID;
the earlier modulo-120 periodic trigger therefore normally emitted no rows.

GPU queries bracket actual command recording and are read only after the existing
fence reports completion. There is no query WAIT flag or added GPU wait. Unsupported
or unavailable results remain explicit. Query ownership follows partial recording,
failed submission, retirement, device loss and shutdown; uncertain execution is
never treated as completion. CPU record/submit/wait durations, raw GPU ticks,
valid timestamp bits and the raw period encoding avoid new game-thread FP work.
Renderer and presenter have separate timing generations; sampled command rows and
closing aggregates are command spans, not physical display or exclusive GPU busy
measurements. Cumulative totals emit about once a second after real query retirement
and once
at close, allowing monotonic interval differences for GPU ticks and valid CPU
record/submit/wait samples. They exclude unavailable queries and invalid CPU
clocks; saturated counters and zero timestamps must not be differenced. The
streams share a queue and must not be summed as exclusive GPU activity. Exact
game-frame association remains open. The corrected CPU periodic trigger is
source-reviewed, production-title compiled and exercised in the frame time-series
capture below.

This implementation follows the [Vulkan query contract](https://docs.vulkan.org/spec/latest/chapters/queries.html).
Source and independent lifecycle reviews and production-title compilation passed.
The single authorized Metro City profile below is complete; no further game run
is authorized.

The shared vertex library now marks position output invariant across matching
shader calculations, following the [GLSL invariance contract](https://docs.vulkan.org/glsl/latest/chapters/variables.html).
Static inspection confirms the Position Invariant decoration in all sixteen
affected vertex modules. Numeric formulas, geometry and subpixel snapping are
unchanged. This closes a
shader consistency guarantee; it does not establish the cause or repair of the
reported residual terrain cracks.
