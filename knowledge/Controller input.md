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

The owner uses an 8BitDo Pro 3 and requests left-trigger boost, separate from the
face-button grab. The original default Xbox action map intentionally binds X to
both boost and one grab. The alternate Xbox map already provides left-trigger
boost, but also changes Jump and trick combinations; selecting that whole scheme
would change more controls than requested.

The native action owner now uses only the alternate map's BoostPressed and
BoostHeld expressions in the default map. Jump, face-button tricks, menus and
left-trigger tweak keep their existing assignments. Both real instruction
allocations remain owned through controller/Player loans and ordered close;
validation precedes attachment publication. No raw SDL button remap is applied.

Human input records the evaluated gameplay packet before Replay history stores
it. Playback consumes the recorded packet, so existing boost bits retain their
meaning. Original-file import retains its separate qualification limits. The
binding change passed source review and production-title compilation; physical
trigger behavior remains unqualified. Linux reporting an 8BitDo mode as a Nintendo controller alone
does not establish a host mapping defect.
