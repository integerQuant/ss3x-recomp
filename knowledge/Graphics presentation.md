# Graphics presentation

Native Source rendering and MAIN window presentation share typed queue, Vulkan
and captured-frame owners. [Gameplay status](Gameplay%20status.md) owns observed
progress; this note owns the presentation responsibility.

## Ownership

[Title entry](../ports/xbox/native/game/services/title_entry.c) opens the graphics
producer, creates the device and retires both on the Source thread.
[Menu actors](../ports/xbox/native/game/frontend/menu_actor.c) restore the texture
registry before the [mesh scene](../ports/xbox/native/game/frontend/menu_mesh_scene.c)
installs its collections and preloads separate variants.

[Renderer frames](../ports/xbox/native/game/rendering/renderer_frame.c) execute the
prior command-bank tail, present, begin capture, clear, rotate/sort, execute early
commands and flush. Actual submission/retirement precedes texture-reader release.
[Graphics](../ports/xbox/native/game/rendering/graphics_owner.c) retains queued draws,
targets and image operations through completion or cancellation.

[The graphics core](../ports/xbox/native/game/startup_native_graphics.c) submits
Source jobs and retains the exact presentation ticket. MAIN pumps actual window
and GPU work, publishes the genuine presentation receipt and acknowledges it.
Failed candidates follow actual disposal rules; an already presented nonterminal
frame must finish its acknowledgement. Title entry retains MAIN, Source and cleanup
failures separately; its report now includes the original MAIN cause.

## Render resolution

The owner-requested title default is 1280×960 internally and in the initial
window, preserving 4:3. Cameras, projection and UI retain the original 640×480
logical coordinates. The default still scales attachments, viewport/scissor and
point sizes by two; authored offscreen targets retain their own dimensions.

Loading UI, physical surface configuration, memory budgets, readback metadata and
fullscreen capture sampling follow the actual extent. Stream-pause captures retain
the original logical crop. Native Replay image versions already carry actual image
dimensions; their representation is unchanged. Other window sizes preserve aspect
with nearest-neighbor sampling. These changes passed the combined production-title
build and the owner confirms playable 2× Snow Jam and Metro City. Broader capture,
lifecycle and resolution variants remain unqualified.

Static review found no demonstrated presentation/resize synchronization defect
that explains the reported square tiling. FIFO remains the default and the 60 Hz frame clock remains active; changing
presentation mode does not establish the tiling cause or remove the frame cap.

