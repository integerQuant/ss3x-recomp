# Work checklist

One Main session owns the port. [Handoff](../docs/next-agent-handoff.md) records
current authorization and the next responsibility. [Development plan](Development%20plan.md)
defines checkpoints; [backlog](Port%20backlog.md) holds wider work.

## Reading and updating

`[x]` closes only the named deliverable. Unchecked statuses are **Active**, **Next**,
**Partial**, **Blocked**, **Open** or **Deferred**. Preserve IDs and acceptance limits.
Every responsibility includes initialization, real producers/consumers, required
variants, ownership, failure, cancellation, shutdown and reuse. Implement complete
native dependencies before review and minimal verification. Source review or a
successful build never establishes runtime acceptance or closes a parent service.
Keep detailed behavior and evidence limits in the linked system notes.

## Baseline and integration

- [x] B1 — Canonical runtime, harness and tooling preserved in Git.
- [x] B2 — Machine context, private paths and history separated from tracked source.
- [x] B3 — Knowledge vault and production-first workflow established.
- [x] B4 — Public remote and source checkpoint published.
- [x] I1 — Stopped-owner source collected; baselines and recovery copies preserved.
- [x] I2 — Collected source integrated, shared headers and missing child bodies composed; both executables build.
- [ ] I3 — **Partial:** integrated title reaches frontend and passes normal frontend close; full Replay UI/file lifecycle remains unqualified.
- [x] I4 — Substantial source/documentation checkpoint records build results, observed failures and remaining work.
- [x] I5 — Validation wrapper selects and hashes the actual target; build-only mode refuses preparation/execution. Runtime acceptance excluded.

[Component history](Component%20history.md) preserves earlier accepted scopes.
The unchanged original checklist and receipts remain indexed in ignored local context.

## 1. Complete native Replay

Details: [Replay](Replay.md), [contract](Replay%20contract.md), [actor coverage](Replay%20actors.md).

- [ ] R1 — **Active:** complete native Replay and its real caller map; Original-data and whole-service qualification remain open.
- [ ] R2 — **Partial:** recording/input history, capture and required Player/actor/controller codecs.
- [ ] R3 — **Partial:** statistics/checkpoints, reset and active-frame coordination; integrated execution-scope changes remain unqualified.
- [ ] R4 — **Partial:** restore/recovery and connected File/Movie/Save, World/Avalanche, Sound/Script/Player and UI/Module retirement; full Replay and gameplay close remain open.
- [ ] R5 — **Partial:** timeline/highlights, controls/music, cameras, save/playback UI, native file loading, Original conversion, module snapshots, actor/Roller/Rails backing and cache lifetimes. Whole-service runtime acceptance remains open.
- [ ] R6 — **Partial:** two recorded 92-actor lifetimes retain scoped restore evidence; full UI/file, signed save/load, gameplay and host-close variants remain unqualified.

## 2. Normal title entry and rider runtime

Details: [gameplay status](Gameplay%20status.md), [runtime](Runtime%20and%20startup.md),
[riders/world](Riders%20and%20world.md). Main owns the [runtime frontier](../docs/runtime-frontier-handoff.md).

