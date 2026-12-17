# Presentation and audio fixes

[Known behavior](../Known%20behavior.md)

## Career purchases and playlist navigation

The Xbox Music screen lists owned tracks first. In the port, opening the
playlist could show the artist and action for track zero while highlighting
a different song. The [playlist menu](../../../src/game/frontend/options/audio_menus.c)
now uses the sorted selection for the artist, help and action. It refreshes
Now Playing when the track changes, hides the free offer after the sixth
song and keeps purchase prices out of the pause menu. The Music logo now
follows its divider on widescreen displays.

The purchase callbacks used to read the current row again after confirmation.
The [Ubertrick menu](../../../src/game/frontend/riders/rider_uber.c) and
Music retain the item and charge shown in the dialog. The profile services
reject duplicate purchases and insufficient funds before subtracting cash.
Buying an Ubertrick also selects it in the same update.

During a run, opening Edit Playlist suspends Audio. Back previously opened a
second Audio menu, leaving the playlist on the stack. Back now publishes the
song choices, closes the editor and returns to the suspended Audio menu.
Both screens suspend the cinematic viewport just as Pause and Options do.

On desktop Linux at 1920×1080 and 60 Hz physics, Zoe bought Guillotine for
$30,000, selected Slinger and switched back twice without another charge.
Good Times stayed enabled as the only song. After six free picks, canceling
and then buying Glass Danse cost $5,000 once. A fresh process loaded
$2,147,442,897, Big Trouble, Guillotine and Custom Playlist (No DJ) with
seven songs owned and six enabled. Clockworks remained unchecked.
In Pause, removing and restoring Glass Danse survived reopening the editor.
Freeze was locked and could not be purchased there. Back returned through
Audio and Pause to riding, and Quit reached Press Start. These checks
covered the controls and saved data. Audible previews still need a listening
check on hardware.

## Declining the Lodge

The Green Station approach shows Zoe using the handheld before the Lodge
prompt. The [prompt](../../../src/game/gameplay/ui/lodge_prompt.c) correctly
removed the cinematic bars while it was visible, then restored them when
the rider declined. They persisted past the rail and down the course,
leaving only three quarters of the screen height for riding.

Choosing No or pressing B now drops the request to resume that completed
cinematic. The cutscene itself and accepting the prompt are unchanged.
On desktop Linux at 60 Hz physics, choosing No restored full height before,
during and after the rail. Session → Top of run triggered the cutscene
again with its bars intact. B restored full height again. Quit without
saving returned to Press Start and the copied slot and backups matched
their previous hashes. Some normal window closes logged a cancelled
presentation during shutdown. All five Linux runs exited with status zero.

## Conquer the Mountain intro

The Xbox movies contain only video. All three use the separate `pktrans`
sequence. The [music loader](../../../src/game/audio/music/countdown_music.c)
stores 401 as its identifier for later music and speech checks. The three
peaks use playlist events 1, 2 and 3. [Career entry](../../../src/game/gameplay/course/course_phase.c)
used to send 401 as the first event as well, leaving Peak 1 silent. It
now sends 1 and resumes playback as the movie starts.

On first visits to the later peaks, Transport can still be playing a
script when the movie is queued. The [script channel](../../../src/game/scripts/runtime/script_course.c)
treated a second activation as an error and stopped the title at Ruthless.
The original game polls a loading channel, keeps an active channel and
starts a new selection only when idle. The port now follows that order
and preserves any pending prefetch.

The [movie owner](../../../src/game/audio/movie/owner.c) used to start
the clock while the course was loading. This cut about five seconds from
each later movie, including the opening title. Like the Xbox game, it now
queues the file early and waits for the script to start playback before
decoding the first frame or starting audio and timing. Startup movies
still start immediately.

The original Xbox game in Xemu and the Linux port with Remix produced
matching Peak 1 soundtrack cues. On Linux, Zoe used the isolated PEAK
save and Transport to reach Ruthless and The Throne. Captured audio
matched distinct sections of the original transition music. Each movie
ran through the scripted drop into riding. Reloading the unchanged slot
and pressing A during each movie also returned control to the rider.

| First visit | Decoded frames | Time on screen | A to skip |
| --- | ---: | ---: | --- |
| Peak 1 · Happiness | 850 | 28.42 s | Passed |
| Peak 2 · Ruthless | 927 | 30.93 s | Passed |
| Peak 3 · The Throne | 928 | 30.96 s | Passed |

These timings cover the video alone. The first shot after the Peak 3
movie uses an in-game camera. After Transport from Peak 1, the port ran
Peak 1 script 123 against the Peak 3 marker. That placed the camera inside
blue geometry for about four seconds. In Xemu the same marker uses
Peak 3 script 127, which opens on the summit flag before the plane arrives.

