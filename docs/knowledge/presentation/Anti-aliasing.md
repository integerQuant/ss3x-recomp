# Anti-aliasing

[Graphics presentation](Graphics%20presentation.md)

Image Quality offers Off, FXAA, SMAA 1x, MSAA 2×/4× and SSAA 2× per axis. SSAA supplies four
samples per base pixel. That optional
PC policy renders at twice the selected Render resolution on both axes: a
1920×1080 choice requests 3840×2160 backing. It increases geometry fill, sampled
pixels and memory cost; it is not a measured performance preset or a tiling/seam
repair. The complete frame, including menus, HUD and movies, uses that backing.

The [Core target transaction](../../../src/game/startup/graphics.c)
uses the physical extent for allocation, Source detach/adopt/clear and rollback.
Factor changes also replace backing when the physical dimensions happen to match.
Observation reports the selected base resolution and actual committed factor;
cold startup waits for renderer binding. Original targets remain available during
preparation, and failed allocation follows actual cleanup/recovery. Fresh image,
framebuffer, viewport and color/depth format-usage limits bound choices, alongside
the existing per-image and allocation budgets. Invalid combinations remain staged
unchanged; actual target allocation failure follows the live recovery transaction.
Loading uses the same physical extent. The former 4096 axis ceiling hid
SSAA 2× at 2560×1440. [Physical limits](Resolution%20and%20widescreen%20layout.md)
now admit 5120×2880 and 7680×4320 backing for 1440p and 4K respectively.
SSAA at 4K shades four times as many pixels as 4K with AA off.

Each admitted frame owns its factor through retries, display Replay and gamma
repaint. [Vulkan presentation](../../../src/runtime/vulkan/present_draw.c)
and the [CPU resolve](../../../src/platform/common/video_resolve.c) map to base
pixels, average each physical 2×2 block with nearest-even byte rounding, then
apply the authored/PC gamma curve and opaque output. Off retains the prior exact
nearest mapping. Screenshot/readback output includes the filter; internal captures,
depth/stencil and retained frame versions keep their actual full-resolution data.
They continue to use the existing single-sample formats and resource ownership.

FXAA and SMAA are separate choices beside Off and SSAA. They run at the selected
base render resolution. [FXAA 3.11](../../../src/runtime/shaders/vulkan/aa_fxaa.frag)
uses the reference quality preset 12 with RGB luminance;
[SMAA 1x](../../../src/runtime/vulkan/antialias.c) uses the reference High
preset, luma edges, lookup-weight calculation and neighborhood blending. The
original reference licenses and lossless lookup bytes are retained. Both preserve
the source pixel alpha and leave depth/stencil intact.

The [gameplay scene](../../../src/game/rendering/frames/gameplay_scene_draw.c)
snapshots quality once per logical frame and records each actual camera viewport.
A [bank-owned filter command](../../../src/game/rendering/display/antialias.c)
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
within the allocation ledger. Vulkan holds the color surface from admission
through fence retirement and capture completion. Each full view samples a
compatible color attachment directly. The owner updates descriptors after the
previous submission retires and transitions the source from sampling to the
copy destination. Cropped views and sources without sampling support keep the
isolated input copy. Both paths restore the source layout. Capture records the
filter operation and Replay executes it against owned images before UI.
Timeouts resume pending work. Cancellation retires the actual submission. Resolution replacement closes finished filter caches after Source parking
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

[Multisample images](../../../src/runtime/vulkan/images.c) own actual 2×/4×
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
