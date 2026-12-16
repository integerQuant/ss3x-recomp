# Riders and world

Riders consume real input, animation, surface/actor contacts and course geometry.
Their state feeds scoring, effects, cameras, Sound and Replay. PlayerManager owns
the full phase order and advances its tick only after a complete frame.

[Gameplay status](Gameplay%20status.md) records current normal-title progress:
brief responsive play and NPC models, corrupt geometry and an unresolved native
error. Whole-frame fidelity and sustained riding remain open.

## Current implementation facts

- Production rider speed limits are now initialized by the original startup work.
- Secondary course paths use remaining distance; primary trick paths use forward
  distance. Their original conversion methods must remain distinct.
- Human jumping does not require the AI-only jump-region marker. The authenticated
  Junction primary paths do not contain that marker.
- Course changes retain real Script, World, Player and renderer ownership across
  streaming, entry, cancellation and retirement.

Selected Human, Computer, actor and Mission rosters now use the original draw
selection and effect order. Override culling uses actual Board bounds; anger icons
and single-Human pulse rules have native consumers. These integrated, independently
reviewed changes remain unverified. [Roster drawing](../../../src/game/player/manager/draw.c)
and [anger drawing](../../../src/game/player/effects/anger_draw.c) own them.

Whole-Grid shutdown source is integrated across model/object/avalanche/Sound
borrowers, with retained per-group cleanup and explicit consumed-error outcomes.
It builds; normal title menu progression passes, while whole-shutdown acceptance
remains open.

[Rider loading](Rider%20loading.md) owns the current load/reset and selected-roster source repairs.

## Frame cancellation

The integrated production source joins Manager phases,
Focus/Danger, real reset, gameplay states, WScript and simulation with separate
operation/cleanup errors. It also joins Human, Computer and Mission retirement
through actual Script scopes, resources, files, scenes, textures and the Manager
animation source. Consumed children report their outcomes before their owner is
reset or freed; later waits retain both earlier failures. Scene retirement refuses
new draw borrowers from its first release while existing strong loans remain real.

Frame borrowers retire before state teardown, while simulation keeps its actual
Sound and Script loans. Failed-reset abort does not repeat reset effects, and
State2 native abort does not start normal exit/reset/Sound work. Real partial
construction batches retain their exact retirement authority. Script leave keeps
the live Player services needed by its genuine reset callback until detach ends.
Ordinary production frame order and tick advancement remain unchanged.

The frozen batch and its missing child bodies have been composed into production.
Whole-frame cancellation, course transitions and reuse remain unqualified through
the normal title; historical component evidence retains its original limits.

## Open integration

Moving-rider course changes currently wait in Replay reset while a statistics
frame is retained. Rendering continues; the observed wait was not a GPU deadlock.
An earlier four-lifetime map result remains useful lifecycle evidence for its
previous inputs. It does not qualify the later moving-rider integration.

A genuine trick now reaches air, active method and positive in-progress metrics.
Complete visible output, successful landing/banked score and full reuse are not
established by that intermediate result. Replay actor handling remains required.

## Track candidate admission

Original nearest-path queries leave nearest coordinates unwritten when there are
no segments. Ordinary track reselection and non-icon recovery next compare path
length minus the original margin with travelled distance; empty candidates fail
that gate before those coordinates are consumed. Native admission incorrectly
returned unsupported before that safe rejection. Both consumers now preserve the
original gate order. Icon recovery bypasses the length gate and retains its
unsupported empty-path guard. Source review and production-title compilation
passed; this is not
an attribution to the captured second-physics failure.

## World-object tint

The [shared patch producer](../../../src/game/scene/patches/producer.c)
now resolves live Avalanche tint at the original lit-strip stage for static,
actor, crowd and sky model submissions. The former static-world-only lookup left
other real callers without a tint source, and the crowd path still refused this
otherwise backed operation. Both now use the common producer.