[Course entry](../../../src/game/gameplay/course/course_phase.c) runs once
per destination. The [script runtime](../../../src/game/scripts/runtime/script_course.c)
keeps the loaded section available during riding. It treated stage 4 of the
previous load as success for the next destination. Both an empty runtime and
one with a loaded section now begin the Xbox sequence at `D4D0E`. Cancel
channel 0, retire the old filter and course archive, then start the new pair.
Stages 1 through 3 still resume work in progress.

On Linux at 90 Hz in 4:3, the first sampled camera X and Y matched Xemu's
second sample. The flag, summit, approaching plane and drop into riding
were visible. Linux used a copy of the access-only save. The isolated Xbox
profile used the in-game Enter Cheat menu. Earned passes and Deck hardware
remain separate checks.

## Snow Jam Career qualifier

With Zoe in Conquer the Mountain, take Transport to Peak 1, Race, Snow Jam.
Ride left of the orange fence and pass under the race arch without skipping.
The [gate handler](../../../src/game/gameplay/course/course.c) requests
state 1 with argument 1. For a single rider in Career, the
[entry path](../../../src/game/gameplay/states/state_transition.c) queues
groups 2, 3 and 5 in Xbox order. Peak 1 Freeride (`ABC1`) has no entries
for these groups. Snow Jam (`ARA1`) supplies one, eight and one respectively.
Replacing the course scripts on travel restores those choices.

At 90 Hz on Linux the Snow Jam introduction took 9.07 seconds from state 1
to state 2, up from 0.55 seconds. The flyover and rider lineup played before
the qualifier panel, in the same order as Xemu. The flyover script has three
camera paths and the captures show different angles. Metro-City also played
both shots in 9.07 seconds. Continue led through the countdown into racing
on both courses. Other gates, paired challenge prompts and the Green Station
FAQ have separate coverage.

## Starting a course while music is closing

The first 60 Hz Crow's Nest attempt stopped at gameplay activation stage 10,
sound query stage 4 with `EAGAIN`. This stage replaces the frontend song.
The log did not capture the exact child operation.

Closing a stream can submit the close and return `EAGAIN` even if the worker
finishes before the pending I/O count is read. The caller still owns the
unfinished stop. [Music shutdown](../../../src/game/services/game/game_music.c)
now preserves the pending flag for that case. During [course entry](../../../src/game/gameplay/session/owner.c),
a pending music wait with no recorded error returns control to the existing
file pump. The next call resumes the same stop. A failed operation or cleanup
still stops activation. Failure reports include countdown and music stop state.
Crow's Nest loaded at both rates after the change. These successful runs
do not prove the precise race in the first attempt.

## Widescreen Transport menu

The original menu puts the map frame beside the destination list. On
widescreen the list moved right, but the frame stayed at its original
position and covered letters in all three lists. The [group draw](../../../src/game/frontend/ui/group.c)
now keeps both frames with the map. Moving the list separately left too much
space on wider screens. The [list offset](../../../src/game/frontend/menus/menu_layout.h)
now follows the map with at most 24 extra logical units for locks and
checkboxes. Selection bars extend to the left edge and end beside the labels.
The 4∶3 positions stay unchanged.

Live review on Linux at 1280 × 800 with Remix covered the seven pause actions,
locked peaks, goals, Freeride and Race lists, confirmation and cancellation.

## Transport and Single Event navigation

Pressing B on All Peak Jam in Transport could close the game. The Xbox map
uses four goal rows per peak and up to eight destination rows. Hidden menus
retain their selections and send a notification when deactivated. The port
had already switched to the goal list when the fifth event lost focus. It
treated that row as an invalid goal and stopped with a range error.
[Map focus handling](../../../src/game/frontend/mountain/map_ui.c) now reads
each row from the menu that owns it, including on repeated closures.

The Race panel hides unused rows. Switching to Freestyle now restores all five
labels, and switching away from platinum progress restores the next medal
hint. Peak summaries and the Earnings panel share the inclusive completion
check used by the map. Locked entries no longer offer Select. The
[Transport marker](../../../src/game/gameplay/world/world_map.c) follows the
rider's course even while browsing another peak.

In Single Event, the orange 3 overlapped the map heading on widescreen.
The badge belongs to the background template while the heading belongs to
the map. The [header layout](../../../src/game/frontend/ui/group.c) now
positions both together and measures the title before drawing the divider.
Backing out of My Rules also restores the selected course and event, mode
and peak. Entering from character setup still starts at Peak 1.

On desktop Linux with Classic at 1280 × 800 and 60 Hz physics, B returned
from All Peak Jam and the last Freeride row on every peak. Both No and B
canceled transport. Traveling to Intimidator moved the marker from Peak 1
to Peak 2, where it stayed while browsing Peak 1. My Rules returned to
Happiness Jam, Throne Jam and Intimidator. A fresh visit reset to Peak 1.
The isolated save, image and metadata retained their hashes. The layout
test passed. The earnings boundary and platinum transition were reviewed
in source and still need saves with those results.

