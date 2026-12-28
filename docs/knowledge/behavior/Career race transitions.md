# Career race transitions

## From Metro-City to Happiness

On Linux, Zoe earned gold on Snow Jam and Metro-City in an isolated
all-peaks profile. Both races started without medals. From Metro-City **Final Results → Transport → Peak 1 → Race →
Happiness**, both earned checkmarks appeared. Confirming travel could exit
before leaving Metro-City. The results map already had a playing script.
[Course scripts](../../../src/game/scripts/runtime/script_course.c) now
accept the completed activation while preserving pending activations, queue
order, ownership and cancellation checks.

The next exit also reproduced from pause Transport after reloading the
gold autosave. The original Xbox queue checks the current task for its
final update. The port checked the containing context for ordinary playback.
A queued introduction could start as soon as the script file loaded, while
the new riders were still loading. Travel and career queues now wait on
the task's final update and poll the prefetched context before pausing.
The loading shot can loop until the course asks it to advance.

On the silver run, two outgoing riders reached the Metro-City finish after
the map had selected the two-rider challenge. [Course progress](../../../src/game/player/manager/state3_course_progress.c)
keeps updating positions but blocks new finishes during field replacement.
Already started finishes and connected downhill travel keep their normal
processing.

**Next Heat** could also fail while an outgoing opponent held two speech
references. Stopping movement sounds did not release a line that was still
playing. [Player retirement](../../../src/game/player/state/lifecycle.c)
now cancels that rider's speech and releases its monitor attachments before
closing the speaker. Pending audio work keeps the player alive. Unrelated
references still prevent closure. The next run passed both heat changes.
The specific overlap with outstanding speech still needs a repeat.

## Happiness audio

About 73% into Happiness, the same run stopped again. A 16 kHz sound
effect reached the exact end of its world bank. Xbox MicroTalk primes a
byte for the next frame after reading the marker. There was no next frame
and the port rejected the final 25 samples it had already decoded. The
device stopped servicing audio. A pitch change kept waiting for that mix
to finish until input queued up and the game exited.

[MicroTalk](../../../src/game/audio/codecs/microtalk.c) now skips only
that unused preload at the end of a static sample. Streaming and PCM
patch checks are unchanged. The [mixer](../../../src/game/audio/music/voice.c)
records the failing bank, channel and decoder state. A stopped device
reports its first error instead of retrying a permanently blocked frame.
A pending device operation can still resume.

Across 44 extracted world banks, seven of 251 non-looping channel checks
failed before the change. All 251 passed afterward. With the real world
effect and a separate stereo script sample, removing the marker or
requesting an additional frame still failed. The
[boundary check](../../../tests/native/player/state2_runtime_probe.inc)
covers the script sample with uneven pull sizes.

## Automatic Replay

Happiness could exit after a successful autosave when Replay started
behind the results screen. A Replay camera trigger has three negative
scale values. Using the largest signed scale as its radius inverted the
bounds. The spatial index correctly rejected that box.

[Trigger bounds](../../../src/game/physics/triggers/course_trigger_shape.c)
now use the magnitude of each ellipsoid axis. The precise test already
squares the scaled coordinates. It keeps the original signed transform.
A check of 846 records reproduced one insertion failure when switching to
Replay. All passed publication, restoration of the riding mask and release
after the change.

After a loss, confirming **Restart** during automatic playback could
exit the game. The confirmation menu was waiting for Replay to return
control. When input resumed, that same menu prevented the game from
closing the primary screens. The [scheduler](../../../src/game/gameplay/states/state_transition.c)
now handles the queued restart after the owning callback releases input.
A Linux retry reached the briefing and another playable run.

## Checking a ride

For a local reproduction, enable `SSX3_RACE_TRACE=1` before starting the
title. It logs human positions, checkpoints, transfers and heat changes to
standard error. Leave it off for timing comparisons. The normal crash
history includes periodic progress, finishes and details of failed
roster, script, Replay and sound updates without requiring this trace.

At 90 Hz with 60 Hz presentation, a repeated Metro-City final led
directly to the Mac briefing and a playable run. Starting from the saved
golds, Zoe finished Happiness five times, restarted after four losses
and beat Mac by a second. The prize, third checkmark and new timed
event appeared. All three checkmarks survived a fresh launch.

## Timed Peak 1 Race

The timed **Peak 1 Race** is a separate event. Linux reproduced a stall
and exit between the station below Snow Jam and Metro-City. Course entry
had begun, the selected course had not changed yet and the input queue
filled. The timing pointed to a Replay checkpoint. The original report
did not capture the recording state, so the link to this particular
exit remains provisional.

A 90 Hz physics step can open a recording checkpoint before the 60 Hz
update publishes it. A course switch during that gap waits for Replay
to reset, preventing the update that would finish the checkpoint.
[Replay](../../../src/game/replay/replay_owner.c) now cancels an
unpublished group during connected travel only after matching the
outgoing rider and world steps, recording generation, epoch and tick.
It leaves physics running. The crash history records the recording state,
tick, pending frame and writer at course entry.