- [ ] T1 — **Partial:** real profile/rider/device selection, confirmation and career entry. The unbacked circuit branch is separate from normal title entry; see [frontend selection](Frontend%20selection.md).
- [ ] T2 — **Partial:** Single Event loading/activation reaches pre-event; career loading `EBUSY`, return/reentry and broader variants remain open.
- [ ] T3 — **Partial:** Player/Manager, Focus/Danger, simulation/WScript and cancellation; GridActor hidden-paths/class9/disabled binding, query/danger/collision/replacement and WScript player/mission/actor/challenge-request-17 handlers implemented and statically reviewed (unbuilt/unverified). Owner confirms brief responsive gameplay and NPC models, not complete fidelity/stability.
- [ ] T4 — **Partial:** authored pre-event/countdown entry and natural progression through complete frame scheduling.
- [ ] T5 — **Partial:** sustained real-input riding, animation, physics, contacts (including class9/hidden-paths/disabled world-object contact and non-ranked proximity no-op, statically reviewed/unbuilt), cameras, Script, Sound and effects.
- [ ] T6 — **Partial:** moving-rider streaming/transitions and complete module abort, return, shutdown and reentry.
- [ ] T6a — **Partial:** [UI lifetime](UI%20lifetime.md) and [Replay UI](Replay%20UI.md) allocation, HUD selection (full Original State2 Screen9 fallback, complete Screen9 Career Heat 1/2/Final Heat and Multiplayer header/row/pulse coverage, 16-state finish overlay, challenge UI non-9 no-op) and cancellation; statically reviewed, unbuilt/unverified.
- [ ] T7 — **Active:** normal title → event → sustained riding → return qualification; old character-selection crash is cleared within T7a's scope.
- [x] T7a — Actual title → Single Event → Zoe setup → Peak/Mode/Event menus through genuine software input.
- [ ] T7b — **Partial:** My Rules, event loading and brief riding pass; sustained play, correct geometry and return remain open.
- [x] T7c — Frontend window close completes Sound/Outer/file/graphics retirement and exits successfully; gameplay shutdown excluded.
- [x] T7d — Peak/Mode/Event panels render separately through actual forward/Back/reopen navigation.
- [x] T7e — Normal Zoe/Snow Jam reaches rendered pre-event and brief responsive gameplay; sustained riding/rendering correctness excluded.

### Rider loading and geometry

Details: [rider loading](Rider%20loading.md), [terrain rendering](Terrain%20rendering.md).

- [ ] T7f — **Partial:** Phase 3 Run 07 verified Conquer the Mountain clears both the prior roster `EBUSY` and movie-overlay `EPERM`, loading and playing the Career intro movie (video OK; retail disc inspection confirmed `ABC1.mad` is video-only with zero embedded audio chunks, so any intro audio comes from game music/speech rather than movie audio). A subsequent frontend capture run that entered Conquer the Mountain verified that skipping `ABC1.mad` now clears the prior `EFFECT_UPDATE_FAILURE bucket=3 kind=other error=61` (`ENODATA`), advancing to `STATE2_SCHEDULER_FAILURE error=95` (`ENOTSUP`) on the State 10 → State 1 transition (`pending=1, pending_arg=1`, `category=4`). The State 10 → State 1 `pending_argument` admission and forwarding fix in `ssx3_gameplay_state_enter_one` (`native_gameplay_state_transition.c`) is now **implemented, source-reviewed, and compiled (awaiting runtime verification)**; Career post-skip gameplay remains open for runtime verification.
- [ ] T7f1 — **Partial:** incremental assets preserve file/attachment/decode failures and typed close waits using the module's actual loading context.
- [ ] T7f2 — **Partial:** special reset uses published Human readiness; populated cancellation joins every Human scope before releasing slots.
- [ ] T7f3 — **Partial:** populated loading receives actual Player-reset pending; service refusals remain terminal and autoload owners stay separate.
- [ ] T7f4 — **Active:** teardown consumes completed failures, includes Mission scopes and continues after synchronous record errors. Reviewed/compiled repairs complete captured error retirement; career/variant/reentry qualification remains open.
- [ ] T7g — **Partial:** Phase 3 Runs 09–11b verified world textures/foliage (`native_renderer_owner.c`), player occlusion (`native_grid_occlusion_volume.c`), frontend UI alpha-blending (`native_renderer_initial_raster.c`), ground/world-object occlusion (`sphere_blocked()` in `native_gameplay_lens_collect.c`), and chase-camera follow (`ssx3_game_view_adjust_transition` in `native_game_view_adjust.c`; retail audit also confirmed SSX3 has no gameplay right-analog camera orbit/look-behind). Run 11b exposed PS1-like mid-range terrain geometry shifting ("low quality until close"), and the owner also reported course-selection peak/track highlighting showing all mountain strips red instead of only the selected strip/group red and unselected strips orange/gold. Root-cause fixes for both are now **implemented, source-reviewed, and compiled (awaiting runtime verification)**: (1) fixed the right-edge vertex index typo in `edge_index()` (`native_renderer_grid_cache.c`, mapping column-7 right-edge vertices `15/31/39/55` instead of interior column-1 vertices `17/33/41/57` on 7 of 15 high-detail terrain strip families) and wired `ssx3_renderer_grid_set_fade()` before `ssx3_renderer_grid_enqueue()` (`native_gameplay_lens_collect.c`); (2) implemented retail virtual `set_color` on `struct ssx3_ui_node_ops` (`ssx3_ui_node_set_color` in `native_ui_object.h/.c`) and the `UIMesh` override (`ssx3_ui_mesh_set_color` in `native_ui_mesh.h/.c`, scaling `color[0..3]` by `255.0f` via x87 PC24 truncation and broadcasting into all `mesh->colors[i]`), routing `native_frontend_map_ui.c` (`ssx3_frontend_map_paths`, `ssx3_frontend_map_goal_style`, `ssx3_frontend_map_notice`) and other frontend color writers (`native_fe_equipment.c`, `native_fe_audio_menus.c`, `native_fe_gallery.c`, `native_fe_rider_uber.c`) through `ssx3_ui_node_set_color`. A codebase-wide x87 FP comparison audit across rendering, culling, camera, physics, avalanche, and sound found no additional inverted comparisons. Runtime verification remains open.
- [ ] T7g1 — **Partial:** terrain submission/readers, retirement/re-request and normal-table detach; lifecycle and visible geometry remain unqualified.

