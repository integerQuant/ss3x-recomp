# Current handoff

One Main session owns the port; no Second or Third main session is active.
Bounded subagents follow [AGENTS](../AGENTS.md). PR #2 is open from
`work/worldaudio-kind4-and-restore` to `main`. Earlier static-closure batches were
pushed under owner direction; current owner-report batches are local commits.
Read [workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md) and [gameplay status](../knowledge/Gameplay%20status.md).

## Proven boundary

Normal Zoe/Snow Jam compiles cleanly with zero warnings (audits off) and runs
well past 50 race seconds through Phase 3 Runs 07–10 (`T7m` WorldAudio closed,
`id=77` cleared, Pause → Restart verified in Run 07, and Conquer the Mountain
intro movie playback verified in Run 07).

Runs 09 (`1m54s`, `renderer_frame=3363`) and 10 (`2m57s`, `renderer_frame=5784`)
on the latest build (`T7g` + `T7n` + 111/111 `T7o`) verified:
- **World textures & foliage (`T7g`):** terrain/world textures and trees now look
  good (96-field `world->globals.environment` UV fix verified).
- **Player occlusion (`T7g`):** player model no longer disappears close to camera
  (inverted occlusion-plane comparison fix verified).
- **Framerate (`T7n`):** initial in-game framerate rose from `<1 fps` to
  **20–30 fps** at start, but still degrades progressively over time (**10–15 fps**
  later in Run 09; **5–7 fps** in Run 10).
- **New runtime stop (`T7o`):** both Runs 09 and 10 stopped deterministically on
  `WSCRIPT_NATIVE_STOP id=73 error=95` (`ENOTSUP`) in `effects_1` (`bucket=1`,
  `state=4`, clean retirement `cleanup_error=0`), caused by the
  `vm_native_owner`/`vm_native_generation` caller guard inside `id=73`.
- **Frontend UI regression (`T7g`) — FIXED & VERIFIED:** Reverted the
  `native_renderer_initial_raster.c` blend/depth overrides that were running
  after `ssx3_renderer_initialize_camera` and silently overwriting
  `default_state`'s `SRC_ALPHA / ONE_MINUS_SRC_ALPHA` factors to `ONE / ZERO`
  without updating `r->current.raster`. Verified cleanly via virtual-gamepad
  captures through Title Screen, Main Menu, and Select Character (3D Zoe).
