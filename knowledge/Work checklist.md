# Work checklist

One Main session owns the port. [Handoff](../docs/next-agent-handoff.md) records
current authorization and the next responsibility. [Development plan](Development%20plan.md)
defines checkpoints; [backlog](Port%20backlog.md) holds wider work.

## Reading and updating

`[x]` closes only the named deliverable. Unchecked statuses are **Active**, **Next**,
**Partial**, **Blocked**, **Open** or **Deferred**. Preserve IDs and acceptance limits.
An unchecked parent can contain implemented and compiled children; it is not a
list of absent features. Checked implementation milestones below close source
deliverables only; the parent retains its behavioral/runtime acceptance.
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
- [x] R1a — Native Replay recording/history, actor codecs, restoration/timeline and UI/file source integrated into the production build. Source integration milestone; Original import limits and whole-service acceptance remain R1–R6.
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
- [ ] T3 — **Partial:** Player/Manager, Focus/Danger, simulation/WScript and cancellation; GridActor hidden-paths/class9/disabled binding, query/danger/collision/replacement and WScript player/mission/actor/challenge-request-17 handlers implemented, source-reviewed and production-title compiled; broader runtime acceptance remains open. Owner confirms brief responsive gameplay and NPC models, not complete fidelity/stability.
- [ ] T4 — **Partial:** authored pre-event/countdown entry and natural progression through complete frame scheduling.
- [ ] T5 — **Partial:** sustained real-input riding, animation, physics, contacts (including class9/hidden-paths/disabled world-object contact and non-ranked proximity no-op, source-reviewed and production-title compiled), cameras, Script, Sound and effects.
- [ ] T6 — **Partial:** moving-rider streaming/transitions and complete module abort, return, shutdown and reentry.
- [ ] T6a — **Partial:** [UI lifetime](UI%20lifetime.md) and [Replay UI](Replay%20UI.md) allocation, HUD selection (full Original State2 Screen9 fallback, complete Screen9 Career Heat 1/2/Final Heat and Multiplayer header/row/pulse coverage, 16-state finish overlay, challenge UI non-9 no-op) and cancellation; source-reviewed and production-title compiled, broader runtime acceptance open.
- [ ] T7 — **Active:** normal title → event → sustained riding → return qualification; old character-selection crash is cleared within T7a's scope.
- [x] T7a — Actual title → Single Event → Zoe setup → Peak/Mode/Event menus through genuine software input.
- [ ] T7b — **Partial:** My Rules, event loading and brief riding pass; sustained play, correct geometry and return remain open.
- [x] T7c — Frontend window close completes Sound/Outer/file/graphics retirement and exits successfully; gameplay shutdown excluded.
- [x] T7d — Peak/Mode/Event panels render separately through actual forward/Back/reopen navigation.
- [x] T7e — Normal Zoe/Snow Jam reaches rendered pre-event and brief responsive gameplay; sustained riding/rendering correctness excluded.

### Rider loading and geometry

Details: [rider loading](Rider%20loading.md), [terrain rendering](Terrain%20rendering.md).

