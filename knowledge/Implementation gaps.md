# Implementation gaps

The strongest confirmed gap is in Replay. Shipped course data requests four
chase cameras the native factory rejects. Two World Script queries also differ
from the Xbox code, with no confirmed caller yet. The renderer review found a
native draw family for every shader slot with a direct read in the Xbox code.

This static review compared the USA Xbox executable, course and asset data,
native callers and Vulkan sources. It did not measure gameplay or rendered output.

## Replay cameras

Of 846 version 7 trigger records decoded from `bam.big`, 832 match the
[Replay mask](../ports/xbox/native/game/native_replay_timeline.c). In 11 course
sections, 19 of those records request unsupported cameras on entry. No direct
exit request in this set selects an unsupported camera. Identifiers are local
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
can defer the request. When the [camera factory](../ports/xbox/native/game/native_game_view_algorithm.c)
receives one of these selections, it returns `ENOTSUP` and the trigger update
retains the error. The counts describe authored requests. Actual crossings
and any playback interruptions still need observation.

The 98-entry Xbox dispatch table also has chase constructors for Mid Right and
Mid Left (9–10), the other compass directions (19–25), eight relative directions
(33–40) and Matrix (41). Together with the four above, 22 chase selections lack
native support. The other 18 need caller evidence. Event types 1 and 2 have
their own camera implementation. Returning to the preferred camera and the
[Snow Jam selection zero](Known%20behavior.md#snow-jam-automatic-replay-camera)
already have native handling.

Start with Look Back. Recover its original target, initialization, reset,
motion, blending, interruption and retirement. Follow with Idle, Lazy and
Direction N using their own behavior. Preserve the existing chase aliases.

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
Two more match each other. That leaves **11 distinct definitions** to trace for
indirect use. The separate disk files `patchvs.xvu` and `patchps.xpu` have
no identified loader caller. Neither search establishes a missing active shader.

One apparent omission is the separate surface blend program. With reflection
disabled, the Xbox and native patch producers both select the same surface
program for opaque and blended strips. Blending depends on raster state.
An unused native variant alone gives no reason to change that selection.

A matching family leaves shader math, texture formats, clipping, fog, depth,
blend order and visible results open. See [graphics](Graphics%20presentation.md)
for the actual verification scope of lighting, animated points and shadows.

## Conditional differences

| Area | Evidence and next step |
| --- | --- |
| World Script player statistics | For native calls 50 and 79, selectors 16 and 17 read two distinct statistics on Xbox. The [native query](../ports/xbox/native/game/native_wscript_native_actor.c) checks that metrics exist and leaves the result at zero. No immediate use of either selector appeared in the reviewed calls. Trace computed arguments and the original field writers. |
| Original Replay import | The [actor importer](../ports/xbox/native/game/native_replay_original_actors.c) rejects class 22. Original serialization lacks the extra fade state used by live native snapshots. Establish reconstruction from an authentic save and original initialization. Alternate-mode roster and Human input recording also need a producer. See [Replay](Replay.md) for timed Autoload and roster limits. |
| Streaming pause | [Capture](../ports/xbox/native/game/native_gameplay_owner.c) disables color clearing before allocation and readback. A failure can leave it disabled until teardown. The error stops further updates and teardown restores clearing. Review recovery before permitting retries. No visible failure was established. |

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
