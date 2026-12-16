# Gameplay status

## Career results

At 90 Hz on Linux, Zoe finished fifth on Snow Jam in 3:38 and all six
riders appeared in standings. Crow's Nest reached [both qualifier heats](../behavior/Racing%20and%20Replay%20fixes.md#final-standings)
through Replay and Next Heat. Sixth place correctly stopped advancement.
Confirmed Quit offered a save, wrote a new isolated profile and returned
to Press Start. Load Game accepted the profile without changing its file.
A podium finish, earned rewards and later peak unlocks remain open.

## Consecutive Snow Jam races

Linux Single Event finished in 3:44 and 3:28 with [Next Event](../behavior/Racing%20and%20Replay%20fixes.md#next-event-during-results-playback)
between races. Both [passed the earlier stop](../behavior/Racing%20and%20Replay%20fixes.md#leaving-a-moving-object-at-90-hz).
The second finish made fifth on the records list and fourth in the race.
Save Records wrote the settings slot and returned to the records screen.

At 1080p, AA off, 90 Hz physics and a 240 FPS limit, accepted presentation
averaged 148.3 FPS over 224 full racing seconds and 149.4 FPS over 207.
The 95th percentile intervals were 10.20 and 10.09 ms. Combined clears
averaged 2.24 and 1.57 per frame. The headless compositor and frame logging
make a direct comparison with [the owner's run](../presentation/Frame%20pacing.md#racing-at-a-400-fps-limit)
unreliable. Another GPU application overlapped these races. GPU timestamps,
fence waits and per-process load were unavailable. Use the
[isolated Snow Jam measurements](../presentation/Frame%20pacing.md#snow-jam-at-1080p-with-ssaa)
for performance comparisons.

## Independent timing

With [compact mesh uploads](../presentation/Render%20snapshots%20and%20scene%20costs.md#rider-mesh-uploads)
and 90 Hz physics, the owner reported smooth play. At 3840×2160 with
2× SSAA, Vulkan accepted 144.0 FPS over 39 full racing seconds, with
a 7.07 ms 95th percentile interval and no missed deadlines in that sample.
The 8.14-second intro averaged 143.5 FPS and countdown averaged 143.7.
An extra intro view had a median 995 draws and 17,955 submitted mesh
vertices, skipping 23,352 vertices before upload. All five opponent
shadows were reused on each of 680 extra intro views. These measurements
precede the [world effects changes](../presentation/Render%20snapshots%20and%20scene%20costs.md#rider-shadow-distance).

With [opponent shadow reuse](../presentation/Render%20snapshots%20and%20scene%20costs.md#starting-wall-draw-cost),
two 90 Hz intros averaged 134.8 FPS over 5.50 seconds and 136.4 FPS over
8.56 seconds. The 95th percentile intervals were 8.75 and 8.56 ms.
Their countdowns averaged 143.1 and 143.7 FPS. A third brief intro
averaged 123.4 FPS over 0.99 seconds. The longest racing segment averaged
143.9 FPS over 108 full seconds. These measurements precede the
[rider mesh changes](../presentation/Render%20snapshots%20and%20scene%20costs.md#rider-mesh-uploads)
and [shadow correction](../behavior/Scene%20and%20menu%20fixes.md#missing-rider-shadows).

At 90 Hz physics, Maximum terrain and a 144 FPS limit, an owner run
rendered 3840×2160 with 2× SSAA. Vulkan accepted 143.8 FPS over 185
full racing seconds. The 95th percentile racing interval was 7.09 ms.
The first countdown reached 143.3 FPS and post-finish reached 143.8.
The [wall intro](../presentation/Render%20snapshots%20and%20scene%20costs.md#starting-wall-draw-cost)
averaged 126.8 over 10.17 seconds with an 8.58 ms 95th percentile
interval. The event overlay recorded 948 successful captures and
1,158 extra submissions. The Replay countdown reached 141.0 FPS.
[Next Event](../behavior/Racing%20and%20Replay%20fixes.md#next-event-during-results-playback)
failed at tick 490. These measurements precede intro shadow reuse
and the motion recovery fix.

An earlier run entered a second race after leaving Replay at tick 399,
before the [camera trigger](../behavior/Racing%20and%20Replay%20fixes.md#snow-jam-automatic-replay-camera).
It ended during a paused countdown. Presentation reported cancellation
and cleanup retained a busy owner. Check retirement on a later owner exit.

Two earlier owner runs rendered 1920×1080 with 2× SSAA on each axis
and a 144 FPS limit. Vulkan accepted 139.8 frames per second during
241 full racing seconds in the first run. Automatic Replay then stopped
at a likely [camera trigger](../behavior/Racing%20and%20Replay%20fixes.md#snow-jam-automatic-replay-camera).
The second run averaged 140.3 FPS at 60 Hz over 117 seconds and 142.4
FPS at 90 Hz over 104 seconds. It exited cleanly. The owner still saw
[airborne judder](../behavior/Racing%20and%20Replay%20fixes.md#three-step-disturbance-in-flight).
These runs precede the sampling, camera and query changes.

An earlier run passed countdown at 90 Hz with a 144 FPS limit. It completed 7,459 physics steps averaging 0.461 ms each.
Vulkan accepted 60 frames per second throughout the measured course
interval. No extra draws reached submission. The owner saw vibrating
riders and missing characters during the intro. Restart stopped in
the course reset with `EBUSY`. The [timing and restart changes](../behavior/Racing%20and%20Replay%20fixes.md#course-restart-and-frame-pacing)
need owner confirmation. The earlier [stale rider failure](../behavior/Racing%20and%20Replay%20fixes.md#stale-rider-data-during-a-race)
did not recur in this interval.

## Earlier course evidence

Normal Single Event reaches sustained Zoe/Snow Jam gameplay and the finish.
The four-part performance batch has partial runtime evidence: Snow Jam ran near
60 fps with one localized dip; Metro City entered but the owner reports much
lower framerate. Locked 60 fps across courses is not established.

Later owner-run Career and Metro City sessions have retained wrapper receipts.
Career and Single Event previously stopped at the Snow Jam finish during State 5 → State 7.
Metro City stops mid-course during a WorldAudio event voice launch. Both receipts
retain cleanup `EBUSY`. Source corrections and completed native results dependencies
are integrated and compiled in the production title. Runtime qualification remains
open below.
The owner confirms 1280×960 at 4:3 plays well: Snow Jam sustains about 60 fps
except the same localized drops, while Metro City reaches 60 in some areas but is
usually below it. Trick-boost shading is correct by owner report. Current work
prioritizes persistent square/tiling artifacts and frame drops; tricks are deferred.
The single authorized Snow Jam evidence run is complete. Normal frontend entry,
countdown and real steering reached 64% course progress in saved captures. It
stopped with `ENOTSUP` in the Player second physics phase; the selected physics
branch and child are absent from that log. Failure diagnostics now report the
branch and before/after mode/submode without changing dispatch or admission.
Retirement preserved operation95 with cleanup0. This is distinct from the earlier finish/results stop.
No further game launch is authorized.
An earlier owner launch of the compiled 2× checkpoint through the existing
wrapper exited with status zero. Its log includes three module-retirement
query releases and transient World waits; it does not establish course coverage,
performance or visual fidelity. The Career eligibility changes below were compiled
after that manual session and have no runtime acceptance yet.

WorldAudio kind1–4, WScript IDs 77/73, Snow Jam Pause Restart, world textures/foliage,
player/ground occlusion and chase-camera follow retain their earlier scoped evidence.
All 111 WScript native IDs are implemented; this is not whole-service acceptance.
See the [checklist](../Work%20checklist.md) for compiled and unqualified variants.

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
| Frontend UI regression fix (virtual-gamepad verification) | Reverted `rendering/startup/initial_raster.c` blend/depth overrides that ran after `ssx3_renderer_initialize_camera` and clobbered `SRC_ALPHA / ONE_MINUS_SRC_ALPHA` to `ONE / ZERO`; verified clean alpha-blended Title Screen, `"Checking hard disk"`, Main Menu, and Select Character (3D Zoe). | Gameplay verification of remaining `T7o` (`id=73`), `T7g` (ground patches/camera), `T7n` (progressive FPS drop), `T7f`, and `E4d2` items remains open. |
| Phase 3 Run 11b manual normal run (`T7o` + `T7g` + `T7n` verified) | Compiled and verified all four post-Run-10 fixes (`2m04s`, `renderer_frame=5172`, clean retirement `cleanup_error=0`): `id=73` cleared, ground/world occlusion and chase camera follow looked good, more world geometry rendered, and gameplay sustained **>20 fps** (up to **60 fps** in lighter areas) with no progressive FPS drop. | Stopped on `SCENE_DRAW_FAILURE error=95` (`ENOTSUP`, `owner=Sound_frame`) from `ssx3_world_audio_group_update` (`g->state != 0` crowd air-tier stub). Owner observed PS1-like mid-range geometry shifting / low quality until close. |
| Post-Run-11b batch (`T7h10` + `T7g`, compiled / unverified) | Implemented full retail crowd air-tier evaluation and MIDI cue playback in `audio/world/group.h/.c` + `SOUND_FRAME_FAILURE` logging in `audio/process/sound_process.c`; fixed terrain `edge_index()` right-edge mapping (`17/33/41/57` → `15/31/39/55`) in `rendering/renderer/grid_cache.c` and wired `ssx3_renderer_grid_set_fade()` in `rendering/frames/gameplay_lens_collect.c`; completed codebase-wide x87 FP comparison audit (no additional inverted comparisons found). | Compiled cleanly; awaiting runtime verification in next owner-approved run. |
| Course UI highlight + Metro City `id=88` + Career Freeride batch (`T7g` + `T7o` + `T7f`, compiled / unverified) | Capture run incidentally verified Conquer the Mountain `ABC1.mad` intro-skip cleared `EFFECT_UPDATE_FAILURE error=61` (`ENODATA`), advancing to State 10 → State 1 `STATE2_SCHEDULER_FAILURE error=95` (`pending=1, pending_arg=1`). Implemented retail `UIMesh::set_color` (`ssx3_ui_node_set_color` / `ssx3_ui_mesh_set_color` in `frontend/ui/object.h/.c` and `frontend/ui/mesh.h/.c`) and routed `frontend/mountain/map_ui.c` + frontend color writers through it so unselected course strips turn orange/gold instead of staying all red; fixed `ssx3_grid_object_read_quad` (`grid/objects/object_quad.c`) to index `secondary_tile` colors with `object->draw.variant` instead of `model->descriptor.first_vertex` (clearing `ERANGE` on 27 Metro City objects and 70 objects across 6 other sections); allowed State 10 → State 1 `pending_argument == 1` in `ssx3_gameplay_state_enter_one` (`gameplay/states/state_transition.c`). | Compiled cleanly; awaiting runtime verification in next owner-approved run. |
| 4-part performance batch (`T7n`, compiled / unverified) | Implemented all 4 parts targeting locked 60 fps at 640x480 before higher-resolution scaling: (1) zero-RPC 512-slot source-thread texture bind cache (`rendering/startup/graphics_owner.h/.c`, `rendering/textures/texture_table.c`, `rendering/buffers/targets.c`) + O(1) batch texture dedup (`runtime/vulkan/surface.c`); (2) 2048-draw full-frame Vulkan batching, shared `VkRenderPass` + 32-slot image-ID-keyed `VkFramebuffer` cache, single shared per-batch `VkDescriptorPool`, 128x4-way hashed sampler cache, and O(1) heap image-barrier dedup (`runtime/vulkan/runtime_draw.h/.c`, `runtime/vulkan/images.h/.c`, `runtime/vulkan/device.h`); (3) persistently-mapped bump-allocated Vulkan geometry/uniform arenas + pre-allocated batch draw structs + chunked slab packet scratch arena (`rendering/frames/frame_packet.h/.c`) + reusable patch geometry scratch buffer (`scene/patches/geometry.h/.c`, `scene/patches/draw.c`); (4) enabled `-O2` on `ssx3_vulkan_backend` in `Vulkan.cmake` under `SSX3_DEBUG_PROBE_OPTIMIZE` (previously `-O0`). | Compiled cleanly (`ssx3_native_title` and `ssx3_native_lifecycle_test`, zero new warnings); awaiting runtime verification before adding 1080p/4K scaling. |
| Phase 3 Run 12c manual normal run (`T7n` + `T7g` verified in part) | Snow Jam Single Event, full course played to the finish (`4m35s`, `renderer_frame=16334`, about 59 fps session average, no graphics/Vulkan/`Sound_frame`/WScript errors). Owner reports gameplay very smooth at about 60 fps for almost the whole course, audio very good, and a drop to the mid 30s (eyeballed) in one specific area. | Stopped right after the finish on `STATE2_SCHEDULER_FAILURE error=95` (`ENOTSUP`) at State 5 to State 7 (`pending=7`, `mode=4`, `session=1`, `replay=13`), then cleanup `EBUSY`. Open visual issues: (1) the trick-boost pickup renders the rider transparent with a purple aura on its wireframe; (2) square/tiling artifacts across the screen (later owner clarification), cause not identified; (3) an imperfect seam on some textures; (4) arrow-textured ramps show a white gap between adjacent ramp pieces. Frame pacing still needs work (one localized dip). |

The observed wake and MAIN input stops did not recur in this controlled run.
Real uinput steering/jump requests were delivered; captures show changing rider
poses, course progress and score, but do not independently isolate each control's
effect. Quit selection was not established: the next capture showed resumed racing.
The later input-processing failure is distinct from the repaired MAIN input pump.
Overall process and renderer counters include menus/loading, not gameplay duration.
Physical feedback, disconnect/reconnect and complete normal shutdown remain open.

## Current owner observations and source boundary

- All three [Career intro movies](../behavior/Presentation%20and%20audio%20fixes.md#conquer-the-mountain-intro)
  played with music and reached riding on Linux. A skipped each intro.
  The later peaks used the access-only save. With destination scripts
  reloaded on travel, the Peak 3 summit and plane were clear at 90 Hz.
- The [Career qualifiers](../behavior/Presentation%20and%20audio%20fixes.md#snow-jam-career-qualifier)
  on Snow Jam and Metro-City played their flyovers and rider introductions
  and reached racing on Linux at 90 Hz.
- The [yellow question mark above Green Station](../behavior/Course%20entry%20and%20rider%20timing.md#green-station-and-the-yellow-question-mark)
  now opens the FAQ in the Message Center. The global object uses a custom
  collision box and its own contact script. The five paired green and white
  challenge prompts use different scripts. They read the live game mode
  and keep messages queued on registration failure.
- The **trick-boost pickup** makes the rider transparent with a purple wireframe
  aura. A reversed pair of native rider-effect flags applied its special raster
  to the wrong mesh groups; their original argument order is restored. The
  speed-boost pickup and ordinary rider boost were not the reported problem.
  The owner now confirms that this pickup shades correctly; wider effect variants
  remain outside that acceptance.
- Screen artifacts are **square/tiling**; texture seams and gaps between
  arrow-textured ramp pieces remain unresolved. The owner identifies the pattern
  across the frame and especially the HUD progress arrow. The highlighted arrow
  notch and darker blocks also occur in the original BC3 atlas; this does not
  resolve the broader report. [Graphics presentation](../presentation/Video%20controls%20and%20confirmation.md#artifact-evidence)
  owns that comparison and the window-scaling capture limits. Static review found no demonstrated
  defect in presentation resizing, FIFO synchronization, texture retirement or
  default Zoe texture mip/alpha handling. Further review found no supported defect
  in world BC mip chains, terrain interpolation, material uniforms, sampler state,
  default mip bias or framebuffer submission order. Non-native window scaling preserves 4:3
  with nearest-neighbor sampling; it does not establish the cause of the squares.
- Snow Jam's first-ramp trigger starts a timer that launches six pop
  emitters in three groups. The zero-width preset needs a fixed lifetime
  gate of 2.25. Both particle producers now send the correct constants.
  The [animated shader](../presentation/Render%20snapshots%20and%20scene%20costs.md#animated-particles)
  also keeps position separate from velocity. The [burst at 7%](../behavior/Scene%20and%20menu%20fixes.md#audible-fireworks-without-a-visible-burst)
  now appears on entry and restart at both rates on Linux after restoring
  the Xbox size scale and the two authored radius fields.
- Uber animations require holding the combo by owner report. The original and
  native trick-state implementations both permit release after Uber entry and
  share the earlier held-combo entry condition. No supported latch correction
  has been found. The resolved authentic grab/Uber clips contain the expected
  entry, hold and return markers; checking selection metadata alone is insufficient
  because clip names use a separate index. The [Crow's Nest chain](../behavior/Racing%20and%20Replay%20fixes.md#chained-uber-tricks)
  passed on Default at 60 and 90 Hz with sufficient airtime.
- The finish receipts reach event 0, Replay 13, with Career session 0 or Single
  Event session 1. The former native result10-only guard is replaced with the
  original records → rewards → standings/challenge selection, actual score/unlock
  payloads, records saving and results-map event loading. Required UI activation,
  Replay stop/begin, cancellation and retirement owners are connected. See
  [Career results](#career-results) for live coverage.
- Metro City's WorldAudio failure is the looping stereo Microtalk sample in the
  Sewer bank. The port added each loop offset to its own channel; the original
  format bases both offsets on the first channel. This made the second loop
  pointer exceed the authentic bank. Correct addressing and retained failed-voice
  cleanup are integrated. The old WScript ID88 stop is absent from the receipt;
  sustained Metro City and failure retirement remain unqualified.
- Mesh decoding now reuses renderer-owned scratch and vertex subtraction
  normalization uses an equivalent integer bit scan. These remove repeated
  allocation and shader-loop work; no new frame-rate result is claimed.

Exact receipt paths, binary identity and raw owner reports are indexed in ignored
local context. No new launch was needed to recover these failures.

## Production source

[Frames](Gameplay%20frames.md), [CourseInput](../input/Course%20input.md),
[terrain](../presentation/Terrain%20rendering.md), [Speech](Gameplay%20speech.md),
[UI lifetime](../presentation/UI%20lifetime.md) and [rider loading](Rider%20loading.md) are integrated.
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
Zoe/Snow Jam riding past 50 seconds with `T7m` cleared; later owner runs establish
Career gameplay entry and Snow Jam finish reachability.
Full results, Metro City stability, visual fidelity and return remain open.

## Next complete responsibilities

The ordered [development plan](../Development%20plan.md#current-work-sequence) covers
terrain seams, window/presentation isolation,
performance and resource measurement, the second-physics failure, full event/Replay
return, and outstanding Career/audio work. The [checklist](../Work%20checklist.md)
tracks implementation and qualification separately. Uber input remains deferred.

Runtime/image checks follow the [workflow](../../active-workflow.md). Exact
binaries, source snapshots, input receipts and captures remain in ignored local
context. Original media, installed title and actual saves are preserved.
[Replay](../replay/Replay.md), historical row 47 and enclosing gameplay items remain open.
