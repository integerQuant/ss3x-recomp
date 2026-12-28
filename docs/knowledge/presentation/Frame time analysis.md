# Frame time analysis

[Graphics presentation](Graphics%20presentation.md)

## Frame time-series capture

`SSX3_PROFILE_TIMESERIES=1` adds integer-only, errno-preserving monotonic and thread
CPU diagnostics. [The Source loop](../../../src/game/services/process/game_loop.c)
records complete calls and nested dispatch/service/wait/update/draw durations.
[Renderer cycles](../../../src/game/rendering/frames/frame.c) record prepare,
lock, prior-tail, present, capture, clear/fog, sort, early-current, flush, texture
reap and unlock costs. Default play leaves tracing disabled; no waits, clocks,
GPU completion or game arithmetic are substituted.

[Player pickup markers](../../../src/game/player/state/lifecycle.c) use
`NATIVE_BOOST_PICKUP` for each speed or trick award. Match the monotonic
start time to the surrounding `NATIVE_SIM_STEP` and `NATIVE_PRESENT_TIMING`
records. Check the rider index before attributing an award to the human.
`remaining_bits` holds the updated duration as raw float bits. Cue and
speech durations cover the synchronous requests, excluding later mixing.
Check successive `NATIVE_RIDER_SAMPLE` steps and fractions within one
epoch to distinguish uneven movement from a late present. The camera
position is the view passed to rendering. On the matching
`NATIVE_POSE_DRAW` marker, `chase_move=1` means the view moved with the
[completed rider pose](Frame%20pacing.md#chase-camera-between-updates).
A missing field in older logs means the feature was unavailable.

For [capped live draws](Frame%20pacing.md#scheduling-draws-before-presentation),
`NATIVE_DRAW_BUDGET` reports the current frame's `start_ns`,
`wait_start_ns` and `deadline_ns`. Subtract start from wait start to measure
work before pacing. Compare that with `peak_ns`, the decaying high value
used for scheduling. `next_ns` gives the next presentation deadline.
`draw_after_ns` is the earliest draw time requested by this estimate.
Zero disables the extra wait. Use `NATIVE_FRAME_PACING.wait_ns` for
time left in the final wait. Measure input age from the matched poses below.

`NATIVE_CAMERA_RECOVERY` identifies the recovering rider and the active
and embedded chase targets. `keep=1` means their view history survives.
Match `NATIVE_BOARD_CHANGE` to `NATIVE_RIDER_RECOVERY` by physics step.
The latter records use of the first pose after a cut and replacement of
stale effect samples. `NATIVE_SCENE_UNAVAILABLE` reports the stage and
rider when a regular draw cannot use the sampled scene. An earlier
rider marker in that draw shows attempted work only.

[Source present markers](../../../src/game/rendering/startup/graphics_owner.c) copy
only actual completed publication/ACK receipts. [Vulkan API markers](../../../src/runtime/vulkan/present.c)
surround actual queue-present attempts, retaining success/suboptimal acceptance
and real failures. API presents can include retained Replay; an ACK is not a
scanout timestamp. Renderer cycles also span work across publications, so their
sequence number is not invented as a rendered-content identity.

Completed scene calls publish raw course-distance and position bits for actual
human roster entries. Floating-point conversion and course percentages occur
offline. The [analyzer](../../../scripts/frame_timeseries.py) emits CSV,
PNG/SVG plots and course-bin median/p95/p99/max intervals. It deduplicates valid
ACK identities, retains separate clock domains, excludes invalid clocks and
clipped intervals, and attaches only matching-renderer past course markers with
an explicit age limit. Dirty/unknown/transition boundaries split course epochs.
Nested loop phases and command/wait spans overlap and must not be added as
exclusive frame costs. MangoHud CSV stays on its own logging-relative time axis.

Use `--native-log`, optional `--mangohud`, `--output-dir` and optional monotonic
`--begin`/`--end` with the analyzer. Enable MangoHud at the actual title command,
using the installed wrapper and a capture-specific writable logging directory;
keep presentation/FPS/filter overrides unset. Run through the shared validation
workflow and preserve executable identity. Per-frame logging, queries, overlay
and CPU sampling add overhead. Main/independent source reviews, nine isolated
parser/plot boundary cases, production-title compilation and the real capture
below passed. Exact GPU-command-to-content-frame identity remains open.

## GPU batch timestamps

Use `SSX3_PROFILE_FRAMES=1` with `SSX3_PROFILE_GPU_BATCHES=1` alongside
the time-series switch to retain every completed GPU timestamp pair in
`gpu-batches.csv`. The [Vulkan device](../../../src/runtime/vulkan/device.c)
normally logs only a sample of these pairs. Stream 0 covers renderer
commands and stream 1 covers output. Check serial continuity in each
generation and reject missing or unavailable timestamps before measuring gaps.

Within the same device queue use the timestamp period encoded as
`period_f32_bits` in nanoseconds per tick. Account for `valid_bits` wrap.
A positive gap between successive GPU spans measures time outside those
commands. It can include other clients or driver work. The host
`monotonic_ns` records collection after the fence. Never subtract a GPU
timestamp from that host clock. See the [Snow Jam comparison](Frame%20pacing.md#uncapped-gpu-gaps-and-input-timing).

## Matching input to presentation

A step can use a fresh [gamepad report](Frame%20pacing.md#gamepad-sampling)
while reusing a logical input row. `held` and `end_ns` describe the row.
`poll_ns` gives the newest eligible poll, `polls` counts reports since the
previous cutoff and `taps` identifies short presses carried into the
sample. Bits 0–7 represent digital controls and bits 8–13 face and
shoulder buttons. `NATIVE_PAD_RATE` counts successful application polls
over the recorded interval. See `pad-rate.csv`. This count includes the
regular capture and cannot measure the device's own report frequency.

At 90 Hz, [human input](../../../src/game/replay/player_causal_input.c)
records the actual decoded row and cutoff in `NATIVE_STEP_INPUT`.
`NATIVE_POSE_DRAW` records the pose pair and the newer pose's weight
after the final view. The analyzer exports both markers separately and
writes `input-poses.csv` for the first observed contribution of each
fresh step. It matches physics owner, epoch, step and human roster index,
then renderer and physical command bank. The [frame loop](../../../src/game/rendering/frames/frame.c)
presents the prior bank before rotating the bank built for the new pose.
The analyzer requires a successful `NATIVE_RENDERER_FRAME` from
`draw_cycle` to the next `cycle`, then a source publication for the same
renderer and physical frame number after that rotation. A present inside
the draw cycle belongs to the earlier pose. The analyzer requires one
accepted Vulkan present inside the matched publication interval. Steps without a fresh sample, backlog
delivery, weights rounded to zero, camera cuts and ambiguous matches
do not qualify. Use uninterrupted traces and check coverage against
`step-input.csv` before comparing runs.

`cutoff_ms`, `read_ms`, `draw_ms` and `present_ms` all start at
`sample_ns`, the eligible poll time or the row end on earlier traces. Subtract adjacent values for stage costs.
Weight describes pose interpolation. A packet can leave the visible
rider unchanged. This trace does not measure first changed pixels.

`NATIVE_MODE4_CONTACT` records the local player's nearest contact,
validation result and rail actor flag. Match `mode4-contact.csv` to
the input step by owner, epoch and step to distinguish a rejected
contact from an unavailable pose.

## Windows audio and display traces

The same time-series switch enables these observations during a normal title run.
Resource samples alone cannot recover them afterward. The analyzer exports
separate CSV files on the monotonic clock and lists row counts in the summary.

- [WASAPI](../../../src/platform/windows/audio_wasapi.c) records the maximum
  interval between fill calls and maximum mixer time in nanoseconds.
  Minimum padding, target and capacity count stereo frames at 48 kHz.
  `empty` counts empty running queues, `short_blocks` counts accepted active
  renders with fewer than 256 frames, and `idle` counts intentional silence.
  Full-scale sample counts alone cannot establish audible clipping.
  Readers drain published intervals outside the state lock. They normally
  span about 250 ms, publish early after an underrun and can extend if
  readers stall. The last event times help correlate stalls. Stopping the
  process without disposal can lose the final interval. Sum interval counts
  only. The read-time counters are cumulative within a device lifetime.
- [Display changes](../../../src/platform/common/frame_present.c) record one
  attempt per call, including retries and recovery. The operations mask
  identifies Vulkan close (1), SDL mode issue (2) and Vulkan open (4).
  Their durations are nested in the call. The target can still reflect the
  previous request on an early refusal. Drawable size is the committed size.
  [Render choices](../../../src/game/rendering/display/fe_video_settings.c)
  include the requested base size, scale per axis, capability mask, limits
  and result of extent validation for candidates reaching that check.
- Frame pacing includes wait time and missed deadlines. Vulkan present rows
  include the acquired swapchain image index and suboptimal acquisition flag.
  A reused index is normal. Neither timestamps nor indices establish pixel
  corruption or capture what was visible on the monitor.

## Metro City performance evidence

A controlled capture through 98.8% course progress confirms the first slowdown's
cause and identifies a separate late renderer bottleneck. Ordinary close and
retirement exited 0. Settings were 1920×1080 borderless output, SSAA with
3840×2160 backing, High terrain, 16× anisotropy and FIFO. Source and executable
stayed frozen. The selected 329-second interval contains 19,553 completed Source
publications and 19,553 accepted Vulkan API presents. Standing/reset time near
4.5% is excluded from the regional comparisons below. These observations do not
qualify MSAA, finish/results or physical scanout.

| Course progress | Measured cadence after draw-cap removal | Cause evidence |
| --- | --- | --- |
| 10.2–22.5% | Mean 16.70 ms, 59.9 FPS; previously 33.34 ms, 30.0 FPS | Original camera policy is active; 1,928 draw attempts bypass its two-update requirement. Updates per draw average 1.002. |
| 30–80% | Mean 16.67 ms, 60.0 FPS | One update per draw, about four packet batches per frame and no immediate visibility draws. |
| 93.0–98.5% | Mean 24.50 ms, 40.8 FPS | About 35 immediate visibility draws per frame; early command execution averages 19.68 ms of a 23.24 ms renderer cycle. |

The original loop explicitly requires two updates before drawing when one-view
camera channel 8 exceeds 0.9, or when multiple views are active. Authentic Metro
map flags match the first region, and the new runtime policy/bypass counters
confirm activation there. The native loop now permits drawing after any consumed
update. Input sampling, 60 Hz simulation, catch-up, actual renderer readiness,
declines and error/close handling remain intact. This intentionally removes retail
throttling; it does not implement independent rendering or 90 Hz physics.

The late region submits sun and light-marker lens-flare visibility queries through
[native occlusion](../../../src/game/rendering/scene/occlusion.c). Each previously
opened a separate draw, submitted and waited, then released retained surfaces
through more synchronous Source/Main requests. About 35 queries generated roughly
210 such requests per frame. Source CPU averages 2.85 ms during the 19.68 ms early
stage: much of the elapsed time is serialized renderer work and waiting, rather
than simulation arithmetic. Target/shadow passes also increase. Cache occupancy
peaks at 221, below the 384-entry eviction threshold; zero packet flushes are
caused by eviction or capacity. Enlarging memory budgets is not supported by this
capture.

Direct Vulkan submissions can mix visibility queries and ordinary draws on
one target. This removes a batch and fence wait at each change between the
two. Target changes, result slot reuse and frame completion still flush in
order. Frame capture retains its separate query and ordinary operations. Packets own their copied vertices and retain each real result sink until
completion. A repeated sink flushes its older pending query before reuse, and
renderer storage cannot retire pending sinks. Main shares submission and fence
completion across each query group, then publishes individual actual counts.
Completed prefixes survive later failures; unsubmitted or cancelled work never
becomes available. Resource-close retries retain their owners and first errors.
The lens consumer reads the completed previous frame, so this preserves its
existing result timing without a fence wait for every individual query.

Captured frame versions classify homogeneous query batches, retain committed
prefixes and expose each query's actual result during Replay. Static Main and
independent reviews cover ordering, partial completion, abort, reuse and retirement.
Optimized Debug production-title and lifecycle-target compilation passed. An
existing offscreen Vulkan check confirms individual and batched counts of 16 and
8 samples, mixed-batch rejection during capture, two-draw committed prefixes, repeated Replay,
out-of-range rejection, unchanged output pixels and final retirement. The fixture's
stale empty-detail assertion now reads the actual weather collection. This checks
the backend/capture/Replay component; the complete Source/Main gameplay path and
late-region FPS benefit was initially unqualified. The owner subsequently reports
the framerate drop seems fixed on the batched-query build. That is finite manual
acceptance of the reported slowdown, without a new post-batching time series or
cross-course performance/stability claim. No further game/window run is scoped.

Optional attribution records original policy/value/views, last query coordinates,
current layer, draw attempts/declines, flush reasons, cache activity and aggregated
Source/Main operation costs/status. Query coordinates and current layer are
observations at different moments. Source/Main durations overlap and must not be
summed. Counter analysis rejects resets, saturation and clipped intervals; first
samples are baselines. Twelve offline analysis cases passed. Exact GPU-command to
content-frame association remains open. Diagnostics are disabled during default
play. Raw captures, plots, binaries, receipts and preservation records stay outside
Git in local context; see [resources](Rendering%20performance%20and%20budgets.md#resource-use-and-budgets).
