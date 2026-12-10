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

## Finish/results responsibility

Both owner-run Snow Jam modes stopped at the former result10-only State 7 guard.
The native selector now follows the original record, reward, final standings and
Peak Challenge branches. Contexts 10/11/15/16/22 consume genuine ranks, stored
records, reward bitsets and mode results; no finish data is synthesized.

The shared results owner stages screen creation, borrows HUD/viewport state, and
retains Replay stop/begin and failed save construction through retirement. Menus
connect next heat, map, Next Event, Restart, Replay, records and Quit through the
existing state/choice owners. Records save uses the actual settings-save manager
and its popup/I/O cancellation contract. The results map implements its original
selection mode and joins event selection to the real pre-game loading owner.

Unlock results now store special character/accessory markers in the same ten-column
reward rows consumed by selection and listing. Reward presentation uses original
localized names and category-wide bit cursors; Continue resets the real Career
award service after consumption.

These source changes passed the combined production-title build. Runtime qualification
remains open. The owner
has requested no game launches or visual inspection. Full event/return/reentry,
failure variants, original Replay and unsupported multiplayer mode admission remain
open under `E3a` and their existing owners.

Code: [result selection](../ports/xbox/native/game/native_gameplay_state_transition.c),
[pre-event/results UI](../ports/xbox/native/game/native_gameplay_screen9.c),
[HUD owner](../ports/xbox/native/game/native_hud_notice.c),
[HUD draw](../ports/xbox/native/game/native_hud_draw.c), and
[UI runtime](../ports/xbox/native/game/native_gameplay_ui_runtime.c).
See [development plan](Development%20plan.md) and [gameplay status](Gameplay%20status.md).
