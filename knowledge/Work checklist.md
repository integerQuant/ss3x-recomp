# Work checklist

Track work here; use the [development plan](Development%20plan.md) for checkpoint
boundaries and the [handoff](../docs/next-agent-handoff.md) for current authorization.
Implementation resumed. Main owns the **normal runtime frontier** on
`work/native-replay`; complete native Replay remains open. The owner resumed
heavy source work; new game runs are stopped except specifically necessary
evidence capture. Main owns any capture and shared integration.

## How to update

`[x]` means the named deliverable is complete within its stated boundary.
Unchecked items use **Active**, **Next**, **Partial**, **Blocked**, **Open** or **Deferred**.
Partial means native work exists and completion remains open. Open means queued,
with no readiness claim. Keep IDs stable; add dependencies as they are discovered.
Each component includes initialization, required variants, real callers, failures,
cancellation, shutdown and reuse. Review the complete component before minimal
verification. Commit substantial work and update its status and linked system note.
Completed subitems do not close the enclosing checkpoint. No checkbox percentages.

## Baseline and completed work

- [x] B1 — Canonical game/runtime, harness and tooling preserved in Git.
- [x] B2 — Machine setup, private paths and previous history separated from tracked source.
- [x] B3 — Concise knowledge vault and production-first workflow established.
- [x] B4 — Public remote established and the clean source checkpoint pushed.

Earlier accepted native components are retained in [component history](Component%20history.md).
The unchanged original checklist is indexed under ignored `.local/context/checklists/`.
Their original acceptance limits remain in force; whole services remain incomplete.

## 1. Complete native Replay

Details and current defects: [Replay](Replay.md).

- [ ] R1 — **Active:** full native contract and real caller map are consolidated into production; Original-data and whole-service qualification remain open.
- [ ] R2 — **Partial:** recording/input history, frame capture and all required Player/actor/controller codecs; [actor coverage](Replay%20actors.md) identifies implemented and missing families.
- [ ] R3 — **Partial:** statistics/checkpoint ownership, reset and active-frame coordination; reset/execution-scope changes are integrated on the work branch, unverified.
- [ ] R4 — **Partial:** restoration, interrupted recovery and native File/stream/Movie/Save, World/Grid/Avalanche, Sound/Script/Player and UI/Module retirement are integrated. Missing child bodies and shared headers are composed; both executables build. Movie startup now passes actual title verification; full Replay and host-close retirement remain open.
- [ ] R5 — **Partial:** timeline/highlights, real controls, music, counters and stop are integrated, unverified; manual/orbit/authored cameras, real UI/save UI and native file/playback loading are integrated, unverified; Original typed import and module snapshots are integrated, unverified; Original actors and Roller/query backing are integrated, unverified; saved-order actor initialization and full dynamic Rails are integrated, unverified; functional/history cache ownership and mutation-safe callback traversal are integrated, source-reviewed and unverified.
- [ ] R6 — **Partial:** earlier two92-actor lifetimes retain scoped restore acceptance. Actual title startup/character/setup/selection menus now pass after Movie repair. Full UI/file lifecycle, signed save/load, gameplay and clean host-close retirement remain open.

### Current production integration checkpoint

- [x] I1 — Current source snapshots collected from every stopped owner; exact baselines and recovery copies preserved.
- [x] I2 — All current source consolidated into production, shared headers resolved and missing native child bodies implemented; both executables compile and link.
- [ ] I3 — **Partial:** combined integration build passed; Movie regression repaired and normal actual-title menu progression verified. Full Replay UI/file lifecycle remains unqualified; normal frontend host-close retirement passes.
- [x] I4 — Substantial production source/documentation Git checkpoint with exact build results, observed runtime failures and remaining work; public publishing authorized.
- [x] I5 — Production-title build receipts select and hash the actual target after compilation. Build-only mode refuses preparation/execution; admission checks and title identity verification passed. Scope excludes runtime acceptance.

## 2. Normal title entry and rider runtime

Details: [runtime](Runtime%20and%20startup.md), [riders/world](Riders%20and%20world.md).

Main now owns the [normal runtime frontier](../docs/runtime-frontier-handoff.md):
normal loading/gameplay after the completed Movie, character-selection, frontend
panel and window-close repairs. [Gameplay status](Gameplay%20status.md) records
normal Single Event activation, continued racing/Pause, geometry defects and native errors.
Main owns two scoped worker reviews; T3–T5/T7 acceptance remains open.

