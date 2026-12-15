# Resolution and widescreen layout

[Graphics presentation](Graphics%20presentation.md)

## Independent render resolution

Settings → Display stages **Render resolution** independently of output
resolution. The 4:3 presets are 640×480, 960×720, 1280×960, 1600×1200,
1920×1440, 2560×1920 and 2880×2160. Image, framebuffer and viewport limits
apply after accounting for supersampling.

Source logical coordinates, simulation and media clocks remain unchanged.

[The graphics Core](../../../src/game/startup/graphics.c) parks Source
after an actual completed present, drains the prior display replay/frame-version
owners and asks the service to allocate replacement backing while the old bundle
remains selected. [The service](../../../src/platform/common/graphics_service.c)
keeps two stable original owner slots; selecting one changes its actual generation,
never copies an opaque owner pointer. Failed preparation retains old targets and
any partial candidate until genuine cleanup. Legacy destructive reset is excluded
while replacement is active.

[The renderer callback](../../../src/game/rendering/buffers/targets.c) runs on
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

The [render limits](../../../src/platform/common/render_limits.h) allow a base
resolution up to 4096 per axis. Supersampling can use up to 8192 per axis
and 128 MiB per packed image. The graphics factory checks both target bundles
against 2 GiB of logical GPU storage and 1 GiB of readback charges. The Vulkan
allocator independently checks 2 GiB of actual reservations across resources.
Device capabilities and allocation failures still govern admission.

Eight result slots share a 1 GiB arena. The producer writes the complete
published range before readers can access it. Retirement clears that range.
The loading service allocates separate scratch space on demand.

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

[Camera setup](../../../src/game/rendering/scene/camera.c) preserves the original
4:3 arithmetic. Wider default-target perspectives retain vertical framing and
original FOV/border corrections while extending horizontal view. The real projection
feeds frustum/box/sphere culling and occlusion; lens markers use corresponding screen
coordinates. Fixed offscreen targets retain their authored projection. Live attachment
refreshes actual default camera matrices. Camera and command-bank snapshots carry
explicit projection type, target role and aspect so later draws use the correct
scale even after camera scopes change. Already culled command banks cannot recover
objects until the next authentic scene rebuild; no extra frame or event is generated.

[HUD layouts](../../../src/game/gameplay/hud/draw.c) use temporary edge/center
anchors, including the existing two-view mirroring. The [course indicator](HUD%20and%20frontend.md#widescreen-course-indicator)
now consumes the same adapted scope instead of retaining its original viewport. Authored menus keep one centered
composition: independently moving roots separated labels from their artwork. Full-canvas
backgrounds cover the actual camera bounds while text and icons retain their proportions.
Video rows share one owned native group through activation, partial allocation and
teardown. Logical coordinates remain 640×480; each queued draw owns its canvas scale. Unknown projection
roles remain unmodified. Loading and immediate overlays use their own explicit policy.
Transition masks and their captured scene expand across the full frame with
unchanged UVs; they do not inherit the narrower text/icon canvas.

[Loading screens](../../../src/game/frontend/loading/ui.c) use the
active camera width to move the progress value, caption and corner artwork
by the same margin. Two offset backgrounds regain full coverage. This
applies to wide primary targets only. Each draw restores the authored
positions even if a child fails. The original screen graph and animation
tracks remain available for the next update.

[Movies](../../../src/game/audio/movie/image.c) retain authored framing,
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
The overview shows staged values. The [layout](../../../src/game/frontend/options/video_layout.h)
uses applied dimensions for the focus bar, guides, full-row pointer targets,
prompts and measured help width. Changing an unconfirmed aspect in the list
does not move the pointer targets. A committed surface change reflows the
footer. See [menu corrections](../behavior/Scene%20and%20menu%20fixes.md#menu-descriptions-and-display-recovery). Up/Down selects a row;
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
