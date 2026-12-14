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
lives in [src/game](../../src/game). Use paths relative to
that include root, such as `replay/replay_owner.h`. Keep source files and
their headers together. Include platform and runtime headers relative to
`src`. The [common adapters](../../src/platform/common) define shared host
interfaces. CMake selects the [Linux](../../src/platform/linux) or
[Windows](../../src/platform/windows) implementations for clocks, directories,
media, save storage and audio. The [Vulkan backend](../../src/runtime/vulkan)
owns the surface. Shared [rendering](../../src/runtime/render),
[audio](../../src/runtime/audio) and [movie](../../src/runtime/movie) code
lives alongside it.
The subsystem directories describe ownership. The CMake lists preserve
link order, so a list can reference files from multiple directories.

| Area | Entry points |
| --- | --- |
| Launch and installation | [Title](../../src/game/services/startup/title_main.c), [startup](../../src/game/services/startup/startup.c), [package](../../src/game/media/package.c) |
| Process lifetime | [Process services](../../src/game/services/process/process_services.c), [file workers](../../src/game/services/io/file_channel.c), [game loop](../../src/game/services/process/game_loop.c) |
| Frontend and input | [First state](../../src/game/frontend/startup/owner.c), [UI engine](../../src/game/frontend/ui/engine.c), [input delivery](../../src/game/input/input_delivery.c) |
| Gameplay | [Session owner](../../src/game/gameplay/session/owner.c), [state transitions](../../src/game/gameplay/states/state_transition.c), [HUD](../../src/game/gameplay/hud/ui.c) |
| Riders | [Player manager](../../src/game/player/manager/manager.c), [scene load](../../src/game/player/loading/scene_load.c), [frame](../../src/game/physics/control/frame.c) |
| World and terrain | [Gameplay world](../../src/game/gameplay/world/world.c), [grid](../../src/game/grid/world/world.c), [world scripts](../../src/game/scripts/world/process.c) |
| Replay and saves | [Replay owner](../../src/game/replay/replay_owner.c), [file format](../../src/game/replay/replay_file.c), [save manager](../../src/game/services/saves/save_manager.c), [device](../../src/game/services/saves/save_device.c) |
| Rendering | [Frame](../../src/game/rendering/frames/frame.c), [Vulkan draws](../../src/runtime/vulkan/runtime_draw.c), [presentation](../../src/runtime/vulkan/present.c), [shaders](../../src/runtime/shaders) |
| Sound and movies | [Sound process](../../src/game/audio/process/sound_process.c), [audio engine](../../src/game/audio/device/engine.c), [mixer](../../src/runtime/audio/mix.c), [decoder](../../src/game/audio/movie/decoder.c) |

### Subsystem directories

- [Frontend](../../src/game/frontend) separates first-state startup, UI controls, scenes, animation and menu screens.
- [Audio](../../src/game/audio) separates the sound process and device from the mixer, codecs, banks, music, speech and world sounds.
- [Gameplay](../../src/game/gameplay) groups session and state transitions separately from views, HUD, course, world, metrics and awards.
- [Player](../../src/game/player) groups manager operations, player state, loading, animation, physics, presentation and effects.

- [Scene](../../src/game/scene) groups asset loading, meshes, patches, particles, lighting, settings and visibility.
- [Rendering](../../src/game/rendering) separates display and renderer initialization from frames, commands, resources and draw operations.
- [Grid](../../src/game/grid) groups actor classes, motion, effects, world resources and avalanches.
- [Physics](../../src/game/physics) separates air, ground, board, rail, contact and world queries.
- [Services](../../src/game/services) groups startup, process, I/O, saves, modes, numeric helpers and shared game services.
- [Scripts](../../src/game/scripts) separates the runtime from actions, player, world and sound operations.

[Game services](../../src/game/services/game/game_services.c) own the providers and
dispatch calls to the source thread. [Profile operations](../../src/game/services/game/profile.c)
manage selections, controller settings and profile resets. [Replay services](../../src/game/services/game/replay.c)
scan and transfer frames and release borrowed file data. Both use the same
[private owner and call records](../../src/game/services/game/game_services_internal.h).
[Course restart](../../src/game/gameplay/states/course_restart.c) keeps its retry state,
sound completion and cancellation together. [State transitions](../../src/game/gameplay/states/state_transition.c)
decide when to request and resume that work.

### Build and verification

[NativeTitle.cmake](../../cmake/NativeTitle.cmake) assembles the title,
lifecycle harness and service targets. Add game objects to an existing list
in the [subsystem manifests](../../cmake/title). The [source index](../../cmake/NativeTitleSources.cmake)
combines those lists in link order on Linux and Windows. Add a new list to
the index once. Check the relevant service module for separate targets.
For example,
[display](../../cmake/NativeDisplay.cmake) and [audio](../../cmake/NativeAudioHost.cmake)
each select their own sources.

The [fixtures](../../tests/native/fixtures) supply component inputs.
[Player probes](../../tests/native/player) stay with the native tests and
share fixture state through ordered includes. The [lifecycle harness](../../tests/native/lifecycle/renderer_process.c) and
[component checks](../../tests/native/lifecycle/component_checks.h) share production services.
The harness owns startup and shutdown. It passes live owners to the
[file](../../tests/native/lifecycle/test_files.c), [save record](../../tests/native/lifecycle/test_save_records.c)
and [effect bucket](../../tests/native/lifecycle/test_effect_buckets.c) checks.
The [group audio driver](../../tests/native/audio/test_group_audio.c) owns the
player and sound fixtures through shutdown. Its [probe files](../../tests/native/audio/group)
share those private types and state through ordered includes. The [sound checks](../../tests/native/audio/group/sound.c)
compile separately and borrow their inputs from the caller.
The [validation wrapper](../../scripts/validate_native.py) builds and
records the selected target. [Build tool tests](../../tests/test_build_tools.py)
cover Python tooling separately. See the [build reference](../build.md)
and [repository boundaries](../repository-layout.md).