The [input delivery check](../../../tests/native/input/test_input_delivery.c)
reproduced the blocked reset and verified that the course reset can retire
the matching group. A mismatched tick or a checkpoint due for publication
still prevents cancellation.

At 90 Hz, Zoe finished in **12:31** against **13:20**, collected $10,000
and received the race goal. All four checkmarks survived closing the game
and loading the autosave. The successful crossing into Metro-City fell
between checkpoints. A live crossing at the exact overlap remains open.

## Peak 2 wind and mist

The Xbox weather update wraps each coordinate within the moving volume
and writes it back to the same axis. The port exchanged the horizontal
and vertical offsets after each update. That made the layers jump back
and forth during the ride. The simulation and camera now share the
[same wrap operation](../../../src/game/gameplay/world/snowfall.c).
The sheet count, drift, gravity and opacity are unchanged.

A 240-update motion check covers both wrap directions. In a 90 Hz Linux
ride on Ruthless after the opening sequence, both mist layers were active.
Across 326 sampled pairs of consecutive updates, the largest displacement
was 70.3 units in the 2,000-unit volume, accounting for wrap. This checks
movement of the layers. It does not measure final pixel brightness.

## Green challenge markers

On Ruthless, the first green marker offered a challenge, then accepting
it stopped the game during mission selection. At the end of the intro
the port cleared the missions and ran the scripts that show the markers.
It had skipped the Xbox step that builds the underlying challenges again.

[Course entry](../../../src/game/gameplay/states/state_two.c) now calls
the same [challenge setup](../../../src/game/gameplay/course/wscript_course_reset.c)
as a restart. In single-player free ride this loads each active section's
missions and prepares course input before running the marker scripts.
Leaving during setup releases the unfinished work.

A separate 90 Hz problem affected restarting Replay while riding. The
scheduler rejected the two startup states. Resetting during an unfinished
checkpoint could also leave a challenge waiting for the previous recording.
[Replay](../../../src/game/replay/replay_owner.c) now verifies which inputs
belong to the old checkpoint before cancelling it. The [scheduler](../../../src/game/gameplay/session/schedule.c)
starts the new recording after the previous update finishes.

On Linux at 90 Hz, accepting the same challenge put the rider at its
authored start. The first failure offered a retry. After retrying, B at
the next failure returned to free ride. Transport back to Ruthless and
B at the initial prompt also returned to riding. After another acceptance,
**Pause → Quit Challenge** returned to the course and the marker offered
the challenge again. Recording resumed after each choice. The ride trace
includes prompts, choices and recording restarts. The crash report identifies failed mission transitions.

The Xbox game credits a challenge once per rider. The first win updates
the rider's challenge record and can unlock a successor. Free ride can
continue without a standings screen, so the port used to leave both the
win and any collectibles earned on the way down in memory until another
save. [Challenge completion](../../../src/game/scripts/world/missions.c)
and [registered pickups](../../../src/game/scripts/world/actor_dispatch.c)
now request a [career autosave](Save%20and%20playback%20fixes.md#career-autosave-and-manual-slots)
after applying their rewards. This respects the player's autosave setting.

All 88 challenge definitions matched the Xbox catalog. On Linux at
90 Hz, Zoe cleared all three objectives at the first Ruthless marker.
The checkpoint included the completion and the balance rose from 49,504
to 53,504. After a restart and reload, she cleared it again for zero
additional cash. Replay recording restarted on the next tick both times.
Four collectibles on the same descent each added 1,000. The saved
balance reached 57,504 with all four pickup bits and the win intact.

The Xbox catalog has 28 standalone challenges and 20 chains of three.
The initial marker flags match the chain heads and every successor
stays on the same course. The 22 collectible lists contain 425 unique
pickups across the three peaks. The totals match the highest award
requirements.

### Chained challenges on Ruthless

A chain has a separate completion bit and marker flag for each stage.
The [mission controller](../../../src/game/scripts/world/missions.c) credits
the win, hides a completed marker with a successor, runs its script and
then enables the successor if it was locked. The final stage stays visible.
The [profile check](../../../tests/native/lifecycle/renderer_process.c)
loads the title catalog and equipment, applies the same [marker changes](../../../src/game/frontend/mountain/map.c)
and transfers each result through the profile encoder and loader. All
88 stages retained their flags and paid zero on repeat credit. The map
counted 40, 27 and 21 wins across the three peaks. This covers saved
progress separately from riding the objectives and receiving peak awards.

At 90 Hz on Linux the middle marker was on a higher route above the
main descent. **Shoot the hoops** checked a gate contact followed by a
backflip four times. A later backflip could satisfy a pending gate.
Retry reset the sequence. All eight objectives advanced in order on
the winning attempt. Zoe received 4,000, recording restarted one tick
later and the autosave marked the first stage complete, the second
available and the third locked. After restarting the game and loading
that autosave, the same marker offered **Seek and Slide**. Accepting it
started the 14-log challenge and resumed recording. After time expired,
B returned to free ride. Recording resumed the next tick. The autosave
retained the same challenge flags and balance.

At the lower marker, **Ridge Runner** started the grind challenge.
Retry restarted recording. After a failed attempt, cancelling returned
to free ride. A successful grind remains unverified.
