# Save and playback fixes

[Known behavior](../Known%20behavior.md)

## Career autosave and manual slots

The original menu listed six named profiles. The local port now has one
shared **Autosave** and up to 32 numbered manual destinations. Select
**Load game** at character selection and use Left and Right to change
pages. The first row shows Autosave once a checkpoint exists. Only manual
slots appear under **Save game**. The newest profile is eligible for the
normal startup load. An older career can replace the shared checkpoint
when you play it, so keep a manual save for each career you want to retain.

The [manager](../../../src/game/services/saves/save_manager.c) keeps the
slot number in the metadata name. Two slots can share a rider name.
Existing unnumbered profiles fill vacant positions in timestamp order.
The internal Autosave name is separate even from a manual profile named
Autosave. [Storage settings](../host/Native%20installation.md) control
writes and the manual slot count. Disabling writes leaves Autosave loadable.

[Autosave](../../../src/game/services/saves/autosave.c) captures career results
after score and reward processing, confirmed attribute and gear purchases,
equipment changes, [free ride rewards](Career%20race%20transitions.md#green-challenge-markers),
Lodge exit prompts and confirmed career Quit. It saves
progress across riders, without resuming a run in progress. The
[encoder](../../../src/game/services/saves/game_save_encode.c) packs the
same profile as a manual save without resetting live standings. The source
thread keeps the latest pending snapshot while the worker publishes the
previous one. Consecutive identical snapshots in one process skip backup
rotation. Normal shutdown drains pending work.

A rejected first snapshot could leave a blank profile queued for writing.
The queue now takes ownership only after the encoder accepts the profile.
An older write failure used to discard a newer checkpoint waiting behind
it. The worker now consumes the request when it starts writing, so it can
report a failure and still publish the newer checkpoint. The failure
paths were reviewed in code. Normal writes and backup rotation were
checked during a live career ride.

Desktop Linux loaded a legacy profile, bought attributes and a board,
equipped it and restored the balance, board and upgrades after restart.
The manual slot 32 payload matched the simultaneous checkpoint. A
read-only directory preserved the previous file and the next purchase
succeeded after access returned. Both Crow’s Nest qualifier heats saved
and the second score matched the standings. With automatic writes off and
three manual destinations, Load still opened slot 32 and Quit preserved
all files. The storage component also enumerated 32 manual profiles
alongside Autosave and rejected manual deletion of the checkpoint.

## Local save conversion

Earlier port versions inherited the Xbox directory layout. Each save
required a metadata file, a preview and a checksummed payload. A missing
preview could hide a valid career. Even an autosave could read the original
icon from game media and replace it on disk.

The [local container](../../../src/game/services/saves/save_container.c)
keeps the original payload followed by a 312-byte trailer. It contains an
eight-byte format identifier with version 2, the payload length and original
save time as little-endian 64-bit fields, and a zero-padded 128-unit UTF-16LE
slot name. A 32-byte SHA-256 digest covers those fields followed by the
payload. Ordinary writes use zero for the original time and display the
directory timestamp. Conversions retain the earlier timestamp so loading
a save leaves startup order intact.

After the game accepts a profile, options record or Replay, the
[manager](../../../src/game/services/saves/save_manager.c) can convert a
verified version 1 port save. The [worker](../../../src/game/services/saves/save_device.c)
rechecks the source length, checksum and loaded identity, then publishes
the new file only if the destination is still absent. Scanning, cancelling
or rejecting a load never starts conversion. A failed conversion leaves
the loaded state usable and the old files available for retry. When a
modern file exists, a bad checksum is a load error. Silently restoring
older progress could lose purchases. See [backup recovery](../host/Native%20installation.md#settings-and-saves).

Linux startup and manual loads converted copies of Autosave, slot 32,
Settings and both 512 KiB and extended Replays. Their payloads matched
the originals and all 24 previous files kept their hashes. Browsing
slot 1 left it unchanged. A fresh save in slot 2 contained one file.
After restart, slots 2 and 32 loaded without rewriting either file.
The storage checks also covered a stale conversion token, duplicate names,
a damaged payload and timestamp, replacement failure and cancellation.

## Numbered Replay saves

Xbox uses the localized Replay name followed by the selected slot number
for both creation and writing. The USA common language file supplies
`Replay`. Native creation included the number, but the payload writer
looked up the bare name again. It could miss the new folder or write to
another one after an overwrite had already removed the previous save.

The [manager](../../../src/game/services/saves/save_manager.c) retains one
name for directory creation and writing. The four menu rows
match the complete prefix and final digit. A changed Replay destination
stops an overwrite before deletion. The [device](../../../src/game/services/saves/save_device.c)
refuses ambiguous metadata names on read, write or delete. On the host a
wildcard could count a different file from the one the worker opens.
Signed storage checks the exact `Data.ssx` path and requires regular
metadata, image and data files. [Local saves](#local-save-conversion)
use the container or the prior port metadata and payload.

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
64-bit count of whole blocks for admission. The menus convert those
blocks to decimal storage units and show available space without the
50,000-block cap. Low-space prompts show the additional space needed
and the startup action is **Open save folder**.

An extended Replay overwrite used to credit the old slot before writing.
The [local device](../../../src/game/services/saves/save_device.c) retains
the live file during staging. [Backup rotation](../../../src/game/services/saves/save_publication.c)
stages one copy, even with several backups. [Linux](../../../src/platform/linux/save_storage.c)
tries a filesystem clone followed by a kernel copy if needed. The buffered
path on Windows and other filesystems uses up to 128 KiB, handles partial
transfers and resumes from the copied offset. The copy must have the
expected size and flush successfully before rotation.

For local files, the manager rounds the new payload and 312-byte container
together to a filesystem allocation unit. It rounds the old file separately
when making a backup, includes one more unit for directory overhead, then
rounds the sum up to whole 16 KiB blocks. On a 4 KiB filesystem, replacing
a 4 MiB Replay of equal size needs 257 blocks with backups off or 513 with
backups on, down from 260 or 517. This reserves a full backup even when
the filesystem can share data. Signed storage keeps its original calculation.
Free space can still change during a write.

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
