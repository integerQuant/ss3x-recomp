# Authorized corrections

[Known behavior](../Known%20behavior.md)

- A fixed two-unit movement test would classify a rider moving 135 units per
  second as stuck at 90 Hz and moving at 60 Hz. The timed mode-4 body contact
  uses the original 120-unit-per-second boundary. Its directional relaxation
  also uses the [step duration](../gameplay/Player%20step%20timing.md#explicit-player-step-duration).
  The 60 Hz branch keeps the original arithmetic.

- Normalizing or clamping on every 90 Hz step would apply the original ground
  correction 50 percent more often during continuous contact. The timed path
  retains two correction opportunities per three deadlines. The original path
  applies both filters each frame. Numeric checks passed for cadence, clamp and
  normalization. Grounded trajectories still need qualification.

- Ground suspension, bend and twist rates previously applied elapsed time twice
  at 90 Hz. Stored rates now retain original-frame units. Ground oscillation and
  the side-slip turn increment previously advanced a full frame each step and
  now scale with elapsed time. Static friction uses duration-aware decay on its nonzero
  branch. Original 60 Hz arithmetic, zero clamp and event/RNG boundaries remain.
  Source review, title/lifecycle builds and scoped CPU duration regressions passed;
  actual ground physics remains unqualified. See [gameplay domains](../gameplay/Manager%20and%20world%20timing.md#manager-and-moving-world-domains).
- Literal Mission revisions now retain ordered authored controls rather than
  rejecting their non-device input or replacing unread edges with the latest
  row. Real packet-read, held and cancellation ownership remain distinct, with
  Replay substitution preserving owed revisions. Source review passed; actual
  Mission execution remains unqualified. See [input delivery](../input/Controller%20input.md#input-event-delivery-within-physics-steps).

- Timed Source consumption previously published controls without recording its
  completed-row decoder seed. It now uses the same successful, lock-owned seed
  producer as checked legacy consumption. Guarded physics pause/resume follows
  the consumed row timestamp and synchronizes menu input without replaying edges.
  Main review, title/lifecycle builds and scoped CPU clock/input checks passed;
  actual Source/Manager/UI pause/resume remains unqualified.
  [Input delivery](../input/Controller%20input.md#input-event-delivery-within-physics-steps)
  and [Manager domains](../gameplay/Manager%20and%20world%20timing.md#manager-and-moving-world-domains) own scope.

- The guarded cross-rate legacy suffix previously refused stale/reset or initial
  zero-step poses. It now composes current geometry without earning a future
  physics step, preserving live geometry proof, discontinuity cuts and pending
  suffix ownership. Main source review, title/lifecycle builds and declared numeric
  pose/state/lifetime checks passed; actual Manager/reset/Script execution is open.
  [Manager domains](../gameplay/Manager%20and%20world%20timing.md#manager-and-moving-world-domains) owns scope.

- Retain render interpolation history at actual completed Player steps rather
  than inferring time from Scene publications, which can include weight-only
  changes. Preserve discontinuities and generate separate presentation samples.
  [Pose sampling](../gameplay/Pose%20and%20trail%20history.md#completed-physics-pose-history-and-sampling)
  owns implementation and the remaining renderer integration/qualification.
- Distinguish native input failure after a row advances from genuine no-data.
  Retain the consumed outcome, stop the failed Source stream and preserve its
  last complete immutable control publication. Lifecycle receipts keep committed
  initialization/retirement visible alongside later errors. [Input ownership](../input/Controller%20input.md#immutable-controls-for-player-steps)
  records integration and CPU-only qualification limits.
- Give continuous Player integration an explicit owned step duration for the
  requested 90 Hz extension. Keep absolute animation samples separate from
  advancing clocks, retain the original contact prediction grid and distinguish
  direct control durations from stored channel rates. Boost drain and decay
  now have explicit step units; actor/world reactions remain separate. The live
  bind remains 60 Hz; [step duration](../gameplay/Player%20step%20timing.md#explicit-player-step-duration)
  records the adapters and unresolved cross-rate behavior.
- Keep higher-rate physics from repeating legacy decisions or losing Script
  crossings. AI/ground choices have owned frame receipts; BASIC publishes native
  predicate ranges across substeps while its delay/budget/callback order stays
  legacy. Higher-rate AI reconstruction now updates live deterministic controls
  from retained choices instead of replaying stale packets, and publishes output
  only on success. New decisions wait for the next legacy opportunity; jump and
  shove receipts acknowledge actual effects so preemption loses no event and
  later mode reentry repeats none. Cruise preserves its actual turn branch. Shared causal Source
  loans preserve port coherence, baseline edges and real deadline ownership. Original 60 Hz branches remain intact; actual 90 Hz
  admission is still guarded. [Timing](../gameplay/Manager%20and%20world%20timing.md#manager-and-moving-world-domains)
  and [input](../input/Controller%20input.md#input-event-delivery-within-physics-steps) own
  the implementation, CPU evidence and remaining qualification limits.
- Use exact rational monotonic deadlines in the native callback and execution
  timer owners as a prerequisite for the requested timing extension. Retain actual
  completion and cancelled polling opportunities separately, preserve bounded
  real input sampling and close borrowed timer/callback owners explicitly.
  [Timing](../gameplay/Input%20and%20contact%20timing.md#exact-deadline-ownership) records the intentional
  first-tick/global-debt changes and incomplete gameplay qualification.
- Restore each original control map's own boost expressions. The mistaken
  override moved Default boost from X to LT. The owner's later air layout
  keeps X boost and moves Method to LT. [Controller input](../input/Controller%20input.md#boost-binding)
  covers the full grab swap and qualification.

- Restore the omitted Pause opening instrument through the existing Sound voice
  and monitor path after real pause completion. Preserve exactly-once submission,
  uncertain admission and retirement errors. [Pause](../gameplay/Pause%20and%20return.md#opening-sound)
  owns evidence and audible qualification.
- Use the original scaled bone matrices for the primary skinned mesh palette;
  retain the secondary draw's original unscaled source. This corrects a demonstrated
  source mismatch; [riders/world](../gameplay/Riders%20and%20world.md#rider-pose-discrepancies)
  tracks the reported foot clipping and other unqualified visual effects.
- Remove the original automatic two-update draw restriction from the native loop.
  Retail applies it in authored camera regions or with multiple views, imposing a
  nominal 30 Hz draw cadence despite 60 Hz updates. The owner requests its removal;
  the port now attempts a draw after any consumed update, retaining real renderer
  readiness, declines, simulation timing and failure handling. Controlled Metro
  profiling confirms policy activation and about 30→59.9 FPS in the affected region.
  See [performance evidence](../presentation/Frame%20time%20analysis.md#metro-city-performance-evidence).
- Batch ordered lens-flare visibility draws through the native packet owner.
  Per-query synchronous submissions and surface requests dominate Metro City's
  late slowdown. Each query retains its actual count and next-frame consumer;
  completed prefixes, errors, slot reuse and resource retirement remain explicit.
  [Graphics presentation](../presentation/Frame%20time%20analysis.md#metro-city-performance-evidence)
  owns evidence and qualification limits.
- Resolve real world-object tint in the common lit patch producer. The native
  static-only lookup left actor/crowd/sky callers without backing and a stale crowd
  guard rejected the same operation. Preserve the drawn clone's own definition
  index and retained source ancestry; queued commands copy the resulting lighting.
  [Riders/world](../gameplay/Riders%20and%20world.md#world-object-tint) owns qualification.
- Route Autoload through the existing original save-context draw contract rather
  than its obsolete unconditional gameplay graphics refusal. Preserve engine/game
  ownership and disconnect-mask admission; [UI lifetime](../presentation/UI%20lifetime.md#autoload-draw-integration)
  records the integration limit.
- Preserve maximum measured radio-banner width while accumulating every row's
  height. A missed original stack adjustment made the port overwrite width with
  artist height and omit a row from total height. Original dynamic sizing now feeds
  the existing background strips. [HUD/frontend](../presentation/HUD%20and%20frontend.md#radio-banner-sizing)
  owns the correction and acceptance limits.
- Restore original Script music-beat deferral, active-event channel retirement and
  camera/transition completion. The native metadata and active-channel guards
  rejected behavior whose Sound/camera/transition dependencies now exist. Use real
  playback and source weights/order; retain capture-backing and absent-owner guards.
  [Gameplay frames](../gameplay/Gameplay%20frames.md#script-event-coordination) owns the contract.
- Preserve both original particle lifetime constants and the distinction
  between launch position and velocity. See [Snow Jam fireworks](Scene%20and%20menu%20fixes.md#audible-fireworks-without-a-visible-burst).
- Apply the original track-length rejection before the empty-segment guard in
  ordinary reselection and non-icon recovery. This safely skips candidates that
  cannot provide nearest coordinates. The icon branch remains guarded; no
  replacement path or coordinates are fabricated. See [riders/world](../gameplay/Riders%20and%20world.md#track-candidate-admission).
- Keep the SDL window through native presenter resizing. Replacing it discarded
  window-manager placement and the event owner cancelled later same-window facts.
  The connected continuation now retains actual partial GPU cleanup/construction,
  keeps the binding and queued facts, and allows minimize/restore/shutdown. See
  [graphics presentation](../presentation/Video%20controls%20and%20confirmation.md#artifact-evidence) for limits.
- Replace scene-sized nearby-query scratch allocations with the original result
  capacities, retaining traversal, validation, order and reader ownership. This
  removes ordinary whole-tree counting and allocation failures caused solely by
  oversized temporary backing. Mesh normalization also retains exact integer RNE
  while avoiding repeated shifts. [Graphics presentation](../presentation/Rendering%20performance%20and%20budgets.md#cpu-performance)
  owns qualification; no gameplay FPS gain is inferred from these source changes.
- Avoid redundant native inexact-exception library calls only when the actual
  glibc x86 x87 state already has the required flag and no pending unmasked
  exception. The prior calls were numerically correct but dominate sampled CPU
  work in the captured Snow Jam interval. Arithmetic and observable exception
  behavior are preserved; [graphics presentation](../presentation/Rendering%20performance%20and%20budgets.md#cpu-performance)
  owns the implementation, qualification and remaining performance limits.
- Read live game-mode category for Career challenge construction, requests and
  failures, including return from Replay. The native gates incorrectly read a
  separately copied character snapshot; the original reads the live mode. Keep
  queued prompt ownership until UI context registration succeeds. These connected
  corrections are source-reviewed and production-title compiled. Paired prompts
  still need a runtime check.
- Reload the destination filter and script archive on course entry. This restores
  the [Peak 3 camera and Career event introductions](Presentation%20and%20audio%20fixes.md#conquer-the-mountain-intro).
- Restore the original shared first-channel base for looping stereo Microtalk
  byte offsets. Per-channel bases rejected the authentic Metro City Sewer bank
  before its event voice could start. Failed acquisition now retains any voice
  that cleanup could not release and preserves its separate cleanup error.
- Restore rider-effect flag argument order at scene submission. The previous
  reversal assigned trick-boost special raster to the wrong mesh groups.
- Store special unlock item values and accessory markers in reward columns 8/9.
  Separate native arrays previously hid those real results from the original
  count/list consumers. Native finish/results contexts consume those rows and
  real mode/record data; closed result screens reset activation state before reuse.

The audio-loop, rider-effect and reward corrections are source-reviewed,
integrated and production-title compiled.
Saved original-code/media evidence is indexed in ignored local context;
no new game launch or visual acceptance is claimed.

- Preserve native frame cancellation through actual Manager/state/WScript children
  and retain separate operation/cleanup failures. The prior aggregate could clear
  live nearby-query loans, lose consumed errors across later waits or wait in state
  teardown before visiting the frame borrower that releases it. Real reset abort
  must not re-enter reset effects, and State2 native abort must not execute normal
  exit startup work. Successful production phase/tick order remains intact. The
  expanded source snapshot is integrated; connected runtime qualification remains
  open.
  Player resource and animation retirement now carry actual consumption separately
  from errors returned after release. Partial-batch cleanup retains its real
  Manager slot authority. Player close retires Script leave before marking the
  Player closed: leave can perform a genuine reset using its still-owned services,
  so the previous early close flag could reject that required callback. Scene
  retirement now closes new borrower admission before removing its first texture;
  previously a partial release could still admit a new Player draw.

- Initialize Replay checkpoint masks at construction/reset; explicitly approved.
- Restore a serialized absent Player path as an actual null path in NativeV1. The
  original writer emits `-1`; its reader formed a pointer before the path table.
  Other invalid IDs fail, and foreign native paths cannot serialize as absence.
- Capture and restore actual fade timing, terminal action and part matrices in
  NativeV1 Replay frames; approved 2026-12-03. The original payload omitted these
  fields and restored uninitialized values that could remove or replace actors.
  Original file Playback compatibility is a separate responsibility.
- Replace deforming-actor fixed scratch and wrapped triangle indices with native
  count-sized storage and real collision partitions. The original default actor
  already exceeds its uninitialized partition boundary. Restore rebuilds this
  storage; sizes beyond the renderer’s actual index format fail explicitly.
  Original motion arithmetic and contact order remain unchanged. Unverified.
- Dispatch Player camera reset through the actual selected native controller.
  Manual uses selection one, and Script shares the original common reset method;
  the prior native implementation rejected both. Script overlap now uses the real
  weighted eye/target pose before publishing orientation. Source work is unverified.
- Admit the full existing relative-frame and Script-value contracts in cameras.
  The prior native camera gate rejected supported frames and nonscalar locals;
  original camera readers consume their actual value word. Native count words
  retain their bits when read as float, matching that behavior. Unverified.
- Resume the remainder of a suspended Save UI update once, after its real menu
  action completes. Body-only waits retain no controller and do not repeat input
  callbacks. Popup abort retires completed notification work after parent I/O joins;
  completed cleanup errors consume their actual child and preserve the first error.
- Preserve consumed cleanup errors across later module/simulation waits. State5
  records actual Script loans even when acquisition reports a later unlock error,
  and distinguishes retained from consumed releases through normal exit and abort.
  Interrupted Script-list initialization restores its saved Player selection before
  clearing the initialization cursor. Integrated source remains unverified.
- Preserve the frontend provider when opening Profile. Original commits the
  controller without changing providers; the prior native callback selected the
  race provider and disabled full rider/controller commits. Restore original
  setup capture/model/audio order, unavailable-variant presentation and keyboard
  registration order. Retain partial keyboard admission, initial screen events,
  screen-open errors and child ownership through failure and retirement. Complete
  session-zero first-use course selection before the real pre-game transfer.
  [Frontend selection](../presentation/Frontend%20selection.md) records the original contracts
  and remaining dependencies. Integrated source work remains unverified.
- Write the DebugMenu profile toggle's inverse course bit to actual profile
  progress. The prior native implementation changed a separate selection-flags
  field, leaving first-use career admission unchanged. The original getter/setter
  and native save mapping establish the correct owner. Integrated, unverified.
- Retire Replay write ownership in the manager and context together. The prior
  native cancellation consumed device work but left the manager claiming it,
  preventing later cleanup. Saved Playback now retains a roster-bound file loan
  from actual branch admission through publication or abort; the prior raw view
  could be replaced during pending construction or survive a failed admitted load.
  Integrated, unverified; actual errors and ordinary save selection remain intact.
- Advance the locked Surface row through its actual generated base vertices.
  The original repeatedly overwrote the first output and left eight vertices
  unwritten. Preserve null Surface members safely through restore/draw/removal,
  and retain actual member ownership after failed or declined actor construction.
  These fixes are integrated, unverified; geometry and randomness use real owners.
- Accumulate course-reset losses in the actual contact-cost statistic. The native
  implementation incorrectly added them to wipeout cost; original course reset
  and wipeout use separate accumulators. Original Player file imports decode their
  real field layouts before native publication, preserving the saved value bits.
- Preserve shared Script function identity across native save/load and reentry.
  Native file schema two records actual identity groups, retaining real metadata
  or copied-code backing through every owner. Schema-one reading keeps its prior
  layout; Original decoding is separate. Export/import bind only the actual
  current metadata and VM identity. The prior native format could split equal
  function keys or bind a retained old allocation. Integrated, unverified.
- Size per-part collision scratch from the real query’s remaining capacity.
  The native scratch previously stopped at 64 contacts even for the original
  128-contact caller. Actual outer limits, contact order and allocation failures
  remain intact. Integrated source remains unverified.
- Retire actual Surface, Crowd and effect memberships before their clone-producing
  actors. Restore parses their real payloads and performs initialization at the
  original random-number positions, then adopts object loans after clone creation.
  Cancellation releases partial and committed memberships, retaining real waits
  and errors. The prior ordering could wait forever or reject valid clone IDs.
  Actor suffixes complete in saved order after real clone creation, preserving
  particle randomness. Source remains unverified.
- Admit a produced clone whose actor link is inherited from its producer when
  binding a restored actor. The original reader binds the supplied actor; the
  prior native guard treated the inherited drawing link as an incumbent owner.
  Native restoration still rejects an actual actor bound to that same object.
  Basic/Class4/Class14 and the remaining simple/deform families are integrated,
  unverified. Rail joins are integrated. Plain object lookup now
  preserves captured flags; only genuine named allocation sets allocation flags.
- Texture and impulse attachments retain the actual referenced object through
  normal construction, Replay and shutdown. Their previous raw pointers could
  survive clone retirement. Release these synchronous borrowers before clone
  controllers so valid mutual references can retire; Basic, Class4, Class14
  and Class0 joins are integrated. Source remains unverified.
- Preserve real Script replacement decisions and wrapper targets. Refuse before
  retirement when replacing a producer or controller would invalidate the active
  Script collision object; original callbacks still read that object afterward.
  The original also frees selected own-clone storage before replacement. These
  proven stale-reference cases return a terminal dependency error with the old
  resources retained. Genuine no-ops and independent replacement remain intact.
- Rails resolve their actual World/pool objects and retain Float node references
  through their real lifetime. Spring preserves numeric attachment words without
  inventing persistent references. Real Script Rail producers and original unit
  conversion are integrated with construction, restore, update, save and cleanup;
  retained construction errors preserve their primary cause. Unverified.
- After a contact callback and its cooldown finish, retain the genuine historical
  clone and actor allocations while allowing their controller to retire. Published
  contact/impact fields and collision definitions remain intact until their original
  clear. Active or undelivered callbacks keep query protection. Previously even a
  completed publication blocked later replacement; dropping its pointer or loan
  early would instead lose Source state or leave dangling data. Replacement also
  protects other Players’ undelivered publications before producer mutation.
  Integrated source remains unverified.
- Nearby caches protect live readers, then retain genuine clone/actor allocations
  after physics finishes. Before reuse they reacquire actual query ownership or
  refresh stale spatial data and reselect real lights. Historical caches no longer
  block later Script replacement; future readers still prevent unsafe retirement.
  Load, reset, Replay refresh, abort and close use the same native contract.
- Successful actor, clone, Rail and spline retirement consumes obsolete base/source
  query ownership while retained allocations preserve real historical backing.
  Failed cleanup keeps its owners. Frame callbacks stop using consumed actors,
  and spline attachment resolves the selected actor’s actual bound base object.
  Source order and serialized identities remain intact. Integrated, unverified.
- Keep real callback traversal cursors valid when Script retires an actor.
  Original update prefetches its successor and can later invoke freed storage.
  Actual detach now advances every affected cursor before freeing that node;
  current actors retain their genuine allocation through the callback. Update
  keeps original prefetch order; spatial/draw retain their post-callback order.
  Whole shutdown waits for active traversals. Integrated, unverified.
- Mark a clone retired only after actual pool ownership is consumed. Retained
  historical allocations cannot accept new query or property loans after closure,
  and property release never bypasses their real clone destructor. Detached World
  property objects retain their existing independent Sound ownership. Unverified.
- Preserve original narrow text conversion in character selection and Setup.
  Prior labels zero-extended high bytes and skipped state changes for overlong
  names. Setters now sign-extend actual bytes, clear localization and update flags
  before the original length guard, retaining existing backing on rejection.
  Wide text allocation and failures remain intact. Integrated, unverified.
- Carry the exact collision definition from contact publication into Roller
  ownership. Retain it independently of a replaceable live material, and invalidate
  weak triangle hints when their real patches retire. Roller reset preserves its
  elapsed lifetime, matching original repeated-impact behavior. Correct the native
  impulse reader to consume its captured active byte and all following fields.
  Tree leaf queries now return actual intersection outputs; the original empty
  mask branch reported success without writing them. Integrated, unverified.
- Retain the exact collision definitions captured by Replay frames and native
  schema-three files. Streaming may replace live materials without invalidating
  saved bodies. Cache entries distinguish actual tree backing as well as selector;
  paired queries pin both buffers until traversal ends. The prior selector-only
  cache could conflate bodies or evict its first input while resolving the second.
  Original bank sizes remain intact. Integrated source remains unverified.
- Retire deep Script maps without recursion or teardown allocation. Replay map
  traversal uses actual storage limits and rejects ancestor cycles that have no
  finite serialized form. Correct the original collision-chain deletion that
  freed a still-linked tail: retire only the removed node and preserve its tail.
  Original import requires real sections and unambiguous mission/program backing.
  Integrated, unverified; map equality and Source self-assignment stay preserved.
- Size Script filter candidate storage from the decoded group count. Original
  allocates fixed scratch while iterating the full file count; the prior native
  code rejected larger groups. The native correction preserves signed usage
  ranking, authored order and one RNG draw for each nonempty eligible set,
  including a single candidate. Invalid counts and allocation failures remain
  real errors. [Script selection](../../../src/game/scripts/runtime/script_course.c)
  changes are unverified; observed asset sizes do not narrow the file contract.
- Preserve the original transport queue prefetch branch. The prior native append
  could poll and pause an active head when a next context was already prefetched.
  Ordinary and prechecked appends now retain the original prefetch arm through
  actual waits before checking the real Script or movie head. Queue selection,
  cancellation and reuse keep their existing owners. Integrated, unverified.
- Route loading from the real session/category/special selection: ordinary career
  uses controls, special/Lodge uses its own screen, and quickplay/multiplayer use
  actual course/rider pictures. Clear the special flag after the allocation attempt,
  including failure, while retaining the first constructor error. Multiplayer rank
  and skills use live mapped characters and actual frontend rule flags; requested
  refresh runs even without a percent label. Integrated, unverified.
- Preserve normal quickplay and multiplayer return to the frontend. The prior
  native loader rejected those retained sessions and lacked their statistics
  context. Real completed-mode state now selects the authored statistics or
  hints, with actual result/profile/time owners and snapshot portraits. Pending
  workers retain their resources through retirement. Integrated, unverified.
- Let retained Replay loads use the original frontend game-start dispatch.
  The prior factory admitted quickplay only, rejecting unchanged career/multiplayer
  selections in real saved state. The normal loading/roster owners now receive
  those selections. Separate alternate-mode guards remain intact. Unverified.
- Draw the real selected Human, Computer, actor and Mission roster in original
  pass order. The prior native renderer rejected every non-Human roster, including
  valid disabled/loading actors. Native anger icons, single-Human pulse eligibility
  and actual override collision bounds now back those variants. Integrated and
  independently reviewed; runtime verification remains open.
- Release queued patch-model loans after their actual successful command finishes.
  Previously they survived until command-tree disposal and could block World
  shutdown after drawing completed. Failed/unexecuted commands retain real loans;
  normal frame/drain order and GPU ownership stay intact. Integrated, unverified.
- Retire current, queued and partially constructed process states through their
  actual typed cleanup. Frontend unload releases its scene, palette and audio;
  AltFrontend uses its genuine destructor. Real workers must finish first, and
  consumed errors survive later waits. Title entry now shares this native owner;
  an initialized alternate frontend is no longer refused solely by publication.
  Actual caller joins are integrated and reviewed; source is unverified.
- Preserve the first consumed cleanup error from every title state retirement.
  Previously some frontend, loading and queued-module destructors only logged
  errors after freeing their owners, allowing host cancellation to hide a real
  cleanup failure. Consumed pointers stay cleared; live owners retain their retry
  contract and existing primary/save errors keep precedence. Unverified.
- Correct the Sky queue reuse aliases and mission-list link corruption; explicitly
  approved, including their affected streaming/mission behavior.
- Normalize proven-unused serialized allocator lanes without changing meaningful
  Script identity, fields or saved-data consumers.
- Correct proven non-gameplay ownership, cleanup, audio/UI and memory-safety defects.

Existing native corrections also cover Sound resume/retirement, first-error
preservation, aliased Player fields, Replay query/Script loan retirement and typed
controller ownership. Native Replay storage now validates actual buffer/dictionary
bounds, handles empty lists and preserves owned frames if metadata retirement fails.
These source changes remain unverified until the integrated readiness checkpoint.
Each correction remains qualified only by its recorded evidence.

This is a behavior/policy summary, not a complete bug inventory or completion list.
The full original analysis is preserved in the recovery archive and baseline Git
commit. [Evidence](../Evidence.md) links the detailed records. Do not reinterpret an
old component-closure exception as permission to omit a production dependency.

- Native host window resizing previously retained failed presenter recreation but
  supplied no automatic usable previous-size restoration. The host extension now
  owns rollback through actual SDL/Vulkan cleanup and recreation, distinguishes
  explicit requests from observed resize facts and preserves operation/recovery
  errors. Startup saved-size fallback also joins partial owners before retry.
  This is port-host recovery behavior; original Xbox display/game timing is not
  changed. Source-reviewed and production-title compiled; runtime unqualified. See
  [Settings foundation](../presentation/Image%20settings.md#settings-foundation).

- The native Settings extension now stages window output changes and confirms
  them through a 15-second host-monotonic Keep/Revert flow after a real defined
  presentation. Timeout/Back restore the confirmed extent; late decisions cannot
  save rejected settings. Actual close while minimized/resizing wakes Source and
  retains native cleanup without dropping queued facts. Controller UI/source
  integrated and reviewed; production-title compiled, runtime unqualified. Original
  simulation/media timing is unchanged. See [Settings confirmation](../presentation/Video%20controls%20and%20confirmation.md#settings-confirmation-and-ui).

- Host display changes previously covered window extents only and assumed logical
  window sizes matched Vulkan drawable pixels. The native extension now validates
  actual monitor/mode tuples, observes physical drawable size and restores a prior
  mode or supported visible fallback through real cleanup. Pending fallback keeps
  its observed-event owner; successful recovery clears active error status while
  retaining earlier diagnostics. Version-1 preferences migrate only in memory until
  Keep. This requested host behavior leaves Xbox simulation/media unchanged.
  Connected source-reviewed and production-title compiled; runtime qualification
  remains open. See [Settings foundation](../presentation/Image%20settings.md#settings-foundation).

- Host presentation was fixed to FIFO. The requested VSync extension now uses
  actual surface capabilities and exact presentation modes through the existing
  confirmed transaction, including rollback and version-3 host preferences.
  Versions 1 and 2 migrate in memory with FIFO; only Keep persists changes.
  Output device-limit validation previously ran before device initialization and
  could reject first startup using zero limits. It now follows actual physical-
  device initialization and retains partial creation for cleanup on refusal.
  These host changes are source-reviewed and production-title compiled; runtime
  acceptance remains pending. Original simulation/media clocks stay unchanged. See
  [live VSync](../presentation/Video%20controls%20and%20confirmation.md#live-vsync-selection).

- The port's default renderer previously accepted only original and 2× extents,
  used an integer default-scale classification and destroyed targets before reset
  allocation. Independent render resolution now prepares replacement backing first,
  keeps both original owner slots stable, rebinds through a real Source frame
  boundary and restores prior targets on failure. Scissors, loading, capture UVs
  and stream-pause crops use actual dimensions; original 1×/2× mapping is retained.
  Both new color images and depth/stencil receive real initialization clears.
  Callback unbind and pending-clear retries retain their actual cleanup ownership.
  Version 4 keeps render extent separate from output and migrates v1–v3 in memory.
  Source-reviewed and production-title compiled; runtime acceptance remains pending. No game clock
  or wider projection changes. See [render resolution](../presentation/Resolution%20and%20widescreen%20layout.md#independent-render-resolution).

- The renderer previously guarded default targets to 4:3 and UI placement assumed
  a fixed canvas. Explicit 16:10/16:9 projection, queued layout roles, adaptive HUD
  and original-aspect movie bars are integrated. Saved-resolution startup required
  genuine acknowledged-frame retirement while the resize gate is active. Independent root anchoring separated authored UI compositions. The repair keeps
  those compositions coherent and replaces the oversized confirmation-skin Video page
  with native Options
  artwork and owned rows/focus/footer, corrects swapped direction slots and retains
  render-height intent across aspect cycling. Shared gradients and the animated PDA
  backdrop/frame receive full-width coverage. Per-view tint covers the actual frame.
  Revert/timeout now publish the verified restored edited values; previously rejected
  choices could remain displayed. The rebuilt page has real 1080p navigation,
  render-change/timeout and subsequent no-change Keep/Back/reopen evidence. Final captures
  verify full-width title/character fades and repaired settled PDA background/frame;
  ordinary close passed. These finite results do not establish whole-UI acceptance. Broader mode/failure/split/Replay/movie variants remain
  open. Original simulation/media clocks are unchanged. See
  [widescreen layout](../presentation/Resolution%20and%20widescreen%20layout.md#widescreen-layout).

- The course-position indicator retained its original viewport while rank and speed
  moved to widescreen anchors. It now consumes the adapted draw scope and updates
  its complete shared geometry; wide single-player spacing is compacted. Existing
  disabled/reset behavior, font ownership and course-state history remain intact.
  Source review, production-title compilation and finite 1080p alignment/ordinary
  close passed. Broader variants remain open in [HUD layout](../presentation/HUD%20and%20frontend.md#widescreen-course-indicator).

The owner reports that entering fullscreen restored progress after the latest
windowed stall, and requests MSAA reintegration. This supports a presentation or
resize dependency; visible tiling is not established as its cause. The same stalls
occurred with the prior successful executable and AA Off. Saved low CPU/GPU
activity and close-time cancellation do not identify the initiating blocker.

The source-resize wait cycle has an isolated repair: already-admitted display
work can complete while the resize gate is held, without admitting new work.
Sustained restore waits log their real phase and state. MSAA reintegration retains
both changes; source review and optimized Debug production compilation passed. No new
agent game run is authorized. The owner confirms the final Snow Jam ice tunnel slowdown is resolved.
The [Career finish](../gameplay/Gameplay%20status.md#career-results) reached standings. MSAA runtime acceptance and windowed stalls remain separate checks. See
[presentation](../presentation/Anti-aliasing.md#anti-aliasing).

The optional simulation profiler used the updates-since-draw counter for periodic
logging, although scene drawing resets that counter. Normal gameplay therefore
could emit no periodic stage rows. Sampling now uses the existing monotonic clock
once a second, retaining slow/error rows and actual call completion. The fix is
source-reviewed, production-title compiled and its emission was exercised in the
subsequent requested frame time-series capture. It changes diagnostics only. See [timing](../presentation/Rendering%20performance%20and%20budgets.md#optional-detailed-timing).
