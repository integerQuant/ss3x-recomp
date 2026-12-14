# Known behavior and corrections

Owner directive, 2026-12-03: all bug fixes are authorized when documented and
reversible, including gameplay fixes. Record the original behavior, defect, change
and evidence; preserve original inputs and a Git path to revert. Unknown behavior
still requires investigation before removing its guard.

## Windows lifecycle measurements

The lifecycle harness assumed POSIX file descriptors and Linux controller
paths. The [host operations](../ports/xbox/native/tests/lifecycle_host.c)
now retain native directory handles, check input identity across reads and
close slot files before archival. The former settings file loader duplicated
the reader and had no other callers. The harness still applies its original
settings policy through the shared decoder. Six diagnostic format mismatches
now use the argument widths reported by the Windows compiler.

Under Wine the process CPU reading stayed flat while the harness recorded
active thread time. Private commit, handle, fault and I/O readings returned
zeros. The [monitor](Windows%20deployment.md#resource-monitoring) marks these
unavailable under Wine and samples the initial thread independently.
Extracted verification recorded advancing thread time. The wrapper also
resolves sibling modules from its Unicode script directory because isolated
Windows Python could not find them during the first extracted check.

## Windows audio and title linkage

The [engine](../ports/xbox/native/game/audio/audio_engine.c) used miniaudio
mutexes and could keep returning a stale input cursor after a host fault.
It now uses pthread locks and propagates terminal device faults to the audio
tick. The [WASAPI worker](Windows%20host%20services.md#audio-and-movies)
commits only after successful submission. The [device checks](Windows%20deployment.md#audio-output)
cover normal operation and reuse. Failed writes and endpoint loss still need
hardware evidence.

The Windows compiler flagged [player load](../ports/xbox/native/game/player/player_load.c)
passing an unsigned outcome field as a signed progress pointer. The caller now
copies the signed result into the outcome. The same build exposed redundant
range and embedded array checks, an empty search loop and a label before a
declaration. Payload length validation now uses the number of complete records.
The other changes keep the existing branches. Windows and Linux titles linked
cleanly. Gameplay was outside this check.

## Movie frame memory

The [movie buffers](../ports/xbox/native/game/audio/movie_frames.c) used
C11 aligned allocation with plain free, which the Windows CRT cannot
provide as a pair. Both banks now use the [host allocator](../ports/xbox/native/game/host_aligned.c)
and its matching release, including rollback if the second allocation fails.
The [movie check](Windows%20deployment.md#movie-decoding) verified bank
alternation, alignment and pixel equality on Linux and Wine. Git retains the
original allocation path.

## Native display linkage

The original [surface](../ports/xbox/native/game/gpu_gl_surface.c) exposed
three unused submission paths with missing external draw providers. Linux
discarded these during linking. The Windows linker still required the symbols.
Source and linked Linux symbol review found no title or lifecycle caller.
The [shared display build](../ports/xbox/cmake/NativeDisplay.cmake) now
accepts the two actual graphics service sources, images and readbacks.
The unused producers, matching leases and two exclusive fragment shaders
were removed. The runtime draw still consumes the shared vertex shader.
Both platform components linked and passed offline checks. Every retained
shader matched its previous output. GPU execution remains unverified.

The [Vulkan build](../ports/xbox/cmake/Vulkan.cmake) also compiled separate
copies of renderer images, clears and frame packets. The [audio build](../ports/xbox/cmake/NativeAudioHost.cmake)
compiled an older callback that committed frames before device acceptance.
Link order selected the current title implementations. Both targets now
use the current implementations directly with one set of headers. Linux
title and lifecycle builds linked. Live playback remains unverified.
Git retains the previous implementations and build selection.

## Installation settings and file identity

The line reader could accept a valid prefix before an embedded zero byte.
[Settings](../ports/xbox/native/game/host_install.c) now reject embedded zeros
and oversized input before parsing. The [art reader](../ports/xbox/native/game/host_art.c)
checks identity and length after the read so a changed file cannot silently
supply a partial replacement. Linux and Wine verified ordinary settings,
duplicate rejection and stock font loading. Changing artwork during reads
remains untested. The startup commit preserves the previous readers in Git.

## Numeric initialization on worker threads

The retired device worker and the runtime audio callback originally relied
on inherited floating-point state. Both were corrected to establish the title
policy and report setup failures. [Title entry](../ports/xbox/native/game/services/title_entry.c)
now opens the graphics producer directly after setting the thread policy.
The [Linux callback](../ports/xbox/native/game/audio/audio_host_miniaudio.c) and
[Windows audio worker](../ports/xbox/native/game/audio/audio_host_wasapi.c)
also set it before processing audio.
The [host check](../ports/xbox/native/tests/test_host.c) started with altered
precision and rounding on two threads. Linux and Wine restored the required
controls and produced matching filter results. Device execution remains open.

## Windows importer errors

The first Windows [importer](../ports/xbox/native/game/media/import.c) rejected
truncated and altered packages but printed “Unknown error” for the catalog or
digest failure. It now names the operation and reason and preserves the numeric
error. Windows Python under Wine confirmed the revised rejection on a truncated
package and successful verification of the Linux reference.

## Remix presentation

The original [pause panel](HUD%20and%20frontend.md#widescreen-menus) reaches
the left edge at 4:3. The early widescreen offset left a gap, and Remix v0.6
replaced the panel with individual bars. The v0.7 layout restores the panel
and anchors it together with the action list. The [layout test](../ports/xbox/native/tests/test_video_preferences.c)
checked both offsets at 4:3, 16:10 and 16:9. Live appearance remains open.

The initial desktop launch stalled during a change from the default render
size to the desktop size. A fresh installation now uses the validated desktop
extent for all three graphics owners at startup. During later target changes,
queued resizes finish before reservation and window events stay queued while
the renderer services target commands. Saved profiles still follow the normal
restore path. That transition needs separate verification.

The 1280 × 960 capture repeated rows when fitted into a 1440 × 1080 viewport.
The title now selects bilinear sampling at pixel centers after any 2× resolve
and before gamma. Exact-size presentation and the explicit nearest mode remain
available. CPU output matched a separate reference in 20 cases including
odd sizes, bars and downscaling. GPU fractional scaling still needs comparison.

The controller screen used an uneven gradient grid. A spacing check left
black bands behind the prompts on wide displays. The renderer now checks
the grid perimeter, point order and triangle indices and maps the original
positions to the viewport. The replacement pad also moved the controls.
[Page-specific guides](Native%20installation.md#remix-v0) follow those buttons.
The 1920 × 1080 menu captures show full-width backgrounds and clear space
between the grips in both layouts. The B guide was narrowed afterward in
the pack and checked against the source vertices offline. The first desktop
pass logged a cancelled presentation on window close. The final pass exited
cleanly. The 4∶3 edge treatment and other screens remain open.

## Draw rejection, input timing and sound recovery

### Texture clears and rider shadows

A texture clear precedes the draw that uses it. Combining them could lose
the clear if the CPU rejected the first packet or Vulkan rejected the first
draw during preparation. The [queue](../ports/xbox/native/game/rendering/graphics_owner.c)
now flushes earlier work before reporting a packet error. With a usable
device, the [image owner](../ports/xbox/native/game/gpu_gl_surface.c)
submits a standalone clear when preparation rejects the first draw. A later
rejection submits the clear and the prepared draws together. The owner
retains the target through retirement and reports the original draw error.

[Offscreen checks](../ports/xbox/native/tests/renderer-version-fixture.inc)
verified exact pixels, submission counts and released references for both
draw rejections. The check exercised CPU packet rejection and the standalone
clear separately. Live transport failure and device loss remain untested.

The game shares one rider shadow capture across views. Both ordinary and
sampled draws could mark it complete before a usable target existed.
[Drawing](../ports/xbox/native/game/player/player_manager_draw.c) now sets
the marker after capture or confirmed reuse. The pose check recovered
after invalid bone data. A production same-frame retry and split-screen
target reuse still need observation.

### Controller timing and animation

At higher frame limits the regular physics path used each controller poll's
finish time to place the latest step. Uneven polls moved the interpolation
clock. [Scheduled deadlines](Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
now determine presentation phase. CPU checks at 144, 180 and 400 FPS covered
uneven arrival, overdue samples, gaps and recovery. Compare motion in play
before drawing conclusions about visible jitter.

### Character speech and World buffers

Character selection can legitimately decline speech when all ten mapping
slots are occupied. The menu treated a native registration failure the same
way and discarded the request. [Character audio](../ports/xbox/native/game/frontend/menu_character_audio.c)
now reports errors while keeping uncommitted requests. [Pose setup](../ports/xbox/native/game/frontend/fe_setup_pose.c)
can resume audio without selecting another animation. [Speech construction](../ports/xbox/native/game/audio/sound_speech.c)
also checks for an existing owner and allocates voice storage before publishing.

Xbox allocates World sound buffers in slots 3 and 12 and releases both on
exit. A failed native allocation could mark an empty slot occupied.
[Effects](../ports/xbox/native/game/scripts/script_sound_effects.c) commit
the mode with the buffer. A failure before the first standalone allocation
also left an error that World cleanup could never consume. [Sound startup
and shutdown](../ports/xbox/native/game/audio/sound_process.c) preserve
the first error through retirement and allow the next load to start cleanly.

[Audio checks](../ports/xbox/native/tests/test_movie_audio.c) covered both
slots through allocation failure, retry, release and reuse. They also covered
exclusive speech publication, mapping refresh, a full table and a closed
owner. Menu playback and failure during a full World load remain open.

## Numbered Replay saves

Xbox uses the localized Replay name followed by the selected slot number
for both creation and writing. The USA common language file supplies
`Replay`. Native creation included the number, but the payload writer
looked up the bare name again. It could miss the new folder or write to
another one after an overwrite had already removed the previous save.

The [manager](../ports/xbox/native/game/services/save_manager.c) retains one
name for directory creation, image and signed payload. The four menu rows
match the complete prefix and final digit. A changed Replay destination
stops an overwrite before deletion. The [device](../ports/xbox/native/game/services/save_device.c)
refuses ambiguous metadata names on read, write or delete. On the host a
wildcard could count a different file from the one the worker opens.
Inspection now checks the exact `Data.ssx` path and the manager requires
regular metadata, image and data files before marking the entry valid.

An [isolated check](../ports/xbox/native/tests/test_save_device.c) used
the locale fallback and saved slots 4, 2, 1 and 3. It rescanned and read
each signed payload byte for byte, checked the unnumbered folder stayed
untouched, and covered a stray file, a directory named `Data.ssx` and a
duplicate name on read. This excludes menu activation, actual icon loading
and overwrite. [Interrupted replacement](Replay.md#replay-storage) remains
a risk.

## Save space and Free More Blocks

Xbox counts space in 16 KiB blocks. At startup it totals the missing
settings, profile and Replay requirements and passes that total to the
Dashboard if the player chooses **Free More Blocks**. The port used a
signed count that turned negative at 32 TiB free and became zero at 64 TiB.
The [manager](../ports/xbox/native/game/services/save_manager.c) now keeps a
64-bit count of whole blocks through selection and display.

An extended Replay overwrite used to credit the old slot before writing.
The [local device](../ports/xbox/native/game/services/save_device.c) retains
the live file during staging. [Backup rotation](../ports/xbox/native/game/services/save_publication.c)
copies it once, even with several backups. The manager now checks space
before changing a Replay, profile or settings slot. Replacing a 4 MiB
Replay of equal size needs 260 free blocks with backups off or 517 with
backups on, including the integrity trailer and save overhead. Free space
can still change during a write.

[Autoload](../ports/xbox/native/game/services/autoload_context.c) used to stop
with `ENOTSUP` on **Free More Blocks**. On Linux it now asks the desktop
to open the active save or Replay directory. The dialog keeps **Continue
Without Saving** and offers **Retry** to rescan all three kinds of save.
A failed launch request leaves the same choices available. The fixed-size
URL buffer could reject a long escaped Windows path. The caller now grows
it on demand. The Windows backend provides the selected folder URL.

Previously the save result could report a sync failure without indicating
whether the new payload was already visible. The [publication result](../ports/xbox/native/game/services/save_device.h)
now records the completed local rename separately. Metadata and signed writes
also report flush failures. The [storage checks](Windows%20deployment.md#build-and-dependencies)
cover pre-publication failure and success. Post-rename failure remains untested.
The storage commit retains the earlier behavior in its parent.

Both native builds passed. [Isolated storage checks](../ports/xbox/native/tests/test_save_device.c)
covered large counts, backup sizing, replacement, busy devices, escaped
folder URLs, cancellation, recovery and signed Replay transfers. The
[live dialog and low-space cases](Implementation%20gaps.md#free-space-and-save-recovery)
remain open.

## Extended Replay validation

Xbox starts applying the saved state while reading its fixed-size Replay.
The port adds a larger native format. For ordinary extended files, a valid
header and checksum could let [Autoload](../ports/xbox/native/game/services/autoload_state_stream.c)
change game state before the course loader discovered missing frames or
invalid input runs.

The [native file reader](../ports/xbox/native/game/replay/replay_file.c)
now checks frame records, script and collision references and both input
channels in temporary storage before applying the state or handing an
extended save to the device. Native Replay blocks have exact compressed
lengths. The [Replay decoder](../ports/xbox/native/game/replay/replay_file_codec.c)
now rejects bytes after the final RefPack command inside a block. This
preserves scene asset decoding and older files with zero padding outside
the block. The course still checks live resources during publication.

Both builds and the isolated storage, input delivery and AI checks passed.
The [storage cases](../ports/xbox/native/tests/test_save_device.c) include
an invalid input run with a valid checksum, a missing script reference,
trailing compressed data, a padded file and reuse after rejection. They
exercise file structure. Live restoration and timed playback remain open.

## Timed Replay loading

The port adds timed recordings to the Xbox Replay flow. Autoload used to
reject every timed slot after decoding it. Its header reader also lacked
a success path to supply the course with the participant selections.
[Timed file publication](Replay.md#timed-file-publication) now returns
the validated metadata and checks that the saved riders can use one
course roster. The live loader still verifies the actual Player objects
before it replaces a recording. Isolated storage checks passed for mismatched
ports, changed computer assignments and swapped Mission controls. No populated
run has been qualified.

A failed encode could also leave frames on loan and interrupt gameplay.
The [save manager](../ports/xbox/native/game/services/save_manager.c) now
shows the existing Save Failed dialog for oversized, inconsistent or
unsupported recordings once capture cleanup finishes. This happens before
the selected slot can be removed or replaced. The capture keeps the operation
error. Cleanup errors still propagate. Both builds and signed storage passed.
Dialog recovery and a second save need an owner run.

## Software voice high-pass filter

The Xbox sound event has separate low-pass and high-pass cutoffs. A positive
high-pass cutoff previously stopped a bank voice and had no effect on a
stream. The [software mixer](../ports/xbox/native/game/audio/music_voice.c)
now applies the [nine-tap filter](../ports/xbox/native/game/audio/audio_highpass.c)
after rate conversion and before low-pass filtering. Each channel retains
eight samples. A zero cutoff releases its history. Hardware bank voices
skip this filter as on Xbox. The default cutoff is zero. No shipped event
that sets a positive value has been identified. The isolated audio check
passed for impulse symmetry, gain at the Nyquist frequency, split buffers,
cutoff clamping and release. Listening checks remain open.

## Leaving a moving object at 90 Hz

The owner's second race stopped with `EBUSY` on the first simulation
attempt after step 13,680, at tick 9,121. Player and World agreed on the
last completed step. The trace lacks the specific refusal. A later World
cleanup request waited for its parent and retirement finished cleanly.

The original game checks the signed activation count of a type 2 path
controller during the actor update. The exit script can keep the actor
alive. Focus can decrement the count after that update. The split physics
loop rejected a nonpositive count before the next exit callback could run.

[Motion admission](../ports/xbox/native/game/grid/grid_class4_activation.c)
now checks the actual binding, retirement state, controller owner and path.
A bound actor can move until the normal script boundary decides its lifetime.
The CPU check covers leave, two intervals at zero, signed underflow, reentry
and ownership refusals. Confirm the race with the owner. A further stop
records the [simulation stage](../ports/xbox/native/game/gameplay/gameplay_schedule.c)
and available actor, bucket or Replay input state.

## Countdown exit at 90 Hz

When the countdown ends, the game merges newly active World objects before
updating their effects. The split scheduler required every moving BASIC
object to have completed a physics step, including objects added after the
last deadline. The owner's run ended at tick 180 with `EAGAIN` in the first
effects bucket, before any callback reported failure. The original report
does not identify the individual object.

[World updates](Gameplay%20frames.md#manager-and-moving-world-domains) now
accept a clean first update and wait for the next physical interval to move
the object. They retain completed transitions until Script consumes them.
CPU checks cover all three classes before and after two substeps, borrowed
ranges and Replay validation. The manual profile records object and step
counts and the effects result when leaving countdown. The owner's next run
passed that update with 20 BASIC actors, eight of which had stepped.

## Stale rider data during a race

The original draw uses the current rider and board. With sampled drawing,
an older pair of matching poses could survive a subsequent board separation
or reattachment. The renderer could then reject the sample after scene
commands had begun. Particle texture changes had a similar late check.
The owner log identifies the rider stage and `ESTALE` but cannot distinguish
the individual check.

[Pose history](../ports/xbox/native/game/player/menu_physics_pose.c) now
drops the old pair on either transition. Frame acquisition checks the live
rider and effect bindings before submission. CPU checks covered losing and
rebuilding the pair, changing particle, anger and glow selectors and releasing
readers. Live verification remains open. Further sampled draw failures log
the stage, view, rider, effect pass and physics interval.

## Circuit finish and automatic Replay

The December 12 owner trace at 09:56 reached the end of the circuit, then
stopped in simulation stage 4 with Replay in state 7 and `ESTALE`. A restore
was still active when cleanup reported `EBUSY`. The trace identifies the
seek but lacks the exact failing comparison.

The [actor snapshot](../ports/xbox/native/game/grid/grid_actor_snapshot.c)
writes disabled course objects from the front of bucket 8. Restoration
inserts each object at the front. Reading in the same order therefore
reversed multiple objects and could fail the timed identity check. Assembled
and recovery frames now reconstruct from the last stored object to the first.
The storage check rebuilds three distinct objects and verifies order, the
following word and released references. Standard playback keeps its original
traversal. The on-disk format is unchanged.

The [timeline](../ports/xbox/native/game/replay/replay_timeline.c) can unwind
a stale timed seek while starting the automatic results loop. It uses the
existing seek and saved-state cancellation path. Success requires the
original game state and player tick, released owners and no cleanup error or
restore damage. A recovered loop leaves results available without automatic
playback. Explicit playback and other failures retain their error handling.
Look for `REPLAY_RESTORE_FAILURE`, `REPLAY_REBUILD_FAILURE`, `REPLAY_GRID_*`
and the pair `REPLAY_LOOP_ROLLBACK` and `REPLAY_LOOP_RECOVERED`. Verify both
normal playback and return with owner evidence. A rollback is still a
playback defect.

## Next Event during results playback

Choosing Next Event during automatic playback originally stopped the UI
update with `EBUSY` before restoration began.
[Results](../ports/xbox/native/game/gameplay/gameplay_screen9.c) tried to stop
the timeline while the physics scheduler still owned the playback position.

Results now keeps the selected command and requests a stop at the paused
input boundary. [Timed playback](../ports/xbox/native/game/replay/replay_timed_state.c)
finishes any pending row, then the scheduler releases the physics owners.
The next UI update can restore the saved state and dispatch the command.
The same rule covers results restart, map, Replay and final HUD exits.
The CPU check covers stale ownership, repeated requests, pending completion
and a suspended row. The map command and Next Event at tick 399 both
reached another race in owner runs.

At tick 490 in a 90 Hz run, the scheduler released playback successfully.
The private copy needed before restoring results then failed with
`ENOTSUP` on a moving class 1 object. After a wrap, one pair of positions
can omit a crossing or falsely report movement through the gap. The
[recovery frame](Replay.md#timed-seek-and-recovery) now carries every
retained interval. Check a later stop during playback and entry into the
next event in an owner run.

## Input queue exhaustion during racing

The owner trace ended during the second race when the input worker could
no longer wake Main. SDL reported 65,535 queued events. The port reads
controller state directly but left the matching device notifications queued.
Each filtered event scan could then revisit the entire backlog. The original
profile did not record the mix of events.

[Main input](../ports/xbox/native/game/input/main_input_session.c) now clears
redundant device reports after menu handling on each dispatch. The
[SDL bridge](../ports/xbox/native/game/input/sdl_input_bridge.c) can reclaim
up to 32 reports and retry a failed wake once. Other failures still surface.
A headless SDL check covered 131,072 reports, a full queue, wake delivery and
preservation of unrelated events in order. Check `NATIVE_INPUT_QUEUE` for
retained depth and `NATIVE_INPUT_RETRY` for actual retries during a long run.

## Airborne motion and landing

At 90 Hz a single 60 Hz interval of presentation delay could leave the camera
short of a second sample for part of a physics step. The renderer held the
newest sample until another camera arrived. [Presentation timing](Gameplay%20frames.md#airborne-presentation)
now covers the largest regular gap. An abrupt return to a resting clip
or ground pose also gets a short visual blend. Input, contact, animation
events and scoring retain their simulation timing. In two 60 Hz races the
owner reported smoother tricks with occasional flips. All 15,979 recorded
air and return samples advanced within their histories, but 17 clip or mode
changes ended an active blend early. The revised carry and stance handling
need visual review. The trace cannot tie each visible flip to a blend exit.

## Replay restore and draw storage

Replay must validate the recorded state before selecting a course handler.
Native [module restore](../ports/xbox/native/game/replay/gameplay_module_replay.c)
decoded the same state twice and read the second result before checking for
an error. It now takes the target directly from a successful preflight.
[Restore](../ports/xbox/native/game/replay/replay_restore.c) checks its required
owners on continuation as well as entry. Finishing a timed recording with
a missing Replay owner reports stale state. Static analysis identified these
paths. CPU checks covered storage, timing and retirement. Restore through a
populated course remains open.

A [draw packet](../ports/xbox/native/game/rendering/frame_packet.c) must retain its
geometry and shader inputs after the producer reuses its memory. The arena
reserved space for the selected shader while the C object declared storage
for the largest shader. Both arena and retained packets now use a variable
uniform area and aligned inline geometry. CPU checks changed the source,
reset the arena and verified the retained data. Offscreen Vulkan also checked
pixel output after capture and replay.

## Course restart and frame pacing

The original restart resets the players before the next course entry.
Immediate restart bypassed the pending state change that releases the
independent physics schedule. The previous race still owned the players,
so reset refused to proceed. [Restart](../ports/xbox/native/game/gameplay/gameplay_state_transition.c)
now returns surviving World actors to regular timing and closes the old
player schedule after script cleanup and before resetting the roster.

The native window kept its original 60 FPS wait even at higher settings.
Menus also had no extra draw between updates. [Frame pacing](Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
now follows the selected limit in both paths. Camera samples previously
used row times even when consecutive rows covered different numbers of
physics steps. The camera and rider now use the same step timeline.
CPU checks covered constant relative motion at both physics rates, paused
rate changes and outstanding frame receipts.

## Snow Jam automatic Replay camera

Playback stopped during airborne motion at tick 3,441. The race and
Replay positions agreed at the last two steps. The next recorded step
crosses the boundary of a Replay camera trigger which selects camera
zero. The error was an unsupported operation. The original log did
not record the requested camera, so this is the likely cause.

The Xbox dispatch table sends several selections to the same three
chase camera constructors. The native [camera factory](../ports/xbox/native/game/gameplay/game_view_algorithm.c)
rejected those aliases. Both admission and creation now resolve them,
including the standard chase camera for zero. Failures record the camera
and step. Check the crossing and return from results in an owner run.
Two other Snow Jam triggers request [Look Back and Idle](Implementation%20gaps.md#replay-cameras).
The factory used to reject both. It now admits them, including requests
deferred by a Replay override. Both passed component dispatch and motion
checks. They are separate from the selection-zero crossing.

## World Script player statistics

The Xbox reads distinct statistics for selectors 16 and 17 in calls 50 and
79. The [native queries](../ports/xbox/native/game/scripts/wscript_native_actor.c)
previously checked for metrics and returned zero. They now read the selected
rider’s fields. Reset clears both. [Xbox import](../ports/xbox/native/game/replay/replay_original_player_aux.c)
copies the saved words. [Native Replay](../ports/xbox/native/game/replay/player_replay_aux.c)
uses previously zeroed space in the same fixed-size record and retains earlier
field positions. A CPU check passed reset, native round-trip and both calls
with distinct values. No nonzero writer during live play or immediate script
caller was identified. Computed arguments still need investigation.

## Streaming pause capture

A failed capture could leave color clearing disabled until shutdown. The
[streaming pause owner](../ports/xbox/native/game/gameplay/gameplay_owner.c)
now disables it only after successful allocation, readback, upload, surface
release and unlock. The renderer consumes the flag on the subsequent frame.
A second capture while one is held is refused. Both builds passed. Device
failure and teardown with a real interrupted capture remain unverified.

## Three-step disturbance in flight

At 90 Hz the owner saw a persistent judder during flight and tricks.
The original flight sampler ignores a remainder of 10 ms or less.
With an 11.11 ms player step and 16.67 ms trajectory intervals, the
middle step of each three-step cycle loses 5.56 ms of travel. The next
step catches up. [Flight sampling](Gameplay%20frames.md#airborne-presentation)
now includes that fraction at 90 Hz. The original 60 Hz rule is intact.

## Event presentation gaps

The Xbox event script and results logic run on the original game clock.
The port previously offered independent draws during racing and pause
but lost them before the start gate and after the finish. One owner trace
showed 60.05 and 60.29 draws per second in those phases at a limit of 144.

[Scene presentation](Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
now draws between these updates when a complete scene is available. The
original 60 FPS setting bypasses the new path. The [owner profile](Gameplay%20status.md#independent-timing)
showed extra draws during both phases with no event fallback. During the
[wall intro](Graphics%20presentation.md#starting-wall-draw-cost), extra
draws reused five opponent shadows per view. Intro performance still
fell below the 144 FPS target.

## Missing rider shadows

The owner could see a board shadow without the rider. The original Xbox
capture assigns a strength of 0.3 to the rider. The port sent zero in
the three color channels for every body part. The terrain blend multiplies
the destination by one minus the sampled color, so the body left the
surface unchanged.

[Shadow capture](../ports/xbox/native/game/player/player_manager_draw.c)
now uses the original [rider strength](../ports/xbox/native/game/player/player_shadow.c)
for both regular and sampled poses. Bindings and board flex retain their
mode-dependent value. Both share the [longer projection](Graphics%20presentation.md#rider-shadow-distance).
Check snow contact, high jumps, wall shots and distant opponents in an owner run.

## Lights showing through scenery

On-screen [light markers](../ports/xbox/native/game/gameplay/gameplay_owner.c)
used a previous visibility result to brighten the sprite and bypassed
the scene depth comparison. Even a narrow visible part could light the
entire sprite. The renderer now tests each fragment against the current
scene and uses [scaled coverage](Graphics%20presentation.md#light-visibility)
for the glow. Check partial cover and camera movement past solid objects.

## Audible fireworks without a visible burst

The owner heard the sound but saw no burst. The animated vertex
shader used the emitter's world position as a velocity. This
could send the burst outside the area the camera and culling code expect.
The [particle calculation](Graphics%20presentation.md#animated-particles)
now follows the same trajectory as the bounds. Verify the first ramp
and repeat after a restart.

## Starting wall riders

The owner saw missing riders in Snow Jam and riders tilted into the floor
in Metro City. The initial trace had six loaded riders in both intros. Snow
Jam admitted 634 of 756 rider draws and Metro City admitted all 2,520.
These counts cover visibility decisions. They cannot establish what the
camera actually showed.

The original Xbox script applies course heading about the vertical axis.
The native [rider transform](../ports/xbox/native/game/scripts/player_script_transform.c)
used that heading as roll when applying relative offsets and posing the
rider. It now matches the original axis order and the camera. This keeps
a level starting direction from tipping the rider or pushing a lateral
offset underground. The [intro profile](Riders%20and%20world.md#rider-pose-discrepancies)
can distinguish orientation and pose publication from culling. In a later
owner trace all 3,666 rider observations passed visibility. All 2,508 scripted
samples had an upright axis and a bone snapshot. Confirm both courses visually.

## Loading screens and overlay labels

The [game-state fade](../ports/xbox/native/game/services/game_state_fade_draw.c)
used the menu projection. At 1920 × 1080 it exposed the leftmost 240 pixels
of the previous screen during three fades between My Rules and Snow Jam.
The fade now uses the full frame. Recordings at 60 and 144 FPS limits
showed full coverage. Two short dark intervals remain. The [loading hint](../ports/xbox/native/game/frontend/loading_pre_game.c)
precedes the [course card](../ports/xbox/native/game/frontend/loading_game.c),
then the game fades into the start gate. The card was visible for about
0.4 seconds on this machine. Loading durations and state changes are intact.

## Start gate flags

The [surface effect manager](../ports/xbox/native/game/grid/grid_surface_effect_manager.c)
advanced wind on every update but published each flag mesh on alternating
ticks. Each entry now keeps two successive vertex positions per point.
At 60 FPS the draw takes the latest positions. At higher limits both views
use the same clock sample to interpolate between updates. Each [mesh strip
command](../ports/xbox/native/game/scene/mesh_strip_producer.c) copies
its positions. Original backing selection, colors, texture coordinates,
random draws and Replay data stay with their existing owners.

Matched Snow Jam recordings at 60 FPS showed smoother flag motion. A second
check at a 144 FPS limit used 60 Hz physics. Other courses, Replay restores
and split-screen need live review. Window close still reported a World
retirement error in these sessions.

## Loading background alignment

Two loading pages placed a full background one pixel to the right, so
the renderer treated it as an inset image. The [wide layout](Graphics%20presentation.md#widescreen-layout)
aligns those backgrounds and keeps progress text with its corner art.

The desktop overlay used literal CPU and GPU labels from another system.
The debug launcher builds a private MangoHud configuration for each run
with local hardware names and the overlay frame limiter disabled. It uses
generic labels when identification is ambiguous. Desktop settings stay intact.

## Closing from event selection

Closing the window with the course map visible left the map texture
service busy. Ordinary release schedules the image for removal fourteen
frames later. Shutdown destroyed the renderer before those frames could
run. The [outer process](../ports/xbox/native/game/services/outer_process.c)
now joins pending map reads and retires released images after the final
borrower exits, while the renderer is available. Live reservations still
block cleanup. Two window closes from Metro City selection completed with
no retained owner.

## Menu descriptions and display recovery

The native Settings entry copied its description as a single line across
the main menu divider. The main entry and settings footer now wrap with the
loaded font and measured column width. One isolated menu run showed two
lines in the main column, three in the image quality footer and a clean
return to the original help. Keep saved each rate pair and Revert restored
the previously confirmed pair.

The compositor constrained the window during startup. Display restoration
kept retrying and its old error hid contextual help until Apply. Floating
the window allowed that same process to continue. Recovery now accepts a
valid windowed size after the rollback timeout when the other controls match.
Navigation dismisses completed notices for that generation. The subsequent
widescreen pass adapts the focus bar, guides, value and help widths, input
bounds, footer artwork and main menu gradient. CPU checks covered layout and
pointer mapping at all three supported aspects. Visual verification of these
last changes and live recovery remains open.

## Preserve or investigate

| Behavior | Decision |
| --- | --- |
| Script function-map keys ignore function index | Preserve original key equality/hash behavior |
| Missing course timing produces unsigned/wrapped timeout behavior | Preserve; use the correct authored event/course in production |
| Competition penalty lookup exceeds its five entries | Preserve backed reads; retain the guard beyond real backing |
| AI missing-jump-marker output is unwritten | Correct absence handling under the owner’s documented bug-fix authorization; see Player input below |
| Stream monitor speech names overwrite adjacent fields | Preserve meaningful original effects within established native bounds |
| Original landing normalization can receive zero velocity | Preserve arithmetic; fix missing native production causes, not physics by guess |
| Sound stream-volume gate | Its original clear/set producers and consumer are already connected; the old unconverted-producer comment is stale |
| WScript native 82 | Preserve the empty result: every initialized original mode handler uses a no-op body |
| Final visual terrain detail | Replace the discarded-patch placeholder with the original deferred effect and retained native patch/cache loans. Bound the unchecked original queue at 512 with explicit overflow failure; preserve original eligibility independently of PC geometry presets. Implementation is reviewed, production-title compiled and CPU loan-qualified; visual/runtime parity remains open. See [world detail](Graphics%20presentation.md#world-detail) |
| Morph stream lifetime | Mesh commands previously selected mutable active morph buffers during execution. Producers now sample initialized weights and retain copied computed vertices through actual command retirement. Source review, title/lifecycle builds and CPU numeric lifetime/publication checks passed; authored animation recovery and GPU behavior remain open. See [morph ownership](Gameplay%20frames.md#morph-publications-and-queued-geometry) |
| Skeletal pose lifetime | Primary/secondary drawing previously read mutable pose arrays. Draw now borrows immutable published matrices with per-Scene lifetime identity; allocation failure retains the prior complete pose. Source review, title/lifecycle builds and numeric lifetime checks passed; asset/GPU behavior remains unqualified. See [skeletal poses](Gameplay%20frames.md#retained-skeletal-poses) |
| Queued BoardTrail geometry | Native commands retained mutable Player arrays and rebuilt index banks. Commands now own immutable per-draw geometry/index snapshots; original fade/pass order stays unchanged. Source review and title/lifecycle compilation passed; visual/GPU behavior remains unqualified. See [trail ownership](Gameplay%20frames.md#immutable-trail-commands) |
| Timed Replay buffer reset | The original native reset checked for exactly 80 KiB and rejected the 256 KiB timed working allocation. Reset now admits both known capacities and restores the standard write limit. The isolated input delivery check passed in `.local/context/replay-timed-seek-20261211`. |
| Contacts across owned Player steps | Retail's single latest-contact slot cannot retain several completed native physics steps. Preserve within-step selection and route sealed contacts across riders by actual completed-step/roster receipts with real loans, explicit delivery/cancel and Replay guards. Source review, title/lifecycle compilation and CPU receipt references passed; nonempty callbacks and full world/rate scheduling remain open. See [contact retention](Gameplay%20frames.md#input-observations-and-contact-retention) |
| Native loading source transport | Size CPU result slots from the permitted source-image limit so high-resolution frames survive loading/transition transport; preserve queue ownership and actual allocation failures. See [anti-aliasing](Graphics%20presentation.md#anti-aliasing) |
| Message-center nonzero request | The identified original producer writes zero, reset/consumption writes the sentinel; no nonzero writer was found, so retain admission limits |
| Script observer replacement | Original selection excludes active handlers; do not infer required preemption from a native ownership guard |

## Authorized corrections

- A fixed two-unit movement test would classify a rider moving 135 units per
  second as stuck at 90 Hz and moving at 60 Hz. The timed mode-4 body contact
  uses the original 120-unit-per-second boundary. Its directional relaxation
  also uses the [step duration](Gameplay%20frames.md#explicit-player-step-duration).
  The 60 Hz branch keeps the original arithmetic.

- Normalizing or clamping on every 90 Hz step would apply the original ground
  correction 50 percent more often during continuous contact. The timed path
  retains two correction opportunities per three deadlines. The original path
  applies both filters each frame. Numeric checks passed for cadence, clamp and
  normalization. Grounded trajectories still need qualification.

- Ground suspension, bend and twist rates previously applied elapsed time twice
  at 90 Hz. Stored rates now retain original-frame units. Ground oscillation and
  the side-slip turn increment previously advanced a full frame each step and
  now scale with elapsed time. Static friction uses duration-aware decay on its nonzero
  branch. Original 60 Hz arithmetic, zero clamp and event/RNG boundaries remain.
  Source review, title/lifecycle builds and scoped CPU duration regressions passed;
  actual ground physics remains unqualified. See [gameplay domains](Gameplay%20frames.md#manager-and-moving-world-domains).
- Literal Mission revisions now retain ordered authored controls rather than
  rejecting their non-device input or replacing unread edges with the latest
  row. Real packet-read, held and cancellation ownership remain distinct, with
  Replay substitution preserving owed revisions. Source review passed; actual
  Mission execution remains unqualified. See [input delivery](Controller%20input.md#input-event-delivery-within-physics-steps).

- Timed Source consumption previously published controls without recording its
  completed-row decoder seed. It now uses the same successful, lock-owned seed
  producer as checked legacy consumption. Guarded physics pause/resume follows
  the consumed row timestamp and synchronizes menu input without replaying edges.
  Main review, title/lifecycle builds and scoped CPU clock/input checks passed;
  actual Source/Manager/UI pause/resume remains unqualified.
  [Input delivery](Controller%20input.md#input-event-delivery-within-physics-steps)
  and [Manager domains](Gameplay%20frames.md#manager-and-moving-world-domains) own scope.

- The guarded cross-rate legacy suffix previously refused stale/reset or initial
  zero-step poses. It now composes current geometry without earning a future
  physics step, preserving live geometry proof, discontinuity cuts and pending
  suffix ownership. Main source review, title/lifecycle builds and declared numeric
  pose/state/lifetime checks passed; actual Manager/reset/Script execution is open.
  [Manager domains](Gameplay%20frames.md#manager-and-moving-world-domains) owns scope.

- Retain render interpolation history at actual completed Player steps rather
  than inferring time from Scene publications, which can include weight-only
  changes. Preserve discontinuities and generate separate presentation samples.
  [Pose sampling](Gameplay%20frames.md#completed-physics-pose-history-and-sampling)
  owns implementation and the remaining renderer integration/qualification.
- Distinguish native input failure after a row advances from genuine no-data.
  Retain the consumed outcome, stop the failed Source stream and preserve its
  last complete immutable control publication. Lifecycle receipts keep committed
  initialization/retirement visible alongside later errors. [Input ownership](Controller%20input.md#immutable-controls-for-player-steps)
  records integration and CPU-only qualification limits.
- Give continuous Player integration an explicit owned step duration for the
  requested 90 Hz extension. Keep absolute animation samples separate from
  advancing clocks, retain the original contact prediction grid and distinguish
  direct control durations from stored channel rates. Boost drain and decay
  now have explicit step units; actor/world reactions remain separate. The live
  bind remains 60 Hz; [step duration](Gameplay%20frames.md#explicit-player-step-duration)
  records the adapters and unresolved cross-rate behavior.
- Keep higher-rate physics from repeating legacy decisions or losing Script
  crossings. AI/ground choices have owned frame receipts; BASIC publishes native
  predicate ranges across substeps while its delay/budget/callback order stays
  legacy. Higher-rate AI reconstruction now updates live deterministic controls
  from retained choices instead of replaying stale packets, and publishes output
  only on success. New decisions wait for the next legacy opportunity; jump and
  shove receipts acknowledge actual effects so preemption loses no event and
  later mode reentry repeats none. Cruise preserves its actual turn branch. Shared causal Source
  loans preserve port coherence, baseline edges and real deadline ownership. Original 60 Hz branches remain intact; actual 90 Hz
  admission is still guarded. [Timing](Gameplay%20frames.md#manager-and-moving-world-domains)
  and [input](Controller%20input.md#input-event-delivery-within-physics-steps) own
  the implementation, CPU evidence and remaining qualification limits.
- Use exact rational monotonic deadlines in the native callback and execution
  timer owners as a prerequisite for the requested timing extension. Retain actual
  completion and cancelled polling opportunities separately, preserve bounded
  real input sampling and close borrowed timer/callback owners explicitly.
  [Timing](Gameplay%20frames.md#exact-deadline-ownership) records the intentional
  first-tick/global-debt changes and incomplete gameplay qualification.
- Restore each original control map's own boost expressions. The mistaken
  override moved Default boost from X to LT. The owner's later air layout
  keeps X boost and moves Method to LT. [Controller input](Controller%20input.md#boost-binding)
  covers the full grab swap and qualification.

- Restore the omitted Pause opening instrument through the existing Sound voice
  and monitor path after real pause completion. Preserve exactly-once submission,
  uncertain admission and retirement errors. [Pause](Pause%20and%20return.md#opening-sound)
  owns evidence and audible qualification.
- Use the original scaled bone matrices for the primary skinned mesh palette;
  retain the secondary draw's original unscaled source. This corrects a demonstrated
  source mismatch; [riders/world](Riders%20and%20world.md#rider-pose-discrepancies)
  tracks the reported foot clipping and other unqualified visual effects.
- Remove the original automatic two-update draw restriction from the native loop.
  Retail applies it in authored camera regions or with multiple views, imposing a
  nominal 30 Hz draw cadence despite 60 Hz updates. The owner requests its removal;
  the port now attempts a draw after any consumed update, retaining real renderer
  readiness, declines, simulation timing and failure handling. Controlled Metro
  profiling confirms policy activation and about 30→59.9 FPS in the affected region.
  See [performance evidence](Graphics%20presentation.md#metro-city-performance-evidence).
- Batch ordered lens-flare visibility draws through the native packet owner.
  Per-query synchronous submissions and surface requests dominate Metro City's
  late slowdown. Each query retains its actual count and next-frame consumer;
  completed prefixes, errors, slot reuse and resource retirement remain explicit.
  [Graphics presentation](Graphics%20presentation.md#metro-city-performance-evidence)
  owns evidence and qualification limits.
- Resolve real world-object tint in the common lit patch producer. The native
  static-only lookup left actor/crowd/sky callers without backing and a stale crowd
  guard rejected the same operation. Preserve the drawn clone's own definition
  index and retained source ancestry; queued commands copy the resulting lighting.
  [Riders/world](Riders%20and%20world.md#world-object-tint) owns qualification.
- Route Autoload through the existing original save-context draw contract rather
  than its obsolete unconditional gameplay graphics refusal. Preserve engine/game
  ownership and disconnect-mask admission; [UI lifetime](UI%20lifetime.md#autoload-draw-integration)
  records the integration limit.
- Preserve maximum measured radio-banner width while accumulating every row's
  height. A missed original stack adjustment made the port overwrite width with
  artist height and omit a row from total height. Original dynamic sizing now feeds
  the existing background strips. [HUD/frontend](HUD%20and%20frontend.md#radio-banner-sizing)
  owns the correction and acceptance limits.
- Restore original Script music-beat deferral, active-event channel retirement and
  camera/transition completion. The native metadata and active-channel guards
  rejected behavior whose Sound/camera/transition dependencies now exist. Use real
  playback and source weights/order; retain capture-backing and absent-owner guards.
  [Gameplay frames](Gameplay%20frames.md#script-event-coordination) owns the contract.
- Preserve both original particle lifetime constants and the distinction
  between launch position and velocity. See [Snow Jam fireworks](#audible-fireworks-without-a-visible-burst).
- Apply the original track-length rejection before the empty-segment guard in
  ordinary reselection and non-icon recovery. This safely skips candidates that
  cannot provide nearest coordinates. The icon branch remains guarded; no
  replacement path or coordinates are fabricated. See [riders/world](Riders%20and%20world.md#track-candidate-admission).
- Keep the SDL window through native presenter resizing. Replacing it discarded
  window-manager placement and the event owner cancelled later same-window facts.
  The connected continuation now retains actual partial GPU cleanup/construction,
  keeps the binding and queued facts, and allows minimize/restore/shutdown. See
  [graphics presentation](Graphics%20presentation.md#artifact-evidence) for limits.
- Replace scene-sized nearby-query scratch allocations with the original result
  capacities, retaining traversal, validation, order and reader ownership. This
  removes ordinary whole-tree counting and allocation failures caused solely by
  oversized temporary backing. Mesh normalization also retains exact integer RNE
  while avoiding repeated shifts. [Graphics presentation](Graphics%20presentation.md#cpu-performance)
  owns qualification; no gameplay FPS gain is inferred from these source changes.
- Avoid redundant native inexact-exception library calls only when the actual
  glibc x86 x87 state already has the required flag and no pending unmasked
  exception. The prior calls were numerically correct but dominate sampled CPU
  work in the captured Snow Jam interval. Arithmetic and observable exception
  behavior are preserved; [graphics presentation](Graphics%20presentation.md#cpu-performance)
  owns the implementation, qualification and remaining performance limits.
- Read live game-mode category for Career challenge construction, requests and
  failures, including return from Replay. The native gates incorrectly read a
  separately copied character snapshot; the original reads the live mode. Keep
  queued prompt ownership until UI context registration succeeds. These connected
  corrections are source-reviewed and production-title compiled; the reported floating
  tip and missing event intro are not yet established as fixed.
- Restore the original shared first-channel base for looping stereo Microtalk
  byte offsets. Per-channel bases rejected the authentic Metro City Sewer bank
  before its event voice could start. Failed acquisition now retains any voice
  that cleanup could not release and preserves its separate cleanup error.
- Restore rider-effect flag argument order at scene submission. The previous
  reversal assigned trick-boost special raster to the wrong mesh groups.
- Store special unlock item values and accessory markers in reward columns 8/9.
  Separate native arrays previously hid those real results from the original
  count/list consumers. Native finish/results contexts consume those rows and
  real mode/record data; closed result screens reset activation state before reuse.

The audio-loop, rider-effect and reward corrections are source-reviewed,
integrated and production-title compiled.
Saved original-code/media evidence is indexed in ignored local context;
no new game launch or visual acceptance is claimed.

- Preserve native frame cancellation through actual Manager/state/WScript children
  and retain separate operation/cleanup failures. The prior aggregate could clear
  live nearby-query loans, lose consumed errors across later waits or wait in state
  teardown before visiting the frame borrower that releases it. Real reset abort
  must not re-enter reset effects, and State2 native abort must not execute normal
  exit startup work. Successful production phase/tick order remains intact. The
  expanded source snapshot is integrated; connected runtime qualification remains
  open.
  Player resource and animation retirement now carry actual consumption separately
  from errors returned after release. Partial-batch cleanup retains its real
  Manager slot authority. Player close retires Script leave before marking the
  Player closed: leave can perform a genuine reset using its still-owned services,
  so the previous early close flag could reject that required callback. Scene
  retirement now closes new borrower admission before removing its first texture;
  previously a partial release could still admit a new Player draw.

- Initialize Replay checkpoint masks at construction/reset; explicitly approved.
- Restore a serialized absent Player path as an actual null path in NativeV1. The
  original writer emits `-1`; its reader formed a pointer before the path table.
  Other invalid IDs fail, and foreign native paths cannot serialize as absence.
- Capture and restore actual fade timing, terminal action and part matrices in
  NativeV1 Replay frames; approved 2026-12-03. The original payload omitted these
  fields and restored uninitialized values that could remove or replace actors.
  Original file Playback compatibility is a separate responsibility.
- Replace deforming-actor fixed scratch and wrapped triangle indices with native
  count-sized storage and real collision partitions. The original default actor
  already exceeds its uninitialized partition boundary. Restore rebuilds this
  storage; sizes beyond the renderer’s actual index format fail explicitly.
  Original motion arithmetic and contact order remain unchanged. Unverified.
- Dispatch Player camera reset through the actual selected native controller.
  Manual uses selection one, and Script shares the original common reset method;
  the prior native implementation rejected both. Script overlap now uses the real
  weighted eye/target pose before publishing orientation. Source work is unverified.
- Admit the full existing relative-frame and Script-value contracts in cameras.
  The prior native camera gate rejected supported frames and nonscalar locals;
  original camera readers consume their actual value word. Native count words
  retain their bits when read as float, matching that behavior. Unverified.
- Resume the remainder of a suspended Save UI update once, after its real menu
  action completes. Body-only waits retain no controller and do not repeat input
  callbacks. Popup abort retires completed notification work after parent I/O joins;
  completed cleanup errors consume their actual child and preserve the first error.
- Preserve consumed cleanup errors across later module/simulation waits. State5
  records actual Script loans even when acquisition reports a later unlock error,
  and distinguishes retained from consumed releases through normal exit and abort.
  Interrupted Script-list initialization restores its saved Player selection before
  clearing the initialization cursor. Integrated source remains unverified.
- Preserve the frontend provider when opening Profile. Original commits the
  controller without changing providers; the prior native callback selected the
  race provider and disabled full rider/controller commits. Restore original
  setup capture/model/audio order, unavailable-variant presentation and keyboard
  registration order. Retain partial keyboard admission, initial screen events,
  screen-open errors and child ownership through failure and retirement. Complete
  session-zero first-use course selection before the real pre-game transfer.
  [Frontend selection](Frontend%20selection.md) records the original contracts
  and remaining dependencies. Integrated source work remains unverified.
- Write the DebugMenu profile toggle's inverse course bit to actual profile
  progress. The prior native implementation changed a separate selection-flags
  field, leaving first-use career admission unchanged. The original getter/setter
  and native save mapping establish the correct owner. Integrated, unverified.
- Retire Replay write ownership in the manager and context together. The prior
  native cancellation consumed device work but left the manager claiming it,
  preventing later cleanup. Saved Playback now retains a roster-bound file loan
  from actual branch admission through publication or abort; the prior raw view
  could be replaced during pending construction or survive a failed admitted load.
  Integrated, unverified; actual errors and ordinary save selection remain intact.
- Advance the locked Surface row through its actual generated base vertices.
  The original repeatedly overwrote the first output and left eight vertices
  unwritten. Preserve null Surface members safely through restore/draw/removal,
  and retain actual member ownership after failed or declined actor construction.
  These fixes are integrated, unverified; geometry and randomness use real owners.
- Accumulate course-reset losses in the actual contact-cost statistic. The native
  implementation incorrectly added them to wipeout cost; original course reset
  and wipeout use separate accumulators. Original Player file imports decode their
  real field layouts before native publication, preserving the saved value bits.
- Preserve shared Script function identity across native save/load and reentry.
  Native file schema two records actual identity groups, retaining real metadata
  or copied-code backing through every owner. Schema-one reading keeps its prior
  layout; Original decoding is separate. Export/import bind only the actual
  current metadata and VM identity. The prior native format could split equal
  function keys or bind a retained old allocation. Integrated, unverified.
- Size per-part collision scratch from the real query’s remaining capacity.
  The native scratch previously stopped at 64 contacts even for the original
  128-contact caller. Actual outer limits, contact order and allocation failures
  remain intact. Integrated source remains unverified.
- Retire actual Surface, Crowd and effect memberships before their clone-producing
  actors. Restore parses their real payloads and performs initialization at the
  original random-number positions, then adopts object loans after clone creation.
  Cancellation releases partial and committed memberships, retaining real waits
  and errors. The prior ordering could wait forever or reject valid clone IDs.
  Actor suffixes complete in saved order after real clone creation, preserving
  particle randomness. Source remains unverified.
- Admit a produced clone whose actor link is inherited from its producer when
  binding a restored actor. The original reader binds the supplied actor; the
  prior native guard treated the inherited drawing link as an incumbent owner.
  Native restoration still rejects an actual actor bound to that same object.
  Basic/Class4/Class14 and the remaining simple/deform families are integrated,
  unverified. Rail joins are integrated. Plain object lookup now
  preserves captured flags; only genuine named allocation sets allocation flags.
- Texture and impulse attachments retain the actual referenced object through
  normal construction, Replay and shutdown. Their previous raw pointers could
  survive clone retirement. Release these synchronous borrowers before clone
  controllers so valid mutual references can retire; Basic, Class4, Class14
  and Class0 joins are integrated. Source remains unverified.
- Preserve real Script replacement decisions and wrapper targets. Refuse before
  retirement when replacing a producer or controller would invalidate the active
  Script collision object; original callbacks still read that object afterward.
  The original also frees selected own-clone storage before replacement. These
  proven stale-reference cases return a terminal dependency error with the old
  resources retained. Genuine no-ops and independent replacement remain intact.
- Rails resolve their actual World/pool objects and retain Float node references
  through their real lifetime. Spring preserves numeric attachment words without
  inventing persistent references. Real Script Rail producers and original unit
  conversion are integrated with construction, restore, update, save and cleanup;
  retained construction errors preserve their primary cause. Unverified.
- After a contact callback and its cooldown finish, retain the genuine historical
  clone and actor allocations while allowing their controller to retire. Published
  contact/impact fields and collision definitions remain intact until their original
  clear. Active or undelivered callbacks keep query protection. Previously even a
  completed publication blocked later replacement; dropping its pointer or loan
  early would instead lose Source state or leave dangling data. Replacement also
  protects other Players’ undelivered publications before producer mutation.
  Integrated source remains unverified.
- Nearby caches protect live readers, then retain genuine clone/actor allocations
  after physics finishes. Before reuse they reacquire actual query ownership or
  refresh stale spatial data and reselect real lights. Historical caches no longer
  block later Script replacement; future readers still prevent unsafe retirement.
  Load, reset, Replay refresh, abort and close use the same native contract.
- Successful actor, clone, Rail and spline retirement consumes obsolete base/source
  query ownership while retained allocations preserve real historical backing.
  Failed cleanup keeps its owners. Frame callbacks stop using consumed actors,
  and spline attachment resolves the selected actor’s actual bound base object.
  Source order and serialized identities remain intact. Integrated, unverified.
- Keep real callback traversal cursors valid when Script retires an actor.
  Original update prefetches its successor and can later invoke freed storage.
  Actual detach now advances every affected cursor before freeing that node;
  current actors retain their genuine allocation through the callback. Update
  keeps original prefetch order; spatial/draw retain their post-callback order.
  Whole shutdown waits for active traversals. Integrated, unverified.
- Mark a clone retired only after actual pool ownership is consumed. Retained
  historical allocations cannot accept new query or property loans after closure,
  and property release never bypasses their real clone destructor. Detached World
  property objects retain their existing independent Sound ownership. Unverified.
- Preserve original narrow text conversion in character selection and Setup.
  Prior labels zero-extended high bytes and skipped state changes for overlong
  names. Setters now sign-extend actual bytes, clear localization and update flags
  before the original length guard, retaining existing backing on rejection.
  Wide text allocation and failures remain intact. Integrated, unverified.
- Carry the exact collision definition from contact publication into Roller
  ownership. Retain it independently of a replaceable live material, and invalidate
  weak triangle hints when their real patches retire. Roller reset preserves its
  elapsed lifetime, matching original repeated-impact behavior. Correct the native
  impulse reader to consume its captured active byte and all following fields.
  Tree leaf queries now return actual intersection outputs; the original empty
  mask branch reported success without writing them. Integrated, unverified.
- Retain the exact collision definitions captured by Replay frames and native
  schema-three files. Streaming may replace live materials without invalidating
  saved bodies. Cache entries distinguish actual tree backing as well as selector;
  paired queries pin both buffers until traversal ends. The prior selector-only
  cache could conflate bodies or evict its first input while resolving the second.
  Original bank sizes remain intact. Integrated source remains unverified.
- Retire deep Script maps without recursion or teardown allocation. Replay map
  traversal uses actual storage limits and rejects ancestor cycles that have no
  finite serialized form. Correct the original collision-chain deletion that
  freed a still-linked tail: retire only the removed node and preserve its tail.
  Original import requires real sections and unambiguous mission/program backing.
  Integrated, unverified; map equality and Source self-assignment stay preserved.
- Size Script filter candidate storage from the decoded group count. Original
  allocates fixed scratch while iterating the full file count; the prior native
  code rejected larger groups. The native correction preserves signed usage
  ranking, authored order and one RNG draw for each nonempty eligible set,
  including a single candidate. Invalid counts and allocation failures remain
  real errors. [Script selection](../ports/xbox/native/game/scripts/script_course.c)
  changes are unverified; observed asset sizes do not narrow the file contract.
- Preserve the original transport queue prefetch branch. The prior native append
  could poll and pause an active head when a next context was already prefetched.
  Ordinary and prechecked appends now retain the original prefetch arm through
  actual waits before checking the real Script or movie head. Queue selection,
  cancellation and reuse keep their existing owners. Integrated, unverified.
- Route loading from the real session/category/special selection: ordinary career
  uses controls, special/Lodge uses its own screen, and quickplay/multiplayer use
  actual course/rider pictures. Clear the special flag after the allocation attempt,
  including failure, while retaining the first constructor error. Multiplayer rank
  and skills use live mapped characters and actual frontend rule flags; requested
  refresh runs even without a percent label. Integrated, unverified.
- Preserve normal quickplay and multiplayer return to the frontend. The prior
  native loader rejected those retained sessions and lacked their statistics
  context. Real completed-mode state now selects the authored statistics or
  hints, with actual result/profile/time owners and snapshot portraits. Pending
  workers retain their resources through retirement. Integrated, unverified.
- Let retained Replay loads use the original frontend game-start dispatch.
  The prior factory admitted quickplay only, rejecting unchanged career/multiplayer
  selections in real saved state. The normal loading/roster owners now receive
  those selections. Separate alternate-mode guards remain intact. Unverified.
- Draw the real selected Human, Computer, actor and Mission roster in original
  pass order. The prior native renderer rejected every non-Human roster, including
  valid disabled/loading actors. Native anger icons, single-Human pulse eligibility
  and actual override collision bounds now back those variants. Integrated and
  independently reviewed; runtime verification remains open.
- Release queued patch-model loans after their actual successful command finishes.
  Previously they survived until command-tree disposal and could block World
  shutdown after drawing completed. Failed/unexecuted commands retain real loans;
  normal frame/drain order and GPU ownership stay intact. Integrated, unverified.
- Retire current, queued and partially constructed process states through their
  actual typed cleanup. Frontend unload releases its scene, palette and audio;
  AltFrontend uses its genuine destructor. Real workers must finish first, and
  consumed errors survive later waits. Title entry now shares this native owner;
  an initialized alternate frontend is no longer refused solely by publication.
  Actual caller joins are integrated and reviewed; source is unverified.
- Preserve the first consumed cleanup error from every title state retirement.
  Previously some frontend, loading and queued-module destructors only logged
  errors after freeing their owners, allowing host cancellation to hide a real
  cleanup failure. Consumed pointers stay cleared; live owners retain their retry
  contract and existing primary/save errors keep precedence. Unverified.
- Correct the Sky queue reuse aliases and mission-list link corruption; explicitly
  approved, including their affected streaming/mission behavior.
- Normalize proven-unused serialized allocator lanes without changing meaningful
  Script identity, fields or saved-data consumers.
- Correct proven non-gameplay ownership, cleanup, audio/UI and memory-safety defects.

Existing native corrections also cover Sound resume/retirement, first-error
preservation, aliased Player fields, Replay query/Script loan retirement and typed
controller ownership. Native Replay storage now validates actual buffer/dictionary
bounds, handles empty lists and preserves owned frames if metadata retirement fails.
These source changes remain unverified until the integrated readiness checkpoint.
Each correction remains qualified only by its recorded evidence.

This is a behavior/policy summary, not a complete bug inventory or completion list.
The full original analysis is preserved in the recovery archive and baseline Git
commit. [Evidence](Evidence.md) links the detailed records. Do not reinterpret an
old component-closure exception as permission to omit a production dependency.

- Native host window resizing previously retained failed presenter recreation but
  supplied no automatic usable previous-size restoration. The host extension now
  owns rollback through actual SDL/Vulkan cleanup and recreation, distinguishes
  explicit requests from observed resize facts and preserves operation/recovery
  errors. Startup saved-size fallback also joins partial owners before retry.
  This is port-host recovery behavior; original Xbox display/game timing is not
  changed. Source-reviewed and production-title compiled; runtime unqualified. See
  [Settings foundation](Graphics%20presentation.md#settings-foundation).

- The native Settings extension now stages window output changes and confirms
  them through a 15-second host-monotonic Keep/Revert flow after a real defined
  presentation. Timeout/Back restore the confirmed extent; late decisions cannot
  save rejected settings. Actual close while minimized/resizing wakes Source and
  retains native cleanup without dropping queued facts. Controller UI/source
  integrated and reviewed; production-title compiled, runtime unqualified. Original
  simulation/media timing is unchanged. See [Settings confirmation](Graphics%20presentation.md#settings-confirmation-and-ui).

- Host display changes previously covered window extents only and assumed logical
  window sizes matched Vulkan drawable pixels. The native extension now validates
  actual monitor/mode tuples, observes physical drawable size and restores a prior
  mode or supported visible fallback through real cleanup. Pending fallback keeps
  its observed-event owner; successful recovery clears active error status while
  retaining earlier diagnostics. Version-1 preferences migrate only in memory until
  Keep. This requested host behavior leaves Xbox simulation/media unchanged.
  Connected source-reviewed and production-title compiled; runtime qualification
  remains open. See [Settings foundation](Graphics%20presentation.md#settings-foundation).

- Host presentation was fixed to FIFO. The requested VSync extension now uses
  actual surface capabilities and exact presentation modes through the existing
  confirmed transaction, including rollback and version-3 host preferences.
  Versions 1 and 2 migrate in memory with FIFO; only Keep persists changes.
  Output device-limit validation previously ran before device initialization and
  could reject first startup using zero limits. It now follows actual physical-
  device initialization and retains partial creation for cleanup on refusal.
  These host changes are source-reviewed and production-title compiled; runtime
  acceptance remains pending. Original simulation/media clocks stay unchanged. See
  [live VSync](Graphics%20presentation.md#live-vsync-selection).

- The port's default renderer previously accepted only original and 2× extents,
  used an integer default-scale classification and destroyed targets before reset
  allocation. Independent render resolution now prepares replacement backing first,
  keeps both original owner slots stable, rebinds through a real Source frame
  boundary and restores prior targets on failure. Scissors, loading, capture UVs
  and stream-pause crops use actual dimensions; original 1×/2× mapping is retained.
  Both new color images and depth/stencil receive real initialization clears.
  Callback unbind and pending-clear retries retain their actual cleanup ownership.
  Version 4 keeps render extent separate from output and migrates v1–v3 in memory.
  Source-reviewed and production-title compiled; runtime acceptance remains pending. No game clock
  or wider projection changes. See [render resolution](Graphics%20presentation.md#independent-render-resolution).

- The renderer previously guarded default targets to 4:3 and UI placement assumed
  a fixed canvas. Explicit 16:10/16:9 projection, queued layout roles, adaptive HUD
  and original-aspect movie bars are integrated. Saved-resolution startup required
  genuine acknowledged-frame retirement while the resize gate is active. Independent root anchoring separated authored UI compositions. The repair keeps
  those compositions coherent and replaces the oversized confirmation-skin Video page
  with native Options
  artwork and owned rows/focus/footer, corrects swapped direction slots and retains
  render-height intent across aspect cycling. Shared gradients and the animated PDA
  backdrop/frame receive full-width coverage. Per-view tint covers the actual frame.
  Revert/timeout now publish the verified restored edited values; previously rejected
  choices could remain displayed. The rebuilt page has real 1080p navigation,
  render-change/timeout and subsequent no-change Keep/Back/reopen evidence. Final captures
  verify full-width title/character fades and repaired settled PDA background/frame;
  ordinary close passed. These finite results do not establish whole-UI acceptance. Broader mode/failure/split/Replay/movie variants remain
  open. Original simulation/media clocks are unchanged. See
  [widescreen layout](Graphics%20presentation.md#widescreen-layout).

- The course-position indicator retained its original viewport while rank and speed
  moved to widescreen anchors. It now consumes the adapted draw scope and updates
  its complete shared geometry; wide single-player spacing is compacted. Existing
  disabled/reset behavior, font ownership and course-state history remain intact.
  Source review, production-title compilation and finite 1080p alignment/ordinary
  close passed. Broader variants remain open in [HUD layout](HUD%20and%20frontend.md#widescreen-course-indicator).

The owner reports that entering fullscreen restored progress after the latest
windowed stall, and requests MSAA reintegration. This supports a presentation or
resize dependency; visible tiling is not established as its cause. The same stalls
occurred with the prior successful executable and AA Off. Saved low CPU/GPU
activity and close-time cancellation do not identify the initiating blocker.

The source-resize wait cycle has an isolated repair: already-admitted display
work can complete while the resize gate is held, without admitting new work.
Sustained restore waits log their real phase and state. MSAA reintegration retains
both changes; source review and optimized Debug production compilation passed. No new
agent game run is authorized. MSAA runtime acceptance, remaining windowed stalls,
Snow Jam finish failure and final ice-tunnel slowdown remain open. See
[presentation](Graphics%20presentation.md#anti-aliasing).

The optional simulation profiler used the updates-since-draw counter for periodic
logging, although scene drawing resets that counter. Normal gameplay therefore
could emit no periodic stage rows. Sampling now uses the existing monotonic clock
once a second, retaining slow/error rows and actual call completion. The fix is
source-reviewed, production-title compiled and its emission was exercised in the
subsequent requested frame time-series capture. It changes diagnostics only. See [timing](Graphics%20presentation.md#optional-detailed-timing).

## Native cancellation and shutdown

Interrupted native operations now retain their real children until retirement
completes. Earlier operation failures and new cleanup failures travel separately;
a completed stop can report an error while still allowing allocation destruction.
UI retirement retains the exact child after it leaves the context list. Replay
cancellation releases refresh queries and camera operations before incoming actors.
Module cancellation joins WScript before UI that depends on those Script owners.
Known graphics-host-close frame cancellations now retain their origin through
module/process retirement. Only the matching duplicate is filtered at the title;
independent operation and cleanup failures remain reportable. The final ordinary
close passed; exact canceled-draw branch qualification remains open.

File workers reject self-join before locking; pending requests retain their buffers.
Consumed close and unlock errors survive later waits. MIDI unregister removes its
actual callback even after backend configuration ends. Music and pause cancellation
respect the admitted caller, including refusal while another caller owns the work.
These native lifetime corrections preserve game progression and original inputs;
the combined integration checkpoint records their verification limits.

The integrated source builds. Movie startup and frontend menu progression now
pass the actual title; full Replay acceptance remains open. Normal frontend
window-close acceptance is recorded below.

Movie retirement previously pumped the real Source file callbacks while joining
stream cancellation and CLOSE. Integration replaced that wait with a blocking
stream join and both fresh callers failed before frontend entry. The repair restores
callback-driven waiting, retains explicit orphan-request consumption and keeps
operation failures separate from cleanup failures. Actual title movie playback,
skip and later frontend entry now pass.

Frontend rider setup uses a one-shot animation whose genuine completion selects
the normal character idle animation. The native frontend updater previously
rejected that authored update/completion pair. It now advances the original clip,
processes its real completion event and selects idle through the live catalog,
character mask and shared RNG, preserving the outgoing fade.

Sequence callbacks now defer while a published direct stream has an actual native
registry continuation. They cannot query or advance Sequence work against a stream
being reset or removed during a real file wait. Playback clocks and completion
remain with their existing owners; ordinary callbacks resume after the owner joins.

Map visibility previously searched the decorative template for panels actually
owned by the main Map graph. Original context helpers search every attached screen.
The native lookup now preserves that contract for map stages, info, confirmation,
indicators and frontend admission. Actual title Peak/Mode/Event navigation, Back
and reopening now render separate panels; gameplay-map qualification remains open.

Render commands previously replaced originating graphics cancellation with a generic
failure. They now use the existing first-error-preserving renderer failure owner.
A second shutdown defect dropped a file request's retirement receipt when its real
callback consumed it during a wait. The wait now publishes that actual retirement,
without treating it as an unconsumed completed request or clearing real errors.
The actual title passes normal window close after frontend navigation and My Rules:
all owners retire and the process exits successfully. These corrections are in
production and reversible in Git; broader gameplay/Replay shutdown remains open.

My Rules confirmation previously treated the selected row as a menu, rejecting
Continue before event loading. Original notifications pass the row pair and inspect
its second child’s rule command. The production handler now follows that contract:
Continue launches the selected event; A on a rule remains in the screen. Back,
selector changes and help retain their separate existing handlers. Actual title
confirmation now reaches module activation. Original menu, pair and rule-handler
evidence stays local; [gameplay status](Gameplay%20status.md) owns runtime limits.

Computer-roster construction used Source-only character-state borrows during
allocation and tuning on the loader worker. Both now use the existing synchronous
service rendezvous, preserving actual loaded owners, validation and errors. Ordinary
Source callers remain direct. Construction, selection publication, partial abort,
load/reset and shutdown were reviewed together. Single Event allocation/loading
passes; broader variants and complete lifecycle qualification remain open.

Gameplay Sound startup retained an obsolete category restriction despite its native
query, reset and rider-sound backing. Original startup applies these owners across
game categories. Native admission now preserves that shared contract, choosing
startup music and course-announcement speech by the original session conditions.
Actual Sound capabilities, partial failures and cancellation remain with their
existing owners. Normal Race activation reaches the real pre-event scene.
[Gameplay status](Gameplay%20status.md) records later play and remaining defects.

Countdown entry/update retained category guards from earlier component coverage,
rejecting Race after the real intro skip. Original entry uses the same countdown
for categories outside its immediate-transition cases. Native entry/update now use
that shared contract, including immediate transitions for categories four through
six and retained category/session consistency. Countdown cue conversion preserves
the original integer-to-float rounding across the full signed timer range. Real
Manager ticks, Script start-light/gate calls, Replay and Sound owners remain required.

Gameplay frame repairs restore original Replay/optional-input/camera gating and
empty-roster ordering. Native Script phase-end waits now retain their real Sound
child; operation errors survive frame release. [Gameplay frames](Gameplay%20frames.md)
records the original contracts, defects, resulting behavior and evidence limits.
The production title compiles; runtime behavior remains unverified and no gameplay
error closure is claimed.

[Rider loading](Rider%20loading.md) retains unfinished resets, typed asset-close
waits and actual file/attachment/decode failures through retirement. Incremental
loading/reset/frame services use the real module-owned roster context. Mission
construction defers its original null-Scene scale call until actual Scene creation;
update selection and Focus follow the original branches. Script reset requires
its exact owning Manager frame operation. These source repairs do not establish
the recorded career busy failure's cause or resolution. Roster/prefix teardown
now joins typed child outcomes before consumption; failed file statuses survive
cancellation, and voluntary close does not synthesize a startup error.

CourseInput now follows the original completed-missing-file decline and consumes
playback/recording frames before deciding whether simulation is blocked. Native
previously required a payload for readiness and blocked all frames in those modes.
[Course input](Course%20input.md) owns the contracts, lifecycle repairs and remaining
producer/qualification limits. These source changes do not resolve the recorded
normal gameplay error by themselves.

Terrain queue ownership now ends at actual submission or explicit cancellation,
while generated commands keep their own range loans. Streaming retirement now
recognizes pending entries and last-owner draw readers; requests during partial
cleanup reload after retirement rather than reviving missing resources. World
detach releases its retained normal table. [Terrain rendering](Terrain%20rendering.md)
records the defect, native ownership contract and qualification limits. No visible
geometry or recorded gameplay-error closure is claimed.

Gameplay speech now uses separate reset receipts across course entry, pause,
announcements and deferred cues. Native waits retain the interrupted action and
voice-update stage instead of failing busy or repeating dispatch. The original
announcement priority chain replaces an extra native cue case. [Gameplay speech](Gameplay%20speech.md)
records the original behavior, ownership corrections and remaining qualification.
Empty deferred dispatch now declines before gameplay-owner admission, correcting
the frontend `ENODATA` exposed by the resumed title run.

UI allocation retirement now retains a context after an unconsumed destructor,
blocks republication and keeps teardown attached to the actual owner. The normal
and transition constructors initialize native continuation metadata, including
fields previously left indeterminate in transition allocations. [UI lifetime](UI%20lifetime.md)
records the defect and retry/shutdown contract. [Replay UI](Replay%20UI.md) also
restores the original saved-playback HUD variant, dispatches its concrete retirement,
clears the weak HUD pointer and checks its actual owned popup-stack depth.

Wake emission originally reads its real zero offset from process backing. Native
production supplied the other borrowed inputs but left that pointer unset, causing
`EINVAL` when an actual rider first emitted. The frame caller now borrows the World
zero vector; the real route now reaches racing beyond that stop.
[Gameplay frames](Gameplay%20frames.md) records the qualification limits.

Special reset invokes the real Human-readiness traversal during populated loading.
Native rejected that owning reset as busy. [Rider loading](Rider%20loading.md) now
admits the precise reset/Script-leave owner and joins all Human scopes before
cancellation releases their published slots. Runtime qualification remains open.

The populated loader now distinguishes a typed unfinished Player reset from a
synchronous service refusal. It previously inferred a wait from any retained
parent cursor. [Rider loading](Rider%20loading.md) records ownership and limits.
The title also reports its retained MAIN graphics cause before generic Source
presentation-abort reporting can hide it; [graphics presentation](Graphics%20presentation.md)
remains unresolved.

Captured output preparation now retains its actual snapshot copy and partial image
loan across a fence timeout. Native previously published that wait as a failure and
blocked the required retry. [Graphics presentation](Graphics%20presentation.md) owns
image/queue readiness, failed-copy retirement and abort/reuse; the recorded MAIN
cause remains unattributed.

Roster shutdown now consumes completed quiescence failures, accounts for Mission
loans, joins all Player scopes before destruction and continues after synchronous
record failures. Phase preflight no longer strands an unowned cancellation.
[Rider loading](Rider%20loading.md) records the contract and qualification limits.

Motorless gameplay rumble now reports unavailable without creating a nonexistent
uncertain effect that kills MAIN input dispatch. Typed input retirement preserves
actual token consumption and separate cleanup failures, including failed open,
background quiescence and sampling/refresh races. [Controller input](Controller%20input.md)
owns the full native contract and runtime qualification limits.

## Player input

The Original AI landing reader uses an unwritten marker flag when its actual
path query finds no jump marker. The port previously returned `ENOTSUP` for that
case. Under the owner's documented bug-fix authorization, an absent marker now
clears only the marker-dependent special flag and takes the existing no-marker
landing branch. It does not create a marker, jump action, speed or endpoint.
The shared query returns explicit presence; all cruise, jump, avoid/chase and
landing callers consume flags only from a completed hit. Authored hits retain
their original packed fields, speed, positions and random-number order.
This is a deliberate correction of undefined Original behavior, not reconstruction
of a known stack byte. Source-reviewed and production title compiled; runtime qualification pending.

The Original Player input dispatcher reads the actual virtual packet before
selecting a consumer and returns without a consumer for submodes beyond its table.
The port's earlier admission guard rejected those values before the read, including
the constructor's initial submode. Native dispatch now preserves the read and
decline order. Read failures remain errors; reporting distinguishes them from
consumer failures and names the actual Player selection and physics submode.
The latest captured NPC stop remains unattributed between its possible child paths.

The Xbox computer reader clears the packet and updates its target before
dispatch. The 90 Hz [computer input reader](../ports/xbox/native/game/player/player_computer_input.c)
could reject the empty packet in the initial submode or when a held decision
crossed into an undispatched submode. It now preserves the empty packet
through encoding and playback comparison. Unknown packet bits still fail.
The isolated AI check passed for empty packets and invalid bits.
The older Snow Jam input failure predates this code.

Shutdown previously folded GameModule and worker-manager operation errors into a
single result, which title retirement could report as cleanup failure. Native
retirement now preserves independent operation and cleanup outcomes before freeing
their owners and through pending retries. Actual callback/timer failures remain
operation errors; actor-service and timer/worker destruction failures remain separate.
Actor-close refusal for live borrowers stays pending without becoming a permanent
cleanup error. Actual pthread destruction failure retains the manager and its
per-resource progress, allowing retry without destroying a consumed object twice.
Input-owner close also retains failed mutex destruction; completed MAIN lifecycle
work stays consumed across Source wait failure. Outer/title retain its real error.
Legacy aggregate callers remain supported. Source-reviewed and compiled; runtime qualification
of failure/cancel/reuse variants remains open.

## Pause and return

Unused Pause rows previously changed visibility without disabling selection. The
Original applies both operations; native configuration now follows that contract.
The additional authored Pause variant and unread-mail pulse use their real command
table and live profile result flags. The observed hat input does not establish
which defect affected that run.

The Original profile constructor cumulatively shifts an already numeric controller
slot, mapping the four slots to only two outputs. The authorized correction uses
the actual slot to select the rider. Save-before-quit retains its real initiating
slot across deferred callbacks, where the UI's temporary controller field is absent.

Replay stop and begin previously lacked distinct caller identity and exact wait
receipts. UI actions could fail on an actual child wait or cancel another retained
timeline. [Pause and return](Pause%20and%20return.md) owns the new caller-bound
continuations, checked cancellation, HUD ready receipt and dependency work.
Source reviewed and production-title compiled; no runtime closure is claimed.

Native cloned objects copy their source actor pointer and acquire real reader
loans. Sound positions and WorldAudio collision selection could keep those loans
while controller destruction waited for them, with ordinary updates suspended.
Retirement now joins the exact Sound records and failed Script requests, removes
only the retiring object's audio selection/cache references and clears its copied
actor pointer before releasing the retained allocation. Unrelated live selections
keep their order and state. This corrects a native lifetime cycle; it does not
fabricate a completed sound or discard a live reader.
Focus also releases only the retiring clone's queued references before destruction,
instead of waiting for the later category-wide removal stage.

Actor retirement previously returned only one error through several callers.
Operation and cleanup errors now remain separate through actor sweeps, Avalanche,
effect buckets, category/section release and registry shutdown. Completed children
advance their caller even when carrying errors; cancellation retains unfinished
children. Menu callback failure is terminal even if its input receipt remains
held for cancellation. Camera restart cancellation also restores the prior view
flag if the operation failed after changing it. Source reviewed and production
title compiled; runtime qualification remains open.

Pause/restart continuations previously inferred resumable work from stage numbers,
shared music tuples or an `EBUSY` result. These could adopt another caller's work,
hide a synchronous refusal or lose a cleanup failure. The connected native owners
now return actual child receipts and retain their initiating caller through cancel,
shutdown and reuse. A completed restart body retains its later Sound finish until
consumed or explicitly acknowledged. Movie preparation completes its real file
callback join before returning; an active phase alone cannot claim an async wait.
[Pause and return](Pause%20and%20return.md) owns the implementation and qualification
boundary. Main and independent source reviews and combined production-title compilation
passed. Runtime limits remain in the linked system note.

Original Pause restart accepts the active game and requests State1 with argument2;
State4 update and exit are no-ops. Native previously refused State4 and could retry
mode startup after partial mutation, repeating state writes or RNG consumption.
Caller-owned startup now retains that failure until checked abort. WScript and
roster reconstruction also retain exact callers, separate child waits from refusal
and preserve operation/cleanup errors through cancellation. Reached gameplay/UI
service borrows now rendezvous with Source. [Pause and return](Pause%20and%20return.md)
owns the implementation and current verification boundary.

## Replay event weights

Ordinary Replay associates score changes with the last recording frame.
A timed checkpoint publishes after the Player update, so using the last
published frame during that update would change the preceding checkpoint.
[Replay](Replay.md#recording-events) now keeps the pending frame through the
row and transfers its loans on publication. During development an optimized
copy of all four offsets faulted on an aligned load. The backup now walks
the recorded frames and copies the two mutable weights separately. The
isolated two-step cancellation check passed after the change. Populated
score comparisons remain open.
