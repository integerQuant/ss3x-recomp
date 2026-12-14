# Image settings

[Graphics presentation](Graphics%20presentation.md)

## Settings foundation

[Host preferences](../../../src/platform/common/video_preferences.c) keep video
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

[Capabilities](../../../src/platform/common/video_capabilities.c) copy actual
monitor names, bounds, usable areas and desktop/current/enumerated modes on MAIN.
Source receives owned snapshots with generations, never SDL access or borrowed
arrays. Monitor selection uses the full-name hash, bounded prefix and bounds;
indices are hints only. Ambiguous identical monitors are rejected. Snapshots refresh
while the menu or an active confirmation/recovery needs them, and Apply validates
fresh capabilities. Exclusive fullscreen requires an exact enumerated format,
extent and positive refresh tuple. Borderless uses the selected desktop mode;
windowed/borderless refresh is informational and does not change simulation.

[Presentation](../../../src/platform/common/frame_present.c) now separates logical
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
