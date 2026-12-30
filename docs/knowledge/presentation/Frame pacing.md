# Frame pacing

[Graphics presentation](Graphics%20presentation.md)

## Uncapped GPU gaps and input timing

On Linux with an RX 9060 XT, Snow Jam at 1920 × 1080 and 2× SSAA renders
3840 × 2160 before downsampling. The game used 90 Hz physics, Maximum
terrain, immediate presentation and no software cap. Headless Gamescope
and the virtual pad stayed the same. With basic tracing, the original
ride averaged 384.7 FPS and 69.1% graphics engine use. Matching the
[correct command bank](Frame%20time%20analysis.md#matching-input-to-presentation)
puts that ride at 11.27 ms poll to present, correcting the earlier 8.64 ms.

Both runs below also recorded [every GPU batch](Frame%20time%20analysis.md#gpu-batch-timestamps).
Each covers one start at race ticks 301–2800. Course lines varied. The
extra timestamp queries and logging add overhead.

| Measurement | Before | Joined draws and newer pose |
| --- | ---: | ---: |
| Accepted presents | 15,533 | 16,467 |
| Mean FPS | 372.8 | 395.2 |
| FPS from mean of slowest 1% of intervals | 256.6 | 272.9 |
| Interval p95, ms | 3.35 | 3.15 |
| Longest interval, ms | 6.24 | 7.39 |
| Game graphics engine busy, mean | 68.3% | 68.9% |
| Mean time between GPU batches per frame, ms | 1.04 | 0.95 |
| Physics steps matched to presents | 3,750 / 3,750 | 3,749 / 3,749 |
| Poll to physics read, mean ms | 1.91 | 1.86 |
| Read to first contributing pose draw, mean ms | 5.75 | 0.66 |
| Pose draw to accepted present, mean ms | 3.75 | 3.08 |
| **Poll to present, mean ms** | **11.42** | **5.60** |
| Poll to present p95, ms | 13.64 | 7.64 |

The [uncapped chase sampler](../../../src/game/gameplay/views/frame.c)
uses one physics step of history when the actual elapsed time agrees
with the completed step. This removes half a step of interpolation delay
without predicting a pose. All measured pose advances were positive.
The first contributing step had mean weight 15.8%, up from 12.1%.
Camera translation from the most recent snapshot applied to 63% of
draws, up from 46%. Check clearance near walls and camera corrections
during turns separately. Timing alone cannot verify the resulting view.

The [sampled ride](../../../src/game/rendering/frames/gameplay_scene_draw.c)
already has a captured overlay and published lens data. On extra live
frames with one view and AA off or SSAA, the [renderer](../../../src/game/rendering/frames/frame.c)
now emits the late effects and UI just after the early commands of that
bank, preserving sort order and matrix selection. The next callback
still handles the sampled lens bank. Regular draws retain their query
reads. Capture, playback, menu and postprocessing paths keep their
existing split. The change adds no queued frame.

Before the change 15,480 frames used five GPU submissions. Afterwards
13,941 used four. On those four-submission frames the mean gaps were
0.12 ms before clear, 0.12 ms before early geometry, 0.50 ms before the
main scene and 0.19 ms before output. The largest gap follows the work
before rider shadows. The [graphics owner](../../../src/game/rendering/startup/graphics_owner.c)
retires that work before Main prepares the joined scene. From the
retirement timestamp to the end of the renderer flush averaged 0.42 ms
on ordinary four- and five-submission frames. This overlaps the 0.50 ms
gap and includes command recording and submission. The limiter waited
under 0.001 ms per frame.

The driver's per-process graphics engine counter and Vulkan timestamp
spans measure different work. Combining submissions cut both gaps and
GPU work per frame. More FPS left average engine use near 69%. To overlap
the remaining preparation, isolate geometry, uniform and descriptor
storage while the earlier batch is still in flight. Preserve visibility
results and image ownership through its fence. Review the
[prior GPU fault](#snow-jam-gate-lighting-and-scenery-clipping) before
changing those lifetimes.

## Scheduling draws before presentation

The limiter already waited only until the absolute frame deadline. It did
so after choosing the pose. Controller reports could arrive during that
wait, but the rider on that frame could no longer respond to them.

For live 90 Hz rides capped above 90 FPS, the [game loop](../../../src/game/services/process/game_loop.c)
can now spend that spare time before drawing. The last acknowledged
presentation supplies the deadline and frame index. The [clock](../../../src/game/services/process/fixed_clock.c)
advances the same fractional schedule as the limiter. It reserves 1.5 times
the recent peak draw cost plus 0.5 ms. Cost runs from draw entry to the
start of the final wait. The peak decays by 1/32 per frame. A full budget
or missed deadline removes the extra wait. A change of owner, epoch, rate
or clock origin discards the old cost history. Input and physics can wake
the loop earlier. The limiter still checks the remaining time after drawing.
An overrun can still miss the target.

For a [normal chase view](#chase-camera-between-updates), a valid upcoming
deadline within one render interval anchors the capped pose. The sampler
targets 16.67 ms of history at 90 Hz when capped. [Uncapped draws](#uncapped-gpu-gaps-and-input-timing)
now target 11.11 ms. It stops at the
latest completed step. If the camera is two steps old the rider can cross
into the second retained pair. Camera translation still starts at the
pose belonging to the camera. Both movements require a consistent cut
and board state. Physics, input cutoffs and Replay records stay unchanged.

### Snow Jam latency comparison

The latency tables on this page use the [command bank that reached
presentation](Frame%20time%20analysis.md#matching-input-to-presentation).
Earlier results credited the frame already being presented when the
rider commands were built. Reprocessing the saved traces added one
actual render interval to each match. For example the revised 144 FPS
ride measured 16.36 ms after correction, up from 9.41 ms.

Optimized Linux build, headless Gamescope, 1280 × 800, AA off,
90 Hz physics and a virtual controller. Each column covers one ride
at ticks 301–2800. The uncapped column predates the move to one step of history.
The baseline is the last column of the
[previous comparison](#presentation-timing). Start phase and lines
through the course varied. Times are means in milliseconds unless marked.

| Measurement | Earlier 144 FPS | Revised 144 FPS | Revised uncapped |
| --- | ---: | ---: | ---: |
| Presented frames | 6,000 | 6,000 | 22,867 |
| FPS | 144.0 | 144.0 | 548.8 |
| Longest frame interval | 7.30 | 7.86 | 6.20 |
| Final limiter wait across all frames | 4.54 | 0.93 | <0.01 |
| Matched physics steps | 3,750 | 3,751 | 3,750 |
| Poll to physics cutoff | 0.40 | 0.47 | 0.47 |
| Cutoff to input read | 3.13 | 0.63 | 0.96 |
| Input read to first contributing pose draw | 6.98 | 6.72 | 5.76 |
| Pose draw to accepted Vulkan present | 12.06 | 8.54 | 2.24 |
| **Poll to present** | **22.57** | **16.36** | **9.43** |
| Poll to present p95 | 25.54 | 19.38 | 10.69 |

Both capped runs had zero missed deadlines. The revised draw reserve
averaged 1.88 ms for 0.90 ms of preparation. A first attempt averaged
16.64 ms but produced three uneven pose advances. Using the actual draw
time to validate the target and allowing the second completed pair
restored 0.625 physics steps per frame across all 5,999 capped intervals.

Every measured step had a fresh poll and a [matched present](Frame%20time%20analysis.md#matching-input-to-presentation).
A new pose starts contributing after roughly half a physics step plus
frame alignment. The measurement excludes device transport, time before
the chosen poll, display queues and scanout. It cannot establish a
button-to-pixel time or a guaranteed gain across starts.

No measured frame deferred for camera history. In the uncapped trace the
camera offset from the rider changed by 77.59 world units in one frame at
tick 1636 when the next camera update arrived. The physics root moved
8.8 units. The [landing trace](#camera-kick-at-landing) shows why that
root alone was a poor reference for the visible rider.

## Gamepad sampling

The [SDL session](../../../src/game/input/main_input_session.c)
targets a one millisecond interval for connected gamepads while the game
has focus. The main thread services reports between frames, during
software pacing and while servicing GPU waits. It skips elapsed deadlines
instead of polling repeatedly to catch up. Ordinary input updates still
poll the device, manage connections and apply rumble. The OS, controller
and connection determine when new hardware data arrives. Repeated reads
can return the same device state.

Each pad has a [128-report history](../../../src/game/input/input_sample.c).
The 90 Hz physics path takes the newest report through the simulation
deadline. A button pressed and released between adjacent deadlines
remains visible for one step. Multiple taps on one button within the
same step can only produce one press. Sticks and analog triggers use the
latest reading. Original calibration, binding and packet encoding still
apply. A new device token or loss of focus clears the history.

The game continues to publish 60 input rows per second. These rows
retain quick taps for menus and the 60 Hz simulation. They still govern
repeat timing, game updates and camera publication. At 90 Hz the
[human input path](../../../src/game/replay/player_causal_input.c)
commits the last button states with the physics step. Suspension rebases
the sampling window. Playback, deferred controls and scripted inputs keep
their existing sources.

### Snow Jam measurements

On Linux at 1280 × 800 with AA off, 90 Hz physics and a virtual SDL
pad in headless Gamescope, ticks 301–2800 produced the following results.
Each column covers one run. Row and poll age use the same steps and the
same deadlines. The 60 Hz row timestamp lets us compare the two sources
without assuming the clocks lined up across separate runs.

| Measure | 120 FPS | 144 FPS |
| --- | ---: | ---: |
| Software polls per second, including regular reads | 1,060 | 1,060 |
| Physics steps with a fresh report | 3,749 / 3,749 | 3,750 / 3,750 |
| Steps that reused a logical row | 1,249 | 1,250 |
| Row age at cutoff, mean | 8.78 ms | 6.72 ms |
| Report age at cutoff, mean | 0.46 ms | 0.47 ms |
| Report age at cutoff, p95 | 0.96 ms | 0.95 ms |
| Poll to physics read, mean | 1.93 ms | 2.40 ms |
| Poll to first accepted Vulkan present using the pose, mean | 27.35 ms | 23.43 ms |
| Poll to that present, p95 | 30.52 ms | 28.97 ms |
| Frame intervals over 10 ms | 0 | 273 |

Every report met its cutoff. After each measurement window the virtual
pad sent six alternating 4 ms bumper taps. All twelve appeared on the
next physics step exactly once. Native checks covered history wrap,
analog state, press, hold, release and device change. The delivery,
queue, timeline, decoded pose, physics pose and analyzer checks passed.

The timing excludes physical device latency, waiting for the next
poll and display scanout. The 144 FPS run had more long intervals than
the earlier run below. Each followed a camera deferral. The longest
was 13.58 ms. Measuring the effect of clock alignment on those waits
still needs repeated starts. The 120 FPS run peaked at 9.18 ms.

## Input to rider pose

Before high-rate sampling, Snow Jam on Linux at 1280 × 800, AA off and 90 Hz physics used a
virtual controller in headless Gamescope. Each cap ran once with its
matching refresh setting. The [input trace](Frame%20time%20analysis.md#matching-input-to-presentation)
matched all 2,500 new rows read during ticks 301–2800 in each run.
Times start at completion of a controller capture and end when Vulkan
accepts the first frame using the resulting pose. They exclude time
waiting for the next poll, hardware latency and display scanout.

| Stage | 120 FPS | 144 FPS |
| --- | ---: | ---: |
| Capture to physics read, mean | 6.97 ms | 7.68 ms |
| Read to first contributing pose draw, mean | 12.14 ms | 11.46 ms |
| Draw to queue present, mean | 12.31 ms | 10.41 ms |
| Total mean | 31.42 ms | 29.55 ms |
| Total median | 35.00 ms | 28.50 ms |
| Total p95 | 35.89 ms | 37.41 ms |
| Total maximum | 36.16 ms | 41.85 ms |

The latest-poll comparison gave 5.36 and 5.17 ms in these same runs.
A new poll can arrive while a frame using older input is in flight.
The earlier 4.79 and 11.46 ms figures cannot establish a regression.
The capture interval averaged 16.67 ms. At 120 FPS, inputs landing on
every third physics step averaged 27.16 ms to present. The group two
steps later averaged 35.48 ms. The clocks can shift a response by a
whole frame.

The [presentation sampler](../../../src/game/gameplay/views/frame.c)
keeps two physics steps of history. Interpolation lets the newest input
contribute before both steps have elapsed. Moving each sample forward
one step would have required an unfinished rider pose in 918 of 5,001
draws at 120 FPS and 919 of 5,999 at 144 FPS. The
[scheduler](../../../src/game/gameplay/session/schedule.c) publishes
camera and effect snapshots on input updates. At 144 FPS all 133 gaps
over 10 ms between queue presents followed an extra draw deferred for
camera history. No gap exceeded 10 ms at 120 FPS.

## Camera kick at landing

On Snow Jam at tick 1636 the camera moved 69.4 world units in a frame
while the board moved 3.8. When a spin ends, the original
[rotation code](../../../src/game/player/animation/pose.c) changes the
rider's root position to account for the pivot around the hips. The
bones already include that rotation. Between camera updates the port
followed the root shift as if the rider had travelled that distance,
then jumped back to the next published view.

[Pose history](../../../src/game/player/physics/physics_history.c) marks
a rotation exit after the bones were composed. The [chase target](../../../src/game/player/presentation/menu_physics_pose.c)
uses the composed position, including contact translation, up to that
exit. Further travel starts at the new root. If the camera predates both
poses, the sampler also accounts for the completed interval. A camera
published after contact already uses the new origin. The original physics,
[landing blend](../behavior/Racing%20and%20Replay%20fixes.md#sideways-slide-at-touchdown)
and camera collision response are unchanged.

One uncapped Linux ride at 1080p with 2× SSAA and 90 Hz physics covered
three landings. For each landing the table shows the frame with the largest
change in camera offset from the board under the old calculation. Adding
the recorded pivot displacement back to the sampled camera reconstructs
the old position on the same draw. Distances are in world units per frame.

| Landing | Old camera travel | New camera travel | Board travel | Old offset change | New offset change |
| --- | ---: | ---: | ---: | ---: | ---: |
| First | 60.53 | 8.88 | 8.01 | 53.07 | 15.55 |
| Second | 63.63 | 9.87 | 7.20 | 63.66 | 4.08 |
| Third | 28.81 | 16.23 | 9.34 | 20.14 | 6.99 |

A separate midair update on segment 35 moved the camera 55.42 units
while the board moved 5.87. The rider stayed in rotation throughout
the update. The trace cannot establish whether the camera needed to
clear scenery.

## Chase camera between updates

The game updates the chase camera on a 60 Hz input row. Each camera
snapshot belongs to the last physics step completed at publication.
A draw at 144 FPS sometimes needed a fraction of a step beyond
the latest snapshot. The rider already had both poses, yet the draw
waited for the next camera update. Even with three valid snapshots,
that wait could span a render slot.

The [view sampler](../../../src/game/gameplay/views/frame.c) now checks
whether the newest camera matches a retained rider pose at or before
the requested pair. On an eligible draw, [rider presentation](../../../src/game/player/manager/draw.c)
moves a private copy of that camera by the rider's displacement from
that pose to the interpolated position. The copy keeps its orientation
and projection. The original camera and its collision checks still
update once per input row. No extra simulation or controller update runs.

This applies only to a single local chase target at 90 Hz physics
with one of the three normal chase selections. The draw must have a
valid pose pair within the same cut, matching effects and at least two
camera snapshots. Scripted views, blends, Replay, rejoining after a
cut and missing or stale history keep their existing timing.

### Returning to a published camera

The next camera can arrive after part of its interpolation interval has
already passed. Switching immediately put most of the accumulated turn
or change of distance into a single draw. On Snow Jam two such jumps
occurred before collision avoidance or shake changed the camera position.

[Chase presentation](../../../src/game/gameplay/views/frame.c) now moves
the previous draw with the rider and blends the remaining difference
in position, rotation and projection over one physics step at most.
The rider still uses the same sample. Only a successful draw can seed
the next blend. New clearance adjustments, occlusion, shake requests,
board detachment, cuts and changes of target or camera selection
bypass the blend.

An uncapped Linux run on Snow Jam at 90 Hz physics, 1080p and 2× SSAA
compared each draw with the camera before the blend. Across 16,615
consecutive pairs less than one physics step apart, the largest camera
movement fell from 46.23 to 15.54 world units. At the 2,500 transitions
from a carried camera to a new publication, the 99th percentile change
in camera offset from the rider fell from 10.78 to 4.16 units. Near segment
35, the peak movement over 65 draws fell from 14.74 to 6.78 units. All
nine camera updates there had the same position before and after avoidance
and shake. The exact line of the earlier 55.42-unit jump remains unverified.

### Presentation timing

Before [deadline scheduling](#scheduling-draws-before-presentation),
capped rendering above 90 FPS sampled a slightly
newer pose within that history. The clock already smooths render jitter
by up to half a render interval. The additional time is half the
difference between a physics step and a render interval, limited to
half a render interval. At 144 FPS this allows 2.08 ms. The newest
completed pose and the end of the camera's pose pair further bound
the sample. The next deadline uses the original unshifted time.
This keeps input cutoffs, simulation, Replay and render pacing
independent of the pose adjustment. This remains the fallback when
no valid deadline is available for a capped draw. The earlier uncapped
path omitted the adjustment.

Snow Jam on Linux used 1280 × 800, AA off, 90 Hz physics and 144 FPS
in headless Gamescope. Each ride used a virtual controller. The
measurements cover ticks 301–2800. Clock alignment and the route
varied across starts. The debugger held the second ride at draw entry
only after the measurement window to check [window close](../behavior/Cancellation%20and%20shutdown.md#gameplay-window-close).

| Measure | Before | Camera run 1 | Camera run 2 | Camera and timing |
| --- | ---: | ---: | ---: | ---: |
| Frames following a camera wait | 1,253 | 0 | 0 | 0 |
| Intervals over 10 ms | 273 | 0 | 0 | 0 |
| Frame interval p95, ms | 9.80 | 6.97 | 6.98 | 6.99 |
| Longest interval, ms | 13.58 | 7.03 | 7.82 | 7.30 |
| Input age at physics cutoff, mean ms | 0.47 | 0.46 | 0.44 | 0.40 |
| Poll to first contributing present, mean ms | 23.43 | 24.00 | 26.99 | 22.57 |
| Poll to first contributing present, p95 ms | 28.97 | 27.00 | 30.42 | 25.54 |

The [input trace](Frame%20time%20analysis.md#matching-input-to-presentation)
matched every measured step to a fresh virtual gamepad poll and an
accepted Vulkan present. These times exclude physical device latency and
scanout. Starts differed even with the same camera code, so one ride
cannot establish a fixed latency improvement. The pose and fixed clock
checks passed. Test camera clearance in tight terrain separately.

## Steam Deck Snow Jam

On a Steam Deck OLED running v0.3.5 in Gaming Mode, the owner rode Snow Jam
through the usual Steam shortcut. Gamescope reported 1280 × 800, a 90 Hz
display and a 90 FPS limit. The saved game settings requested 90 Hz physics,
Maximum terrain, 16× anisotropy, AA off and FIFO presentation. We used the
[Gamescope per-app frame intervals](https://github.com/ValveSoftware/gamescope/blob/master/protocol/gamescope-control.xml),
the game's DRM graphics engine counter, thread scheduler counters and APU
telemetry. The Steam launch had no internal tracing.

| Gaming Mode sample | FPS | Intervals over one refresh | Game GPU busy | Busiest thread, % of one logical CPU | APU power | Temperature |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Opening, 6 s | 55.8 | 205 of 335 | 36% | 41% | 5.1 W | 54 °C |
| Later, 50 s | 90.0 | 0 of 4,500 | 39% | 37% | 5.1 W | 56 °C |
| Later dip, 6 s | 69.7 | 123 of 418 | 45% | 36% | 5.4 W | 57 °C |

At the opening, 204 intervals lasted 22.2 ms and one lasted 33.3 ms.
Linux attributed no disk reads to the game in that sample. The busiest thread
spent about 1% of the interval ready and waiting for CPU time. During the
later dip, the two busiest threads were both runnable in about 6% of
paired samples. In 27%, the main thread waited on DRM synchronization
while the other waited on a futex. The 15 W power ceiling stayed well
above measured demand. This points to work running in sequence and
missing refresh deadlines. These counters cannot identify the individual
Vulkan calls or distinguish presentation waits from draw waits.

The separate Desktop Mode run used internal timing. The saved Gamescope
display name differed from KDE's display. [Display selection](../../../src/platform/common/video_capabilities.c)
requires a matching name. The desktop trace showed a 1280 × 960 render
surface, 60 Hz physics and a 90 FPS cap. Over an early ten seconds the
renderer averaged 80.0 accepted presentations per second, 38 shadow draws
and 5.14 target-related batch flushes per frame. A later ten seconds
averaged 89.1, 15 and 2.61 respectively. Only one batch per frame overlapped
in both samples. Draw fence waits averaged 2.27 and 2.41 ms respectively,
so they alone cannot explain the difference.

Next, measure both sections with the internal timers in Gaming Mode.
Separate [batch flushes](../../../src/game/rendering/startup/graphics_owner.c),
game thread waits and presentation. Count repeated target requests because
`change_targets` flushes before checking whether the attachments already
match. Hold the camera, physics and display
settings fixed. Check the Steam limiter independently before attributing
the difference to Gamescope or changing synchronization.

## Local Gamescope comparison

The Linux host ran Snow Jam with Zoe in Single Event using the same optimized
Debug executable and Remix in each pass. Headless Sway and Gamescope 3.17.1
reported a 90 Hz output at 1280 × 800. Each run used FIFO, a 90 FPS game
limit, 90 Hz physics, Maximum terrain, 16× anisotropy and no AA. The controller
stayed neutral during racing. Opponent positions and music varied.

The table covers the first 30 seconds from the live race marker.
[Presentation time](../../../src/runtime/vulkan/present.c) measures
`vkQueuePresentKHR` alone. The interval is between accepted calls.
GPU activity comes from the game's DRM client.

| Headless display | Gamescope Vulkan layer | Gamescope limiter | Mean presentation time | Longest interval | GPU busy |
| --- | --- | --- | ---: | ---: | ---: |
| Sway, Xwayland | Off | — | 0.014 ms | 11.152 ms | 9.6% |
| Gamescope | On | 90 FPS | 0.162 ms | 11.411 ms | 10.1% |
| Gamescope | On | Off | 0.162 ms | 11.286 ms | 9.9% |
| Gamescope, Xwayland | Off | Off | 0.014 ms | 11.175 ms | 9.9% |

Each pass accepted 900 presentations in a ten-second intro sample, 270 in
the countdown and 2,700 in the first 30 seconds of racing. All four reached
course segment 49 at 30 seconds. The game recorded zero missed deadlines in
these intervals. The Vulkan layer added about 0.15 ms per call. With the
layer active, game loop waits rose to 1.2–1.4 ms per frame and frame clock
waits fell from 7.9 to 6.2–6.4 ms. Changing only the Gamescope limiter had
little effect in this sample.

The Ryzen 7 5700X and Radeon RX 9060 XT had substantial headroom. Each
configuration ran once. Headless timing covers application submissions and
excludes physical scanout and Steam integration. The Deck slowdown remains
open. A matched Gaming Mode check should trace the opening with and without
the Gamescope Vulkan layer and compare application intervals to Gamescope
delivery before changing defaults.

## Shadow submission and input scheduling

The [renderer](../../../src/game/rendering/startup/graphics_owner.c) keeps
up to eight consecutive rider shadows in one
[Vulkan submission](../../../src/runtime/vulkan/runtime_draw.c). Each
single-sample target gets a separate render pass and clear. The group
retains its surfaces and draw data through fence completion. Sampling,
depth, visibility queries and frame capture use the existing draw path.
The [offscreen test](../../../tests/native/fixtures/renderer-version-fixture.inc)
compares all pixels of three grouped targets with separate submissions,
then checks reuse, duplicate rejection and failure partway through the group.

The [frame clock](../../../src/platform/common/frame_clock.c) can wake
the SDL thread for a queued controller capture. It runs the normal
[input dispatch](../../../src/game/input/main_input_session.c) and resumes
the same absolute deadline. Capture time runs from enqueue through return
to the requesting thread. It excludes device polling before the request and
the delay until the next visible frame.

The same Linux host as above ran before and after builds with frame
profiling, a private controller and separate portable data directories.
Both used Zoe, Remix, Maximum terrain, 90 Hz physics and 1280 × 800
headless Gamescope output. Each sample covers the first 30 seconds of live
Snow Jam racing with neutral controls. The 90 FPS pair used FIFO, the
Gamescope Vulkan layer and no AA. The 240 FPS pair ran in reverse order
with immediate presentation, the layer disabled and 2× SSAA at 1920 × 1200
(3840 × 2400 before resolve).

| Limit and build | FPS | Interval p95 | Draw batches per frame | Draw fence wait per frame | Capture p95 | Captures over 1 ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 90 before | 90.0 | 11.13 ms | 6.06 | 0.599 ms | 5.206 ms | 900 |
| 90 after | 90.0 | 11.13 ms | 4.00 | 0.507 ms | 0.210 ms | 0 |
| 240 before | 224.6 | 5.70 ms | 5.21 | 1.764 ms | 0.756 ms | 40 |
| 240 after | 225.2 | 5.20 ms | 4.00 | 1.877 ms | 0.895 ms | 62 |

Each 90 FPS run completed 2,700 presentations and 1,800 captures without
a missed frame deadline or input error. Time from enqueue to claim at p95
fell from 5.17 to 0.18 ms. All 900 slow captures in the baseline crossed
a presentation before the SDL thread claimed them. Mean renderer time
outside presentation fell from 1.76 to 1.52 ms. Fence waits overlap GPU work.

Rider paths and visible shadows varied. At 90 FPS, frames with six shadow
clears needed nine draw batches before and four after. In the three seconds
before racing, both runs had 181 intervals with six clears and 89 with one.
Mean renderer time outside presentation in this countdown fell from 2.01
to 1.67 ms. Each racing frame in the updated runs used one shadow submission.
The updated runs recorded no redundant default target binds.

With SSAA the countdown rose from 207.0 to 218.3 FPS. Racing gained
0.6 FPS in this pair, too little to establish a repeatable improvement.
The new run reached segment 46 at 30 seconds and the baseline reached 49.
Shadow clears per frame rose from 2.21 to 3.25. The game spent just 0.35 ms
per frame waiting for its clock in the new run. Mean capture time fell from
0.286 to 0.238 ms, but p95 rose by 0.139 ms. None of the 62 slow captures
in the new run crossed a presentation before claim. Profile the remaining
waits during GPU work separately. These single runs measure application
timing on desktop Linux. Deck Gaming Mode and Windows remain unverified.

## Geometry reuse and GPU waits

The [patch builder](../../../src/game/scene/patches/geometry.c) packs
immutable model vertices directly into storage owned by the packet arena. It
checks both source spans against the strip bounds before lookup. Each decoded
tile gets a unique generation. Reuse requires both stream generations,
both vertex offsets, the count and the normal, color and reflection choices
to match. No tile pointer survives in the cache. Mutable geometry, indices,
uniforms and uncached patches still get ordinary
[packet snapshots](../../../src/game/rendering/frames/frame_packet.c).

The packet arena and [Vulkan upload buffer](../../../src/runtime/vulkan/runtime_draw.c)
use separate [caches](../../../src/runtime/render/geometry_cache.h) of
sixteen 256 KiB pages each. The packet arena adds up to 4 MiB of payload
on the host. GPU retention uses space in the existing buffer and a host
copy for comparisons. A repeated upload key admits a copy. Every upload
hit requires the same length, alignment and bytes. A byte mismatch on
the same key goes through transient storage.

A page stays pinned through the packet arena reset or exclusive GPU batch
retirement. On a miss, the cache can replace the least recently used unpinned
page and invalidate its old entries by generation. If all pages are pinned,
the renderer uses transient storage. The [offscreen checks](../../../tests/native/fixtures/renderer-version-fixture.inc)
exercise full pages, stale generations, changes outside the sampled key,
stream selection and tile replacement with live packets.

For early immediate output, the [presenter](../../../src/runtime/vulkan/present.c)
can queue the image with its GPU semaphore before waiting for the scaling
pass on the CPU. Normal [fence waits](../../../src/runtime/vulkan/device.c)
with input attached request 250 µs intervals, backing off to 2 ms after
sixteen timeouts. Drivers can return later. A timeout between intervals
lets the SDL thread handle queued captures through its regular dispatch.
The original timeout budget, real fence results, visibility publication and
cleanup rules still apply. Profiling separates draw, output, acquire and
presentation retirement waits and reports slow swapchain acquisitions.

### Linux SSAA measurements

The previous shadow and input changes form the baseline. The same Linux
host ran two pairs in opposite order with a fresh portable data directory
for each run. Both pairs used the 240 FPS configuration above, including
90 Hz physics, Maximum terrain and 2× SSAA. The intro sample runs from 31
to 21 seconds before racing. The countdown covers the last three seconds
before the live race marker. The race sample starts at that marker and
lasts 30 seconds. FPS counts accepted Vulkan presentations. Capture p95
pools the queue-to-return times from both runs of each build.

| Phase | FPS before → after | Frame interval p95 | Draw fence wait per frame | Output fence wait per frame | Capture p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Intro | 185.7 → 190.9 | 6.07 → 6.00 ms | 2.526 → 2.481 ms | 0.279 → 0.252 ms | 1.906 → 1.501 ms |
| Countdown | 214.3 → 221.7 | 5.09 → 4.90 ms | 2.240 → 2.145 ms | 0.248 → 0.215 ms | 1.161 → 1.113 ms |
| Racing | 228.35 → 229.85 | 5.25 → 5.16 ms | 1.782 → 1.790 ms | 0.119 → 0.096 ms | 0.613 → 0.756 ms |

Racing improved by 0.7% in this sample. Missed frame deadlines fell from
700 to 609 across 60 seconds. The draw fence still took about 1.8 ms per
frame. Mean capture time increased from 0.199 to 0.325 ms. The longer
requests clustered while the renderer finished the previous command bank
before presentation. In the new runs 86 of 88 requests waiting over
0.9 ms for the SDL thread started and were claimed in that phase. The
phase includes the previous draw fence and command processing. The
timestamps alone cannot assign all of this delay to that fence.

Across complete sessions including menus, the baseline reset the whole
upload cache 239 and 211 times. The new runs replaced 1,049 and 1,109 pages
with zero whole-cache resets. Bytes written into the retained upload region
fell from 1.89 GB to 0.57 GB combined. These figures exclude transient
uploads. Total memory reserved by Vulkan peaked near 354 MiB in all four runs.

Across both racing samples, the updated builder placed 11.13 GB of model strip
vertices directly into packet storage, avoiding 48.3% of the 23.03 GB of
vertex and index copies. It reused previously packed data for 54.3% of
model strip vertex bytes. These are CPU copy counts. GPU uploads and transient
writes are separate. No run fell back from its Vulkan geometry arena.

The new fence path serviced 264 captures during the two intro samples,
25 during countdown and 74 during racing. None of the updated race samples
logged a swapchain acquisition over 250 µs. The original capture timestamp
is the start of a request on the input timer. It excludes physical input
and display latency. Time spent servicing a capture inside a fence wait
is included in the CPU wait measurement.

Both pairs used neutral controls. AI positions, visible shadows and music
varied. Two runs per build can show the size of the work removed and how
the frame budget changed here. They cannot predict Deck Gaming Mode or
native Windows timings.

## Overlap and controller wake-up

[Frame preparation](../../../src/game/rendering/frames/frame.c) submits the
default clear before sorting commands and rotating CPU storage. It waits
for the clear before executing the next commands. Captured frames and
arbitrary clears retain their original ordering. The [packet owner](../../../src/game/rendering/startup/graphics_owner.c)
can append compatible draws while the earlier batch runs. Submitted packets
stay pinned. The matching fence must complete before the renderer publishes
their query results, submits the later draws or recycles storage. The
renderer keeps the existing number of frames in flight.

On Linux with sync file support, [Vulkan](../../../src/runtime/vulkan/device.c)
signals a separate binary semaphore for a draw batch. Main waits on its
[exported descriptor](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetSemaphoreFdKHR.html)
and the [capture queue](../../../src/game/input/input_owner.c) together.
A capture can wake Main immediately. Only the original fence can qualify the
submission for reuse. The bounded Vulkan waits remain available when the
driver or host lacks descriptor support.

The previous geometry and wait changes are the baseline. Two pairs in
opposite order used the same Snow Jam windows, 240 FPS limit, 2× SSAA and
90 Hz physics [described above](#linux-ssaa-measurements). The offscreen
test checked that an unfinished clear keeps the image unavailable until
the real fence returns. Input delivery and queue checks also passed.

| Phase | FPS before → after | Frame interval p95 | CPU draw wait per frame | Controller request p95 |
| --- | ---: | ---: | ---: | ---: |
| Intro | 192.05 → 202.75 | 5.95 → 5.76 ms | 2.46 → 2.18 ms | 1.465 → 0.369 ms |
| Countdown | 225.50 → 236.83 | 4.81 → 4.58 ms | 2.10 → 1.83 ms | 1.105 → 0.265 ms |
| Racing | 227.95 → 231.68 | 5.20 → 5.01 ms | 1.80 → 1.64 ms | 0.703 → 0.249 ms |

In the baseline races, 96 of 97 requests that waited over 0.9 ms for Main
started and were claimed during the prior command bank phase. In those
frames Main spent about 1.36 ms off CPU closing the previous batch.
The controller wake-up serviced 1,589 requests during draw waits in the
updated races. Across all three windows, requests taking over 1 ms fell
from 262 to zero out of 5,160 per build. These times start at enqueue and
end when the requester returns. Physical controller and display latency
remain unmeasured.

During racing the renderer prepared 73 later packets per frame before
retiring the earlier batch. It submitted one asynchronous clear and four
draw batches per frame. The previous batch now often retires in the call
to present. Comparing just the prior command bank phase would overstate
the savings. The earlier draw still took 0.70 ms per frame to close.

### Where the time goes

The 240 FPS budget is 4.17 ms. The updated builds missed 456 of their 499
race deadlines in the first seven seconds. Visible work and scheduled
waiting changed substantially along the course.

| Updated race window | FPS | Packets and shadow passes per frame | GPU draw + output | Frame clock wait | Game graphics engine use |
| --- | ---: | ---: | ---: | ---: | ---: |
| First 7 s | 207.4 | 761 and 5.4 | 2.75 + 0.25 ms | <0.01 ms | 67.7% |
| Next 23 s | 239.1 | 544 and 2.4 | 2.08 + 0.26 ms | 0.59 ms | 61.8% |

The heavy section averaged 4.82 ms per frame. GPU timestamps covered about
3.01 ms of that. That build used one draw command buffer and waited
for it before recording the next batch. CPU preparation, submission and thread
handoffs leave gaps between bursts of GPU work. The 2.01 ms CPU draw wait
in this section overlaps GPU execution. Adding it to the GPU time would
count the same work twice. In the intro there was also essentially no
clock wait, and retiring the previous batch occupied 1.65 ms per frame.

Across the race the process averaged 0.53 logical CPUs. The two busiest
threads each used 22–27% of a core and spent under 0.04% of elapsed time
runnable but waiting to be scheduled. Later, the frame limit itself
leaves capacity unused. Graphics use comes from the game's DRM
client. GPU times use the one-second timestamp totals within each window.

## Independent recording and shadow submission

The [frame packet owner](../../../src/game/rendering/startup/graphics_owner.c)
can send completed groups of shadow draws with the scene that follows.
[Vulkan](../../../src/runtime/vulkan/runtime_draw.c) records separate
render passes in order. A barrier makes the shadow writes visible before
the first scene draw that samples them. Scene query indices skip the
shadow prefix. The [surface owner](../../../src/runtime/vulkan/surface.c)
retains all targets through the fence and releases them on close.
Capture, oversized groups and isolated shadows keep their separate paths.

When an earlier batch is in flight, Main can record late draws for the
same target in a [secondary command buffer](https://docs.vulkan.org/refpages/latest/refpages/source/vkCmdExecuteCommands.html).
It appends geometry and uniforms to unused coherent storage and keeps
descriptors and the framebuffer alive. The primary command buffer still
waits for the prior fence, reads visibility results, checks image layouts
and issues barriers before executing that recording. Query-bearing late
draws, multisampled targets and insufficient storage keep the ordered
path. Queue access stays on Main. No extra frame is queued.

### Windows profiler overhead

With frame tracing enabled, the [Windows trace writer](../../../src/platform/common/frame_profile.h)
used a 1,024-byte buffer. Snow Jam graphics records took 1,062–1,093 bytes,
so each frame fell back to a synchronous write on the calling thread.
A 2,048-byte buffer keeps these records on the background writer. Larger
records still have a full-length fallback.

Replaying the same 1,087-byte record in two trials per size produced
byte-identical output. Mean caller time fell from 2.67–2.72 ms to under
0.005 ms. In two Windows Snow Jam runs the time from the graphics counter
stamp to the end of the draw averaged 2.76 ms before and 0.015 ms after.
The runs used different frame limits and presentation modes. The isolated
writer test measures the logging change directly.

### Missing HUD on Windows

Starting a primary command buffer used to [reset the shared pool](https://docs.vulkan.org/refpages/latest/refpages/source/vkResetCommandPool.html).
This erased the secondary recording before the primary executed it.
In a Windows Snow Jam capture with a 180 FPS cap and SSAA 2×, the race timer
was missing on all 176 frames with a separately recorded batch and
visible on all 375 frames without one. Both regular and extra frames
were affected. The [device](../../../src/runtime/vulkan/device.c) now
[resets only the primary command buffer](https://docs.vulkan.org/refpages/latest/refpages/source/vkResetCommandBuffer.html)
on begin and discard. The secondary recording survives until execution.

The [offscreen check](../../../tests/native/fixtures/renderer-version-fixture.inc)
groups three shadow targets with a scene, checks one submission and the
visibility count, then reuses a shadow in later draws. The early draw
covers the left half and only the late draw supplies the expected green
pixels on the right. The pixel check failed before the change and passed
after it, including reuse. Snow Jam ran after the fix. A consecutive-frame HUD check remains open.

The [input owner](../../../src/game/input/main_input_session.c) also
checks for pending captures after every 128 draws prepared and at the
end of batches of at least 64 draws. During the intro Main previously
had to prepare hundreds of draws before checking the queue at a fence.
This uses the existing controller request and leaves the sampling clock
and gameplay updates unchanged.

The same [Snow Jam windows](#linux-ssaa-measurements) used 90 Hz physics,
2× SSAA and a 240 FPS limit on Linux. The baseline includes controller
wake-up during fence waits. Two runs per build used fresh portable data.

| Phase | FPS before → after | Frame interval p95 | CPU draw wait per frame | Controller request p95 |
| --- | ---: | ---: | ---: | ---: |
| Intro | 203.25 → 213.30 | 5.81 → 5.62 ms | 2.18 → 2.01 ms | 0.391 → 0.182 ms |
| Countdown | 236.50 → 238.67 | 4.57 → 4.34 ms | 1.83 → 1.80 ms | 0.292 → 0.078 ms |
| Racing | 230.43 → 234.33 | 5.00 → 4.85 ms | 1.71 → 1.59 ms | 0.261 → 0.101 ms |

Two additional runs with the rendering changes alone had higher intro
and countdown capture p95 at 0.414 and 0.339 ms. The final runs include
the input checks during preparation. All 5,160 requests in the final
windows returned in under 0.5 ms. This measures queue to return,
excluding the physical controller and display.

Racing used three draw submissions and one clear per frame, down from
four draws and one clear. Output still took a separate submission.
Main recorded a secondary buffer on 83% of frames. In 91% of those cases
the earlier fence was still pending when recording finished. These are
same-frame operations. Main still submits in order.

Race deadline misses fell from 573 to 340 across the two 30-second samples.
The first seven seconds accounted for 326 remaining misses. That section
rose from 209.36 to 216.64 FPS with about 755 packets and 5.4 shadow
passes per frame in both builds. Grouping frames by shadow count and
draw packet ranges of 25 and weighting by the smaller count per group
gave similar graphics completion intervals of 4.78 and 4.61 ms.
The last 23 seconds averaged 239.72 FPS. AI visibility varied more here,
with 3.95 versus 2.25 shadow passes per frame. The overall FPS difference
includes that variation.

During the heavy start, GPU timestamps covered 2.92 ms of each 4.62 ms
frame and the frame clock waited just 0.005 ms. The game's graphics
engine use was 68%. The 1.88 ms CPU draw wait overlaps GPU time.
Preparation of the first draw batch, handoffs and dependent submissions
still leave gaps. During the later section, the limiter waited 0.77 ms
per frame. Across racing the game used 0.51 logical CPUs. The busiest
threads spent under 0.03% of elapsed time runnable and waiting for CPU.
These measurements cover headless Linux Gamescope only.

## Compressed textures and draw preparation

The [graphics changes](../host/Xbox%20dependencies%20and%20performance.md#5-prepare-draws-and-sample-compressed-images)
keep supported texture blocks intact and reduce repeated work within a
draw batch. Two runs per build used the same [Snow Jam windows](#linux-ssaa-measurements)
in headless Linux Gamescope. Both builds included text batching. They used
the same replacement art, Maximum terrain, 16× anisotropy, 90 Hz race physics,
240 FPS limit and 2× SSAA at 1920 × 1200, rendering 3840 × 2400 for 1280 × 800
output. The baseline ran first and last. The X server disconnected 32.24 s
into the last baseline race, after the 30 s sample. Both updated runs and
the first baseline closed normally.

| Phase | FPS before → after | Frame interval p95 | Missed deadlines across both runs | Controller request p95 |
| --- | ---: | ---: | ---: | ---: |
| Intro | 213.65 → 217.40 | 5.71 → 5.58 ms | 527 → 452 | 0.182 → 0.179 ms |
| Countdown | 238.50 → 238.33 | 4.38 → 4.34 ms | 11 → 10 | 0.141 → 0.119 ms |
| Racing | 234.25 → 235.43 | 4.83 → 4.74 ms | 345 → 274 | 0.138 → 0.118 ms |

The first seven seconds of racing improved from 217.36 to 221.14 FPS
and accounted for 263 of the 274 remaining missed deadlines. The next
23 seconds averaged 239.78 FPS. AI rosters and routes varied. Grouping by
shadow passes and ranges of 25 batch packets, weighted by the smaller
frame count in each group, gave 2,775 comparable start frames per build.
Main's CPU time in batch draws fell from 0.679 to 0.658 ms per frame.
The same comparison for 4,164 intro frames gave 0.714 to 0.695 ms.
This includes work across all draw batches in a frame. The measurements
cannot isolate terrain preparation or attribute gains to individual changes.

During the start, GPU draw time averaged 2.61 ms, down from 2.68 ms,
and GPU output took 0.25 ms. The game's graphics engine utilization was
68% and the game used about 0.58 logical CPUs. The 1.83 ms CPU draw wait
overlaps GPU work. The limiter waited just 0.003 ms per frame. Dependencies
between preparation, submission and presentation still matter for the
4.17 ms budget. All 5,160 updated controller captures returned within
0.47 ms. The measurement ends at software return and excludes device
polling and display latency.

Each updated run used native sampling for 237 compressed textures without
fallback. Those uploads averaged 4.81 MiB versus 28.91 MiB expanded.
Peak Vulkan reservations in the clean exits fell from 354.02 to 346.91 MiB.
The [offscreen comparison](../../../tests/native/fixtures/renderer-version-fixture.inc)
sampled BC1, BC2 and BC3 against software expansion through 1 × 1 mips
and a level update. Maximum RGB differences were 1, 2 and 2 on an 8-bit
scale. BC1 and BC2 alpha matched exactly. Both BC3 palettes preserved
endpoints and binary alpha, with up to two units of interpolation difference.
Title screenshots matched byte for byte. Race and briefing captures showed
no obvious texture or text regressions, but the changing scenes preclude
a pixel comparison.

## Overlap before rider shadows

[Source](../../../src/game/rendering/startup/graphics_owner.c) keeps up to
eight level surfaces from successful rider shadow passes. Binding a known
surface temporarily saves the default color and depth leases. Returning to
the defaults queues the real shadow clear and meshes in order. Neither
switch needs to send a target request to the graphics thread. The
[graphics thread](../../../src/runtime/vulkan/surface.c) keeps its own
surface references through completion of the joined shadow and scene batch.
Eviction and teardown release the cached leases. Fresh targets and
unrecognized draw sequences keep the ordinary target path.

When draws precede a cached shadow pass, Source can now submit those
draws and continue preparing the shadow and scene packets. It keeps the
packet storage and query owners until the fence retires. A query read or
reuse, another image operation requiring retirement, or the next draw
submission finishes that batch first. Capture and resize restrictions
still apply. The change preserves submission order and adds no queued frames.

### Linux Snow Jam comparison

Two updated runs on the same machine used the [preceding comparison's](#compressed-textures-and-draw-preparation)
two clean updated runs as the baseline. Both binaries were optimized Debug.
All four used the same portable settings, replacement art, 90 Hz race
physics, 240 FPS limit and 2× SSAA in headless Gamescope. The following
measurements include all accepted presentations within the timed windows.

| Phase | FPS before → after | Frame interval p95 | Missed deadlines across both runs | Controller request p95 |
| --- | ---: | ---: | ---: | ---: |
| Intro | 217.40 → 229.60 | 5.58 → 5.18 ms | 452 → 210 | 0.179 → 0.161 ms |
| Countdown | 238.33 → 238.67 | 4.34 → 4.20 ms | 10 → 8 | 0.119 → 0.141 ms |
| Racing | 235.43 → 239.80 | 4.74 → 4.20 ms | 274 → 12 | 0.118 → 0.141 ms |

The first seven seconds rose from 221.14 to 239.43 FPS, with 263 missed
deadlines before and eight after. At the start, Source used to make
10.87 target requests per frame, taking 0.160 ms. It made none during
the updated start samples. On average, it handed off 18 draws, prepared
664 more packets in 0.370 ms and took 0.104 ms to close the earlier batch.
The graphics thread's draw fence wait fell from 1.83 to 1.29 ms per frame.
The frame limiter now waited 0.53 ms, up from 0.003 ms. The game used
about 0.60 logical CPUs and 69% of the graphics engine during that start.

The AI roster and route varied. Grouping start frames by shadow count
and ranges of 25 batch packets gave 2,772 comparable frames per build,
weighted by the smaller count per group. Source time inside draw, close
and target calls fell from 2.70 to 2.04 ms per frame. The graphics
thread's CPU time in those calls was similar at 0.687 and 0.683 ms.
The first five seconds of this window averaged 537 model strip draws
and 156 base terrain draws per frame. The next five, which included the
briefing screen, averaged 398 and 117. Frames with and without shadow
passes exceeded the 4.17 ms budget in the first half.

Race controller request p99 fell from 0.211 to 0.177 ms. The slowest of
5,160 updated software requests was 0.574 ms. These timings exclude the
physical controller and display. At 21.7 seconds in one race, the game
[deferred an extra frame](../../../src/game/player/manager/draw.c) with
empty camera history. Physics waits preceded presentation gaps of 10.7
and 16.6 ms. The second race also logged an empty camera history and
its largest gap was 7.0 ms. The trigger for losing history needs investigation.

Both updated runs closed normally with the same peak Vulkan reservation
as the baseline. The [offscreen check](../../../tests/native/fixtures/renderer-version-fixture.inc)
verified retained shadow targets through a separate late draw, including
visibility, sampled colors and release counts. Title screenshots matched
byte for byte. Live briefing and race captures were inspected visually.
Moving scenes were different across runs.

## Terrain and model strip counts

The [grid path](Terrain%20rendering.md#production-path) generates the
snow surface. Subtract `projected_draws` from `grid_draws` to count its
base draws. The separate `patch_draws` counter measures [model strips](../../../src/game/scene/spatial/patch.c)
used by scenery, crowds, sky and other objects. It includes shadow strips
and any depth prepasses. Counting them as terrain overstated the ground
workload. Draw counts alone cannot assign GPU time to a category.

With frame profiling enabled, the renderer counts terrain rejected after
spatial group admission, rechecks the boxes of patches accepted through
fully visible groups and detects repeated cache entries within each grid
submission. Across two Snow Jam runs and one Metro City run, 4,854,992
selected patches matched the base draws frame by frame. No grid entry
repeated within a submission and no accepted box failed the frustum check.
A bounding box can still include invisible triangles. Detail, distance,
occlusion and projection rules are unchanged.

[Model decoding](../../../src/game/scene/patches/group_asset.c) keeps the
authored indices and prepares a second strip only when its lowest index
is positive. The [vertex builder](../../../src/game/scene/patches/geometry.c)
checks the original upper bound, advances both stream offsets by that
minimum and packs just the referenced interval. The cache keys include
both adjusted offsets. The [renderer check](../../../tests/native/fixtures/renderer-version-fixture.inc)
compares the bytes of every indexed vertex against the full source range
with different lighting, reflection and secondary stream choices.

### Linux SSAA course comparison

The same optimized Debug settings and hardware as the [shadow comparison](#linux-snow-jam-comparison)
were used at 3840 × 2400 and a 240 FPS cap. Snow Jam used two runs per build
and Metro City one per build. The moving shot covers seconds one through
six after the first intro marker. Each race sample starts at the first
active riding marker and lasts 30 seconds.

| Course and phase | FPS before → after | Frame interval p95 | Controller request p95 | Model vertex bytes trimmed |
| --- | ---: | ---: | ---: | ---: |
| Snow Jam moving shot | 218.0 → 221.6 | 5.33 → 5.22 ms | 0.179 → 0.254 ms | 22.7% |
| Snow Jam race | 239.80 → 239.87 | 4.20 → 4.20 ms | 0.141 → 0.128 ms | 39.2% |
| Metro City moving shot | 231.4 → 235.8 | 4.77 → 4.67 ms | 0.252 → 0.228 ms | 24.0% |
| Metro City race | 239.80 → 239.77 | 4.18 → 4.17 ms | 0.064 → 0.132 ms | 40.1% |

The updated moving shots averaged 159 base draws, 14 projections and
548 model draws on Snow Jam, versus 198, 15 and 447 on Metro City.
Both included 18 model shadow draws and zero depth prepasses per frame.
Reuse of packed model vertices by byte rose from 70.5% to 96.8% on
Snow Jam and from 58.3% to over 99.9% on Metro City. The trimmed column
measures unused leading vertices against the same strips before trimming.
Those bytes include cache hits. Actual transfer savings differ.

The race samples used neutral steering. Metro City reached a tree at 5%
in both runs. AI, music, clock alignment and route varied. Requests measure
software controller service only. The slowest updated request in the table
took 0.653 ms. Peak Vulkan reservation stayed at 347 MiB. One Snow Jam
run had a 10.45 ms gap alongside an empty camera history.

A separate 62-second Metro City ride used crouching, steering and four
Reset Path presses. It reached 16.4% progress and averaged 239.47 FPS.
Frame interval p95 was 4.17 ms and controller request p95 was 0.146 ms.
All 1,699,855 terrain selections during active riding matched, again
without repeated entries or rejected boxes. The longest gap was 16.82 ms
around 42.2 seconds, after a Reset Path press at 41.82 seconds and a
camera deferral with no history. The cause of the history loss remains
open. This sample does not cover the rest of the course.

## Uncapped gameplay

For a throughput test, select 240 FPS, turn VSync off and launch with
`SSX3_UNCAPPED=1`. The [host](../../../src/platform/common/frame_present.c)
uses its uncapped clock. The menu and saved value still show 240.
Other rates keep their existing limits. The [gameplay clock](../../../src/game/services/process/fixed_clock.c)
takes the elapsed time for each new presentation sample. The source
sample still stops before the next incomplete physics step. Extra frames
wait for physics debt, camera history and pose data. Physics stays at 60
or 90 Hz. Menu updates, display refresh and any compositor limit are separate.

### What the limiter cost

One Linux executable ran in headless Gamescope at 1280 × 800 with immediate
presentation, 90 Hz race physics, Maximum terrain, 16× anisotropy and 1920 × 1200
with 2× SSAA. The table uses a five-second moving intro sample beginning
one second after entry and the first 30 seconds of racing. Each row is
one run. GPU busy is the game's DRM graphics engine time. Clocks come
from the device. Input measures software capture requests.

| Course and application limit | Moving intro FPS | Race FPS | Race interval p95 | Race GPU busy | Race GPU MHz | Race input p95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Snow Jam, 240 | 226.2 | 239.9 | 4.17 ms | 62.6% | 1,949 | 0.084 ms |
| Snow Jam, uncapped | 223.8 | 358.0 | 3.35 ms | 71.6% | 3,141 | 0.207 ms |
| Metro City, uncapped | 234.2 | 313.4 | 3.85 ms | 74.6% | 3,304 | 0.177 ms |

On Snow Jam the race clock waited 0.981 ms per frame at 240 and under
0.001 ms uncapped. The moving intro already spent only 0.072 ms waiting
at 240. GPU clocks changed with load. These are accepted presentations.
Physical scanout and button-to-display latency remain unmeasured.

When frame tracing is enabled, `NATIVE_CAMERA_CLEAR` reports the reason
a populated camera history was discarded. A player reset preceded the
longest gap in each Snow Jam race. In the uncapped run, rider 4 moved
331 units across that break while the local rider and camera moved about
52 each. On Metro City a deliberate path reset cleared the controller
and moved the camera 816 units. A later player reset coincided with rider 3
moving 876 units and the camera moving 32. See [opponent recovery](../behavior/Course%20entry%20and%20rider%20timing.md#opponent-recovery)
for how the renderer handles single-view chase targets and intentional cuts.

## Snow Jam opening sequence

The 1920 × 1080 comparison uses the same Linux machine with a 1920 × 1080
headless output, 90 Hz race physics, uncapped presentation and Maximum terrain.
2× SSAA shades a 3840 × 2160 image. The intervals are relative to the first
intro marker. The first second includes entry. The camera moves for about
seven seconds, followed by the briefing and the countdown.

| Seconds | Shot | SSAA FPS | AA off FPS | Model strips | Base terrain |
| --- | --- | ---: | ---: | ---: | ---: |
| 1–3 | Camera low at the gates | 205.5 | 381.5 | 640 | 186 |
| 3–6 | Camera crosses the lineup | 237.7 | 421.3 | 506 | 147 |
| 7–11 | Briefing | 262.5 | 444.8 | 414 | 122 |
| 12–14 | Countdown | 323.0 | 527.5 | 203 | 55 |

Draw counts are SSAA means per frame. Each column uses one run.
The moving shot from seconds 1–6 averaged 224.8 FPS with SSAA and 405.4
with AA off. The corresponding controller request p95 was 0.215 and
0.154 ms. The game used 69% and 38% of the graphics engine respectively.
GPU draw time fell from 2.69 to 0.72 ms, output from 0.175 to 0.071 ms
and CPU time waiting for draw fences from 1.69 to 0.10 ms per frame.
Waits overlap GPU work. Graphics thread CPU time servicing batches was
almost unchanged at 0.75 and 0.76 ms. In the low camera shot the earlier
fence was still pending after recording late draws in nearly every case
with SSAA, against about 2% with AA off. GPU clocks and the rider roster
vary between runs. The remaining time includes scene preparation, command
recording and thread handoffs. Turning off SSAA leaves more GPU idle time.

A separate [draw profile](../../../src/runtime/vulkan/runtime_draw.c)
uses `SSX3_PROFILE_FRAMES=1` and `SSX3_PROFILE_DRAW_GROUPS=1`. It samples
every thirteenth batch with at least 64 draws. For each consecutive run
of the same vertex layout and fragment program, `NATIVE_GPU_GROUP`
records elapsed GPU ticks up to the bottom of the pipeline, draw count,
submission and program identifiers. The [device](../../../src/runtime/vulkan/device.c)
reserves 256 extra timestamp slots on the draw stream. The first marks
the start, leaving room for 255 groups. Reject incomplete samples when
the final group's first index plus count falls short of the batch total.
The game reads the results after the original fence. The measurements
include intervening pass work and can perturb pipeline overlap. Use
ordinary frame traces for throughput.

At seconds 1–3, 36 SSAA and 59 native samples covered complete batches
of over 300 draws each. The GPU ran near 2.42 GHz in both profiles.
Model strips occupied 72% of the timed SSAA spans. The table gives
mean GPU time per sampled batch. It excludes separate command buffers,
clears and presentation.

| Draw group | SSAA | AA off | SSAA share |
| --- | ---: | ---: | ---: |
| Regular model surfaces | 0.923 ms | 0.304 ms | 45.5% |
| Special model material, 12 draws | 0.388 ms | 0.103 ms | 19.1% |
| Base terrain, about 186 draws | 0.182 ms | 0.062 ms | 9.0% |
| Terrain projections, about 14 draws | 0.155 ms | 0.048 ms | 7.6% |
| Blended detail material | 0.143 ms | 0.037 ms | 7.1% |
| All timed groups | 2.029 ms | 0.672 ms | 100% |

The [model producer](../../../src/game/scene/patches/producer.c) selects
the [special fragment shader](../../../src/runtime/shaders/vulkan/patch_special.frag)
for descriptors with flag 8. These twelve late draws took more GPU time
than the base terrain and its projections combined. Their time increased
3.77× for four times the pixels. The [scenery trace](#snow-jam-gate-lighting-and-scenery-clipping)
identifies these draws and their coverage.

An experiment that submitted the first 128 scene draws separately passed
the small offscreen check but triggered a GPU memory fault during course
entry. The change was withdrawn. The renderer retains the previous
submission order. Review command and descriptor lifetimes for large
secondary batches before trying that split again.

## Snow Jam gate lighting and scenery clipping

The twelve late strips are the light beams over the starting gates.
Five models supply twelve placements sharing one 64 × 64 texture.
Each strip uses 48 indices for two nested octagonal shells with 32
nondegenerate triangles. Vertex alpha fades from about 0.50 to zero.
Both faces contribute. The beams add source color scaled by alpha,
test against the existing depth and leave depth unchanged. Ten strips
also test alpha.

The [producer](../../../src/game/scene/patches/producer.c) orders solid
surfaces by a shifted view depth and reverses that distance key for
blended surfaces. [Chaining](../../../src/game/scene/patches/chain.c)
only combines adjacent records that match state and transform.
In one gate frame, 18 sky strips preceded terrain, projections and riders.
Scenery included 239 solid strips, 369 alpha-tested surface strips and
17 blended detail strips. The twelve light strips followed them, ahead
of the remaining effects. Across seven samples from seconds 1–3, scenery
sort keys were in order. Moving the beams ahead of depth writers or
dropping their back faces would change the image.

For those samples the projected beams covered an estimated 49% of
the target. At least two layers overlapped on 41%. Counting repeated
layers gave 1.68 times the target area. Vulkan reported passing samples
equivalent to 0.80 full frames for lights and 3.40 for all scenery including
the lights. Beams 1 and 8 in submission order accounted for 58% of
the projected light layers and 64% of passing light samples. One beam passed
no samples in six frames and then contributed nearly 7% of a frame.
A zero in a previous frame is unsafe as a visibility test.

The area estimate uses indexed triangles, clip transforms, viewport
rounding and scissor on a 480 × 270 grid. The passing counts use precise
Vulkan occlusion queries at 3840 × 2160. Neither measures fragment shader
invocations or unique visible pixels after blending. To record both, set
`SSX3_PROFILE_SCENERY=1` with `SSX3_PROFILE_FRAMES=1` and `SSX3_PROFILE_TIMESERIES=1`.
Every 61st cycle emits source and completed draw records for captured
model bindings plus indexed vertices for special strips up to 1024
indices. Check query availability before interpreting counts.

[Scenery clipping](../../../src/game/scene/patches/geometry.c) stores
local bounds alongside the cached vertices. The [draw path](../../../src/game/scene/patches/draw.c)
uses the current transform and expanded scissor to skip whole strips
behind the eye or outside the view. It keeps uncertain intersections,
uncached geometry, captures and offscreen passes. Profiling submits
predicted rejects on sampled frames to verify the decision. Over 64
samples from the first 15 seconds, all 499 flagged strips out of 26,366
returned zero passing samples. During seconds 1–3 the test removed
43 sky strips and 22 other strips across seven frames. All twelve lights
remained in each gate frame.

### Uncapped comparison

Linux headless Gamescope ran the optimized Debug build at 1920 × 1080
with 2× SSAA, Maximum terrain, 90 Hz physics and frame timing enabled.
Both builds contained the same inactive scenery probes. The two openings
per build ran in opposite orders. Each build continued into one 30-second
race sample. FPS counts accepted Vulkan presentations.

| Interval | Before FPS | Clipped FPS | Before scenery draws | Clipped scenery draws |
| --- | ---: | ---: | ---: | ---: |
| Gates, seconds 1–3 | 237.25 | 237.25 | 640.4 | 631.3 |
| Lineup, seconds 3–6 | 264.2 | 266.3 | 506.3 | 499.1 |
| Moving camera, seconds 1–6 | 253.4 | 254.7 | — | — |
| Racing, first 30 seconds | 380.8 | 380.6 | — | — |

The moving shot gained 2.6 FPS in one pair and tied in the other.
The reduction in submissions is repeatable. The timing difference is
too small to establish a speedup. The graphics engine was about 64%
active during the moving shot and 70% during racing in both builds.
Moving GPU draw time averaged 2.206 and 2.195 ms. Controller request
p95 ranged from 0.154 to 0.181 ms before and 0.150 to 0.159 ms after.
Race p95 was 0.181 ms in both builds. The earlier 224.8 FPS sample had
a mean GPU clock of 1.92 GHz. These four trials averaged about 2.41 GHz,
so comparing to the earlier result would overstate the effect of clipping.

## Snow Jam at 1080p with SSAA

Classic Single Event ran under headless Gamescope on Linux with the
optimized Debug build, frame profiling, 90 Hz physics and a 240 FPS limit.
Each sample covers 60 seconds starting half a second into racing.
SSAA draws at 3840×2160 and resolves four samples per 1920×1080 pixel.
The table counts accepted Vulkan presentations. GPU activity comes from
the game's DRM client. GPU times are averages per frame.

| Build and setting | FPS | 95th percentile interval | GPU active | GPU draw | GPU output |
| --- | ---: | ---: | ---: | ---: | ---: |
| Before, AA off | 239.6 | 4.17 ms | 26% | 0.73 ms | 0.092 ms |
| Before, SSAA | 229.1 | 5.21 ms | 60% | 2.12 ms | 0.230 ms |
| Draw changes, SSAA | 228.2 | 5.25 ms | 59% | 2.07 ms | 0.232 ms |
| Draw and output changes, SSAA | 231.5 | 5.11 ms | 58% | 2.03 ms | 0.192 ms |

The three SSAA routes averaged 537, 609 and 559 draw packets per frame.
Main CPU time per packet fell from 1,046 ns to 962 and 982 ns. Rider paths
and opponents varied, so the small FPS difference needs repeated matched
measurements. In the final sample four of 13,888 intervals exceeded 6.94 ms.
The process averaged 0.50 logical CPU cores, 244 MiB resident memory and
256 MiB resident VRAM. Draw fence waits averaged 1.69 ms and overlapped GPU
work. Compare waits and scene load on Deck before changing submission order.

The [draw path](../../../src/runtime/vulkan/runtime_draw.c) carries the
validated texture mask through recording, checks the last live pipeline
by full key and builds sampler and layout descriptions on misses. SSE2
checks eight indices at a time with a scalar tail. The Linux geometry
cache avoided 19.7 GB of upload writes across the final session including
menus. Offscreen checks covered changed geometry, out-of-range indices,
overlapping batches and readback at 5120×2880 and 7680×4320.

The [output shader](../../../src/runtime/shaders/vulkan/present.frag)
addresses each matching 2×2 block directly. Its integer rounding matched
the previous ties-to-even rule for every possible resolve and filter sum.
Each [presenter](../../../src/runtime/vulkan/present_draw.c) uploads a
gamma table on first use or change. Check brightness changes and resize
separately.

## Air motion and Vulkan pacing

The debug launcher keeps MangoHud and disables its external limiter for
the process. The game still paces output. At 144 FPS each frame has 6.94 ms.
Before the input drain and early GPU submission, two 60 Hz races averaged
137.6 and 118.4 Vulkan presentations per second over 177 and 156 full racing
seconds. Median intervals were 7.05 and 8.41 ms. The two courses and scene
loads may differ. The old trace lacks per-frame supersampling dimensions.

Vulkan timestamps covered about 1.76 and 2.35 ms per accepted frame across
drawing and output. Main spent about 2.13 and 2.73 ms in command fence waits
over the corresponding sampling intervals. GPU execution overlaps those
waits. The drawing path submitted about 6.4 and 6.8 command buffers per
accepted frame. Shared command storage, visibility results and image loans
constrain how much work can run ahead.

In the same profiles, the last draw batch after the early command bank
took a median 1.38 and 2.10 ms to submit and finish. At higher direct
rates the [renderer](../../../src/game/rendering/frames/frame.c)
can return to CPU work with one batch in flight, including visibility queries. The
[graphics owner](../../../src/game/rendering/startup/graphics_owner.c) keeps
its packets and image references until the next dependent operation
or shutdown. The [Vulkan surface](../../../src/runtime/vulkan/surface.c)
waits on the real fence before settling writes and releasing those images.
Visibility results stay with the packets. Lens reads and query slot reuse
resolve outstanding work before using the result. Captures, separate
display and texture retirement retain their synchronization. Offscreen
Vulkan checks cover mixed submission, rejecting an incomplete request
list, publication and reuse.

The latest [owner profiles](../gameplay/Gameplay%20status.md#independent-timing) used
a 144 FPS limit and a 3840×2160 render target. In the 90 Hz segment,
3,932 regular frames with visibility work took a median 1.54 ms at the
final flush. Another 2,349 without that wait took 0.41 ms. The difference
includes scene cost. Measure the remaining wait when work closes and
compare deadlines and output at matched settings. The 240 FPS ceiling allows
4.17 ms per frame at every resolution. FIFO VSync still
paces output to the display and Settings shows the selected refresh rate
when it would constrain this choice.

The [graphics queue](../../../src/game/startup/graphics.c)
used to wake the main thread for direct requests only. Normal job tickets
and acknowledgements could wait for its 1 ms idle timeout. Both now
notify the same condition, including loading work. Retiring one job
with another operation active prompts a recheck. Completion still
requires the original result, fence and acknowledgement.

At 3840×2160 internal resolution with AA and VSync off, the 400 FPS limit
and 1920×1080 desktop output, Settings rose from 279 to 400 GPU output
passes per second and character selection from 217 to 397. The final
43-second menu interval averaged 399.3. These counts measure GPU output
work during menu navigation. They exclude racing and cannot establish
how many frames reached display scanout.

For direct output above 60 FPS the [presenter](../../../src/platform/common/frame_present.c)
now submits the GPU scaling and gamma pass before the frame clock wait.
[Vulkan](../../../src/runtime/vulkan/present.c) resumes the same frozen
image, viewport and output settings. On Linux and Windows, immediate presentation
of this early submission waits on the GPU semaphore for that image.
The CPU can queue the present as soon as the frame clock admits it.
Publication still requires the command fence and the presentation retirement
fence. A timeout retains both the queued attempt and the image loan.
Retry continues the outstanding waits. Cancellation settles pending work
before returning the loan. CPU readback, repaint and separate display
pacing retain their original order.

At 120 Hz and above the [Windows frame clock](../../../src/platform/common/frame_clock.c)
uses the waitable timer for the long part of a blocking wait and checks
the monotonic counter during the final 700 microseconds. The deadline grid,
missed deadlines, alarm receipts and audio timers are unchanged. This trades
CPU time for tighter wakeups.

`NATIVE_FRAME_PACING` reports preparation, wait, lateness and finish time.
`NATIVE_PRESENT_PHASES` separates queue, trace, transfer and retirement
costs for slow or sampled presentations. The Windows [trace writer](../../../src/platform/windows/frame_trace.c)
batches formatted rows in two 256 KiB buffers. Producers wait if both are
full. Normal shutdown drains and joins the writer. Unrelated diagnostics
can appear before queued rows, so use monotonic timestamps for comparisons.
The [Windows measurements](../behavior/Host%20and%20installation%20fixes.md#windows-4k-pacing)
cover immediate presentation and the frame clock. The longest remaining
gap included a wait in the game loop.

## Game loop scheduling

The [game loop](../../../src/game/services/process/game_loop.c) selects
the earlier of the simulation and render deadlines after an extra frame
is declined. A render deadline can pass while the sampled draw returns.
Discarding it could delay another attempt until an input acknowledgment
or a physics step. The loop now retries an elapsed deadline once through
the normal dispatch and input checks. A repeated stale deadline yields
to the existing wait. A future deadline can be armed again after an
early acknowledgment. The player still checks physics debt, history
and duplicate slots.

At 90 Hz the [gameplay module](../../../src/game/gameplay/session/production_game_module.c)
also returns the next eligible render time with the physics deadline.
The last sampled view records the end of its render slot. A live draw
requires both a new slot and a completed physics step. Missing pose pairs
or an active scripted rider defer another attempt until physics or a new
input row can change the scene. A camera or effect sample whose availability
depends on the interpolation time can still retry within the step.

The loop checks input and physics first. If the slot is still occupied,
it waits for the earlier deadline without entering another scene operation.
An acknowledgment can interrupt that wait. The loop checks both deadlines
again after dispatch. The recorded time applies only to its input row,
clock origin, owner, epoch and frame limit. Pause and event overlays use
their own clocks. The original duplicate-slot and history checks still run
on admitted requests.

In frame profiles, `render_slot` marks a wait that bypassed scene acquisition.
`NATIVE_SCENE_DEFER` records the cause of a declined sample, including
missing cameras, effects, pose pairs and HUD rows. A short wait for the next
slot can be necessary even when the loop avoids a duplicate request.

The Windows [execution manager](../../../src/game/services/process/execution_manager.c)
checks the counter in the final 2 ms of a timed wait. It releases the
mutex and watches for a change in the acknowledgment generation. Every
broadcast advances that generation under the lock. Only the original
locked checks can consume an acknowledgment or return a deadline,
cancellation or error. Actor service retains its 1 ms slices. Longer
waits use the condition variable before the active portion. Short waits
can use more CPU, including when input capture is busy.

With time series profiling enabled, compare the sampled wake in
`NATIVE_EXTRA_FRAME` with each `NATIVE_LOOP_WAIT` deadline, cause and
return time. Reason 0 means acknowledgment, 1 deadline, 2 cancellation
and −1 failure. Lateness includes service and lock reacquisition inside
the wait. `NATIVE_LOOP_FRAME` still sums waits over the entire loop call.
The [Snow Jam quarter](../behavior/Host%20and%20installation%20fixes.md#windows-4k-pacing)
recorded seven loop calls with at least 3 ms of waits, down from 342.

For [controller requests](../behavior/Input%20and%20pause%20fixes.md#controller-request-wakeups),
compare `NATIVE_INPUT_REQUEST` with loop waits on the same monotonic
clock. Operation 6 is a capture. The interval from start to claim measures
queue delay. Claim to completion covers device work, then the caller
resumes. Notification can return after a request is already claimed.

## Racing at a 400 FPS limit

At 1920×1080 with AA off and 90 Hz physics, the owner's last race averaged
256.4 accepted frames per second over 151 full seconds. The median interval
was 3.80 ms and the 95th percentile was 5.68 ms. The frame budget at 400 FPS
is 2.50 ms. GPU timestamps averaged 0.696 ms for drawing and 0.094 ms for
output. The corresponding 0.690 and 0.136 ms of fence waits overlap GPU
work. The graphics thread spent about 1 ms of CPU time per frame processing
draw batches. Each renderer frame averaged 722 packets and 3.4 clears.
These measurements precede the changes below.

The [graphics owner](../../../src/game/rendering/startup/graphics_owner.c) can
submit a texture clear with the following draws on the same target. This
applies to initialized, single-sample color textures such as rider shadows.
An intervening image operation or target switch flushes a standalone clear
when there are no draws. Initial clears, depth targets, multisampling and
frame capture keep their separate operations. The frame profile counts
combined clears in `batch_clears`.

The [Vulkan backend](../../../src/runtime/vulkan/runtime_draw.c) keeps
descriptor sets by binding layout until the cache closes or the pool resets.
Only the exclusive batch owner can take them after retirement. It rewrites
all descriptors on each new lease. The pool reserves room for two maximum
batches and resets after retirement if allocations exceed one batch.
`NATIVE_BATCH_DESCRIPTORS` reports allocations, leases of retired sets,
shares within a batch and skipped geometry bindings at cache close.
[Offscreen checks](../../../tests/native/fixtures/renderer-version-fixture.inc)
verify one submission for a full clear and partial draw, exact RGBA pixels,
deferred completion and 2,048 draws alternating between two textures.

## Pipeline preparation

The [startup renderer](../../../src/game/rendering/startup/initialize.c) originally
loaded shader modules but left all graphics pipelines to the first draw.
A driver compile could then block the entire batch. With extended dynamic
state and dynamic color blending and write masks, the [Vulkan device](../../../src/runtime/vulkan/device.c)
lets the renderer share pipelines across raster, depth, stencil and blend
changes. The first draw sets the full state. Subsequent draws update the
changed values. Other devices retain static pipelines.

The [pipeline cache](../../../src/runtime/vulkan/runtime_draw.c) prepares
23 single-sample scene combinations with depth during initialization
on supported devices. Other variants still compile on demand. Profiled
builds record the stage, program selections and duration in
`NATIVE_PIPELINE_CREATE`. On one Windows device the first preparation spent
4.39 seconds creating the first 22 pipelines, including 457–503 ms each for the
two track shaders and animated points. Repeating preparation and exercising
the point layouts reused them. See the [Windows timing limits](../behavior/Host%20and%20installation%20fixes.md#windows-4k-pacing).

## Batch bindings

Previously only adjacent draws could share a descriptor set. The exclusive
batch owner now looks up earlier draws by pipeline, images and samplers.
It checks the exact bindings and buffer ranges on a hit. Each draw uses its
own aligned uniform offsets. The lookup clears before draw storage is released.

An alternate texture could be closed and reopened in the same storage
between append and submission. Checking that the new texture was valid
could leave a descriptor pointing at the old view. Every sampled image now
has to match the generation and view recorded at append. The offscreen
check confirms that replacement stops submission before any queue attempt.

The renderer aligns vertices in the shared buffer to each layout’s stride.
Consecutive draws keep the same buffer bound and supply vertex and index
offsets in the draw command. Separate buffers still bind on change. The
offscreen world effects check verified coverage and color across mixed
strides, collapsed indices, depth rejection and nonindexed draws. It counted
2,056 descriptor shares, 2,058 skipped vertex binds and two skipped index
binds across that fixture. Live CPU savings remain unmeasured.

## Windows geometry uploads and waits

The [batch renderer](../../../src/runtime/vulkan/runtime_draw.c) checks each
texture reference against the image identity and view saved at append.
It collects each distinct image once per submission for layout transitions
and publication. Overlapping batches keep separate lists. Replay rebuilds
the list and repeats all identity checks.

The [paged geometry cache](#geometry-reuse-and-gpu-waits) retains
geometry until the exclusive batch releases it. Growth discards the copy
and the largest buffer leaves all space for transient draws.
`SSX3_VK_GEOMETRY_CACHE=0` disables GPU retention.

The [device](../../../src/runtime/vulkan/device.c) polls the command fence
on Windows for up to 350 microseconds before blocking for the remaining
timeout. Of 1,577 periodic race samples, 752 completed within the previous
80 microsecond budget. The 99th percentile was 298 microseconds.
`SSX3_VK_SPIN_US` accepts 0 through 500. Zero disables polling. Cleanup
and shorter timeouts keep their original waits. Only the native result
can retire a submission. Frame profiling reports cache traffic and how
often the fence completed during polling.

The exclusive owner also remembers four shader uniform blocks up to
4 KiB each. Reuse requires matching length and bytes. An arena write must
succeed before publishing its offset. Closing the batch invalidates all
four entries. Profiling reports semantic_hits and semantic_bytes_saved.
The six wrapped point draws saved three uploads and 720 bytes offscreen
while preserving each visibility result. Of 110 command waits, 108 ended
during polling. Longer polling can consume more CPU.

With the earlier 80 microsecond limit, six offscreen trials per setting
measured recording, submission and waits over 110 submissions. Median
CPU time was 12.75 ms with both features
and 13.06 ms with both disabled. Polling alone took 12.73 ms. The cache
avoided 410,432 bytes of uploads in this repeated geometry test. Its
effect on race timing remains unknown. The 240 FPS limit at 3840 × 2160
allows 4.17 ms per frame.

## High-refresh draw costs

The last owner race before the window pacing change had a median of 688
draw packets across six batches. Over 5,428 frames after the start gate,
renderer time excluding presentation was 4.92 ms at the median and 7.87 ms
at the 95th percentile. Presentation took another 9.78 ms at the median.
A completed physics step took 0.47 ms at the median. The trace predates the
optimizations below. Compare a new owner run with the same course and settings
before drawing conclusions about FPS.

The [Vulkan backend](../../../src/runtime/vulkan/runtime_draw.c) sets
all dynamic state on the first draw and emits changes in order after that.
Identical uniform data can reuse an immutable offset within the batch.
Descriptor reuse also requires matching layouts, buffers, images and samplers.
An exclusive batch shares a query pool and reads the completed results once.
Resubmission resets the used slots. Other batches keep independent queries.

[Overlay commands](../../../src/game/rendering/commands/command_banks.c) share
storage within a capture or submission. Each record keeps its texture readers.
The renderer skips HUD capture when extra frames are disabled. Sampled views
allocate entries for the current roster and pack the active particle tracks
into one allocation per rider. [Packet lifetimes](../behavior/Racing%20and%20Replay%20fixes.md#replay-restore-and-draw-storage)
cover both frame storage and deferred drawing.

A 64-draw [offscreen check](../../../tests/native/fixtures/renderer-version-fixture.inc)
needed 16 uniform writes of 256 bytes each, down from one per draw. It checked
alpha rejection, viewport and scissor changes, unmeasured draws, query order,
a second open batch and resubmission. Separate retained-frame checks verified
the output pixels. The component check excludes window pacing and game content.
