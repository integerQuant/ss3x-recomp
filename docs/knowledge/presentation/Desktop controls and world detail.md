# Desktop controls and world detail

[Graphics presentation](Graphics%20presentation.md)

## Desktop Settings input

[Main input](../../../src/game/input/main_input_session.c) delivers
eligible desktop events to the active menu. It leaves foreign-window,
lifecycle, quit, hotplug, user and unrecognized key events in SDL. It clears
[redundant device reports](../behavior/Racing%20and%20Replay%20fixes.md#input-queue-exhaustion-during-racing)
and stale pointer motion for the title window when no menu takes input.
A bounded queue preserves action order and applies backpressure. Adjacent
pointer motion can coalesce. Source receives copied values and performs
no SDL calls. Focus, geometry and context/page/confirmation changes invalidate
stale actions; a new consumer neutral-arms before accepting input. Only the current
primary menu accepts desktop actions, so real modal children retain priority. Core owns the
channel through input-session close and final Source retirement.

F10 opens Settings from the active Main menu using its real selection/action
path; Enter opens an already selected Settings row, and the row supports mouse
hover/click. Other retail Main actions and gameplay retain controller input.
Inside Video, arrows/WASD and Tab/Shift-Tab navigate, left/right adjust values,
Enter/Space activates, Escape/Backspace and right-click return or revert. Mouse
clicks require press and release in the same live target. Wheel input adjusts a
hovered value or moves selection. Native help changes with the last input type.

Pointer coordinates pass through actual client/drawable sizing, committed aspect
fit bars, the centered wide canvas and the game's live UI projection calibration.
Live font metrics, anchors, font origins and ancestor translations determine text
hit bounds. Rendered bars and coordinates outside the window produce no UI hit.
Controller and desktop input use the same settings action owner and confirmation
transaction; no controller handle, gameplay action or simulation tick is invented.

The connected implementation passed Main/independent source review, optimized
Debug production-title compilation and seventeen isolated queue/mapping cases.
These cover FIFO/backpressure/coalescing, consumer/generation/focus/geometry reset,
owner reuse, ordinary/wide/HiDPI/fractional mapping and bar rejection. No window,
GPU or game was used. Actual SDL routing, visual hit areas, modal/controller
handoff, recovery and shutdown qualification remain open.

## World detail

[Terrain detail](../../../src/game/rendering/scene/terrain_lod.c) selects one
of sixteen edge patterns on the existing grid. Original uses the authored
distance. Low halves it and High extends it by half. Maximum selects the
finest pattern on every visible patch, including the farthest loaded terrain.
The camera, fog, streaming, collision and actor activation keep their ranges.
Maximum can increase triangle cost.

Every view of a scene uses the same preset. Sorting and effect eligibility
use the original distance and mask. The cached vertices serve every pattern.
World Detail shares Apply, Keep and Revert with the other display settings.
Existing profile values keep their meanings. World defaults restore Original.
Image Quality defaults leave terrain alone.

The final visual detail effect now connects the [gameplay manager](../../../src/game/gameplay/session/final_managers.c)
to the existing [deferred point worker](../../../src/game/scene/weather/weather.c).
The former append method discarded eligible patches. The native owner now retains
the real shared collection, queues the original default render state and per-view
texture selection, then consumes the collection after terrain-cache preparation.
Original enable/patch-disable gates and geometry-independent eligibility remain.

Each admission retains its patch, and actual cache resolution adds a separate
entry loan so later terrain consumption cannot invalidate the effect's positions.
Clear, disabled admission, worker failure, cancellation and final discard release
both loans. Course retirement explicitly cancels pending detail commands, declines
while one is executing and retains command/texture ownership until bank retirement.
Reopen rejects pending consumers; renderer shutdown retires banks before cache and
pool storage. The unchecked retail pointer array becomes a bounded native queue:
admission beyond 512 returns an error rather than overwriting adjacent memory.

Main and independent state/selector/ownership source reviews found no remaining
concrete blocker. The optimized Debug production title compiled, and twelve
isolated CPU cases using an original media patch passed: capacity/overflow,
duplicate loans, blocked cache retirement, clearing, disabled/suppressed paths,
stop, reuse and disposal. No game, window, GPU or queued command execution was
used; shader appearance, split-view execution, live course retirement, seams and
frame cost remain unqualified.

The reached object model path submits its actual parts without a distance-based
object LOD selector. World streaming groups are also used by physical simulation;
extended visibility needs an independent visual residency contract. A shorter
render range likewise needs consistent per-view culling/fog and all visual
collectors. Those controls remain unexposed until their complete backing exists.

The terrain component passed Main/independent source review and optimized Debug
production-title compilation. Against the frozen prechange code, 4,096 numeric
samples matched Original masks, fade and FP exception status; five coefficient
cases matched, and nondefault presets preserved original effect/fade values while
changing geometry selection in the expected direction. Forty preference cases
passed for v1–v6 migration, v7 round-trips and invalid/unsupported-file protection.
These are isolated component checks, not game/window/GPU runs. Visual seam behavior,
frame cost, live recovery and broader world/effect parity remain open.
