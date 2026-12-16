# Save and playback fixes

[Known behavior](../Known%20behavior.md)

## Numbered Replay saves

Xbox uses the localized Replay name followed by the selected slot number
for both creation and writing. The USA common language file supplies
`Replay`. Native creation included the number, but the payload writer
looked up the bare name again. It could miss the new folder or write to
another one after an overwrite had already removed the previous save.

The [manager](../../../src/game/services/saves/save_manager.c) retains one
name for directory creation, image and signed payload. The four menu rows
match the complete prefix and final digit. A changed Replay destination
stops an overwrite before deletion. The [device](../../../src/game/services/saves/save_device.c)
refuses ambiguous metadata names on read, write or delete. On the host a
wildcard could count a different file from the one the worker opens.
Inspection now checks the exact `Data.ssx` path and the manager requires
regular metadata, image and data files before marking the entry valid.

An [isolated check](../../../tests/native/platform/test_save_device.c) used
the locale fallback and saved slots 4, 2, 1 and 3. It rescanned and read
each signed payload byte for byte, checked the unnumbered folder stayed
untouched, and covered a stray file, a directory named `Data.ssx` and a
duplicate name on read. Two [live saves](../replay/Replay%20UI.md#save-replay-failure) also reached
empty slots through the menu. Overwrite remains open. [Interrupted replacement](../replay/Recording%20and%20storage.md#replay-storage) remains
a risk.

## Save space and Free More Blocks

Xbox counts space in 16 KiB blocks. At startup it totals the missing
settings, profile and Replay requirements and passes that total to the
Dashboard if the player chooses **Free More Blocks**. The port used a
signed count that turned negative at 32 TiB free and became zero at 64 TiB.
The [manager](../../../src/game/services/saves/save_manager.c) now keeps a
64-bit count of whole blocks through selection and display.

An extended Replay overwrite used to credit the old slot before writing.
The [local device](../../../src/game/services/saves/save_device.c) retains
the live file during staging. [Backup rotation](../../../src/game/services/saves/save_publication.c)
copies it once, even with several backups. The manager now checks space
before changing a Replay, profile or settings slot. Replacing a 4 MiB
Replay of equal size needs 260 free blocks with backups off or 517 with
backups on, including the integrity trailer and save overhead. Free space
can still change during a write.

[Autoload](../../../src/game/services/saves/autoload_context.c) used to stop
with `ENOTSUP` on **Free More Blocks**. On Linux it now asks the desktop
to open the active save or Replay directory. The dialog keeps **Continue
Without Saving** and offers **Retry** to rescan all three kinds of save.
A failed launch request leaves the same choices available. The fixed-size
URL buffer could reject a long escaped Windows path. The caller now grows
it on demand. The Windows backend provides the selected folder URL.

Previously the save result could report a sync failure without indicating
whether the new payload was already visible. The [publication result](../../../src/game/services/saves/save_device.h)
now records the completed local rename separately. Metadata and signed writes
also report flush failures. The [storage checks](../host/Windows%20deployment.md#build-and-dependencies)
cover pre-publication failure and success. Post-rename failure remains untested.
The storage commit retains the earlier behavior in its parent.

Both native builds passed. [Isolated storage checks](../../../tests/native/platform/test_save_device.c)
covered large counts, backup sizing, replacement, busy devices, escaped
folder URLs, cancellation, recovery and signed Replay transfers. The
[live dialog and low-space cases](../Implementation%20gaps.md#free-space-and-save-recovery)
remain open.

## Extended Replay validation

Xbox starts applying the saved state while reading its fixed-size Replay.
The port adds a larger native format. For ordinary extended files, a valid
header and checksum could let [Autoload](../../../src/game/services/saves/autoload_state_stream.c)
change game state before the course loader discovered missing frames or
invalid input runs.

The [native file reader](../../../src/game/replay/replay_file.c)
now checks frame records, script and collision references and both input
channels in temporary storage before applying the state or handing an
extended save to the device. Native Replay blocks have exact compressed
lengths. The [Replay decoder](../../../src/game/replay/replay_file_codec.c)
now rejects bytes after the final RefPack command inside a block. This
preserves scene asset decoding and older files with zero padding outside
the block. The course still checks live resources during publication.

Both builds and the isolated storage, input delivery and AI checks passed.
The [storage cases](../../../tests/native/platform/test_save_device.c) include
an invalid input run with a valid checksum, a missing script reference,
trailing compressed data, a padded file and reuse after rejection. They
exercise file structure. Live restoration and timed playback remain open.

## Timed Replay loading

The port adds timed recordings to the Xbox Replay flow. Autoload used to
reject every timed slot after decoding it. Its header reader also lacked
a success path to supply the course with the participant selections.
[Timed file publication](../replay/File%20publication%20and%20playback.md#timed-file-publication) now returns
the validated metadata and checks that the saved riders can use one
course roster. The live loader still verifies the actual Player objects
before it replaces a recording. Isolated storage checks passed for mismatched
ports, changed computer assignments and swapped Mission controls. A populated file exposed another failure before the first
focus refresh. The return snapshot required coordinates for every registered
focus box, including those the new player had yet to publish.

[Focus recovery](../../../src/game/replay/player_focus_replay.c) now keeps
the count, publication mask and enabled flag in private recovery frames.
Only a pending refresh can have missing coordinates. Public recordings
still require them all and retain their existing layout. The native check
covers mixed entries, restore and rejection. A [numbered Career Replay](../replay/Replay%20UI.md#save-replay-failure)
loaded and played at 90 Hz, exited to Press Start and retained its checksum.

A failed encode could also leave frames on loan and interrupt gameplay.
The [save manager](../../../src/game/services/saves/save_manager.c) now
shows the existing Save Failed dialog for oversized, inconsistent or
unsupported recordings once capture cleanup finishes. This happens before
the selected slot can be removed or replaced. The capture keeps the operation
error. Cleanup errors still propagate. Both builds and signed storage passed.
Dialog recovery and a second save need an owner run.

## Software voice high-pass filter

The Xbox sound event has separate low-pass and high-pass cutoffs. A positive
high-pass cutoff previously stopped a bank voice and had no effect on a
stream. The [software mixer](../../../src/game/audio/music/voice.c)
now applies the [nine-tap filter](../../../src/game/audio/effects/highpass.c)
after rate conversion and before low-pass filtering. Each channel retains
eight samples. A zero cutoff releases its history. Hardware bank voices
skip this filter as on Xbox. The default cutoff is zero. No shipped event
that sets a positive value has been identified. The isolated audio check
passed for impulse symmetry, gain at the Nyquist frequency, split buffers,
cutoff clamping and release. Listening checks remain open.
