# Replay input

[Replay](Replay.md)

## Physical input track

PC12b connects the [Player clock](../../../src/game/replay/player_domain_timing.c)
to the [packet track](../../../src/game/replay/replay_timing.c).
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
either output. [Timed file publication](File%20publication%20and%20playback.md#timed-file-publication) also checks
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
marks the tick. The [schedule](../../../src/game/gameplay/session/schedule.c)
requires the completed Player suffix and paused row before capture. It checks
the recording generation, step number, ordered roster, World count, legacy tick
and pause offset against the last committed packet. A V1 frame precedes the suffix. Timed
recording uses a separate checkpoint to capture matching actor state.

The [input image](../../../src/game/replay/player_causal_replay.c)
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