Each [grid object](../../../src/game/grid/objects/object.h) supplies its real
identity. A clone uses its own copied/current definition index, while its existing
source query loan retains a typed ancestry chain for identity validation. This
preserves inherited indices after source re-registration, explicit registration
of a clone, clone-of-clone and restored pool handles. Retired or unrelated backing
is refused. Clone retirement clears ancestry before releasing the source loan;
normal construction/reuse resets it.

Tint pointers are borrowed only during synchronous lighting calculation. Queued
commands retain copied lighting values, and the renderer preserves the actual
lookup error; animated and ordinary crowd draws propagate that first error.
Numeric tint arithmetic, registration, active-node/sample/fallback selection and
original per-strip order are preserved. Main and independent connected reviews
and production-title compilation passed. Authored appearance and runtime
streaming/retirement variants remain unqualified; this does not attribute the
reported whole-screen tiling or terrain cracks.

## Preserve

Real motion, FP order, surface behavior, input response and clocks. Do not clamp
invalid physics values or inject momentum, poses or contact results to pass a test.
Implement missing original producers and callers instead.

Code: [rider initialization](../../../src/game/player/state/process.c), [path regions](../../../src/game/player/state/track_regions.c),
[course progress](../../../src/game/player/manager/state3_course_progress.c), [course transitions](../../../src/game/gameplay/states/state_transition.c).
See [Replay](../replay/Replay.md), [HUD/frontend](../presentation/HUD%20and%20frontend.md) and [evidence](../Evidence.md).

## Rider pose discrepancies

The owner reports feet clipping the snowboard, misplaced floor-clipping riders in
the Metro City intro with an approximately 45-degree tilt, and occasional
[snaps to neutral](../behavior/Racing%20and%20Replay%20fixes.md#returning-from-an-airborne-grab)
after an airborne trick. The foot and intro reports remain separate issues.

The primary skinned mesh draw incorrectly used unscaled bone matrices. Original
pose generation produces both unscaled and scaled matrices; its primary palette
multiplies the scaled matrices by inverse binds. Native now uses that same source
and multiplication order for shared/separate mesh variants. The secondary draw
intentionally retains its original unscaled source. Matrix allocation, initial
identity scale, rider scale and pose-matrix update consumers were reviewed.
This is a candidate for the foot/board discrepancy, not verified visual repair.
Production-title compilation passed; runtime appearance qualification is pending.

Review of marker angle extraction, board-relative foot IK, trick phases,
animation event advancement and the completion callback found no mismatch
in those paths. See [airborne presentation](Airborne%20motion.md#airborne-presentation)
for how the renderer handles trick releases.

An original Metro intro candidate positions riders relative to the first
human's authored spawn. The examined race directions are horizontal.
[Starting wall riders](../behavior/Scene%20and%20menu%20fixes.md#starting-wall-riders) covers the
relative rotation error. The target supplies roll, pitch and heading in
that order. The relative matrix applies heading, pitch and roll in reverse
slot order, then the pose adds each angle to the matching authored axis.
The movie transition can advance scripts while skipping player updates,
but it also skips player drawing. The in-course shot needs separate review.

The candidate's initial selection resolves deterministically in the original Player
bank. Offline clip/model inspection identifies rider, morph and board groups and
local root channel mappings; those values still require the actual model, sample,
blend, scale and Player transform before establishing world tilt or floor clearance.
The original loader also rebases board-group parent indices before the global
pose lookup, matching the native path.
Default-off existing equipment tracing now records successful Script entry,
motion and visible draw with the actual actor/task, clip/time, local and Player
transforms, Scene publication identity and live/published hips/board roots.
With frame profiling enabled, [rider drawing](../../../src/game/player/manager/draw.c)
records each intro rider's vertical axis, pose generation and published
head and board heights when available. A missing snapshot has its own flag.
Height relative to the board alone cannot measure floor clearance.