- [ ] T1 — **Partial:** genuine frontend profile/rider/device selection and confirmation through normal title entry; selection ownership, profile continuation, first-use transfer, full career entry/Script filters and terminal confirmation are integrated, unverified. Remaining normal-path dependencies need readiness review and integrated verification. The separate unbacked circuit branch does not establish a normal-entry blocker. [Frontend selection](Frontend%20selection.md) tracks the boundaries.
- [ ] T2 — **Partial:** normal Single Event course/roster/Sound/HUD loading and GameModule activation reach the real pre-event scene. Career roster loading can return `EBUSY` and retain cleanup. Return/reentry and broader variants remain open.
- [ ] T3 — **Partial:** Player/Manager, Focus/Danger, state/simulation/WScript and cancellation are integrated. Owner confirms brief responsive gameplay and NPC models; full frame/tick fidelity and sustained stability remain open.
- [ ] T4 — **Partial:** normal pre-event and brief gameplay reached; countdown category dispatch is corrected. Natural progression and complete frame qualification remain open.
- [ ] T5 — **Partial:** sustained riding with genuine input, animation, physics, contacts, cameras, Script, Sound and effects.
- [ ] T6 — **Partial:** moving-rider course streaming/transitions and complete module abort, return, shutdown and reentry.
- [ ] T6a — **Partial:** [UI allocation retirement](UI%20lifetime.md) retains unconsumed destructors, initializes every concrete constructor, prevents reentrant destruction/republication and joins frontend/loading/gameplay teardown. [Replay UI](Replay%20UI.md) HUD selection and concrete cancellation are integrated. Source reviewed and production title compiled/linked; runtime unverified.
- [ ] T7 — **Active:** reviewed title checkpoint through normal character selection → event → sustained riding → return, explicitly establishing the old crash frontier's status.
- [x] T7a — Normal actual title startup → Single Event → Zoe selection/setup → Peak/Mode/Event menus using real software-controller delivery; old character-selection crash cleared.
- [ ] T7b — **Partial:** My Rules confirmation, normal Single Event loading/activation and brief responsive gameplay reached. Sustained riding, correct geometry and return remain open.
- [x] T7c — Real frontend window-close cancellation completes final Sound/Outer/file/graphics retirement and exits successfully. Gameplay shutdown remains separately unqualified.
- [x] T7d — Shared Peak/Mode/Event panel visibility and authored info admission corrected; actual title forward/Back/reopen navigation renders separate panels.
- [x] T7e — Normal Single Event → Zoe → Snow Jam loading and native module activation reach the rendered pre-event scene through real title input; owner confirms brief responsive gameplay with NPC models. Scope excludes sustained riding and rendering correctness.
- [ ] T7f — **Active:** [rider loading](Rider%20loading.md) now retains unfinished native reset, consumes typed Scene/file retirement, distinguishes Manager reset waits from failures and preserves load errors through retirement. Source integrated/reviewed; recorded career `EBUSY` and complete loading/abort/reuse remain unqualified.
- [ ] T7f2 — **Partial:** special reset uses actual published Human readiness during its owning load/transition reset and Script retirement. Populated cancellation joins all Human scopes before releasing slots. Source integrated/reviewed; career and abort/reuse qualification remain open.
- [ ] T7f3 — **Partial:** populated loading receives an explicit pending receipt only from its typed unfinished Player reset. Synchronous service refusals remain terminal and preserve their owners. Autoload teardown/entry sequencing reviewed and production title compiled; career qualification remains open.
- [ ] T7f1 — **Partial:** incremental rider asset loading uses typed file-close waits, retains terminal file/attachment/decode failures through cancellation and shares the real GameModule loading context. Source integrated/reviewed and production title compiled/linked; runtime qualification remains open.
- [ ] T7g — **Active:** corrupt gameplay geometry through complete World/render publication, camera/matrices, mesh/material decoding, pose/skinning and queued-reader ownership. [Terrain rendering](Terrain%20rendering.md) owns the current source batch; the visible defect remains unattributed.
- [ ] T7g1 — **Partial:** terrain submission, pending/generated reader ownership, scheduler retirement/re-request and World normal-table detach are integrated and source-reviewed. Production title compiles/links; lifecycle and visible geometry qualification remain open.
- [ ] T7h — **Partial:** [frame source repairs](Gameplay%20frames.md) are integrated and compiled. The captured wake `EINVAL` and later MAIN input stop no longer recur in the controlled race. Full Player/Script/Sound/Replay/draw fidelity remains open; the current NPC input stop is T7k.
- [ ] T7h1 — **Partial:** restore original Replay/optional-input gating of Script, simulation and ordinary cameras; source integrated and reviewed against original branches, unverified.
- [x] T7h2 — Production frame-failure reporting implemented and source-reviewed: update/draw boundaries, nested Player cursors, safe admission refusals and first-error retention through actor release/damaged restore. Production title compiles and links. Capturing and resolving the recorded runtime failure remains T7h4.
- [ ] T7h3 — **Partial:** real Mission Scene scale delivery, original update selection, Focus and physics-effect consumers are integrated. Complete production entry depends on T7h8; loading, reset and retirement still need qualification.
- [ ] T7h5 — **Partial:** resume real Script phase-end Sound work without replaying prior frame work; retain its first failure and cancel the child before releasing loans. Source integrated and reviewed, unverified.
- [ ] T7h6 — **Open:** implement the optional module input-gate producer and its complete ready/consume/lifetime contract. Original synchronized local/source and receiver-only pad factories are recovered; allocating/admitting production remains unknown. Non-null admission stays guarded.
- [ ] T7h7 — **Partial:** empty selected rosters skip per-Player passes while still running Focus/Danger and publishing the real Manager tick. Production reset/frame services now use the actual GameModule roster context rather than requiring Human 0. Source matches original frame order, unverified.
- [ ] T7h8 — **Partial:** [CourseInput](Course%20input.md) now has native packed-stream decoding/frame execution, independent snapshot restore, Mission replacement, camera loans and retained WScript/UI callers. Source reviewed and production title compiled/linked; runtime unverified. Alternate trigger recovery and complete production qualification remain open.
- [ ] T7h9 — **Partial:** real Player reset is admitted under its exact executing Manager frame operation, including Script callbacks; foreign/reentrant reset remains refused. Source reviewed and compiled, runtime-unverified.
- [ ] T7h10 — **Partial:** [gameplay speech](Gameplay%20speech.md) joins conditional course entry, distinct reset receipts, every timed announcement variant, deferred cues and interrupted Speech update/cancellation. Source integrated/reviewed and production title compiled/linked; runtime unverified.
- [ ] T7h4 — **Partial:** actual-title Snow Jam reaches continued racing and Pause after wake/controller repairs. The later NPC input stop belongs to T7k; complete frame and return/reentry qualification remain open.
- [x] T7h11 — Production wake emission borrows the Original-backed World zero offset alongside real noise/color. The connected lifecycle was reviewed, production title built, and normal Single Event now reaches racing beyond the captured wake `EINVAL`. Scope excludes full effects/frame fidelity and sustained play.
- [x] T7h10a — Empty deferred Speech dispatch declines before requiring a GameModule. Actual movie/frontend/event entry and racing pass the regression; complete Speech qualification remains T7h10.
- [ ] T7i — **Partial:** [graphics presentation](Graphics%20presentation.md) has connected snapshot/retirement repairs and passes actual title entry. The essential capture identifies MAIN input as the primary failure behind Source `STATE`; full presentation lifecycle qualification remains open.
- [ ] T7i2 — **Active:** complete presentation retry/candidate, captured-frame/display replay and native disposal contracts through real Source/MAIN callers; retained failure reporting alone does not fix the stop.
- [ ] T7f4 — **Active:** prefix/Manager teardown must consume completed Player failures, include Mission loans/scopes, and continue destructors after synchronous record failures. Integrated repairs passed whole-roster review and production compilation; the essential capture completes error retirement. Career/variant/reentry qualification remains open.
- [ ] T7i3 — **Partial:** real snapshot preparation keeps its exact partial image loan and claimed job across its own fence timeout, gates image/queue readiness, serializes abort and preserves failed-frame cleanup/reuse. Complete caller/ownership review and production build passed; normal title entry executes the batch. Timeout/failure/cancel/reuse qualification remains open.
- [x] T7i1 — Report the retained MAIN cause before generic Source abort hides it. Production title compiles; the essential capture identifies native-window INPUT before Source presentation STATE. Detailed input fields extend the same report; no gameplay stability claim.

