# Gameplay frames

Production frame ownership and the current source repair batch. Runtime evidence
and the unresolved gameplay error belong in [gameplay status](Gameplay%20status.md).
These changes are integrated into production source and source-reviewed. The
production title compiles and links. Resumed real Single Event entry executes this
batch through continued racing and Pause; whole-frame qualification remains open.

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
racing. The later MAIN input stop was repaired, and a controlled run reached
40 seconds/21% progress and Pause. Its next stop is Player input processing;
[gameplay status](Gameplay%20status.md) owns that evidence and its limits.

## Player input and retirement

The real Player packet is read before consumer selection. Values outside the
original submode table decline only the consumer; genuine producer failures stay
errors. Failure reporting identifies the selected rider, packet read or consumer,
and physics mode/submode before and after the call.

AI jump-region queries return explicit presence and completed hit fields to every
cruise, jump, avoid/chase and landing caller. Landing without a marker clears its
marker-dependent special flag and executes the existing no-marker branch. It
creates no authored marker or jump action. [Known behavior](Known%20behavior.md#player-input)
records the authorized correction to the Original unwritten-output defect.
The live path graph belongs to AIPaths; synchronous Source streaming precedes
Player simulation, retained update stages prevent overtaking, and the initial
loader joins before activation. Replacement keeps old backing through roster
rebinding and cancellation. Queries retain no pointers into temporary region rows.

GameModule and execution-manager retirement now carry independent operation and
cleanup receipts through process/state/title callers. Pending owners remain alive;
completed receipts are captured before owner release. A prior task or frame failure
must not be reported as a new cleanup failure. Actor closure distinguishes live-owner admission from real destruction failure;
file pumps distinguish prior operation errors from current servicing failures.
Worker-manager and input-owner close retain per-resource destruction progress.
Completed MAIN detach/close stays consumed even if the Source wait fails, and that
failure survives in Outer/title retirement. Main and independent source review passed;
the complete production title compiles. Runtime failure/cancel/reuse remains open.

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
in ignored local context. The previous production title passed its build and reached continued racing.
The current Player input/retirement batch passed Main and independent review and
the combined production build. No title run or fixture execution followed.
Complete the affected dependency before its next integrated verification;
Main owns the resumed title and genuine software-input qualification.
See [checklist](Work%20checklist.md) for the maintained tasks and acceptance limits.

## Script event coordination

[Composite event handling](../ports/xbox/native/game/native_script_embedded.c)
now implements the original music-synchronized event deferral and beat-wrap
admission. The metadata flag refers to music playback, not rider-dependent timing.
The [music context](../ports/xbox/native/game/native_music_context.c) queries the
actual primary stream and song tempo under the stable audio actor lock; absent
ready playback preserves the original zero elapsed result. No synthetic clock,
fixed event progress or replacement music is supplied.

Channel selection resets the other camera's weight or retires it in the original
order. Completion applies original crossfade weights, advances the transition,
and removes channels absent from the linked active-event list. Unsigned frame
addition wraps before conversion; signed start subtraction, FP order and ordered
comparisons are preserved without clamps. Original type-7 capture backing remains
guarded; no unsupported camera or image is fabricated.

Scheduled frame/reset calls retain the real Sound service loan. Beat queries
release the audio lock before camera/transition work. Existing scope failures,
partial camera binding and transition errors remain owned through original leave,
cancellation and reuse; direct calls without the required service loan decline.
Main and independent connected source reviews and production-title compilation
passed. No game/window/test execution or visible sequence acceptance is claimed.
