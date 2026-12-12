# Implementation gaps

The review compared the USA Xbox executable, course and asset data, native
callers and Vulkan sources. The native port now handles the chase camera
selections and statistics reads identified here. Original fade records and
streaming capture failures have dedicated handling. Component checks cover
specific paths. Gameplay, original saved files and rendered output still need
qualification.

## Replay cameras

Of 846 version 7 trigger records decoded from `bam.big`, 832 match the
[Replay mask](../ports/xbox/native/game/native_replay_timeline.c). In 11 course
sections, 19 of those records request one of four previously missing cameras
on entry. No direct exit request in this set selects one of them. IDs are local
to a section. The [event decoder](../ports/xbox/native/game/native_player_course_trigger_event.c)
translates the stored value before calling the controller.

| Original chase camera | Stored value | Selection | Entry records | Section and identifier |
| --- | ---: | ---: | ---: | --- |
| Look Back | 32 | 32 | 16 | Nine sections including Snow Jam ARA1, ID 12 |
| Idle | 4 | 7 | 1 | Snow Jam ARA1, ID 14 |
| Lazy | 13 | 13 | 1 | ABA1, ID 7 |
| Direction N | 18 | 18 | 1 | CBA2, ID 0 |

A [trigger](../ports/xbox/native/game/native_player_course_trigger.c) requires
an eligible local rider with view and animation events enabled to enter the
volume. A [controller override](../ports/xbox/native/game/native_game_view_controller.c)
can defer the request. The [camera factory](../ports/xbox/native/game/native_game_view_algorithm.c)
resolves all four requests, including the stored value 4 that maps to Idle.
Event types 1 and 2 have their own camera implementation. Returning to the
preferred camera and the [Snow Jam selection zero](Known%20behavior.md#snow-jam-automatic-replay-camera)
remain separate paths.

The Xbox table includes another 18 chase selections. All 22 now have
[process settings](../ports/xbox/native/game/native_game_view_process.c) and
use the existing target, blend, retirement and retargeting logic.

| Selections | Motion |
| --- | --- |
| Idle (7) | Keeps the eye fixed and changes the field of view with rider distance. |
| Mid Right and Mid Left (9–10) | Shift the eye and target to opposite sides of the chase path. Both publish ID 9 on Xbox. |
| Lazy (13) | Follows the head with distance-dependent smoothing. |
| Compass (18–25) | Rotates horizontal separation around world up in 45-degree increments. |
| Look Back (32) | Moves the eye past the target and projects the head onto the new sight line. |
| Relative (33–40) | Reuses the velocity-relative orbit with eight different angles. |
| Matrix (41) | Advances a rotating view with its own radius, height and angular rate. |

The [CPU checks](../ports/xbox/native/tests/test_menu_physics_pose.c) exercised
all 22 through motion, blending, target replacement, reset and release.
The four shipped values also passed event dispatch with a deferred request,
return to automatic mode and restoration of the preferred camera. Actual
volume crossings, the other 18 callers and visual agreement remain open.

## Shader coverage

The main Xbox renderer registers 32 vertex and 35 pixel shader slots. Outside
registration, 25 vertex and 27 pixel slots have direct reads. The table counts
those slots. Several map to specializations of one [Vulkan program](../ports/xbox/runtime/shaders/vulkan/)
in the [draw dispatcher](../ports/xbox/runtime/gpu_vulkan_runtime_draw.c).

| Original draw family | Vertex | Pixel | Native owners |
| --- | ---: | ---: | --- |
| Indexed strip, mesh strip and screen quad | 3 | 3 | [Primitives](../ports/xbox/native/game/native_primitive_draw.c) |
| Basic, reflected and secondary mesh | 3 | 3 | [Mesh draws](../ports/xbox/native/game/native_draw_builders.c) and [secondary draw](../ports/xbox/native/game/native_mesh_secondary_draw.c) |
| Line fog, sphere, textured glyph or strip and billboard | 4 | 4 | [Draw builders](../ports/xbox/native/game/native_draw_builders.c) |
| Tracks and color tracks | 2 | 2 | [Tracks](../ports/xbox/native/game/native_particle_track_draw.c) and [color tracks](../ports/xbox/native/game/native_particle_color_draw.c) |
| Animated and wrapped points | 2 | 2 | [Point draws](../ports/xbox/native/game/native_point_draw.c) |
| Weather | 1 | 1 | [Weather draw](../ports/xbox/native/game/native_weather_draw.c) |
| Lit and vertex color patches, reflections, detail, blends and projected shadow | 5 | 7 | [Patch selection](../ports/xbox/native/game/native_patch_producer.c) and [draw](../ports/xbox/native/game/native_patch_draw.c) |
| Standard, reflected and projected grid | 3 | 3 | [Grid draws](../ports/xbox/native/game/native_draw_builders.c) |
| Blit and occlusion | 2 | 2 | [Blit](../ports/xbox/native/game/native_fullscreen_blit.c) and [occlusion](../ports/xbox/native/game/native_occlusion.c) |

The remaining seven vertex and eight pixel slots have no direct read in the
examined code. Three pixel definitions exactly match directly referenced ones.
Two more match each other. That leaves **11 distinct definitions** without
an identified draw. A scan of the mapped image found no additional slot
access through the examined indexed loads, definition pointers or tables.
The two disk helpers have no direct caller or stored function address in the
examined image. Neither `patchvs.xvu` nor `patchps.xpu` appeared there by
name or complete byte content. A computed reference remains possible.
Require a draw or loader caller before adding a shader.

One apparent omission is the separate surface blend program. With reflection
disabled, the Xbox and native patch producers both select the same surface
program for opaque and blended strips. Blending depends on raster state.
An unused native variant alone gives no reason to change that selection.

A matching family leaves shader math, texture formats, clipping, fog, depth,
blend order and visible results open. See [graphics](Graphics%20presentation.md)
for the actual verification scope of lighting, animated points and shadows.

## Failure paths and timing

The [numbered Replay save](Known%20behavior.md#numbered-replay-saves)
correction has isolated storage coverage. The remaining cases below come
from source review. None identifies the cause of the reported racing stop.

| Owner | Trigger and consequence | Next check |
| --- | --- | --- |
| [Texture clear](../ports/xbox/native/game/native_graphics_owner.c) and [batch submission](../ports/xbox/native/game/gpu_gl_surface.c) | A clear can be accepted and moved into a draw batch. If the first draw fails preparation, there are zero prepared draws and the failure path skips submission of the clear. | Preserve the clear on recoverable rejection while returning the original draw error. Check pixels and retirement with a rejected first draw and a rejected later draw. |
| [Character voice](../ports/xbox/native/game/native_menu_character_audio.c) and [speech](../ports/xbox/native/game/native_sound_speech.c) | The boolean registration wrapper treats a native error like a normal decline. The menu then clears the pending request. | Separate failure from refusal and trace whether a selection can coincide with speech retirement or an aborted update. |
| [Presentation clock](../ports/xbox/native/game/native_gameplay_schedule.c) and [sampling](../ports/xbox/native/game/native_fixed_clock.c) | At 60 Hz physics with higher output rates, every row derives the clock origin from the actual input observation end. A late row shifts the origin and interpolation phase. The independent 90 Hz clock follows a separate path. | Compare sample times, source draws and extra draws under uneven rows, pause and resume before changing the clock. Visible jitter or lost output is unproven. |
| [Rider shadows](../ports/xbox/native/game/native_player_manager_draw.c) | The ordinary draw marks a rider processed before pose preparation and capture finish. A busy view stack can refuse capture. A same-frame retry would skip capture and publish a stale target. | Trace which failures can actually retry through [scene drawing](../ports/xbox/native/game/native_gameplay_scene_draw.c). Check the second view and sampled fallback separately. |
| [World sound buffers](../ports/xbox/native/game/native_script_sound_effects.c) | Failed allocation can leave mode 1 set with no buffer. A second preparation would refuse the slot until cleanup. | [World teardown](../ports/xbox/native/game/native_sound_process.c) releases both slots. Check failed startup and reuse before attributing any persistent failure to this state. |

## Shipped World records

All 164 groups in `bam.big` decoded to their declared record counts with no
trailing bytes. Among 103,927 records, the 193 empty records each had a
unique resource kind and selector. Every one of the 41,113 object records
had an earlier matching model in its own group. The [cached empty record
guard](../ports/xbox/native/game/native_grid_world.c) still lacks Xbox
second-use handling. Neither a repeated empty key nor an object relying
solely on a different group's model appeared in this archive. Reloads and
runtime clones remain separate questions.

The 49 metadata records contained 4,000 world programs with 18,815 native
call instructions across 73 [dispatch entries](../ports/xbox/native/game/native_wscript_native_actor.c).
Each ID has a handler. The 1,006 challenge requests specify operations
8, 9, 15, 16 or 19. None asks for the [guarded nested activation or
completion](../ports/xbox/native/game/native_wscript_missions.c). The four
object event calls request 103 or 105. None requests the [class 3
activation](../ports/xbox/native/game/native_grid_basic_variant.c) that
can refuse an outstanding physics crossing. None of the 77 direct calls to player queries 50 and 79
selects the [two untraced statistics](Known%20behavior.md#world-script-player-statistics).
These counts describe authored instructions, without proving runtime
reachability, computed values or coverage of other program sources.

## Conditional differences

- [Player statistics and capture failures](Known%20behavior.md#world-script-player-statistics)
  have native handling. The statistics still need evidence of a nonzero live
  writer and a shipped script using either selector.
- [Xbox fade records](Replay%20actors.md#original-fade-records) need a genuine
  saved file for end-to-end qualification. Alternate-mode roster and Human
  input recording also need an identified producer. See [Replay](Replay.md)
  for timed Autoload and roster limits.

## Other evidence and limits

- **Scripts.** The 227 script entries in `scdat.big` contain 177 distinct
  programs. Their transition headers and 266 events in 180 composite commands
  contained no type 7 capture request. No observer 3 command appeared. Other
  [capture sources](Port%20backlog.md) still need evidence.
- **Rider assets.** Among 3,534 mesh headers in 1,025 models, 183 meshes
  contained morph records. None of the 3,887 populated ranges overlapped
  another in its mesh. Keep the [morph guard](../ports/xbox/native/game/native_mesh_morph_asset.c)
  and require actual asset evidence for additional actor or material variants.
- **Frontend.** Five LUI bundles contained 98 screen entries, 7,039 nodes and
  16,200 action commands. The [screen decoder](../ports/xbox/native/game/native_ui_screen.c)
  covers the observed node kinds. The only skipped [action](../ports/xbox/native/game/native_ui_actions.c)
  found was opcode 64, used 24 times and also skipped on Xbox. Keyboard input,
  localization, HUD notices and circuit flow have separate [limits](HUD%20and%20frontend.md).
- **Player and opponents.** [Reset](../ports/xbox/native/game/native_player_reset.c)
  performs placement before track attachment. The [impact handler](../ports/xbox/native/game/native_player_impact.c)
  implements the nonzero response. No additional original AI omission was
  established. See [timing](Gameplay%20status.md#independent-timing) for
  independent rendering, 90 Hz integration and outstanding comparisons.
- **Sound and movies.** Crowd cues have a separate update path. Audio ducking
  still needs an original caller. Audible behavior, movie timing and
  [fireworks](Known%20behavior.md#audible-fireworks-without-a-visible-burst)
  need owner observation.

The [backlog](Port%20backlog.md) retains broader obligations including save
scans during I/O, archive and device variants, Career events and lifetime
checks. Keep unsupported branches guarded until their inputs and full behavior
are known.
