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

- [ ] T7f — **Active:** complete retained reset and typed Scene/file/Manager loading; Phase 3 Conquer the Mountain cleared the prior roster `EBUSY` (`roster=10`) and reached `SSX3_SCRIPT_CAREER_INTRO` (`update_stage=21`), where movie-overlay load returned `EPERM` from the loader worker thread. Source-thread marshaling for `ssx3_native_movie_overlay_load`/`resume_load` is implemented and compiled (0 warnings); Career runtime qualification remains open.
- [ ] T7f1 — **Partial:** incremental assets preserve file/attachment/decode failures and typed close waits using the module's actual loading context.
- [ ] T7f2 — **Partial:** special reset uses published Human readiness; populated cancellation joins every Human scope before releasing slots.
- [ ] T7f3 — **Partial:** populated loading receives actual Player-reset pending; service refusals remain terminal and autoload owners stay separate.
- [ ] T7f4 — **Active:** teardown consumes completed failures, includes Mission scopes and continues after synchronous record errors. Reviewed/compiled repairs complete captured error retirement; career/variant/reentry qualification remains open.
- [ ] T7g — **Active:** attribute near-plane clipping/culling and incomplete world textures/foliage (owner clarified geometry is not corrupt per se: player model and ground disappear when close to camera showing behind/void; some world surfaces render plain colors and trees load trunks without leaves).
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
- [ ] T7h10 — **Partial:** complete conditional entry, timed announcements, deferred cues, interrupted Speech update/cancel, all 18 Script DJ speech pulses (0–17 and no-ops), full Script music pulse playlist dispatch, stream-monitor pending reset, complete Career/Replay startgate speech and music gating, ambient peak music admission and live-gameplay HUD event-5 music notification implemented and statically reviewed (unbuilt/unverified); runtime qualification open.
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
- [ ] T7n — **Active:** attribute progressive Snow Jam slowdown using CPU/GPU frame times and memory/resource trends. Phase 3 confirmed very low framerate degrading to ~1 fps near `tick=3955`, decoupled from the cleared T7m WorldAudio stop. Vulkan pipeline/descriptor/sampler/vertex pool limits in `gpu_vulkan_runtime_draw.c` raised (`16` → `512`/`256`/`256`, compiled 0 warnings) to eliminate per-draw pipeline/memory thrashing; runtime qualification and remaining progressive-growth attribution remain open.
- [ ] T7o — **Partial:** complete full Original WScript native function and VM dispatch coverage. 91/111 retail WScript native IDs are now implemented and compiled (0 warnings), including Snow Jam `tick=3955` stop `id=77` (`ssx3_game_random_range`) plus `41/66/89`, `42/108`, `59/60`, `62`, `72`, `74`; remaining 20 retail native IDs, Metro City `id=88` Crowd2D `ERANGE`, and runtime verification remain open.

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
- [ ] E4d2 — **Partial:** normal resume passes; successful event/competition restart, quit/return, reentry and failure/reuse remain unqualified. The prior qualified binary refused State4 Restart.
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
