# Course entry, Lodge and rider timing

[Known behavior](../Known%20behavior.md) · [Work checklist](../Work%20checklist.md#steam-deck-reliability)

## Opening movies and Settings

The native player enabled its input check only for the game intro. All three
[opening movies](../../../src/game/frontend/startup/frame.c) now accept the
same skip controls. Playback, audio completion and cleanup still belong to
the movie player. A Linux run logged a separate skip for each movie.

[Settings](../../../src/game/rendering/display/fe_video_settings.c) used to poll
the controller and desktop again after handing an accepted close to the UI.
It now consumes that update. B from the overview, several subpages, an
unapplied display edit and a confirmed frame limit change all allowed further
navigation. The reported loss of input did not reproduce locally before the
change. Check again with Steam Input.

## Career visits and return stations

The world map checked timed race locks to decide whether to play a peak
arrival. The [Transport menu](../../../src/game/gameplay/world/world_map.c)
now checks the selected rider's visit history for Ruthless and The Throne.
A first visit can play the arrival even if events are unlocked. Visiting again
opens the goals even if the timed race is still locked.

The [course entry code](../../../src/game/gameplay/course/course_phase.c)
mistook the peak number for the station flag. Any Peak 2 course could
replace the rider's return station, while stations on the other two peaks
could not. This affected the Lodge heading, store inventory and the next
career start. The original game records only the five stations. Course entry
now uses that same field. After a successful [profile load](../../../src/game/services/game/game_services.c),
an invalid return point falls back to Green Station, the original starting
station. The save has no reliable history of the last station. Valid station
IDs stay unchanged. The repair happens in memory and is included in the
next save. File layout, access flags and scores are independent of this repair.

A Linux run using a private all-peaks profile went through the Peak 2 and
Peak 3 arrivals and back into their goals. At Green Station, the Lodge said
Peak 3 and two manual saves contained the Peak 2 summit. Loading a copy
with the fix returned Zoe to Green Station with $504 and one collectible.
The Lodge showed Peak 1. In a second slot only the station byte changed
within the career payload. The autosave returned to Green Station, then
recorded Black Station on Quit. Reloading that autosave resumed there.
The [component checks](../../../tests/native/player/peak_unlocks.inc) cover
all 23 course indices and an out-of-range station, including repeated loads.

### Trophy and award ownership

Peak and Exploration trophy screens used to reject requests with an active
world. The [live counts](../../../src/game/frontend/mountain/mountain_data.c)
use the selected rider's mapped collectibles and the lead rider's challenge
flags, matching the original world queries. The Lodge normally retires the
world first. That route still uses local profile data.

Two award corrections intentionally differ from the Xbox code. Both result
paths now check perfect completion for the rider receiving the award. The
old check used the profile number as the rider index too, so one rider could
suppress another's award. The Peak 2 notice now sets the same flag it tests.
Previously it marked the Peak 1 notice as seen. Existing earned awards and
message history are left alone.

If an authored freestyle rival title is absent, the map now uses the event's
course for the fallback Jam label. The old fallback treated the event type
as a course index. Named events keep their supplied titles.

### Rival invitations and the inbox

The game checks for [rival invitations](../../../src/game/services/modes/mode_progress_notice.c)
before applying a new medal. A rider who goes straight to the rival and
wins can finish without ever receiving an invitation. The Xbox routine
stopped at that unissued invitation on every subsequent check. A locked
earlier rival could also block a later one, since any of the four goals can
open the next peak. The port now skips completed and locked stages. It still
checks in peak order and sends at most one invitation per discipline per
eligible result. This changes which messages can arrive and can consume a
random draw when the original would have stalled. Medal and lock rules stay
the same.

The original [group removal](../../../src/game/services/modes/mode_notice.c)
loop counted removals against a shrinking inbox and could leave old challenges
at the end. The port walks backwards and moves read markers with surviving
messages. The [Message Center](../../../src/game/gameplay/hud/message_center.c)
used to find the oldest copy of a subject by message ID when opening or
deleting it. It now keeps the selected slot and its subject parameter. The
list and popup use the same deletion routine. Loading a checksum-valid
record limits the inbox to its 25 physical slots and drops invalid message
IDs from occupied slots. The file layout stays unchanged.

The [component checks](../../../tests/native/player/career_inbox.inc) cover
all 5,525 combinations of inbox size, deleted position and one read marker,
plus full eviction, group replacement and both disciplines across three
peaks. A local ten-rider profile round trip reproduced the entire payload
byte for byte. A separate malformed profile retained the valid messages
and read markers. On Linux an isolated career at Black Station opened FAQ
entries 1 and 19, returned to the list, reopened Messages and resumed riding.
That save had no personal mail. Opening duplicate personal messages and
receiving later invitations still need a live check with earned progress.

### Local crash reports

After startup the [recorder](../../../src/game/services/errors/diagnostics.c)
holds up to 48 events in memory. A handled title failure or a supported
fatal signal or exception writes `crash.log` next to `settings.toml`
(`userdata/crash.log` in a portable installation). A clean exit leaves the
previous report intact. Copy it before reproducing another failure. Include
the exact build, course and last action with a bug report.

The report can include menu commands, profile and rider numbers, transport,
mode and roster, state changes, award and save operations, errors and code
addresses. It stays local. Linux fatal signals record the instruction pointer
without unwinding in the signal handler. A forced kill, power loss, hang or
failure before startup may leave no report.

Closing the window during a ride can cancel an in-flight frame. The
[renderer](../../../src/game/rendering/frames/frame.c), scene and gameplay
module previously reported three failures for that single normal exit.
A matching host close and frame cancellation now go through retirement
without those warnings. Graphics, image and cleanup errors still report.
A Linux check covered 64 combinations of error conditions. Closing the
window during a Black Station ride exited successfully without the warnings.

Linux subprocess checks covered a handled error, an abort with the original
termination signal, history wrap, a clean subsequent exit and refusal to
follow a symbolic link. Expected waits during a course transfer no longer
print a scheduler failure before the pending operation finishes. Windows
exception handling still needs native verification.

## Transport and Lodge

A [course sound transition](../../../src/game/audio/gameplay/sound_gameplay_events.c)
returned busy between the first and second rider loop without leaving a pending
operation. Both loops now finish through their own backend completion paths.
The [map handoff](../../../src/game/gameplay/states/state_transition.c) accepts
both map producers and the same special course reloads that the selection
logic requests. Ordinary same-course requests still use the restart path.

For a live timed recording, selecting transport while paused could dispatch
the transition with physics work outstanding. The [simulation](../../../src/game/gameplay/session/simulation_frame.c)
lets that row finish. The [scheduler](../../../src/game/gameplay/session/schedule.c)
stops the recording before releasing the clock and transferring input.
Playback, pending writers and incomplete checkpoints retain their guards.

The Lodge omitted the return action when the player declined saving.
Both paths now use the [same selection and loading sequence](../../../src/game/frontend/menus/context_factory.c).
Gameplay filters equipment down to a smaller catalog. A frontend profile reset
could use that subset and lose valid equipment references. The
[character service](../../../src/game/frontend/riders/character_process.c)
retains the complete catalog and prepares all 30 bindings before switching
back. It keeps the live equipment entries and releases the unused catalog on
return or shutdown.

Closing gameplay while a cinematic effect was active could leave Press
Start and later gameplay vertically compressed. The [viewport effect](../../../src/game/gameplay/views/viewport_effect.c)
now restores the saved factors on release after its last child closes.
The return to Press Start after the Lodge used the full picture.

### Career profiles in the Lodge

On Xbox, loading a Replay queues a reset of all three profiles when the
frontend next opens. The port had tied that reset to Career start.
Opening the Lodge then replaced the active rider with Zoë and reset the
rider's music settings, even when the player bought nothing.

[Career start](../../../src/game/frontend/menus/context_factory.c) now keeps
the selection. Only an [accepted Replay state](../../../src/game/services/saves/autoload_state_stream.c)
queues the [frontend reset](../../../src/game/frontend/startup/start.c).
[Course audio](../../../src/game/audio/gameplay/sound_gameplay_queries.c)
reads the active rider's music profile on return. Frame profiling records
the rider, playlist and playback state under `NATIVE_COURSE_AUDIO`.

On Linux with Remix, Griff stayed selected through Green Station Lodge
visits with and without saving, including a repeat visit. Captured game
audio included Radio BIG speech and music while riding. A saved Replay
played and exited to Press Start. The reported silence did not recur.
A separate audio fault on Deck remains unconfirmed.

### Lodge purchases after restart

[Buy Gear](../../../src/game/frontend/equipment/equipment.c) used to draw
the large item preview over the rider. It now shows the item alone and
restores the model for category browsing and Equip Gear. Character
selection could reuse a model built before Load Game, even though riding
used the new outfit. An [accepted profile](../../../src/game/services/saves/autoload_restore.c)
now invalidates that player's cached model so the next request loads the
saved equipment.

The [save dialog](../../../src/game/services/saves/autoload_context.c)
kept refreshing the disk status after opening a question or reporting
completion. Only the progress dialog now receives those updates.
[Dialog backdrops](../../../src/game/frontend/ui/mesh.c) cover both
widescreen edges while the prompt keeps its proportions.

[Cash awards](../../../src/game/gameplay/awards/progress.c) could turn the
balance negative at the signed store limit. The port now caps available
cash at $2,147,483,647 and continues counting the full award toward lifetime
earnings. This leaves prices and the saved field layout unchanged.

Confirming [Session](../../../src/game/gameplay/ui/session_map.c) → Top of run
at Green Station stopped the game because a live recording was still
active at the transition. The [scheduler](../../../src/game/gameplay/session/schedule.c)
now finishes the outstanding physics work and stops recording on the
same terms as Transport. Playback and pending writers retain their guards.

On Linux at 1280 × 800 with Remix and 90 Hz physics, Zoë earned $5 from
a rail at the cap. She bought and equipped the Rushed top and Stuff board
and spent $4,500 on 18 points across all seven starting attributes. After
Save Game, Quit and a full restart, character selection showed Rushed.
Top of run worked both before and after loading. The second Lodge visit
confirmed both checkmarks, all seven values and $2,147,477,647 remaining.
The overwrite backup matched the original. Declining another purchase and
overwrite left the save and backup unchanged.

## Sold-out gear and attribute previews

The [shop](../../../src/game/frontend/equipment/view.c) removed one row
after payment but kept the old navigation limit. It now rebuilds from
ownership, including linked grants, and clamps the selection and scroll
window. With no item selected, the preview releases its request, hides
the price and shows the rider. [Attribute levels](../../../src/game/frontend/lodge/attributes_screen.c)
previously showed only confirmed values while the pale bars and total
included pending upgrades. The numbers now follow each step and undo.
Declining keeps the proposed upgrades editable. Leaving discards them.

On Linux Classic at 1920 × 1080 and 60 Hz physics, Zoë bought all four
available tops for $3,500, declined a board and equipped G.I. ZOE from
the seventh row. The empty category blocked repeat purchases and
disappeared from Upper Body. Acceleration went from 1.0 to 2.4 across
two purchases costing $1,250 and $1,000. A fresh process loaded the
outfit, all seven levels and $2,147,477,897. The backup matched the
original test save. Linked grants were reviewed in source only.

The [menu renderer](../../../src/game/frontend/ui/mesh.c) now extends
horizontal gradients at the outer edges of the Lodge, Buy Attributes
and Ubertrick Setup. The orange 3 uses the screen position even in
nested groups or directly on the screen. The Options save and reset
prompts now share the full backdrop check used by purchase dialogs.
Both prompts covered the full display and returned on No.

## Rider motion

Happiness can request riding on the update that opens Replay recording.
Waiting for an update without a pending transition missed the start of the
90 Hz recording. This path now checks the pending transition, roster and
recording readiness together. The authored 60 Hz logic clock stays intact.

The [player renderer](../../../src/game/player/manager/draw.c) samples the
camera and all riders at one instant. At 90 FPS and 90 Hz the camera history
occasionally ended before the requested fraction of a step. This produced
a short movement followed by a longer one. Matching rates now use the step
boundary. At higher caps with 90 Hz physics the renderer can draw from
either pair of completed poses as described under [boost pickups](#boost-pickups).

On the single-player starting wall the existing opponent shadow cache also
covers the human during the intro. Countdown keeps the human shadow live.
The first 325 Snow Jam updates before and after the change showed a median
of eight and zero extra-frame shadow draws respectively. The initial intro
averaged 89.9 presentations per second at a 90 FPS limit. These are local
Linux measurements with 1280 × 800 internal resolution and 2× supersampling.
They do not establish Steam Deck performance.

### Boost pickups

The original race scripts add five seconds to the speed or trick effect.
The Xbox handlers request a sound cue and speech without pausing play.
The [native handlers](../../../src/game/player/state/lifecycle.c) retain
that order. On Snow Jam both human awards took under 0.03 ms for the
requests. The longest interval between Vulkan present calls from 60 ms
before to 350 ms after either award was 8.34 ms at a 120 FPS cap.

Immediately before the speed award, the rider advanced 0.249 and then
1.251 physics steps instead of 0.75 each. An extra draw ran ahead of
the [camera history](../../../src/game/gameplay/views/frame.c) and
clamped all riders to its last position. The same pattern occurred
away from pickups. At 90 Hz an extra draw now waits for the next camera
when the requested point exceeds the history by more than one nanosecond.

At caps above 90 FPS with 90 Hz physics, the
[presentation sampler](../../../src/game/services/process/fixed_clock.c)
advances from the previous sample by one render period when possible.
It limits the adjustment to half a period. The two-step display delay
leaves both pose pairs available even across a timing boundary. A full
period of drift or a change of owner, epoch or rate resets the correction.
Uncapped rendering uses the observed time. Simulation, input and audio
timing remain unchanged.

On Linux at 1280 × 800 without AA, the three baseline Snow Jam rides
had 119, 223 and 154 intervals outside 0.5–1 physics steps for the
local rider. The timing fix alone left 17. Each measurement covers about
13,400 intervals over race ticks 302–7000 at the same 120 FPS cap.
The lines and opponent recoveries varied. The repeat trick pickup
advanced 0.75 steps per draw. A later ride also collected the speed
boost. The traces showed no extended pause at either award.

Four [player resets](../../../src/game/gameplay/views/view.c) accounted
for 16 of the 17 remaining outliers during camera history recovery.
The only present gap above 12 ms was 16.38 ms during the fourth reset,
about a second before reaching the speed marker. Rider 3 moved 246
units across that break and the camera moved 77.

### Opponent recovery

The Xbox recovery handler sends the rider identity to each active camera
algorithm, then resets the embedded chase camera and splash effects.
The [native view](../../../src/game/gameplay/views/view.c) keeps that order.
The port also discarded the local camera samples whenever any rider
respawned. A single live chase view now retains its history when its
embedded camera and every algorithm in the blend follow the same local
rider and a different, nonlocal rider recovers. Target changes, local
resets, split views, scripts and Replay playback still use camera cuts.

Placement also clears the recovering rider's pose history. Waiting for a
new pair of poses delayed the entire roster. The
[renderer](../../../src/game/player/manager/draw.c) can now use the
[first complete pose after placement](../../../src/game/player/presentation/menu_physics_pose.c)
for that opponent until the sampled time reaches the respawn. If the
effect sample predates placement, the renderer captures that rider's
current effects. This prevents trails and board effects from the old
location being attached to the new pose. The next cut clears the marker.

When a [wipeout](../../../src/game/physics/air/bailout_frame.c) separates
the board from the rider, physics drops the pair that spans the change.
This can also interrupt the whole scene. The same rule applies when a
board separates or rejoins on consecutive steps for an untracked rider.
The renderer checks ownership, pose origin, scale, camera targets and
effect timestamps. It never blends across the board change.

At 90 Hz physics and 120 FPS on Linux, four Snow Jam opponent resets
kept both active and embedded cameras on the human rider. The sampled
motion advanced 0.75 steps per draw around each reset. The speed pickup
also advanced evenly, with at most 8.34 ms between Vulkan presents. An
earlier draw fell back to the live scene after sampling two riders.
That trace lacked the reason for the third rider's missing sample.

After the board change, three further opponent resets kept the local
camera history. A subsequent human respawn cleared it as expected.
The rider reached the finish. Across 24,351 Vulkan present intervals
during riding the average was 120 FPS and the longest gap was 11.45 ms.
No regular draw fell back to the live scene. Fourteen motion intervals
away from resets were slightly short at 0.482–0.498 physics steps.
The integrated pose tests covered both changes of board state and
camera retargeting. No board detached during this ride.

The next Snow Jam ride included a board detachment at step 7220.
The local scene kept advancing by 0.75 steps while rider 1 switched
poses. Five opponent recoveries also kept the local view intact.

### Extra draws at capped frame rates

On Snow Jam an input update sometimes reached the renderer just before
a frame boundary. The [sampler](../../../src/game/services/process/fixed_clock.c)
already showed the rider and camera at that boundary. The next idle draw
could begin less than a millisecond after the last present. Its half-frame
correction budget was too small to reach the next point in the motion.

At 90 Hz physics and a higher frame cap, the
[renderer](../../../src/game/player/manager/draw.c) now schedules the next
idle draw for the later of the next clock boundary and the earliest time
that can reach a full step in presentation. For a rounded frame period
of 8,333,333 ns the latter is 4,166,667 ns after the sampled time.
The schedule publishes the deadline after the last view. Physics can
wake earlier and a new input row replaces that deadline. Uncapped draws,
Replay playback and the transition from a live camera keep their own timing.

In two Linux Snow Jam rides at 1280 × 800, AA off, 90 Hz physics and
120 FPS, race ticks 302–7000 covered 13,399 present intervals each.
The earlier trace had 12 local rider increments below 0.5 physics steps.
The new trace stayed within 0.000016 of the expected 0.75. The longest
present gap fell from 11.45 to 8.43 ms. Both averaged 120 FPS. Opponents,
lines and the phase between the input and display clocks vary by run.

Input requests averaged 16.67 ms apart in both rides. The time from the
latest input request to a regular present averaged 4.79 and 11.46 ms
respectively. This comparison does not identify which input row the
displayed pose used or when it reached the screen. Check the phase
dependence before drawing conclusions about control latency.

Across the full retest all six riders agreed on time and camera in
23,865 sampled frames after tick 300. The 200 updates that shared a
clock slot with the preceding draw were followed by increments of
0.749999–0.75 steps. Only the local respawn at tick 7078 produced
increments outside 0.5–1 steps. No regular draw fell back to the live
scene and no frame deadline was missed.

Both rides repeated one local rider position near a possible rail exit
on segment 57. The simulation advanced about two steps of distance in
three steps across that transition. Xbox routine 0x46E10 can update
velocity without advancing position on declined contact and can skip
both on a miss. The [native implementation](../../../src/game/physics/control/mode4_frame.c)
retains those branches. The trace does not identify the contact branch
so the observation remains open.

## Green Station and the yellow question mark

Riding into Green Station from above takes a different path from transport.
It switches directly from state 4 to 11, clears the pending request and
resets Replay. The timed simulation kept its player references, blocking
the next roster rebuild. The [game module](../../../src/game/gameplay/session/production_game_module.c)
now releases the simulation after the last complete update. During ordinary
riding in the loaded area, the existing camera and rider histories supply
extra views. This section measured 60.0 FPS over 51.6 seconds before the
presentation change and 89.99 FPS over 36.5 seconds afterward at a 90 FPS
limit. The original input and game logic rates remain in place.

The yellow question mark sits above the transport drop-off. The global
object selects an eligibility script and a separate contact script. This
interaction is independent of the green and white challenge prompts.
The [nearby impact query](../../../src/game/physics/contacts/nearby_impact.c)
was passing the caller's false argument directly to the object filter.
The original query maps false to selector 1 and true to selector 2.
Zero skipped the custom collision box even though the marker was enabled.
With the original selection restored, the rider triggered the marker and
opened FAQ 1, message 37, about unlocking other peaks. B returned to the
message list and a second B resumed riding. Riding from Happiness into
the same marker in the original Xbox game in Xemu confirmed automatic
entry into “How do I open up other peaks?” and the same two B presses.

## Local verification

The Linux run used an isolated profile, Remix, controller input and a
90 FPS limit. Normal menu navigation reached every Single Event choice
available on a fresh Peak 1 profile.

| Mode | Entries checked |
| --- | --- |
| Race | Snow Jam, Metro-City, Happiness |
| Freestyle | R&B, Crow's Nest, The Junction, Happiness Jam |
| Conquer the Mountain | Happiness, Green Station, Blue Station, Lodge on Peak 1 |

These Peak 1 checks cover loading, reaching gameplay and leaving.
The checks spanned several builds. Repeat on SteamOS with Steam Input and
both supported physics rates. Include saving to a disposable profile.

At 90 Hz physics the old sequence sometimes drew the same step twice,
then skipped one. The counter could still read 90 FPS. A live update now
waits for its next required physics step when the preceding presentation
already used the current one. Input still wakes the loop. Playback, paused
screens and other frame limits keep their own scheduling.

| Happiness Race at 90 FPS | Samples per rider | Non-increasing timestamps |
| --- | ---: | ---: |
| 90 Hz before the scheduling correction | 1,058 | 96 |
| 90 Hz with the correction | 1,112 | 0 |
| 60 Hz with the sampling correction | 1,510 | 0 |

The final build passed both Happiness checks. A separate run measured 90.02 FPS over 31 seconds
entering Green Station and 90 FPS over the first 20 seconds of riding after
leaving the Lodge. A brief transition into Career stayed near 60 FPS.
These samples measure timing. They cannot rule out all visible stutter.

## Career race after Metro-City

Career Continue after a Metro-City win opens a different map context from
pause Transport. [Course select](../../../src/game/frontend/mountain/map_ui.c)
previously hid every box outside pause Transport. It now refreshes the
boxes and earned ticks after a race, at stations and in pause Transport.
Freeride and unused rows stay clear. The visibility change leaves scores
alone.

Snow Jam and Metro-City medals unlock the **Happiness Race** rival.
[World map confirmation](../../../src/game/gameplay/world/world_map.c)
now uses the event category to start challenges. Checking the event number
instead could send the rival to Freeride and skip the opponent setup. This
also affected later peak races and all three peak jams. The timed **Peak 1
Race** already passed the old selection test.

[Rank awards](../../../src/game/services/modes/mode_rank_award.c) now unlock
the peak event after the rival win, even when the following event has no
result yet. Previously that missing result kept the event locked. After a
successful [profile load](../../../src/game/services/game/game_services.c),
a rider with an unlocked rival and valid medals for every prerequisite and
the rival can recover a stuck peak lock. This only updates the lock in memory.
Normal saving persists it without granting rewards again. Replay state and
the file format are unchanged.

[Briefings](../../../src/game/gameplay/ui/screen9.c) use the current course
to identify the rival and the saved event and peak locks to select the
second objective and peak pass text. The reserved course word and unrelated
progress bits could select the wrong rival or hide instructions.

Linux component checks used the original course catalog. The
[208 isolated cases](../../../tests/native/player/peak_unlocks.inc) cover
all six series, missing medals, locked rivals and repeated recovery.

[Post-Metro-City crashes](Career%20race%20transitions.md) also reproduced
in Linux gameplay after earning both medals. The results map showed both
checkmarks. The crashes affected transport, rider loading, an effect on
Happiness and automatic Replay at the finish.

## All three peaks

The isolated PEAK slot uses the [all-peaks setting](../../../src/game/services/game/game_services.c)
for all ten riders. A separate native restore verified the access bits
and compared stats, cash and challenges with a fresh profile. Load Game
opened the slot in two Linux sessions. The save files stayed unchanged.
This tests access only. Earning the passes in Career remains open.

| Peak | Race | Freestyle |
| --- | --- | --- |
| 2 | Ruthless Ridge, Intimidator, Ruthless | Style Mile, Launch Time, Schizophrenia, Ruthless Jam |
| 3 | Gravitude, The Throne | Kick Doubt, Much-2-Much, Perpendiculous, Throne Jam |

Including the seven Peak 1 entries on the same build, all 20 Single Events
averaged 90.00 FPS during early riding at 90 Hz physics. Samples lasted
6.96 to 35.06 seconds per entry. Each full second starting at a presented
frame contained at least 89 subsequent presentations. The 95th percentile
frame interval was 11.1 to 11.2 ms. Timing excludes menus, countdown and
Replay. These checks leave full descents, connected Career routes and
Steam Deck performance open.

The [game module](../../../src/game/gameplay/session/production_game_module.c)
and [scene drawing](../../../src/game/rendering/frames/gameplay_scene_draw.c)
gate extra frames on gameplay state and available history. Review found
no course-specific limit. The Green Station FAQ and message list ran at
60 FPS for 18.6 seconds while the player clock was stopped.

## Countdown handoff

At the cut to the riding camera, physics could advance one step after
the last camera update. The renderer then sampled step 270 twice.
[Camera history](../../../src/game/gameplay/views/frame.c) now handles
both timings. It advances the rider from the live pose to the next pose
over three display intervals and uses the actual camera timestamps for
the blend. This restores the usual two-step delay without changing physics.

The [pose test](../../../tests/native/frontend/test_menu_physics_pose.c)
covers both camera timings. Linux retests on Metro-City, R&B, Ruthless
Ridge, Style Mile, Gravitude, Much-2-Much and Perpendiculous averaged
90 FPS through countdown and early riding at 90 Hz physics. All 12,090
rider samples advanced in time and riders agreed on each frame.

## Launch Time results

Automatic Replay plays behind the standings. When the recorded run
finished, the [state scheduler](../../../src/game/gameplay/states/state_transition.c)
entered the live finish sequence again. That closed the results menu and
enabled Loading immediately before rewind. The automatic playback fix
kept the menu visible through a complete wrap, but a saved Replay could
still pause at its last frame with Loading on screen and no controls.

The scheduler now ignores the repeated finish request in all playback
modes. On Linux at 90 Hz physics, a live Launch Time finish opened results,
Exit Replay returned to standings and the saved run played through the
finish. The timeline stayed available for [skipping between checkpoints](../replay/Seek%20and%20recovery.md#skipping-between-checkpoints)
and camera changes. Exiting file playback returned to Press Start.

On window close, [Replay](../../../src/game/replay/replay_owner.c) must
release its own reference to the recorded frame before freeing the frame
pool. [Input tests](../../../tests/native/input/test_input_delivery.c)
check that another borrower still blocks release. The
[game module](../../../src/game/gameplay/session/production_game_module.c)
also services pending loader callbacks for up to two seconds after a
window close cancels drawing. A direct window close during Launch Time
playback then exited successfully with no pending clock work.
