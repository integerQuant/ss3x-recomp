# Gameplay status

The character-selection frontier is cleared. Normal Single Event → Zoe → Snow Jam
loads the native GameModule and races with six riders. Through Phase 3 Runs 07–10,
WorldAudio (`T7m`), WScript `id=77`, Snow Jam Pause → Restart (`E4d2`), world
textures/foliage (`T7g`), and player occlusion (`T7g`) have been verified, and
initial in-game framerate improved from `<1 fps` to `20–30 fps`. Both Runs 09 and
10 stopped deterministically on `WSCRIPT_NATIVE_STOP id=73 error=95` (`ENOTSUP`)
in `effects_1` (`bucket=1`, `state=4`). The frontend UI alpha-blending
regression seen in Runs 09–10 has been fixed and verified via virtual-gamepad
captures through Main Menu and Select Character. Source fixes for `id=73`
(`T7o`), disappearing ground patches (`T7g`), inverted camera-hold threshold
(`T7g`), and progressive FPS drop / slow loading (`T7n`) are now **implemented
and source-reviewed (uncompiled/unverified per owner's no-build/no-run
directive)**; Career post-skip gameplay (`T7f`), Pause Competition Restart /
Quit-Return (`E4d2`), and runtime verification of this batch remain open.

## Evidence and limits