- [ ] T7j — **Partial:** [controller input](Controller%20input.md) capability/output and typed device lifetime are integrated and compiled. Continued motorless racing passes the prior MAIN input stop; physical/device-failure variants remain open.
- [ ] T7j1 — **Partial:** missing rumble motors report unavailable without inventing an uncertain submitted effect. Real backend failures remain retained; whole input-contract review and combined production build passed. Normal motorless Snow Jam now reaches 40 seconds/21% progress and Pause without the prior MAIN input failure; physical output and failure variants remain open.
- [ ] T7j2 — **Partial:** typed poll/output retirement, retained failed-open cleanup and reconnect mapping are integrated through native owner/controller/bridge. Feedback reservations cover both actor races; all consumers retain independent cleanup failures. Whole-contract review and production compilation passed; normal attached motorless input runs beyond the old stop. Disconnect/reconnect and cleanup-failure variants remain unqualified.

- [ ] T7k — **Active:** attribute and implement the complete Player input consumer behind the new `ENOTSUP` after continued racing. The retained input-pass index is 1; the diagnostic frame index is 0, so the exact child must be traced before assigning ownership. Original-backed table dispatch and explicit AI marker absence are production-integrated, independently reviewed and compiled; exact runtime child remains unattributed. Preserve real submode/producers and all failure/cancel/reuse contracts.
- [ ] T7k1 — **Active:** preserve independent operation and cleanup errors through GameModule, execution-manager quiescence, process-state retirement and title shutdown. Typed module/worker/actor/file-pump outcomes and retained worker synchronization destruction are source-integrated; Main and independent review plus combined production build passed. Final input-owner mutex destruction and completed MAIN lifecycle receipts are included. World’s recorded `EAGAIN` completed on retry; no World source repair is established. Failure/cancellation/reuse qualification remains open.

