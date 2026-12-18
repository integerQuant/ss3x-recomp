# Lighting modernization

**Proposal for review.** Keep the game's lighting calculations and draw order.
Change how Vulkan shades the most expensive materials. Start with the
spotlight beams because their cost is concentrated in a small set of draws.
Investigate the larger scenery cost alongside them. The existing renderer
remains the reference and the initial default.

The goal is lower frame time on desktop and Steam Deck with the original
lighting, including moving silhouettes and intersections. No gameplay, physics,
asset, save or public settings changes are proposed. The numbers below come
from the existing Snow Jam traces and new analysis of those traces. No
replacement shader has been timed.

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

### 1. Measure work by material and state

Add an optional [pipeline statistics query](https://docs.vulkan.org/refpages/latest/refpages/source/VkQueryPipelineStatisticFlagBits.html)
for fragment invocations when the physical device exposes `pipelineStatisticsQuery`.
The [device owner](../../../src/runtime/vulkan/device.c) must request it at
creation for diagnostic runs. Use a bounded pool per in-flight recording
owner, independent of gameplay visibility. Reset retired ranges before the
render pass, bracket complete non-overlapping draw ranges in the recording
command buffer and read available results after its existing fence. Skip
unsupported secondary paths and report missing or truncated samples. Release
the pool with the owning device, including cancellation and device loss.

Join counts to view, submission, draw range, shader, alpha mode, depth
state, effective sampler and physical extent. Split sky, opaque surfaces,
cutouts, blended detail, projected terrain and both beam classes. Record
CPU lighting time, candidate counts, cache misses, uniform bytes and
descriptor reuse separately. Use independent runs for invocation counts,
precise samples, GPU timing and ordinary frame throughput. No extra queue
submission or wait is justified by a statistic.

### 2. Specialize the existing forward renderer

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

### 3. Try coarse shading before a separate light buffer

The Linux device inventory reports pipeline fragment shading rates of 1 × 1,
2 × 1, 1 × 2 and 2 × 2 for single-sample rendering. The port does not
currently enable this feature. Check the [available rate and sample count pairs](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetPhysicalDeviceFragmentShadingRatesKHR.html)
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
