# Racing and Replay fixes

[Known behavior](../Known%20behavior.md)

## Plane stutter on Crow's Nest

The original grid draw used the latest model transforms. At 60 Hz physics
and 90 FPS the port reused those transforms on extra frames while the camera
kept moving. The plane advanced twice and then appeared to stop for a frame.
[Moving scenery](../gameplay/Gameplay%20frames.md#moving-scenery) now follows
the same presentation time as the rider.

In Linux captures, the plane moved less than two pixels horizontally in 23
of 70 tracked intervals before the change. Afterward that count fell to zero
in 66 intervals. At 90 Hz physics the plane also cleared that threshold in
all 72 intervals at 90 FPS and all 47 at 60 FPS.

## Sideways slide at touchdown

After a 900 on Crow's Nest, Zoe moved sideways at touchdown and slid
back over the next few frames. Her orientation stayed continuous. The
[landing blend](../gameplay/Airborne%20motion.md#airborne-presentation)
counted the spin pivot displacement twice. It now starts from the
rider position recorded after contact.

On Linux at 90 FPS the sideways jump in a 960 × 600 capture went from
about 22 pixels to less than one pixel between frames. The board kept
moving downhill through the 900 at both physics rates. The 540 with a
flip and 720 with two flips also passed at 90 Hz. The camera still moves
vertically on impact.

## Spin recovery and rider stutter

On Happiness the rider bounced vertically while the board coordinates
advanced smoothly. The [avalanche draw](../../../src/game/gameplay/session/final_managers.c)
restored the latest simulation camera over the sampled view before the
rider drew. Keeping the sampled camera eliminated the alternating vertical
motion in the matching Linux captures at both physics rates.

In Xemu, ending a full spin cleared the target while retaining the completed
turn. A half turn could fold into the opposite stance. The port keeps
[those rules](../../../src/game/physics/air/air_frame.c) and now blends
[large corrections around the hips](../gameplay/Airborne%20motion.md#airborne-presentation).
The pose check covers a half turn during both flight and landing.

At a 90 FPS cap on Linux, Zoe landed a 900 and a 540 with one flip
on Crow's Nest at both 60 and 90 Hz. Both ended in switch stance.
At 90 Hz a 720 with two flips and an Indy returned to the starting
stance. The recordings showed no sudden reversal. The exact input
sequence behind the reported reversal is unknown.

### Diagonal spins with LT

On Crow's Nest at 90 FPS, full LT produced a Method grab at both 60 and
90 Hz physics. With up-right on the D-pad, Zoe landed a BS Misty Method
in switch stance. With down-left she landed an FS Double Back Flip 720
Method in her starting stance. Neither landing showed the sideways slide
or a sudden reversal. Holding LT through contact on the same 720 kept the
grab active and led to a wipeout at both rates.

## Returning from an airborne grab

On Happiness, the original Xbox game in Xemu reversed a short grab.
For a completed Indy it faded the hold overlay over 330 ms. The main
animation continued after the trick state reset. Its final pose faded
out over 230 ms even when landing preparation immediately replaced
the neutral clip. [Trick progression](../../../src/game/physics/air/air_frame.c)
and the native clip weights follow that sequence.

The port also eased the displayed skeleton for about 67 ms on release
and again on a change to a recovery clip. That could delay the start of
an already blended movement and then accelerate it. [Pose history](../gameplay/Airborne%20motion.md#airborne-presentation)
now uses the game's blend directly while the outgoing trick is present.
Scoring, animation events and input timing stay unchanged.

With Zoe on Linux at a 90 FPS cap, 30 matched animation weights at 60 Hz
and 11 at 90 Hz differed from the recorded Xbox values by less than
0.00001 at equal times. The comparison covers the overlapping portions
before landing. Captures showed the grab unfolding into the riding pose.
[Animation](../../../tests/native/player/test_player_animation_timing.c)
and [pose](../../../tests/native/frontend/test_menu_physics_pose.c) checks
also covered both rates. Hardware Deck play remains open.

## Chained Über tricks

The original game in Xemu linked Can Opener to Late Counter Point with
Zoë at Crow's Nest. Use Single Event, enable Start with full boost and
leave No uber tricks off. Score on the first jump to activate the meter.
The initial full bar alone allowed ordinary tweaks. On the second jump,
keep the modifier down and change Indy to Mute. On the port's Default
preset, hold X and switch B to Y. Release early enough for the board
to return before touchdown.

The original trace moved directly from the first release into the next
entry. With boost into the second ramp, Linux at both 60 and 90 Hz
played clips 116 and 128, reached both hold markers, returned to the
landing animation and awarded the chain. Both shorter unboosted attempts
entered the second trick but wiped out at touchdown. The [chain
transition](../../../src/game/physics/air/air_frame.c) and [landing
check](../../../src/game/physics/air/air_physics.c) use separate animation
markers. A released button alone does not establish safe contact. The
Xbox trace also captured a wipeout with a trick still in progress. No
timing or controller change was needed for the successful pair. Exact
short-jump parity, other rider combinations and Pro remain unverified.

## Motion crossings during catch-up

A long frame could fill the sixteen pending movement ranges for a basic
world object. The next physics step then stopped the session. The
[object owner](../../../src/game/grid/objects/basic_owner.c) checks for
a lossless merge before world advancement. Only at capacity, overlapping
or touching ranges in the same direction can share a slot. This preserves
the half-open threshold tests and last movement direction. Gaps, opposite
directions and the sentinel stay separate. If no merge is possible, admission
still fails before mutation. The Replay format and physics rate are unchanged.

The [motion test](../../../tests/native/physics/test_basic_motion_receipt.c)
covers 64 steps before script delivery, crossing endpoints, handback and
refusal of disjoint ranges. Two Windows failures identified a full buffer
as a likely cause. Live confirmation remains open.

## Leaving a moving object at 90 Hz

The owner's second race stopped with `EBUSY` on the first simulation
attempt after step 13,680, at tick 9,121. Player and World agreed on the
last completed step. The trace lacks the specific refusal. A later World
cleanup request waited for its parent and retirement finished cleanly.

The original game checks the signed activation count of a type 2 path
controller during the actor update. The exit script can keep the actor
alive. Focus can decrement the count after that update. The split physics
loop rejected a nonpositive count before the next exit callback could run.

[Motion admission](../../../src/game/grid/class4/activation.c)
now checks the actual binding, retirement state, controller owner and path.
A bound actor can move until the normal script boundary decides its lifetime.
The CPU check covers leave, two intervals at zero, signed underflow, reentry
and ownership refusals. In two consecutive Linux Single Event races on
Snow Jam, physics step 13,681 completed at tick 9,121 both times. The
Player and World steps matched without gaps through each racing interval.
The original refusal remains unidentified. A further stop
records the [simulation stage](../../../src/game/gameplay/session/schedule.c)
and available actor, bucket or Replay input state.

## Countdown exit at 90 Hz

When the countdown ends, the game merges newly active World objects before
updating their effects. The split scheduler required every moving BASIC
object to have completed a physics step, including objects added after the
last deadline. The owner's run ended at tick 180 with `EAGAIN` in the first
effects bucket, before any callback reported failure. The original report
does not identify the individual object.

[World updates](../gameplay/Manager%20and%20world%20timing.md#manager-and-moving-world-domains) now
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

[Pose history](../../../src/game/player/presentation/menu_physics_pose.c) now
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

The [actor snapshot](../../../src/game/grid/actors/actor_snapshot.c)
writes disabled course objects from the front of bucket 8. Restoration
inserts each object at the front. Reading in the same order therefore
reversed multiple objects and could fail the timed identity check. Assembled
and recovery frames now reconstruct from the last stored object to the first.
The storage check rebuilds three distinct objects and verifies order, the
following word and released references. Standard playback keeps its original
traversal. The on-disk format is unchanged.

The [timeline](../../../src/game/replay/replay_timeline.c) can unwind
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
[Results](../../../src/game/gameplay/ui/screen9.c) tried to stop
the timeline while the physics scheduler still owned the playback position.

Results now keeps the selected command and requests a stop at the paused
input boundary. [Timed playback](../../../src/game/replay/replay_timed_state.c)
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
[recovery frame](../replay/Seek%20and%20recovery.md#timed-seek-and-recovery) now carries every
retained interval. On Linux at 90 Hz, Next Event stopped automatic
playback at tick 1,177 after cancelling Quit. The course picker opened
and a second Snow Jam race started in the same session.

## Final standings

The [results screen](../../../src/game/gameplay/ui/screen9.c) used the GameMode
timer as the race field size. The [race handler](../../../src/game/services/modes/game_mode.c)
starts that timer at zero, so the screen hid all six rows even though the
finish overlay showed fifth place and 03:49. The original reads the
[Player Manager](../../../src/game/player/manager/manager.h) count for race rows
and for the two-player winner message. Both reads now use that count.
Freestyle and challenge screens keep their own row limits. The sorted slots,
rider assignments, times and DNF flags still come from the event.

The port also displayed full roster names over the first score column.
Xbox uses the short rider label or selected variant. The event preview
and standings now use [that lookup](../../../src/game/frontend/riders/character_process.c).
Both Crow's Nest qualifier heats showed separate names and scores at
1080p. The second heat showed Zoe's 4,580 points in both the heat and
total columns after a scoreless first heat.

## Confirmed Quit during automatic Replay

Confirmed Quit should finish Replay and return through the frontend loader.
A 90 Hz run exited during the menu update with `EBUSY`, gameplay state 4,
Replay state 1 and no pending state change. The [confirmation](../../../src/game/gameplay/ui/choice.c)
called Replay stop directly while the scheduler could still own the playback
position. Stop correctly refuses that overlap. The log records the UI failure
before the World cleanup diagnostics.

Confirmed Quit and results Restart now keep the selected item and controller
while the [scheduler](../../../src/game/gameplay/session/schedule.c) finishes
the current row. Only that wait allows the gameplay frame to advance.
The [stop request](../../../src/game/replay/replay_timed_state.c) checks the
same playback position and waits for the player and scheduler to release it.
Then the existing Replay restore, save prompt and frontend transition can run.
Cancelling the confirmation before acceptance leaves playback alone.

The title and lifecycle harness linked. The [CPU check](../../../tests/native/input/test_input_delivery.c)
covered a second requester, cancellation, row completion, early resumption
and a suspended row.

In a supervised Linux Snow Jam race at 90 Hz with a virtual controller,
choosing No returned to results while playback continued. Yes exited Replay
at tick 1732 without the UI failure. **Press START** is the intended destination.
Pressing Start opened Main Menu and a second Snow Jam race reached 6%.
Pause → Quit → Yes followed the same route. Neither exit prompted for a
save with an empty profile directory.

Both exits labeled the same unfinished close as a failure twice.
[World](../../../src/game/gameplay/world/world.c) and [course cleanup](../../../src/game/gameplay/course/course.c)
now treat an incomplete `EAGAIN` with no operation or cleanup error as a wait.
The caller keeps ownership and retries. Completed errors, recorded failures
and busy borrowers still produce diagnostics.

## Input queue exhaustion during racing

The owner trace ended during the second race when the input worker could
no longer wake Main. SDL reported 65,535 queued events. The port reads
controller state directly but left the matching device notifications queued.
Each filtered event scan could then revisit the entire backlog. The original
profile did not record the mix of events.

[Main input](../../../src/game/input/main_input_session.c) now clears
redundant device reports after menu handling on each dispatch. The
[SDL bridge](../../../src/game/input/sdl_input_bridge.c) can reclaim
up to 32 reports and retry a failed wake once. Other failures still surface.
A headless SDL check covered 131,072 reports, a full queue, wake delivery and
preservation of unrelated events in order. Check `NATIVE_INPUT_QUEUE` for
retained depth and `NATIVE_INPUT_RETRY` for actual retries during a long run.

## Airborne motion and landing

At 90 Hz a single 60 Hz interval of presentation delay could leave the camera
short of a second sample for part of a physics step. The renderer held the
newest sample until another camera arrived. [Presentation timing](../gameplay/Airborne%20motion.md#airborne-presentation)
now covers the largest regular gap. An abrupt return to a resting clip
or ground pose also gets a short visual blend. Input, contact, animation
events and scoring retain their simulation timing. In two 60 Hz races the
owner reported smoother tricks with occasional flips. All 15,979 recorded
air and return samples advanced within their histories, but 17 clip or mode
changes ended an active blend early. That trace cannot tie each visible flip to a blend exit.
[Spin recovery](#spin-recovery-and-rider-stutter) covers the additional
motion and camera checks.

## Replay restore and draw storage

Replay must validate the recorded state before selecting a course handler.
Native [module restore](../../../src/game/replay/gameplay_module_replay.c)
decoded the same state twice and read the second result before checking for
an error. It now takes the target directly from a successful preflight.
[Restore](../../../src/game/replay/replay_restore.c) checks its required
owners on continuation as well as entry. Finishing a timed recording with
a missing Replay owner reports stale state. Static analysis identified these
paths. CPU checks covered storage, timing and retirement. Restore through a
populated course remains open.

A [draw packet](../../../src/game/rendering/frames/frame_packet.c) must retain its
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
so reset refused to proceed. [Restart](../../../src/game/gameplay/states/course_restart.c)
now returns surviving World actors to regular timing and closes the old
player schedule after script cleanup and before resetting the roster.

The native window kept its original 60 FPS wait even at higher settings.
Menus also had no extra draw between updates. [Frame pacing](../gameplay/Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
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
chase camera constructors. The native [camera factory](../../../src/game/gameplay/views/algorithm.c)
rejected those aliases. Both admission and creation now resolve them,
including the standard chase camera for zero. Failures record the camera
and step. On Linux, automatic playback after the second [Snow Jam race](../gameplay/Gameplay%20status.md#consecutive-snow-jam-races)
passed tick 3,441. Confirmed Quit at tick 4,237 returned to Press Start
and the window closed cleanly. The run did not establish which trigger fired.
Two other Snow Jam triggers request [Look Back and Idle](../Implementation%20gaps.md#replay-cameras).
The factory used to reject both. It now admits them, including requests
deferred by a Replay override. Both passed component dispatch and motion
checks. They are separate from the selection-zero crossing.

## World Script player statistics

The Xbox reads distinct statistics for selectors 16 and 17 in calls 50 and
79. The [native queries](../../../src/game/scripts/world/actor_dispatch.c)
previously checked for metrics and returned zero. They now read the selected
rider’s fields. Reset clears both. [Xbox import](../../../src/game/replay/replay_original_player_aux.c)
copies the saved words. [Native Replay](../../../src/game/replay/player_replay_aux.c)
uses previously zeroed space in the same fixed-size record and retains earlier
field positions. A CPU check passed reset, native round-trip and both calls
with distinct values. No nonzero writer during live play or immediate script
caller was identified. Computed arguments still need investigation.

## Streaming pause capture

A failed capture could leave color clearing disabled until shutdown. The
[streaming pause owner](../../../src/game/gameplay/session/owner.c)
now disables it only after successful allocation, readback, upload, surface
release and unlock. The renderer consumes the flag on the subsequent frame.
A second capture while one is held is refused. Both builds passed. Device
failure and teardown with a real interrupted capture remain unverified.

## Three-step disturbance in flight

At 90 Hz the owner saw a persistent judder during flight and tricks.
The original flight sampler ignores a remainder of 10 ms or less.
With an 11.11 ms player step and 16.67 ms trajectory intervals, the
middle step of each three-step cycle loses 5.56 ms of travel. The next
step catches up. [Flight sampling](../gameplay/Airborne%20motion.md#airborne-presentation)
now includes that fraction at 90 Hz. The original 60 Hz rule is intact.
