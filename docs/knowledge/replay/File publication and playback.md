# File publication and playback

[Replay](Replay.md)

## Timed file publication

The [timing reader](../../../src/game/replay/replay_timing.c)
walks packets from the earliest retained checkpoint to the declared end.
It rejects a checkpoint inside a row, a missing World image, mismatched
Replay ticks and unsupported transitions. Export and import share this check.

The [native publisher](../../../src/game/replay/replay_file.c)
reconstructs each paired frame privately, verifies script ownership and
retires temporary readers before resetting the old recording. Failed cleanup
keeps the candidate with its file image. On success Replay takes ownership
of the packet stream after frame and script publication. Module restore
recognizes assembled bytes and the recovery copy through the active seek,
its original frame loan and its restore scope.

Both builds, the pause and scheduler input checks and signed storage passed.
The numeric case covers the 40,000-tick track, incorrect ends, missing images,
a misplaced checkpoint and an epoch change with and without its checkpoint.
Before handing a timed save to the device, the writer decodes the packed
bytes with a private script catalog and collision cache. Autoload runs the
same check before applying the save prefix. The course publisher repeats it
with the actual course resources. Before replacing the current recording,
it checks each checkpoint against the loaded computer riders, Mission rider,
controller ports, shared input sources and action maps. A busy Player
releases the candidate before a retry. Live seek still reads the Mission
controller on its owning actor and verifies the rebuilt rider order. Steps
in a single row must share the pause offset.

Both builds and isolated input delivery, AI and signed storage checks passed.
Cases include a signed transfer round trip, missing inner frames in a sealed
envelope, a pause change inside a row, reordered selections and mismatched
rider types.

Timed Autoload now accepts files that pass the full private decode. The
reader matches Human count, selected slots, controller ports, character
and scheme against the saved selections. It checks that each checkpoint
can use the same computer riders and Mission assignment. Changes in which
riders update still require a checkpoint at the transition. The course gets
both participant words and the frame count from the nested file only after
validation and cleanup succeed. One [Crow's Nest file](../behavior/Save%20and%20playback%20fixes.md#timed-replay-loading)
played on Linux. Busy retry, event changes, camera controls and return to
recording still need qualification.

## Timed camera controls and file exit

The [timeline](../../../src/game/replay/replay_timeline.c) can cycle
cameras and redraw a paused view while the current Source row owns a paused
physics clock. Its restricted actor scope checks the Player and World owners,
generation and packet cursor. It cannot restore a snapshot or seek. A camera
cut clears camera interpolation. Cancelling drains the view work without
restoring the saved game. A partial camera exchange marks the session damaged.

The [Replay menu](../../../src/game/gameplay/ui/replay_ui.c)
releases the popup pause for save or exit. The current row completes
any outstanding Player work and releases the schedule. The menu continues
on the next Source update even if the initiating controller is unavailable.
A close can withdraw an outstanding request. The existing file stop and
frontend transition retain their own cancellation and retry paths.

Both native builds and isolated pause, input and pose checks passed. These
cover clock debt, input lifetime and pose cuts. The [file menu](Replay%20UI.md#save-replay-failure)
returned to Press Start. Check camera exchange separately.

## Local return from timed Replay

The [saved-frame owner](../../../src/game/replay/replay_owner.c)
keeps a local return frame outside the ten recorded slots. It requires
a completed row and released physics ownership. The
[timed seek](../../../src/game/replay/replay_timed_seek.c) captures
Mission and Player state, the World, scripts, AI and random state. It holds
collision definitions while temporarily parking pending impact queues.
Capture puts the queues back before playback starts.

Returning from a local save or exit captures the outgoing playback position
for rollback and releases its object loans. Native restore checks the original
Manager generation and tick before applying AI and rebinding impacts. Seek
and return propagate pending work from the native restore. On completion
Replay closes the detached readers and clears the packet cursor. The recorded
frames and input checkpoints stay paired for saving and subsequent playback.

Only a completed local return to recording can carry the restored Manager tick
and new physics epoch through camera and trigger restoration. The
[Source update](../../../src/game/gameplay/session/production_game_module.c)
waits for the last published input row. The
[scheduler](../../../src/game/gameplay/session/schedule.c) checks the
Manager generation, loaded roster, cleared pose history, input boundary and
previous recording before opening new readers. Pending startup keeps the row
until the readers and World are ready. It uses the epoch created by restore.
Ordinary recording startup remains guarded.

The first complete row of each epoch or rider change requires a paired frame,
including between regular capture ticks. The recorder captures before pause
or release, checks the proposed layout and protects those frames during
pruning and recycling. Exhausting eligible slots reports a capacity error.

Both optimized builds and isolated AI, scheduler, input, pause and signed
storage checks passed. Numeric cases include tick wrap, a two-step restart,
a rider change and rejection of partial rows. The [live save menu](Replay%20UI.md#save-replay-failure)
returned to playback and then standings. Recording restart and cancellation
remain open.
