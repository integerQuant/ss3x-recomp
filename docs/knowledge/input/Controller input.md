# Controller input

Native controller sampling and output cross from Source to the actual SDL owner.
[Gameplay status](../gameplay/Gameplay%20status.md) records runtime evidence; this note owns
input capability, device lifetime and failure semantics.

## Ownership

[Controllers](../../../src/game/input/controller.c) retain their actual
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
remain unqualified. No further game runs are planned; see [gameplay status](../gameplay/Gameplay%20status.md).

## Boost binding

The original Default map used X for both boost and Method. Holding boost
through takeoff could select a grab. At the owner's request, the
[action compiler](../../../src/game/scripts/actions/codegen.c) exchanges
X and LT in every positive and negative term of the 15 Default grab expressions
and in Tweak. Ground boost stays on X. Pro retains its original grab and
boost expressions. Both presets use [bumper punches](../behavior/Input%20and%20pause%20fixes.md#held-punches).
Menu input, raw device events and Replay packet
fields are unchanged. See [both presets](Controller%20mappings.md).

The [input encoder](../../../src/game/physics/control/input.c) reads
the first matching grab in modes 4 and 5. Mode 5 also supplies the held
modifier to [trick progression](../../../src/game/physics/air/air_frame.c).
The modifier alone cannot select a grab. With an active grab, the game uses
the trick group, rider loadout and current effects to choose the next clip.
The CPU check compiled both Xbox maps and checked boost, punch, held boost
across takeoff and every grab with and without the modifier. Physical
controller and Über trick qualification remain open.

## Cross-rate observations

[Timing ownership](../gameplay/Input%20and%20contact%20timing.md#input-observations-and-contact-retention)
owns raw polling windows, retained history and qualification. The native process
now opens a [decoded reader](../../../src/game/input/decoded_input.c)
through its actual Source registration gate and calibration. Allocation precedes
registration; any published cursor remains owned after a later registration error.

The reader stages one ordered observation ending by its cutoff. A validated loan
keeps decoded controls immutable until release or commit; only acknowledgement
installs decoder history. Held views clear transient edges without advancing
repeat/debounce or creating samples. Zero-count observations remain unknown and
use the original count-zero update, so reconnect restarts the original debounce
without inventing a release. Cancellation blocks new work and joins any borrowed
view before unregistering the actual cursor. Each reader requires serialized use;
calibration is captured at open time.

The real [Player packet encoder](../../../src/game/physics/control/input.c)
now copies its current controls once before action evaluation. Existing legacy
and Mission playback values, evaluation order, X boost/LT modifier and two-word
Replay meaning remain unchanged. A separate Human candidate encoder accepts a
validated decoded loan only from its actual process/port/controller binding.
Unknown channels decline; playback controllers cannot masquerade as live input.
This adapter does not record new-rate input into old Replay data. Selecting and
committing these observations on actual physics steps still requires the rate split.

Main and independent source review and optimized Debug title/lifecycle builds
passed. Isolated CPU checks passed real reader-capacity refusal, ordered queued
observations, cutoff/held/stale-loan handling, original reconnect timing, press and
release edges, malformed-row refusal and borrowed cancellation/retirement. Existing
packet reference cases passed for every represented submode and numeric boundary.
These use declared component data; real device/Human lifecycle and 90 Hz gameplay
remain unqualified. No game, media, window or GPU run was performed.

## Immutable controls for Player steps

The [Source owner](../../../src/game/input/process_input.c) now publishes
an immutable four-port control snapshot after a real legacy row advances and all
four decoders succeed. It copies only initialized control cells; count zero stays
unknown. Publication sequence is a native identity, not a polling timestamp or
physics completion. An unpublished owner declines borrowing. A held snapshot
retains its private origin/data across later publications and owner close; a new
owner cannot accept an older lifetime's snapshot.

The actual [Player transaction](../../../src/game/player/physics/step_inputs.c)
borrows the selected roster's Source snapshots before committing its step. It
validates controller, port, action map and origin. The Human packet reader uses
the frozen controls at its actual input index, retaining the existing submode
codec and legacy Replay call. Literal playback controllers and AI virtual packets
keep their existing paths. Bind failure releases acquired loans without publishing
a step receipt; completion and abort release them after their real child joins.

Checked consumption distinguishes no data from failure after advancing a row.
Decode/publication failure retains the consumed outcome and stops further Source
consumption; the game loop propagates the error instead of silently continuing.
The old publication remains intact. Source/worker initialization, publication,
borrowing and retirement share the process lock; capture/publication retirement
uses replay-lock then process-lock order. Typed lifecycle receipts let the real
GameProcess keep completed initialization/close flags even if a later unlock
reports an error, preserving first retirement errors for the enclosing title.

Main/independent source review and optimized Debug title/lifecycle builds passed.
CPU checks passed declared snapshot copy/old-view/unknown/failed-publication/
close/reuse, successful and partial real-consumer row decoding, held/pressed
observation separation through the action codec, existing packet references and
empty-manager cancellation. Real Source/controller/Human/worker and mutex-failure
execution remain unqualified. No game, media, window or GPU run occurred.
The ordinary 60 Hz publication path remains active. Causal selection and schedule
callbacks are integrated behind the inactive higher-rate route; complete event,
lifecycle and versioned Replay admission remain unfinished.

## Input event delivery within physics steps

The [shared causal owner](../../../src/game/replay/player_causal_input.c)
registers one real decoded reader per Source before physics admission. Riders on
that Source use the same immutable four-port observation at a step cutoff;
separate readers cannot select different captured batches for those ports.
Preparation opens all required readers, closes unused Sources and validates
current device, controls, action-map and roster identity before a Step prefix.
Eligible zero-count channels remain genuine unknown input and use the ordinary
zero-control encoder. EAGAIN means no eligible captured observation exists.

A nonblocking replay-mutex barrier verifies that capture/publication has completed
through the cutoff and that actual monotonic time is strictly later. It never
waits while the capture worker may need MAIN. Successful Source consumption can
retain the exact completed row identity/window and decoder history under that
same lock; an unlocked legacy consume preserves its behavior and conservatively
invalidates seed eligibility. Startup accepts only a contiguous, caught-up seed
whose raw history position matches registration. It copies actual initialized
controls, ages and repeat counters, then borrows an edge-cleared held view as the
baseline. It never drains later captures, including equal-end observations.
An unread row, skipped identity or changed history tail declines rather than
silently discarding input. Later new observations retain their edges; extra
physics reads hold the last committed state without repeating edges or aging
controls again. Finite timeline capacity remains a real backpressure boundary.

Timed Source consumption now records the same actual completed-row decoder seed
as the legacy checked path. Pause/resume synchronization validates that consumed
row under the capture owner even when later rows are queued; opening an initial
reader still requires the exact caught-up history tail. An existing paused reader
can move forward only through the named row with matching timestamps and copied
Source decoder history. Menu edges become held state; unconsumed later samples,
including equal-time rows, stay owed. An already committed later equal-time sample
is preserved. Synchronization releases timeline capacity without inventing input
or updating controls twice. Pending capture ownership yields; retained decoder or
Source-consumption failures remain terminal through reader retirement. The source
join passed Main review and title/lifecycle compilation. Declared-data CPU cases
passed exact-row sync/retry, held controls, later and already-committed equal-time
samples, sustained capacity and held-reader failure/retirement/reuse. Actual Source
pause/device/contention remains unqualified.

Literal Mission controls now retain actual CourseInput revisions in an owned
FIFO after genuine legacy packet-read admission. Authored playback still advances
at its original legacy call; physical reads select the oldest eligible revision,
then hold it without repeating edges. Each successful Source-selected Human
packet read acknowledges exactly that revision before later Source ACK failures.
Replay substitution leaves it owed. A strong controller reference outlives Source
retirement; release without a read keeps the row, allocation failure precedes
producer mutation, and abort cancellation transfers its count to the Manager.
Normal timing handback refuses queued or borrowed literal input. The unbacked
mode-3 causal recording producer remains guarded. Main and independent source
review and optimized Debug title/lifecycle builds passed. CPU eligible-unread,
held/equal-time, control/packet and empty-owner retirement regressions passed;
actual Mission/control publication, nonempty partial failures and authored playback
remain unqualified.

The [Human reader](../../../src/game/physics/control/input.c) borrows that
shared loan only at its validated owned input index/cutoff. The whole input pass
acknowledges each Source once after all actual packet consumers finish, including
Replay substitution. Partial commits and first operation/cleanup errors remain
terminal and retained; abort releases remaining loans and cancels real readers.
No Human pointers survive a prepared pass. Original 60 Hz frozen publications
and packet fields keep their existing path. The earlier publication-delivery
receipt retains scoped CPU evidence; it does not activate this causal route.

The loop can order actual legacy row timestamps against physics deadlines using
nonblocking cutoff consumption; an overwritten or untimed row declines before
decoding. Actual 90 Hz activation still needs reset/pause/consumer qualification,
destructive transition handback and versioned Replay integration. Main/independent review and optimized Debug
title/lifecycle builds passed. CPU declared-data checks passed row identity/wrap/
overwrite, exact-tail registration, seeded decoder/held edges, next equal-time
release and loan retirement, alongside earlier baseline/deadline evidence; genuine empty Manager
frame-abort/reuse and original packet references also passed. Source/device/
multi-rider execution, capture contention, failure retirement and live cross-rate
behavior remain unqualified. No game, media, window or GPU ran.

## Returning from timed physics

Before World release, the paused Source owner checks Human generations and
bindings and the exact end of the currently consumed Source row. Shared
decoder rows commit after all recipient copies succeed. Later rows with the
same timestamp remain with Source. The selected Human read advances the
deferred controls. Replay substitution leaves them pending. Identical adjacent
held values without edges can drain the queue. Continuously changing input can
remain delayed until a hold or a step without new data. Retirement counts
cancelled observations before releasing the binding.

Mission retains its authored FIFO on the controller. Course input exposes the
oldest record until a selected read consumes it, then resumes the stream after
the queue drains. Reset and close count cancellations. Scoped delivery and pause
CPU checks passed. Live devices and authored Mission transitions remain untested.
