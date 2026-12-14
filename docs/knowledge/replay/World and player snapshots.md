# World and player snapshots

[Replay](Replay.md)

## Restored Mission controls

PC12d restores an independent Mission reader with its own held controls,
ordered revisions and action identity. It shares the live controller's
[selection and consumption logic](../../../src/game/gameplay/course/course_input.c).
A skipped read preserves the next revision. A selected read drains at most
one eligible revision, including at equal timestamps. Held reads clear edges.
A stale loan cannot consume a newer selection. The reader owns its queue
after the decoded image closes. Live installation still needs a matching
Mission producer and the coordinated World restore.

Both native builds and the CPU input and signed storage checks passed.
The isolated device round trip retained ten checkpoints in a 4,427,108 byte
slot with 60,000 six-rider packet rows and a 1 MiB base payload. All ten
restored the expected clock, packet position and Mission input. This size
covers declared component data only. Evidence is in
`.local/context/replay-mission-reader-20261211`.

## World timing and contact reactions

PC12e pairs the [World timing image](../../../src/game/grid/actors/actor_timing.c)
with the input checkpoint after the Player suffix. SSX3PT03 requires both
sections on every checkpoint. Either both decode for the same epoch, step,
World count, pause offset, legacy tick and roster or the cursor stays put.
Input-only callers reject the paired format. SSX3PT01 and SSX3PT02 still
decode independently. Releasing or trimming the packet also drops both images.

The World image tracks the ordered actor inventory, counter namespaces,
controller pose flags, class 4 motion units and pending class 4, class 5,
class 14 and rail reactions. BASIC actors preserve pending segments separately
from already published crossings and retain their script and endpoint flags.
Reapplication requires a matching reconstructed World. The Source owner checks
all actors and node counts before changing any of them. V1 guards still apply.
PC12f adds actor bodies and their collision definitions below. Live replacement
still needs synchronized script, Player impact, AI and event state.

Both native targets built. CPU tests covered wrapped crossings, both rail
classes, deformation, motion and torque values, duplicate identities,
malformed data and rejection of a different World step. The signed storage
test restored ten paired checkpoints with declared reaction values and
60,000 six-rider rows in 4,428,148 bytes. A corrupted World section left
the cursor, clock and readers unpublished. Evidence is in
`.local/context/replay-world-timing-20261211`. Populated course capture
and reapplication remain unqualified.

## Timed World actor records

PC12f uses the existing [actor snapshot writers](../../../src/game/grid/actors/actor_snapshot.c)
for buckets 1 and 8 within the paused checkpoint. The actor process scopes
the write to one frame, owner, World step and Source thread. The ordinary
V1 snapshot cannot use this path. SSX3WT02 carries both actor buckets and
the collision definitions referenced by roller controllers. SSX3WT01 is
still readable as timing data alone and cannot be used to install actors.

The [restore plan](../../../src/game/grid/actors/actor_restore_plan.c)
checks record boundaries, ordering dependencies and collision indices.
The checkpoint rejects inconsistent actor identities, controller variants,
object handles, node counts and duplicate force or velocity values that
disagree with the timing data. Reopening a frame imports collision definitions
through the course cache and acquires independent references before returning
it. Frame close releases them. The outer restore must own the frame until all
actor reads and cancellations finish.

Both native targets and the CPU World and signed storage checks passed.
A real class 18 actor with an empty hidden-path table went through the native
merge and both bucket writers. The 4,428,696 byte signed slot preserved its
records after actor retirement. Reopening produced identical bytes after the World image
closed. Mismatched ID and corrupt body checks passed. Evidence is in
`.local/context/replay-actor-bodies-20261211`. Other actor types, populated
collision imports, live replacement and the coordinated rollback are unqualified.

## Timed Player and script state

PC12g moves the timed keyframe decision ahead of the ordinary snapshot.
The [schedule](../../../src/game/gameplay/session/schedule.c) waits
for a completed suffix and paused clock. The [recording owner](../../../src/game/replay/replay_owner.c)
stages the next frame and matching checkpoint before releasing unprotected
frames. Each surviving frame must match the same ordered checkpoint. Timed
frames have a 256 KiB working limit. The file still uses compressed sections
and the existing 8 MiB bound.

The [split frame](../../../src/game/replay/replay_timed_state.c)
uses SSX3ST01. Its prefix carries the native process, services, module,
Player roster including Mission, avalanche, WScript programs, crowds and effects.
Focus follows the prefix. WT02 owns both actor buckets. Reconstruction inserts
those bytes before focus and retains their collision definitions separately
from the Player impact dictionary. Raw split frames cannot enter V1 restore.
The enclosing native file distinguishes timed records by their record type.
Timed import checks each pair and releases its detached readers and actor
resources before replacing any active frames. See [file publication](File%20publication%20and%20playback.md#timed-file-publication).

The [AI data](../../../src/game/replay/player_ai_timing.c) preserves
Computer and Computer Actor decisions, stage indices, sampling history, the
shared gameplay random stream and common Player speed and effect fields.
Outstanding decision receipts block capture. The [impact data](../../../src/game/replay/player_impact_replay.c)
preserves Manager order, object handles, collision definitions and indices,
notification progress and the sealed tail. Restored contacts retain real
objects and definitions. Closing an unaccepted exchange restores the prior
queues and counters.

Reconstruction requires an external restore scope. The reader validates
roster and binding identity, rebuilds private controller backlogs, checks the
rebuilt actor inventory and restores AI after native reconstruction. The seek
coordinates old impact retirement and native recovery before the scheduler
can join the restored World and readers.

Both builds and the isolated input, World and signed storage checks passed.
Numeric cases cover all four decision stages, common fields, full contact
queues, truncation, wrong pause offsets and invalid ordering. These checks
are isolated from gameplay restore and user-facing save and load.
The numeric blobs were 1,352 and 10,888 bytes. The separate signed PT03
storage case remained 4,428,696 bytes and excluded these blobs.
Evidence is in `.local/context/replay-full-state-20261211`.
