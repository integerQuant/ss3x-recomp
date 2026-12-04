# Current handoff

Main owns gameplay and native Replay on `work/native-replay`.
Read [AGENTS](../AGENTS.md), [workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md) and [gameplay status](../knowledge/Gameplay%20status.md).

## Proven boundary

Normal Single Event → Zoe → Snow Jam reaches timer40/course21% and Pause.
Normal Pause Return resumes riding. Confirmed Restart fails in the last qualified
binary with UI `ENOTSUP` in State4. Geometry, event completion and frontend return
remain open. The separate later NPC input refusal remains unattributed.

## Production source checkpoint

Original restart calls root restart, selected-handler start, Player scalar clear,
State1 argument2 and Sound finish; State4 update/exit are no-ops.
Current native source admits State4 and preserves that request/Script order.
Handler startup, WScript/Avalanche reset and computer rebuild retain exact callers
through partial failure, checked abort, shutdown and reuse. Gameplay UI/result,
Player and Script/Sound service borrows rendezvous with Source.
Mission loading preserves Original synchronous polling and its frequency-based
alertable delay, real file progress and separate operation/cleanup errors.
Main and two independent workers reviewed the connected batch. One optimized
Debug production-title compilation/link passed with immutable source, audits off
and no reported warnings/errors. No game run qualifies this latest batch.

## Next native work

E4d4e/j/k remain: complete active CourseInput restoration under every Root parent.
Pause choice and States13/14/15 need exact nested scope and stage-zero abort
ownership. Module restore admission must precede destructive actor work; equal
selectors do not prove State2, State10 or special-state lifetime backing.
Keep the guard until those full contracts exist; omit no Original restore fields.
The ordinary mode-zero State4 path has no new statically proved refusal, but
restart/countdown/riding, competition, quit/return and reentry await qualification.
E4d3 alternate-mode producer remains unknown and distinct from saved Playback.
Full Replay, row47 and enclosing title scopes remain open. Maintain the checklist;
no new title runs until the next ready checkpoint and owner direction.
Preserve original inputs, installed title and saves. Commit substantial milestones;
remote pushes authorized; no PR merge requested. Evidence index stays local.
