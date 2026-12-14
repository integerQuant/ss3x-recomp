# Pose and trail history

[Gameplay frames](Gameplay%20frames.md)

## Immutable trail commands

[Board-trail submission](../../../src/game/physics/board/board_trail_draw.c)
previously retained mutable Player backing. Later per-view fading, index rebuilds,
reset or emission could change already queued geometry. Each draw now copies its
positions, colors, coordinates and selected index lists once; its actual passes
share that immutable snapshot until their commands are destroyed. Partial
submission and abort retain each attached command's own reference. Original
per-view fading and pass order remain unchanged.

This is one visual ownership dependency. Rider poses, cameras, moving-world
objects, particles, movie consumption, deferred retirement and post-draw Sound
still prevent treating repeated live drawing as independent rendering. Main and
independent source review and optimized Debug title/lifecycle compilation passed;
no visual, GPU or sustained performance qualification was performed.

## Retained skeletal poses

The actual [Scene matrix update](../../../src/game/frontend/scenes/scene_pose.c)
publishes immutable scaled/unscaled matrices and bone transforms. Initialization
copies the actual initialized arrays; later updates allocate before matrix mutation
and retain current/previous publication generations. Generations identify native
publications, not simulation ticks. A shared origin identifies one Scene lifetime
and stays alive with borrowed poses, so Scene close/reuse cannot confuse old and
new generations. Private backing exposes only const matrix views.

Primary and secondary mesh draws borrow the current published pose while retaining
the actual Scene for resource bindings. A directly translated intermediate pose
cannot draw before its matrix update publishes it. Allocation/overflow failures
retain the prior publication and propagate through Player/Replay callers; Scene
close drops its references while external pose loans retain their own storage.
Original scaled primary and unscaled secondary palette arithmetic stays unchanged.

Main and independent source review and optimized Debug title/lifecycle compilation
passed. A CPU check passed declared numeric pose updates, current/previous retention,
immutable old values, lifetime origin, Scene close and empty reuse. It uses the real
Scene constructor/update/close owners; it does not load an authored asset or draw.
Camera, attached effects, moving-world state, draw-side updates,
discontinuity/timestamp ownership and interpolation remain required before independent
rendering. Morph ownership is described below. No game/media/window/GPU run was performed.

## Morph publications and queued geometry

Scene poses now retain actual morph weights and an initialized-value mask. Loader
publication marks only prefixes written by real target construction; completed
animation evaluation marks its actual group outputs. Unwritten tails are not
presented as known values, and draws validate every target weight they consume.
Evaluation checkpoints only Scene outputs: a failed evaluation/publication restores
those outputs after the actual registry leave. It does not roll back enclosing
animation advancement, RNG or external services; failed registry retirement retains
the guard. Allocation/overflow errors propagate through errno-returning Player,
Replay and WScript callers while existing eligibility mappings remain intact.

Initial, weight-only and matrix publications have distinct kinds. Only actual
matrix updates advance matrix generation. Weight-only menu/WScript changes retain
the matrix values the original draw would use. Current/previous publications are
not necessarily adjacent physics poses and cannot yet serve as a timed physics
interpolation pair.

Both mesh producers compute morphs from the sampled weight slice using the original
math/cache order. Commands now own immutable copies of the resulting vertex stream;
execution does not reread a later mutable active bank. Actual command destruction
and existing frame/resource transfer own retirement, including partial submission.
The zero-target path keeps its actual stable zero stream and original draw gates.

Main and independent source reviews and optimized Debug title/lifecycle builds
passed. CPU numeric checks passed real target/buffer construction and updates,
known-prefix/unknown-tail publication, kind/matrix generation, zero-target behavior,
copy retention after later rebuilds and original buffer/Scene close. Actual authored
animation failure/registry recovery, mesh draw/GPU execution and sustained cost remain
unqualified. No game/media/window/GPU run was performed.

## Completed physics pose history and sampling

The real Player transaction now assigns a native owner/epoch/completed-step/rate
stamp. It retains each actual matrix publication after the pose phase, validates
the whole selected roster after query/contact retirement, then transfers all
candidate references and increments the completed-step counter without yielding.
An error or abort retains/releases the actual candidates without publishing a
completed physics step. First/second solver phases remain one update. These are
logical simulation stamps; no wall-clock 90 Hz coordinator is enabled.

