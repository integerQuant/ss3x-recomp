# Scene and menu fixes

[Known behavior](../Known%20behavior.md)

## Gear and Uber Tricks previews

The [gear camera](../../../src/game/frontend/equipment/pose.c) had reversed
the original eye and target. The shop also suppressed the equipped rider while
showing the item. Both gear screens now request the rider with the corrected
view. Equip Gear and its Head submenu showed the rider on Windows. Buy Gear
still needs a visual check.

[Menu animation](../../../src/game/frontend/animation/update.c) rejected
the completion action for Uber previews. The preview now returns to its
menu idle through the existing selection and fade path. Three previews,
including interrupted playback, returned to the menu in a Windows test.
Gameplay trick selection is unchanged.

## Event presentation gaps

The Xbox event script and results logic run on the original game clock.
The port previously offered independent draws during racing and pause
but lost them before the start gate and after the finish. One owner trace
showed 60.05 and 60.29 draws per second in those phases at a limit of 144.

[Scene presentation](../gameplay/Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
now draws between these updates when a complete scene is available. The
original 60 FPS setting bypasses the new path. The [owner profile](../gameplay/Gameplay%20status.md#independent-timing)
showed extra draws during both phases with no event fallback. During the
[wall intro](../presentation/Render%20snapshots%20and%20scene%20costs.md#starting-wall-draw-cost), extra
draws reused five opponent shadows per view. Intro performance still
fell below the 144 FPS target.

## Missing rider shadows

The owner could see a board shadow without the rider. The original Xbox
capture assigns a strength of 0.3 to the rider. The port sent zero in
the three color channels for every body part. The terrain blend multiplies
the destination by one minus the sampled color, so the body left the
surface unchanged.

[Shadow capture](../../../src/game/player/manager/draw.c)
now uses the original [rider strength](../../../src/game/player/presentation/shadow.c)
for both regular and sampled poses. Bindings and board flex retain their
mode-dependent value. Both share the [longer projection](../presentation/Render%20snapshots%20and%20scene%20costs.md#rider-shadow-distance).
Check snow contact, high jumps, wall shots and distant opponents in an owner run.

## Lights showing through scenery

On-screen [light markers](../../../src/game/gameplay/session/owner.c)
used a previous visibility result to brighten the sprite and bypassed
the scene depth comparison. Even a narrow visible part could light the
entire sprite. The renderer now tests each fragment against the current
scene and uses [scaled coverage](../presentation/Render%20snapshots%20and%20scene%20costs.md#light-visibility)
for the glow. Check partial cover and camera movement past solid objects.

## Audible fireworks without a visible burst

The owner heard the sound but saw no burst. The animated vertex
shader used the emitter's world position as a velocity. This
could send the burst outside the area the camera and culling code expect.
The [particle calculation](../presentation/Render%20snapshots%20and%20scene%20costs.md#animated-particles)
now follows the same trajectory as the bounds.

Snow Jam launches six emitters in pairs before the second orange ramp.
The native draw stream contained the points, but the port applied a scale
of 6 where the Xbox uses 500. The [raw emitter layout](../../../src/game/scene/particles/curve.h)
also exchanged the spread at word 6 with the end radius at word 51.
The grid effect groups had corrected this locally. All raw descriptors now
share the Xbox layout and the [renderer](../../../src/game/rendering/renderer/owner.c)
supplies the original scale to the particle paths.

The Xbox launch and draw calls in Xemu establish two size curves.
The first starts at 25 with a spread of 15 and ends at 100. Its three
draw coefficients are 1,250, 7,500 and 37,500. A later burst starts
at 67.6 with a spread of 25 and shrinks to zero. The grid emitter
component check covers both sets of coefficients.

Linux captures at 60 and 90 Hz show sparks between the trees above
the second orange ramp on entry and restart. At race time 13 seconds
the full burst was visible at 7% as in Xemu. On a slower approach
at 90 Hz, trailing sparks were still visible at 15 seconds. Exact
sound alignment and hardware coverage remain open.

## Starting wall riders

The owner saw missing riders in Snow Jam and riders tilted into the floor
in Metro City. The initial trace had six loaded riders in both intros. Snow
Jam admitted 634 of 756 rider draws and Metro City admitted all 2,520.
These counts cover visibility decisions. They cannot establish what the
camera actually showed.

The original Xbox script applies course heading about the vertical axis.
The native [rider transform](../../../src/game/scripts/player/transform.c)
used that heading as roll when applying relative offsets and posing the
rider. It now matches the original axis order and the camera. This keeps
a level starting direction from tipping the rider or pushing a lateral
offset underground. The [intro profile](../gameplay/Riders%20and%20world.md#rider-pose-discrepancies)
can distinguish orientation and pose publication from culling. In a later
owner trace all 3,666 rider observations passed visibility. All 2,508 scripted
samples had an upright axis and a bone snapshot. The owner confirms the starting wall positioning is fixed.

## Loading screens and overlay labels

The [game-state fade](../../../src/game/services/modes/game_state_fade_draw.c)
used the menu projection. At 1920 × 1080 it exposed the leftmost 240 pixels
of the previous screen during three fades between My Rules and Snow Jam.
The fade now uses the full frame. Recordings at 60 and 144 FPS limits
showed full coverage. Two short dark intervals remain. The [loading hint](../../../src/game/frontend/loading/pre_game.c)
precedes the [course card](../../../src/game/frontend/loading/game.c),
then the game fades into the start gate. The card was visible for about
0.4 seconds on this machine. Loading durations and state changes are intact.

## Start gate flags

The [surface effect manager](../../../src/game/grid/effects/surface_effect_manager.c)
advanced wind on every update but published each flag mesh on alternating
ticks. Each entry now keeps two successive vertex positions per point.
At 60 FPS the draw takes the latest positions. At higher limits both views
use the same clock sample to interpolate between updates. Each [mesh strip
command](../../../src/game/scene/mesh/strip_producer.c) copies
its positions. Original backing selection, colors, texture coordinates,
random draws and Replay data stay with their existing owners.

Matched Snow Jam recordings at 60 FPS showed smoother flag motion. A second
check at a 144 FPS limit used 60 Hz physics. Other courses, Replay restores
and split-screen need live review. Window close still reported a World
retirement error in these sessions.

## Loading background alignment

Two loading pages placed a full background one pixel to the right, so
the renderer treated it as an inset image. The [wide layout](../presentation/Resolution%20and%20widescreen%20layout.md#widescreen-layout)
aligns those backgrounds and keeps progress text with its corner art.

The desktop overlay used literal CPU and GPU labels from another system.
The debug launcher builds a private MangoHud configuration for each run
with local hardware names and the overlay frame limiter disabled. It uses
generic labels when identification is ambiguous. Desktop settings stay intact.

## Closing from event selection

Closing the window with the course map visible left the map texture
service busy. Ordinary release schedules the image for removal fourteen
frames later. Shutdown destroyed the renderer before those frames could
run. The [outer process](../../../src/game/services/process/outer_process.c)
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