- [ ] T7f — **Partial:** Career intro playback and State 10 → State 1 admission are implemented/compiled. The later owner-run Career session loads into gameplay and reaches the Snow Jam finish; State 7 results, movie soundtrack, authored tip/event-intro interactions and full return remain open. See [gameplay status](Gameplay%20status.md).
- [ ] T7f1 — **Partial:** incremental assets preserve file/attachment/decode failures and typed close waits using the module's actual loading context.
- [ ] T7f2 — **Partial:** special reset uses published Human readiness; populated cancellation joins every Human scope before releasing slots.
- [ ] T7f3 — **Partial:** populated loading receives actual Player-reset pending; service refusals remain terminal and autoload owners stay separate.
- [ ] T7f4 — **Active:** teardown consumes completed failures, includes Mission scopes and continues after synchronous record errors. Reviewed/compiled repairs complete captured error retirement; career/variant/reentry qualification remains open.
- [ ] T7f5 — **Partial:** Career challenge construction/request/failure now use the original live game-mode category, including course entry and Replay return; prompt messages remain queued on failed UI registration. Connected source review and production-title compilation passed; runtime acceptance open. Authentic paired contact producers are identified, but the exact crossed object and missing event-intro cause remain unresolved. Movie music pause and post-movie Script queue ordering match the original; no new audio is invented. See [gameplay status](Gameplay%20status.md).
- [x] T7f5a — Career live-mode challenge gates and failed prompt-registration ownership corrected, source-reviewed and production-title compiled. Observed tip/event-intro behavior remains T7f5.
- [ ] T7g — **Partial:** Phase 3 Runs 09–11b verified world textures/foliage (`native_renderer_owner.c`), player occlusion (`native_grid_occlusion_volume.c`), frontend UI alpha-blending (`native_renderer_initial_raster.c`), ground/world-object occlusion (`sphere_blocked()` in `native_gameplay_lens_collect.c`), and chase-camera follow (`ssx3_game_view_adjust_transition` in `native_game_view_adjust.c`; retail audit also confirmed SSX3 has no gameplay right-analog camera orbit/look-behind). Run 11b exposed PS1-like mid-range terrain geometry shifting ("low quality until close"), and the owner also reported course-selection peak/track highlighting showing all mountain strips red instead of only the selected strip/group red and unselected strips orange/gold. Root-cause fixes for both are now **implemented, source-reviewed, and compiled (awaiting runtime verification)**: (1) fixed the right-edge vertex index typo in `edge_index()` (`native_renderer_grid_cache.c`, mapping column-7 right-edge vertices `15/31/39/55` instead of interior column-1 vertices `17/33/41/57` on 7 of 15 high-detail terrain strip families) and wired `ssx3_renderer_grid_set_fade()` before `ssx3_renderer_grid_enqueue()` (`native_gameplay_lens_collect.c`); (2) implemented retail virtual `set_color` on `struct ssx3_ui_node_ops` (`ssx3_ui_node_set_color` in `native_ui_object.h/.c`) and the `UIMesh` override (`ssx3_ui_mesh_set_color` in `native_ui_mesh.h/.c`, scaling `color[0..3]` by `255.0f` via x87 PC24 truncation and broadcasting into all `mesh->colors[i]`), routing `native_frontend_map_ui.c` (`ssx3_frontend_map_paths`, `ssx3_frontend_map_goal_style`, `ssx3_frontend_map_notice`) and other frontend color writers (`native_fe_equipment.c`, `native_fe_audio_menus.c`, `native_fe_gallery.c`, `native_fe_rider_uber.c`) through `ssx3_ui_node_set_color`. A codebase-wide x87 FP comparison audit across rendering, culling, camera, physics, avalanche, and sound found no additional inverted comparisons. Runtime verification remains open. Later owner clarification identifies trick-boost-pickup transparency/purple aura, square/tiling artifacts, texture seams and arrow-ramp gaps; the rider-effect flag reversal is source-corrected, production-title compiled and owner-confirmed for the trick-boost pickup; square artifacts/seams/ramp gaps remain unresolved in [gameplay status](Gameplay%20status.md#current-owner-observations-and-source-boundary).
- [ ] T7g2 — **Partial:** owner-requested 1280×960 internal rendering and matching default window at 4:3, including logical viewport, loading UI, target budgets, captures and presentation. Compiled and owner-confirmed playable on Snow Jam and Metro City; broader capture/lifecycle and resolution variants remain unqualified.
- [x] T7g2a — 1280×960 internal/default-window rendering at 4:3 implemented and compiled; owner confirms playable Snow Jam and Metro City. Wider lifecycle/resolution acceptance remains T7g2.
- [ ] T7g3 — **Scoped fullscreen observation confirmed:** owner reports no tiling during a complete Snow Jam circuit at 1080p fullscreen on the recovery baseline. Windowed/fractional-scaling variants and universal root attribution remain open; original atlas details remain distinct. See [artifact evidence](Graphics%20presentation.md#artifact-evidence).
- [ ] T7g1 — **Partial:** terrain submission/readers, retirement/re-request and normal-table detach; lifecycle and visible geometry remain unqualified. Owner reports improved ground seams with residual sparse gray pixels along edges in some views; track separately from whole-screen tiling in [terrain rendering](Terrain%20rendering.md#evidence-and-remaining-work).
- [ ] T7g4 — **Partial:** authentic first-ramp trigger/timer/pop chain is identified. Animated-point and track producers now write lifetime origin/step to the original shader constants; the old zero visibility gate clipped this authored firework. Source-reviewed and production-title compiled; activation/visible output/restart variants unqualified. See [gameplay status](Gameplay%20status.md#current-owner-observations-and-source-boundary).
- [x] T7g4a — Original particle lifetime-constant layout restored in both affected producers, source-reviewed and production-title compiled. Firework activation/appearance acceptance remains T7g4.
- [ ] T7g5 — **Partial:** same-window presenter rebuild and resize continuation are implemented across presenter, event owner and explicit resize caller. Queued same-window events survive; actual sizing, minimize/restore, partial close/open and shutdown preserve ownership. Source-reviewed and production-title compiled. Window runtime variants and genuine internal-frame capture remain unqualified/open. See [graphics presentation](Graphics%20presentation.md#artifact-evidence).
- [x] T7g5a — Same-window presenter resize continuation, queued-event preservation and partial ownership implemented, reviewed and production-title compiled. Window runtime acceptance remains T7g5.
- [ ] T7g6 — **Blocked, investigated:** all 164 supplied retail groups were scanned successfully; all 141 curve resources have zero secondary. Nonzero original nested pointer backing differs from the existing relative-offset model decoder. Preserve admission until authentic backing/lifetime/consumers are established; no reachable missing behavior was demonstrated in these assets.
- [ ] T7g7 — **Partial:** real Avalanche tint is resolved in the shared lit patch producer for static/actor/crowd/sky callers. Drawn clone indices, retained source ancestry, registration changes, synchronous command copy and retirement are source-reviewed and production-title compiled; runtime variants unqualified. See [riders/world](Riders%20and%20world.md#world-object-tint).
- [ ] T7g9 — **Partial, native connection implemented, reviewed and production-title compiled:** final visual detail now retains eligible patches, queues the original default state/per-view texture and reaches the existing deferred point worker. Actual cache-entry loans, bounded capacity, disabled/error clearing, explicit course cancellation, pending-consumer reopen guard and bank-before-cache/pool retirement are connected. Twelve isolated CPU loan cases with an original media patch passed; shader appearance, split-view execution, live retirement and frame cost remain unqualified. Geometry presets preserve original eligibility. See [world detail](Graphics%20presentation.md#world-detail).
- [x] T7g9a — Final visual detail admission/draw joins, original flags/state/per-view selector initialization, retained patch/cache ownership, bounded overflow, explicit course cancellation, pending-consumer reopen guard and bank/cache/pool retirement are implemented, independently source-reviewed and production-title compiled. Twelve isolated CPU queue/cache loan cases passed. Actual command/GPU execution, appearance and live course lifecycle acceptance remain T7g9.
- [x] T7g7a — Common per-strip tint lookup, actual clone index/source-ancestry backing and animated/ordinary crowd admission implemented, independently reviewed and production-title compiled. Runtime appearance/lifecycle acceptance remains T7g7.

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
- [ ] T7h12 — **Deferred:** Uber combo activation and animation completion, at the owner's request while artifacts and frame drops take priority. Original state progression and authentic resolved clip markers permit release after entry; no supported correction found. Actual combo, release timing, interruption and landing remain unresolved.
- [ ] T7h13 — **Partial:** music-synchronized Script event deferral and beat-wrap admission use the actual Sound playback query under its stable audio actor. Main/independent review and production-title compilation passed; runtime acceptance open. The former player-dependent description was incorrect.
- [x] T7h13a — Music-beat query, deferred event admission and frame-service ownership implemented, independently reviewed and production-title compiled. Runtime sequence acceptance remains T7h13.
- [ ] T7h14 — **Partial:** original composite channel selection, crossfade weights, linked-event retirement and transition completion are implemented, source-reviewed and production-title compiled; runtime acceptance open. Original type-7 capture backing remains guarded.
- [x] T7h14a — Types 0–6 camera weights, linked-event channel retirement and actual transition advance/completion implemented, independently reviewed and production-title compiled. Capture and runtime acceptance remain T7h14.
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
- [ ] T7k2 — **Partial:** native track selection and non-icon recovery now apply the original length gate before rejecting empty-segment candidates; rejected candidates never read unwritten nearest coordinates. Icon recovery retains its guard. Source-reviewed and production-title compiled; the saved second-physics failure still has no identified child and is not attributed to this fix. See [riders/world](Riders%20and%20world.md).
- [x] T7k2a — Original empty-track rejection order restored in ordinary selection and non-icon recovery, source-reviewed and production-title compiled. Captured crash attribution remains T7k2.
- [x] T7l — Genuine software input reaches Zoe/Snow Jam timer40/course21% and Pause. This finite checkpoint excludes the later NPC stop, geometry, full event and return.
- [x] T7m — Complete Original WorldAudio kind1–4, named-bank rejection, primary-condition selection, first-condition GridActor audio-phase virtual and generalized special-speech dispatch implemented, reviewed, compiled (0 warnings) and runtime-verified past 50 race seconds on Snow Jam with zero WorldAudio errors and clean audio for the frame rate. See [gameplay status](Gameplay%20status.md).
- [ ] T7m1 — **Partial:** Metro City Sewer stereo Microtalk loop offsets now use the original shared first-channel base; failed voice acquisition retains its cleanup owner and diagnostic. Source-reviewed and production-title compiled; sustained Metro City, failure retirement and reuse remain unqualified. Preserve T7m's earlier scoped acceptance. See [gameplay status](Gameplay%20status.md).
- [ ] T7n — **Active:** original numeric/query/mesh optimizations retain their scoped qualification. The new single Metro City SSAA/High profile reaches 41% and closes normally. Sampled numeric exception work, Vulkan draw preparation and mesh decoding lead distributed CPU cost; command timing does not yet establish each sub-60 frame's critical path. No measured FPS gain or sustained cross-course 60 FPS is claimed. The one-run authorization is consumed. See [performance evidence](Graphics%20presentation.md#metro-city-performance-evidence).
- [ ] T7n1 — **Partial, measured:** real-retired renderer/presenter cumulative GPU ticks and valid CPU record/submit/wait totals are implemented, reviewed, title-compiled and exercised on Metro City. CPU call-stack sampling has zero lost samples. Missing simulation periodic output was traced to a reset-per-draw counter; wall-time sampling is reviewed/compiled without another game run. Resource samplers lost coverage before racing; exact frame association and sustained resource acceptance remain open. See [timing](Graphics%20presentation.md#optional-detailed-timing).
- [x] T7n1a — Optional CPU simulation-stage and renderer/presenter GPU-command timing implemented, lifecycle-reviewed and production-title compiled. Actual gameplay measurement and runtime acceptance remain T7n1.
- [ ] T7n2 — **Partial:** nearby refresh uses fixed-capacity scratch, retaining full selected traversal, count/overflow refusal, result order, reader publication and rollback. Whole-scene counting now runs only for overflow diagnostics. Integer mesh normalization removes repeated shifts and exposes constant denominators without changing RNE. Production compilation passed; decoder matched baseline across 1,048,576 cases and 3,430 boundary cases, including FP flags. Native query boundary/ownership runtime variants and FPS benefit remain unqualified.
- [x] T7n2a — Bounded nearby-query scratch and equivalent integer mesh normalization integrated and production-title compiled; decoder differential qualification passed. Query runtime ownership and measured FPS gain remain T7n2.
- [ ] T7n3 — **Next:** correlate actual game-frame identity and Source/Main scheduling, rendering/capture/Replay submissions, fence retirement and presentation deadlines; separate pacing and dependency waits from on-CPU work. Preserve original clocks and completion. Mesh decode reuse and Vulkan draw-object reuse follow measured attribution. See [performance evidence](Graphics%20presentation.md#metro-city-performance-evidence).
- [ ] T7o — **Partial:** all 111 retail WScript native IDs are implemented/compiled; ID73 is runtime-cleared. Metro City now enters and the later run records no ID88 stop, but terminates on a separate WorldAudio failure. Full Crowd2D and sustained multi-course WScript qualification remain open. See [gameplay status](Gameplay%20status.md).

## 3. Complete event loop and presentation

Details: [HUD/frontend](HUD%20and%20frontend.md), [riders/world](Riders%20and%20world.md),
[Pause and return](Pause%20and%20return.md).

- [ ] E1 — **Partial:** HUD effects/draw, real text senders, formatting and payload lifetimes.
- [ ] E1a — **Open, investigated:** HUD text events 12/14 retain typed copy handlers, but authentic senders/payload lifetimes remain unidentified. Expanded timer formatting already has a real native-76 WScript producer; no replacement writer is needed. See [HUD/frontend](HUD%20and%20frontend.md).
- [ ] E1b — **Partial:** event-start radio layout preserves measured maximum width while accumulating every row height, correcting the original stack-adjustment translation error. Source-reviewed and production-title compiled; visible layout unqualified.
- [x] E1b1 — Radio maximum-width and accumulated-height calculation corrected against original stack usage, reviewed and production-title compiled. Visual acceptance remains E1b.
- [ ] E2 — **Partial:** genuine trick completion, landing/banked score and full Player effect update/draw.
- [ ] E3 — **Partial:** event/mode handlers, genuine finish/results, records, awards and screen selection. Finish-overlay dispatch is implemented/compiled; the complete results-selection contract remains open under E3a.
- [ ] E3a — **Partial:** original State 7 records/rewards/standings/challenge selection and contexts 10/11/15/16/22 are integrated with real payloads, records save, results map/event loading, Replay and UI cancellation/retirement. Special unlock row storage and result-screen reuse are corrected. Production-title build passed; no new runtime qualification for either owner-run Snow Jam mode, failure variants or reentry. See [HUD/frontend](HUD%20and%20frontend.md).
- [x] E3a1 — Native State7 records/rewards/standings/challenge selection, payload/save/map and Replay/UI retirement source integrated, reviewed and production-title compiled. Full results/return acceptance remains E3a/E8.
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
- [ ] E6a — **Partial:** Autoload uses the original shared save-context draw and real disconnect overlay, preserving foreign-game guards. Source-reviewed and production-title compiled; runtime acceptance open.
- [x] E6a1 — Autoload delegates its inherited draw to the existing owned save-context callback; original draw contract reviewed and production-title compiled. No gameplay Autoload constructor or runtime acceptance is added.
- [ ] E7 — **Deferred:** physical-controller delivery; software-input evidence remains separately scoped.
- [ ] E8 — **Open:** full event/results/save/load/return loop, failures, cancellation and reentry.

## 4. PC video settings and widescreen

Details and dependency order: [video plan](Development%20plan.md#pc-video-settings-and-widescreen).
The host foundation, controller Video context and display-mode extension are integrated;
the display-mode extension is production-title compiled; broader video and timing work remain open. Every exposed
control must apply in the running process through actual native owners; the
internal rendering defaults to 2× 4:3, with live resolution and explicit 4:3/16:10/16:9 layouts independently reviewed and production-title compiled. Saved-1080p startup retirement, movie bars, finite navigation and ordinary close retain their scoped evidence. The rebuilt native Options-backed Settings page and shared widescreen composition have finite 1080p evidence.

- [ ] PC0 — **Active:** complete native Settings → Video entry, live settings and widescreen integration without restarting the title/event or reloading a save.
- [ ] PC1 — **Partial:** typed edited/requested/applied/confirmed configuration, v7 preferences/v1–v6 migration, monitor/mode snapshots, checked output budgets and Keep-only atomic host persistence are integrated, independently reviewed and production-title compiled. Actual surface presentation and texture-quality capabilities are integrated and compiled; broader settings/defaults and runtime acceptance remain open.
- [x] PC1a — Versioned host window-size load/atomic-write backend and actual MAIN display/mode snapshot API implemented, independently reviewed and production-title compiled. UI confirmation/write integration and runtime acceptance remain PC1/PC9.
- [ ] PC2 — **Partial:** MAIN-owned monitor/windowed/borderless/exclusive fullscreen/refresh changes, real frame/input/GPU retirement, previous-mode recreation, supported fallback and host-timed Keep/Revert are integrated, independently reviewed and production-title compiled. FIFO/immediate/mailbox/relaxed choices are integrated, independently reviewed and production-title compiled; runtime cancel/shutdown/reuse qualification remains open. See [Settings foundation](Graphics%20presentation.md#settings-foundation).
- [x] PC2a — Startup saved-size fallback and windowed resize recovery with separate explicit/observed ownership and operation/recovery diagnostics implemented, reviewed and production-title compiled. Broader modes and runtime acceptance remain PC2/PC9.
- [x] PC1b — thread-safe edited/requested/applied/confirmed window-size model, matching generations and Keep-only persistence are integrated, independently source-reviewed and production-title compiled. Broader settings and runtime acceptance excluded.
- [x] PC2b — MAIN Apply/Keep/Revert, defined-present confirmation, 15-second host deadline, reservation, cancellation and close-during-resize dependencies are integrated, independently reviewed and production-title compiled. Fullscreen and runtime acceptance excluded.
- [x] PC1c — **Implemented and production-title compiled:** version-2 full video preferences, exact version-1 migration, stable monitor hints, owned capability generations and fresh tuple validation integrated and independently reviewed. Runtime/migration qualification remains PC9.
- [x] PC2c — **Implemented and production-title compiled:** retained-window monitor/windowed/borderless/exclusive fullscreen/refresh transaction, physical drawable sizing, checked 4K-capable output budgets, pre-operation recreation and supported hotplug fallback integrated and independently reviewed. FIFO/present choices and runtime acceptance remain open.
- [x] PC2d — **Implemented and production-title compiled:** actual Vulkan surface capabilities, exact FIFO/immediate/mailbox/relaxed presentation choices, pending-target/confirmation/rollback integration and version-3 persistence with v1–v2 FIFO migration. Native controller VSync row is integrated and independently reviewed. Runtime/driver qualification remains PC9; rendering cap and simulation are unchanged.
- [ ] PC3 — **Partial:** independent internal resolution, recoverable two-bundle replacement, actual viewport/scissor/loading/readback/capture dimensions and retained frame ownership are integrated, independently reviewed and production-title compiled. Explicit 4:3/16:10/16:9 layout is integrated, independently reviewed and production-title compiled; Auto/ultrawide and runtime/capture/memory acceptance remain open.
- [x] PC3a — **Implemented and production-title compiled:** complete native 640×480–2560×1920 render-resolution selectors, v4 persistence/v1–v3 migration, actual Source frame rendezvous and recoverable target replacement with real partial cleanup, initialization clears, capture mapping and output-fit ownership. Finite cold saved-size and live render-change/timeout restoration evidence is PC9a; broader Apply/rollback/capture/memory acceptance remains open.
- [ ] PC4 — **Partial:** explicit 4:3/16:10/16:9 source projection/frustum/occlusion/lens, per-view HUD/menu layout, movie bars and capture mapping are integrated, independently reviewed and production-title compiled. The repaired single-player 1080p route has scoped evidence; Auto/ultrawide, split/Replay, other movie/capture and broader runtime qualification remain open.
- [x] PC4a — **Implemented, independently source-reviewed and production-title compiled:** live aspect selectors, v5 persistence/v1–v4 migration, typed projection snapshots, adaptive native groups/HUD, original-aspect movie bars and actual extent ownership. Finite 1080p evidence is PC9a; broader visual/runtime acceptance remains open; see [widescreen layout](Graphics%20presentation.md#widescreen-layout).
- [x] PC4b — Course-position bar, rider/checkpoint/offscreen markers and percentage consume the adapted HUD viewport; widescreen single-player spacing is compacted. Main/independent review, production-title compilation and finite 1080p Snow Jam alignment/normal-close qualification passed. Original 4:3/split bounds are source-preserved; other aspects, split/Replay and mid-event aspect changes remain runtime-unqualified. See [HUD layout](HUD%20and%20frontend.md#widescreen-course-indicator).
- [ ] PC5 — **Partial:** owned sixth Settings row, native modal Video/confirmation context, controller navigation, English fallback strings, existing panel/font/sounds and complete normal/forced teardown are source-integrated and production-title compiled. Display/mode/refresh selectors are independently reviewed and production-title compiled; the rebuilt Options-backed page has finite controller entry/Back/reopen and render-timeout evidence; finite full-width gradient/PDA frame corrections are verified; scoped desktop Settings controls are reviewed and compiled at PC5c. Broader keyboard/mouse, quality controls/defaults, translated catalog and runtime/visual qualification remain open.
- [x] PC5a — native Settings/Video row/context, controller input, Keep/Revert countdown, English fallback and owned frontend retirement source-integrated, independently reviewed and production-title compiled. Rebuilt Options-backed layout and corrected directional slots have finite controller evidence; broader input qualification remains open.
- [x] PC5b — **Implemented and production-title compiled:** capability-backed Display/Window mode/Resolution/Refresh controller selectors, cloned snapshots, desktop informational rows and fallback/recovery status integrated and independently reviewed. The rebuilt native page has finite 1080p navigation evidence; broader mode application acceptance remains open.
- [x] PC5c — **Implemented, independently reviewed and production-title compiled:** keyboard navigation and mouse hover/click/wheel for native Video pages, scoped F10/Settings-row mouse entry from Main, focus/geometry/consumer generations, queued input ownership, actual viewport/calibration mapping and controller/desktop hints. Seventeen isolated queue/mapping cases passed, including backpressure, consumer/focus/geometry invalidation, DPI/aspect mapping and bar rejection. Actual SDL routing, hit areas, modal/controller handoff and shutdown qualification remain PC5/PC9; broader retail menu/gameplay keyboard support is excluded.
- [ ] PC6 — **Partial, implemented and production-title compiled:** native Image Quality page stages Original/device-supported 2×–16× anisotropy, additive mip bias in quarter steps and 50–150% brightness. Version-6 Keep-only persistence, v1–v5 migration, capability validation, per-draw perspective geometry snapshots, sampler cache/lifetime ownership and authored gamma composition are integrated. Main/independent source review, optimized Debug production compilation and 26 isolated preference/capability cases passed; live GPU, visual and recovery qualification remain open. See [image quality](Graphics%20presentation.md#image-quality).
- [x] PC6a — Device-negotiated anisotropy, additive stage mip bias, perspective-only draw snapshots, sampler cache ownership, composed output brightness, native quality/default controls and version-6 preference migration are implemented, independently reviewed and production-title compiled. Isolated canonical migration/round-trip/invalid-file preservation/capability checks passed. Actual GPU sampling, output appearance, Apply/rollback/reuse and cross-device acceptance remain PC6/PC9.
- [ ] PC7 — **Partial, terrain policy implemented and production-title compiled:** World Detail stages Low/Original/High terrain geometry thresholds through the existing neighbor-edge families. Frame snapshots, original effect eligibility and distance-derived sort priority are preserved. Object LOD has no selector in the current model path; extended distance requires independent visual residency and coordinated culling/fog consumers before exposure. Collision, activation, streaming and clocks stay original. Main/independent source review, optimized Debug title build, 4,096 Original mask/fade/FP-exception comparisons, five coefficient cases and 40 preference checks passed. Visual seam behavior, FPS and whole-world/effect parity remain unqualified. See [world detail](Graphics%20presentation.md#world-detail).
- [x] PC7a — Native World Detail page with Low/Original/High terrain geometry, v7 preferences/v1–v6 migration, scoped defaults and current Apply/Keep/Revert is implemented, independently reviewed and production-title compiled. Scene snapshots retain one preset across split views/continuations; numeric/reference and configuration checks passed. Original effect eligibility, sort priority, cache readers and physical/streaming policy are preserved. Live visual/performance/recovery qualification remains PC7/PC9.
- [ ] PC8 — **Partial:** Image Quality stages Off, FXAA, SMAA 1x, MSAA 2×/4× or 2× per-axis supersampling with v10 preferences/v1–v9 migration, actual scaled-extent validation, live target replacement/rollback and frame-owned box filtering before gamma. Capture/repaint/Replay and full-source loading/result capacity are connected. Scoped CPU resolve/reference, preference/capability and large-result ownership checks passed. Actual GPU, appearance, memory/performance and live lifecycle qualification remain open. FXAA/SMAA now have explicit scene/UI grouping, isolated view sampling, real fence/capture/Replay and cache retirement; 23 isolated configuration/capability and 47 CPU comparator-policy cases passed, without bank/GPU execution. MSAA is reintegrated, source-reviewed and production-title compiled; runtime qualification remains open. See [anti-aliasing](Graphics%20presentation.md#anti-aliasing).
- [x] PC8a — Native Off/SSAA 2× control, v8 persistence, physical target/factor recovery, immutable frame resolve, output capture/repaint/Replay and source-sized loading-result backing implemented, independently source-reviewed and production-title/shader compiled. 1,282 isolated CPU resolve/reference cases, 45 preference/capability cases and real 1080p-SSAA/full-64-MiB queue copy/read/retirement, cancellation and reuse passed. No game/window/GPU or live target transaction was run; broader acceptance remains PC8/PC9.
- [x] PC8b — FXAA 3.11 and SMAA 1x choices, v9 Keep-only preferences/v1–v8 migration, actual device capability validation, frame-snapshotted per-view scene filtering before HUD, real Vulkan scratch/fence/capture/Replay ownership and quiescent cache retirement implemented, independently reviewed and production-title/GLSL/SPIR-V compiled. 23 isolated configuration/capability and 47 CPU comparator-policy cases passed. Actual bank execution, live Apply/Revert/reuse, GPU output, phase/visual behavior and sustained resource/performance acceptance remain PC8/PC9; no new game/window/GPU run.
- [ ] PC8c — **MSAA 2×/4× reintegrated, source-reviewed and production-title/shader compiled:** owner reports entering fullscreen resolved the latest windowed stall and requests reintegration. Actual targets/resolves, v10 settings, capture/Replay, source replacement and GPU accounting are restored with the display-drain repair and wait diagnostics. Frozen preflight and optimized Debug compilation passed; unchanged preference/capability objects retain the prior 34 scoped CPU cases and their original limits. The separate controlled performance run is tracked under T7n. MSAA output/lifecycle/performance and windowed stall root attribution remain open. See [anti-aliasing](Graphics%20presentation.md#anti-aliasing).
- [ ] PC9 — **Partial:** The repaired 16:9/1080p route has scoped controller, render-change/timeout and visual evidence. Broader Apply/Keep/Revert/timeout/failure/reuse/close variants, display modes/aspects, split view/Replay/movie variants/captures, PDA artwork, sustained memory and legacy/media timing remain open. Explicit 90 Hz physics qualification belongs to PC10–PC14.
- [x] PC9a — Saved-1080p startup replacement, original-aspect intro bars, finite controller entry/Back/reopen and ordinary window close passed actual title qualification. Prior menu/Settings/Pause appearance acceptance is withdrawn after owner rejection. The rebuilt Options-backed page, navigation, aspect round-trip, actual render change and timeout restoration, subsequent no-change Apply/Keep and Back/reopen passed. Final captures show full-width title/character gradients, coherent Main/Character/Peak composition and repaired settled PDA background/frame. This establishes the observed finite effects, not whole-UI acceptance. Source was immutable; no game state or GPU completion was fabricated. Exact canceled-draw retirement branch is reviewed/compiled, not reproduced in the final successful close.

- [ ] PC10 — **Open, researched:** independent high-refresh rendering with fixed 90 Hz physics, original-unit legacy logic/media and explicit scheduler/input/event ownership. [Timing research](Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics) records the current 60 Hz coupling and required gameplay adaptation; no rate change is implemented.
- [ ] PC11 — **Open:** complete physics/world/contact/animation dependency adaptation for 1/90 steps, discrete counter and damping/impulse classification, all-player order and pending/failure/cancel ownership; preserve the 60 Hz reference for comparison.
- [ ] PC12 — **Open:** versioned native Replay rate/tick/phase/input/event/physics metadata and coherent restore/seek; retain original recording timing and Xbox formats.
- [ ] PC13 — **Open:** retained coherent visual snapshots, presentation-only interpolation, removal of repeated draw/audio/RNG side effects and live render-cap integration; genuine command/resource/fence retirement.
- [ ] PC14 — **Open:** later authorized cross-rate physics/gameplay/Replay/media and overload/lifecycle qualification; current research includes no build or runtime evidence.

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