[Scene physics history](../../../src/game/player/presentation/menu_physics_pose.c)
keeps completed poses separately from initial, weight-only and other Scene
publications. Only consecutive stamps with matching owner, epoch, rate, cut,
origin, shape and captured matrix scale form an interpolation pair. Duplicate or
backward known stamps decline. Placement, Script entry, paused pose updates,
Replay restore and manager reset cut history. Scene close/reuse releases its
references while borrowed pairs remain independently owned. Mutable history
operations require Source serialization; retained snapshots do not require the
live Scene for their data lifetime.

The presentation sampler creates a separate immutable sampled pose. Endpoints
copy original bits; intermediate world-bone positions and known morph weights
interpolate, rotations use normalized shortest-arc spherical interpolation, and
the original affine builder plus captured row scales produces matrices. Unknown
weight cells are never read. Sampled publications have their own kind and zero
Scene generations; they neither mutate physics nor claim a simulation update.
The [presentation clock](../../../src/game/services/process/fixed_clock.c) reads
a copy of the physics clock. It uses active time since the pause-adjusted origin
for both the fractional phase and the absolute render deadline. Missed render
slots coalesce. Overdue physics takes priority and retains its full debt.
The [rider presentation owner](../../../src/game/player/presentation/presentation.h)
accepts a prior frame to suppress duplicate slots at the same rate and epoch.
It returns the earlier physics or render wake time. It requires two adjacent
completed poses for the full draw roster. Every entry must agree on the previous
and current step stamps, including the legacy ticks. Failed acquisition releases
the whole candidate. New history cuts invalidate further submissions.

Primary and secondary mesh commands can consume the same sampled Scene.
They evaluate sparse morph deltas into command-owned storage without advancing
the live double buffer or changing cached weights. Commands retain Scene and
morph resources independently after release of the presentation frame.
Live draws use the original path. Repeated draws, moving World objects,
effects and GPU retirement still need live qualification.

Each completed rider pose now includes position, orientation, shadow direction,
visibility bounds, occlusion sphere and the board bounds for override poses.
The sampled view pass uses the same phase as the skeleton. Board separation
and reattachment discard both earlier poses. Before scene commands start,
[frame acquisition](../../../src/game/player/manager/draw.c)
checks the selected pair against the current rider, scene, effects and cameras.
A discontinuity uses the current scene for a regular draw and defers an extra
draw. Once commands begin, each view still checks its readers and reports
failures without repeating work. Lighting is
evaluated at the sampled hips. Visibility and detail selection stay local to
the draw. Only the original path writes gameplay visibility and suppression.
The sampled shadow uses both feet and the six bound bones. The first visible
view captures a target and retains it for the second view. Command and view
loans remain independent. Release the frame on the Source actor on abandonment.

[Scene submission](../../../src/game/rendering/frames/gameplay_scene_draw.c)
captures the committed cameras, viewports and controller selectors before
submitting either view. Audio continuation runs after visual submission at
the original boundary. A retry resumes the pending audio stage with the
original elapsed time. The sampled scene reuses eligible overlays and skips
extra frames when a coherent sample is unavailable. CPU checks covered root interpolation, override cuts,
shadow origin, projection, viewport, invalid bones and stale preparation.
Actual split-screen, texture and audio retries remain unqualified.

[Board presentation](../../../src/game/player/presentation/board_presentation.h)
captures trails, rider markers and wakes in the sampled rider frame. Trail
colors fade in private storage and indices use separate strip and seam arrays.
The original draw still updates its own colors and index banks. Both paths use
the same index builder and command holds. Wakes copy the active columns and
oldest age from the actual ring. The marker uses the sampled head and a view
mask from the current mode. Frame texture readers cover submission through
both views or discard. The renderer owns queued commands independently.
Numeric checks covered the wrapped trail, every seam slot, truncation and
invalid indices. Real wake construction, advance, emission, wrap and close
passed at 20 and 30 columns with independent vertex copies. The sampled
marker, live effects and GPU output remain unqualified.