- [x] T7l — Controlled normal Single Event → Zoe → Snow Jam reaches race timer 40 seconds, 21% course progress and the actual Pause menu through genuine software input. This closes that finite race-to-Pause checkpoint; the later NPC failure, correct geometry, complete event and return remain open.

## 3. Complete event loop and presentation

Details: [HUD/frontend](HUD%20and%20frontend.md) and [riders/world](Riders%20and%20world.md).

- [ ] E1 — **Partial:** required HUD effects/draw, real text senders, formatting and payload lifetimes.
- [ ] E2 — **Partial:** genuine trick completion, landing/banked score and complete Player effect update/draw.
- [ ] E3 — **Partial:** required event/mode handlers, real finish/results, records, awards and their screen selection.
- [ ] E4 — **Active:** [Pause and return](Pause%20and%20return.md): complete Pause/options, restart/quit, profile continuation, Lodge and transport with real commit/cancel behavior.
- [ ] E4a — **Partial:** connected Pause/quit/profile/Lodge/results/Replay-save continuations retain caller-owned Replay work, initiating controller identity and real HUD-ready requests. Menu variants/availability and checked cancellation are source-reviewed and production-title compiled. Actual quit/frontend return, failure/cancel and reentry qualification remain open.
- [ ] E4b — **Partial:** native actor retirement joins actual Sound records, failed Script requests, WorldAudio and exact Focus references before releasing controller clones. Independent operation/cleanup errors survive merge/sweep, Avalanche, category/section streaming and registry/module shutdown. Whole connected source review and production-title compilation passed; runtime qualification remains open.
- [ ] E4c — **Partial:** actual stream I/O receipts reach music, restore and caller-owned Replay continuations. Synchronous refusal, retained ownership and terminal UI failure remain distinct; reader counts and mixer flags do not invent waits. Whole connected source review and production-title compilation passed; pending/failure/cancel/reuse qualification remains open.
- [ ] E4d — **Partial:** caller-owned Pause/resume and event/competition restart dependencies are integrated, independently reviewed and production-title compiled. Actual return/reentry and alternate-mode admission remain open.
- [x] E4d1 — Integrate caller-owned Pause/resume, restart, Player reset/retirement,
  Script cancellation and all Countdown/startgate consumers through their real
  entry, failure, cancellation, shutdown and reuse paths. Main and independent
  source reviews passed; one combined production-title build compiled and linked
  with immutable source and audits off. Scope is the implementation milestone;
  runtime acceptance remains E4d2.
- [ ] E4d2 — **Partial:** normal Pause resume passes its finite checkpoint. Confirmed
  Restart stopped in UI with `ENOTSUP` in gameplay State4 in the qualified binary.
  Current State4 changes compile; successful event/competition restart, quit/frontend return,
  reentry and failure/reuse variants remain open.
- [x] E4d2a — Normal Single Event/Zoe/Snow Jam opens Pause and Return resumes riding:
  captures advance from timer10/course5% to timer13/course7%. This finite observation
  does not qualify audio fidelity, restart, event completion or return/reentry.
