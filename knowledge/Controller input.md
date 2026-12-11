# Controller input

Native controller sampling and output cross from Source to the actual SDL owner.
[Gameplay status](Gameplay%20status.md) records runtime evidence; this note owns
input capability, device lifetime and failure semantics.

## Ownership

[Controllers](../ports/xbox/native/game/native_controller.c) retain their actual
host token, mapping and discovered device profile. Source requests are dispatched
through the native input owner on MAIN. The SDL bridge observes real attachment,
focus and device events; it does not manufacture samples or connection state.

Gameplay requests desired motor strengths. A real device profile determines whether
those motors exist before any output submission. Unsupported rumble remains reported
as unavailable, while sampling continues. No output effect or uncertainty is recorded
when nothing was submitted. A harmless unavailable zero-stop may also decline when
no prior active/uncertain effect exists and dispatch reported no native failure.

Submitted backend failures, uncertain effects and independent native dispatch errors
remain failures. Refresh, focus/rearm, stop and release must consume the actual output
owner before clearing it; an absent optional motor does not justify clearing a real
failed effect or claiming successful physical feedback.

## Disconnect and reuse

Polling can detect disconnection and retire the actual host device. The caller must
know whether that retirement consumed its token, separately from cleanup failure.
Closing an already consumed token as though it were live returns an invalid-handle
error; accepting every invalid/disconnected result would hide retained resources.
Typed consumption now crosses host polling/output, the native input owner, controller
detach and bridge notification. Failed cleanup retains its real slot; positive
consumption permits notification and reconnection. Partial open can transfer its
actual failed-cleanup token for retry, while old host wrappers keep their contracts.

The feedback reservation spans poll and consumed-token publication. Sampling and
output also recheck the live token after waiting for prior refresh; MAIN skips a
reserved controller. This prevents either actor from submitting on a consumed
token. Already completed samples remain available if later output is declined.
Background quiescence reports cleanup independently from full device retirement.
Replay, sample, refresh and bridge consumers preserve that separate failure.

## Evidence and current work

One essential capture established MAIN native-window `INPUT` as the first failed
owner; Source presentation `STATE` followed its abort. Static review found that a
nonzero request on the motorless device was incorrectly marked as an uncertain
effect despite no backend call, causing the next input pump to fail. That correction
and its connected disconnect/output dependency are integrated and source-reviewed.

The combined production build passed after whole-contract readiness. The controlled
Snow Jam run then reached 40 seconds/21% progress and opened Pause without the
previous MAIN input failure. It later stopped in Player input processing, a separate
consumer boundary. Physical feedback, disconnect/reconnect and runtime failure/reuse
remain unqualified. No further game runs are planned; see [gameplay status](Gameplay%20status.md).

## Boost binding

The owner requests the default boost button to remain X, with the Uber board-grab
modifier on LT. The authentic default action map already separates BoostPressed/
BoostHeld from Tweak: boost uses X and Tweak uses the left trigger. The native
input encoder writes Tweak into the airborne packet's held bit; trick progression
uses that bit for its modified/Uber phases alongside the selected trick action.
Face-button trick selection remains separate from the modifier.

The action owner now retains each original map's own boost expressions. The
incorrect native override that copied the alternate layout's left-trigger boost
expressions into the default layout is removed. Jump, menus, trick selection and
encoded Replay packet meaning retain their original paths. No raw SDL button
swap or user-save edit is needed. Source review and production-title
compilation passed. Physical 8BitDo trigger/Uber behavior remains unqualified.

## Cross-rate observations

Complete raw capture now publishes a separately owned observation history.
[Timing ownership](Gameplay%20frames.md#input-observations-and-contact-retention)
owns the reader, polling-window, backpressure and qualification contracts.
Live legacy control decoding and Human/Replay packet meanings remain unchanged;
physics-time decoding and Human snapshot borrowing are still open.
