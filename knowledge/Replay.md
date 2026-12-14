# Replay

Replay owns recording, Player/actor snapshots, retained frames, statistics,
restoration, timeline playback and file capture. Rider frames, event transitions,
course changes and result screens consume the real service.

## Timed physics admission

The [Replay owner](../ports/xbox/native/game/replay/replay_owner.c) checks clean
recording entry or inactive Replay before changing the physics epoch. States 14 and 15 retain their original return. States 10 and 13 and
the fully gated state 0 run their existing bookkeeping when no timeline, seek,
capture or forced transition intervenes. The V1 snapshot and restore paths
remain closed through the deferred Player suffix. Admission checks have scoped
CPU coverage. Populated timed recording, playback and synchronized restore
still require owner qualification.

## Physical input track

PC12b connects the [Player clock](../ports/xbox/native/game/replay/player_domain_timing.c)
to the [packet track](../ports/xbox/native/game/replay/replay_timing.c).
World preparation binds the Replay owner and the selected roster. The recording
branch reserves the next row before World mutation. Each actual virtual input
read must arrive once, in roster order, before its submode runs. Completion
requires the same roster, physics stamp, World count and all selected reads.
Clock completion is checked on a copy. The writer publishes only after releasing
the causal input loans. Abort drops the pending row. Reset, close and V1 file
transfer respect writer ownership. Gated states retain no packet bytes.
During live recording, an early row waits for a real due physics step. Its
checkpoint time cannot precede that step. The consumed row timestamp stays
separate for input synchronization. Playback uses its recorded grouping.

The SSX3PT01 section preserves both input words for each of up to six riders.
The first retained row and subsequent epoch starts carry absolute step, World
step and accumulated pause duration within that epoch. Contiguous steps store
pause changes, the original tick and ordered roster. The cutoff uses the
ceiling of step times one second divided by 90, plus paused nanoseconds.
Allocation is bounded by an 8 MiB row budget. Capacity failure preserves the
retained rows. Stream seek, ordered reads, rollback, prefix trimming and branch
truncation operate on packet history. Full keyframe retention still needs to
drive these operations.