- [ ] E4d3 — **Open:** establish the real nonzero alternate-mode producer and its
  complete Pause lifecycle before lifting its guard. This mode flag is distinct
  from saved Playback; no production entry is inferred from menu help text.
- [ ] E4d4 — **Partial:** actual State4 restart and its connected reconstruction
  services are integrated, reviewed and production-title compiled. Active CourseInput
  restoration and runtime restart/return/reentry acceptance remain open.
- [x] E4d4a — Recover the Original normal Pause restart call order and immediate
  State1 request argument2; verify actual State4 update/exit virtuals are no-ops.
  This closes the static reconstruction finding, not runtime restart acceptance.
- [x] E4d4b — Integrate actual State4 restart admission and preserve argument2
  through immediate/deferred requests, State1 Script setup and checked abort.
  Source-reviewed and production-title compiled; runtime acceptance stays open.
- [x] E4d4c — Review and integrate selected-handler mutation/RNG ownership and
  Root camera/Avalanche/error receipts. All selection parents retain failed setup
  through checked abort. Production-title compilation passed; full Root remains open.
- [ ] E4d4d — **Partial:** one combined optimized Debug production-title build
  passed with immutable source and audits off. Confirmed Restart through real
  countdown/riding, competition, quit/frontend return and reentry remain unqualified.
- [ ] E4d4e — **Partial:** Root owns CourseInput stop and its exact Mission/reset
  children through stage-zero failure/abort. Active-mode restoration remains guarded
  pending complete nested Replay/Module parent contracts; see E4d4j.
- [x] E4d4f — Integrate caller-owned WScript list/finish initialization and exact
  Avalanche retirement through all production initializers, errors, reentry,
  abort, shutdown and reuse. Independent review and production compilation passed.
- [x] E4d4g — Restore Source rendezvous for Player/profile/score/award providers
  through gameplay UI/results, Script/Sound and Player consumers. Original getter
  admission/results remain intact. Source-reviewed and production-title compiled.
- [x] E4d4h — Own computer rebuild across State1, State2, State13, career and
  roster loading; join exact partial construction and Mission retirement before
  cancellation, shutdown or reuse. Independent review and production build passed.
- [x] E4d4i — Implement Original synchronous Mission loading with frequency-based
  alertable polling and real file/Scene/Player progress and two-error receipts,
  including cancellation. Source review and production-title compilation passed;
  this does not open Root's active-mode Replay scope or qualify Mission gameplay.
- [x] E4d4i1 — Recover the Original Mission loader's synchronous polling loop and
  delay conversion from the configured game frequency. Intermediate load states
  do not imply a new gameplay frame or a draw between polling iterations.
- [ ] E4d4j — **Open:** give every Root parent its exact nested Replay ownership
  through Pause choice, State13, State14 and State15. Complete stage-zero abort
  admission and Module selector/state binding, including cancellation and reuse,
  before opening active CourseInput restoration. A shared legacy token is not proof.
- [ ] E4d4k — **Open:** prove complete Module restore admission before destructive
  actor work. Bind all required state lifetimes, including State2's Script/HUD/stack
  owner, State10's course/Script context and special states; selectors alone are insufficient.
- [ ] E5 — **Partial:** progression, authentic personal-best production, equipment/catalog reload and retained profile ownership.
- [ ] E6 — **Partial:** save/load and file/signing failures through real frontend/game callers without altering preserved saves.
- [ ] E7 — **Deferred:** genuine physical-controller delivery and interaction; software-input evidence remains separately scoped.
- [ ] E8 — **Open:** reviewed full event/results/save/load/return loop, including failure, cancellation and reentry.

## Foreseen work

[Port backlog](Port%20backlog.md) tracks remaining engine/content dependencies,
whole-port qualification and release preparation. Required dependencies are picked
up immediately, even when listed under a later checkpoint. Add newly found work
before leaving it deferred; record its owner/system and dependent item.

## Historical open-scope mapping

| Earlier scope | Maintained items |
| --- | --- |
| 2.1.3.28 / 29 | T3 / T4 |
| 2.1.3.31 / 42 | D1 / D2 in the backlog |
| 2.1.3.32 / 38 / 45 | D3 / D4 / D5 in the backlog |
| 2.1.3.40 / 41 | R2–R6; D4 and D10 in the backlog |
| 2.1.3.47 | E1–E8 |
| 2.1.3.48 and remaining Player/Manager/Module parents | T1–T7, E2 and qualification gates |
