# Gameplay frames

Production frame ownership and the current source repair batch. Runtime evidence
and the unresolved gameplay error belong in [gameplay status](Gameplay%20status.md).
These changes are integrated into production source and source-reviewed. The
production title compiles and links. Resumed real Single Event entry executes this
batch through countdown; sustained riding and whole-frame qualification remain open.

## Ownership and order

[GameModule](../ports/xbox/native/game/native_production_game_module.c) publishes
Script work, updates fade, checks module transfer and streaming, updates UI, then
runs simulation and vibration when admitted. Map textures, messages and the timer
follow. Native waits retain the actual stage and service real file callbacks.

[Simulation](../ports/xbox/native/game/native_gameplay_simulation_frame.c) orders
state scheduling, Replay, Script, input/course gates, effects, PlayerManager,
WScript/crowds and cameras. It then increments the frame counter and queries each
view's spatial properties. Script and Sound loans remain owned until completion
or until cancellation has joined their real children. Active Script cancellation
remains a child even after its phase-end flag clears.

[PlayerManager](../ports/xbox/native/game/native_player_manager_frame.c) dispatches
state/proximity, snapshots the selected roster and performs the original passes.
Paused frames update each rider's transform/animation/pose. Ordinary frames run
the full input, physics and effects sequence. Focus and Danger precede the single
successful tick publication. A retained child never publishes that tick early.

## Source repairs

| Original contract | Native defect and repair |
| --- | --- |
| Replay's simulation predicate also gates Script. | Native checked only the camera flag. Both original conditions now apply. |
| An unavailable optional input gate skips scheduling, Replay and Script, then independently evaluates simulation. | Native jumped directly to skipped simulation effects. The separate decision is restored; the missing non-null gate stays guarded. |
| Only paused Replay skips ordinary camera updates. | Native always updated cameras. The paused branch now retains its pose, while explicit Replay camera controls keep their own updates. |
| A real Script phase-end Sound wait retains its operation. | Simulation latched the wait as terminal. A dedicated continuation now resumes it without repeating earlier Script work; actual child failures remain terminal. |
| An empty selected roster skips per-rider work and still runs Focus/Danger. | Native entered course progress with a null rider. Empty frames now follow the original order. |

GameModule now reports its first failed update/draw boundary before retirement.
Admission refusals report without inspecting children still owned by the loader.
Simulation names its failed owner; PlayerManager records actual nested pass cursors.
Actor-release and damaged-restore errors retain their operation failure for teardown.
These reports do not advance game state or mark pending work completed.

The resumed failure report identifies the actual wake-emission pass. Its production
caller omitted the initial offset borrowed by the original emitter. It now borrows
the World zero vector alongside real noise and rider color. Both local/remote ring
layouts, reset, aging, emission, draw-copy lifetime and retirement were reviewed.
The corrected join builds in the production title and the real route now reaches
racing. Its next stop belongs to [graphics presentation](Graphics%20presentation.md);
sustained riding, reset variants and whole-frame fidelity remain open.

## Open boundaries

Mission construction/scaling and update-roster source repairs are integrated;
[rider loading](Rider%20loading.md) owns their contracts and missing playback producer.
[Gameplay speech](Gameplay%20speech.md) now joins the conditional course-entry
voice stop and complete reset/cue continuations across production callers.
Original `SyncedPad` factories back the optional module input gate's local/source
and receiver-only variants. Its allocating/admitting producer remains unrecovered;
the non-null branch stays guarded. Neither gap is established as the cause of the
recorded Single Event failure.

Original branch evidence and the connected continuation/cancellation review stay
in ignored local context. The production title build passed; countdown entry was observed in the actual title.
Complete the affected dependency before its next integrated verification;
Main owns the resumed title and genuine software-input qualification.
See [checklist](Work%20checklist.md) for the maintained tasks and acceptance limits.
