# Port backlog

Foreseen work beyond the current [work checklist](Work%20checklist.md).
**Partial** means existing native work needs completion; **Blocked** names an
unresolved input/backing requirement; **Open** means queued. No parent service is
accepted from a narrow component result. Item IDs remain stable.

## Native dependencies and content

These can become immediate dependencies of Replay, normal title entry or the
full event loop. Follow the complete native contract when that happens.

- [ ] D1 — **Partial:** Script channel/task ownership, blending, interruption/skip, scenarios, builtins, seeks, reset, animation consumers, all 18 DJ speech pulses (0–17 + no-ops) and full Script music pulse playlist dispatch (source-reviewed and production-title compiled; runtime acceptance open).
- [ ] D2 — **Partial:** active World Script, nonempty missions, authored triggers, transport streaming and dependent Sound behavior. Trace [player queries 16 and 17](Implementation%20gaps.md#conditional-differences) to original callers and statistic writers. Career challenge gates read the live game mode and retain queued prompts on registration failure. Check paired prompts and event gates beyond Snow Jam and Metro-City under T7f5 in the [checklist](Work%20checklist.md).
- [ ] D3 — **Blocked:** establish an authentic class 3 Script-camera input for qualification; its native constructor, producer binding, frame/reset, mixed pose and lifetime consumers are now integrated, unverified.
- [ ] D4 — **Blocked:** genuine initialized first-use capture pixels, original capture order, GPU ownership and playback-dependent consumers. Check producers beyond the [scanned scripts](Implementation%20gaps.md#other-evidence-and-limits). Qualify [streaming pause cleanup](behavior/Racing%20and%20Replay%20fixes.md#streaming-pause-capture) on capture failure.
- [ ] D5 — **Blocked:** establish the unresolved original allocation/read and adjacent backing from historical scope 2.1.3.45; retain settled evidence and guards.
- [ ] D6 — **Partial:** renderer/World lighting, geometry/category/stream publication, materials, pose/skinning, raster/numeric branches and queued-reader retirement. Require draw or loader evidence for [unreferenced shaders](Implementation%20gaps.md#shader-coverage) and disk patch files. Confirm drain ownership across both command banks and preserved roots before World retirement; the current readiness query checks one parity bank, without establishing a cause for observed transient waits. Same-window native resizing is source-reviewed and production-title compiled; runtime qualification remains open and an internal-frame capture is still needed to separate rendering from fractional presentation sampling. Common Avalanche tint resolution now covers actual model callers and retained clone ancestry in reviewed, production-title compiled source; runtime variants remain T7g7. Final visual terrain detail now connects the existing deferred worker with retained patch/cache loans and explicit cancellation; production compilation and twelve isolated CPU loan cases passed, while actual command execution and runtime/visual parity remain T7g9. World textures/foliage, occlusion, chase camera and trick-boost shading have scoped evidence; whole-screen tiling, seams and ramp joins remain open; [gameplay status](gameplay/Gameplay%20status.md) defines the current development boundary.
- [ ] D7 — **Partial:** remaining Player initial/submode producers, trail/wake/shadow and other effects, spatial consumers and full construction/reset/destruction. The controlled Snow Jam evidence run reached an unsupported second physics phase while airborne; identify its actual child refusal before changing admission. Typed cancellation and its missing child backing are integrated; full real-caller qualification remains open. Frame cancellation must join actual nearby-query and Sound ownership before reuse; see [riders/world](gameplay/Riders%20and%20world.md).
- [ ] D8 — **Partial:** remaining World objects, actor/controller families, Mission runtime maps and course/resource ownership through production callers. Secondary curve graphs remain guarded: all 141 supplied retail curve resources have zero secondary, while the original nonzero branch requires unresolved nested pointer backing rather than the existing model-relative decoder.
- [ ] D9 — **Partial:** complete spatial/player/camera audio, speech, pause, sends, pitch, music (including full Script music pulse playlist dispatch and stream-monitor pending reset, source-reviewed and production-title compiled; runtime acceptance open), real output timing and retirement beyond accepted components. The Metro City loop-pointer correction remains unqualified. All three Career soundtracks and skips passed on Linux. Check earned-pass transitions and Career speech under T7f and T7h10 in the [checklist](Work%20checklist.md).
- [ ] D10 — **Partial:** movie/playback scene, controller, file and bitstream producers; natural completion, skip, clock and audio/video synchronization.
- [ ] D11 — **Partial:** remaining file/provider/async operations, device mappings/configuration and input ownership through actual game consumers. [Controller input](input/Controller%20input.md) now integrates capability/output and typed device retirement through all native consumers; full runtime lifecycle qualification remains open.
- [ ] D11a — Check [bumper punches](behavior/Input%20and%20pause%20fixes.md#held-punches) on Pro in play and confirm handplant priority at an eligible lip with each preset.
- [ ] D12 — **Partial:** native tasks, timers and callbacks with original synchronization, cancellation and per-thread FP setup.
- [ ] D13 — **Blocked, circuit branch only:** establish authentic multiplayer-circuit screen/actions and a circuit-choice producer for remaining frontend coverage. None was recovered from the supplied build; preserve admission guards. This does not establish a blocker for normal T1 title entry. [Frontend selection](presentation/Frontend%20selection.md) records the boundary.
- [ ] D14 — Qualify the [draw, timing and audio repairs](Implementation%20gaps.md#failure-paths-and-timing) through the full renderer, menus and World transitions. Qualify [numbered saves](behavior/Save%20and%20playback%20fixes.md#numbered-replay-saves) through the menu and protect existing slots during interrupted replacement.
- [ ] D15 — **Partial.** Settings and profiles share the [save space check](behavior/Save%20and%20playback%20fixes.md#save-space-and-free-more-blocks). Qualify failed backup rotation, cancellation and retry on disposable slots. Check rejection of an initial autosave and failure while a newer checkpoint is waiting. See R6c and E6b in the [checklist](Work%20checklist.md).
- [ ] D16 — **Partial.** Trace [Snow Jam failures](Implementation%20gaps.md#snow-jam-failures) under T7k and T7k2. Identify a nonzero Xbox [high-pass cutoff](behavior/Save%20and%20playback%20fixes.md#software-voice-high-pass-filter) and check speech selection during playback. Check [State 8](Implementation%20gaps.md#audio-and-course-transitions) if a separate request path appears. Establish whether a [station load](Implementation%20gaps.md#shipped-world-records) retains a points challenge selection.
- [ ] D17 — Qualify [extended Replay loading](behavior/Save%20and%20playback%20fixes.md#extended-replay-validation) and [timed publication](replay/File%20publication%20and%20playback.md#timed-file-publication) through rejection and retry, including a busy device and a failed capture. See R6d and PC12u in the [checklist](Work%20checklist.md).
- [ ] D18 — Finish the [Ruthless challenge chain](behavior/Career%20race%20transitions.md#chained-challenges-on-ruthless) and Ridge Runner under T7f5u. Verify the final marker after reload and the award thresholds in play.

Concrete defects stay in the relevant system note. Keep raw source analysis,
receipt filenames and machine paths in ignored local context.

## Native performance

- [x] PF1 — Separate repeated target binds from genuine shadow passes and measure input queue time during [presentation on Linux](presentation/Frame%20pacing.md#shadow-submission-and-input-scheduling). See SD31 and SD32.
- [x] PF1a — Reuse [packet geometry and replace cold pages](presentation/Frame%20pacing.md#geometry-reuse-and-gpu-waits) and measure Linux SSAA behavior.
- [x] PF1b — Trace [input waits during SSAA rendering](presentation/Frame%20pacing.md#geometry-reuse-and-gpu-waits) and service queued captures during fence waits on Linux.
- [ ] PF1c — Repeat SD33 through SD37 on Deck in SD28. Compare draw waits, input, memory use and compositor timing at matching scene loads.
- [x] PF1d — Trace slow captures through the previous batch and measure [Linux input wake-up during draw waits](presentation/Frame%20pacing.md#overlap-and-controller-wake-up).
- [x] PF1e — [Combine shadow and scene submission and record late draws during earlier GPU work](presentation/Frame%20pacing.md#independent-recording-and-shadow-submission). Compare CPU and GPU timing, frame deadlines and controller requests on Linux.
- [x] PF1f — [Batch adjacent draws after sorting](host/Xbox%20dependencies%20and%20performance.md#4-batch-adjacent-text-draws) and check pixels and packet counts on Linux.
- [x] PF1g — Reduce graphics service work per packet and [compare SSAA CPU time, frame pacing and input on Linux](presentation/Frame%20pacing.md#compressed-textures-and-draw-preparation).
- [x] PF1h — [Reuse shadow targets and prepare packets while earlier draws run](presentation/Frame%20pacing.md#overlap-before-rider-shadows). Compare Linux SSAA timings at similar draw loads.
- [ ] PF1i — Measure GPU time for [model strips, terrain](presentation/Frame%20pacing.md#terrain-and-model-strip-counts), shadows and HUD during moving intros. Compare runs on Deck. Check controller request timing against the phase of the graphics fence wait.
- [x] PF1j — Preserve the local camera across [opponent recovery](behavior/Course%20entry%20and%20rider%20timing.md#opponent-recovery) when the active and embedded targets agree. Keep intentional cuts and Replay discontinuities intact.
- [ ] PF1r — Check camera continuity during capped and uncapped Metro City racing. Snow Jam covered opponent board detachment. Trace any remaining regular scene fallback using [frame diagnostics](presentation/Frame%20time%20analysis.md#frame-time-series-capture).
- [x] PF1s — Match [input rows to presented poses](presentation/Frame%20pacing.md#input-to-rider-pose) across separate 120 and 144 FPS runs at 90 Hz physics.
- [ ] PF1v — Check [gamepad sampling](presentation/Frame%20pacing.md#gamepad-sampling) with physical wired and wireless pads on Linux, Windows and SteamOS. Measure polling gaps during GPU stalls and power impact.
- [x] PF1u — [Chase camera pacing](presentation/Frame%20pacing.md#chase-camera-between-updates) at 144 FPS on Snow Jam. Compared starts, completed pose pairs, frame spacing and input age.
- [ ] PF1w — Check chase orientation and camera clearance against steep turns and close scenery. Check [chase camera clearance](presentation/Frame%20pacing.md#returning-to-a-published-camera) over the low line through segment 35 on Snow Jam. Compare latency across more starts and GPU loads.
- [x] PF1x — [Reserved draw time](presentation/Frame%20pacing.md#scheduling-draws-before-presentation) from presentation feedback. Verified capped and uncapped live play on Linux at 90 Hz.
- [x] PF1y — Measured [submission gaps and command bank timing](presentation/Frame%20pacing.md#uncapped-gpu-gaps-and-input-timing) with GPU timestamps. Joined the sampled late draws and reduced uncapped pose delay.
- [ ] PF1z — After PF1k, isolate resources for preparing the main scene during the earlier GPU work. Measure the gap after that work retires, pose latency and graphics engine use. Keep visibility reads ordered and avoid another queued frame.
- [ ] PF1k — Audit lifetime of descriptors, uniform and geometry ranges for large secondary command buffers. Keep the early scene split out after the [GPU memory fault](presentation/Frame%20pacing.md#snow-jam-opening-sequence).
- [x] PF1l — Trace [gate lighting](presentation/Frame%20pacing.md#snow-jam-gate-lighting-and-scenery-clipping) and verify scenery clipping against passing samples.
- [ ] PF1m — [Measure fragment work](presentation/Lighting%20modernization.md#1-measure-work-by-material-and-state-implemented) on sky, scenery, projections and beams. Isolate alpha and depth costs before changing shading.
- [ ] PF1n — Compare [specialized forward shading](presentation/Lighting%20modernization.md#2-specialize-the-existing-forward-renderer-implemented) and optional SSAA beam shading rates against the reference. Keep approximate paths experimental pending image and timing review.
- [ ] PF1o — Profile [lighting uploads and projected surfaces](presentation/Lighting%20modernization.md#4-reduce-repeated-scenery-work-where-measurements-justify-it) before changing uniform storage or receiver bounds.
- [ ] PF1p — Measure repeated [terrain index scans](../../src/game/rendering/commands/draw_builders.c) and [route lookups](../../src/game/physics/routes/track_data.c) in a six-rider race. Check immutable index bounds at grid creation and preserve route arithmetic order.
- [ ] PF1q — Check [boost pickup timing](behavior/Course%20entry%20and%20rider%20timing.md#boost-pickups) on the affected course. Distinguish first-use rendering costs and actual display stalls from uneven pose sampling.
- [x] PF2 — [Remove local preview work and artificial save delays](host/Xbox%20dependencies%20and%20performance.md#storage-and-loading). Check duplicate detection, cancellation, recovery and slot navigation.
- [x] PF2a — Use host allocation units for [local space estimates](behavior/Save%20and%20playback%20fixes.md#save-space-and-free-more-blocks) and stage backups with fast copies and a buffered fallback.
- [ ] PF2b — Time full profiles, large Replay copies and directory scans on different filesystems. Check actual low-space recovery and Windows cluster reporting.
- [x] PF3 — Index BIGF records in first-match order and batch local Replay reads with validation before restore.
- [x] PF3a — Sample block textures directly and compare fallback decoding, alpha, mip tails and updates on Linux.
- [ ] PF3b — Measure archive lookup, Replay waits and texture streaming during course loading. Check native and fallback sampling on more GPUs.
- [x] PF4a — Reuse text storage and calendar conversions. Check multiline labels and the Linux title and event screens.
- [ ] PF4 — Review [remaining console prompts](host/Xbox%20dependencies%20and%20performance.md#visible-remnants-and-compatibility) and profile text updates with both controller presets and supported languages.

## Native installation

- **Open** — Check [career saves](behavior/Save%20and%20playback%20fixes.md#career-autosave-and-manual-slots) on Windows and SteamOS, including slow removable storage, shutdown during a write, a full volume and backup recovery. Check the new storage labels in each menu language.

Follow the [installation checklist](Work%20checklist.md#native-installation). Keep private data outside the build sources. Track signed save migration, package upgrades, multi-machine saves, controller editing, platform packaging and device qualification.

## Native PC presentation

- [ ] P1 — **Partial:** native Settings → Video integrates display/window/refresh/VSync, independent render resolution, explicit aspect layouts, Image Quality, terrain World Detail and scoped desktop input. Version-10 Keep-only preferences migrate v1–v7 with AA Off and preserve valid v8–v9 choices; live 15-second Apply/Keep/Revert and recovery have implementation backing. Named components passed independent review and production-title compilation; configuration, terrain numeric/reference and desktop queue/mapping checks have scoped evidence. Prior finite 1080p menu/HUD/movie-bar/controller/render-timeout evidence retains its baseline limits. SSAA now has physical target/factor recovery, immutable output filtering and full-source loading-result backing; production-title/shader compilation and scoped CPU resolve/preference/large-queue ownership checks passed. FXAA/SMAA scene-before-UI filters now have native capture/Replay and cache/fence ownership; production-title/shader compilation and isolated configuration/capability/comparator checks passed. MSAA 2×/4× is reintegrated, source-reviewed and production-title/shader compiled after the owner reports entering fullscreen resolved the latest windowed stall; unchanged CPU objects retain the prior 34-case pass. The display-drain repair and restore-phase diagnostics are retained. Actual MSAA GPU/lifecycle/performance and remaining windowed stalls are unqualified. New quality, terrain and desktop behavior still needs actual GPU/input/visual/lifecycle qualification. Object LOD, residency-backed render distance, MSAA, broader keyboard/mouse, translations, Auto/ultrawide, timing adaptation and broader runtime coverage remain open. [Video plan](Development%20plan.md#pc-video-settings-and-widescreen), [checklist](Work%20checklist.md#4-pc-video-settings-and-widescreen) and [presentation](presentation/Graphics%20presentation.md) own design, delivery scope and implementation evidence. Sky appearance remains open after the [static composition audit](presentation/Render%20resolution%20and%20sky.md#sky-composition); exported texture pieces alone do not establish a renderer defect.

- [ ] P2 — **Partial.** [Remix v0](host/Native%20installation.md#remix-v0) loads
  [UI atlases](presentation/HUD%20and%20frontend.md#original-ui-texture-exports), fonts
  and skies at launch. Review the generated title, proposals and alternate
  Toys and Glass designs. Compare both styles on desktop and Deck. Check repeated
  transitions, SU coverage, edge filtering, sky joins, memory and retirement.
  Review the short course card between fades on fast loads. Check full-frame
  fades at 4:3 and 16:10 and [flag motion](behavior/Scene%20and%20menu%20fixes.md#start-gate-flags)
  in split-screen, across courses and after Replay restore.
  Check long translated [button prompts](presentation/HUD%20and%20frontend.md#widescreen-menus)
  and footer edges at 4:3 and 16:10. Check six pause actions and revisit
  the five-action Snow Jam layout at 1920 × 1080 after the
  [seven-action spacing change](behavior/Presentation%20and%20audio%20fixes.md#remix-presentation). Check split-screen
  camera labels and Classic fallback.
  Add live switching with confirmed
  persistence and recovery.

### Classic and Remix interface styles

- [ ] P2a — Add **Classic / Remix** under **Settings → Video → Interface Style**.
  Classic always uses original UI and HUD assets, even with a Remix pack installed.
  Remix uses the pack and keeps originals for uncovered items. Switch live,
  revert on failure and persist the confirmed choice independently of resolution
  and graphics quality.
- [ ] P2b — **Deferred.** Revisit vector rendering and offline SVG/TTF/OTF
  conversion to multi-channel signed distance field (MSDF) atlases separately
  from the initial Remix release.
- [ ] P2c — **Partial.** Qualify prebuilt 4× PNG sheets and assess 8× for fonts, menus and HUD.
  Match each sheet to its original atlas. Scale both axes, including padding
  and transparent margins, keeping glyphs and sprites in the same relative
  positions. Preserve logical font metrics, UVs, tint, clipping and animation.
  Cache sheets in Vulkan, retain draw batching and avoid per-frame uploads or
  extra GPU waits. Retire old sheets after their last GPU use.
- [ ] P2d — Prioritize frame time and texture memory. Start with 4× and compare
  8× where it visibly improves detail. Profile against Classic in matched menus
  and races at 1080p and 4K with 144–240 FPS limits. Measure CPU and GPU cost,
  median and p99 frame times, draw calls, peak texture memory and switch latency.
  Keep the provisional target below 0.1 ms of added median frame time with no
  new stutter.

## Windows release

Follow the [implementation checklist](Work%20checklist.md#windows-deployment)
and [acceptance order](host/Windows%20deployment.md#acceptance-order).

- [ ] WL1 — **Partial.** The [pinned cross build](../../dependencies.lock.json) links the full title with WASAPI and shared FFmpeg. Reproduce on native Windows, check worker stacks and scheduling, and qualify [lifecycle and monitoring](host/Windows%20deployment.md#resource-monitoring) on hardware under L1.
- [ ] WL1a — **Deferred by owner.** Revisit the separate legacy multi-file startup after standard disc and package deployment. Preserve authentication, optional keys and signed directory ownership.
- [ ] WL2 — **Partial.** The [preview and diagnostics ZIPs](host/Windows%20deployment.md#distribution) passed extracted checks under Wine. Review dependencies and source obligations. Check standard-user installation, upgrade, rollback and removal with disposable data under L2 and L3.
- [ ] WL2a — Qualify interactive WiX installation and upgrade, ISO selection, cancellation and portable updates on Windows. The silent native upgrade passed with the desktop shortcut off. Investigate the v0.3.8 EXE detection separately and keep that installer blocked.
- [ ] WL3 — Establish the supported Windows, GPU driver, display, audio and controller combinations on real hardware. Record unresolved shared game failures separately under Q1–Q8.

## Whole-port qualification

All of these remain open. Review implementation first; verify substantial complete
components afterward. Coverage must include required modes, courses, characters,
actor families and one/two-player paths supported by the target game.

- [ ] Q1 — **Open:** complete mode/course/frontend coverage through actual title entry, gameplay, transitions, failures and reuse.
- [ ] Q2 — **Open:** native calls and ABI with no software Xbox register/stack/dispatch execution layer.
- [ ] Q3 — **Open:** native pointers/layouts with packed references decoded only at I/O boundaries; no runtime address arena or facade.
- [ ] Q4 — **Open:** direct native ownership, correct bounds and complete lifetime/cancellation behavior across services.
- [ ] Q5 — **Open:** one native FP policy per thread, preserving required arithmetic widths/order/rounding without a guest FP machine.
- [ ] Q6 — **Open:** every required typed service and caller preserves actual effects, errors and retirement.
- [ ] Q7 — **Open:** retire compatibility/guards only after their complete native backing and consumers exist.
- [ ] Q8 — **Open:** sustained stability and measured rendering, audio and movie timing against original behavior. Controlled Metro profiling confirms the first draw-cap fix at about 59.9 FPS and identifies late lens-flare query serialization. Ordered query batching is integrated/reviewed and the owner reports the drop seems fixed; a post-batching time series and broader performance acceptance remain open. Source/API time series, renderer/loop/image/cache attribution, MangoHud and process/DRM evidence are retained. Exact GPU-content mapping and broader sustained memory acceptance remain open; the owner proposes a provisional 2 GB RAM target. See [performance evidence](presentation/Frame%20time%20analysis.md#metro-city-performance-evidence) and [resources](presentation/Rendering%20performance%20and%20budgets.md#resource-use-and-budgets).

The [implementation gap audit](Implementation%20gaps.md) distinguishes native coverage, conditional branches and outstanding runtime checks.

## Repository organization

- [x] ORG1 — Group the [title source list](../../cmake/NativeTitleSources.cmake) by subsystem. See [build verification](Work%20checklist.md#baseline-and-integration).
- [x] ORG2 — Separate the [group audio harness](../../tests/native/audio/test_group_audio.c) by responsibility. Keep stateful probes with the fixture owner and compile independent sound checks separately.
- [x] ORG3 — The [integration checklist](Work%20checklist.md#baseline-and-integration) tracks retired modules. The audio scan found an unused output mode conversion and an obsolete synchronous MIDI shutdown path. Retain the 23 remaining uncalled operations with distinct behavior until their owners resolve voice and graph controls, codec variants, shutdown, world banks and triggers, speech, sequence callbacks and [Replay exit](replay/Replay%20UI.md#ownership-and-return). All 44 project data symbols visible across Linux objects had references or linked consumers. The review covers platform sources, callback registrations and tracked offline tools. Native Windows qualification remains open.
- [x] ORG4 — Move game files into [subsystem directories](Architecture.md#code-map) and drop the redundant filename prefix. Keep [naming guidance](../repository-layout.md#source-names) and the Windows handoff current.
- [x] ORG5 — Consolidate the [root build](../build.md), sources, tests, scripts and packaging. Nest the vault under docs and update the [Windows handoff](../next-agent-handoff.md#windows-deployment).
- [x] ORG6 — Organize [platform and subsystem paths](Architecture.md#code-map) and verify the [combined Linux build](Work%20checklist.md#baseline-and-integration). The 69 shaders and generated header matched.
- [x] ORG7 — Separate profile and Replay services, course restart and lifecycle checks. See [ownership](Architecture.md#code-map) and [build verification](Work%20checklist.md#baseline-and-integration).
- [x] ORG8 — Group [system notes](Home.md) in the vault and split graphics, timing, Replay and behavior references. Keep the existing scope and evidence with each section.
- [x] ORG9 — Group the remaining 982 files under scene, rendering, physics, grid, services and scripts. See the [source map](Architecture.md#code-map).
- [x] ORG10 — Both [source check jobs](../build.md#continuous-integration) passed in GitHub Actions without private inputs.

## Release preparation

- [ ] L1 — **Partial.** Check reproducibility of [installer CI artifacts](../build.md#continuous-integration) across clean runners and local builds. Reconcile the Vulkan driver and library versions with the recorded host before claiming a reproducible build. Preserve the original evidence.
- [ ] L2a — Verify [Setup updates](host/Native%20installation.md#update-setup) on native Windows and SteamOS Desktop Mode. Check reopening, read-only folders, interrupted downloads and Windows file locks.
- [ ] L2 — **Partial.** [Portable updates](host/Native%20installation.md#update-an-existing-game) preserve player files and artwork under the instance lock. Check interrupted upgrades on native Windows and SteamOS. Plan separate media repair, removal of obsolete runtime files and optional artwork changes.
- [ ] L3 — **Open.** Review signing and supported configurations. Keep public downloads Classic only and retain dependency notices. Resolve which artwork must be generated locally from player media.
- [ ] L6 — **Partial.** [Snow Jam on Deck](presentation/Frame%20pacing.md#steam-deck-snow-jam) misses refresh deadlines at the start with power headroom. The [local comparison](presentation/Frame%20pacing.md#local-gamescope-comparison) held 90 FPS. Follow SD28 on Deck with the Gamescope Vulkan layer on and off at matched settings. Check [course entry and pacing](Work%20checklist.md#steam-deck-reliability) across the countdown handoff, short Career transition and connected routes with an earned profile.
- [ ] L6a — Check [Lodge returns](behavior/Course%20entry%20and%20rider%20timing.md#career-profiles-in-the-lodge) and keyboard focus on Deck with an existing Career save. If the radio drops out, compare the course audio profile with the audible output.
- [ ] L6b — Qualify the [career race after Metro-City](behavior/Course%20entry%20and%20rider%20timing.md#career-race-after-metro-city) on Deck with fresh progress and a previously earned rival medal. Verify the timed race survives reload and course transitions.
- [ ] L6b1 — Compare [Next Heat and Restart](behavior/Career%20race%20transitions.md) after narrow finishes on both physics rates. Confirm voice retirement and close during the handoff.
- [ ] L6b2 — Verify [connected travel during Replay checkpoint capture](behavior/Career%20race%20transitions.md#timed-peak-1-race) in a live timed race. Keep the course entry history with any failure.
- [ ] L6c — Check [trophy and award ownership](behavior/Course%20entry%20and%20rider%20timing.md#trophy-and-award-ownership) with an earned Exploration trophy, two riders near perfect completion and distinct Peak 1 and Peak 2 notices.
- [ ] L6d — Verify [local crash reports](behavior/Course%20entry%20and%20rider%20timing.md#local-crash-reports) on Windows with a disposable process and matching symbols.
- [ ] L6e — Check [career invitations](behavior/Course%20entry%20and%20rider%20timing.md#rival-invitations-and-the-inbox) after an immediate rival win and after reaching another peak via earnings. Open and delete the newest repeated subject and verify the older copy after reload.
- [x] L7 — Keep [Launch Time results](behavior/Course%20entry%20and%20rider%20timing.md#launch-time-results) active across Replay wraps and finish cleanup on window close.
- [ ] L8 — Check [spin recovery](behavior/Racing%20and%20Replay%20fixes.md#spin-recovery-and-rider-stutter) and [switch landings](behavior/Racing%20and%20Replay%20fixes.md#sideways-slide-at-touchdown) on Deck at both rates and compare [chained Über tricks](behavior/Racing%20and%20Replay%20fixes.md#chained-uber-tricks) on Pro and on a physical controller. Capture the inputs if a rider reverses abruptly.
- [ ] L8a — Check [moving scenery](gameplay/Gameplay%20frames.md#moving-scenery) on Deck across courses, including props with multiple parts and props that use separate draw paths.
- [ ] L5 — Test Linux setup with the stock SteamOS client. Confirm the optional shortcut appears in Gaming Mode, launches the portable game with Steam Input and survives a client restart.
- [ ] L4 — Qualify [course timing](gameplay/Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics) with the owner's runs at original and higher settings. Verify rider draws through board separation and recovery, including delayed views and particles. Confirm wide loading on Snow Jam and Metro City. Compare [graphics queue timing](presentation/Frame%20pacing.md#air-motion-and-vulkan-pacing), visibility waits and actual 4K render cost at 144 and 240 FPS. Match [Snow Jam with SSAA](presentation/Frame%20pacing.md#snow-jam-at-1080p-with-ssaa) on Deck with isolated controller input and separate game and board GPU activity. Trace moving actor exits on the [second race](behavior/Racing%20and%20Replay%20fixes.md#leaving-a-moving-object-at-90-hz) and compare [1080p submission costs](presentation/Frame%20pacing.md#racing-at-a-400-fps-limit) on the same course. Identify the camera at the [Snow Jam Replay trigger](behavior/Racing%20and%20Replay%20fixes.md#snow-jam-automatic-replay-camera) and [90 Hz flight](behavior/Racing%20and%20Replay%20fixes.md#three-step-disturbance-in-flight). Verify the [four chase cameras used by course triggers](Implementation%20gaps.md#replay-cameras) and trace other selections to their callers. Check [Xbox fade records](replay/Replay%20actors.md#original-fade-records) through re-save and reload. Check camera stability and immediate restart after countdown and during riding. Compare accepted frame rates in menus and races with the selected limit, including display rollback. Measure [draw costs](presentation/Frame%20pacing.md#high-refresh-draw-costs) and upload volume on comparable courses, separating presentation waits. Verify [rider shadows](behavior/Scene%20and%20menu%20fixes.md#missing-rider-shadows) from a distance and on high jumps, including terrain below bridges. Check [light occlusion](presentation/Render%20snapshots%20and%20scene%20costs.md#light-visibility) behind scenery at multiple resolutions. Compare [intro and countdown](presentation/Render%20snapshots%20and%20scene%20costs.md#starting-wall-draw-cost) frame intervals, submitted vertices and terrain draws at High and Maximum detail. Inspect pause positioning, reset and paused countdown shutdown. Compare paused overlay captures with extra submissions, check HUD clearance, and confirm the [circuit finish](behavior/Racing%20and%20Replay%20fixes.md#circuit-finish-and-automatic-replay) plays through and returns cleanly. Check other courses after [Next Event](behavior/Racing%20and%20Replay%20fixes.md#next-event-during-results-playback), airborne motion through spin releases and landings, and the [144 FPS profile](presentation/Frame%20pacing.md#air-motion-and-vulkan-pacing) with the external cap disabled. Compare actual source dimensions, queue depth, board turns, missed deadlines and GPU waits across consecutive races. Check AI and Mission changes, contacts and trajectories, timed Replay import and rollback, and [widescreen menus](presentation/HUD%20and%20frontend.md#widescreen-menus) at 16:10 including compositor recovery. Keep original Xbox formats and the 2–6 MiB native Replay size guideline. See PC10–PC14, P1 for display refresh and T7n for performance.

This is a maintained backlog, not a claim that all missing work is already known.
Add discoveries here or to the active checklist, link dependencies and commit updates.

## Observed frontend presentation

- [ ] Check [Lodge purchases](behavior/Course%20entry%20and%20rider%20timing.md#lodge-purchases-after-restart)
  and Session restarts at 60 Hz on Deck using a copy of a Career save.
  Check 16:9 purchase, overwrite and Options dialogs on Windows.
- [ ] Check [Transport and Single Event](behavior/Presentation%20and%20audio%20fixes.md#transport-and-single-event-navigation) on Deck and Windows, including
  the [post-event map](behavior/Presentation%20and%20audio%20fixes.md#single-event-results-and-settings). Verify B on Save Records and the occupied slot prompts
  with Steam Input and at 16:9 on Windows. Compare a peak at the exact earnings goal with the
  summary, then switch from platinum Freeride goals to an unfinished peak.
- [ ] Check camera clearance approaching the Launch Time finish along the edge of
  the course. Foliage crossed the center of Mid-cam for roughly 0.4 seconds
  on a saved 90 Hz run. A second live run took a different line and cleared it.
  Web-cam also lost sight of the rider behind trees near the Launch Time
  tunnel at 60 Hz. Compare both lines on Xbox before changing the camera.
- [ ] Check [Replay finish and skip controls](replay/Seek%20and%20recovery.md#skipping-between-checkpoints)
  on Deck and Windows and with an original Xbox recording. Check
  [shutdown](replay/Replay%20UI.md#exiting-at-the-finish) during the transition
  to results and at standings with the game running.
- [ ] Check [playlist editing](behavior/Presentation%20and%20audio%20fixes.md#career-purchases-and-playlist-navigation) on Deck. Listen for song previews,
  resume playback after Back and check the No DJ mix. Verify [both Lodge exits](behavior/Presentation%20and%20audio%20fixes.md#declining-the-lodge)
  at 1280×800 with Steam Input.
- [ ] Check [Ubertrick Setup](input/Controller%20mappings.md#ubertrick-setup)
  with Steam Input on Deck. Compare both preset prompts with actual grabs
  and check trigger labels in other supported languages where available.
- [ ] Check the [Message Center](presentation/HUD%20and%20frontend.md#message-center)
  on Deck with earned messages. Check long subjects and the three footer
  prompts without deleting any messages.
- [x] Correct shared Peak/Mode/Event panel visibility through actual context-owned
  screen lookup; normal title forward/back/reopen navigation renders separate panels.
  Gameplay-map info/confirmation qualification stays with the gameplay checkpoint.
