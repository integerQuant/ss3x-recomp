# Input and contact timing

[Gameplay frames](Gameplay%20frames.md)

## Control rates and input timers

The real input-mode callers now pass owned step time into
[boost control](../../../src/game/physics/control/control.c). Drain uses
actual seconds while original press/event, Sound begin/empty/end, failure and
retirement behavior remain in place. The legacy entry retains 60 Hz. No control
binding changed. The
[control update](../../../src/game/player/physics/control22140.c) converts
its per-step attenuation factors with the legacy-frame exponent at 90 Hz; 60 Hz
uses the exact original constants. Direct effect and feet-weight approaches also
use the step units, while geometric/intensity thresholds remain original.

Start pumping and its smoothing timer, recovery phase, lean release/balance/turn
and nearby-reaction elapsed time now read the step duration. Their authored
legacy tick deadlines and discrete/random transitions have not been rescheduled.
[Wall balance](../../../src/game/physics/contacts/wall_submode.c) separates
direct timer/smoothing updates from stored channel steps: stored steps retain
legacy-frame units because their actual manager consumer already scales them.
Stale duration admission declines before the changed entry points mutate Player
state. Existing Sound/recovery partial failures remain terminal at their owners.

Main and independent source review, optimized Debug title/lifecycle builds and
one CPU component check passed. Declared numeric cases cover original 60 Hz boost
drain, one-second 60/90 Hz depletion, wall elapsed/smoothing and stored-step units,
60 Hz identity and matched-elapsed 60/90 decay, and invalid-duration refusal before
mutation. These do not establish Sound/asset branches, manager-owned execution,
nonempty recovery, wind/world responses or cross-rate gameplay. No game, media,
window or GPU run occurred.

Physics-time input selection remains unfinished. Its consumer must preserve the
ordered observations; combining control edges across different samples can create
button combinations that were never observed together. Rate-aware Replay and
ordered input/event delivery must share that boundary before the live 90 Hz path
is enabled.

## Exact deadline ownership

[The fixed clock](../../../src/game/services/process/fixed_clock.c) accounts for
monotonic elapsed time with integer rational deadlines. Earned opportunities,
actual completion, cancelled unstarted polling opportunities and remaining debt
are distinct. The grid rounds deadlines upward to nanoseconds without accumulating
fractional-period drift. Arithmetic overflow, backward observations and paying
unearned debt decline without changing state. Pure pause/resume retains prior
debt and fractional phase while excluding the paused interval; this API does not
yet control live gameplay pause or physics.

The real [callback scheduler](../../../src/game/services/process/game_scheduler.c)
uses this owner at 60/1 and retains elapsed debt instead of collapsing multiple
notifications into one pending bit. Its existing public counters describe delivery
before registered callbacks finish; the read-only clock snapshot distinguishes
actual completion after those callbacks return. Registration changes and close
refuse a currently borrowed callback/context.

The [execution manager](../../../src/game/services/process/execution_manager.c)
also uses exact deadlines, at 60/1 for the actual input caller. It preserves the
original bounded late-poll policy: retain at most three due opportunities and
account for older unstarted polls as cancelled. Each admitted opportunity performs
its real engine method; cancelled polls create no controller sample or Source
acknowledgement. One engine opportunity per timer callback yields shared timer
service time. The original engine fraction/step arithmetic is retained, including
its legitimate zero/multiple updates. A failure after partial engine mutation is
terminal, not an atomic tick to retry. Source's binary acknowledgement and latest-input discard policies remain
unchanged. Raw observations now have a separate retained transport below; decoded
cross-rate input and physics debt ownership are still required.

A real completion alone emits the tick acknowledgement; error/stop wakeups are
separate. Failure notification keeps any registered timer handle until actual
cancellation and context join. Worker/actor cleanup preserves consumed failure
outcomes. The live millisecond timer admits execution rates through 1000 Hz;
that is a representable service bound, not sustained throughput or physics proof.
When frame profiling is enabled, retirement records each clock's actual completed,
cancelled and pending counts.

This intentionally changes timer phase: the first 60 Hz opportunity is due at
ceil(1/60 second), normally waking at 17 ms, rather than the earlier roughly
15/16 ms lead. Global post-stall delivery also no longer coalesces elapsed ticks.
These effects on movies, streaming, transitions and Source/input ordering require
integrated qualification at both rates.
Main and independent static reviews and optimized Debug title/lifecycle compilation
passed. CPU checks confirm 60/90/144/60000:1001 arithmetic, full rational cycles,
3:2 accounting, long debt, cancellation, overpayment refusal, backward clocks,
pause/resume and overflow. Real timer owners passed capacity refusal, rearm failure
after a completed engine operation, borrowed callback refusal, retained debt and
completion snapshots, shared 90 Hz opportunity progress, 60 Hz reuse and final
worker/actor/service retirement. This is CPU component evidence, not 90 Hz physics,
media/streaming compatibility, sustained rate or high-FPS gameplay acceptance.
No game, media, window or GPU run occurred. See the [gap audit](../Implementation%20gaps.md).

