# Gameplay status

The character-selection frontier is cleared. Normal Single Event → Zoe → Snow Jam
loads the native GameModule and races with six riders. The latest controlled run
reached 40 seconds and 21% course progress, then opened Pause. Correct geometry,
a complete event and return/reentry remain open.

## Evidence and limits

| Path | Established behavior | Remaining failure |
| --- | --- | --- |
| Earlier normal Single Event | Owner confirmed brief responsive play and NPC models. | Native `EINVAL` had no recorded child owner. |
| Resumed integrated Single Event | Real frontend, course load, intro skip and countdown execute the integrated frame batch. | `EINVAL` was captured in PlayerManager wake emission. |
| Same route with the wake production join repaired | Race timer advanced and HUD showed 34 MPH; steering and jump input were delivered through real uinput. | Presentation returned graphics `STATE`; retirement completed preserving the Source error. The original MAIN cause was not printed. |
| Essential MAIN-cause capture after lifetime repairs | Brief Snow Jam racing recurs; completed error retirement follows. | First MAIN failure is native-window `INPUT`; Source presentation `STATE` is secondary. Motorless rumble and disconnect lifetime repairs are in source. |
| Controller/lifetime qualification | Captured racing at 40 seconds, 21% progress, 46 MPH and second place; Pause opens. | Later Player input processing returns `ENOTSUP`. World retirement waits with `EAGAIN` then completes; frontend return is unqualified. |
| Earlier Conquer the Mountain | Course construction reached rider loading. | Roster returned `EBUSY`; retained cleanup and career entry remain unqualified. |

The observed wake and MAIN input stops did not recur in this controlled run.
Real uinput steering/jump requests were delivered; captures show changing rider
poses, course progress and score, but do not independently isolate each control's
effect. Quit selection was not established: the next capture showed resumed racing.
The later input-processing failure is distinct from the repaired MAIN input pump.
Overall process and renderer counters include menus/loading, not gameplay duration.
Physical feedback, disconnect/reconnect and complete normal shutdown remain open.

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
independently reviewed and compiled, with no later run. Physical output and
disconnect/failure variants remain unqualified.

## Next complete responsibilities

1. Attribute and implement the complete Player input consumer behind the new
   `ENOTSUP`, including real producers, submode variants and cancellation. Complete
   Shutdown must preserve operation and cleanup errors independently; the recorded
   World `EAGAIN` completed on retry and does not establish a World defect.
2. Complete [controller input](Controller%20input.md) physical/device lifecycle
   qualification and [graphics presentation](Graphics%20presentation.md) variants.
3. Qualify career loading/reset/abort and attribute corrupt World geometry using
   actual instance, stream, shader/combiner and clipping evidence.

The controlled qualification is complete; no further game runs are planned.
Exact binaries, source snapshots, input receipts and captures remain in ignored
local context. Original media, installed title and actual saves are preserved.
[Replay](Replay.md), historical row 47 and enclosing gameplay items remain open.
