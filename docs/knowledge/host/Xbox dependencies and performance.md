# Xbox dependencies and performance

Start with **rider shadows and render target changes** for frame pacing,
**controller requests during presentation** for input latency, and
**local save transactions** for menu delays. The first two have timing
evidence. The storage and loading findings come from code and data review.
None of the proposed changes has a measured speedup.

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
which flushes before checking for identical default attachments. Only an
early batch can overlap other work, and queuing the next draw can close it.

Across the four windows, target switches accounted for 68–69% of draw
batches. Each frame averaged one overlapped batch. With Gamescope's layer
and limit, 468 intervals ending with fewer than 16 secondary mesh draws
averaged two target flushes. The 369 ending with at least 48 averaged
seven. These groups differ in scene complexity. They do not establish
how many flushes were redundant or how much GPU time shadows took.

First count unchanged surface pairs, actual attachment changes, pending
clears and the reason each in-flight batch closes. Attribute wall time
to recording, submission, fence, query and presentation separately in
Gaming Mode. If identical binds split draws, skip only proven redundant
boundaries. If genuine changes dominate, record successive passes together
where dependencies allow. Keep shadow sampling order, depth, clears,
[visibility reads](../../../src/game/rendering/scene/occlusion.c), captures,
texture ownership, error handling and shutdown intact.

### 2. Service input during long presentation waits

The [timer](../../../src/game/input/input_engine.c) holds the Replay lock
while [one request](../../../src/game/input/input_owner.c) gathers all four
ports on the SDL thread. Of 7,200 capture requests, 3,597 took over 1 ms
from queue to return. Every slow request was already queued when an
accepted [presentation](../../../src/runtime/vulkan/present.c) returned.
The main thread claimed it afterward. In all four runs the 95th percentile
from claim to completion was below 0.04 ms.

Check which portion of [frame pacing](../../../src/platform/common/frame_present.c)
holds the owner when the request arrives. Compare absolute clock waits,
image acquisition, queueing and retirement. The timestamps show ordering
and leave end-to-end input latency unknown. If clock sleep is
responsible, allow the SDL owner to service queued captures and resume the
same deadline. Avoid reentering rendering. Preserve focus changes, device
removal, edge order, rumble, sample timestamps, Replay publication and
cancellation. The [existing wakeup](../behavior/Input%20and%20pause%20fixes.md#controller-request-wakeups)
already signals the graphics work queue.

### 3. Avoid recopying immutable geometry

The four windows averaged 590–603 packets and 244–253 terrain patch draws
per frame. [Frame packets](../../../src/game/rendering/frames/frame_packet.c)
copy vertices and indices before the [Vulkan cache](../../../src/runtime/vulkan/runtime_draw.c)
can recognize a hit. It checks matching bytes and resets the whole 4 MiB
cache when full. Across the full sessions including menus, the cache saved
7.4–7.8 GB of writes per session and reset 110–115 times.

Measure packet copy bytes, comparison time and reuploads after reset by
layout. Start with immutable [terrain ranges](../presentation/Terrain%20rendering.md)
and generation checks through fence retirement. Keep snapshots for mutable
animation and effects. A pointer alone cannot establish unchanged content.
The race windows had no capacity or eviction flushes and no logged pipeline
creation. Raising batch or texture limits and adding a disk pipeline cache
have little support for this particular slowdown.

## Storage and loading

| Priority and scope | Current work | Candidate and acceptance conditions |
| --- | --- | --- |
| High for autosave | A changed [career checkpoint](../../../src/game/services/saves/autosave.c) enters [creation](../../../src/game/services/saves/save_creation.c) even for an existing slot. It reloads and replaces the 4 KiB icon. The [device](../../../src/game/services/saves/save_device.c) starts separate image and data workers. Each enumerates the directory and reads candidate metadata to detect duplicates. | Validate the slot once per transaction and reuse a verified directory handle. Skip an intact matching icon. Repair missing or damaged icons and preserve duplicate detection, cancellation, space checks, atomic publication, backups and integrity verification. Compare file operations and completion with 1 and 32 populated slots. |
| High for manual saves | The [manager](../../../src/game/services/saves/save_manager.c) sets 180 write ticks and 120 read ticks. Completion can wait for both the timer and I/O. Delete can refresh capacity on every remaining tick of a 60-tick countdown via [Linux](../../../src/platform/linux/save_storage.c) or [Windows](../../../src/platform/windows/save_storage.c). | Separate local completion from message dwell. Refresh space after changes, on retry and before writing. Measure time from actual I/O completion to restored controls. Retain error and confirmation dialogs. Background career saves bypass these manual timers. |
| Medium for loading | [Startup](../../../src/game/services/startup/startup_archives.c) names 18 BIGF archives with 8,844 directory records on the scanned disc. The [file channel](../../../src/game/services/io/file_channel.c) compares members linearly while holding its lock. The model archive alone has 1,025 records. | Build an ASCII case-insensitive index per mounted provider after validating extents. Preserve exact selector and worker scope, provider order and the first matching record. The reward archive has 395 records but only 386 distinct folded names. Check collisions, misses, unmount with readers and remount. The [outer index](../../../src/game/media/image_fs.c) already uses binary search. |
| Medium for texture memory | [Texture loading](../../../src/game/rendering/textures/texture_decode.c) expands BC1, BC2 and BC3 to RGBA8. Full 4 × 4 blocks grow from 8 or 16 bytes to 64. Swizzled inputs are linearized at load. | Count bytes by format and time streaming first. Consider native compressed sampling only for supported immutable textures after checking alpha, color rounding, edges, mip tails, updates, replacement art and readback. Retain the reference decoder. The ratios apply to pixel payloads only. |
| Medium for Replay loading | [Streaming](../../../src/game/services/saves/autoload_state_stream.c) admits subsequent reads in 16 KiB chunks for the 512 KiB format and 64 KiB for extended files. The worker waits for consumer progress. | Measure time waiting for admission. Batch reads only where the same prefix, validation, cancellation and failure boundaries can be delivered. Keep [timed and original records](../../../src/game/replay/replay_file.c), actor fades and existing saves readable. |
| Lower for menus | [Profile status](../../../src/game/frontend/menus/profile_screen.c) rebuilds six rows on a ready refresh and converts the same timestamp separately for date and time. The [text setter](../../../src/game/frontend/ui/text.c) clears and allocates buffers. | Format each timestamp once. Update changed fields only. Invalidate on page, selection, capacity, locale, layout, timestamp or profile changes and screen recreation. Check both frontend and [in-game pages](../../../src/game/gameplay/ui/profile_screen.c), empty slots, autosave and slot 32. |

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