Source now also has an absolute monotonic execution wait with separate real ACK,
deadline and shutdown outcomes. A deadline neither creates nor consumes an ACK;
an existing ACK wins over simultaneous expiry. Source actor servicing occurs
outside the manager mutex, and errors remain distinct from cancellation. The
default loop keeps its original wait. Optional state deadline callbacks now use
this wait for the guarded scheduling route; read-only presentation is still open. Main
and independent source review and optimized Debug title/lifecycle compilation
passed. A CPU check with real timer/worker owners passed expiry, ACK priority,
foreign-thread refusal, shutdown and retirement/reopen. This does not qualify
independent physics wakeups in the production loop.

## Input observations and contact retention

[Raw capture](../../../src/game/input/replay_input.c) records the actual
monotonic interval around polling all four controllers. The bounded
[input history](../../../src/game/input/input_timeline.c) assigns a native
generation and ordered sequence to successful complete batches. This is a polling
window, not the time a physical button changed. Zero sample count remains unknown;
it does not become a fabricated release.

Source can register an independent reader at the current tail. Each reader claims
only records whose observation ends by its cutoff and acknowledges them in order.
A claimed copy stays owed until acknowledgement or explicit reader cancellation.
Readers independently retain history; a slow reader causes explicit capacity failure
rather than overwrite. No readers retain no history. Registration pins the owner
until cancellation, and retirement blocks new readers before stopping capture.
Both batched and synchronous capture preserve their original error and row-release
semantics. Failure after engine or row mutation remains terminal partial work.
Legacy control decoding and recorded Xbox input words keep their existing meaning.
The decoded reader, immutable packet view and validated Human candidate adapter
are described in [controller input](../input/Controller%20input.md#cross-rate-observations).
The current 60 Hz Player step now borrows a completed immutable Source control
publication for its Human packet read; [input ownership](../input/Controller%20input.md#immutable-controls-for-player-steps)
owns binding, rollback, lifecycle and qualification. The separate decoded reader
starts after the consumed seed and preserves later queued observations.

## Completed-step contact order and current queries

[Contact publication](../../../src/game/physics/contacts/impact.c) preserves
last-contact selection within one actual Player step and retains sealed contacts
with their real object/definition/lifetime loans. Each owned transaction receives
a native ordering receipt. Cancellation may leave gaps; this is identity, not a
game clock or claimed physics completion. The manager publishes completion only
after the whole selected roster finishes its physics/pose/query retirement.

The [shared dispatcher](../../../src/game/player/manager/contacts.c)
orders retained contacts by completed step and that step's actual roster position.
It drains earlier steps across riders before the current rider's course work, then
retains the original current-step contact/course interleaving. Ordinary single-step
60 Hz order stays unchanged. A reset that clears the current rider's marker cannot
bypass another rider's older contact. Uncommitted, duplicate and foreign receipts
decline before dispatch. Actual callback borrowing excludes roster/resource/Replay
mutation; scripted placement defers old-contact cancellation until callback return.
Failures retain their state, and abort retires every actual loan without replaying
a successful notification. Genuine standalone unowned helpers retain their boundary.

A repeated completed step in the same legacy tick now rebuilds its query against
actual current rider bounds and published world membership. The
[fresh query](../../../src/game/physics/contacts/nearby_query.c) refuses a
changed spatial revision at functional collision/light consumers. Reset refresh
can rebuild it; stale completion/close still retires real loans. Teardown membership
guards continue reporting held objects even when their revision is stale. The
ordinary single-step cache cadence is unchanged; reset/restore invalidates only
that cadence comparison. This does not freeze moving actors or provide swept
motion between their existing world updates.

Main and independent static review and optimized Debug title/lifecycle builds
passed. CPU checks passed declared contact-order reference receipts, error refusal,
real empty-query admission/refresh/complete/reuse and owner retirement. These are
component checks, not nonempty game contacts. Actual Script/reset callbacks,
streaming, Replay, moving-world motion and cross-rate gameplay remain unqualified.
No game, media, window or GPU run was performed.