## Single Event results and Settings

Next Event used the Single Event controls but left Select visible on locked
peaks. The [map](../../../src/game/frontend/mountain/map_ui.c) now checks the
same peak access for the prompt and the action on both screens. In the
[records list](../../../src/game/gameplay/ui/screen9.c), B used to do
nothing. When browsing from results it now chooses Return even with Save
Records highlighted. Automatic record prompts keep their Continue action.

Save Replay and Save Records share an Xbox dialog with separate groups for
icons and labels. The [widescreen layout](../../../src/game/frontend/menus/menu_layout.h)
moved only the icons, covering the text. Both groups now keep their positions
inside the centered dialog. The [video settings](../../../src/game/rendering/display/fe_video_settings.c)
title used the help text margin and overlapped the orange 3. The screen now
positions it like other headings and measures the current title for the divider.

Desktop Linux checks used Classic at 1280 × 800. At 60 Hz physics, Next Event
rejected both locked peaks after Crow's Nest. B returned from the course list
through mode and peak selection to results. Reopening the map started Metro-City.
At 90 Hz, Launch Time results accepted B on either records action. Both saves
reopened with separate Save, Previous and Delete prompts. An empty Replay slot
hid Delete. The Throne started from Next Event and the saved Launch Time Replay
played from Options after quitting. Applying a terrain change showed the full
confirmation heading. Revert restored Maximum and B returned to a responsive
main menu. The isolated career profile retained its original file hashes.

## Widescreen menu snow

The original `snowanim` screen has 20 sprite tracks. Nineteen finish with
their horizontal pivot beyond the 640-unit canvas. Widescreen exposed those
stationary end poses. The [sprite draw](../../../src/game/frontend/ui/sprite.c)
extends horizontal travel around the center by the full display margin plus
half the sprite diagonal for rotation clearance. Translation follows the
animated pivot after rotation, leaving sprite dimensions, key timing and
the original 4∶3 view unchanged. Only the main target uses the correction.

The Linux [layout test](../../../tests/native/platform/test_video_preferences.c)
checks rotated end poses through ultrawide sizes and unchanged 4∶3 geometry.
Both titles compiled. In-game visual review remains open.

## Particle flashes on Windows

Snow Jam recordings showed a blurred patch obscuring the rider for a single
frame. Coloring each draw family separately identified tracked particle
sprites. A second shader probe showed extreme projected sizes at the camera
plane. The original path could hand a zero divisor or invalid projected
center to the driver.

[Particle projection](../../../src/runtime/shaders/vulkan/vertex_numeric.glsl)
now rejects nonpositive projection depth, size divisors and diameters,
nonfinite results and out-of-range depth. It emits a finite clipped point.
Weather uses the same check as wrapped, animated and tracked points. The
animated and tracked shaders reject expired and invalid lifetimes before
evaluating motion, and both track layouts skip inactive rows. Valid points
keep their computed sizes. [Offscreen coverage checks](../../../tests/native/fixtures/renderer-version-fixture.inc)
exercise all five layouts.

## Triangles at the camera plane

Four captured Snow Jam flashes had an edge meeting the center of the image
even when the rider was lower. They differed from the blurred sprite flashes.
The previous shader reconstructed clip coordinates by multiplying the
window position by W. At zero W that also erased the direction and depth
needed to clip a crossing triangle.

The [shared geometry transform](../../../src/runtime/shaders/vulkan/vertex_numeric.glsl)
keeps the scaled numerator when the reciprocal would exceed its finite
limit. The camera-plane result retains direction and depth with zero W.
Ordinary vertices keep the original window rounding. Indexed strips also
account for their separate depth divisor. A crossing billboard covered all
16 expected pixels in one direction and none in the other on Windows.
The capture did not identify the offending draw. Live confirmation remains open.

## Windows display changes

The initial factory accepts at most 2048 per axis. Larger automatic desktop
sizes now use the regular startup surface until runtime target adoption.
[Presentation](../../../src/platform/common/frame_present.c) previously
reissued the window mode for image quality changes. When window geometry
and presentation are stable, it now retires affected frames and refreshes
quality and gamma in place. A different presentation mode still rebuilds
the Vulkan presenter. On Windows, switching between SMAA and MSAA 2× and
back avoided a window mode change. Resolution changes and rollback need
further testing.

[Anti-aliasing](../presentation/Anti-aliasing.md) documents the larger SSAA
targets and direct sampling. The offscreen check compared complete FXAA and
SMAA pixel output with the isolated copy path, including the untouched border.
The high-resolution check held both target sets during readback and checked
the last pixel at each resolution.

## Windows mixer timing

