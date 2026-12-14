# Architecture

The native title owns a process and host services. The frontend selects the real
session, event and rider configuration. A game module loads the World, Players,
cameras, Script, Replay, Sound and HUD, then runs their ordered frame and draw work.

| Responsibility | Native owner and integration boundary |
| --- | --- |
| Process services | Files, input, clocks, threads, rendering, audio and saves |
| Frontend | Real selection/profile state and transfer into the game module |
| Game module | Ordered load, activation, frame, draw, stop and reentry |
| PlayerManager | Roster, complete Player phases, Focus/Danger work and real ticks |
| Rider | Input, animation, motion, contacts, scoring and effects |
| World/course | Geometry, actors, streaming, selection and resource retirement |
| Script | Authored programs, callbacks, scoped owners and event transitions |
| Replay | Actor/Player state, frames, statistics, recording, restore and timeline |
| Camera/HUD | Live targets/views, overlays, messages and presentation resources |

An owner must retain unfinished work and its borrowed resources until genuine
completion or cancellation. Shutdown follows actual construction/commit order.
Real API errors and the first failure remain observable; reuse requires retirement.

## Native contract

Use normal x64 calls and native pointers/handles. Decode packed asset/serialized
references at load/save boundaries. Preserve meaningful 32-bit game integers and
original FP operation order. GPU and audio services perform real work.

Test selectors and harness state are not runtime providers. Normal production
operation must not depend on a test flag or harness initialization. Review existing
fixture-only seams as debt when completing the corresponding native service.

No runtime Xbox register machine, address arena, numeric execution dispatcher,
SDK facade, fabricated completion or alternate rendering backend is acceptable
in the finished port. Existing guarded paths are unfinished work, not support.

## Code map

Start with the owner for the behavior you want to change. Most game code
lives in [native/game](../ports/xbox/native/game). Use paths relative to
that include root, such as `replay/replay_owner.h`. Keep source files and
their headers together. Host and window adapters remain at the root.
The subsystem directories describe ownership. The CMake lists preserve
link order, so a list can reference files from multiple directories.

| Area | Entry points |
| --- | --- |
| Launch and installation | [Title](../ports/xbox/native/game/services/title_main.c), [startup](../ports/xbox/native/game/services/startup.c), [package](../ports/xbox/native/game/media/package.c) |
| Process lifetime | [Process services](../ports/xbox/native/game/services/process_services.c), [file workers](../ports/xbox/native/game/services/file_channel.c), [game loop](../ports/xbox/native/game/services/game_loop.c) |
| Frontend and input | [First state](../ports/xbox/native/game/frontend/first_state_owner.c), [UI engine](../ports/xbox/native/game/frontend/ui_engine.c), [input delivery](../ports/xbox/native/game/input/input_delivery.c) |
| Gameplay | [Session owner](../ports/xbox/native/game/gameplay/gameplay_owner.c), [state transitions](../ports/xbox/native/game/gameplay/gameplay_state_transition.c), [HUD](../ports/xbox/native/game/gameplay/gameplay_hud_ui.c) |
| Riders | [Player manager](../ports/xbox/native/game/player/player_manager.c), [scene load](../ports/xbox/native/game/player/player_scene_load.c), [frame](../ports/xbox/native/game/physics/player_frame.c) |
| World and terrain | [Gameplay world](../ports/xbox/native/game/gameplay/gameplay_world.c), [grid](../ports/xbox/native/game/grid/grid_world.c), [world scripts](../ports/xbox/native/game/scripts/wscript_process.c) |
| Replay and saves | [Replay owner](../ports/xbox/native/game/replay/replay_owner.c), [file format](../ports/xbox/native/game/replay/replay_file.c), [save manager](../ports/xbox/native/game/services/save_manager.c), [device](../ports/xbox/native/game/services/save_device.c) |
| Rendering | [Frame](../ports/xbox/native/game/rendering/renderer_frame.c), [Vulkan draws](../ports/xbox/runtime/gpu_vulkan_runtime_draw.c), [presentation](../ports/xbox/runtime/gpu_vulkan_present.c), [shaders](../ports/xbox/runtime/shaders) |
| Sound and movies | [Sound process](../ports/xbox/native/game/audio/sound_process.c), [audio engine](../ports/xbox/native/game/audio/audio_engine.c), [mixer](../ports/xbox/runtime/audio/native/audio_mix.c), [decoder](../ports/xbox/native/game/audio/movie_decoder.c) |

### Build and verification

[NativeTitle.cmake](../ports/xbox/cmake/NativeTitle.cmake) assembles the title,
lifecycle harness and service targets. Add game objects to an existing list
in the [subsystem manifests](../ports/xbox/cmake/title). The [source index](../ports/xbox/cmake/NativeTitleSources.cmake)
combines those lists in link order on Linux and Windows. Add a new list to
the index once. Check the relevant service module for separate targets.
For example,
[display](../ports/xbox/cmake/NativeDisplay.cmake) and [audio](../ports/xbox/cmake/NativeAudioHost.cmake)
each select their own sources.

The [lifecycle harness](../ports/xbox/native/tests/renderer_process.c) and
[component checks](../ports/xbox/native/tests) share production services.
The [group audio driver](../ports/xbox/native/tests/test_group_audio.c) owns the
player and sound fixtures through shutdown. Its [probe files](../ports/xbox/native/tests/group_audio)
share those private types and state through ordered includes. The [sound checks](../ports/xbox/native/tests/group_audio/sound.c)
compile separately and borrow their inputs from the caller.
The [validation wrapper](../ports/xbox/scripts/validate_native.py) builds and
records the selected target. [Build tool tests](../tests/test_build_tools.py)
cover Python tooling separately. See the [build reference](../ports/xbox/native/README.md)
and [repository boundaries](../docs/repository-layout.md).
