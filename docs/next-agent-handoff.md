# Current handoff

One Main session owns the port; no Second or Third main session is active.
Bounded subagents follow [AGENTS](../AGENTS.md). PR #2 is open from
`work/worldaudio-kind4-and-restore` to `main`; all active static-closure batches
are committed and pushed directly to `work/worldaudio-kind4-and-restore` under
owner direction.
Read [workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md) and [gameplay status](../knowledge/Gameplay%20status.md).

## Proven boundary

Normal Zoe/Snow Jam now compiles cleanly with zero warnings (audits off) and runs
**well past 50 race seconds** (`tick=3955`, `renderer_frame=2498`), clearing the
WorldAudio property 77 / `kind4` stop (`T7m`) with zero WorldAudio or Player-input
errors. Owner confirmed jumping, recovery, scoring, D-pad, and audio (clean for
the low framerate) all work.
The run now stops in `PlayerManager` on unimplemented WScript native function
`id=77` (`ENOTSUP`, tracked as `T7o`).
Owner also confirmed progressive slowdown degrading to ~1 fps near the stop
(`T7n`, decoupled from `T7m`), clarified `T7g` as near-plane clipping/culling
(player model and ground vanish close to camera, exposing behind geometry or void)
plus incomplete world textures/foliage (plain-colored surfaces, tree trunks
without leaves), and noted right-analog camera did not appear to respond. Full
event completion, Pause restart/return (`E4d2`), and Career entry (`T7f`) remain
open.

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
  `EPERM`, playing the Career intro movie (video OK, audio open); skipping it
  hit `EFFECT_UPDATE_FAILURE bucket=3 kind=other error=61` (`ENODATA`).
- Newly compiled since Run 07 (unverified): 128-draw per-draw-texture Vulkan
  batching (`SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT = 128`, removing texture-change
  `vkQueueSubmit`/`vkWaitForFences` flushes in `native_graphics_owner.c`),
  `native_gameplay_viewport_effect.c` fade-init fix for the Career movie-skip
  `ENODATA`, and WScript `id=51/56/57` (now **94/111** retail native IDs).
Replay and row47 remain open.

## Next complete responsibilities

T7n: runtime-verify framerate impact of the 128-draw per-draw-texture Vulkan
batching upgrade on Snow Jam and profile any remaining <1 fps / slow-loading cause.
T7f: runtime-verify Conquer the Mountain past Career intro movie skip (and check
movie audio).
T7o: close the remaining 17 unimplemented retail WScript native IDs (currently
94/111 implemented) plus Metro City `id=88` Crowd2D `ERANGE`.
T7g: diagnose and fix near-plane clipping/culling (player/ground disappearing near
camera) and incomplete world textures/foliage (plain surfaces, leafless trees),
and verify right-analog camera behavior against retail.
E4d2: qualify Pause Competition Restart and Quit/Return reentry on Snow Jam.

## Working policy

Defer image viewing to major implementation checkpoints or explicit owner requests.
Use bounded logs/source between checkpoints; routine launches need no image viewing.
Preserve inputs, installed title and actual saves. Commit substantial milestones;
remote pushes authorized. Inspect branch/PR state; merge only when requested.
