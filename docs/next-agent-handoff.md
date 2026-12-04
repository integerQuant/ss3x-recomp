# Current handoff

Main owns gameplay and native Replay on `work/native-replay`.
Read [AGENTS](../AGENTS.md), [workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md) and [gameplay status](../knowledge/Gameplay%20status.md).
## Proven boundary

Normal Single Event → Zoe → Snow Jam reaches timer 40 seconds, course 21% and Pause.
T7l closes that finite checkpoint. Geometry, complete event, career and confirmed
frontend return remain open. Normal Pause resume now passes; Restart fails in UI.
Input/AI/shutdown repairs are committed and production-compiled, runtime-unqualified.
The separate later NPC input `ENOTSUP` remains unattributed; World retry completed.

## Current production checkpoint

E4d1 is complete as an implementation milestone: [Pause and return](../knowledge/Pause%20and%20return.md)
connects exact caller-owned Sound pause/resume, restart, immediate state requests,
Player reset/computer retirement and Script channel cancellation.
Every Countdown music consumer carries its actual operation token; startgate,
Scene/query, frontend menu and frame callers consume real child pending receipts.
Sound shutdown joins its own parents before refusing foreign continuations.
Both error categories survive cancellation, completed children advance once,
and module/Replay close guards retain live owners.
Main and two independent workers reviewed the connected source and corrections.
One optimized Debug production-title compilation/link passed, audits off, with
source immutable throughout. The next authorized run reaches racing and resumes
from Pause; confirming Restart returns UI `ENOTSUP` in gameplay State4.

## Next boundary

E4d4 is next: reconstruct the actual State4 Pause restart through its full native
state/handler/cleanup contracts. The current entry admits only States2/3; do not
simply lift the guard. This is the confirmed route's immediate refusal.
E4d2a closes finite Pause resume; E4d2 restart/quit/return/reentry remains open.
E4d3 alternate-mode producer remains unknown and distinct from saved Playback.
E4a–E4d runtime acceptance, full Replay, row47 and enclosing title scopes remain open.
T7k/T7k1 retain precise Player diagnostics and need actual qualification.
Optional input-gate allocation and alternate CourseInput triggers remain guarded.
Geometry remains unattributed. Preserve original inputs, installed title and saves.
Commit substantial milestones; remote pushes authorized, no PR merge requested.
