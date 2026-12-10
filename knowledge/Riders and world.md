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
reviewed changes remain unverified. [Roster drawing](../ports/xbox/native/game/native_player_manager_draw.c)
and [anger drawing](../ports/xbox/native/game/native_player_anger_draw.c) own them.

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

## Preserve

Real motion, FP order, surface behavior, input response and clocks. Do not clamp
invalid physics values or inject momentum, poses or contact results to pass a test.
Implement missing original producers and callers instead.

Code: [rider initialization](../ports/xbox/native/game/native_player_process.c), [path regions](../ports/xbox/native/game/native_player_track_regions.c),
[course progress](../ports/xbox/native/game/native_player_manager_state3_course_progress.c), [course transitions](../ports/xbox/native/game/native_gameplay_state_transition.c).
See [Replay](Replay.md), [HUD/frontend](HUD%20and%20frontend.md) and [evidence](Evidence.md).
