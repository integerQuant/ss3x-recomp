# Gameplay status

The character-selection frontier is cleared. Normal Single Event → Zoe → Snow Jam
loads the native GameModule and reaches racing with six riders. Sustained play,
correct geometry, a complete event and return/reentry remain open.

## Evidence and limits

| Path | Established behavior | Remaining failure |
| --- | --- | --- |
| Earlier normal Single Event | Owner confirmed brief responsive play and NPC models. | Native `EINVAL` had no recorded child owner. |
| Resumed integrated Single Event | Real frontend, course load, intro skip and countdown execute the integrated frame batch. | `EINVAL` was captured in PlayerManager wake emission. |
| Same route with the wake production join repaired | Race timer advanced and HUD showed 34 MPH; steering and jump input were delivered through real uinput. | Presentation returned graphics `STATE`; retirement completed preserving the Source error. The original MAIN cause was not printed. |
| Essential MAIN-cause capture after lifetime repairs | Brief Snow Jam racing recurs; completed error retirement follows. | First MAIN failure is native-window `INPUT`; Source presentation `STATE` is secondary. Motorless rumble and disconnect lifetime repairs are in source. |
| Earlier Conquer the Mountain | Course construction reached rider loading. | Roster returned `EBUSY`; retained cleanup and career entry remain unqualified. |

The new race capture clears the observed wake stop for that route. It does not
establish sustained riding, a successful jump or a measured steering response;
the later capture occurred after the title exited and is not game evidence.
Overall runtime and renderer counters include menus/loading, not gameplay duration.
No segmentation fault was recorded. Error retirement is distinct from successful
normal gameplay shutdown. Physical-controller qualification remains separate.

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
latest input repairs remain runtime-unverified.

## Next complete responsibilities

1. Complete [controller input](Controller%20input.md) capability/output and typed
   disconnect/reuse contracts. Preserve actual backend failures and device owners.
   [Graphics presentation](Graphics%20presentation.md) retains its separate source
   lifetime repairs and remaining qualification.
2. Qualify the reviewed career loading/reset/abort contract through real entry.
3. Attribute corrupt World geometry through actual instance transforms, descriptor
   scales, vertex/index streams, shader/combiner/clipping and queued readers.

Main owns heavy source development. New game runs are stopped; the single essential
MAIN-cause capture is complete. Review whole native contracts before combined builds.
Exact binaries, source snapshots, input receipts and captures remain in ignored
local context. Original media, installed title and actual saves are preserved.
[Replay](Replay.md), historical row 47 and enclosing gameplay items remain open.
