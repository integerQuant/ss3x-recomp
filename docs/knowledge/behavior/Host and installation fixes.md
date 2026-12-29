# Host and installation fixes

[Known behavior](../Known%20behavior.md)

## Windows setup downloads

The previous public Windows setup bundled a ZIP in a standalone EXE.
The [Windows Installer](../host/Native%20installation.md#windows-installer)
now owns the runtime and shortcuts. The [CI checks](../../build.md#windows-msi)
cover the expanded files and the finished package. The packaging change
does not establish the cause of the earlier Defender alert.

## Windows frame time

The [numeric code](../../../src/game/services/numeric/renderer_numeric.c)
called MinGW's environment save and restore on every inexact PC24 result.
The title now skips a repeated raise only when the x87 and SSE precision
flags are both set, the masked title controls are active and x87 has no
pending exception. A cleared flag on either unit still reaches the CRT.
The [host check](../../../tests/native/platform/test_host.c) exercises both
independent clears. A local comparison matched results and status across
196,608 cases with four rounding modes and independently seeded flags.

The [frame logger](../../../src/platform/common/frame_profile.h) previously
sent each trace row to MinGW vfprintf on unbuffered stderr. File writes
accounted for 2,651 of 5,000 game thread samples after the numeric correction.
Windows now formats each row locally and writes it in one stdio call. Oversized
rows retain the full original output path. A redirected comparison matched all
574,454 output bytes including an oversized row. This change affects tracing
only.

On the opening 12% of Snow Jam, the original owner run averaged 14.27 accepted
Vulkan presents per second. Assisted runs measured 36.92 after the numeric
change and 179.80 with both changes. The runs used Remix, 2560 × 1440 rendering,
SMAA, 3620 × 2036 fullscreen output and a 180 FPS limit during the race.
Inputs and opponents can differ. These are API intervals from separate runs,
not scanout timings or a complete course result.

## Windows 4K pacing

The Windows synchronous sleep used to arm a waitable timer even for an
expired deadline. It can now complete immediately after a real counter read.
The [host test](../../../tests/native/platform/test_host.c) checks overdue
acknowledgment, missed deadlines and subsequent reuse. Explicit alarms and
future sleeps keep their one-shot timer semantics.

Two assisted Snow Jam runs used 3840 × 2160 internal rendering, 3620 × 2036
fullscreen output, immediate presentation, 90 Hz physics, Remix, SMAA,
maximum terrain detail and both frame tracing and Vulkan timestamp queries.
Across the opening quarter, the pacing wait averaged 0.289 ms before and
0.00015 ms after the change. Average Vulkan presentation rates were 235 and
238 FPS respectively. Some wait moved to presentation completion. Opponents
and paths varied, so the small overall difference is inconclusive.
The second run included a 375 ms gap between presents. Its cause remains
unknown. The renderer still averaged about 3.34 ms per cycle against a
2.50 ms total budget. CPU waits on the graphics command stream averaged
about 1.19 ms per present and overlapped GPU execution. Neither run validates
400 FPS during gameplay or a physical 4K display.

A later run used 2560 × 1440 borderless output with 4K internal rendering.
The first quarter averaged 286.49 FPS, with 3.23 ms median and 5.26 ms
95th percentile intervals. The output mode changed, limiting comparison.
Two gaps of 453 and 140 ms included 433 and 131 ms of renderer flush time.
The trace predates [pipeline preparation](../presentation/Frame%20pacing.md#pipeline-preparation)
and has no per-pipeline timings. The owner attributed the interruption
to a power outage.

The next Windows run finished Snow Jam in 3:39 with the same display and
render settings. The first quarter averaged 282.79 FPS and took 60.86 s
versus 45.81 s on the earlier route. The first 12% averaged 284.80 versus
280.08 FPS. The full race included recording and background analysis. It
averaged 265.44 FPS with a 5.64 ms 95th percentile and four intervals over
16.67 ms. At 24.18%, sphere fog pipeline creation occupied 168.34 ms of
a 169.09 ms flush within the worst gap of 181.33 ms. No other graphics
pipeline creation was recorded during racing.

The [renderer](../../../src/runtime/vulkan/runtime_draw.c) now prepares
the sphere fog triangle list at startup alongside the point and strip
pipelines. The [offscreen check](../../../tests/native/fixtures/renderer-version-fixture.inc)
recorded one 176.36 ms creation during startup and verified indexed color
and depth rejection without another compile. The race predates this change.

The 300 FPS limit on the same display yielded 270.74 FPS over the first
quarter with zero pipeline creations during gameplay. Draw packets rose
from 547 to 584 per frame. The route took 50.75 s and the cap changed,
so the two runs cannot isolate a build regression. Of 13,740 pacing
samples, 1,346 reached their deadlines early enough to sleep. They needed
299 microseconds on average and waited 618. The longest gap was 65.28 ms,
including 57.65 ms after the queue call returned. The trace combined
logging and retirement in that interval.

The old Windows path blocked on a transfer that the presentation semaphore
already covered, slept until the full deadline and wrote traces on the
rendering thread. The [updated path](../presentation/Frame%20pacing.md)
overlaps the waits, uses a short active wait and moves routine logging
off the rendering thread. The host test checked 120 real deadlines at
300 Hz and two producers delivered 8,192 ordered rows. Offscreen Vulkan
checks passed.

At the same 300 FPS limit the opening quarter averaged 286.15 FPS over
45.65 seconds. All 13,063 presentation finishes took less than 0.318 ms.
The earlier long finish did not recur. The 95th percentile interval was
5.19 ms. The longest interval lasted 8.61 ms and included two declined
extra frames. The corresponding game loop recorded 5.12 ms across its
waits. The trace cannot separate those waits or show their deadlines.

Of 915 intervals above 5 ms, 801 coincided with the renderer moving from
an extra frame to a regular draw. Only 142 of the 915 contained a declined
extra frame. Among the 801 handoffs, 610 had no declined extra frame
or pending simulation step in the enclosing game loop. Of those 610,
606 recorded a wait. The mean cumulative wait across the 610 was 1.81 ms.
The trace predates [individual wait records](../presentation/Frame%20pacing.md#game-loop-scheduling)
and [controller request timing](Input%20and%20pause%20fixes.md#controller-request-wakeups).
It cannot attribute those waits to a particular owner.

With both scheduling and input wakeups enabled, the matching first 12%
improved from 282.51 to 293.86 FPS. The 95th percentile interval fell
from 5.238 to 3.910 ms. Intervals over 5 ms fell from 523 of 6,798 to
2 of 6,988. The quarter averaged 288.19 FPS, but the rider spent 37 seconds
near trees between 17% and 18%. Presentation finishes peaked at 0.500 ms.

All 118 scheduler deadline returns were within 1.022 microseconds.
The slowest input queues took 6.269 and 5.995 ms during long graphics
batches. Three command waits exceeded 6 ms despite GPU work below 0.3 ms
each. The timestamps cannot separate queue delay from thread descheduling.
All four presentation gaps over 16 ms followed a live scene fallback.
Three had one camera sample and one had three. The game declined extra
draws without scheduling another render wake, even after physics advanced.

With [camera recovery](../gameplay/Airborne%20motion.md#camera-recovery)
and the updated [batch and fence settings](../presentation/Frame%20pacing.md#windows-geometry-uploads-and-waits),
the opening 12% averaged 293.67 FPS. Main thread usage in that section
rose from 48.63% to 62.59% of one logical processor. The quarter averaged
292.24 FPS along a different route. Eight of 18,000 intervals exceeded
5 ms. No command wait exceeded 5 ms. Two camera resets recovered after
5.66 and 5.93 ms. No declined request lacked a wake deadline.

The longest gap lasted 17.02 ms immediately before a camera reset.
Five extra draws were declined across two physics steps. The loop spent
12.62 ms waiting. The main thread recorded 1.23 ms of batch drawing on
the returning frame. The trace did not identify which scene check declined
those requests. Of 7,258 declines across the quarter, 6,296 repeated a
pending deadline less than 1 ms away with no intervening physics step.

With the [render deadline check](../presentation/Frame%20pacing.md#game-loop-scheduling)
and the same 300 FPS limit, Snow Jam averaged 293.30 FPS through 12% and
292.45 FPS through the first quarter. Short repeats fell to zero. Five extra
draws were declined. Three lacked camera history and two yielded to physics.
The two longest intervals were 12.47 and 12.26 ms. Both coincided with empty
camera history. The trace cannot identify which operation cleared it.

Busy camera resets and retargets now preserve history when an algorithm
is still retiring. A controller change still clears it. Offline checks cover
both paths and the [240 FPS ceiling](../gameplay/Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics).
The quarter predates these changes. Their effect on live timing is unmeasured.

## Windows lifecycle measurements

The lifecycle harness assumed POSIX file descriptors and Linux controller
paths. The [host operations](../../../tests/native/lifecycle/lifecycle_host.c)
now retain native directory handles, check input identity across reads and
close slot files before archival. The former settings file loader duplicated
the reader and had no other callers. The harness still applies its original
settings policy through the shared decoder. Six diagnostic format mismatches
now use the argument widths reported by the Windows compiler.

Under Wine the process CPU reading stayed flat while the harness recorded
active thread time. Private commit, handle, fault and I/O readings returned
zeros. The [monitor](../host/Windows%20deployment.md#resource-monitoring) marks these
unavailable under Wine and samples the initial thread independently.
Extracted verification recorded advancing thread time. The wrapper also
resolves sibling modules from its Unicode script directory because isolated
Windows Python could not find them during the first extracted check.

## Windows audio and title linkage

The [engine](../../../src/game/audio/device/engine.c) used miniaudio
mutexes and could keep returning a stale input cursor after a host fault.
It now uses pthread locks and propagates terminal device faults to the audio
tick. The [WASAPI worker](../host/Windows%20host%20services.md#audio-and-movies)
commits only after successful submission. The [device checks](../host/Windows%20deployment.md#audio-output)
cover normal operation and reuse. Failed writes and endpoint loss still need
hardware evidence.

The Windows compiler flagged [player load](../../../src/game/player/loading/load.c)
passing an unsigned outcome field as a signed progress pointer. The caller now
copies the signed result into the outcome. The same build exposed redundant
range and embedded array checks, an empty search loop and a label before a
declaration. Payload length validation now uses the number of complete records.
The other changes keep the existing branches. Windows and Linux titles linked
cleanly. Gameplay was outside this check.

## Movie frame memory

The [movie buffers](../../../src/game/audio/movie/frames.c) used
C11 aligned allocation with plain free, which the Windows CRT cannot
provide as a pair. Both banks now use the [host allocator](../../../src/platform/common/aligned.c)
and its matching release, including rollback if the second allocation fails.
The [movie check](../host/Windows%20deployment.md#movie-decoding) verified bank
alternation, alignment and pixel equality on Linux and Wine. Git retains the
original allocation path.

## Native display linkage

The original [surface](../../../src/runtime/vulkan/surface.c) exposed
three unused submission paths with missing external draw providers. Linux
discarded these during linking. The Windows linker still required the symbols.
Source and linked Linux symbol review found no title or lifecycle caller.
The [shared display build](../../../cmake/NativeDisplay.cmake) now
accepts the two actual graphics service sources, images and readbacks.
The unused producers, matching leases and two exclusive fragment shaders
were removed. The runtime draw still consumes the shared vertex shader.
Both platform components linked and passed offline checks. Every retained
shader matched its previous output. GPU execution remains unverified.

The [Vulkan build](../../../cmake/Vulkan.cmake) also compiled separate
copies of renderer images, clears and frame packets. The [audio build](../../../cmake/NativeAudioHost.cmake)
compiled an older callback that committed frames before device acceptance.
Link order selected the current title implementations. Both targets now
use the current implementations directly with one set of headers. Linux
title and lifecycle builds linked. Live playback remains unverified.
Git retains the previous implementations and build selection.

## Installation settings and file identity

The line reader could accept a valid prefix before an embedded zero byte.
[Settings](../../../src/platform/common/install.c) now reject embedded zeros
and oversized input before parsing. The [art reader](../../../src/platform/common/art.c)
checks identity and length after the read so a changed file cannot silently
supply a partial replacement. Linux and Wine verified ordinary settings,
duplicate rejection and stock font loading. Changing artwork during reads
remains untested. The startup commit preserves the previous readers in Git.

## Numeric initialization on worker threads

The retired device worker and the runtime audio callback originally relied
on inherited floating-point state. Both were corrected to establish the title
policy and report setup failures. [Title entry](../../../src/game/services/startup/title_entry.c)
now opens the graphics producer directly after setting the thread policy.
The [Linux callback](../../../src/platform/linux/audio_miniaudio.c) and
[Windows audio worker](../../../src/platform/windows/audio_wasapi.c)
also set it before processing audio.
The [host check](../../../tests/native/platform/test_host.c) started with altered
precision and rounding on two threads. Linux and Wine restored the required
controls and produced matching filter results. Device execution remains open.

## Windows importer errors

The first Windows [importer](../../../src/game/media/import.c) rejected
truncated and altered packages but printed “Unknown error” for the catalog or
digest failure. It now names the operation and reason and preserves the numeric
error. Windows Python under Wine confirmed the revised rejection on a truncated
package and successful verification of the Linux reference.
