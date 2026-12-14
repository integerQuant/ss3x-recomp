# Gameplay speech

Course entry, countdown, timed announcements, pause and ordinary Speech update
share the real voice streams. Their native continuations must preserve original
call order while file/stream cleanup remains pending. Each caller owns its reset;
a different caller cannot resume or cancel that receipt.

## Production callers

[Course entry](../ports/xbox/native/game/gameplay/gameplay_course_phase.c) now executes
the original conditional DJ-voice stop through the native Sound service. It retains
the selected operation rather than repeating the live sequence test during a wait.
Previously this actual branch returned unsupported despite having native backing.
Entry abort, phase leave and channel shutdown join the child before releasing Script.
Simulation and streaming distinguish that retained wait from its actual failure;
Replay admission refuses a still-owned entry operation.

[Speech reset](../ports/xbox/native/game/audio/sound_speech.c) reserves the actual
receipt and retains the real stream until cleanup completes. Course entry,
announcements, pause, mode start and deferred cues have separate receipts. Missing
voices keep the original decline. Foreign cancellation does not consume another
caller's reset. Voice retirement first joins its own deferred cue; other owners
must retire their children before Sound can close or replace the voices.

## Announcement and update order

[Timed announcements](../ports/xbox/native/game/audio/sound_gameplay_events.c)
retain both original reset calls, eligibility, mapping, language selection, request
enqueue and group processing across every required announcement variant. A pending
reset is no longer latched as a terminal busy failure. Cancellation joins each
owned receipt before retiring dispatch, callbacks or the actual Player loan.

[Deferred cues](../ports/xbox/native/game/physics/sound_finish_dj.c) retain their
selected action, arguments and PlayerManager loan until completion or cancellation.
An empty queue declines before requiring gameplay ownership, as in Original. The
native dispatcher previously reversed that order and stopped frontend Speech with
`ENODATA`; actual queued and retained cues still require their real Manager.
The priority chain now matches the original dispatcher; a byte outside that chain
is no longer interpreted as an extra DJ cue. Real pending bytes clear at their
original successful consumption points, including the separate Player action.

Speech update retains per-voice readiness, dispatch, prefetch and processing stages.
A resumed wait no longer rechecks readiness or repeats the completed dispatch.
Timers advance only after the complete original update. Cancellation joins the
retained cue before discarding update state. Failures survive through native
Sound-frame retirement even when their numeric value also denotes a wait.

## Evidence and limits

Original mapped instructions establish the course-entry predicate, cue arguments,
dispatch priorities and consumption order. Native callers, initialization, partial
work, cancellation, voice replacement, shutdown and reuse were reviewed together.
The connected source batch is reviewed; the production title compiles and links.

The resumed title exposed the frontend empty-dispatch regression. After correction,
normal movie/frontend/event entry and racing pass that boundary in the actual title.
This qualifies the empty decline; the wider Speech lifecycle remains open. Actual timing, audible
output, interruption, language reload and complete event/return behavior remain
open. The recorded gameplay and career errors have not been attributed to these
repairs. [Gameplay frames](Gameplay%20frames.md) and the [checklist](Work%20checklist.md)
retain their wider acceptance boundaries.