### Gameplay frames and presentation

Details: [gameplay frames](Gameplay%20frames.md), [CourseInput](Course%20input.md),
[speech](Gameplay%20speech.md), [presentation](Graphics%20presentation.md).

- [ ] T7h — **Partial:** connected frame repairs compile; captured wake and MAIN input stops did not recur. Full Player/Script/Sound/Replay/draw fidelity remains open.
- [ ] T7h1 — **Partial:** Original Replay/optional-input gating of Script, simulation and ordinary cameras; full qualification open.
- [x] T7h2 — Production update/draw and nested-Player failure reporting, admission diagnostics and first-error retention implemented/reviewed/compiled. Runtime resolution remains T7h4/T7k.
- [ ] T7h3 — **Partial:** Mission Scene scale, original update selection, Focus and physics effects; full entry depends on T7h8.
- [ ] T7h4 — **Partial:** real Snow Jam reaches continued riding/Pause after repairs; later NPC input and full frame/return acceptance remain open.
- [ ] T7h5 — **Partial:** Script phase-end resumes its real Sound child, preserves first failure and cancels before releasing loans.
- [x] T7h6 — Optional input-gate ready/consume and lifetime statically closed for retail: its constructor and deleting destructor have zero callers or references in the USA retail executable, its per-frame hooks are no-ops, and the GameModule slot remains null; defensive guard retained.
- [ ] T7h7 — **Partial:** empty rosters preserve Focus/Danger/tick order; reset/frame services use the real module context without requiring Human0.
- [ ] T7h8 — **Partial:** native CourseInput decoding/frame execution, independent snapshot, Mission replacement, camera loans and WScript/UI callers; alternate producers and full qualification remain open.
- [ ] T7h9 — **Partial:** Player reset admits only its exact executing Manager/Script operation; foreign/reentrant work remains refused.
- [ ] T7h10 — **Partial:** complete conditional entry, timed announcements, deferred cues, interrupted Speech update/cancel, all 18 Script DJ speech pulses (0–17 and no-ops), full Script music pulse playlist dispatch, stream-monitor pending reset, complete Career/Replay startgate speech and music gating, ambient peak music admission, live-gameplay HUD event-5 music notification, and the crowd air-tier MIDI update in `ssx3_world_audio_group_update` (`native_world_audio_group.h/.c`, clearing Run 11b's `Sound_frame` `ENOTSUP` when airborne near active crowd triggers, plus `SOUND_FRAME_FAILURE` diagnostics in `native_sound_process.c`) are implemented, source-reviewed, and compiled; runtime qualification open.
- [x] T7h10a — Empty deferred Speech declines before requiring gameplay; actual movie/frontend/event/racing regression passes. Full Speech excluded.
- [x] T7h11 — Wake uses the World zero offset with real noise/color; normal title passes the captured `EINVAL`. Full effects/frame fidelity excluded.
- [ ] T7i — **Partial:** presentation snapshot/retirement repairs reach title entry; complete lifecycle remains open.
- [x] T7i1 — Preserve and report MAIN input cause before generic Source `STATE`; reviewed/compiled diagnostics do not establish gameplay stability.
- [ ] T7i2 — **Active:** complete presentation retry/candidate, captured-frame/display replay and native disposal through real callers.
- [ ] T7i3 — **Partial:** real snapshot/image loan survives its fence timeout; readiness, abort and failed-frame reuse still need variant qualification.

### Input, shutdown and observed riding

Details: [controller input](Controller%20input.md), [gameplay status](Gameplay%20status.md).

- [ ] T7j — **Partial:** capability/output and typed device lifetime; continued motorless racing passes, physical/failure variants remain open.
- [ ] T7j1 — **Partial:** absent rumble motors decline without an invented uncertain effect; real backend failures remain retained. Physical output/failure qualification open.
- [ ] T7j2 — **Partial:** poll/output retirement, failed-open cleanup, reconnect mapping and feedback reservations; disconnect/reconnect and cleanup-failure qualification open.
- [ ] T7k — **Active:** attribute the later Player-input `ENOTSUP`: input-pass1 and diagnostic frame0 do not identify its child. Original table dispatch/no-marker repairs compile; real producers and failure/cancel/reuse remain required.
- [ ] T7k1 — **Active:** independent operation/cleanup outcomes through module, workers, process, input and title retirement. Repairs compile; failure/cancel/reuse open. Recorded World `EAGAIN` completed on retry, not by a proved World fix.
- [x] T7l — Genuine software input reaches Zoe/Snow Jam timer40/course21% and Pause. This finite checkpoint excludes the later NPC stop, geometry, full event and return.
- [x] T7m — Complete Original WorldAudio kind1–4, named-bank rejection, primary-condition selection, first-condition GridActor audio-phase virtual and generalized special-speech dispatch implemented, reviewed, compiled (0 warnings) and runtime-verified past 50 race seconds on Snow Jam with zero WorldAudio errors and clean audio for the frame rate. See [gameplay status](Gameplay%20status.md).
- [ ] T7n — **Partial:** single-renderpass 128-draw mixed-texture Vulkan batching (`gpu_vulkan_runtime_draw.c`) plus the five Run-11b performance and loading fixes were **verified in Phase 3 Run 11b**: owner confirmed sustained **>20 fps** throughout Snow Jam (reaching **60 fps** in lighter areas) with **no progressive framerate drop** (`renderer_frame=5172` over `2m04s`). The follow-up 4-part performance batch targeting locked 60 fps at 640x480 (before higher-resolution scaling) is now **implemented, source-reviewed, and compiled cleanly (awaiting runtime verification)**: (1) zero-RPC O(1) 512-slot source-thread texture bind cache with LRU eviction and explicit eviction on texture/target release (`native_graphics_owner.h/.c`, `native_texture_table.c`, `native_renderer_targets.c`, `native_graphics_display.c`, `native_renderer_process.c`) plus O(1) generation-stamped batch texture deduplication (`gpu_gl_surface.c`); (2) full-frame 2048-draw Vulkan batching (`SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT = 2048`), shared canonical `VkRenderPass` + 32-slot image-ID-keyed `VkFramebuffer` cache, single shared per-batch `VkDescriptorPool` reset once per batch, 128x4-way hashed LRU sampler cache, and heap-owned O(1) image-barrier deduplication (`gpu_vulkan_core.h`, `gpu_vulkan_images.h/.c`, `gpu_vulkan_runtime_draw.h/.c`); (3) persistently-mapped bump-allocated Vulkan geometry and uniform arenas (`8 MiB` initial, growing up to `32 MiB` on overflow with standalone fallback), pre-allocated batch draw structs, slab-based packet scratch arena (`native_frame_packet.h/.c`, `native_graphics_owner.h/.c`), and reusable renderer patch scratch storage (`native_patch_geometry.h/.c`, `native_patch_draw.c`, `native_patch.c`, `native_renderer_internal.h`); and (4) `-O2` optimization for `ssx3_vulkan_backend` in optimized Debug (`ports/xbox/cmake/Vulkan.cmake`, matching `NativeTitle.cmake` and `NativeAudioHost.cmake`). Runtime framerate verification at 640x480 remains open before implementing higher-resolution scaling.
- [ ] T7o — **Partial:** all **111/111** retail WScript native function IDs (`0..110`) are implemented. Phase 3 Run 11b **verified** that scoped `vm_native_owner`/`vm_native_generation` binding with monotonic `vm_native_sequence` and synchronous owned `object_stop` cleanup (`native_wscript_process.h`, `native_wscript_vm.c`) cleared the deterministic `WSCRIPT_NATIVE_STOP id=73 error=95` stop. The Metro City `WSCRIPT_NATIVE_STOP id=88 error=34` (`ERANGE`) Crowd2D stop was root-caused to `ssx3_grid_object_read_quad` (`native_grid_object_quad.c`) indexing `secondary_tile` with `model->descriptor.first_vertex` instead of `object->draw.variant` (affecting 97 of 41,106 objects across 7 sections including 27 in `BRA2`/Metro-City, with zero out-of-bounds objects under `object->draw.variant`); the fix is now **implemented, source-reviewed, and compiled (awaiting runtime verification)**. Full sustained Snow Jam and Metro City runtime qualification remain open.

## 3. Complete event loop and presentation

Details: [HUD/frontend](HUD%20and%20frontend.md), [riders/world](Riders%20and%20world.md),
[Pause and return](Pause%20and%20return.md).

- [ ] E1 — **Partial:** HUD effects/draw, real text senders, formatting and payload lifetimes.
- [ ] E2 — **Partial:** genuine trick completion, landing/banked score and full Player effect update/draw.
- [ ] E3 — **Partial:** event/mode handlers (including full event 0..12 challenge-return selection and 16-state finish-overlay dispatch, statically reviewed/unbuilt), genuine finish/results, records, awards and screen selection.
- [ ] E4 — **Active:** complete Pause/options, restart/quit, profile, Lodge and transport with real commit/cancel.
- [ ] E4a — **Partial:** caller-owned Replay/UI/profile continuations, controller identity and HUD ready; actual quit/return, cancellation and reentry remain open.
- [ ] E4b — **Partial:** actor/clone retirement joins exact Sound/WorldAudio/Focus loans and preserves two error categories through streaming/shutdown; runtime variants open.
- [ ] E4c — **Partial:** actual stream receipts reach music/restore/Replay; refusal, retained ownership and terminal UI failure stay distinct. Runtime failure/cancel/reuse open.
- [ ] E4d — **Partial:** Pause/resume and event/competition restart source dependencies; full return/reentry and alternate-mode admission open.
- [x] E4d1 — Caller-owned Pause/restart, Player reset/retirement, Script cancel and Countdown/startgate consumers integrated, independently reviewed and title-compiled. Implementation milestone only; runtime acceptance is E4d2.
- [ ] E4d2 — **Partial:** normal Pause Resume (`E4d2a`) and **Pause Restart** (verified in Phase 3 Run 07) now work on Snow Jam; clean Quit/Return reentry, Competition Restart, and failure/reuse qualification remain open.
- [x] E4d2a — Real Zoe/Snow Jam Pause Return advances timer10/course5% to timer13/course7%; audio fidelity, restart and full event/return excluded.
- [x] E4d3 — Alternate-Pause mode flag statically closed for retail: its sole setter has zero callers or references in the USA retail executable (zeroed BSS, copied/restored only in snapshot); defensive guard retained.
- [ ] E4d4 — **Partial:** State4 event and competition restart, active CourseInput nested ownership and Module preflight admission are implemented and source-reviewed; runtime restart/return acceptance remains open.

Implementation milestones below passed source review and production-title compilation.
Static findings are labeled separately; neither establishes runtime restart or full Replay.

- [x] E4d4a — Original restart order, immediate State1 argument2 and no-op State4 update/exit recovered; static finding only.
- [x] E4d4b — State4 admission and argument2 preserved through requests, State1 Script setup and checked abort.
- [x] E4d4c — Failed selected-mode mutation/RNG and Root camera/Avalanche/error ownership integrated through all selection parents.
- [ ] E4d4d — **Partial:** immutable-source combined build passed with audits off; remaining runtime acceptance is E4d2.
- [ ] E4d4e — **Partial:** Root owns CourseInput stop and Mission/reset children before stage advance; active CourseInput nested scope and nonmutating Module admission are reviewed/title-compiled, runtime restart/restore acceptance remains open.
- [x] E4d4f — Caller-owned WScript list/finish and Avalanche retirement, including reentry, abort, shutdown and reuse.
- [x] E4d4g — Source rendezvous for Player/profile/score/award providers across gameplay UI/results, Script/Sound and Player callers, preserving getter admission/results.
- [x] E4d4h — Computer rebuild owns State1/2/13, career and roster callers through partial construction, Mission retirement, cancellation and reuse.
- [x] E4d4i — Original synchronous Mission polling with frequency-based alertable delay and real file/Scene/Player progress/error/cancel receipts. Full active-mode scope excluded.
- [x] E4d4i1 — Original poll/delay conversion recovered; intermediate load states are not gameplay-frame yields. Static finding only.
- [ ] E4d4j — **Partial:** nested Replay/frame/parent ownership for Pause and States13/14/15, suspended-scope resume/abort and stage-zero abort/reuse implemented, reviewed and title-compiled; runtime acceptance remains open.
- [ ] E4d4k — **Partial:** nonmutating Module preflight admission and live State2/State10 owner checks (including steady-state `course_phase` `entry_stage == 6`, `state10_select_stage == 3`, `state10_exit_stage == 7` admission) implemented, reviewed, compiled and verified through State 3/State 4 sustained riding; non-live transient binding stays guarded and Pause restart/return acceptance remains open.
- [ ] E5 — **Partial:** progression, genuine personal bests, equipment/catalog reload and retained profiles.
- [ ] E6 — **Partial:** real save/load and file/signing failures through game/frontend callers, preserving actual saves.
- [ ] E7 — **Deferred:** physical-controller delivery; software-input evidence remains separately scoped.
- [ ] E8 — **Open:** full event/results/save/load/return loop, failures, cancellation and reentry.

## Foreseen work and historical mapping

[Port backlog](Port%20backlog.md) tracks wider dependencies, whole-port qualification
and release work. Required dependencies are implemented when reached. Preserve the
[component history](Component%20history.md) and its original limits.

| Earlier scope | Maintained items |
| --- | --- |
| 2.1.3.28 / 29 | T3 / T4 |
| 2.1.3.31 / 42 | D1 / D2 in backlog |
| 2.1.3.32 / 38 / 45 | D3 / D4 / D5 in backlog |
| 2.1.3.40 / 41 | R2–R6; D4/D10 in backlog |
| 2.1.3.47 | E1–E8 |
| 2.1.3.48 and remaining Player/Manager/Module parents | T1–T7, E2 and qualification gates |
