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

Game and service owners: `ports/xbox/native/game`.
Shared Vulkan/audio/numeric backends: `ports/xbox/runtime`.
Explicit source selection: `ports/xbox/cmake/NativeTitleSources.cmake`.
Verification harness: `ports/xbox/native/tests`.

See [runtime](Runtime%20and%20startup.md), [riders/world](Riders%20and%20world.md),
[Replay](Replay.md) and [HUD/frontend](HUD%20and%20frontend.md).
