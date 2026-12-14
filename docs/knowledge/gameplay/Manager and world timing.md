# Manager and moving-world domains

[Gameplay frames](Gameplay%20frames.md)

The [Manager frame](../../../src/game/player/manager/frame.c)
now exposes an owned begin/step/finish transaction over its real frozen roster
and legacy tick. Admission, course/effect/post work, Focus and Danger remain
legacy responsibilities. Course continuation accepts an explicitly completed pose
boundary instead of advancing the pose twice. The original 60 Hz facade keeps
its stage order. Foreign callers, facade reentry and roster-gate changes are
rejected while a domain is retained; cancellation joins the existing child chain.
A separate physics-only transaction now snapshots the actual roster without
claiming that the legacy prefix ran. Its 90 Hz step requires a prepared deadline
and actual completed World step; release preserves the legacy tick and decisions.
The persistent count advances only on completed physics and resets at the genuine
legacy suffix, joined cancellation or epoch cut. Legacy completion reuses a
committed pose only when its Scene stamp, matrix generation, live Player position
and orientation, roster and discontinuity cut still match. The zero-step/reset
join evaluates current animation channels and composes actual Player geometry
without advancing input, animation time, physical counters or deadline debt.
Script-owned Players keep the geometry composed by their completed legacy Script
producer and publish its actual matrices. Rejoined poses cut interpolation history
without receiving a physical timestamp. A completed join stays owned across
pending suffix callbacks; failures retain the frame and its actual child cleanup.
No future physics is advanced to finish an earlier suffix. The ordinary facade
remains 60 Hz. Main source review and optimized Debug title/lifecycle builds
passed. Declared numeric CPU checks passed current-root/head composition, unchanged
animation node/time/events and physical state, precomposed effect geometry,
unstamped history cuts, retained immutable snapshots and collision close/refusal/
reopen. Actual Manager/reset/Script, active authored animation and nonempty failure
retirement remain unqualified.

