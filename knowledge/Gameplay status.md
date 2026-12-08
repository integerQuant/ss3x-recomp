# Gameplay status

The character-selection frontier is cleared. Normal Single Event → Zoe → Snow Jam
loads the native GameModule and races with six riders. The latest controlled run
reached 40 seconds and 21% course progress, then opened Pause. A later reviewed
build also resumes riding from Pause; confirming Restart fails in the UI. Correct
geometry, a complete event and return/reentry remain open.

## Evidence and limits

| Path | Established behavior | Remaining failure |
| --- | --- | --- |
| Earlier normal Single Event | Owner confirmed brief responsive play and NPC models. | Native `EINVAL` had no recorded child owner. |
| Resumed integrated Single Event | Real frontend, course load, intro skip and countdown execute the integrated frame batch. | `EINVAL` was captured in PlayerManager wake emission. |
| Same route with the wake production join repaired | Race timer advanced and HUD showed 34 MPH; steering and jump input were delivered through real uinput. | Presentation returned graphics `STATE`; retirement completed preserving the Source error. The original MAIN cause was not printed. |
| Essential MAIN-cause capture after lifetime repairs | Brief Snow Jam racing recurs; completed error retirement follows. | First MAIN failure is native-window `INPUT`; Source presentation `STATE` is secondary. Motorless rumble and disconnect lifetime repairs are in source. |
| Controller/lifetime qualification | Captured racing at 40 seconds, 21% progress, 46 MPH and second place; Pause opens. | Later Player input processing returns `ENOTSUP`. World retirement waits with `EAGAIN` then completes; frontend return is unqualified. |
| Pause/restart qualification | Normal Snow Jam races, opens Pause and resumes: captures advance from timer10/course5% to timer13/course7%. | Confirmed Restart returns UI `ENOTSUP` in actual gameplay State4; retirement reports operation95/cleanup0. Quit and reentry were not reached. |
| Latest manual normal run | Owner reports Snow Jam racing with increasing choppiness before stopping. | WorldAudio property77 has definition kind4; the unsupported-kind guard returns `ENOTSUP` and aborts scene drawing in State4. Slowdown cause remains unmeasured. |
| Earlier Conquer the Mountain | Course construction reached rider loading. | Roster returned `EBUSY`; retained cleanup and career entry remain unqualified. |

The observed wake and MAIN input stops did not recur in this controlled run.
Real uinput steering/jump requests were delivered; captures show changing rider
poses, course progress and score, but do not independently isolate each control's
effect. Quit selection was not established: the next capture showed resumed racing.
The later input-processing failure is distinct from the repaired MAIN input pump.
Overall process and renderer counters include menus/loading, not gameplay duration.
Physical feedback, disconnect/reconnect and complete normal shutdown remain open.

The latest WorldAudio failure is distinct from the older Player-input stop. Its
source guard rejects definition kinds outside the implemented branches before
starting the event. Complete the Original-backed kind4 service and dependencies.
The reported 40–50-second slowdown has no captured frame-time or allocation series;
no causal link to the audio failure, resource growth or GPU load is established.

## Production source

[Frames](Gameplay%20frames.md), [CourseInput](Course%20input.md),
[terrain](Terrain%20rendering.md), [Speech](Gameplay%20speech.md),
[UI lifetime](UI%20lifetime.md) and [rider loading](Rider%20loading.md) are integrated.
The launched production title includes the wake input join, typed roster/file
retirement and special-reset/Script-cancellation repairs. Normal Single Event
startup succeeds; career and failure variants are not thereby qualified.

Later explicit reset-pending receipts and the retained MAIN graphics failure report
are integrated, reviewed and compiled in the production title. The essential capture
uses the complete snapshot/roster batch and establishes the primary input owner;
the controller qualification exercises the prior controller repairs through continued
racing. The new Player packet/AI marker and typed shutdown repairs are integrated,
independently reviewed and compiled. The subsequent Pause/restart qualification
executes this code through normal racing and resume, then stops on a separate
restart UI refusal. The later NPC frontier was not reached in that run. Physical
output and disconnect/failure variants remain unqualified.
WorldAudio kind1–4, primary/first-condition dispatch, nested CourseInput/Module
preflight admission, State4 competition restart, State2 Screen9 fallback,
Career Heat 2/Final Heat and Multiplayer Screen9 header selection, full 16-state
finish-overlay dispatch, non-ranked proximity ranking, challenge UI non-9 no-op,
full event 0..12 challenge-return selection, complete GridActor
hidden-paths/class9/disabled binding, world-contact, fade/debris/class0
replacement, and WScript player/mission/actor handlers are implemented and
statically reviewed (first milestone compiled; later batches unbuilt/unverified
pending the next requested build/test checkpoint). Runtime qualification of
sustained riding past property77, Pause restart and progressive slowdown
attribution remains open.

## Next complete responsibilities

1. Complete WorldAudio kind4 and its real production/lifetime dependencies (T7m).
   The recorded guard is in [world audio](../ports/xbox/native/game/native_world_audio_event.c).
2. Attribute progressive slowdown at the next major ready checkpoint (T7n), using
   actual CPU/GPU frame times and memory/resource trends.
3. Complete active CourseInput/Module restore ownership (E4d4e/j/k), then qualify
   restart and return/reentry. State4 restart source is reviewed and compiled.
4. Resolve the separate Player-input, career and geometry boundaries and complete
   controller/presentation failure, cancellation and reuse qualification.

Implementation is stopped pending owner direction. Runtime/image checks follow the
[workflow](../docs/active-workflow.md); no new run or screenshot is part of this update.
Exact binaries, source snapshots, input receipts and captures remain in ignored
local context. Original media, installed title and actual saves are preserved.
[Replay](Replay.md), historical row 47 and enclosing gameplay items remain open.
