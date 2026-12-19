# Gameplay frames

Production frame ownership and the current source repair batch. Runtime evidence
and the unresolved gameplay error belong in [gameplay status](Gameplay%20status.md).
These changes are integrated into production source and source-reviewed. The
production title compiles and links. Resumed real Single Event entry executes this
batch through continued racing and Pause; whole-frame qualification remains open.

## Frame timing and presentation

- [Player step timing](Player%20step%20timing.md)
- [Input and contact timing](Input%20and%20contact%20timing.md)
- [Pose and trail history](Pose%20and%20trail%20history.md)
- [Airborne motion](Airborne%20motion.md)
- [Manager and world timing](Manager%20and%20world%20timing.md)
- [Timing requirements](Timing%20requirements.md)

## Ownership and order

[GameModule](../../../src/game/gameplay/session/production_game_module.c) publishes
Script work, updates fade, checks module transfer and streaming, updates UI, then
runs simulation and vibration when admitted. Map textures, messages and the timer
follow. Native waits retain the actual stage and service real file callbacks.

[Simulation](../../../src/game/gameplay/session/simulation_frame.c) orders
state scheduling, Replay, Script, input/course gates, effects, PlayerManager,
WScript/crowds and cameras. It then increments the frame counter and queries each
view's spatial properties. Script and Sound loans remain owned until completion
or until cancellation has joined their real children. Active Script cancellation
remains a child even after its phase-end flag clears.

[PlayerManager](../../../src/game/player/manager/frame.c) dispatches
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
creates no authored marker or jump action. [Known behavior](../behavior/Input%20and%20pause%20fixes.md#player-input)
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
See [checklist](../Work%20checklist.md) for the maintained tasks and acceptance limits.

## Script event coordination

[Composite event handling](../../../src/game/scripts/runtime/script_embedded.c)
now implements the original music-synchronized event deferral and beat-wrap
admission. The metadata flag refers to music playback, not rider-dependent timing.
The [music context](../../../src/game/audio/music/context.c) queries the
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

## High-refresh rendering and 90 Hz physics

Settings → Performance offers 60 or 90 Hz physics and frame limits of 60, 90,
120, 144, 165, 180 or 240 FPS at every resolution. Version 11 stores both choices.
The [uncapped test mode](../presentation/Frame%20pacing.md#uncapped-gameplay)
uses the highest setting and leaves the saved rate intact.
Existing version 11 limits of 300 and 400 load at 240 FPS. The next settings save
persists the change. New and pre-version 11 profiles default to 60 for each. [GameModule](../../../src/game/gameplay/session/production_game_module.c)
reads the confirmed pair at course activation. The original pair bypasses
extra sampling. A higher limit can also use the regular 60 Hz Player path.
The [execution manager](../../../src/game/services/process/execution_manager.c)
records the scheduled deadline before the controller poll. The [input ring](../../../src/game/input/replay_input.c)
publishes it alongside the actual observation times. Regular presentation
matches the consumed row to its completed pose step and keeps one clock
origin across consecutive deadlines. Independent rounding of the two tick
sequences can differ by one nanosecond. A missed deadline sequence, changed
epoch or row gap starts new camera and effect history. Decoding, Replay
and the independent physics clock still use actual input observations.

The [window presenter](../../../src/platform/common/frame_present.c) uses
the configured rate from startup. Applying or reverting a limit starts a new
pacing interval while retaining pause state. Pending receipts must retire first.
[Frontend draws](../../../src/game/frontend/startup/frame.c) can
redraw the actors and submit a captured UI between updates. The next update
or teardown releases the capture. Movies and fades keep their own timing.
Extra draws leave UI actions, sound, animation and input at their original cadence.

The [schedule](../../../src/game/gameplay/session/schedule.c) admits a
90 Hz clock after a completed update with an owned roster, matching poses,
an actual input seed and eligible [Replay](../replay/Replay.md#timed-physics-admission).
Incompatible starts keep regular timing before ownership transfers. The game
loop dispatches earned steps independently of legacy updates. Extra draws
require matched camera, rider, effect and HUD data and renderer readiness.
The frame limit is a target. Refresh, VSync and work per frame affect delivery.
Frame profiling distinguishes requested timing, admission, completed steps and
extra submissions. CPU checks cover clock arithmetic, pose sampling, delivery,
pause, storage and preferences. Populated behavior and frame rates are unverified.

## Moving scenery

The [common grid draw](../../../src/game/grid/actors/actor_draw.c) uses the
rider and camera sample time for moving models. Each actor or controller
instance keeps its own [draw history](../../../src/game/grid/actors/draw_history.c)
of up to three observed physics steps. Extra views reuse the same observations.
The renderer interpolates the root or individual parts between the observations
that bracket the display time. At 90 Hz those observations can be two steps
apart on a 60 FPS display.

History resets on a path wrap, a change of owner, epoch, rate or part count,
or a gap beyond the sampling window. Collision, scripts and Replay continue
to use simulation state. Separate effect and sprite draws keep their own timing.