The [Settings and widescreen plan](Development%20plan.md#pc-video-settings-and-widescreen)
now has an integrated host foundation below. Bounded live render targets and explicit widescreen layouts are integrated below; broader
quality controls remain unfinished.

## Sky composition

The retail sky is a camera-relative, eighteen-part model using nine texture
bindings per sky variant. Its five named sky sections reuse several images across
different parts. The exported texture pieces are complete source images, while
model UVs select their regions; the engine does not first assemble a panorama.
The sky remains separate from scene terrain and frontend course-picture artwork.

A bounded original-to-native audit traced actual world records, model hierarchy,
strip indices, texture selectors and shared UV streams. The native path preserves
the authored coordinate scaling and material-selected clamp on both axes. Opaque
BC1 and translucent BC2 decoding retain source alpha, pixel offsets and single-level
image sizes. Camera-relative translation, material opaque/blended classification
and reached producer state branches agree with the inspected original. The original
sky pixel definition is identical to the surface definition; the native shared
fragment family is therefore intentional. Its dedicated vertex variant retains
the original UV/color/alpha operations and constant fog input. Queued strips retain
their model, tile readers and material textures. Frame packets copy each strip's
geometry and uniforms; Vulkan batches consume per-draw textures through separate
descriptor sets rather than sharing the first strip's binding.

This static review found no demonstrated missing composition step or matching
asset/binding/UV/shader-family defect. It does not establish rendered sky parity or
identify a cause for the owner's report that the assembled sky joins the wrong
pieces. Exact affected scene/layer output, GPU sampling/interpolation, color/alpha arithmetic, raster precision and
clipping remain unqualified. No texture stitching, seam welding, sampler override
or source-image change was introduced. Existing whole-screen tiling and terrain
seam reports retain their separate open scope. Raw evidence stays in local context.

## Settings foundation

[Host preferences](../ports/xbox/native/game/host_video_preferences.c) keep video
configuration separate from Xbox saves. Version 8 stores anti-aliasing, terrain and
image quality alongside aspect, monitor hints, window mode, output extent, fullscreen
refresh/format, presentation mode, internal extent and saved normal geometry. Versions
1–7 migrate with anti-aliasing Off; version 7 retains terrain choices. Versions 1–6 migrate with Original terrain detail; versions 1–5 use Original
image-quality settings and version 6 retains its authored PC quality choices. Versions 1–4
use 4:3; version 5 retains its aspect. Version 4 retains its
render extent and versions 1–3 use 1280×960 rendering. Versions
1 and 2 use FIFO presentation, while version 3 preserves its selected mode;
version 1 window sizes bind to the actual startup display;
only Keep writes the new format. Absent, invalid or unsupported files remain
untouched. The private temporary writer atomically renames a validated file and
reports commitment separately from later durability failure. External writers are
not serialized; this is not a cross-process conflict-resolution contract.

[Capabilities](../ports/xbox/native/game/host_video_capabilities.c) copy actual
monitor names, bounds, usable areas and desktop/current/enumerated modes on MAIN.
Source receives owned snapshots with generations, never SDL access or borrowed
arrays. Monitor selection uses the full-name hash, bounded prefix and bounds;
indices are hints only. Ambiguous identical monitors are rejected. Snapshots refresh
while the menu or an active confirmation/recovery needs them, and Apply validates
fresh capabilities. Exclusive fullscreen requires an exact enumerated format,
extent and positive refresh tuple. Borderless uses the selected desktop mode;
windowed/borderless refresh is informational and does not change simulation.

[Presentation](../ports/xbox/native/game/host_frame_present.c) now separates logical
window geometry from physical Vulkan drawable size. Windowed, borderless desktop
and exclusive fullscreen changes retain the SDL window, events and input. Original
normal geometry is retained through fullscreen. Failed activation/recreation restores
the actual pre-operation mode and geometry, including maximization, or selects a
supported visible window if that display or mode is gone. Original/recovery errors
and fallback outcomes stay distinct. Explicit requests retain immutable identity;
observed resize facts coalesce only in their own continuation. Minimize and real
GPU/frame/gamma/reader retirement retain pending work. A two-second activation
check starts after issuing the SDL change and never pretends disposal completed.

Output now has checked limits of 8192 per axis and 64 MiB per packed output image,
plus actual Vulkan image/framebuffer/viewport limits and surface checks. Device
limits are checked after physical-device initialization, including first startup. This admits
4K output, not arbitrary internal render targets. Source rendering defaults to
1280×960 with a 640×480 logical view and aspect-preserving fit.
The default is FIFO; source frame pacing and physics rate are unchanged.

The connected source passed Main and independent reviews and optimized Debug
production-title compilation. The finite 1080p qualification below passed; broader
mode, hotplug and recovery acceptance remain open.

## Image quality

Settings opens a native Video overview with Display, Image Quality and World
Detail pages, reusing the Options artwork, fonts, focus and controller hints. Edited
values remain staged when moving between pages. Apply covers all pages; Keep
persists the whole configuration, while Revert/timeout restores it. Back from a
subpage returns to Video; leaving Video discards unapplied edits. Restore Defaults
on Image Quality stages filtering, mip bias, brightness and anti-aliasing defaults,
while preserving the staged terrain preset.

Texture filtering offers Original and the enabled device's supported anisotropic
levels through 16×. Original preserves authored filters. Anisotropy selects linear
minification/magnification while retaining each stage's mip mode, addressing and
LOD bounds. Mip bias is an additive offset to each authored stage bias, in quarter
steps within ±2 and the queried device limit. Zero preserves the original bias;
nonzero offsets clamp the effective sum to the device limit. These controls do
not create texture detail or mip levels absent from the original assets.

The graphics core publishes filtering and bias together after a completed apply;
successful recovery retains the restored values. Each eligible perspective world
or rider draw snapshots them with its geometry before queue admission. Orthographic
UI, movies and effect layouts retain their authored sampling. Captured frame
versions and native render replay keep the original draw snapshots. Vulkan sampler
cache keys include effective bias and anisotropy, and live readers retain samplers
until genuine retirement. Device support and image linear-filter support are
checked before sampler creation.

Brightness ranges from 50–150%, with Original at 100%. The presenter composes a
calibration curve with the game's authored RGB lookup table. Original copies the
authored bytes exactly; later native gamma updates preserve the PC adjustment.
The composed table affects output presentation and its readback, including movies
and menus; source textures, render targets and internal captures stay unchanged.
Existing gamma receipts retain the authored curve's identity. Quality changes use
the existing recoverable presentation transaction; no restart is required.

The connected batch passed Main/independent source review and optimized Debug
production-title compilation. Twenty-six isolated checks passed for canonical
v1–v5 migration without rewriting, v6 quality round-trips, malformed/unsupported
file preservation and owned capability cloning/admission/limit rejection. No
window, GPU or game was used by those checks. Live sampling, appearance, combined
Apply/rollback/reuse and cross-device qualification remain open.

## Anti-aliasing

Image Quality offers Off, FXAA, SMAA 1x, MSAA 2×/4× and SSAA 2× per axis. SSAA supplies four
samples per base pixel. That optional
PC policy renders at twice the selected Render resolution on both axes: a
1920×1080 choice requests 3840×2160 backing. It increases geometry fill, sampled
pixels and memory cost; it is not a measured performance preset or a tiling/seam
repair. The complete frame, including menus, HUD and movies, uses that backing.

The [Core target transaction](../ports/xbox/native/game/startup_native_graphics.c)
uses the physical extent for allocation, Source detach/adopt/clear and rollback.
Factor changes also replace backing when the physical dimensions happen to match.
Observation reports the selected base resolution and actual committed factor;
cold startup waits for renderer binding. Original targets remain available during
preparation, and failed allocation follows actual cleanup/recovery. Fresh image,
framebuffer, viewport and color/depth format-usage limits bound choices, alongside
the existing per-image and allocation budgets. Invalid combinations remain staged
unchanged; actual target allocation failure follows the live recovery transaction.
Loading transports use the same physical extent. Their CPU result queue now keeps
eight 64 MiB slots, reserving a checked 512 MiB arena, so the 64 MiB source-image
limit fits the transport as well. The prior 22.5 MiB slot could not hold 1080p SSAA.
This CPU arena is separate from resident RAM measurements and the unchanged
256 MiB Vulkan allocation ledger; larger targets can still exhaust real resources.

Each admitted frame owns its factor through retries, display Replay and gamma
repaint. [Vulkan presentation](../ports/xbox/runtime/gpu_vulkan_present_draw.c)
and the [CPU resolve](../ports/xbox/native/game/host_video_resolve.c) map to base
pixels, average each physical 2×2 block with nearest-even byte rounding, then
apply the authored/PC gamma curve and opaque output. Off retains the prior exact
nearest mapping. Screenshot/readback output includes the filter; internal captures,
depth/stencil and retained frame versions keep their actual full-resolution data.
They continue to use the existing single-sample formats and resource ownership.

FXAA and SMAA are separate choices beside Off and SSAA. They run at the selected
base render resolution. [FXAA 3.11](../ports/xbox/runtime/shaders/vulkan/aa_fxaa.frag)
uses the reference quality preset 12 with RGB luminance;
[SMAA 1x](../ports/xbox/runtime/gpu_vulkan_antialias.c) uses the reference High
preset, luma edges, lookup-weight calculation and neighborhood blending. The
original reference licenses and lossless lookup bytes are retained. Both preserve
the source pixel alpha and leave depth/stencil intact.

The [gameplay scene](../ports/xbox/native/game/rendering/gameplay_scene_draw.c)
snapshots quality once per logical frame and records each actual camera viewport.
A [bank-owned filter command](../ports/xbox/native/game/rendering/renderer_antialias.c)
runs after scene commands and before HUD/UI commands. These two optional PC modes
explicitly group scene, filter and UI; original sorting remains within each group.
Some low-sort HUD work consequently moves from the early phase to the prior-frame
tail. Banks without a filter retain original ordering. Deferred terrain retains
its admission layer. Menu-only and movie-transition frames have no filter; movies
retain their existing aspect-fit bars. Each split view gets isolated sampling,
with its queued logical rectangle converted against the current default target
when executed, including after resolution changes.

The actual Vulkan format/usage/filter capabilities gate available choices. Filter
snapshots, intermediate targets, pipelines and LUTs have reusable per-view owners
within the existing allocation ledger. Source retains the color surface through
actual fence completion; capture records the filter operation and Replay executes
it against owned working images before replaying UI. Timeouts resume admitted
work; failures and cancellation retire actual work without committing a normal
frame. Resolution replacement closes finished filter caches after Source parking
and presenter quiescence, before allocating replacement backing, while keeping the
old target attached for recovery. Filtering allocation can still fail honestly.

Version-10 Keep-only preferences retain all six choices. Canonical v1–v7 migrate
with Off; v8 preserves Off/SSAA and v9 preserves its four choices. Values invalid
in the original file version remain rejected.
Migration does not rewrite the file. Apply/Keep/Revert, the 15-second timeout,
defaults, controller and scoped desktop controls share the native Settings owner.

The SSAA production-title/shader build, 1,282 isolated CPU resolve/reference cases,
45 earlier preference/capability cases and full-source CPU queue ownership checks
retain their recorded scope. FXAA/SMAA passed Main/independent source review and optimized Debug production-title
and GLSL/SPIR-V compilation, 23 isolated preference/capability cases and 47 CPU
command-comparator policy cases. Comparator checks do not execute real banks.
No game/window/GPU or live target transaction has run for the new modes. Actual
shader appearance, HUD phase changes, split views, capture/Replay, recovery/reuse
and sustained memory/performance remain open. MSAA has the backing described below.

MSAA 2×/4× is reintegrated at the owner's request after entering fullscreen
restored progress in the latest manual session. This supports a windowed
presentation/resize dependency; it does not establish that visible tiling caused
the stall or qualify MSAA rendering. Exact baseline recovery and AA Off had also
stalled in windowed use. Device format/usage/sample-count intersections and actual
color plus sample-zero depth/stencil resolve support gate the MSAA choices.

[Multisample images](../ports/xbox/runtime/gpu_vulkan_images.c) own actual 2×/4×
attachments and paired single-sample resolved images. Main and loading draw passes
use matching sample counts and color/depth/stencil resolves; original fragment,
blend, alpha-test and stencil policy remains. Authoritative depth/stencil stays
multisampled across draws. Presentation, texture sampling and buffer readback use
the resolved images. Clear updates both owners; partial depth/stencil clear refuses
an unknown retained aspect. Matching-sample color copies preserve each sample;
cross-sample copies and imported color use a real full-coverage broadcast pass.
Capture and Replay snapshot/restore both images with matched-sample copies and one
canonical parent identity, including textures sampled after earlier writes.

Sample count is part of physical default-target replacement, actual observation
and rollback, including changes at unchanged dimensions. Old postprocess markers
skip multisampled targets after actual rebinding. Registered framebuffer caches
retire matching parent/resolve view users before image destruction; live leases and
foreign recordings refuse retirement. All partial owners, timeout/error cleanup,
reuse and normal completion remain tied to actual fences.

Nominal target accounting now charges the physical eight-byte D32S8 format and all
resolve planes; actual Vulkan allocations remain separately counted. The factory
and shared Vulkan allocation ceiling is now 1 GiB, without upfront reservation or
an increase to the 512 MiB CPU loading-result arena. A 1080p 4× bundle alone has a
nominal 165,888,000-byte charge, before snapshots, Replay, textures and other work;
the previous 256 MiB shared ceiling could not cover that normal ownership graph.
The ceiling does not guarantee all resolutions and retained resources will fit.


The display-drain repair and rate-limited `VIDEO_APPLY_WAIT` diagnostics are retained.
Source quiescence previously waited for an admitted display phase while the resize
gate suppressed its pump. Drain advances only admitted Replay/gamma through real
fences, presentation, output release and clock ACK, then stops at idle. Paused
admitted work can finish; normal failure/shutdown retains its retirement owner.
The logs expose actual restore phase, parked state, pending work and render extents.

Main and independent review cover the restored MSAA source and its current joins.
Previous production-title/shader and 34 CPU configuration/capability/accounting
passes retain their scope. Current frozen preflight and optimized Debug title/shader
compilation passed; unchanged preference/capability objects retain the 34-case pass.
No new game/window/GPU run is authorized. Actual MSAA appearance, loading/split
views, capture/Replay, live recovery/reuse, memory/FPS and windowed stalls remain
open. The unrelated HUD margin changes remain outside this reintegration.

## Desktop Settings input

[Main input](../ports/xbox/native/game/input/main_input_session.c) delivers
eligible desktop events to the active menu. It leaves foreign-window,
lifecycle, quit, hotplug, user and unrecognized key events in SDL. It clears
[redundant device reports](Known%20behavior.md#input-queue-exhaustion-during-racing)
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

[Terrain detail](../ports/xbox/native/game/rendering/terrain_lod.c) selects one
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

The final visual detail effect now connects the [gameplay manager](../ports/xbox/native/game/gameplay/gameplay_final_managers.c)
to the existing [deferred point worker](../ports/xbox/native/game/scene/weather.c).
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

## Independent render resolution

Settings → Display stages **Render resolution** independently of output
resolution. The 4:3 presets are 640×480, 960×720, 1280×960, 1600×1200,
1920×1440, 2560×1920 and 2880×2160. Image, framebuffer and viewport limits
apply after accounting for supersampling.

Source logical coordinates, simulation and media clocks remain unchanged.

[The graphics Core](../ports/xbox/native/game/startup_native_graphics.c) parks Source
after an actual completed present, drains the prior display replay/frame-version
owners and asks the service to allocate replacement backing while the old bundle
remains selected. [The service](../ports/xbox/native/game/host_graphics_service.c)
keeps two stable original owner slots; selecting one changes its actual generation,
never copies an opaque owner pointer. Failed preparation retains old targets and
any partial candidate until genuine cleanup. Legacy destructive reset is excluded
while replacement is active.

[The renderer callback](../ports/xbox/native/game/rendering/renderer_targets.c) runs on
Source through the existing MAIN image rendezvous. It releases only the named
default front/back/depth bindings, cache entries and captured-frame ownership,
then adopts the selected bundle and verifies all dimensions. Real GPU clears
initialize both new color images and shared depth/stencil before attachment
succeeds; retries continue their exact clear/close stage. This initializes new
resources without altering the game's clear-enable flag or inventing a presented
frame. Failure detaches partial new bindings and reselects/rebinds the prior bundle.
The nonselected resource retires only after its actual owners release it.

The presenter changes source fit dimensions only after selection and real prior
frame retirement; accepted publication remains required for confirmation. Source
replacement advertises pending ownership through cancel and shutdown. Registration
is owner-checked, survives partial cleanup and is unbound before renderer retirement;
busy unbind remains retryable. Actual terminal close/device loss records cancellation
intent before waking Source; its real queued teardown then drains both stable slots,
including selection that committed before Source received its result. No normal
transaction action follows that terminal wake. Cold saved sizes wait for the real renderer callback
before their activation deadline starts, with no restart or synthetic initialization.

Logical scissor edges use the actual physical ratio, capture-blit UVs use the real
default extent and stream-pause cropping samples logical pixel centers, preserving
the earlier 1×/2× choices. Loading viewport/readback and retained image versions
use actual selected dimensions. Exposed sizes are at least the original 640×480;
unsupported aspect/rate paths stay guarded.

Checked source policy permits axes through 4096 and packed images through 64 MiB.
The factory allows two bundles within 1 GiB logical GPU and 256 MiB readback
quotas; actual allocation/device failures remain real failures. Title queue slots
reserve 512 MiB for eight 64 MiB packed readbacks, with separate on-demand service
scratch. Aggregate queue admission is bounded separately from its unchanged
per-job ceiling. These are backing limits, not measured total RAM/VRAM consumption,
a 2 GB reservation or a performance claim.

Main and independent connected source reviews and optimized Debug production-title
compilation passed. Cold saved-size replacement reached the finite 1080p route below.
Live Apply/rollback, broader captures, loading, reuse and memory acceptance remain open.

## Widescreen layout

**Aspect ratio** selects 4:3, 16:10 or 16:9. Each has up to seven internal
sizes including 3456×2160 at 16:10 and 3840×2160 at 16:9. The latter is a
4K render target with SSAA off. See [menu placement](HUD%20and%20frontend.md#widescreen-menus).
Changing aspect picks
the supported preset nearest the last explicitly chosen render height. Cycling away
and back therefore retains that height preference; a successful Keep or restoration
rebases it to the resulting configuration. Output resolution stays independent;
the presenter fits the chosen image with bars when output has a different aspect.
Apply uses the same real target replacement and 15-second Keep/Revert transaction.
Auto and ultrawide remain open.

[Camera setup](../ports/xbox/native/game/rendering/camera.c) preserves the original
4:3 arithmetic. Wider default-target perspectives retain vertical framing and
original FOV/border corrections while extending horizontal view. The real projection
feeds frustum/box/sphere culling and occlusion; lens markers use corresponding screen
coordinates. Fixed offscreen targets retain their authored projection. Live attachment
refreshes actual default camera matrices. Camera and command-bank snapshots carry
explicit projection type, target role and aspect so later draws use the correct
scale even after camera scopes change. Already culled command banks cannot recover
objects until the next authentic scene rebuild; no extra frame or event is generated.

[HUD layouts](../ports/xbox/native/game/gameplay/hud_draw.c) use temporary edge/center
anchors, including the existing two-view mirroring. The [course indicator](HUD%20and%20frontend.md#widescreen-course-indicator)
now consumes the same adapted scope instead of retaining its original viewport. Authored menus keep one centered
composition: independently moving roots separated labels from their artwork. Full-canvas
backgrounds cover the actual camera bounds while text and icons retain their proportions.
Video rows share one owned native group through activation, partial allocation and
teardown. Logical coordinates remain 640×480; each queued draw owns its canvas scale. Unknown projection
roles remain unmodified. Loading and immediate overlays use their own explicit policy.
Transition masks and their captured scene expand across the full frame with
unchanged UVs; they do not inherit the narrower text/icon canvas.

[Loading screens](../ports/xbox/native/game/frontend/loading_ui.c) use the
active camera width to move the progress value, caption and corner artwork
by the same margin. Two offset backgrounds regain full coverage. This
applies to wide primary targets only. Each draw restores the authored
positions even if a child fails. The original screen graph and animation
tracks remain available for the next update.

[Movies](../ports/xbox/native/game/audio/movie_image.c) retain authored framing,
centering and proportions with opaque black surrounding bars. Clipped authored movie
rectangles adjust their UVs without changing decoder/audio clocks. Stream-pause crops
sample the centered logical region; capture blits and retained frame versions keep
actual image dimensions. The original 4:3 paths remain the reference.

The first saved-1080p startup stalled because the resolution gate blocked retirement
of the acknowledged present whose resource hold prevented target replacement. The
queue now claims only genuine acknowledged retirements during replacement; cleanup
retains busy/timeout work and reports terminal failures. Terminal close remains
observable after lower graphics cleanup, allowing Settings to finish closing.

The owner rejected the previous menu and Settings presentation. The Video page now
uses the original Options screen with owned label/value columns, its orange focus
mesh, native A/B glyphs and contextual footer help. Only the skin's real initialization
and decorative animation actions run; the original Options Menu stays inactive.
Main remains owned but is hidden while its child is drawable.
The overview shows staged values. The [layout](../ports/xbox/native/game/frontend/fe_video_layout.h)
uses applied dimensions for the focus bar, guides, full-row pointer targets,
prompts and measured help width. Changing an unconfirmed aspect in the list
does not move the pointer targets. A committed surface change reflows the
footer. See [menu corrections](Known%20behavior.md#menu-descriptions-and-display-recovery). Up/Down selects a row;
Left/Right changes its supported value. Text, icons, capability clones and partial
activation retain normal owned teardown and Back/reopen behavior.

Full-canvas gradients and the authenticated Options grid fill the calibrated wide
camera. Vertical fades on title, autoload, radio, character and related frontend
screens extend horizontally while retaining their live vertical colors and bounds.
The horizontal white fade reaches the right camera edge. The six-vertex
footer carries its left notch to the wide edge. Both use transient draw
vertices and preserve the original artwork and animation data. The PDA background recognizes its complete live
opening-animation rectangle; its outer metal-frame pieces extend their original
edge UVs while the central device retains its proportions. The left footer samples
the adjacent metallic texel for its extension because its outer atlas column is black.
These changes operate on transient queued geometry and leave authored resources untouched. UI owns and
restores its viewport.

Per-view gameplay tint previously covered only the centered text/icon canvas,
leaving vertical boundaries at the old 4:3 edges. A typed full-frame orthographic
role covers the physical view for those strips and controller-notice backing.
Geometry, colors, blending, scissor and 4:3/offscreen behavior remain unchanged.
Queued snapshots and camera restores preserve that role.

Known graphics-host closure can cancel a real gameplay draw. Its frame-error origin
now survives module and process retirement, so the title does not promote that same
expected cancellation into a new failure. Independent child, Script, start, file,
operation and cleanup failures remain separately reportable, including ECANCELED.
The exact canceled-draw branch is source-reviewed and compiled; the final ordinary
close passed without reproducing that branch.

The earlier finite route established startup replacement, original-aspect intro
playback and ordinary close, but its claimed menu appearance acceptance is withdrawn.
The rebuilt Settings and shared composition passed Main and independent source
reviews and optimized Debug production-title compilation. Actual 1080p captures show
separate readable label/value columns, orange focus and native footer glyphs, coherent
Main/Character/Peak composition, full-width title/character fades and a settled PDA
background/frame without the earlier exposed side strips or black footer extension.
Real controller navigation, aspect round-trip, a render change to 1600×900, 15-second
timeout restoration to 1920×1080, subsequent no-change Apply/Keep, Back/reopen and
ordinary close passed. This establishes those finite effects, not whole-UI acceptance. Prior movie evidence preserves a 1440×1080 image with 240-pixel black side
bars. Captures use the actual compositor window; direct X11 Vulkan capture retained
stale pixels. Broader modes, failure recovery, 16:10, split view, Replay, other movie
variants and sustained memory remain open. No fix for reported whole-screen tiling,
sparse terrain seams or frame drops is established; simulation/media clocks remain
unchanged.

## Live VSync selection

The native VSync row cycles only complete, current-surface Vulkan capabilities:
On uses FIFO, Off uses immediate presentation, On (latest frame) uses mailbox and
Adaptive uses relaxed FIFO. These correspond to the actual
[Vulkan presentation modes](https://docs.vulkan.org/refpages/latest/refpages/source/VkPresentModeKHR.html).
Availability is queried on MAIN from the real surface and copied to Source with
the same owned capability generation. Incomplete queries retain the old snapshot
and retry; metadata queries do not drain or discard an active frame.

Presentation mode is part of the immutable pending request, actual applied state,
confirmation matching and saved configuration. Apply recreates the swapchain through
real disposal, rechecks support on the replacement surface and selects exactly the
requested mode. A rejected mode restores the previous configuration; unavailable
recovery can choose a supported window with FIFO. No optional mode is silently
substituted during a successful Apply. Source/frame/media clocks stay unchanged.
The existing FIFO API remains for other callers. Acquire, semaphores, command and
maintenance retirement fences, image capture, repaint, cancel and close retain
their existing real ownership in every mode. This does not claim scanout completion,
a performance improvement, unlimited rendering or 90 Hz simulation.

The connected VSync source passed Main and independent review and optimized Debug
production-title compilation. The finite 1080p route retained FIFO; alternative
mode changes, timeout, failure, reuse and driver behavior remain unqualified.

## Settings confirmation and UI

The owned sixth **Settings** main-menu row opens a native modal Video screen using
the original Options page, fonts, sounds, focus mesh and button glyphs. Controller
rows select **Display**, **Window mode**, **Display resolution**, **Refresh rate**,
**VSync**, **Render resolution**, **Aspect ratio**, **Apply** and **Back**. Windowed sizes include
1080p/1440p/4K when admitted; fullscreen choices come from actual mode tuples.
Borderless resolution and windowed/borderless refresh describe the desktop.
English fallback strings and sanitized display labels are integrated. Keyboard/mouse,
translations and quality controls remain open.
New nodes, cached text, capability clones, activation failure and normal/forced
frontend retirement retain their actual owners. The rebuilt 1080p page and controller paths have the scoped evidence above; broader
keyboard/mouse input remains open.

[The settings owner](../ports/xbox/native/game/host_video_settings.c) separates
edited, requested, applied and confirmed configuration with generation-checked
actions. MAIN reserves the full mode request while Source waits at a real completed
frame; lower pending work retains its identity through cancellation and shutdown.
Source resumes after completion or the actual host-close handoff. Cold startup
applies saved modes through this same owner without rewriting preferences.

A newer defined accepted presentation of the requested configuration starts
**15 seconds** of host-monotonic confirmation. Late/stale Keep is refused. Back,
Revert or timeout restores confirmed configuration. The edited values now follow
the actual successful restoration, including cancellation that proves the mode never
changed; previously rejected values could remain displayed as dirty. Pending or failed
restoration retains its real state. Recovery revalidates a removed
monitor and can choose a supported visible fallback. That fallback needs a new
defined accepted frame before recovery is declared successful. Further display
loss restarts recovery. Earlier recovery errors are archived separately when
restoration succeeds. A separate activation deadline handles no new frame.
Minimization/stalls do not pause the clock; real SDK/GPU waits can delay service or
restoration. This is a software deadline, not hard real-time hardware recovery.
Keep alone writes preferences; failed persistence retains the chosen runtime mode
and reports that it could not be saved.

Real window close behind pending resize facts is observed without consuming or
reordering them. MAIN wakes Source for actual closure and retains the native window
until cleanup; captured facts cancel only during final retirement. Real image,
surface and frame leases survive through their consumers. The settings owner
outlives frontend contexts and Source join. Runtime forwarding headers preserve
canonical native Core/window/image-call layouts.

## Artifact evidence

The owner locates the square pattern across the frame, especially on the red HUD
progress arrow. That arrow is one textured strip, using the original one-mip BC3
HUD atlas. An independent decode of the original asset contains the same pale
notch and darker red blocks visible in the supplied arrow crop. This identifies
that particular feature as authored texture content; the reported whole-screen
pattern remains unattributed. A sampled vertical line through the separate solid
red progress fill is uniform in the controlled captures, a narrow observation
that does not exclude artifacts elsewhere or at other times.

The controlled captures include fractional window scaling. The previous native
resize path recreated the SDL window and lost its window-manager placement, so an
exact 1280×960 client size did not persist during capture. The source now preserves
the SDL window while settling and rebuilding its presenter. Partial close/open
retains a resize continuation; ordinary image/gamma work waits, while minimize,
restore and shutdown remain available. Same-window event binding and queued facts
survive, with superseded resize facts following the current actual extent. This
connected implementation passed source review and production compilation; its
window/runtime variants remain unqualified. The mirrored presenter-state headers now
also include the same candidate-acceptance field, avoiding divergent native ABI
offsets. Saved client captures do not isolate the internal 1280×960 image from
presentation sampling. Genuine internal-frame capture and runtime qualification
of resizing remain open; neither establishes the cause of the reported tiles.
The owner subsequently reported no tiling during a complete Snow Jam circuit at
1080p fullscreen on this recovery baseline. That is a scoped owner observation,
not proof of a universal window-scaling cause. Residual sparse gray pixels at ground joins are tracked
separately in [terrain rendering](Terrain%20rendering.md#evidence-and-remaining-work).

## CPU performance

The route-confirmed moving Snow Jam interval attributes about 38% of sampled
user CPU work to `feraiseexcept` and 10% to full scene-tree counting for nearby
queries. Coarse device-wide GPU utilization averaged 15% during that interval.
These are neither frame-time shares nor a measurement of the specific slow
sections; no Metro profile or per-frame CPU/GPU timings were captured.

The [numeric implementation](../ports/xbox/native/game/services/renderer_numeric.c)
now checks the actual x87 state before repeating an inexact exception raise. On
glibc x86, an already-set precision flag with no pending unmasked exception needs
no additional library call. Cleared flags, pending exceptions and other platforms
retain the existing raise. Arithmetic, rounding, MXCSR and per-thread policy stay
unchanged. Production compilation passed with no warnings. Both native numeric
copies match the previous implementation across 25,088 public-API cases each; a
192-case six-class exception matrix also matches normal and SIGFPE context. The
representative five-million-call multiplication workload fell from about 273 ms
to 33–35 ms with the same result checksum. This is an isolated numeric benchmark;
any game-level performance gain remains unmeasured. Nearby refresh now replaces
whole-scene temporary allocations with scratch matching the original result caps;
it still traverses every selected item and validates all counts before retaining
or publishing anything. Whole-tree counting remains only for overflow diagnostics.
The mesh decoder normalizes integers with a bounded bit-count step and keeps its
exact integer RNE calculation. These additional changes passed production compilation. The decoder matched the
previous implementation in 1,048,576 cases across raw component codes, four
rounding modes, sticky/clear flags and both morph strides, plus 3,430 input-boundary
cases. A representative decode workload improved from about 32.8 ms to 28.6 ms;
this is component timing, not a gameplay FPS result. Native query
boundary/retirement variants and gameplay performance remain unqualified.

## Resource use and budgets

The saved moving-race interval, before the latest numeric optimization, averages
about 0.39 CPU cores across all title threads and 15% device-wide GPU activity
(2–22% sampled range). These interval averages do not measure the slow sections,
prove frame headroom or describe the latest binary's CPU/GPU utilization. Low
aggregate utilization can coexist with serialized work and genuine waits.

The later brief 1080p startup/menu/Snow Jam/Pause route reported about 233 MiB peak
process RSS, 132 MiB sampled per-process resident VRAM and 18 MiB GTT, with no swap.
Tracked Vulkan reservations peaked near 108 MiB with no arena fallbacks or budget
refusals. These different memory categories must not be summed as unique memory.
This short route does not measure the sustained slow sections or establish a
performance gain or whole-game memory bound.

The title and manual launcher impose no process RAM limit or CPU affinity cap.
The [Vulkan context](../ports/xbox/runtime/gpu_vulkan_core.h) does cap its tracked
device-memory allocations at 1 GiB per context, including buffers and images;
this is neither total process RAM nor measured dedicated VRAM. Normal title
rendering and presentation share that context through the graphics service and
window owner; this is not a separate allowance per frame or draw. Reusable geometry
and uniform arenas check remaining allowance before allocation. Budget pressure
could therefore affect that reuse even without an explicit allocation refusal;
the saved run did not record reservation peaks or arena admission/fallback counts.

Title validation records actual executable-matched PID CPU ticks,
resident/high-water RAM and deduplicated DRM clients at half-second intervals.
Each client retains its own memory regions and engine counters; shared buffers,
CPU mappings and GPU regions must not be summed as unique game memory. Missing
measurements remain unknown, and monitoring errors preserve the command's real
exit and timeout. `--no-resource-sampling` disables this diagnostic sampling.
The [kernel format](https://docs.kernel.org/gpu/drm-usage-stats.html) defines DRM
identity, units and AMDGPU's deprecated resident-memory alias.

The Vulkan context also reports its reservation high-water and per-buffer arena
fallback counts at device close. Reservations precede actual allocation and can
briefly include a failed allocation; they are not committed/resident VRAM peaks.
Fallback counts include pooled-buffer reuse and do not count missed frames.
Production compilation and pure monitoring checks passed: unit-labelled DRM
parsing/deduplication, actual process RSS collection, preserved zero/nonzero exits,
timeout cleanup and nonfatal log I/O failure. No new game resource measurements
or exact game-frame GPU timings are established by those monitoring checks.

The later frame time-series Metro City route has complete half-second process/DRM
sampling: reported process RSS high-water about 284 MiB, sampled per-process
resident VRAM about 257 MiB and GTT about 19 MiB, with no swap. Vulkan tracked
reservations peaked near 254 MiB with no budget refusals or arena fallbacks.
These are finite-run measurements, include overlay/profiling overhead, and remain
distinct categories rather than additive unique memory. They do not establish a
whole-game memory bound or exclude short-lived pressure between samples.

The owner proposes a 2 GB RAM target. Treat it as a provisional working-set goal
pending representative course measurements. Before changing allocation budgets,
measure process resident/peak memory, Vulkan live/peak reservations, per-process
VRAM and arena reuse/fallback alongside frame times. Extra capacity helps only
when it supports useful retained work or removes demonstrated allocation/streaming
pressure; it does not remove arithmetic or synchronization costs by itself.

## Optional detailed timing

`SSX3_PROFILE_FRAMES=1` enables host simulation-stage/call timing and timestamp
queries for the renderer and presenter command streams. Normal play leaves these
diagnostics disabled. Host wall-time logs preserve the existing frame counter, stage and
completion outcome, including pending/error returns; time between separate calls
is not charged to a stage; synchronous waits inside a call are included. Slow/error
calls and roughly one call per wall-clock second are sampled. The
logged update counter resets after each scene draw and is not a global frame ID;
the earlier modulo-120 periodic trigger therefore normally emitted no rows.

GPU queries bracket actual command recording and are read only after the existing
fence reports completion. There is no query WAIT flag or added GPU wait. Unsupported
or unavailable results remain explicit. Query ownership follows partial recording,
failed submission, retirement, device loss and shutdown; uncertain execution is
never treated as completion. CPU record/submit/wait durations, raw GPU ticks,
valid timestamp bits and the raw period encoding avoid new game-thread FP work.
Renderer and presenter have separate timing generations; sampled command rows and
closing aggregates are command spans, not physical display or exclusive GPU busy
measurements. Cumulative totals emit about once a second after real query retirement
and once
at close, allowing monotonic interval differences for GPU ticks and valid CPU
record/submit/wait samples. They exclude unavailable queries and invalid CPU
clocks; saturated counters and zero timestamps must not be differenced. The
streams share a queue and must not be summed as exclusive GPU activity. Exact
game-frame association remains open. The corrected CPU periodic trigger is
source-reviewed, production-title compiled and exercised in the frame time-series
capture below.

This implementation follows the [Vulkan query contract](https://docs.vulkan.org/spec/latest/chapters/queries.html).
Source and independent lifecycle reviews and production-title compilation passed.
The single authorized Metro City profile below is complete; no further game run
is authorized.

The shared vertex library now marks position output invariant across matching
shader calculations, following the [GLSL invariance contract](https://docs.vulkan.org/glsl/latest/chapters/variables.html).
Static inspection confirms the Position Invariant decoration in all sixteen
affected vertex modules. Numeric formulas, geometry and subpixel snapping are
unchanged. This closes a
shader consistency guarantee; it does not establish the cause or repair of the
reported residual terrain cracks.

## Snapshot preparation and retirement

[Surface acquisition](../ports/xbox/native/game/gpu_gl_surface.c) now retains an
exact partial image loan and resource view while its captured output copy waits.
Only that owner may resume through its own in-flight command. Image readiness is
published after preparation and sealing; Vulkan refuses an unfinished loan.

[The service job](../ports/xbox/native/game/host_graphics_service.c) retains the
same claimed job and parent/resource through that owned fence timeout. Arbitrary
pre-admission busy refusals remain terminal, allowing earlier queue retirements
to run. Positive queue completion separately enables image exposure or decline.

Capture abort cannot race a loan still owning its slot. Failed partial acquisition
retains its real snapshot until privileged job retirement closes it; Source close
can then consume the empty slot idempotently. Queue cancellation affects queued
work; a claimed copy joins its actual fence or terminal disposal before its result,
then follows decline/acknowledgement/retirement. No successful present is invented.

Retired captured-frame close now preserves busy/timeout as pending and uses its
actual shared-context cause. Presentation-settle timeout keeps the same receipt.
Terminal native refusals, including quarantined state, remain failures.

## Evidence and limits

The recorded race stopped with Source graphics `STATE` and completed retirement;
its original MAIN cause was absent from the log. These concrete source corrections
are not an attribution to that missing cause. Complete caller/lifetime and independent
ownership review passed; production compilation and normal title entry passed.
The essential capture identified MAIN native-window `INPUT` as the primary owner;
Source presentation abort followed it. [Controller input](Controller%20input.md)
owns the concrete capability/lifetime correction. This does not qualify every
snapshot timeout, native failure, cancellation or replay variant.

The single authorized Snow Jam evidence run is complete. Its actual Player
second-physics-phase refusal and cleanup outcome are recorded in
[gameplay status](Gameplay%20status.md). No further game launch is authorized.
Successful return/reentry and correct geometry remain open.

## Circuit profile and render targets

The December 12 owner run at 09:56 used 1920 × 1080, 90 Hz physics and a
144 FPS limit. Counting full seconds with at least 50 completed steps and
50 aligned views, Vulkan accepted 132.9 frames per second on average. The
range was 78–140. These figures precede this change.

| Accepted frames per second | Seconds | Median render time outside present | Median draw batches |
| --- | ---: | ---: | ---: |
| Up to 105 | 12 | 8.52 ms | 11 |
| At least 125 | 228 | 3.42 ms | 4 |

Restricting the slower group to at least 80 steps left 11 seconds. Median
physics step time was 0.36 ms. Median target changes rose from one to six.
Surface retain and release each cost over 0.7 ms per frame on the calling
thread. Batch drawing cost 4.55 ms including the GPU wait.

The [graphics owner](../ports/xbox/native/game/rendering/graphics_owner.c)
flushes queued draws before a target change. One Main call can now acquire
the next surfaces, read dimensions and release the old pair. A texture
target transfers its level directly. Unchanged bindings can keep their
leases. Normal clears keep the bound pair until completion and close on
Main after capture settles. The explicit live display setup and cleanup
paths retain their separate finish and close steps. The offscreen Vulkan
check exercised repeated changes, same-surface retention and final release.

The [game loop](../ports/xbox/native/game/services/game_loop.c) now schedules
presentation while physics is suspended. The pause screen retains its UI
commands for the current update. Extra frames redraw the world with current
cameras, published rider poses and effect samples. They leave simulation,
input and menu logic on their existing clocks. Movie transitions and
unavailable snapshots can still decline a redraw. The local launcher reports
pause captures, extra submissions and Vulkan acceptance separately. Compare
the next owner profile at the same settings before claiming an FPS gain.

## Starting wall draw cost

The [player renderer](../ports/xbox/native/game/player/player_manager_draw.c)
retains each opponent's shadow image and projection at a single-player
wall. An extra view skips preparation and capture only for the same
update, phase, input row, generation, epoch, controller, rider, scene,
cut, mode, renderer and target. Replacement, update and shutdown release
image readers. Visible rider meshes and the human shadow still render
on each draw. Split views and racing keep independent captures.

In two [owner intros](Gameplay%20status.md#independent-timing), every
extra view reused all five opponent shadows. The first intro still had
a median 1,034 draws and 0.94 ms in Vulkan batch submission per extra
view. Countdown used 651 draws and 0.53 ms. In the second pair the
counts were 975 and 577. The debug summary now separates mesh, shadow,
terrain and patch draws and reports mesh vertices submitted and skipped.

## Rider shadow distance

The [shared pose calculation](../ports/xbox/native/game/player/player_manager_draw.c)
projects from the feet down to 9,000 game units, about 90 metres.
The previous far limit was 3,000. Near contact, texture width, capture
resolution and rider visibility rules are unchanged. The [projected terrain shader](../ports/xbox/runtime/shaders/vulkan/grid.vert)
uses half the camera distance for shadow fading, doubling its range.
Terrain color and the rest of the atmosphere retain their own fog curves.
Only drawn terrain patches can receive a shadow.

## Light visibility

Both regular and sampled [marker draws](../ports/xbox/native/game/gameplay/gameplay_owner.c)
use less-or-equal depth testing without writing depth. The screen-space
sun overlay retains its own draw state. Each [query slot](../ports/xbox/native/game/rendering/occlusion.c)
records physical samples per logical pixel from its viewport, horizontal
projection scale and attachment sample count. The resulting fraction
stays between zero and one. Pending markers keep their own brightness
when the list changes order.

## Animated particles

The [emitter](../ports/xbox/native/game/rendering/particle_emitter_draw.c)
and [grid children](../ports/xbox/native/game/grid/grid_class0_owner.c)
pass the same curve data to the [animated point shader](../ports/xbox/runtime/shaders/vulkan/animated_points.vert).
Three random inputs vary velocity. Two vary the world position, whose
last basis vector carries the time slope. The trajectory polynomial uses
the difference between destination velocity and sampled velocity.
The previous shader had reversed the two groups. The [CPU bounds](../ports/xbox/native/game/scene/particle_curve.c)
and separate particle track shaders already used the intended grouping.

An offscreen Vulkan check reads back one translated point at its
expected pixel and counts no samples at expiry. It also checks a
billboard on both sides of a depth surface and the projected terrain
fade. The debug summary counts projected patches, billboards and
animated points per event phase. Other emitters share these draws, so
counts alone cannot establish whether a particular firework appeared.

## Rider mesh uploads

Each part formerly decoded the entire vertex stream up to its highest
index on every draw. A scan of 842 high-detail rider meshes found
428,973 vertices across those prefixes and 206,254 in the actual part
ranges. The [mesh owner](../ports/xbox/native/game/frontend/menu_mesh_owner.c)
now prepares [immutable vertices and part ranges](../ports/xbox/native/game/scene/mesh_decode.c)
once after material and palette resolution. Both the primary and shadow
draws use local strip indices. The original palette and strip remain
intact. A changed stream takes the checked decoder path.

Each animated draw applies the selected morph deltas starting at the
part's first vertex. Packets own the selected data before renderer scratch
or scene storage can retire. An asset scan checked 985,901 index references
across 4,310 high, medium, low and shadow strips. This measures redundant
work in the assets. Frame timings after this change still need an owner run.

## Air motion and Vulkan pacing

The debug launcher keeps MangoHud and disables its external limiter for
the process. The game still paces output. At 144 FPS each frame has 6.94 ms.
Before the input drain and early GPU submission, two 60 Hz races averaged
137.6 and 118.4 Vulkan presentations per second over 177 and 156 full racing
seconds. Median intervals were 7.05 and 8.41 ms. The two courses and scene
loads may differ. The old trace lacks per-frame supersampling dimensions.

Vulkan timestamps covered about 1.76 and 2.35 ms per accepted frame across
drawing and output. Main spent about 2.13 and 2.73 ms in command fence waits
over the corresponding sampling intervals. GPU execution overlaps those
waits. The drawing path submitted about 6.4 and 6.8 command buffers per
accepted frame. Shared command storage, visibility results and image loans
constrain how much work can run ahead.

In the same profiles, the last draw batch after the early command bank
took a median 1.38 and 2.10 ms to submit and finish. At higher direct
rates the [renderer](../ports/xbox/native/game/rendering/renderer_frame.c)
can return to CPU work with one batch in flight, including visibility queries. The
[graphics owner](../ports/xbox/native/game/rendering/graphics_owner.c) keeps
its packets and image references until the next dependent operation
or shutdown. The [Vulkan surface](../ports/xbox/native/game/gpu_gl_surface.c)
waits on the real fence before settling writes and releasing those images.
Visibility results stay with the packets. Lens reads and query slot reuse
resolve outstanding work before using the result. Captures, separate
display and texture retirement retain their synchronization. Offscreen
Vulkan checks cover mixed submission, rejecting an incomplete request
list, publication and reuse.

The latest [owner profiles](Gameplay%20status.md#independent-timing) used
a 144 FPS limit and a 3840×2160 render target. In the 90 Hz segment,
3,932 regular frames with visibility work took a median 1.54 ms at the
final flush. Another 2,349 without that wait took 0.41 ms. The difference
includes scene cost. Measure the remaining wait when work closes and
compare deadlines and output at matched settings. A 400 FPS target allows
2.5 ms per frame. Choosing it raises the software limit. FIFO VSync still
paces output to the display and Settings shows the selected refresh rate
when it would constrain this choice.

The [graphics queue](../ports/xbox/native/game/startup_native_graphics.c)
used to wake the main thread for direct requests only. Normal job tickets
and acknowledgements could wait for its 1 ms idle timeout. Both now
notify the same condition, including loading work. Retiring one job
with another operation active prompts a recheck. Completion still
requires the original result, fence and acknowledgement.

At 3840×2160 internal resolution with AA and VSync off, the 400 FPS limit
and 1920×1080 desktop output, Settings rose from 279 to 400 GPU output
passes per second and character selection from 217 to 397. The final
43-second menu interval averaged 399.3. These counts measure GPU output
work during menu navigation. They exclude racing and cannot establish
how many frames reached display scanout.

For direct output above 60 FPS the [presenter](../ports/xbox/native/game/host_frame_present.c)
now submits the GPU scaling and gamma pass before the frame clock wait.
[Vulkan](../ports/xbox/runtime/gpu_vulkan_present.c) resumes the same frozen
image, viewport and output settings. It checks transfer completion before
queueing presentation and waits for retirement before publishing. Cancellation
settles pending work before returning the loan. CPU readback and separate
display pacing keep their existing sequence. `NATIVE_FRAME_PACING` separates
preparation, wait, lateness and finish time and records source dimensions.
The offscreen check covers resource retirement. Window pacing, scanout and
sustained 144 FPS still need owner verification.

## Racing at a 400 FPS limit

At 1920×1080 with AA off and 90 Hz physics, the owner's last race averaged
256.4 accepted frames per second over 151 full seconds. The median interval
was 3.80 ms and the 95th percentile was 5.68 ms. The frame budget at 400 FPS
is 2.50 ms. GPU timestamps averaged 0.696 ms for drawing and 0.094 ms for
output. The corresponding 0.690 and 0.136 ms of fence waits overlap GPU
work. The graphics thread spent about 1 ms of CPU time per frame processing
draw batches. Each renderer frame averaged 722 packets and 3.4 clears.
These measurements precede the changes below.

The [graphics owner](../ports/xbox/native/game/rendering/graphics_owner.c) can
submit a texture clear with the following draws on the same target. This
applies to initialized, single-sample color textures such as rider shadows.
An intervening image operation or target switch flushes a standalone clear
when there are no draws. Initial clears, depth targets, multisampling and
frame capture keep their separate operations. The frame profile counts
combined clears in `batch_clears`.

The [Vulkan backend](../ports/xbox/runtime/gpu_vulkan_runtime_draw.c) keeps
descriptor sets by binding layout until the cache closes or the pool resets.
Only the exclusive batch owner can take them after retirement. It rewrites
all descriptors on each new lease. The pool reserves room for two maximum
batches and resets after retirement if allocations exceed one batch.
`NATIVE_BATCH_DESCRIPTORS` reports allocations and reuse at cache close.
[Offscreen checks](../ports/xbox/native/tests/renderer-version-fixture.inc)
verify one submission for a full clear and partial draw, exact RGBA pixels,
deferred completion, 2,048 draws and reuse after pool reset. Compare live
timings on the same course with the same settings.

## High-refresh draw costs

The last owner race before the window pacing change had a median of 688
draw packets across six batches. Over 5,428 frames after the start gate,
renderer time excluding presentation was 4.92 ms at the median and 7.87 ms
at the 95th percentile. Presentation took another 9.78 ms at the median.
A completed physics step took 0.47 ms at the median. The trace predates the
optimizations below. Compare a new owner run with the same course and settings
before drawing conclusions about FPS.

The [Vulkan backend](../ports/xbox/runtime/gpu_vulkan_runtime_draw.c) sets
all dynamic state on the first draw and emits changes in order after that.
Identical uniform data can reuse an immutable offset within the batch.
Descriptor reuse also requires matching layouts, buffers, images and samplers.
An exclusive batch shares a query pool and reads the completed results once.
Resubmission resets the used slots. Other batches keep independent queries.

[Overlay commands](../ports/xbox/native/game/rendering/command_banks.c) share
storage within a capture or submission. Each record keeps its texture readers.
The renderer skips HUD capture when extra frames are disabled. Sampled views
allocate entries for the current roster and pack the active particle tracks
into one allocation per rider. [Packet lifetimes](Known%20behavior.md#replay-restore-and-draw-storage)
cover both frame storage and deferred drawing.

A 64-draw [offscreen check](../ports/xbox/native/tests/renderer-version-fixture.inc)
needed 16 uniform writes of 256 bytes each, down from one per draw. It checked
alpha rejection, viewport and scissor changes, unmeasured draws, query order,
a second open batch and resubmission. Separate retained-frame checks verified
the output pixels. The component check excludes window pacing and game content.

## Frame time-series capture

`SSX3_PROFILE_TIMESERIES=1` adds integer-only, errno-preserving monotonic and thread
CPU diagnostics. [The Source loop](../ports/xbox/native/game/services/game_loop.c)
records complete calls and nested dispatch/service/wait/update/draw durations.
[Renderer cycles](../ports/xbox/native/game/rendering/renderer_frame.c) record prepare,
lock, prior-tail, present, capture, clear/fog, sort, early-current, flush, texture
reap and unlock costs. Default play leaves tracing disabled; no waits, clocks,
GPU completion or game arithmetic are substituted.

[Source present markers](../ports/xbox/native/game/rendering/graphics_owner.c) copy
only actual completed publication/ACK receipts. [Vulkan API markers](../ports/xbox/runtime/gpu_vulkan_present.c)
surround actual queue-present attempts, retaining success/suboptimal acceptance
and real failures. API presents can include retained Replay; an ACK is not a
scanout timestamp. Renderer cycles also span work across publications, so their
sequence number is not invented as a rendered-content identity.

Completed scene calls publish raw course-distance and position bits for actual
human roster entries. Floating-point conversion and course percentages occur
offline. The [analyzer](../ports/xbox/scripts/frame_timeseries.py) emits CSV,
PNG/SVG plots and course-bin median/p95/p99/max intervals. It deduplicates valid
ACK identities, retains separate clock domains, excludes invalid clocks and
clipped intervals, and attaches only matching-renderer past course markers with
an explicit age limit. Dirty/unknown/transition boundaries split course epochs.
Nested loop phases and command/wait spans overlap and must not be added as
exclusive frame costs. MangoHud CSV stays on its own logging-relative time axis.

Use `--native-log`, optional `--mangohud`, `--output-dir` and optional monotonic
`--begin`/`--end` with the analyzer. Enable MangoHud at the actual title command,
using the installed wrapper and a capture-specific writable logging directory;
keep presentation/FPS/filter overrides unset. Run through the shared validation
workflow and preserve executable identity. Per-frame logging, queries, overlay
and CPU sampling add overhead. Main/independent source reviews, nine isolated
parser/plot boundary cases, production-title compilation and the real capture
below passed. Exact GPU-command-to-content-frame identity remains open.

## Metro City performance evidence

A controlled capture through 98.8% course progress confirms the first slowdown's
cause and identifies a separate late renderer bottleneck. Ordinary close and
retirement exited 0. Settings were 1920×1080 borderless output, SSAA with
3840×2160 backing, High terrain, 16× anisotropy and FIFO. Source and executable
stayed frozen. The selected 329-second interval contains 19,553 completed Source
publications and 19,553 accepted Vulkan API presents. Standing/reset time near
4.5% is excluded from the regional comparisons below. These observations do not
qualify MSAA, finish/results or physical scanout.

| Course progress | Measured cadence after draw-cap removal | Cause evidence |
| --- | --- | --- |
| 10.2–22.5% | Mean 16.70 ms, 59.9 FPS; previously 33.34 ms, 30.0 FPS | Original camera policy is active; 1,928 draw attempts bypass its two-update requirement. Updates per draw average 1.002. |
| 30–80% | Mean 16.67 ms, 60.0 FPS | One update per draw, about four packet batches per frame and no immediate visibility draws. |
| 93.0–98.5% | Mean 24.50 ms, 40.8 FPS | About 35 immediate visibility draws per frame; early command execution averages 19.68 ms of a 23.24 ms renderer cycle. |

The original loop explicitly requires two updates before drawing when one-view
camera channel 8 exceeds 0.9, or when multiple views are active. Authentic Metro
map flags match the first region, and the new runtime policy/bypass counters
confirm activation there. The native loop now permits drawing after any consumed
update. Input sampling, 60 Hz simulation, catch-up, actual renderer readiness,
declines and error/close handling remain intact. This intentionally removes retail
throttling; it does not implement independent rendering or 90 Hz physics.

The late region submits sun and light-marker lens-flare visibility queries through
[native occlusion](../ports/xbox/native/game/rendering/occlusion.c). Each previously
opened a separate draw, submitted and waited, then released retained surfaces
through more synchronous Source/Main requests. About 35 queries generated roughly
210 such requests per frame. Source CPU averages 2.85 ms during the 19.68 ms early
stage: much of the elapsed time is serialized renderer work and waiting, rather
than simulation arithmetic. Target/shadow passes also increase. Cache occupancy
peaks at 221, below the 384-entry eviction threshold; zero packet flushes are
caused by eviction or capacity. Enlarging memory budgets is not supported by this
capture.

Direct Vulkan submissions can mix visibility queries and ordinary draws on
one target. This removes a batch and fence wait at each change between the
two. Target changes, result slot reuse and frame completion still flush in
order. Frame capture retains its separate query and ordinary operations. Packets own their copied vertices and retain each real result sink until
completion. A repeated sink flushes its older pending query before reuse, and
renderer storage cannot retire pending sinks. Main shares submission and fence
completion across each query group, then publishes individual actual counts.
Completed prefixes survive later failures; unsubmitted or cancelled work never
becomes available. Resource-close retries retain their owners and first errors.
The lens consumer reads the completed previous frame, so this preserves its
existing result timing without a fence wait for every individual query.

Captured frame versions classify homogeneous query batches, retain committed
prefixes and expose each query's actual result during Replay. Static Main and
independent reviews cover ordering, partial completion, abort, reuse and retirement.
Optimized Debug production-title and lifecycle-target compilation passed. An
existing offscreen Vulkan check confirms individual and batched counts of 16 and
8 samples, mixed-batch rejection during capture, two-draw committed prefixes, repeated Replay,
out-of-range rejection, unchanged output pixels and final retirement. The fixture's
stale empty-detail assertion now reads the actual weather collection. This checks
the backend/capture/Replay component; the complete Source/Main gameplay path and
late-region FPS benefit was initially unqualified. The owner subsequently reports
the framerate drop seems fixed on the batched-query build. That is finite manual
acceptance of the reported slowdown, without a new post-batching time series or
cross-course performance/stability claim. No further game/window run is scoped.

Optional attribution records original policy/value/views, last query coordinates,
current layer, draw attempts/declines, flush reasons, cache activity and aggregated
Source/Main operation costs/status. Query coordinates and current layer are
observations at different moments. Source/Main durations overlap and must not be
summed. Counter analysis rejects resets, saturation and clipped intervals; first
samples are baselines. Twelve offline analysis cases passed. Exact GPU-command to
content-frame association remains open. Diagnostics are disabled during default
play. Raw captures, plots, binaries, receipts and preservation records stay outside
Git in local context; see [resources](#resource-use-and-budgets).