The [mixer thread](../../../src/game/audio/device/thread.c) previously added
an integer millisecond delay to a fresh clock reading, carrying the fractional
part into each wake time. It now sleeps to the calculated millisecond boundary
and requests Windows multimedia scheduling for the worker lifetime. The
10 ms cadence, missed-deadline backoff, ring lead, sample conversion and
gain are unchanged.

The [device mixer](../../../src/game/audio/device/engine.c) used to convert
each six-channel PCM sample four times while routing it to the output buses.
It now converts each input once per 32-frame chunk. Each bus still receives
the same sequence of gains, including repeated routes and partial final
chunks. Pitch and filter output retain their original priority. The Windows
device test checks silent ring delivery and reopen. It cannot establish
audible quality.

The optional trace counts full-scale samples at the six-channel ring and
decoder short reads per stream. The Windows device check completed startup,
playback, shutdown and reopen. The run that motivated this change had no
recorded endpoint starvation. The source of audible crackle remains open.

## Remix presentation

The original [pause panel](../presentation/HUD%20and%20frontend.md#widescreen-menus) reaches
the left edge at 4:3. The early widescreen offset left a gap, and Remix v0.6
replaced the panel with individual bars. The v0.7 layout restores the panel
and anchors it together with the action list. The original inset left the
icons too far right on widescreen and the replacement art nearly filled
each row. The panel now sits farther left and the smaller [Remix icons](../../../src/game/gameplay/ui/choice.c)
stay centered on the white strip. The [layout test](../../../tests/native/platform/test_video_preferences.c)
checked offsets and icon size at 4:3, 16:10 and 16:9. The [live 16∶10 check](#widescreen-transport-menu) covered the Career pause panel.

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
[Page-specific guides](../host/Native%20installation.md#remix-v0) follow those buttons.
The 1920 × 1080 menu captures show full-width backgrounds and clear space
between the grips in both layouts. The B guide was narrowed afterward in
the pack and checked against the source vertices offline. The first desktop
pass logged a cancelled presentation on window close. The final pass exited
cleanly. The 4∶3 edge treatment and other screens remain open.

## Draw rejection, input timing and sound recovery

### Texture clears and rider shadows

A texture clear precedes the draw that uses it. Combining them could lose
the clear if the CPU rejected the first packet or Vulkan rejected the first
draw during preparation. The [queue](../../../src/game/rendering/startup/graphics_owner.c)
now flushes earlier work before reporting a packet error. With a usable
device, the [image owner](../../../src/runtime/vulkan/surface.c)
submits a standalone clear when preparation rejects the first draw. A later
rejection submits the clear and the prepared draws together. The owner
retains the target through retirement and reports the original draw error.

[Offscreen checks](../../../tests/native/fixtures/renderer-version-fixture.inc)
verified exact pixels, submission counts and released references for both
draw rejections. The check exercised CPU packet rejection and the standalone
clear separately. Live transport failure and device loss remain untested.

The game shares one rider shadow capture across views. Both ordinary and
sampled draws could mark it complete before a usable target existed.
[Drawing](../../../src/game/player/manager/draw.c) now sets
the marker after capture or confirmed reuse. The pose check recovered
after invalid bone data. A production same-frame retry and split-screen
target reuse still need observation.

### Controller timing and animation

At higher frame limits the regular physics path used each controller poll's
finish time to place the latest step. Uneven polls moved the interpolation
clock. [Scheduled deadlines](../gameplay/Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
now determine presentation phase. CPU checks at 144, 180 and 400 FPS covered
uneven arrival, overdue samples, gaps and recovery. Compare motion in play
before drawing conclusions about visible jitter.

### Character speech and World buffers

Character selection can legitimately decline speech when all ten mapping
slots are occupied. The menu treated a native registration failure the same
way and discarded the request. [Character audio](../../../src/game/frontend/scenes/character_audio.c)
now reports errors while keeping uncommitted requests. [Pose setup](../../../src/game/frontend/riders/setup_pose.c)
can resume audio without selecting another animation. [Speech construction](../../../src/game/audio/speech/speech.c)
also checks for an existing owner and allocates voice storage before publishing.

Xbox allocates World sound buffers in slots 3 and 12 and releases both on
exit. A failed native allocation could mark an empty slot occupied.
[Effects](../../../src/game/scripts/sound/script_sound_effects.c) commit
the mode with the buffer. A failure before the first standalone allocation
also left an error that World cleanup could never consume. [Sound startup
and shutdown](../../../src/game/audio/process/sound_process.c) preserve
the first error through retirement and allow the next load to start cleanly.

[Audio checks](../../../tests/native/audio/test_movie_audio.c) covered both
slots through allocation failure, retry, release and reuse. They also covered
exclusive speech publication, mapping refresh, a full table and a closed
owner. Menu playback and failure during a full World load remain open.
