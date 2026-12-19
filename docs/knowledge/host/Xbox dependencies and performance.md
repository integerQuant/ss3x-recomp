# Xbox dependencies and performance

The Linux port can [submit rider shadows with the scene](../presentation/Frame%20pacing.md#independent-recording-and-shadow-submission)
and service controller captures during draw preparation as well as
[frame and GPU waits](../presentation/Frame%20pacing.md#overlap-and-controller-wake-up). The desktop traces below describe the original
behavior. The storage and loading notes combine source review, original archive data and Linux checks.

## Scope

Before this note, a case-insensitive substring search across all 2,618
tracked files found 251 occurrences on 222 lines in 97 files. No tracked
path contained the term. Of the 139 occurrences under `src`, 38 were
comments or attributions, 33 were frontend or gameplay UI references, 28
were save UI references, 21 were Replay format references, 18 were audio
codec references and one was the disc signature. The other 112 occurred in
documentation (82), packaging (16), tests (7) and build or reference files (7).

These are occurrences, including repeated identifiers on a line. The
behavior review also followed producers and consumers without a console
name, including timing, resource lifetimes and file access. It covers the
tracked port, four English locale tables and archive directories on the
USA disc. Artwork, other disc editions and every possible runtime branch
remain outside that count.

The per-rider passes, serialized input timer and save prompts follow game
behavior. Packet copies, cross-thread requests and Vulkan cache policies
are choices made by the port. The [renderer](../../../src/game/rendering/frames/frame.c)
already omits the console's forced raster reads and debug register writes.

## Frame pacing

The [desktop comparison](../presentation/Frame%20pacing.md#local-gamescope-comparison)
has four 30-second Snow Jam racing windows, each with 2,700 accepted
presentations at 90 Hz and 1,800 input captures. These are application
measurements. The [Deck opening](../presentation/Frame%20pacing.md#steam-deck-snow-jam)
has system counters only. Its 55.8 FPS remains unexplained.

| Desktop route | Draw batches per frame | Target flushes per frame | Controller capture p95 | Time to claim p95 |
| --- | ---: | ---: | ---: | ---: |
| Sway | 6.38 | 4.38 | 4.87 ms | 4.83 ms |
| Gamescope with layer and 90 FPS limit | 6.21 | 4.21 | 2.22 ms | 2.18 ms |
| Gamescope with layer and no compositor limit | 6.53 | 4.53 | 3.22 ms | 3.19 ms |
| Gamescope without layer or compositor limit | 6.34 | 4.34 | 4.21 ms | 4.18 ms |

Use consecutive differences of the cumulative graphics counters within
each window (2,699 intervals). Shadow and patch counts reset each frame.
A target flush counts a submitted batch. A request can also find an empty
queue or retire work already submitted. GPU execution overlaps fence waits.

### 1. Reduce forced draw boundaries

[Each rider shadow](../../../src/game/player/presentation/shadow.c) has a
128 × 128 target. [Capture](../../../src/game/player/manager/draw.c) selects
it, clears it, draws the rider and board, then restores the default target.
Some captures already reuse a held image. The [commands](../../../src/game/rendering/commands/commands.c)
reach [change_targets](../../../src/game/rendering/startup/graphics_owner.c),
which previously flushed before checking for identical default attachments.

Across the four windows, target switches accounted for 68–69% of draw
batches. Each frame averaged one overlapped batch. With Gamescope's layer
and limit, 468 intervals ending with fewer than 16 secondary mesh draws
averaged two target flushes. The 369 ending with at least 48 averaged
seven. These groups differ in scene complexity. They do not establish
how many flushes were redundant or how much GPU time shadows took.

Compatible passes share one submission. Each retains its own clear,
viewport, draws and image. [Reusing shadow surfaces](../presentation/Frame%20pacing.md#overlap-before-rider-shadows)
also lets Source prepare the next packets while earlier draws run.
Check the remaining
target and fence costs on Deck alongside [visibility reads](../../../src/game/rendering/scene/occlusion.c)
and presentation.

### 2. Service input during long presentation waits

The [timer](../../../src/game/input/input_engine.c) holds the Replay lock
while [one request](../../../src/game/input/input_owner.c) gathers all four
ports on the SDL thread. Of 7,200 capture requests, 3,597 took over 1 ms
from queue to return. Every slow request was already queued when an
accepted [presentation](../../../src/runtime/vulkan/present.c) returned.
The main thread claimed it afterward. In all four runs the 95th percentile
from claim to completion was below 0.04 ms.

The SDL owner can now service queued captures during the absolute
[frame clock wait](../../../src/platform/common/frame_clock.c). The
[existing wakeup](../behavior/Input%20and%20pause%20fixes.md#controller-request-wakeups)
still signals the graphics work queue. Blocking image acquisition, GPU
work and compositor calls can still delay a capture. Request timings
exclude physical input and display latency.

### 3. Avoid recopying immutable geometry

The original four windows averaged 590–603 packets and 244–253 terrain
patch draws per frame. [Frame packets](../../../src/game/rendering/frames/frame_packet.c)
copied all vertices and indices before the [Vulkan cache](../../../src/runtime/vulkan/runtime_draw.c)
could recognize a hit. Across the full sessions including menus, the cache
saved 7.4–7.8 GB of writes per session and reset 110–115 times.

Both stages now [reuse matching ranges](../presentation/Frame%20pacing.md#geometry-reuse-and-gpu-waits).
Changing [terrain](../presentation/Terrain%20rendering.md), animations
and effects retain separate snapshots. The sampled key only selects
candidates for full byte comparison. A page generation check rejects
stale offsets after eviction.

The race windows had no capacity or eviction flushes and no logged pipeline
creation. Raising batch or texture limits and adding a disk pipeline cache
have little support for this particular slowdown.

### 4. Batch adjacent text draws

[Projected text](../../../src/game/rendering/fonts/font_draw.c) emits
the shadow first with its own priority. The
[glyph producer](../../../src/game/rendering/fonts/glyph_producer.c)
reserves a command and four vertices per glyph. The
[draw builder](../../../src/game/rendering/commands/draw_builders.c)
turns each into a separate strip. After sorting, the [graphics owner](../../../src/game/rendering/startup/graphics_owner.c)
can combine up to 16 consecutive textured quads in one indexed draw.
It requires matching targets, texture owners, transforms, clipping and
raster state. [Frame packets](../../../src/game/rendering/frames/frame_packet.c)
preserve strip winding, shadow priority and blending order. The original
producer limits still apply. Queries, readbacks, capture candidates and
submitted draws stay separate.

The Linux [Vulkan test](../../../tests/native/fixtures/renderer-version-fixture.inc)
compared overlapping translucent quads on a 4 × 4 target. All 64 bytes
matched separate draws. One SSAA menu session capped at 90 FPS recorded
1,566,862 packets and 2,914,249 joins. Each join avoided one packet.
The count includes textured UI quads that share the glyph layout. Course
measurements for the changes below use that batching in both builds.

The [text setter](../../../src/game/frontend/ui/text.c) keeps UTF-16
storage and the line table while the label fits. It copies overlapping
input safely, wraps in the owned buffer, splits using the live separator
and discards storage on clear. The original 800-unit bound and the
font-dependent line breaks still apply. Truncation uses bounded scratch
space. [Profile rows](../../../src/game/frontend/menus/profile_screen.c)
derive the date and time from a single calendar conversion.

### 5. Prepare draws and sample compressed images

The [graphics service](../../../src/runtime/vulkan/surface.c) resolves
the default attachment owners once per batch. Each packet keeps its own
writes, including stencil, and its own completion state. The service reuses
sampled image lookups in packet order. The [draw owner](../../../src/runtime/vulkan/runtime_draw.c)
reuses a live descriptor when the pipeline, uniform storage, samplers and
sampled images still match. Each draw retains its sampler references and
dynamic offsets. Batch close releases them and clears the lookup. Pooled
draws replace the request on admission and clear only active state on release.

[Texture loading](../../../src/game/rendering/textures/texture_decode.c)
keeps the original block bytes for CPU sampling. [Vulkan](../../../src/game/rendering/textures/images.c)
can use the same bytes for BC1 with alpha, BC2 and BC3. Format, extent,
mip count, linear filtering and transfers must be supported. Every mip
uses whole encoded blocks, even the final 2 × 2 and 1 × 1 levels.
[Upload](../../../src/runtime/vulkan/images.c) expands to RGBA8 with the
existing decoder when direct sampling is unavailable. Replacement art,
movie frames and color readback retain RGBA8. See the
[SSAA comparison](../presentation/Frame%20pacing.md#compressed-textures-and-draw-preparation).

## Storage and loading

The [local save path](../behavior/Save%20and%20playback%20fixes.md#local-save-conversion)
skips icon and metadata jobs. The worker keeps the selected directory
open while checking for duplicates and transferring the payload. It reads
directly into admitted ranges and writes from immutable snapshots. The
[manager](../../../src/game/services/saves/save_manager.c) advances after
actual I/O and validation. Local writes, reads and deletes no longer wait
for the Xbox minimums of 180, 120 and 60 ticks. Deletion refreshes space
once after completion. Confirmations, error dialogs and signed storage
retain their existing behavior.

[Local Replay reads](../../../src/game/services/saves/autoload_state_stream.c)
admit the 48,016-byte state prefix first. Subsequent 64 KiB ranges reduce
a complete 512 KiB load from 31 admissions to nine. The entire local file
must pass integrity checks before restoring the prefix. Signed 512 KiB
reads keep their original 16 KiB ranges and prefix timing.

The [file channel](../../../src/game/services/io/file_channel.c) indexes
each validated BIGF directory once. Member names refer to the owned
directory bytes. Reverse insertion keeps the first matching record in
front. Lookup still compares names with ASCII case folding and respects
exact selectors, worker scope and provider order. Linux verified a miss
after unmount and case handling after remount. A model querying each
of the 8,844 records in its own startup archive once counted 13,271
name comparisons against 2,867,189 in a linear walk. All nine duplicate
entries resolved to their original first match. Wall time also depends
on hashing, the actual request mix and I/O.

| Priority and scope | Current work | Candidate and acceptance conditions |
| --- | --- | --- |
| Large saves | Linux tries a clone, then in-kernel copying. [Space checks](../behavior/Save%20and%20playback%20fixes.md#save-space-and-free-more-blocks) cover a full copy. | Time large Replays across filesystems. Check real quota failures and recovery. |
| Full save list | A transaction opens candidate files to rule out ambiguous names. Conversion rechecks the source against the accepted load. | Compare directory operations with one and 32 occupied slots. Reuse identities only while the directory and generation are known to be unchanged. Retain duplicate and concurrent change checks. |
| Texture streaming | Native block sampling reduces upload bytes on supported devices. | Separate load and streaming time from frame time. Check additional GPUs, including hardware without BC support. |
| Profile menu | Label storage is reusable and each row converts its timestamp once. | Profile page changes and locale switches with both controller presets and 32 occupied slots. |

## Visible remnants and compatibility

- **Storage.** The USA locale tables contain four literal Xbox messages,
  all about saves. [Local English status](../../../src/game/services/saves/autoload_context.c)
  already substitutes checking, saving, loading and deleting text in the
  normal path. Low space already offers [Open save folder](../behavior/Save%20and%20playback%20fixes.md#save-space-and-free-more-blocks).
  Audit the corrupt-save hard disk wording, console imagery, alternate
  language paths and memory-unit error states separately. The mounted
  device is slot zero and local scanning masks off removable slots. Nine
  status entries do not imply nine filesystem probes.
- **Controls.** [Title](../../../src/game/frontend/ui/title_context.c),
  [controller layouts](../../../src/game/frontend/options/controller_options.c),
  [disconnect prompts](../../../src/game/frontend/ui/controller_overlay.c),
  [help](../../../src/game/frontend/menus/help.c), [gallery](../../../src/game/frontend/menus/gallery.c)
  and [Replay](../../../src/game/gameplay/ui/replay_ui.c) use original text
  or artwork identifiers. Resolve host-specific prompts above those keys.
  Compare both presets and the actual bumper bindings. Keep authored
  [layout coordinates](../presentation/Resolution%20and%20widescreen%20layout.md)
  separate from render resolution.
- **Installation.** Keep the USA Xbox ISO requirement and disc signature.
  [Normal startup](../../../src/game/services/startup/title_main.c) uses
  imported tables and local storage. The explicit Linux disc, executable
  and EEPROM route is separate. [Full asset hashing](../../../src/game/media/package.c)
  is conditional on verification during open. Removing the legacy launcher
  will not accelerate an installed race.
- **Audio.** The production [output ring](../../../src/game/audio/device/output_ring.c)
  uses six PCM16 lanes at 48 kHz with a 50 ms ring and 20 ms lead. All
  four desktop sessions reported zero lead overruns. Profile mixing and
  output copies before changing buffering. The [device engine](../../../src/game/audio/device/engine.c)
  also supports Xbox ADPCM. No production caller selecting that voice format
  was found. Establish active voice formats before optimizing that decoder.
- **Movies.** [FFmpeg](../../../src/runtime/movie/mad_ffmpeg.c) decodes MAD.
  [Frame conversion](../../../src/game/audio/movie/frames.c) writes RGBA
  on the CPU from planar YUV420. Only consider vectorizing or moving
  conversion to a shader for a measured movie bottleneck. Match limited
  range, integer rounding, chroma placement, skip behavior and audio sync.
- **Timing and limits.** Keep [game updates](../../../src/game/services/process/game_loop.c),
  physics, movie audio and Replay clocks independent of presentation. Preserve
  [numeric behavior](../presentation/Rendering%20performance%20and%20budgets.md)
  and real fence completion. The [Vulkan budget](../../../src/runtime/vulkan/device.h)
  is 2 GiB even though some older header comments still say 256 MiB. Check
  actual allocation failures before adjusting it.