The SSX3RT01 envelope contains a native version 3 or 4 payload and a packet
section. It shares the leading save record and preserves every original byte.
Timed slots always use exact extended lengths, so the original 512 KiB early
prefix restore cannot precede timed format admission. The decoder checks the
outer and nested headers, lengths, checksums and track digest before publishing
either output. [Timed file publication](#timed-file-publication) also checks
the nested frames and rider bindings before Autoload applies the prefix.

Both native builds passed. CPU checks exercised missing and duplicate reads,
roster changes, pause and tick rollover, cancellation, seek, trim and rollback.
Signed device transfers of 524,476 and 4,408,708 bytes round-tripped the original
storage test payloads and one and 60,000 six-rider rows respectively. A swapped
byte pair preserved the outer sum and failed track validation. These are codec
and device checks. No gameplay recording, UI or restore was exercised.
Evidence is in `.local/context/replay-track-20261211` and
`.local/context/timed-slot-20261211` as well as their validation logs.

## Input checkpoints

PC12c adds the input part of a timed checkpoint. The regular recording frame
marks the tick. The [schedule](../ports/xbox/native/game/gameplay/gameplay_schedule.c)
requires the completed Player suffix and paused row before capture. It checks
the recording generation, step number, ordered roster, World count, legacy tick
and pause offset against the last committed packet. A V1 frame precedes the suffix. Timed
recording uses a separate checkpoint to capture matching actor state.

The [input image](../ports/xbox/native/game/replay/player_causal_replay.c)
stores one reader per shared Source, port assignments, action bindings by
instruction index, deferred controls, and the held and queued Mission revisions.
The decoder preserves calibration, repeat counters, committed controls, any
claimed sample and remaining observations. A relative lead time preserves
intervals starting before the clock baseline. Restored readers use private
timelines with fresh generations. Live controllers remain untouched.

SSX3PT02 appends up to ten checksummed input images to the packet rows.
SSX3PT01 remains the packet-only representation. Frame recycling drops the
matching tick. Trim rebases retained indices and truncation drops later images.
Successful restore reconstructs a paused clock and positions the packet cursor
after the completed step. A failed reader restore leaves the cursor unchanged.
The 8 MiB packed limit applies to the whole timed slot.

Both native builds and the decoded input, delivery and timeline CPU checks
passed. Declared input rows exercised a pending release followed by another
unread row, a new clock origin, invalid revision order, corruption, failed
restore, trim and branch truncation. Evidence is in
`.local/context/replay-input-image-20261211`. Live Mission installation,
actor and contact state, AI, RNG, events, save dispatch and coordinated
gameplay rollback remain open.

## Restored Mission controls

PC12d restores an independent Mission reader with its own held controls,
ordered revisions and action identity. It shares the live controller's
[selection and consumption logic](../ports/xbox/native/game/gameplay/gameplay_course_input.c).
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

PC12e pairs the [World timing image](../ports/xbox/native/game/grid/grid_actor_timing.c)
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

PC12f uses the existing [actor snapshot writers](../ports/xbox/native/game/grid/grid_actor_snapshot.c)
for buckets 1 and 8 within the paused checkpoint. The actor process scopes
the write to one frame, owner, World step and Source thread. The ordinary
V1 snapshot cannot use this path. SSX3WT02 carries both actor buckets and
the collision definitions referenced by roller controllers. SSX3WT01 is
still readable as timing data alone and cannot be used to install actors.

The [restore plan](../ports/xbox/native/game/grid/grid_actor_restore_plan.c)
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
The [schedule](../ports/xbox/native/game/gameplay/gameplay_schedule.c) waits
for a completed suffix and paused clock. The [recording owner](../ports/xbox/native/game/replay/replay_owner.c)
stages the next frame and matching checkpoint before releasing unprotected
frames. Each surviving frame must match the same ordered checkpoint. Timed
frames have a 256 KiB working limit. The file still uses compressed sections
and the existing 8 MiB bound.

The [split frame](../ports/xbox/native/game/replay/replay_timed_state.c)
uses SSX3ST01. Its prefix carries the native process, services, module,
Player roster including Mission, avalanche, WScript programs, crowds and effects.
Focus follows the prefix. WT02 owns both actor buckets. Reconstruction inserts
those bytes before focus and retains their collision definitions separately
from the Player impact dictionary. Raw split frames cannot enter V1 restore.
The enclosing native file distinguishes timed records by their record type.
Timed import checks each pair and releases its detached readers and actor
resources before replacing any active frames. See [file publication](#timed-file-publication).

The [AI data](../ports/xbox/native/game/replay/player_ai_timing.c) preserves
Computer and Computer Actor decisions, stage indices, sampling history, the
shared gameplay random stream and common Player speed and effect fields.
Outstanding decision receipts block capture. The [impact data](../ports/xbox/native/game/replay/player_impact_replay.c)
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

## Timed seek and recovery

PC12h connects the [timeline](../ports/xbox/native/game/replay/replay_timeline.c)
to the [timed seek](../ports/xbox/native/game/replay/replay_timed_seek.c).
Selection keeps the old frame and packet cursor until acceptance. Under the
external restore scope, the seek parks outgoing impacts, retains their collision
definitions and captures a recovery frame including Mission, AI and RNG.
Only a successful capture releases old object loans. Preparation restores
the chosen frame and keeps the new queue exchange reversible. Acceptance
retains a private position with the rebased paused clock, World image,
reader groups, backlogs and Mission revisions. It advances to the packet
after the completed suffix and releases the recorded frame loan.

After physics releases a BASIC actor, the private recovery frame can hold
up to 17 ordered pairs of positions. The [BASIC writer](../ports/xbox/native/game/replay/grid_basic_replay_prefix.c)
stores the count in the recovery suffix and the pairs before any class 2 or 3
fields. Ordinary snapshots and saved Replay files keep their existing layout.
The [restore plan](../ports/xbox/native/game/grid/grid_actor_restore_plan.c)
checks the owning frame, count, bounds and finite positions before assigning
record views. Rebuilt actors recover the [crossings](Gameplay%20frames.md#high-refresh-rendering-and-90-hz-physics)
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

PC12i gives the [gameplay schedule](../ports/xbox/native/game/gameplay/gameplay_schedule.c)
a guarded path for an accepted seek. It checks the newly bound Manager,
consumed input boundary, actor inventory, packet position and next legacy
tick before adopting a paused checkpoint. The [World process](../ports/xbox/native/game/grid/grid_actor_process.c)
reapplies saved contact units, motion, counters and BASIC crossing state.
Only a normal entry converts forces from the previous tick rate.

The [Player step](../ports/xbox/native/game/replay/player_domain_timing.c)
uses recorded packets for Human and Mission riders. It still executes AI
decisions and requires their packets to match. Shared decoded groups and
Mission revisions are borrowed from private readers. Live controller
snapshots stay outside playback. A successful final pose and World step
commit the ordered inputs, recorded clock and cursor. Abort releases loans
and rolls back the partial read mask. The position remains owned by Replay
until replacement, reset or shutdown.

The [Source update](../ports/xbox/native/game/gameplay/production_game_module.c)
can join an accepted timed seek using the row consumed during restore.
The [game loop](../ports/xbox/native/game/services/game_loop.c) waits for the
recorded group of steps before consuming the next host row. A row that arrives
early or late uses a pause point inside the completed wall-clock interval.
Resuming at that point preserves any physics work already due. A user pause
shifts the origin only by the duration of that pause.

Replay progress advances when Player finishes the row. Pausing or stepping
retains the readers. Seeking releases the schedule before the next restore.
The last row retires the schedule and pauses or returns to the loop selection.
A change of epoch or rider order requires the exact next Replay tick and
a checkpoint covering the entire new row. Gaps and missing checkpoints
leave playback paused. The [timeline](../ports/xbox/native/game/replay/replay_timeline.c)
uses its existing restore and camera continuation for a supported transition.
Human input for an owned recording goes through the physical packet writer
once. See [fresh timed recording](#fresh-timed-recording) for entry conditions.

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

## Timed file publication

The [timing reader](../ports/xbox/native/game/replay/replay_timing.c)
walks packets from the earliest retained checkpoint to the declared end.
It rejects a checkpoint inside a row, a missing World image, mismatched
Replay ticks and unsupported transitions. Export and import share this check.

The [native publisher](../ports/xbox/native/game/replay/replay_file.c)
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
validation and cleanup succeed. Populated publication, busy retry, events,
camera controls, exit and return to recording need owner qualification.

## Timed camera controls and file exit

The [timeline](../ports/xbox/native/game/replay/replay_timeline.c) can cycle
cameras and redraw a paused view while the current Source row owns a paused
physics clock. Its restricted actor scope checks the Player and World owners,
generation and packet cursor. It cannot restore a snapshot or seek. A camera
cut clears camera interpolation. Cancelling drains the view work without
restoring the saved game. A partial camera exchange marks the session damaged.

The [Replay menu](../ports/xbox/native/game/gameplay/gameplay_replay_ui.c)
releases the popup pause for save or exit. The current row completes
any outstanding Player work and releases the schedule. The menu continues
on the next Source update even if the initiating controller is unavailable.
A close can withdraw an outstanding request. The existing file stop and
frontend transition retain their own cancellation and retry paths.

Both native builds and isolated pause, input and pose checks passed. These
cover clock debt, input lifetime and pose cuts. The menu and camera exchange
still require an authorized run.

## Local return from timed Replay

The [saved-frame owner](../ports/xbox/native/game/replay/replay_owner.c)
keeps a local return frame outside the ten recorded slots. It requires
a completed row and released physics ownership. The
[timed seek](../ports/xbox/native/game/replay/replay_timed_seek.c) captures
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
[Source update](../ports/xbox/native/game/gameplay/production_game_module.c)
waits for the last published input row. The
[scheduler](../ports/xbox/native/game/gameplay/gameplay_schedule.c) checks the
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
a rider change and rejection of partial rows. Populated return, restart,
cancellation and save-menu operation remain unqualified.

## Fresh timed recording

The [scheduler](../ports/xbox/native/game/gameplay/gameplay_schedule.c) accepts
a guarded recording start after the original transition from Replay state 11
to 12. State two can put Player in state three at this boundary. A countdown
can instead leave Player in state four. Entry requires a completed Player
pose, empty Replay channels, all ten available frames and no outstanding loans.
It never discards a previous recording to switch clocks.

The scheduler retains the Replay owner and Player tick through a pending
start. It checks the human channels again after the new epoch, World and
Player clock share the same input boundary. Only then can the first physical
packet start a recording at Replay tick zero. Abort releases the schedule.
A confirmed 90 Hz request can enter here automatically. A countdown that
would replace the roster stays on the regular path.

Both builds and isolated input, pose and signed storage checks passed.
The Replay component covered the original start transition, one and two
channels, a missing second channel, existing input, a pending packet, first
frame ownership and cancellation. Populated startup and recording rows with
no physics work remain open.

## Countdown and race

The [Player dispatch](../ports/xbox/native/game/player/player_manager_countdown.c)
owns the 180 countdown decrements and the subsequent race transition. A
physics step has no authority to decrement the counter. Timed startup and
Replay attachment accept a dispatched countdown or race phase. The existing
Manager block carries the counter, previous state and current state through
a seek. A pending recording start checks the phase and counter again.

[Start gate selection](../ports/xbox/native/game/gameplay/gameplay_state_transition.c)
can now retain the paused physics schedule and clear camera history for the
new layout. The same admission check applies to a pending transition and
one selected inside the update. If switching the computer groups would
change the selected riders, admission fails before the layout changes.

Both builds and isolated physics, AI and signed storage passed. The empty
Manager check covers all 180 decrements, premature race admission, the
transition at zero and the end phase. Populated start gate audio, layout,
changed riders, restored countdown and race playback remain unqualified.

## Recording events

The [Player packet owner](../ports/xbox/native/game/replay/player_domain_timing.c)
opens a pending recording frame before the first World step of a checkpoint
row. Further steps on that row share the frame. The
[Replay owner](../ports/xbox/native/game/replay/replay_owner.c) applies
course checkpoint bits, rider score weights and cancellations there. Existing
statistics loans still refer to their original frame. Weight selection
includes the pending frame once, after the published frames.

Publication moves active references to the retained slot. Until then, save,
seek and reset cannot borrow the pending frame. Abort restores the earlier
masks, weights and statistics and drops the unfinished row’s packets.
Highlight requests wait for row completion and schedule release. A finish
requested after the Player update retains the final row before release.
The recording stop gate checks the final packet and frame together.

Both builds and isolated input, scheduler and signed storage checks passed.
The numeric recording check covered two packets sharing a frame, rejection
of a generation change, cancellation and pool reuse. Actual rider scores,
highlight selection and course finish still need populated qualification.
The [state scheduler](../ports/xbox/native/game/gameplay/gameplay_state_transition.c)
can select the finish before Player runs, either from streaming or in
simulation. The original recording gate closes on entry. If physics has
already run, the [schedule](../ports/xbox/native/game/gameplay/gameplay_schedule.c)
keeps that work through the final Player update. Replay advances once at
completion. It then captures the terminal checkpoint and releases the
schedule. A finish with no new steps uses the previous completed range.

If the update is suspended, Replay holds the decoded inputs, Mission revisions
and row time from the first paused boundary while live input continues to
synchronize. Publication checks the roster, controls and input sources again.
Abort and normal retirement release the held image.

Both builds and isolated input, pause and signed storage checks passed.
The packet checks cover partial rows, mixed riders, clock changes, stale World
steps and overlapping checkpoints. The mapped original Replay methods clear
and consume the highlight pointer. No nonzero assignment has been identified
there. Highlight selection requires evidence from an actual producer.

## Replay storage

Xbox and native file versions 1 through 3 retain 512 KiB payloads. The
[native encoder](../ports/xbox/native/game/replay/replay_file.c) keeps version 3
when the packed data fits. Version 4 preserves the native frame layout and uses
the exact encoded length above 512 KiB. The owner considers 2–6 MiB reasonable.
The encoder limits payloads to 8 MiB for allocation safety. Legacy storage adds a 20-byte
signature. [Native storage](Native%20installation.md#settings-and-saves) adds
a checksum of the same size. Earlier padded version 4 lengths remain readable with
valid zero padding. The aggregate expansion limit is 32 MiB. Frame and input
record limits are unchanged.

The save manager captures before overwrite, retains the [numbered save
name](Known%20behavior.md#numbered-replay-saves) and rechecks the selected entry.
Legacy signed storage deletes the existing slot before replacement, so
interruption can lose it. Native storage checks [space for staging and
backups](Known%20behavior.md#save-space-and-free-more-blocks).

On load the inspected size determines the footer offset and size of the
borrowed buffer. After a complete read and integrity check, [extended
Replay validation](Known%20behavior.md#extended-replay-validation) runs
before the leading state is applied. Xbox files retain early prefix handling.

Title and lifecycle builds passed. The CPU storage check covered size boundaries,
checksum rejection, buffer reuse, previous padding and signed device transfers
of 524,289, 2,097,325 and 5,242,849 payload bytes.
Actual UI save, overwrite, autoload and course restore remain unqualified.
Version 4 alone carries no 90 Hz timing. See [timed file publication](#timed-file-publication).

## Current implementation

The work branch integrates recording/input history, frame/statistics ownership,
paired native Player/actor codecs, restore/recovery, timeline/controls, music,
manual/orbit/authored cameras, Replay/save UI and saved Playback loading/State16.
Serialized restore ownership joins the actual actor, scheduler, audio, Script and
World borrowers. These connected changes are consolidated into the production source checkpoint;
whole-service runtime acceptance remains open.

[Pause and return](Pause%20and%20return.md) owns the current caller-identified
begin/stop and restore dependency batch. Genuine stream I/O receipts propagate
through music and restore; retained frames or mixer workspaces alone do not prove
asynchronous progress. Actor cleanup joins exact object borrowers and carries
independent operation/cleanup errors through its real callers. This batch is
source-reviewed and production-title compiled, with no new runtime qualification.

Reset preflights external frame loans, then clears Replay-owned associations and
retires actual frame dictionaries. Suspended actor merges retain their operation.
Restore releases collision/nearby-query loans only after live consumers end.
Actual frame execution is distinct from retained frame ownership, allowing the
original nested metric-reset callback without admitting foreign or reentrant work.

Native file capture retains genuine frames and exports typed program and collision
definitions. Frames retain their actual collision backing across live replacement.
NativeV1 files have an explicit native format; Original files use their authentic
Huffman decoder and typed conversion before native restoration. Player/Focus,
module, Script, service, actor and scalar conversion are integrated. Complete
Roller physics, controller, query and rendering consumers are integrated, unverified.
Actor staging includes [original fade cleanup](Replay%20actors.md#original-fade-records).
Original data that lost meaningful state cannot acquire invented replacement values.

Save cancellation retires the real context/device and manager write owners
together. Saved Playback takes a roster-bound stream loan when admitting the
actual file branch, retaining it through construction, publication or abort.
Neither path can release backing while its real consumer remains active.

## Current checkpoint

Actor/restore source readiness is reviewed. Real clone production and captured
initialization order, Surface/Crowd/effect adoption, partial/committed abort, Rails,
Script replacement and exact collision dictionaries are integrated. Nearby and
impact ownership distinguish live readers from historical allocations. Callback
traversals retain actual actors and advance cursors before retired nodes are freed.
The major runtime check passed two real course lifetimes with 92 captured actors,
truncation/abort/recovery, repeated restoration/RNG, saved return and body/module
retirement. The overall run failed later in an obsolete outer collision-cache
assertion; its full tree-identity/retirement/reload expectations are reconciled
and await verification with the next substantial package. This scoped evidence
does not qualify the whole Replay service.

Signing initialization and the full current File/stream/Movie/Save, Sound/Script,
World/Grid, Player/state and UI/Module cancellation source are now integrated.
Previously absent native child joins are implemented. Both production title and
lifecycle targets pass the combined optimized Debug build. The integrated UI/file lifecycle run failed at movie ordered close; production
Movie callback waiting is now repaired and actual title startup/menu progression
passes. The full UI/file lifecycle has not been rerun with that repair. UI/save/load
and whole-service acceptance remain unqualified; actual host-close cleanup remains
open. Historical roster/Grid failures have no new runtime qualification.
Separate alternate-mode guards remain.
Native camera-three and nonempty MenuSys producer qualification retain explicit
coverage limits. No genuine Original saved Replay input has been established.
The [contract](Replay%20contract.md) records readiness and qualification boundaries;
the [backlog](Port%20backlog.md) tracks wider dependencies.

No Replay checklist item is closed. Historical acceptance limits remain intact.
The historical class-zero recovery timeout has no newly verified cause.

## Ownership

Player/World identity, frame payloads and program resources outlive their actual
continuations. Partial children remain owned until consumed; completed cleanup
errors retain their first error. No camera, Script, frame or external reader may
outlive its backing. [Contract](Replay%20contract.md) and
[actor coverage](Replay%20actors.md) track the required native responsibilities.

Code: [owner](../ports/xbox/native/game/replay/replay_owner.c),
[frames](../ports/xbox/native/game/replay/replay_frames.c),
[snapshot](../ports/xbox/native/game/replay/replay_snapshot.c),
[restore](../ports/xbox/native/game/replay/replay_restore.c),
[timeline](../ports/xbox/native/game/replay/replay_timeline.c) and
[files](../ports/xbox/native/game/replay/replay_file.c).
