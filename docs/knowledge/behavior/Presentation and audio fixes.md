# Presentation and audio fixes

[Known behavior](../Known%20behavior.md)

## Conquer the Mountain intro

The first Peak 1 movie contains only video. The original Xbox game loads
the `pktrans` sequence, stores 401 as its identifier and sends playlist
event 1. It pauses the sequence during loading and resumes it when the
movie starts. The following rider introduction runs on the same script
channel after the movie.

[Career entry](../../../src/game/gameplay/course/course_phase.c) also sent
401 as the playlist event, leaving the movie silent. It now requests event
1. The [music loader](../../../src/game/audio/music/countdown_music.c)
keeps 401 for the later music and speech checks. The separate Peak 2 and
Peak 3 transitions still request events 2 and 3.

Fresh careers with Zoe on the original Xbox game in Xemu and the Linux
port with Remix produced matching soundtrack cues throughout the movie.
The Linux run continued through the drop into riding and returned to
Press Start on Quit. This comparison covered uninterrupted Peak 1 playback.
Skipping the movie and the later peaks remain unchecked.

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
and anchors it together with the action list. The [layout test](../../../tests/native/platform/test_video_preferences.c)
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
