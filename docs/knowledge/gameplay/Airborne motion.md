# Airborne presentation

[Gameplay frames](Gameplay%20frames.md)

[Board and flight sampling](../../../src/game/physics/contacts/contact_sample.c)
keeps the original trajectory integrator. The 90 Hz sampler now applies the
fraction of each interval to position and velocity as a delta from its
last complete state. Rebasing replaces that time origin. The old 10 ms
cutoff remains on the 60 Hz path, including wall prediction. CPU checks
cover two seconds of samples at both rates and agreement where steps meet.
The [reported judder](../behavior/Racing%20and%20Replay%20fixes.md#three-step-disturbance-in-flight)
still needs a comparison under live collisions, rotations and landings.

[Camera history](../../../src/game/gameplay/views/frame.c) stores
each view at the physics step it observed. At 90 Hz cameras can arrive one
or two steps apart. Regular and extra draws sample both camera and rider two
steps behind, about 22.2 ms. At 60 Hz they keep one step of history. A live
fallback sets a lower bound for reentry. Cuts require fresh history.
The [avalanche effect](../../../src/game/gameplay/session/final_managers.c)
reinstalls the view before drawing particles. It uses the sampled camera
when available so the player and terrain still see the same view afterward.

Before the start gate and after the finish, [scene draws](../../../src/game/rendering/frames/gameplay_scene_draw.c)
use the last two completed event updates. The camera and riders share one
step of delay. An ownership, projection, view, roster or pose discontinuity
starts a fresh pair. Unavailable scene data leaves the regular draw in place.
Extra frames reuse captured HUD commands. They do not run scripts or
advance effects, Replay, input or audio. Pause uses the frozen scene.
The next update retires the overlay. Exit releases both pose histories.

[Player steps](../../../src/game/player/physics/step.c) record the
rider transform, stance, clip and trick phase when composing the skeleton.
A later contact correction moves its reference point with the bones. Changes
to the rider after composition still reach physics and visibility independently.

[Pose history](../../../src/game/player/presentation/menu_physics_pose.c) samples
[trick returns](../behavior/Racing%20and%20Replay%20fixes.md#returning-from-an-airborne-grab)
directly while the [main animation list](../../../src/game/player/animation/process.c)
contains an active or fading grab, tweak or Über clip. Stance reversal,
landing and returns without a trick clip normally use four steps of easing
at 60 Hz or six at 90 Hz. A hip rotation over 30 degrees in one step
during flight or recovery starts a new blend. Its duration increases with
the angle still visible, reaching about a quarter second for a half turn.

The [pose sampler](../../../src/game/frontend/scenes/scene_pose.c) moves
the last displayed skeleton with the rider. It carries small changes in
heading only within the same stance and movement mode. It aligns the hips
before blending the limbs, then applies the shared part of the turn around
the moving hips. Opposite ends of a turn can otherwise pull the limbs
through the body when blended in world coordinates.

On [touchdown](../behavior/Racing%20and%20Replay%20fixes.md#sideways-slide-at-touchdown)
the last airborne skeleton already includes the rotation around the hips.
[Leaving the spin](../../../src/game/player/state/transition.c) folds the
same pivot offset into the rider position after skeleton composition.
For the first ground blend, the sampler measures travel from that
[post-contact position](../../../src/game/player/physics/physics_history.c)
to the new pose origin. Later steps use the two composition origins.
A detached board, wipeout, incompatible skeleton, scale change or history
cut prevents carryover. Rendering samples both endpoints at the view time.
CPU checks cover both rates, early clip changes, stance reversal, release,
landing, immediate jump, wipeout and retained snapshots after a cut.

`NATIVE_AIR_LAYER` records each active or fading layer's clip time, gain,
target and remaining fade during a trick. `NATIVE_AIR_SAMPLE` records time, stance, trick phase and sampled board
transform for the first rider. `NATIVE_AIR_SPIN` records both rotation
goals, angles and offsets at composition. `NATIVE_AIR_HIPS` pairs the newer
simulation endpoint with the orientation on screen. Compare consecutive
samples within one history. `NATIVE_AIR_BLEND_SKIP` leaves the completed pose available.

[Air and boost samples](../../../src/game/player/presentation/ribbon_presentation.h)
build bounded vertex copies from the available rings and sampled hips,
board and rider axes. Air planes copy the three-slot owner by value. Each
rider retains the selected textures across views. The geometry builders
also serve the original draws. CPU checks covered both air styles, full
ring wrap, unwritten boost entries, edge-only output and independent storage.
PC13j keeps three completed effect updates alongside the camera timestamps.
Each presentation takes discrete values from the last row at or before
the delayed time rounded up to a nanosecond. The marker and ribbon anchors
use the interpolated pose. Trail geometry has separate history, frame and
command references. A missing row or failed publication blocks sampling.
CPU checks verified row selection at 180 FPS and independent ring copies.
Live roster changes, texture rebinding and GPU retirement remain unverified.

PC13k passes the scene camera snapshot to the sky transform and to World
visibility collection. Frustum bounds use the supplied camera depths with
the active renderer matrices. Direct callers retain their selected-view path.
Numeric checks covered translated and identity matrices and independent
near and far depth changes. The scene still takes its snapshot from the
active view layout. A complete sampled scene needs the remaining particles,
deferred work and lens updates to respect their original update cadence.

PC13l connects [sampled rider particles](../../../src/game/player/presentation/particle_presentation.c)
to the effect rows. Active pairs and color tracks copy their full rings.
Each draw uses private emitter state and the original track producers.
Spark geometry, per-view anger indicators at the sampled head, spray,
forearm glow and attached effects follow the original roster pass order.
History and readers share ownership until retirement. Numeric checks covered
65 paired and 43 colored entries, independent copies and capacity rejection.
Real emitter submission and GPU texture retirement remain unqualified.

PC13m connects the [sampled scene entry](../../../src/game/rendering/frames/gameplay_scene_draw.c)
to the player frame owner, sky, World collection, effects, riders, objects,
fog, lens and terrain. The schedule retains the delivered slot without
keeping scene loans. Extra draws skip deferred advancement and use temporary
lens projections over held markers. They issue no lens queries. Renderer
tail callbacks distinguish sampled frames from original query banks. CPU
checks covered seven rates from 60 through 240 FPS, duplicate requests,
split-view bank reuse and counter wrap. The entry queues only 3D commands.
Host dispatch, overlay reuse, actual renderer submission, World effect side
effects, query retirement and shutdown remain open.

PC13n supplies the sampled camera through the World effect context.
Snow and rain use temporary wrapped origins relative to the last original
draw. Grouped emitters submit private per-object bounds and targets.
Sampled draws skip scripted splash resets and wait for pending transition
captures. CPU checks covered repeated offsets, wrap crossings and both
boundary signs. Dynamic actor and terrain weather commands still need
qualification across real command banks.

PC13o extends the guarded scene entry through renderer submission. The
[command banks](../../../src/game/rendering/commands/command_banks.c) copy the
original UI and timer commands before sorting. Glyph, billboard, line and
strip chains keep their vertex spans, matrix slots and texture references.
Each extra frame uses independent command ownership and aligned vertex
offsets. A stale row, changed display size, texture replacement, pre-scene
fade commands or unsupported UI commands prevent reuse. The packet retires
on replacement or schedule close. Numeric checks covered both strides and
out-of-range offsets. UI callbacks, sound and timer updates remain on the
original path. The host does not dispatch this entry yet. Align original
scene draws with the sampled timeline before enabling mixed cadence.
Real HUD capture, presentation and shutdown need qualification.

PC13p connects the production module to the idle Source loop. The guarded
schedule targets 180 FPS. A due input row or physics step takes priority.
A pending physics continuation waits before any draw. An idle submission
services callbacks and returns to dispatch without counting another update
or changing the original rate smoothing. The next wait uses the earlier
presentation or physics deadline.

Regular draws and idle submissions share the delayed two-view camera, rider
and effect samples. When late, the regular draw keeps the current render slot
and limits sampling to the committed physics window and newest camera.
A live fallback sets minimum camera and rider times for reentry. Extra draws
need a matching overlay for the current input row. Only regular draws advance the roster,
shadow flags, trail fade and indices, live emitters, lens queries, weather,
deferred retirement, UI and audio. The supplemental path holds an actor
operation through submission and treats failure after admission as terminal.

Optimized Debug title and lifecycle builds passed. CPU checks covered eight
rates including 180 FPS, unchanged outstanding physics debt, two-camera
alignment, fallback bounds and late draws. These checks did not exercise the
host loop, command retirement or actual presentation. Evidence is in
`.local/context/present-loop-20261211`.

## Camera recovery

At 90 Hz a live draw can retain its HUD row and render slot when the
camera and effect timestamps match the committed step. Extra draws wait
for a subsequent physics completion and a new slot. They require adjacent
rider poses in the same history and the current row, generation and epoch.
Until a second camera arrives they use the exact post-cut view and effects.
A regular sampled draw still requires a camera pair.

The [sampler](../../../src/game/gameplay/views/frame.c) advances through
the first pose pair at half speed for two physics ticks. This restores the
usual two-step delay without moving backwards. A second camera one or two
ticks later uses its actual spacing. Another cut drops the prior anchor.
The 60 Hz path is unchanged. The CPU fixture covers both camera spacings,
the held view, a second cut and return to the delayed timeline. Check
NATIVE_SCENE_REJOIN against accepted presentations in the next authorized run.

## Frame bank rotation

PC13q separates regular draw count from physical bank rotation. Previously
every submitted draw advanced the same renderer counter. Two extra submissions
per regular draw would triple the warp phase increment and shorten waits for
model replacement, grid reload, map images and transition captures.
Both counters start with the four original setup rotations. Only regular
rotations advance the count used by those consumers. This also preserves
their time base across schedule handback. Supplemental submissions still
rotate real command banks, streams, matrices and query storage. Renderer
profiling includes both counts and marks supplemental frames. Reader releases,
texture cleanup and GPU completion retain their original owners.

Title and lifecycle builds passed. CPU checks compared the eight warp matrices
over 120 regular draws with two extra rotations per draw, checked the next
regular rotation and exercised signed counter wrap. GPU submission and live
retirement remain unqualified. See `.local/context/render-sequences-20261211`.

The optimized Debug title and lifecycle builds passed. CPU timing checks used
60 seconds of declared deadlines per rate at 30, 60, 90, 120, 144, 165, 180 and
240 FPS. Each finished 5,400 physics steps. At 180 FPS the 10,800 deadlines
alternated zero and one step. Checks also covered pause, debt, overflow, stale
pose refusal and sampled morph output with unchanged live backing. These are
numeric and lifetime checks. No window, game or GPU ran.

Main/independent source review and optimized Debug title/lifecycle builds passed.
One CPU check passed declared numeric matrix publication/history, weight-only
exclusion, scale/stamp/cut refusal, 60/90 rate metadata, exact endpoints, middle
translation/rotation/weights, antipodal quaternions, held-data close/reuse and real
empty-manager epoch/cancellation/reuse. This is not authored skeletal, actual
nonempty Player step, GPU, sustained high-refresh or 90 Hz gameplay acceptance.
No game, media, window or GPU run occurred.
