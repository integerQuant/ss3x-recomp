# Seek and recovery

[Replay](Replay.md)

## Skipping between checkpoints

After a timed seek, the input cursor points one tick past the restored
checkpoint. Looking up the previous checkpoint using the raw cursor meant
LT could restore the same frame on every press. RT could skip an adjacent
checkpoint. The [timeline](../../../src/game/replay/replay_timeline.c)
compares each checkpoint in cursor units and chooses the first strictly
later or last strictly earlier position. Standard recordings use the
checkpoint tick directly. The frame reserved for returning to the live
game is never a skip destination.

The [input check](../../../tests/native/input/test_input_delivery.c)
covers both cursor conventions, adjacent checkpoints, gaps and boundaries.
On Linux at 1280 × 800 and 90 Hz physics, LT and RT moved repeatedly between
the start, tunnel, finish approach and final frame of a saved Launch Time
run. LT also worked after normal playback reached the end. All nine
camera selections were accessible. The copied save files stayed unchanged.

## Timed seek and recovery

PC12h connects the [timeline](../../../src/game/replay/replay_timeline.c)
to the [timed seek](../../../src/game/replay/replay_timed_seek.c).
Selection keeps the old frame and packet cursor until acceptance. Under the
external restore scope, the seek parks outgoing impacts, retains their collision
definitions and captures a recovery frame including Mission, AI and RNG.
Only a successful capture releases old object loans. Preparation restores
the chosen frame and keeps the new queue exchange reversible. Acceptance
retains a private position with the rebased paused clock, World image,
reader groups, backlogs and Mission revisions. It advances to the packet
after the completed suffix and releases the recorded frame loan.

After physics releases a BASIC actor, the private recovery frame can hold
up to 17 ordered pairs of positions. The [BASIC writer](../../../src/game/replay/grid_basic_replay_prefix.c)
stores the count in the recovery suffix and the pairs before any class 2 or 3
fields. Ordinary snapshots and saved Replay files keep their existing layout.
The [restore plan](../../../src/game/grid/actors/actor_restore_plan.c)
checks the owning frame, count, bounds and finite positions before assigning
record views. Rebuilt actors recover the [crossings](../gameplay/Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
until their next native update. The motion check covers all three classes,
a wrap, a full set of ranges, corrupt data and unchanged ordinary records.

Cancellation first undoes the new impact exchange. After destructive work
it joins native abort and restores the recovery frame before rebinding old
impacts by object handle and definition index. Failed recovery marks the game
damaged. The restore scope remains held until cleanup completes. This path
requires a quiescent Manager and closed physics domain. Runtime cancellation,
populated imports, actor replacement, events and exact World reapplication
remain unqualified.

Both optimized builds and the isolated delivery, decoded input and signed
storage checks passed. Reset accepts the larger timed buffer and restores
the standard write limit. Numeric coverage includes a one-second pause,
a rejected epoch crossing and nine 6,000-step checkpoint intervals. Each
step checks six packet pairs and rejects an early cutoff before advancing
the clock and cursor together. See `.local/context/replay-timed-seek-20261211`.

## Rejoining timed physics

PC12i gives the [gameplay schedule](../../../src/game/gameplay/session/schedule.c)
a guarded path for an accepted seek. It checks the newly bound Manager,
consumed input boundary, actor inventory, packet position and next legacy
tick before adopting a paused checkpoint. The [World process](../../../src/game/grid/actors/actor_process.c)
reapplies saved contact units, motion, counters and BASIC crossing state.
Only a normal entry converts forces from the previous tick rate.

The [Player step](../../../src/game/replay/player_domain_timing.c)
uses recorded packets for Human and Mission riders. It still executes AI
decisions and requires their packets to match. Shared decoded groups and
Mission revisions are borrowed from private readers. Live controller
snapshots stay outside playback. A successful final pose and World step
commit the ordered inputs, recorded clock and cursor. Abort releases loans
and rolls back the partial read mask. The position remains owned by Replay
until replacement, reset or shutdown.

The [Source update](../../../src/game/gameplay/session/production_game_module.c)
can join an accepted timed seek using the row consumed during restore.
The [game loop](../../../src/game/services/process/game_loop.c) waits for the
recorded group of steps before consuming the next host row. A row that arrives
early or late uses a pause point inside the completed wall-clock interval.
Resuming at that point preserves any physics work already due. A user pause
shifts the origin only by the duration of that pause.

Replay progress advances when Player finishes the row. Pausing or stepping
retains the readers. Seeking releases the schedule before the next restore.
The last row retires the schedule and pauses or returns to the loop selection.
A change of epoch or rider order requires the exact next Replay tick and
a checkpoint covering the entire new row. Gaps and missing checkpoints
leave playback paused. The [timeline](../../../src/game/replay/replay_timeline.c)
uses its existing restore and camera continuation for a supported transition.
Human input for an owned recording goes through the physical packet writer
once. See [fresh timed recording](Recording%20and%20storage.md#fresh-timed-recording) for entry conditions.

Both builds and isolated input, pose, World and signed storage checks passed
with 36,000 row completions, 18,000 additional steps and one end boundary.
The numeric checks covered tick wrap, roster and epoch changes, invalid
checkpoints and clock debt. Populated transitions, control events and return
to recording still need qualification.

Both native builds and the isolated input, pose, World and signed storage
checks passed. The recorded-clock check sampled 108,000 presentation slots
across 54,000 steps at 180 FPS. Each interval had an initial and a halfway
sample, and the next deadline required physics completion before presentation.
This is CPU scheduling evidence. It does not establish GPU performance,
live trajectory equivalence or populated playback. Evidence is in
`.local/context/replay-step-join-20261211`.
