# Lighting modernization

**Stage 1 measured; Stages 2–4 proposed.** Keep the game's lighting calculations and draw order.
Change how Vulkan shades the most expensive materials. Start with the
spotlight beams because their cost is concentrated in a small set of draws.
Investigate the larger scenery cost alongside them. The existing renderer
remains the reference and the initial default.

The goal is lower frame time on desktop and Steam Deck with the original
lighting, including moving silhouettes and intersections. No gameplay, physics,
asset, save or public settings changes are proposed. GPU draw-group times below
come from the existing Snow Jam traces; fragment invocation and CPU lighting
counts come from Stage 1 diagnostic runs on Linux. No replacement shader has
been timed yet.

**First decision.** Start with profiling and one forward-shading experiment.
If fewer fragment invocations leave GPU time unchanged, investigate filtering,
blend traffic and CPU submission before building a compute pass. If GPU time
falls but frame intervals stay flat, trace the critical path through command
recording and fence waits. Judge the result by uncapped frame times and input latency.
Use GPU activity to explain where time remains available.

## Where the time goes

The [opening profile](Frame%20pacing.md#snow-jam-opening-sequence) groups
consecutive draws by vertex layout and fragment program. Splitting the
surface program at the first base terrain draw reveals two different costs.
Values are mean milliseconds per complete sampled batch over 300 draws.
The columns use 36, 59 and 61 batches respectively, with 1080p output.

| Draw group | Gates, SSAA | Gates, AA off | Lineup, SSAA |
| --- | ---: | ---: | ---: |
| Surface program before terrain, normally sky | 0.246 | 0.083 | 0.216 |
| Base terrain | 0.182 | 0.062 | 0.163 |
| Terrain projections | 0.155 | 0.048 | 0.191 |
| Surface program after terrain | 0.677 | 0.222 | 0.504 |
| Blended detail | 0.143 | 0.037 | 0.134 |
| Special material, twelve beams | 0.388 | 0.103 | 0.323 |
| All timed groups, including other work | 2.029 | 0.672 | 1.776 |

Gates cover seconds 1–3 and lineup covers seconds 3–6. Some batches omit
the sky prefix. Its mean includes those zeros. Timestamps include pipeline
overlap and instrumentation overhead. A material group includes rasterization,
texture fetch, depth tests and blending. Its time cannot be assigned to
lighting arithmetic alone. The beams took 19% of the timed gate batch.
Even halving that entire group would save about 0.19 ms of GPU work there.
Only a paired frame measurement can establish how much reaches presentation.

[Clipping](Frame%20pacing.md#snow-jam-gate-lighting-and-scenery-clipping)
removed nine strips per gate frame with no change in mean FPS. A renderer
that combines the twelve lights into one draw while shading the same layers
would still face most of the pixel work.

## Preserve the lighting model

| System | Existing behavior to retain | Optimization boundary |
| --- | --- | --- |
| Scene objects | The [lighting pipeline](../../../src/game/scene/lighting/pipeline.c) uses 32 subject entries and eight [regions](../../../src/game/scene/lighting/region.c). Motion controls updates and base refresh. [Selection](../../../src/game/scene/lighting/weight.c) ranks four candidates in query order. | Preserve region lifetime, eviction, ties, coefficients and tint. Count rebuilds and cache hits before changing CPU work. |
| Riders and menus | [Riders](../../../src/game/player/manager/draw.c) combine effect settings, camera direction, up to eight lights and trick effects. [Menu actors](../../../src/game/frontend/scenes/actor_draw.c) use a palette and camera lighting. | Keep pose sampling, camera dependence, skinning and the alpha channel. Reuse only identical completed inputs. |
| Mesh and scenery shaders | [Mesh](../../../src/runtime/shaders/vulkan/mesh.vert) and [lit patch](../../../src/runtime/shaders/vulkan/patch_basic.vert) vertices evaluate ten four-lane coefficients. Other patch variants use vertex color. | Keep original arithmetic order, normal transforms, clamping, UV transforms and fog. Avoid moving this work to every pixel. |
| Snow, ice and shadows | [Terrain](../../../src/runtime/shaders/vulkan/grid_standard.frag) samples a lightmap. [Reflections](../../../src/runtime/shaders/vulkan/grid_reflected.frag) and [projections](../../../src/runtime/shaders/vulkan/grid_projected.frag) have separate programs. [Rider shadows](Frame%20pacing.md#independent-recording-and-shadow-submission) use ordered target writes and reads. | Preserve sampling, projected coordinates, fade, barriers and image leases. Profile receiver coverage separately from shadow production. |
| Visible beams | [Special strips](../../../src/game/scene/patches/producer.c) carry the artwork. The [fragment program](../../../src/runtime/shaders/vulkan/patch_special.frag) doubles the texture and interpolated color product, clamps it, then applies alpha and depth rules. | Preserve both shells, both faces, UV seams, animation, vertex fade and additive blending. Do not derive a second light on the snow or rider from a visible cone. |

The [dynamic light API](../../../src/game/rendering/scene/dynamic_lights.c)
also contains a spot constructor. The measured beams arrive through the model
producer. Replacing that constructor or introducing tiled lists of physical
lights would leave these twelve draws in place. Deferred lighting would add
screen-sized data and still require a path for transparent surfaces. Revisit
that architecture only if another workload demonstrates a large cost from
evaluating many lights per pixel.

## What the beam shapes permit

The coverage model reconstructs indexed triangles from the saved transforms,
original viewport rounding and scissors. At 1920 × 1080, each value below is an area
divided by the whole output, including the bars. A sum counts overlap across
beams. The union counts each pixel once. Only the last row comes from GPU
sample queries at 3840 × 2160.

| Coverage estimate | Gates, 7 frames | Lineup, 13 frames |
| --- | ---: | ---: |
| All triangle layers | 1.678 | 1.277 |
| One tight rectangle per beam | 1.693 | 1.348 |
| One evaluation per covered pixel per beam | 0.690 | 0.485 |
| One evaluation per pixel in every touched 16 × 16 tile per beam | 0.770 | 0.558 |
| Union of beam silhouettes | 0.487 | 0.381 |
| Samples passing depth and alpha, summed | 0.802 | 0.653 |

A rectangle around each cone costs as much projected area as the strips
at the gates, even before computing intersections. An ideal silhouette
would cut candidate evaluations by about 59% there. A tile list could
approach that footprint, but one evaluation would still have to reproduce
several layers. Neither estimate predicts shader invocations or bandwidth.

Two strips have alpha testing off. Together they project 0.754 frames and
pass 0.459 at the gates. Roughly 39% of that coverage fails without an alpha
test. This is the cleanest place to investigate earlier depth rejection.
Draws 1 and 8 dominate overall coverage, but draw 8 belongs to the alpha-tested
group. Treat their results separately. Never use draw numbers to select a
production shader.

## Proposed Vulkan changes

### 1. Measure work by material and state (Implemented)

Optional [pipeline statistics queries](https://docs.vulkan.org/refpages/latest/refpages/source/VkQueryPipelineStatisticFlagBits.html)
for fragment invocations are enabled by `SSX3_PROFILE_FRAGMENTS=1` (with
optional `SSX3_PROFILE_FRAGMENT_STRIDE`) when the physical device exposes
`pipelineStatisticsQuery`. The [device owner](../../../src/runtime/vulkan/device.c)
requests the feature only for those diagnostic runs and leaves it disabled
otherwise. The [draw runtime](../../../src/runtime/vulkan/runtime_draw.c)
owns a bounded 512-slot query pool per recording owner, independent of gameplay
visibility, resets used slots before the render pass, brackets complete
non-overlapping material/state ranges in primary command buffers, skips
secondary tail buffers with explicit `NATIVE_FRAGMENT_STATS_SKIPPED` records,
reads available results after the existing fence without waiting, reports
missing or truncated samples, and destroys pools on close, cancellation and
device loss. View and sky tags flow from the [command banks](../../../src/game/rendering/commands/command_banks.c),
[sky path](../../../src/game/gameplay/world/sky.c) and [patch draw](../../../src/game/scene/patches/draw.c).

Independent CPU lighting, uniform and descriptor counters are enabled by
`SSX3_PROFILE_LIGHTING=1` across the [lighting pipeline](../../../src/game/scene/lighting/pipeline.c),
[cache](../../../src/game/scene/lighting/cache.c), [selection](../../../src/game/scene/lighting/weight.c),
[frame submission](../../../src/game/rendering/frames/frame.c) and
[draw runtime](../../../src/runtime/vulkan/runtime_draw.c).

#### Stage 1 Linux Snow Jam measurements

Independent uncapped Classic Single Event runs at 1080p, 90 Hz physics, Maximum
terrain and 16× anisotropy in headless Gamescope (2× SSAA at 3840 × 2160,
8,294,400 pixels; AA-off control at 1920 × 1080, 2,073,600 pixels). Every
sampled primary batch completed with zero missing or truncated ranges (maximum
52 of 512 slots). Values below are mean fragment invocations per complete
sampled batch (`>= 100` draws) expressed in full-frame equivalents (`invocations / target_pixels`):

| Category | Gates (1–3 s), SSAA | Lineup (3–6 s), SSAA | Briefing (7–11 s), SSAA | Racing (0–6 s), SSAA |
| --- | ---: | ---: | ---: | ---: |
| Opaque surfaces (`frag=15`, `ONE/ZERO`, alpha off) | 1.634 (22.6%) | 1.279 (20.1%) | 1.125 (16.4%) | 0.388 (7.4%) |
| Alpha-tested cutouts (`frag=15`, `alpha > 128`) | 0.864 (12.0%) | 0.653 (10.3%) | 0.648 (9.4%) | 0.581 (11.1%) |
| Sky (`frag=15`, `depth=ALWAYS`, no write) | 0.764 (10.6%) | 0.790 (12.4%) | 0.855 (12.5%) | 0.000 (0.0%) |
| Beams, alpha test on (10 draws) | 0.915 (12.7%) | 0.613 (9.6%) | 1.921 (28.0%) | 0.082 (1.6%) |
| Beams, alpha test off (2 draws) | 0.755 (10.5%) | 0.672 (10.6%) | 0.151 (2.2%) | 0.024 (0.5%) |
| Base terrain (`frag=3`) | 0.596 (8.3%) | 0.506 (8.0%) | 0.684 (10.0%) | 0.974 (18.7%) |
| Terrain projections (`frag=5`) | 0.566 (7.8%) | 0.663 (10.4%) | 0.252 (3.7%) | 2.016 (38.7%) |
| Blended detail (`frag=19`) | 0.575 (8.0%) | 0.554 (8.7%) | 0.229 (3.3%) | 0.153 (2.9%) |
| Meshes, effects, shadows and other | 0.551 (7.6%) | 0.624 (9.8%) | 0.998 (14.5%) | 1.000 (19.2%) |
| Total invocations per batch (frames) | 7.220 (59.9M) | 6.354 (52.7M) | 6.863 (56.9M) | 5.215 (43.3M) |

Key findings guiding Stage 2 and Stage 4:

- **Beams shade 100% of projected coverage.** The two alpha-off beams invoke
  0.755 frames at the gates, matching the offline 0.754 projected estimate
  despite only 0.459 passing depth. Unconditional `gl_FragDepth` in
  [fog_fragment.glsl](../../../src/runtime/shaders/vulkan/fog_fragment.glsl)
  prevents early depth rejection. During briefing, the alpha-tested beams rise
  to 1.921 frames (28.0% of all fragment work).
- **Opaque scenery and sky use `ONE`/`ZERO` blend.** Opaque `patch_surface`
  strips (`230` draws at gates, 1.634 frames) and opaque sky (`0.506` of `0.764`
  sky frames at gates, `depth=ALWAYS`, no depth write) both have alpha testing
  off and are direct targets for Stage 2 exact specialization.
- **Projected terrain dominates racing.** During active racing, 12
  `terrain_projected` draws invoke 2.016 frames (38.7% of all fragment shader
  invocations), ahead of base terrain (0.974) and scenery combined (0.969).
  Verify conservative projection scissor bounds in Stage 4.
- **CPU lighting is negligible.** Across gates and lineup, `select8` averaged
  16.1–16.5 µs/frame (6 riders, 96 candidates) and `pipeline_update` averaged
  0.0 µs/frame; during racing, `pipeline_update` averaged 4.4 µs/frame (4.9
  static cache hits, 0 misses or region rebuilds) and `select8` 4.0 µs/frame.
  No CPU lighting cache rewrite is warranted.
- **Patch lighting uniforms repeat heavily.** At the gates, 628.2 patch draws
  per batch carried only 1.7 unique 160-byte lighting blocks (524.5 repeated
  with different transforms), while total uniform writes remained modest
  (`71 KB` raster + `481 KB` semantic per batch; 863/1,004 descriptors shared).
- **AA-off scaling matched 4×.** At 1920 × 1080 without SSAA, frame-equivalent
  invocations matched SSAA across windows (7.333 frames at gates, 6.427 at
  lineup, 5.018 in racing; `beam_alpha_off` 0.758, `beam_alpha_on` 0.915).

### 2. Specialize the existing forward renderer (implemented)

Select an immutable variant when the [draw request](../../../src/game/scene/patches/draw.c)
has its final material, raster state and target. Carry the choice through
queued packets, secondary recording and pipeline lookup. Include variant and
shading rate in key construction, equality and hash. The [pipeline cache](../../../src/runtime/vulkan/runtime_draw.c)
currently removes several dynamic raster fields from its key. Never infer
eligibility from the resulting key. Keep all original state mutations even
when a draw takes the cheaper path.

| Variant | Eligibility and behavior | Required fidelity |
| --- | --- | --- |
| Reference | Every draw is supported by its current path. Use on any uncertainty. | Current output |
| Exact specialization | Eliminate the runtime alpha branch only when both alpha discard and test are off. Omit fragment depth output only when the test is disabled or always passes, writes are off, and no stencil or query side effects apply. Retain fog and existing blending. | Identical color, depth, stencil and visibility |
| Beam depth experiment | Known additive, two-sided beam on the main single-sample target, depth test less-or-equal, no depth write, stencil, visibility query or prepass. Start with alpha testing off. Compare fixed-function interpolated depth with the reference at full shading rate. | Approximate until proven otherwise |
| Beam rate experiment | Only after isolating depth differences, use the accepted depth path with 2 × 2 shading on 2× SSAA. Test alpha-tested beams separately at full rate first. | Close visual match with explicit review |

The [shared fragment finish](../../../src/runtime/shaders/vulkan/fog_fragment.glsl)
rounds depth to the nearest even step on a 24-bit grid. The [surface](../../../src/runtime/vulkan/surface.c)
stores floating-point depth and stencil. A read-only depth comparison can
still change at a contact edge. Removing the shader depth output permits
earlier testing but does not guarantee a speedup. Never force early tests
on depth-writing cutouts or substitute unrounded depth for an equality pass.
Keep the existing [patch prepass](../../../src/game/scene/spatial/patch.c)
and its matching blended pass together.

For approximate paths, classify supported beam geometry at model admission
using decoded strip topology, paired shell profiles, UVs and vertex fade.
Bind the classification to model and stream generations. Recheck active
texture stages, blend equation, factors, write mask and viewport at draw
time. The special material flag alone is insufficient. Reject unknown
geometry, disabled stages, warps without coverage evidence, unsupported
views, offscreen passes and MSAA. Never key behavior on a course, texture
slot or camera time.

#### Stage 2 implementation and Linux measurements (SD50)

The Stage 2 pipeline and developer override (`SSX3_LIGHTING_MODE=reference`
default, `exact`, `beam_depth_alpha_off`, `beam_depth`) are implemented across
[fog_fragment.glsl](../../../src/runtime/shaders/vulkan/fog_fragment.glsl),
[vulkan_shaders.py](../../../scripts/vulkan_shaders.py) (11 new specialized
patch SPIR-V modules), [runtime_draw.c](../../../src/runtime/vulkan/runtime_draw.c),
[model_asset.c](../../../src/game/scene/patches/model_asset.c),
[draw.c](../../../src/game/scene/patches/draw.c) and
[graphics_owner.c](../../../src/game/rendering/startup/graphics_owner.c).
Per-variant usage and fallback reasons are reported via
`NATIVE_LIGHTING_VARIANTS`, and `NATIVE_FRAGMENT_STAT` records `variant` and
`rate`. The reference renderer remains the default; approximate beam-depth
paths stay opt-in pending explicit visual review of matched stills and moving
footage.

- **Offscreen Vulkan verification (`stage2-render-versions-3`):** All five
  exact cases (`EXACT_NO_ALPHA` surface/detail, `EXACT_NO_DEPTH` surface,
  `EXACT_NO_ALPHA_NO_DEPTH` surface/special) matched the reference bit-for-bit
  in both RGBA color and logical D24S8 depth/stencil. Both `BEAM_DEPTH_NO_ALPHA`
  and `BEAM_DEPTH_ALPHA` matched stored depth/stencil and cut occluded
  invocations from `256` to `128` (-50.0%). Classifier unit checks covered
  paired 8-sided frustums, 1/16-scaled and transposed UVs, generation-bound
  invalidation and single-shell rejection; admission checks verified rejection
  of missing depth targets, disabled stages, MSAA, non-1×1 rates and invalid
  raster states.
- **2× SSAA fragment invocations (Snow Jam, 1080p, 90 Hz, Max terrain, 16× aniso):**
  All 12 gate beams classified (`v4=2.0`, `v5=10.0`, zero false fallbacks),
  single-shell racing `PATCH_SPECIAL` objects cleanly fell back
  (`fb_unknown_geom=4475`), 2× MSAA rejected all beam draws
  (`fb_target_msaa=69386`), sky retained `EXACT_NO_ALPHA` because `stencil=1`,
  and zero specialized pipelines compiled during play. In `gates_1_3s`,
  `beam_alpha_off` dropped `0.753 → 0.470` frames (-37.6%) and `beam_alpha_on`
  dropped `0.917 → 0.517` frames (-43.6%), cutting total frame invocations from
  `7.214` to `6.497` frames (-9.9%). In `lineup_3_6s`, total invocations dropped
  `6.327 → 5.728` frames (-9.5%); in `briefing_7_11s`, `beam_alpha_on` dropped
  `1.973 → 1.611` frames (-18.3%).
- **3-pair alternating uncapped timing (2× SSAA, RX 9060 XT / RADV GFX1200):**

| Window (2× SSAA) | `exact` vs `reference` | `beam_depth_alpha_off` vs `reference` | `beam_depth` vs `reference` |
| --- | --- | --- | --- |
| Gates (`1–3 s`) | +1.35 FPS, p50 -0.026 ms, GPU0 -0.011 ms | +8.98 FPS, p50 -0.212 ms, GPU0 -0.185 ms (-0.202..-0.176) | +17.04 FPS (+8.5%), p50 -0.385 ms (-0.477..-0.317), p95 -0.374 ms, GPU0 -0.377 ms (-0.425..-0.337) |
| Lineup (`3–6 s`) | +1.01 FPS, p50 -0.002 ms, GPU0 -0.002 ms | +5.67 FPS, p50 -0.106 ms, GPU0 -0.100 ms (-0.153..-0.072) | +10.12 FPS (+4.4%), p50 -0.174 ms (-0.272..-0.072), p95 -0.243 ms, GPU0 -0.219 ms (-0.275..-0.170) |
| Briefing (`7–11 s`) | +0.91 FPS, p50 -0.006 ms, GPU0 -0.032 ms | +0.36 FPS, p50 +0.003 ms, GPU0 -0.020 ms | -0.67 FPS, p50 +0.009 ms, GPU0 -0.021 ms |
| Racing (`0–6 s`) | -2.19 FPS, p50 -0.008 ms, GPU0 +0.013 ms | -3.73 FPS, p50 +0.025 ms, GPU0 +0.021 ms | +1.77 FPS, p50 -0.042 ms, GPU0 -0.012 ms |

- **Draw-group attribution (`dg-ref` vs `dg-all`, 2× SSAA) & AA-off control:**
  Removing `gl_FragDepth` reduced `frag=21` (`PATCH_SPECIAL`) GPU time from
  `0.516 ms` (20.1%) to `0.145 ms` (6.6%, **-71.9%**) in `gates_1_3s`, from
  `0.429 ms` to `0.130 ms` (-69.7%) in `lineup_3_6s`, and from `0.306 ms` to
  `0.149 ms` (-51.3%) in `briefing_7_11s`. Controller `p95` remained unchanged
  (`-0.015 ms` at gates, `+0.001 ms` in racing). Under the 1080p AA-off control,
  `beam_depth` scaled linearly (`GPU0 -0.099 ms` at gates, `-0.088 ms` lineup,
  `-0.132 ms` briefing, `+0.000 ms` racing). With `frag=21` now down to
  `0.145 ms` at gates, Stage 3 coarse shading (`2 × 2` VRS) has limited
  remaining headroom on desktop RADV, while Stage 4 terrain projections
  (`frag=5`, `0.453 ms` = 35.1% of racing GPU) and opaque/cutout surface
  (`frag=15`, `1.184 ms` = 53.8% of gate GPU) are now the largest GPU targets.

### 3. Try coarse shading before a separate light buffer (implemented, experimental)

The Linux device inventory reports pipeline fragment shading rates of 1 × 1,
2 × 1, 1 × 2 and 2 × 2 for single-sample rendering. Check the
[available rate and sample count pairs](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetPhysicalDeviceFragmentShadingRatesKHR.html)
for each device. Enable [pipeline fragment shading rate](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_fragment_shading_rate.html)
only where supported. Use a static pipeline rate with both combiners set to
keep the pipeline value. Preserve 1 × 1 everywhere else.

With [2× SSAA](Anti-aliasing.md), a 2 × 2 group nominally spans one output
pixel. Keep full-resolution triangle coverage, fixed-function depth testing,
target, blend order and resolve. Sharing shading can change interpolated
color, texture derivatives, mip choice and alpha rejection. A shader depth
output may also share a depth value or [restrict the effective rate](https://docs.vulkan.org/spec/latest/chapters/primsrast.html).
Keep the rounded reference at 1 × 1. Check actual invocation counts.
A fourfold reduction in ideal shading sites cannot be applied to blending,
bandwidth or total GPU time.

#### Stage 3 implementation and Linux measurements (SD51)

Optional `VK_KHR_fragment_shading_rate` (`pipelineFragmentShadingRate`) is
queried and enabled only when the device reports a single-sample `2 × 2` pair
via `vkGetPhysicalDeviceFragmentShadingRatesKHR` in
[device.c](../../../src/runtime/vulkan/device.c). Static `2 × 2` pipelines with
`{KEEP, KEEP}` combiners are pre-warmed and admitted only for `BEAM_DEPTH_*`
variants on single-sample depth targets in
[runtime_draw.c](../../../src/runtime/vulkan/runtime_draw.c). In
[graphics_owner.c](../../../src/game/rendering/startup/graphics_owner.c),
`SSX3_LIGHTING_MODE=beam_rate_alpha_off` (2 × 2 on alpha-off beams, 1 × 1 on
alpha-on beams) and `SSX3_LIGHTING_MODE=beam_rate` (2 × 2 on both) gate 2 × 2
strictly on `SSX3_HOST_AA_SSAA_2X` plus device capability, logging `rate_2x2`,
`fb_vrs_unsupported` and `fb_not_ssaa` in `NATIVE_LIGHTING_VARIANTS`.

- **Offscreen Vulkan verification (`stage3-render-versions-1`):** Passed
  (`NATIVE_RENDER_VERSIONS_PASS`). Both `BEAM_DEPTH_NO_ALPHA` and
  `BEAM_DEPTH_ALPHA` at `2 × 2` preserved stored depth/stencil, destination
  alpha and occluded-half color bit-for-bit while cutting fragment invocations
  from `128` (`1 × 1` Early-Z) to `36` (`2 × 2` VRS, -71.9% vs Early-Z, -85.9%
  vs reference `256`). Admission checks rejected `2 × 2` on reference/exact
  variants and rejected `2 × 1` / `1 × 2`.
- **2× SSAA fragment invocations (Snow Jam, 1080p):** On top of Stage 2
  `beam_depth`, `beam_rate` cut `beam_alpha_off` from `0.468 → 0.119` frames
  (-74.6%, -84.2% vs reference) and `beam_alpha_on` from `0.533 → 0.138` frames
  (-74.1%, -85.0% vs reference) in `gates_1_3s`, dropping total frame
  invocations from `6.511 → 5.773` frames (-11.3% vs `beam_depth`, -20.0% vs
  reference). In `briefing_7_11s`, `beam_alpha_on` dropped `1.647 → 0.439`
  frames (-73.3%) and total invocations dropped `6.568 → 5.321` (-19.0%). The
  1080p AA-off control rejected all `2 × 2` requests (`rate_2x2=0`,
  `fb_not_ssaa=74546`), and zero patch pipelines compiled during play.
- **Draw-group GPU time & 3-pair alternating timing (RX 9060 XT / RADV GFX1200):**
  Isolated `frag=21` GPU time moved from `0.145 → 0.135 ms` (-0.010 ms) at
  gates, `0.131 → 0.121 ms` (-0.010 ms) at lineup and `0.156 → 0.143 ms`
  (-0.013 ms) at briefing. Across 3 alternating uncapped 2× SSAA pairs,
  `beam_depth` again beat `reference` cleanly (`+16.74 FPS`, `GPU0 -0.364 ms`
  at gates; `+14.22 FPS`, `GPU0 -0.260 ms` at lineup), while `beam_rate` vs
  `beam_depth` stayed within noise (`GPU0 -0.007 ms` at gates, `+0.007 ms` at
  lineup). Full-resolution depth/blend ROP work dominates the remaining
  `0.14 ms` beam cost on desktop RADV, so `beam_rate` remains **experimental /
  opt-in** on desktop (kept available for Steam Deck evaluation where shader
  fill-rate is tighter). Stage 4 projection scissor bounds (`frag=5`, `0.453 ms`
  / 35.1% of racing GPU) is now the highest-leverage next GPU optimization.

### 4. Reduce repeated scenery work where measurements justify it

- **Sky and opaque materials.** Measure the exact specializations separately.
  Keep the [camera-relative sky](Render%20resolution%20and%20sky.md#sky-composition)
  before terrain. Measure actual anisotropy and mip selection on the cones
  before considering sampler changes. Preserve the user's filtering setting.
- **Static model uploads.** A patch uniform is 320 bytes, half of it lighting.
  The current batch already compares complete blocks in four slots indexed by
  vertex layout. Count how often lighting repeats while transforms change.
  If CPU time warrants it, intern identical final coefficient bytes per
  recording arena and index them from per-draw data. Compare full bytes on
  hash hits. Include offset alignment, descriptor work and additional GPU
  reads in the cost. Keep the original inline layout on overflow. No shared
  mutable table between recording workers.
- **Lighting ownership.** A negative patch variant uploads its chain head's
  coefficients. Later draws can inherit an earlier upload, including one
  from a [mesh command](../../../src/game/rendering/commands/commands.c).
  Capture the resolved value at execution. Never deduplicate by object handle
  alone. Preserve update order and the original floating-point operations.
  Retire arena references only after their last reader completes.
- **Projection and shadow receivers.** Measure receiver samples, clipped
  bounds and shadow count per view. If projections shade outside a known
  footprint, intersect the current scissor with conservative projected bounds,
  expanded for filtering and raster rounding. Fall back on near-plane
  crossings. Verify every predicted rejection by issuing the original draw
  during audits. Keep shadow generation cadence and visibility unchanged.

## When a separate beam renderer is worth trying

Only pursue this if the portable full-rate path remains expensive and coarse
shading is unavailable or insufficient on the target. Compare the following
with the best accepted forward variant.

1. For **2× SSAA only**, accumulate the original beam strips at output
   resolution. Use the four corresponding scene depths to detect mixed
   foreground and background coverage. At discontinuities shade the original
   strips at full resolution, excluding those pixels from the low-resolution
   composite. Count the cost of finding edges, splitting work and compositing.
   Keep the composite at the original contiguous additive run, before particles
   and UI. Reject runs interrupted by other materials, target changes or queries.
2. If shading still dominates, evaluate **16 × 16 output tiles** using
   conservative projected bounds. Keep an ordered list of overlapping beams
   per tile. For each covered ray intersect both finite octagonal shells,
   clip hits against scene depth, reconstruct the authored face UVs and vertex
   fade, then apply texture, clamp, alpha and blend in strip order. Handle
   camera entry, near clipping, shared edges, seams and empty tiles. Fall back
   for unsupported topology or list overflow before recording the run.
   A smooth circular cone or a single density integral needs separate visual
   approval because it changes the authored profile.

The existing depth image has attachment and transfer usage. Sampling it
requires a supported depth view and usage change or a separate depth copy.
Budget transitions, pass restarts, image stores and synchronization. One
1920 × 1080 RGBA16F accumulator alone costs 15.8 MiB before alignment,
edge masks or additional in-flight copies. A single composite also changes
where the current RGBA8 target rounds and saturates each contribution.
Preserve destination alpha and write masks. Do not move beams after the
final resolve.

Allocate optional targets through the existing surface budget. Recreate
them on extent, sample count or device generation changes. Retain old
resources through outstanding frames. On unsupported formats, budget
refusal or missing inputs, choose the reference before recording. After
submission, propagate real failures through normal recovery. Never retry a
partially applied additive run. Keep the current submission boundary.

## Qualification and rollout

These are proposed decision thresholds for review. They are not measured gains.

| Check | Proposed acceptance |
| --- | --- |
| Exact paths | Identical color bytes, logical depth, stencil, sample counts and retained frame behavior on matched inputs. |
| Approximate paths | No changes outside the beam footprint expanded by the resolve filter. Identical stored depth and stencil. Within that footprint, target mean absolute RGB error ≤ 1 and 99th percentile absolute channel error ≤ 4 on an 8-bit scale after resolve. Review localized errors and motion even if averages pass. |
| Useful gain | Target at least 0.10 ms saved in the gate batch including all added work and a repeatable reduction in median frame time beyond run-to-run variation on the intended device. Keep a result experimental if only counters improve. |
| Regressions | Investigate any reproducible increase in p95 or p99 frame interval, p95 controller request time, memory pressure, loading stalls or pipeline compilation during play. No extra CPU waits, device errors, broken visibility or resource leaks. |

1. **Capture once for image comparisons.** Retain identical immutable
   draw inputs and pre-run color, depth and stencil in a private offscreen
   comparison. Run reference and candidate from separate copies. Compare
   before and after resolve. Keep comparison work out of timing runs.
   Inspect rider edges, gate posts, clipped cones, bright overlaps, fades,
   camera cuts and movement for halos, shimmer and popping. Use Xbox
   reference footage if authored behavior is uncertain.
2. **Measure in real play.** Use at least three pairs with alternating
   order, identical settings, warmed pipelines and comparable clocks.
   Match the gate and lineup windows separately, then 30 seconds of racing.
   Record accepted presentation intervals, controller request time, GPU
   work, graphics engine activity, temperatures, clocks, visible riders,
   shadow passes and memory. Report paired differences and spread.
   Include all passes and any new barriers. Check cold entry separately.
3. **Cover other workloads.** Start on Linux at uncapped 1080p with Maximum
   terrain, 90 Hz physics and SSAA, with AA off as a control. Include Metro
   City, a course without eligible beams, menus, rider boost, Replay, split
   views, camera changes, resize, capture and shutdown. Check 60 Hz physics
   and other AA modes for fallback. Validate Windows and Deck Gaming Mode
   independently at supported resolutions and power settings. Keep Classic
   and private Remix results separate.
4. **Ship independently.** Provide a developer override to force reference
   rendering and report per-variant usage and fallback reasons. Require
   review of matched stills and moving footage before enabling an approximate
   path. Keep unsupported devices on the reference. A failed experiment
   must be removable without changing assets, serialized settings or saves.
