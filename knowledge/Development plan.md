# Production development plan

These are production restart points. Current work authorization is in the
[handoff](../docs/next-agent-handoff.md). The [work checklist](Work%20checklist.md)
tracks completed/current work; the [backlog](Port%20backlog.md) records foreseen work.
Planning alone does not authorize stopped implementation to resume.

## Pick up work

One Main session owns source, dependencies, integration, verification and publishing.
Use the [handoff](../docs/next-agent-handoff.md) for authorization; no independent
worker or runtime session claims a separate scope. Bounded subagents follow AGENTS.

The owner prioritizes remaining graphics defects, Snow Jam's missing first-ramp
firework and localized frame drops. Uber tricks remain deferred. The 2× 4:3 build
is owner-confirmed playable and trick-boost shading is correct. The latest numeric
optimization passed production compilation and value/flag/trap qualification;
its gameplay FPS benefit remains unmeasured.

The owner explicitly requires continued fixes without new game runs. Source/data
investigation, implementation and compilation continue; game and window fixtures
remain stopped. Preserve authentic assets, saves, clocks,
arithmetic and synchronization. Use saved evidence before any new qualification.

## PC video settings and widescreen

The owner authorizes implementation of widescreen and a seamlessly integrated native PC
settings menu, starting with video. Add a new **Settings → Video** entry to the
main menu using the native UI engine, fonts, textures, focus and transitions.
Every exposed setting must apply during the running process; changing settings
must not require a title restart, event restart or save reload. A short graphics
reconfiguration pause is permitted. The [host foundation](Graphics%20presentation.md#settings-foundation)
is now in implementation; the scope below remains the target, not feature or
runtime acceptance. The owner has authorized 1080p visual qualification and repair
of the startup stall found by that check.

The owner subsequently requests rendering above 60 fps with fixed 90 Hz physics.
[Timing research](Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
defines that separate implementation responsibility, its original 60 Hz reference,
legacy/media clocks and Replay implications. The menu label is **Settings**.

### Concrete missing foundations

- Startup still defaults to 1280×960 rendering and 640×480 logical coordinates.
  Live internal extents now have recoverable bundle replacement, physical
  viewport/scissor/loading/capture mapping and checked source/queue budgets. This
  connected extension is independently reviewed and production-title compiled.
  Explicit 4:3/16:10/16:9 projection, adaptive HUD/menu groups and original-aspect
  movie bars are independently reviewed and production-title compiled. The finite
  1080p route includes the rebuilt native Video page and repaired menu composition;
  Auto/ultrawide and broader runtime layout qualification remain open.
- [Presenter resizing](../ports/xbox/native/game/host_frame_present.c) retires the
  old presenter before opening its replacement. Windowed previous-size recovery
  and on-demand display enumeration are now integrated in the host foundation.
  The Settings model now includes monitor/window-mode/fullscreen/refresh changes,
  actual drawable observation and supported fallback. This extension is independently reviewed and production-title compiled;
  runtime qualification remains open. Live FIFO/immediate/mailbox/relaxed choices are now source-integrated and independently
  reviewed and production-title compiled; runtime qualification remains open.
- Vulkan attachments, render passes and pipelines still use one sample.
  Capability-backed anisotropy, additive mip bias and composed brightness are
  source-integrated with native Image Quality controls; review/build/qualification
  scope is maintained in [presentation](Graphics%20presentation.md#image-quality).
  Anti-aliasing still requires its complete backend dependencies.
- [Main menu](../ports/xbox/native/game/native_fe_main_menu.c) has five authored
  entries; the new sixth Settings row now uses an owned native group child. Host
  configuration and a controller Video context are integrated; keyboard/mouse,
  translated strings and the broader settings graph remain open.
- Further retail parity work remains open. The bounded actor-update audit found
  its enabled particle-action path already implemented; its stale header comment
  does not justify another porting task. Existing HUD/capture/physics uncertainties
  are retained, without claiming the port is complete.

### Intended user flow

Open Settings from a new sixth main-menu item, preserving all five original
items and their commands. Video contains Display, Image Quality and World Detail
sections, with clear values, defaults, Apply and Back. Reuse original menu sounds,
fonts, background/selection resources and transitions through real owned native
nodes. New strings belong to a port language catalog with an explicit fallback;
original archives remain read-only. Do not replace an existing menu entry.

Controller, keyboard navigation and mouse hover/click/scroll share the existing
MAIN event/input owner. Add typed menu input, focus, repeat and coordinate mapping;
do not introduce a competing SDL event consumer. Screen/window coordinates must
map correctly through drawable scale, viewport bars, aspect and UI scale. Keep the
same settings context/model reusable for a later Pause-menu entry, with its own
actual gameplay pause and retirement contracts; the main-menu entry comes first.

### Settings scope

| Setting | Planned choices and limits | Runtime implementation |
| --- | --- | --- |
| Display | Enumerated connected monitors | Revalidate selection and modes after display changes; persist a hint, never assume an index remains valid |
| Window mode | Windowed, borderless desktop, fullscreen display mode when supported | MAIN-owned window/style/display transaction; preserve the current window and real event/input ownership |
| Output resolution | Supported display modes; validated windowed sizes including 1080p/1440p/4K where backing permits | Swapchain/window extent transaction with actual drawable observation and rollback |
| Refresh rate | Only actual enumerated mode combinations | Select display refresh in fullscreen mode; windowed/borderless show desktop refresh. This does not change simulation rate |
| Render frame cap | 60/90/120/144 and other supported targets, plus uncapped rendering after decoupling | Independent display pacing and visual snapshots; physics remains fixed at 90 Hz once implemented |
| VSync | On; Off/low-latency choices only when supported and implemented | Query surface modes and recreate presentation through the same transaction; FIFO remains the supported fallback |
| Render resolution | Independent render scale, provisionally 50–200%, bounded by GPU capabilities and actual memory requirements | Rebuild source color/depth/resolve/capture targets and all viewport/scissor/version consumers; output size remains independent |
| Aspect ratio | Auto, 4:3, 16:10, 16:9; wider ratios after their layout qualification | Real scene projection/frustum and separate UI/movie layout; fit bars when an explicit aspect differs from output |
| Anti-aliasing | Off, FXAA, SMAA 1x, SSAA 2× per axis and capability-admitted MSAA 2×/4× | FXAA/SMAA baseline compiled. MSAA attachment/renderpass/pipeline/resolve/capture and live ownership are source-reviewed and production-title compiled with scoped CPU configuration/accounting evidence; startup/GPU/lifecycle qualification remains open in PC8/PC9 |
| Texture filtering | Original, then capability-checked anisotropic levels through 16× | Enable supported optional device features at startup, even when the setting begins Off; key and retire real sampler objects correctly |
| Texture mip bias | Original plus bounded override after sampler integration | Keep distinct from geometry LOD; preserve authored stage bias and clamp only the explicit PC override to device limits |
| Terrain/object LOD | Original baseline plus reviewed quality presets | Adjust visual selection/fade policy while preserving all neighbor edge masks, geometry ownership and collision meshes |
| Render distance | Original baseline plus bounded visual presets | Coordinate far plane, culling, fog and genuinely streamed backing; never expose distances beyond loaded-resource/streaming support |
| Brightness/gamma | Calibration using the existing gamma path | Owned live gamma update and rollback, preserving game color defaults and screenshot/capture policy |
| FOV and HUD | Optional view adjustment, HUD scale and safe-area controls | Presentation policy around actual camera output and explicit HUD anchors; preserve gameplay camera/physics inputs |

Reflection/shadow draw quality, presentation filtering and a small performance
indicator are later candidates after their real render-only consumers are reviewed.
Keep particle/effect updates, random draws, AI and scoring intact. Keep display
controls independent of the planned 90 Hz physics and original legacy/media clocks.
Do not expose placeholder controls, uncapped simulation, a GPU selector needing
device restart, arbitrary memory-limit sliders or unimplemented
quality levels. The existing 2× 4:3 configuration remains the migration baseline.

### Live apply and recovery contract

Create one typed PC configuration owner with edited, requested, applied and last
confirmed values. Capability checks produce supported choices; settings changes
are staged, never written into Xbox profile/signing data. Versioned per-user host
configuration is written atomically only after successful confirmation. Invalid or
unavailable saved modes recover to a supported visible default. Preserve original
media, installed title and actual saves.

The UI enqueues a request to MAIN. An owned continuation validates the complete
combination, prepares recoverable resources, releases real input/frame loans,
settles existing render/present/capture work, performs the host change, rebuilds
required presentation/targets/pipelines and publishes one coherent generation.
Only completed native work updates the applied configuration. Keep the old
configuration and enough backing to recreate it; rollback must restore actual
window/display, targets, UI transform and focus. Cancel, allocation/SDK failure,
minimize, unplug, shutdown and partial cleanup all retain their actual owners.
Do not force GPU completion or clear leases to make a request succeed.

After a mode-affecting change has produced real visible presentation, show
**Keep changes?** with a 15-second host-monotonic timeout. Keep commits
the confirmed configuration; Revert, Back or timeout restores the last confirmed
mode. The host timeout must continue while game rendering is stalled/minimized and
must not reuse the game tick. A pending change can be cancelled through its real
cleanup path. Apply again only after the first transaction or rollback retires.
Recoverable operation failures return to the settings UI with the previous mode;
terminal device/window loss retains the existing honest terminal outcome.

Vulkan can retire an old swapchain even when replacement creation fails, so
rollback may require recreation rather than reusing an old acquire stream. Follow
[Vulkan swapchain lifetime](https://docs.vulkan.org/refpages/latest/refpages/source/VkSwapchainCreateInfoKHR.html).
SDL distinguishes desktop fullscreen from a display-mode switch; apply refresh
and resolution using [display modes](https://wiki.libsdl.org/SDL2/SDL_SetWindowDisplayMode)
and [fullscreen state](https://wiki.libsdl.org/SDL2/SDL_SetWindowFullscreen).

### Widescreen and quality contracts

Preserve the original 4:3 projection exactly when the baseline is selected. For
wider views, derive the extra horizontal view from the actual original projection
so vertical framing remains stable; do not assume the stored FOV is vertical or
bypass its border corrections. Update 3D projection, frustum, occlusion, projected
lens/effect positions and each split-screen viewport together. Preserve authored
fixed-size offscreen resources; only genuinely screen-sized targets follow the new
configuration.

Adapt menus to the selected wide canvas through coherent group placement and full
background coverage. Keep prerecorded movies in their authored aspect with black
bars. Anchor gameplay HUD elements to their intended edge or center, retaining
readable text and icon proportions. Recalculate pause/transition/screenshot captures
and retained frame versions; invalidate stale size-dependent resources through their real retirement.
Saved Replay, highlights, start/finish scenes and two-player views require explicit
coverage rather than inheriting a single-player camera assumption.

LOD and distance controls must affect rendering policy rather than physical world
state. Increasing distance needs complete resource streaming/priority/residency,
not just a farther projection plane; the current world uses a finite streaming
radius. Preserve original collision/query and actor activation policy. Support
larger visual distances only after actual rendering backing can remain resident
through its readers. Measure cost before setting maximum presets.

AA options are separate implementations. MSAA must cover color/depth/stencil,
pipeline cache keys, resolve/load/store semantics, alpha-tested geometry, captures
and queued-resource retirement. Postprocess AA belongs after scene rendering and
before sharp HUD/text when that boundary is implemented without changing required
draw order. Optional anisotropy must be enabled on the device up front if supported
so later menu changes rebuild samplers without restarting. Query actual format,
sample-count and allocation limits; see [Vulkan device features](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceFeatures.html)
and [render-pass contracts](https://docs.vulkan.org/spec/latest/chapters/renderpass.html).

### Implementation order and acceptance

1. **Capabilities and settings ownership:** typed PC configuration, monitor/mode/
   surface/GPU limits, migration/defaults, stable resource budgets and atomic file
   persistence. No title save changes.
2. **Live graphics transaction:** extend same-window resizing with fullscreen/
   refresh/present-mode changes, input/frame retirement, reliable rollback and
   host-timed Keep/Revert. This is the first implementation milestone.
3. **Arbitrary render targets:** separate logical scene/UI, render and drawable
   extents; replace integral-scale/fixed-size assumptions across targets, loading,
   captures, frame versions, uploads/readbacks, shaders and checked allocations.
4. **Widescreen:** coordinated cameras/culling and explicit HUD/menu/movie/split
   layout. Keep the 4:3 route as the reference and verify 16:10/16:9 before ultrawide.
5. **Native UI and input:** owned sixth menu row, PC context/resources/locales,
   selectors, keyboard/controller/mouse, Apply/Back/defaults/confirmation and reuse.
   Ship the integrated context only when its exposed backend choices work live.
6. **Image quality:** live gamma/filtering/anisotropy/mip bias, then complete AA
   variants and capability-gated choices with actual pipeline/target retirement.
7. **World detail:** reviewed LOD/fade presets and streaming-aware render distance;
   expose extended ranges only with real residency and performance evidence.
8. **Combined qualification:** after component readiness, one planned substantial
   package covering settings from main menu, Back/reopen, repeated apply/revert,
   mode/allocation failure, timeout, minimize/restore, monitor change, normal close,
   gameplay/Pause/Replay/movie/capture and per-view aspect/quality behavior. Check
   first/last frame generations, target ownership, stable memory and legacy/media
   timing, with the separately planned physics-rate change
   qualified against its 60 Hz reference. Further verification follows complete source
   readiness and the owner's applicable runtime authorization.

The maintained PC checklist separates the integrated host foundation from pending
broader input/settings, widescreen, quality and timing work. The checklist records scoped
1080p controller, render-change/timeout and shared menu-composition evidence; this
does not accept the remaining mode/recovery/quality/timing responsibilities.

## Continued native gap audit

The shared world-object tint/clone-ancestry and inherited Autoload draw batch is
implemented, source-reviewed and production-title compiled; runtime acceptance
remains open under the checklist. The bounded follow-up actor audit found enabled
menu particle-action updates already connected. Investigate further retail gaps
against original callers; stale comments or unknown data alone are not missing-
feature evidence. Preserve the existing Script/HUD checkpoint, open parity work
and no-run boundary while planning the requested PC presentation responsibility.

## Active Script and HUD package

The owner requests implementation of Script event scheduling, active transition
completion, secondary world curves and remaining HUD message producers, plus the
radio background sizing regression. Music-synchronized Script timing must use real
playback; the previously assumed player-dependent metadata branch is music-based.
Review and implement complete callers, partial failure, cancellation and reuse
before one combined production-title build. No game/window/test executable runs.
Secondary curve admission requires authentic nonzero backing; a guard alone does
not establish a reachable missing retail feature. Preserve the wider work below.

## Current work sequence

| Order | Complete responsibility | Required outcome |
| --- | --- | --- |
| 1 | Ground seams and ramp joins (`T7g1`, `T7g`) | Identify the affected adjacent patches/objects; compare shared positions, all terrain detail-edge families, transforms, vertex snapping and raster coverage against the Original. Correct a demonstrated mismatch while preserving arithmetic and authored data. Gray ground-edge pixels and white arrow-ramp gaps remain separate observations. |
| 2 | Snow Jam first-ramp firework (`T7g4`) | Identify the original placement and activation/timing producer. Trace course Script/WScript or actor initialization through emitter creation, enabled/lifetime state, update, visibility, texture/raster selection and Vulkan drawing. Implement missing joins with restart, streaming retirement and reuse; do not fabricate a replacement effect. |
| 3 | Stable window resizing and exact image comparison (`T7g5`, `T7g3`) | Retain the visible window across swapchain resizing, preserve real in-flight ownership, failures and shutdown, and expose the genuine internal frame for comparison with presented output. Keep 1280×960 at 4:3 and establish actual 1:1 sampling. Attribute the whole-screen tiling independently of terrain cracks and original HUD texture blocks. |
| 4 | Frame cost and memory use (`T7n`, `T7n1`, `T7n2`) | Measure CPU frame stages/waits, GPU frame duration, resident/peak RAM, per-process VRAM, Vulkan live/peak allocations and arena fallback together. Remove the profiled full-tree counting/allocation cost from nearby queries while preserving selected order, FP effects, bounds, reader ownership and errors. Review mesh normalization afterward. Change allocation/cache budgets only with pressure evidence; 2 GB RAM is a provisional target. |
| 5 | Current gameplay failure (`T7k2`, `T7k1`) | Identify the actual unsupported child of Player second physics phase and implement its complete producer/consumer contract. Preserve operation/cleanup outcomes, cancellation and restart/reentry; keep the older NPC input failure distinct. |
| 6 | Finish, Replay and return (`E3a`, `E4d2`) | Close remaining native Replay dependencies and review compiled results, rewards/records, save, stop/playback, Restart, Quit/Return and reentry through real callers. Preserve historical component evidence; compiled integration alone does not accept the event loop. |
| 7 | Career interactions and outstanding audio (`T7f5`, `T7m1`) | Resolve the exact question-mark/event-intro producers and live mode admission. Follow actual movie/music/speech behavior rather than inventing a soundtrack. Retain the Metro City voice correction and qualify sustained playback, failed-launch retirement and reuse when runtime qualification is authorized. |

All seven areas now have a source/original-data review; the [checklist](Work%20checklist.md)
records implemented changes and unresolved evidence separately. Continue with
ground seams and the firework's authored producer after qualifying the current
connected source batch. A dependency found
in another row takes priority until its full native contract is complete. Review
each connected component before the minimal build/check package; keep runtime-only
acceptance pending until an authorized run. Uber combo/release/landing work
(`T7h12`) remains on the backlog until the owner resumes it. Broader course, actor,
multiplayer, streaming and lifecycle coverage remains in the
[port backlog](Port%20backlog.md).

For each responsibility: implement → identify missing dependency → implement that
dependency natively → return. Establish its full original contract, not only the
variants needed by a selected test. No preemptive tests or per-helper builds.

Checkpoint order is a starting map. Implement a required native dependency fully
even when it belongs to a later checkpoint; never substitute a fixture to stay
inside a checkpoint boundary.

## Checkpoint 1 — Replay is a complete native dependency

Implement required recording, actor/controller variants, restoration/recovery,
retained statistics, reset, timeline and lifecycle behavior through production
callers. Trace any remaining file/capture dependencies into their actual owners.

Use [Replay](Replay.md#current-checkpoint) and its contract for remaining variants
and Original-data producers. The checklist tracks the active Module-binding
dependency; completing it does not establish whole Replay acceptance.

Ready to verify only after the service contract, all required variants, original
call order, errors, cancellation and reuse are implemented and reviewed together.
Then run one planned integrated verification package through real callers. Do not
use an empty statistics set, prepared actors or forced state to evade those paths.

## Checkpoint 2 — Normal event entry and rider runtime

Connect frontend configuration, character confirmation, World load, authored event
entry, complete PlayerManager phases, real input, animation, motion, contacts,
camera, Script, Sound and effects. Build missing native dependencies in full.

Ready to verify when normal entry reaches sustained gameplay and all required
phase/ownership contracts are implemented. Verify the real user path and shutdown/
reentry together. Explicitly report whether the old character-selection frontier
has moved; a fixture transfer cannot answer that question.

## Checkpoint 3 — Complete event loop and presentation

Connect required HUD/messages, genuine trick completion and banked score, event
completion, results, Pause/Lodge/transport, progression, save/load and return.
Private result-screen candidates require their real mode and State7 callers.

Ready to verify when those native contracts and dependent services are complete.
Exercise the complete user loop and failure/cancel/reentry paths with authentic
state. Physical-device evidence remains distinct from software-input evidence.

## Checkpoint 4 — Whole-port qualification

Cover remaining courses, modes, actor families and frontend flows. Retire only
compatibility whose full native backing and consumers exist. Qualify native ABI,
pointers/ownership, FP, typed services and original presentation/audio/movie timing.
Measure sustained behavior and performance. No fixture count establishes completion.

## Checkpoint record

For each substantial component record: responsibility, production entry, native
dependencies, implementation/review status, planned verification and exact limits.
Keep technical detail in its system note, current responsibility in the handoff and
work status in the checklist. Commit coherent source and knowledge changes locally.
A preservation commit does not mark a checkpoint ready.
