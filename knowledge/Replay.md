# Replay

Replay owns recording, Player/actor snapshots, retained frames, statistics,
restoration, timeline playback and file capture. Rider frames, event transitions,
course changes and result screens consume the real service.

## Timed physics admission

The [Replay owner](../ports/xbox/native/game/native_replay_owner.c) checks for a
non-recording path before the physics epoch changes or a pending state takes
ownership. States 14 and 15 retain their original return. States 10 and 13 and
the fully gated state 0 run their existing bookkeeping when no timeline, seek,
capture or forced transition intervenes. The V1 snapshot and restore paths
remain closed through the deferred Player suffix. Admission checks have scoped
CPU coverage. Ordinary 90 Hz recording and playback still require a versioned
format, event ownership and synchronized restore.

## Replay storage

Xbox and native file versions 1 through 3 retain 512 KiB payloads. The
[native encoder](../ports/xbox/native/game/native_replay_file.c) keeps version 3
when the packed data fits. Version 4 preserves the native frame layout and uses
the exact encoded length above 512 KiB. The owner considers 2–6 MiB reasonable.
The encoder limits payloads to 8 MiB for allocation safety. A 20-byte signature
follows the payload. Earlier padded version 4 lengths remain readable with
valid zero padding. The aggregate expansion limit is 32 MiB. Frame and input
record limits are unchanged.

The save manager captures before overwrite and checks the selected entry again
before crediting its space. On load the inspected size determines the signature
offset and the size of the borrowed buffer. Extended files require a complete
signed read and valid header and checksums before applying the leading state.
The original path retains early prefix handling. File publication still owns
dictionary import and validation. The device retains the existing delete and
replace sequence, so an interrupted overwrite can lose the previous slot.

Title and lifecycle builds passed. The CPU storage check covered size boundaries,
checksum rejection, buffer reuse, previous padding and signed device transfers
of 524,289, 2,097,325 and 5,242,849 payload bytes.
Actual UI save, overwrite, autoload and course restore remain unqualified.
Version 4 alone carries no 90 Hz timing. The private timed envelope and packet
writer still need the recording, event and restore owners.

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
Actor/consumer staging is integrated; Original fade data lacks required state.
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

Code: [owner](../ports/xbox/native/game/native_replay_owner.c),
[frames](../ports/xbox/native/game/native_replay_frames.c),
[snapshot](../ports/xbox/native/game/native_replay_snapshot.c),
[restore](../ports/xbox/native/game/native_replay_restore.c),
[timeline](../ports/xbox/native/game/native_replay_timeline.c) and
[files](../ports/xbox/native/game/native_replay_file.c).
