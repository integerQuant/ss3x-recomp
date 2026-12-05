# HUD and frontend

The frontend must pass genuine session, event, rules, profile and device state into
the game. HUD and result screens consume real gameplay state and own their screens,
fonts, textures, viewports, audio and input continuations through retirement.

## Current state

There is real-resource evidence for pre-event UI, software controller input,
selected HUD effects, Pause/Options/Audio, map navigation and module reuse.
These exercised paths are not a complete frontend or HUD implementation claim.

Current moving-rider work depends on complete [Replay](Replay.md) behavior before
its trick, course-change and event-result callers can be qualified together.

Selection ownership and transfer contract: [Frontend selection](Frontend%20selection.md).

## Remaining responsibilities

- Normal frontend-to-event transfer, complete event/results/return behavior.
- Required HUD effects, real message producers, formatting and presentation.
- Remaining Pause/choice, Lodge and transport actions with real commit/cancel work.
- Authentic personal-best payload production, consumption and ownership.
- Real hardware input delivery; software uinput remains a separate evidence scope.

Two HUD text event producers and an expanded-format flag writer remain unproved.
The original handler exists; no authentic sender/payload lifetime has been shown.
Do not fabricate messages or infer that a missing sender is unreachable.

## Private UI proposal

The Peak Challenge result-screen candidate is unintegrated. It uses real assets
and public UI interfaces, but needs original mode admission and State7 selection
before a genuine caller can exercise it. It is not the Halfpipe result screen.

Code: [pre-event/results UI](../ports/xbox/native/game/native_gameplay_screen9.c), [HUD owner](../ports/xbox/native/game/native_hud_notice.c), [HUD draw](../ports/xbox/native/game/native_hud_draw.c),
[UI runtime](../ports/xbox/native/game/native_gameplay_ui_runtime.c) and the existing UI/service owners.
See [development plan](Development%20plan.md) and [evidence](Evidence.md).
