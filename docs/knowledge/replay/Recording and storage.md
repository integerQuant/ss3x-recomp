# Recording and storage

[Replay](Replay.md)

## Fresh timed recording

The [scheduler](../../../src/game/gameplay/session/schedule.c) accepts
a guarded recording start after the original transition from Replay state 11
to 12. State two can put Player in state three at this boundary. A countdown
can instead leave Player in state four. Without a countdown, a pending
transition from state three to four is eligible at Replay state 12 when
the timed roster checks pass and no course phase is active or pending.
Entry requires a completed Player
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

The [Player dispatch](../../../src/game/player/manager/countdown.c)
owns the 180 countdown decrements and the subsequent race transition. A
physics step has no authority to decrement the counter. Timed startup and
Replay attachment accept a dispatched countdown or race phase. The existing
Manager block carries the counter, previous state and current state through
a seek. A pending recording start checks the phase and counter again.

[Start gate selection](../../../src/game/gameplay/states/state_transition.c)
can now retain the paused physics schedule and clear camera history for the
new layout. The same admission check applies to a pending transition and
one selected inside the update. If switching the computer groups would
change the selected riders, admission fails before the layout changes.

Both builds and isolated physics, AI and signed storage passed. The empty
Manager check covers all 180 decrements, premature race admission, the
transition at zero and the end phase. Populated start gate audio, layout,
changed riders, restored countdown and race playback remain unqualified.

## Recording events

The [Player packet owner](../../../src/game/replay/player_domain_timing.c)
opens a pending recording frame before the first World step of a checkpoint
row. Further steps on that row share the frame. The
[Replay owner](../../../src/game/replay/replay_owner.c) applies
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
The [state scheduler](../../../src/game/gameplay/states/state_transition.c)
can select the finish before Player runs, either from streaming or in
simulation. The original recording gate closes on entry. If physics has
already run, the [schedule](../../../src/game/gameplay/session/schedule.c)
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
[native encoder](../../../src/game/replay/replay_file.c) keeps version 3
when the packed data fits. Version 4 preserves the native frame layout and uses
the exact encoded length above 512 KiB. The owner considers 2–6 MiB reasonable.
The encoder limits payloads to 8 MiB for allocation safety. Legacy storage adds a 20-byte
signature. [Native storage](../host/Native%20installation.md#settings-and-saves) adds
a checksum of the same size. Earlier padded version 4 lengths remain readable with
valid zero padding. The aggregate expansion limit is 32 MiB. Frame and input
record limits are unchanged.

The save manager captures before overwrite, retains the [numbered save
name](../behavior/Save%20and%20playback%20fixes.md#numbered-replay-saves) and rechecks the selected entry.
Legacy signed storage deletes the existing slot before replacement, so
interruption can lose it. Native storage checks [space for staging and
backups](../behavior/Save%20and%20playback%20fixes.md#save-space-and-free-more-blocks).

On load the inspected size determines the footer offset and size of the
borrowed buffer. After a complete read and integrity check, [extended
Replay validation](../behavior/Save%20and%20playback%20fixes.md#extended-replay-validation) runs
before the leading state is applied. Xbox files retain early prefix handling.

Title and lifecycle builds passed. The CPU storage check covered size boundaries,
checksum rejection, buffer reuse, previous padding and signed device transfers
of 524,289, 2,097,325 and 5,242,849 payload bytes.
Actual UI save, overwrite, autoload and course restore remain unqualified.
Version 4 alone carries no 90 Hz timing. See [timed file publication](File%20publication%20and%20playback.md#timed-file-publication).
