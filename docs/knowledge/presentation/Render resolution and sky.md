# Render resolution and sky

[Graphics presentation](Graphics%20presentation.md)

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

The [Settings and widescreen plan](../Development%20plan.md#pc-video-settings-and-widescreen)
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