The [world domain](../../../src/game/grid/actors/actor_process.c) binds
the real Source actor, caller identity, World, spatial/render owners and rail
coefficients. Body integration and spatial publication use the owned interval;
Script, activation, finish and attachment effects retain their legacy boundary.
[Path controller exits](../behavior/Racing%20and%20Replay%20fixes.md#leaving-a-moving-object-at-90-hz)
remain with the script update even when focus changes between substeps.
The World step counts actors during admission. Up to 64 entries use local
storage. Larger sets allocate storage for the full list. Each path retains
the same lifetime loans through movement and contact resolution.
Class 4/14 spring bodies, class 5 deforming geometry and float/spring rails have
interval paths. Fixed, TYPE2/PATH1, FOLLOW, CUSTOM and SNAPSHOT controllers have
bounded joins; FOLLOW bodies advance after their actual target actors, while
CUSTOM samples completed Player state and SNAPSHOT reads committed Avalanche data.
The 90 Hz ROLLER path advances and publishes all bodies in dependency order,
then resolves real contacts in Source registry order. Each correction republishes
the roller and its transitive FOLLOW descendants before the next query. Stage
receipts retain partial advances and contacts; errors require actual retirement
without replaying the applied prefix. Cycles and foreign targets decline before
advancement. The original 60 Hz roller path remains sequential.

BASIC classes 1–3 separate actual motion/progress from legacy Script opportunities.
Published threshold ranges retain all bounded substep intervals, including the
original unclamped predicate endpoint; Script predicate 51 reads those ranges
without rerunning lane5. Delay, endpoint completion, class-2 remaining budget and
post-Script enabled state keep their original legacy control order. Returning to
60 Hz preflights all actors before changing any rate. Wrap and reflection reuse the original motion producer and retain
raw predicate intervals separately from wrapped geometry. Native end conversion
materializes representable unions. Disjoint ranges and a final zero-width
receipt following motion stay on the BASIC actor. Predicate 51 continues to
use the complete set until the next native class 1, 2 or 3 update replaces it.
Re-entry keeps the same receipt. Ordinary V1 refuses a segmented record
before writing its BASIC prefix because two scalars cannot represent that
history. The [private Replay recovery frame](../replay/Seek%20and%20recovery.md#timed-seek-and-recovery)
preserves the intervals after handback. [BASIC admission](../../../src/game/grid/objects/basic_owner.c)
checks pending motion and borrowed ranges before callbacks. An actor merged
between the World step and effects can run its first legacy update without a
motion interval. An enabled class 2 actor keeps its distance budget until a
step. Class 3 holds a completed transition through additional physics steps
until its legacy script consumes the crossing. Replay rejects pending ranges
without a step or retained crossing. Later errors retain committed prefixes.

Actual Player contacts distinguish sustained force from native-reference impulse.
Impulse conversion follows original class-4 thresholds and spring-rail clamps;
nonaccumulating actor callbacks receive the original reference vector. At a rate
change the accumulated external force or torque is multiplied by the new rate
divided by the old rate. This preserves the queued impulse for the next solver
step. Class 4, class 14, deforming segments and both rail families transfer
their own accumulators. Thresholds and clamps run once at contact production.
The destination solver still uses its own interval for stiffness and damping.
Untagged nonzero, foreign-rate and unrepresentable values block the switch. Partial world
errors are terminal; abort retires real actors across all buckets before releasing
the domain. Registry shutdown joins that abort before unbinding Script services.
Replay V1 capture and restore decline before payload mutation during the domain.
PC12b binds the [physical packet writer](../replay/Replay%20input.md#physical-input-track)
before World mutation and checks the selected roster and actual reads at step
completion. The inactive modes retain no packet data. Recording admission
still requires post-suffix capture and event history.
The recording entry uses the same scheduler as the live World and Player.

The [AI receipt](../../../src/game/player/physics/computer_receipt.h)
separates actual legacy decisions from physical control reconstruction for all
represented submodes. Current geometry drives cruise/jump/avoid/chase steering,
rotation/action resets, recovery and region outputs; unearned new RNG and stage
choices wait for the next legacy opportunity. Cruise retains the actual turn
branch output and matching region identity rather than inferring direction from
its already-updated counter. Jump and one-sided shove decisions remain owed after
preemption and are consumed only at their real effects; timed held actions stay
held. Original 60 Hz calls bypass these receipts. Ground choices/stance/RNG also
retain legacy ownership, including late eligibility using a real current node.
Nearby-reaction RNG stays legacy while its timer and air rotation holds/approaches
use the physical interval. Authored event consumers preserve sequential input
then animation stages; full nonempty event qualification remains open.

The [timing owner](../../../src/game/replay/player_domain_timing.c) binds
real causal input cutoffs and immutable step/deadline sequences. Startup uses the
exact Source row/decoder state associated with a completed 60 Hz module update,
with unchanged generation/epoch, actual tick/physics progress and Scene proof.
It retains one epoch cut across pending initialization. Reader registration must
match that Source row's history position; later observations are never drained as
baseline, even when timestamps are equal. World completion is proved before
Player binding, and only the actual completed pose acknowledges the deadline.
Joined cancellation keeps partial body work, readers and first errors owned.
Retained input failures remain terminal even when their errno is EBUSY; typed
operation and cleanup errors keep their origin through retirement.
See [causal input](../input/Controller%20input.md#input-event-delivery-within-physics-steps).

The [schedule](../../../src/game/gameplay/session/schedule.c) and native
state callbacks now connect timestamped Source updates, independent physics
transactions and monotonic deadline waits. The loop compares the oldest complete
legacy row against the next earned physics deadline; physics wins exact ties.
Capture contention yields to actual Source/MAIN servicing. Timed mode neither
uses the old latest-row discard nor cancels physics debt. World integration and
spatial publication precede Player physics; the legacy prefix/suffix retain their
own continuation. Abort excludes an executing coupled step and joins Player/input
then actual World retirement before releasing ownership.

The guarded module update now freezes physics at the actual consumed Source row
while legacy callbacks run. Rows that reach the unpaused Manager resume at that
same boundary; UI, stream or simulation gates retain the first paused boundary
until normal simulation returns. Host observation can be ahead of a queued row,
so boundary clock operations exclude the real paused interval without rewinding
completed work. All physics deadlines through the entering row must already be
completed; a remaining owed deadline refuses the gate rather than being cancelled.
Fractional phase and completion counts remain owned. The first suspended row cuts
real Player pose histories without changing the physics epoch or completed-step
count, so resume rejoins current geometry before another physical publication.
A suspended deadline mode
keeps Source rows ordered without latest-row discard or physics wakeups, using
the existing execution wait and actual callback service. Row begin/end ownership
survives pending UI/Source work; timer publication is not repeated during an end
retry. Paused input synchronization uses the actual consumed decoder state; see
[input delivery](../input/Controller%20input.md#input-event-delivery-within-physics-steps).
Main source review and optimized Debug title/lifecycle compilation passed. CPU
checks passed declared late-observation boundaries, retained debt/fraction, seed/
held/equal-time behavior, sustained paused-row capacity and real reader failure/
retirement/reuse. Actual nonempty Source/Manager/UI pause/resume remains unqualified.

Normal handback now has a real post-suffix caller when a deferred transition is
pending. It first checks Player domain/actor admission, capture completion and
all eligible unread input, literal revisions, contacts and completed legacy work.
World then converts body rates and queued reactions and preserves BASIC
crossing history. Player reader retirement follows. Pending child cleanup
retains release ownership. Unread input, unconsumed Player impacts and pending
Script work still block conversion before World mutation.
At the paused boundary after the Player suffix, the manager now validates the
completed contact order, current roster, queue capacity and retained object and
definition loans before World release. Pending callbacks stay on the owning
Player for actual ordered course delivery. The input owner hands unread rows
to the same Human or Mission controller. See [controller input](../input/Controller%20input.md).
Pending state changes in streaming and simulation use the same transfer before
the state scheduler runs. The update owner retains the Manager generation and
consumed row through stream-only or camera-gated updates. Source remains on
timed row consumption with physics suspended. The next actual Player update
rejoins the current pose and executes the legacy suffix without another step.
A newly advanced Mission revision waits for its first selected read. Completion
and cancellation release the handoff. Replacing the Manager during this interval
is unsupported. Nonempty transitions and destructive resets need qualification. Main/independent review and optimized Debug title/lifecycle builds
passed, as did CPU eligible-unread/loan/packet regressions. Actual nonempty World
conversion, Mission and transition/failure variants remain unqualified.

Suspension, bend and twist store channel rates in original-frame units so the
timed consumer applies the interval once. Ground oscillation phase and the
side-slip turn adjustment use the actual step duration.
Nonzero static friction uses the existing duration-aware decay; the original
zero clamp, predicates and exact 60 Hz factor remain. Collision-triggered damping
and RNG retain their event boundary. The normalized ground pose-axis
approach and clamped normal-velocity projection retain their discrete 60 Hz
cadence. At 90 Hz the first deadline in each group of three skips the correction
and the next two apply it. Motion and collision still use each physics step.
This policy preserves correction count over complete groups. It does not
establish trajectory agreement during changing ground contact.
These corrections passed Main/independent source review and optimized Debug title/
lifecycle builds. Scoped CPU duration/decay regressions passed; actual grounded
physics and cross-rate trajectories remain unqualified.

Reset and teleport rejoin, paused input handback, destructive transitions and
literal Mission input require populated qualification. V1 snapshot transfers
remain guarded during a timed session.

Earlier Main/independent reviews, title/lifecycle builds and scoped CPU evidence
cover intent schemas, clocks, controls, force/impulse units, interval unions and
pose/loan lifetime. The scheduling/seed/consumer batch passed Main/independent review and optimized
Debug title/lifecycle compilation. CPU checks passed declared row identity,
expected-tail registration, seeded decoder/held edges, subsequent equal-time
release and genuine empty Manager abort/reuse.
Actual Source devices/contention, nonempty AI/World/Player/Script, coupled failure
retirement, reset/pause/Replay and GPU behavior remain unqualified. No game,
media, window or GPU ran for this batch.