- **Phase 3 Run 11b (`2m04s`, `renderer_frame=5172`, clean retirement
  `cleanup_error=0`) — ALL FOUR POST-RUN-10 FIXES VERIFIED:**
  - `T7o` (`id=73` stop): cleared (`vm_native_owner`/`vm_native_generation`
    scoped binding verified).
  - `T7g` (disappearing ground patches & camera follow): ground visibility and
    chase-camera follow verified ("ground and camera seems nice for now, more
    stuff is getting rendered").
  - `T7n` (sustained FPS & no progressive drop): owner confirmed sustained
    **>20 fps** throughout Snow Jam (reaching **60 fps** in lighter areas) with
    no perceived progressive drop.
  - **Run 11b new findings:** stopped on `SCENE_DRAW_FAILURE error=95`
    (`ENOTSUP`, `owner=Sound_frame`, `state=4`) when airborne near active crowd
    triggers, and owner reported PS1-like mid-range geometry shifting ("low
    poly/quality until close").
- **Post-Run-11b batch (`T7h10` + `T7g` + x87 audit) — IMPLEMENTED,
  SOURCE-REVIEWED & COMPILED (AWAITING RUNTIME VERIFICATION):**
  - `T7h10` (`Sound_frame` `ENOTSUP`): replaced the `if (g->state) return ENOTSUP;`
    stub in `ssx3_world_audio_group_update` (`native_world_audio_group.h/.c`)
    with full retail airborne trick-tier classification, staged resumable
    `cue_kind=2` crowd MIDI launch/monitor open, and `state==2` pitch/volume
    scaling (`ssx3_sound_monitor_set_factor`), preserving `abort_play_continue` /
    `quiesce_continue` cleanup; added `SOUND_FRAME_FAILURE` diagnostic logging
    in `native_sound_process.c`.
  - `T7g` (PS1-like mid-range terrain geometry shifting): fixed the right-edge
    index typo in `edge_index()` (`native_renderer_grid_cache.c`), changing
    `17/33/41/57` (interior column-1 vertices that stretched diagonal ribbons
    across 7 of 15 high-detail terrain strip families while leaving right-edge
    cracks) to retail `15/31/39/55`, and wired `ssx3_renderer_grid_set_fade()`
    before `ssx3_renderer_grid_enqueue()` (`native_gameplay_lens_collect.c`) for
    retail terrain sort-priority parity.
  - **x87 FP comparison audit:** audited remaining `ssx3_native_pc24_compare_registers`
    and rendering/view/world `ssx3_native_original_compare_f32` sites against
    USA retail; no additional inverted comparisons were found.
- **Course UI highlight + Metro City `id=88` + Career Freeride batch (`T7g` + `T7o` + `T7f`) —
  IMPLEMENTED, SOURCE-REVIEWED & COMPILED (AWAITING RUNTIME VERIFICATION):**
  - `T7g`/`T7d` (Course/peak selection highlighting all red): retail `UIMesh`
    overrides virtual `set_color` to scale `color[0..3]` by `255.0f` via x87
    PC24 truncation and broadcast into every `mesh->colors[i]`, whereas our
    port wrote `object->color` directly and never updated mesh vertex colors,
    leaving all 17 authored red course-strip meshes solid red. Added
    `set_color` to `struct ssx3_ui_node_ops` and `ssx3_ui_node_set_color`
    (`native_ui_object.h/.c`), implemented `ssx3_ui_mesh_set_color`
    (`native_ui_mesh.h/.c`), and routed `native_frontend_map_ui.c`
    (`ssx3_frontend_map_paths`, `ssx3_frontend_map_goal_style`,
    `ssx3_frontend_map_notice`) plus `native_fe_equipment.c`,
    `native_fe_audio_menus.c`, `native_fe_gallery.c`, and
    `native_fe_rider_uber.c` through `ssx3_ui_node_set_color`.
  - `T7o` (Metro City `WSCRIPT_NATIVE_STOP id=88 error=34` Crowd2D `ERANGE`):
    `ssx3_grid_object_read_quad` (`native_grid_object_quad.c`) indexed
    `secondary_tile` with `model->descriptor.first_vertex` instead of
    `object->draw.variant`. Full-mountain audit across all 49 sections (41,106
    objects) confirmed 97 objects across 7 sections (`ABA1`, `ABC1`, `ASS1`,
    `BRA2`/Metro-City [27 objects], `C`, `DBC2`, `EHP3`) exceed
    `secondary_tile->normal_color_count` with `first_vertex` while zero objects
    exceed bounds with `object->draw.variant`. Updated
    `ssx3_grid_object_read_quad` to select `secondary_tile` with
    `object->draw.variant` when `variant >= 0` (matching `native_patch.c` and
    `native_patch_geometry.c`) and `primary_tile` with `first_vertex`
    otherwise.
  - `T7f` (Conquer the Mountain intro-skip & Freeride State 10 → State 1): a
    frontend capture run that entered Conquer the Mountain verified that
    skipping `ABC1.mad` now clears the prior `EFFECT_UPDATE_FAILURE error=61`
    (`ENODATA`), advancing to `STATE2_SCHEDULER_FAILURE error=95` (`ENOTSUP`)
    with `current=10 pending=1 pending_arg=1 category=4`. Updated
    `ssx3_gameplay_state_enter_one` (`native_gameplay_state_transition.c`) to
    admit `pending_argument == 1` from State 10 (set by
    `ssx3_gameplay_course_state10_enter` for single-player session-0 courses
    14/15/16) and forward `pending_argument` into `state_one_entry_argument`,
    matching retail State 1 entry.
- **Remaining open items:** runtime-verify the compiled batches (`Sound_frame`
  crowd air-tier playback, terrain `edge_index` LOD fix, course/peak UI
  highlighting, Metro City `id=88` Crowd2D, and Conquer the Mountain Freeride
  entry past `ABC1.mad` skip), plus Pause Competition Restart / Quit-Return
  (`E4d2`).

## Integrated source

Branch `work/worldaudio-kind4-and-restore` now includes:
- Complete Original WorldAudio dispatch (T7m): kind1–4, named-bank rejection,
  primary-condition selection, first-condition GridActor audio-phase virtual
  across all actor kinds, and generalized special-77 speech readiness/listener
  dispatch.
- Active CourseInput nested Replay/frame/parent ownership across Pause and
  States 13/14/15 with suspended-scope resume/abort and stage-zero abort/reuse
  (E4d4e/j), plus nonmutating Module preflight admission with live State2/State10
  owner checks before destructive restore (E4d4k).
- Pause competition restart admission from State4, full Original State2 Screen9
  HUD fallback across career/freeride/event modes, full 16-state finish-overlay
  dispatch, non-ranked proximity ranking no-op, challenge UI non-9 message
  no-op, complete GridActor coverage in Player nearby-query/danger/collision
  notify (including non-Human custom notify and hidden-paths actors), and
  WScript player state queries (all cases 0..18, including submode-5 trick
  categories, base/total score, animation event-bit query, and zero-writer
  retail queries 16/17), non-Human actor/command dispatch, and challenge
  no-op requests (6/7/10).
- Static retail closures for E4d3 and T7h6 (`[x]` in checklist): both the
  alternate-Pause mode flag setter and the optional GameModule input-gate
  constructor/deleting destructor have zero callers or references in the USA
  retail executable (and input-gate per-frame hooks are no-ops); defensive
  guards are retained.

- Additional static-closure batches on `work/worldaudio-kind4-and-restore`
  (reviewed and compiled cleanly with zero warnings): complete
  `HIDDEN_PATHS`/`CLASS9`/`DISABLED` GridActor coverage across
  `ssx3_grid_actor_destroy_binding`, `contact`, `surface_velocity`, `is_rail`,
  `impact_skip`, world-object contact collection, fade/debris/class0
  replacement, `ssx3_grid_actor_object_part_transform`, `follower_part`,
  `attach_controller`, `native_sound_object_records.c`,
  `native_wscript_object_activation.c`, and WScript
  `index == 28`/`55`/`controller_accepts`; WScript
  `particle_near` Mission rider proximity and challenge `request == 17`
  (`challenge_handlers[3]`); complete Screen9 (`41freestyle_pre`) Career Heat 2,
  Final Heat, and Multiplayer (`session 0..2`) header/row/pulse coverage
  (`p0run1`, `p1rider`, `p1dashes`, `run_2`/`total`); full event `0..12`
  admission in `return_from_challenge`; all 18 Script embedded DJ speech pulses
  (`0..17` + no-ops, including `pulse == 0` career speech + song choice +
  music schedule); full Script music pulse playlist dispatch (`<20` and `>25`);
  stream-monitor (`mode == 3`) `reset_pending` completion in
  `native_sound_inherited.c`; complete Career startgate speech gating (flag_e
  0x20c3 enqueue + group-0 flush, Heat 2 course/category check, Final
  Heat/Freeride skip, and Replay `chartune.deferred` branch) in
  `native_sound_startgate.c`; ambient `output_mode == 2` peak music admission in
  `native_sound_countdown_music.c`; live-gameplay HUD event-5 music ticker
  notification in `native_sound_process.c`; full `session 0..2` / `event 0..12`
  alignment in `native_gameplay_world_map.c` and
  `ssx3_game_mode_select_handler2`; and full Replay/chase camera algorithm
  selection (`0x0b`, `0x5e..0x61`) in State 5 `reset_view`.
  Static ELF audit also confirmed GameMode handler 3 is unallocated and never
  selected in USA retail.

All commits on `work/worldaudio-kind4-and-restore` compiled cleanly in an
optimized Debug production-title build (audits off). Phase 3 Run 07 (4m09s,
`renderer_frame=5627`) verified:
- `T7m` (WorldAudio) and `id=77` (WScript random) cleared with zero errors.
- Pause → Restart works on Snow Jam (`E4d2` restart milestone), and the first
  module retired cleanly to enter a second module.
- Conquer the Mountain (`T7f`) cleared both roster `EBUSY` and movie-overlay
  `EPERM`, playing the Career intro movie (video OK; retail disc inspection
  confirmed `ABC1.mad` has zero embedded audio chunks and relies on game audio);
  skipping it hit `EFFECT_UPDATE_FAILURE bucket=3 kind=other error=61` (`ENODATA`).
- Newly implemented and compiled cleanly with zero warnings since Run 07
  (awaiting runtime verification on the next owner-approved run):
  - `T7g`: initialized all 96 retail `world->globals.environment` fields in
    `native_renderer_owner.c` (fixing `0/0 = NaN` terrain/patch/primitive UV
    scales behind plain surfaces and leafless trees), fixed inverted occlusion
    culling in `native_grid_occlusion_volume.c` (which was occluding the player
    and camera-side geometry), flushed queued batches before `clear_targets` and
    `set_targets` in `native_graphics_owner.c`, and initialized default raster
    depth/blend state in `native_renderer_initial_raster.c`.
  - `T7n`: 128-draw mixed-texture Vulkan batching (`SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT = 128`)
    coalesced into a **single Vulkan render pass** per batch with shared batch
    framebuffers, single pre-pass image/memory barriers, pipeline-bind
    deduplication, and cached format-property queries in
    `gpu_vulkan_runtime_draw.c`.
  - `T7o`: **111/111 (100%)** retail WScript native function IDs (`0..110`)
    implemented and compiled (added `51`, `56`, `57`, and the final 17 IDs
    `32`, `33`, `34`, `36`, `45`, `46`, `53`, `54`, `68`, `82`, `85`, `86`,
    `91`, `92`, `107`, `109`, `110` with real mission, actor deactivate/finish,
    player transform-reset, and script-course command owners).
  - `T7f`: `native_gameplay_viewport_effect.c` fade-init fix for Career
    intro-movie skip `ENODATA`.
Replay and row47 remain open.

## 4-part performance batch (`T7n` — IMPLEMENTED, SOURCE-REVIEWED & COMPILED, AWAITING RUNTIME VERIFICATION)

Target: locked 60 fps at 640x480 before adding 1080p/4K scaling. All four parts
are implemented, source-reviewed, and compiled cleanly in `ssx3_native_title`
and `ssx3_native_lifecycle_test` (zero new warnings):
1. **Part 1 — Zero-RPC texture bind/release + O(1) batch texture dedup:**
   replaced per-bind/per-release synchronous `SSX3_IMAGE_RETAIN`/`RELEASE` RPCs
   with a 512-slot open-addressed source-thread texture cache (`bind_refs` +
   LRU eviction + explicit eviction before texture/target retirement in
   `native_graphics_owner.h/.c`, `native_texture_table.c`,
   `native_renderer_targets.c`, `native_graphics_display.c`, and
   `native_renderer_process.c`), and replaced the O(N×unique) linear scan in
   `gpu_gl_surface.c` (`SSX3_IMAGE_BATCH_DRAW`) with an O(1) generation-stamped
   pointer hash table.
2. **Part 2 — Full-frame Vulkan batching + cached `VkFramebuffer` + shared
   descriptor pool + O(1) sampler cache:** raised
   `SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT` from `128u` to `2048u`, added canonical
   shared `VkRenderPass` + 32-slot image-ID-keyed `VkFramebuffer` cache
   (`gpu_vulkan_core.h`, `gpu_vulkan_images.h/.c`), replaced 1-set-per-draw
   descriptor pools with one shared per-batch `VkDescriptorPool` reset once per
   batch, hashed the 512-slot sampler cache into `128x4` sets/ways, and moved
   batch image-barrier deduplication off the stack into a heap-owned O(1)
   generation-stamped hash table (`gpu_vulkan_runtime_draw.h/.c`).
3. **Part 3 — Bump-allocated persistently-mapped Vulkan arenas + zero-malloc
   packet/patch geometry:** added persistently-mapped bump-allocated
   `batch_geom_arena` (`VERTEX|INDEX`) and `batch_uniform_arena` (`UNIFORM`)
   (`8 MiB` initial, growing up to `32 MiB` on overflow with safe standalone
   fallback) plus pre-allocated `batch_draw_slots[2048]` in
   `gpu_vulkan_runtime_draw.c`, added a chunked 4 MiB slab packet scratch arena
   in both copies of `native_frame_packet.h/.c` wired into
   `native_graphics_owner.h/.c` (allocating only the active uniform layout and
   resetting in O(slabs) per flush), and added reusable renderer-owned patch
   scratch storage in `native_patch_geometry.h/.c`, `native_patch_draw.c`,
   `native_patch.c`, and `native_renderer_internal.h`.
4. **Part 4 — Optimized `ssx3_vulkan_backend` in CMake:** enabled
   `$<$<CONFIG:Debug>:-O2>` under `SSX3_DEBUG_PROBE_OPTIMIZE` in
   `ports/xbox/cmake/Vulkan.cmake` (matching `NativeTitle.cmake` and
   `NativeAudioHost.cmake`; `ssx3_vulkan_backend` had previously been compiled
   at `-O0`).

## Current responsibility

The owner resumed implementation of all later manual reports and known unfinished
port responsibilities, excluding game launches and visual inspection. The owner
also requested 1280×960 internal rendering and a matching default window at 4:3.
This supersedes the earlier resolution-order gate for this requested change.

The source batch connects complete State 7 result selection and contexts
10/11/15/16/22, real records/reward payloads, records/settings save and the results
map's next-event loading path. UI, Replay, popup and partial-construction retirement
are joined. The Metro City Sewer bank loop-base defect, retained voice cleanup,
trick-boost raster flag order and special reward-row storage are corrected.
Reusable mesh scratch and equivalent shader normalization remove repeated work.
The connected batch passed source-readiness review and the optimized Debug
production-title build with audits off. Existing macro-redefinition warnings remain;
no new runtime or visible acceptance is claimed.

[Gameplay status](../knowledge/Gameplay%20status.md#current-owner-observations-and-source-boundary)
owns current findings. A subsequent reviewed source batch corrects Career challenge
eligibility to use the live mode across course entry, Replay return, requests and
failures; failed prompt registration retains its queued message. This batch passed
the optimized Debug production-title build with audits off and zero warnings.
The exact crossed tip object and missing event-intro cause remain
unproved. Original movie startup pauses music and queues the introduction Script
groups behind the movie; no missing concurrent soundtrack join is established.
Uber state progression and authentic resolved clip markers permit release after
entry; the actual combo/release timing remains unresolved. Square tiling, seams
and ramp gaps have no demonstrated cause after texture, material, mip-bias,
terrain and presentation review. No VSync or scaling cause has been established.

## Next complete responsibilities

1. Preserve both compiled checkpoints and their build evidence in ignored local
   context. The owner's manual launch used the earlier 2× binary and exited zero;
   the subsequent Career eligibility/prompt build waited for that session's lock.
   New Career changes have no runtime acceptance. Main launched no game and viewed
   no images; obtain owner observations before claiming a visible correction.
2. Keep results/return/reentry, failure variants and sustained Metro City open
   until the owner later permits their genuine runtime qualification. Earlier
   receipts establish the old failure, not acceptance of these corrections.
3. Continue the authored tip/event-intro, Uber release and square-artifact/seam/ramp
   investigations without speculative changes. Optional owner clarification is
   pending for Uber combo/release timing and the arrow ramp's course/location.
4. Keep sustained 60 fps and pacing unqualified at both native and requested 2×
   resolution. Full Replay, Competition Restart, Quit/Return and wider porting
   remain in the maintained checklist/backlog.

## Working policy

No game launch or visual inspection under the current owner request. Build only
at the connected readiness checkpoint. Preserve original media, installed title,
actual saves and recovery archives. Commit substantial reviewed milestones locally;
no unrequested upstream push. One Main owner and its bounded subagents retain the
shared source/build responsibilities.