| Path | Established behavior | Remaining failure |
| --- | --- | --- |
| Earlier normal Single Event | Owner confirmed brief responsive play and NPC models. | Native `EINVAL` had no recorded child owner. |
| Resumed integrated Single Event | Real frontend, course load, intro skip and countdown execute the integrated frame batch. | `EINVAL` was captured in PlayerManager wake emission. |
| Same route with the wake production join repaired | Race timer advanced and HUD showed 34 MPH; steering and jump input were delivered through real uinput. | Presentation returned graphics `STATE`; retirement completed preserving the Source error. The original MAIN cause was not printed. |
| Essential MAIN-cause capture after lifetime repairs | Brief Snow Jam racing recurs; completed error retirement follows. | First MAIN failure is native-window `INPUT`; Source presentation `STATE` is secondary. Motorless rumble and disconnect lifetime repairs are in source. |
| Controller/lifetime qualification | Captured racing at 40 seconds, 21% progress, 46 MPH and second place; Pause opens. | Later Player input processing returns `ENOTSUP`. World retirement waits with `EAGAIN` then completes; frontend return is unqualified. |
| Pause/restart qualification | Normal Snow Jam races, opens Pause and resumes: captures advance from timer10/course5% to timer13/course7%. | Confirmed Restart returns UI `ENOTSUP` in actual gameplay State4; retirement reports operation95/cleanup0. Quit and reentry were not reached. |
| Latest manual normal run (pre-Phase 3) | Owner reports Snow Jam racing with increasing choppiness before stopping. | WorldAudio property77 has definition kind4; the unsupported-kind guard returns `ENOTSUP` and aborts scene drawing in State4. Slowdown cause remains unmeasured. |
| Phase 3 manual normal run (compiled PR #2 build) | Ran well past 50 race seconds (`tick=3955`, `renderer_frame=2498`) with zero WorldAudio or Player-input errors; jumping, recovery, scoring, D-pad and audio work cleanly. | Stopped in `PlayerManager` on unimplemented WScript native function `id=77` (`ENOTSUP`). Owner observed ~1 fps progressive slowdown near the stop, near-plane clipping/culling (player and ground vanish close to camera), plain-colored world surfaces, tree trunks without leaves, and unresponsive right-analog camera. |
| Phase 3 Run 07 manual normal run | Cleared `T7m` (WorldAudio) and WScript `id=77` (`T7o`), verified Snow Jam Pause → Restart (`E4d2`), and verified Conquer the Mountain clears roster `EBUSY` and movie-overlay `EPERM` to play `ABC1.mad` video (`4m09s`, `renderer_frame=5627`). | Framerate still degraded to `<1 fps` with slow loading (`T7n`), world occlusion/clipping and plain textures/leafless trees persisted (`T7g`), and skipping the Career intro movie hit `EFFECT_UPDATE_FAILURE` (`ENODATA`, `T7f`). |
| Phase 3 Runs 09–10 manual normal runs | Verified `T7g` world textures/foliage ("textures seemed all good") and player occlusion (player no longer disappears), and `T7n` initial framerate jump from `<1 fps` to `20–30 fps` (`1m54s` / `renderer_frame=3363` in Run 09; `2m57s` / `renderer_frame=5784` in Run 10; clean retirement `cleanup_error=0`). | Both runs hit `WSCRIPT_NATIVE_STOP id=73 error=95` (`ENOTSUP`) in `effects_1` (`bucket=1`, `state=4`). Owner reported a frontend UI visual regression (broken visually though navigable), ground beneath rider intermittently invisible (center/right of screen), camera follow feeling off, and progressive FPS drop (`20–30` → `10–15 fps` in Run 09; `5–7 fps` in Run 10). Career post-skip (`T7f`) remains unverified. |
| Frontend UI regression fix (virtual-gamepad verification) | Reverted `native_renderer_initial_raster.c` blend/depth overrides that ran after `ssx3_renderer_initialize_camera` and clobbered `SRC_ALPHA / ONE_MINUS_SRC_ALPHA` to `ONE / ZERO`; verified clean alpha-blended Title Screen, `"Checking hard disk"`, Main Menu, and Select Character (3D Zoe). | Gameplay verification of remaining `T7o` (`id=73`), `T7g` (ground patches/camera), `T7n` (progressive FPS drop), `T7f`, and `E4d2` items remains open. |
| Post-Run-10 4-item coding batch (`T7o` + `T7g` + `T7n`, source-reviewed / uncompiled) | Implemented scoped `vm_native_owner`/`vm_native_generation` binding for direct VM execution (`id=73`), fixed duplicate inverted occlusion test in `sphere_blocked()` (disappearing ground), fixed inverted 15 km/h camera-hold comparison in `ssx3_game_view_adjust_transition` (and confirmed retail has no right-analog camera orbit), and fixed batch-breaking texture binds, unconditional per-frame render capture, non-evicting 512-entry pipeline / 256-entry sampler caches (now 4096-entry 8-way LRU + `VkPipelineCache` and 512-entry LRU), O(N^2) batch effect check, and 8 KB async file chunking. | Uncompiled and unverified per owner's no-build/no-run directive; build and gameplay verification remain open. |

The observed wake and MAIN input stops did not recur in this controlled run.
Real uinput steering/jump requests were delivered; captures show changing rider
poses, course progress and score, but do not independently isolate each control's
effect. Quit selection was not established: the next capture showed resumed racing.
The later input-processing failure is distinct from the repaired MAIN input pump.
Overall process and renderer counters include menus/loading, not gameplay duration.
Physical feedback, disconnect/reconnect and complete normal shutdown remain open.

The WorldAudio property 77 / `kind4` stop (`T7m`) is now cleared at runtime. The
progressive slowdown (`T7n`) persists independently of `T7m`, degrading to ~1 fps
near `tick=3955`, and still lacks captured CPU/GPU frame-time and allocation
attribution. Owner visual feedback also narrowed `T7g` from "corrupt geometry" to
near-plane clipping/culling (player model and ground disappear close to the camera,
exposing behind geometry or void) and incomplete world textures/foliage (plain
colors, tree trunks without leaves). Right-analog camera responsiveness should
also be checked against retail behavior.

## Production source

[Frames](Gameplay%20frames.md), [CourseInput](Course%20input.md),
[terrain](Terrain%20rendering.md), [Speech](Gameplay%20speech.md),
[UI lifetime](UI%20lifetime.md) and [rider loading](Rider%20loading.md) are integrated.
The launched production title includes the wake input join, typed roster/file
retirement and special-reset/Script-cancellation repairs. Normal Single Event
startup succeeds; career and failure variants are not thereby qualified.

Later explicit reset-pending receipts and the retained MAIN graphics failure report
are integrated, reviewed and compiled in the production title. The essential capture
uses the complete snapshot/roster batch and establishes the primary input owner;
the controller qualification exercises the prior controller repairs through continued
racing. The new Player packet/AI marker and typed shutdown repairs are integrated,
independently reviewed and compiled. The subsequent Pause/restart qualification
executes this code through normal racing and resume, then stops on a separate
restart UI refusal. The later NPC frontier was not reached in that run. Physical
output and disconnect/failure variants remain unqualified.
WorldAudio kind1–4, primary/first-condition dispatch, nested CourseInput/Module
preflight admission (including steady-state `course_phase` admission), State4
competition restart, State2 Screen9 fallback, Career Heat 2/Final Heat and
Multiplayer Screen9 header selection, full 16-state finish-overlay dispatch,
non-ranked proximity ranking, challenge UI non-9 no-op, full event 0..12
challenge-return selection, complete GridActor hidden-paths/class9/disabled
binding, world-contact, fade/debris/class0 replacement, and WScript
player/mission/actor handlers are implemented, statically reviewed, and compiled
in `ssx3_native_title` with zero warnings (audits off). Phase 3 verified sustained
Zoe/Snow Jam riding past 50 seconds with `T7m` cleared; Pause restart, Career
entry, WScript native `id=77`, progressive slowdown attribution and visual
clipping/texture fixes remain open.

## Next complete responsibilities

1. Build `ssx3_native_title` and verify the uncompiled 4-item batch when builds
   and launches are re-enabled: `id=73` (`T7o`), ground occlusion and camera
   follow (`T7g`), and sustained FPS / loading speed (`T7n`).
2. Qualify Conquer the Mountain intro-skip (`T7f`), Pause Competition Restart and
   Quit/Return reentry (`E4d2`), and Metro City `id=88` Crowd2D `ERANGE` (`T7o`).

Runtime/image checks follow the [workflow](../docs/active-workflow.md). Exact
binaries, source snapshots, input receipts and captures remain in ignored local
context. Original media, installed title and actual saves are preserved.
[Replay](Replay.md), historical row 47 and enclosing gameplay items remain open.
