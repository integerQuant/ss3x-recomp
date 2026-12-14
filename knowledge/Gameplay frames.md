# Gameplay frames

Production frame ownership and the current source repair batch. Runtime evidence
and the unresolved gameplay error belong in [gameplay status](Gameplay%20status.md).
These changes are integrated into production source and source-reviewed. The
production title compiles and links. Resumed real Single Event entry executes this
batch through continued racing and Pause; whole-frame qualification remains open.

## Ownership and order

[GameModule](../ports/xbox/native/game/gameplay/production_game_module.c) publishes
Script work, updates fade, checks module transfer and streaming, updates UI, then
runs simulation and vibration when admitted. Map textures, messages and the timer
follow. Native waits retain the actual stage and service real file callbacks.

[Simulation](../ports/xbox/native/game/gameplay/gameplay_simulation_frame.c) orders
state scheduling, Replay, Script, input/course gates, effects, PlayerManager,
WScript/crowds and cameras. It then increments the frame counter and queries each
view's spatial properties. Script and Sound loans remain owned until completion
or until cancellation has joined their real children. Active Script cancellation
remains a child even after its phase-end flag clears.

[PlayerManager](../ports/xbox/native/game/player/player_manager_frame.c) dispatches
state/proximity, snapshots the selected roster and performs the original passes.
Paused frames update each rider's transform/animation/pose. Ordinary frames run
the full input, physics and effects sequence. Focus and Danger precede the single
successful tick publication. A retained child never publishes that tick early.

## Source repairs

| Original contract | Native defect and repair |
| --- | --- |
| Replay's simulation predicate also gates Script. | Native checked only the camera flag. Both original conditions now apply. |
| An unavailable optional input gate skips scheduling, Replay and Script, then independently evaluates simulation. | Native jumped directly to skipped simulation effects. The separate decision is restored; the missing non-null gate stays guarded. |
| Only paused Replay skips ordinary camera updates. | Native always updated cameras. The paused branch now retains its pose, while explicit Replay camera controls keep their own updates. |
| A real Script phase-end Sound wait retains its operation. | Simulation latched the wait as terminal. A dedicated continuation now resumes it without repeating earlier Script work; actual child failures remain terminal. |
| An empty selected roster skips per-rider work and still runs Focus/Danger. | Native entered course progress with a null rider. Empty frames now follow the original order. |

GameModule now reports its first failed update/draw boundary before retirement.
Admission refusals report without inspecting children still owned by the loader.
Simulation names its failed owner; PlayerManager records actual nested pass cursors.
Actor-release and damaged-restore errors retain their operation failure for teardown.
These reports do not advance game state or mark pending work completed.

The resumed failure report identifies the actual wake-emission pass. Its production
caller omitted the initial offset borrowed by the original emitter. It now borrows
the World zero vector alongside real noise and rider color. Both local/remote ring
layouts, reset, aging, emission, draw-copy lifetime and retirement were reviewed.
The corrected join builds in the production title and the real route now reaches
racing. The later MAIN input stop was repaired, and a controlled run reached
40 seconds/21% progress and Pause. Its next stop is Player input processing;
[gameplay status](Gameplay%20status.md) owns that evidence and its limits.

## Player input and retirement

The real Player packet is read before consumer selection. Values outside the
original submode table decline only the consumer; genuine producer failures stay
errors. Failure reporting identifies the selected rider, packet read or consumer,
and physics mode/submode before and after the call.

AI jump-region queries return explicit presence and completed hit fields to every
cruise, jump, avoid/chase and landing caller. Landing without a marker clears its
marker-dependent special flag and executes the existing no-marker branch. It
creates no authored marker or jump action. [Known behavior](Known%20behavior.md#player-input)
records the authorized correction to the Original unwritten-output defect.
The live path graph belongs to AIPaths; synchronous Source streaming precedes
Player simulation, retained update stages prevent overtaking, and the initial
loader joins before activation. Replacement keeps old backing through roster
rebinding and cancellation. Queries retain no pointers into temporary region rows.

GameModule and execution-manager retirement now carry independent operation and
cleanup receipts through process/state/title callers. Pending owners remain alive;
completed receipts are captured before owner release. A prior task or frame failure
must not be reported as a new cleanup failure. Actor closure distinguishes live-owner admission from real destruction failure;
file pumps distinguish prior operation errors from current servicing failures.
Worker-manager and input-owner close retain per-resource destruction progress.
Completed MAIN detach/close stays consumed even if the Source wait fails, and that
failure survives in Outer/title retirement. Main and independent source review passed;
the complete production title compiles. Runtime failure/cancel/reuse remains open.

## Open boundaries

Mission construction/scaling and update-roster source repairs are integrated;
[rider loading](Rider%20loading.md) owns their contracts and missing playback producer.
[Gameplay speech](Gameplay%20speech.md) now joins the conditional course-entry
voice stop and complete reset/cue continuations across production callers.
Original `SyncedPad` factories back the optional module input gate's local/source
and receiver-only variants. Its allocating/admitting producer remains unrecovered;
the non-null branch stays guarded. Neither gap is established as the cause of the
recorded Single Event failure.

Original branch evidence and the connected continuation/cancellation review stay
in ignored local context. The previous production title passed its build and reached continued racing.
The current Player input/retirement batch passed Main and independent review and
the combined production build. No title run or fixture execution followed.
Complete the affected dependency before its next integrated verification;
Main owns the resumed title and genuine software-input qualification.
See [checklist](Work%20checklist.md) for the maintained tasks and acceptance limits.

## Script event coordination

[Composite event handling](../ports/xbox/native/game/scripts/script_embedded.c)
now implements the original music-synchronized event deferral and beat-wrap
admission. The metadata flag refers to music playback, not rider-dependent timing.
The [music context](../ports/xbox/native/game/audio/music_context.c) queries the
actual primary stream and song tempo under the stable audio actor lock; absent
ready playback preserves the original zero elapsed result. No synthetic clock,
fixed event progress or replacement music is supplied.

Channel selection resets the other camera's weight or retires it in the original
order. Completion applies original crossfade weights, advances the transition,
and removes channels absent from the linked active-event list. Unsigned frame
addition wraps before conversion; signed start subtraction, FP order and ordered
comparisons are preserved without clamps. Original type-7 capture backing remains
guarded; no unsupported camera or image is fabricated.

Scheduled frame/reset calls retain the real Sound service loan. Beat queries
release the audio lock before camera/transition work. Existing scope failures,
partial camera binding and transition errors remain owned through original leave,
cancellation and reuse; direct calls without the required service loan decline.
Main and independent connected source reviews and production-title compilation
passed. No game/window/test execution or visible sequence acceptance is claimed.

## High-refresh rendering and 90 Hz physics

Settings → Performance offers 60 or 90 Hz physics and frame limits of 60, 90,
120, 144, 165, 180, 240 or 400 FPS. Version 11 stores both choices. Earlier profiles
default to 60 for each. [GameModule](../ports/xbox/native/game/gameplay/production_game_module.c)
reads the confirmed pair at course activation. The original pair bypasses
extra sampling. A higher limit can also use the regular 60 Hz Player path.
The [execution manager](../ports/xbox/native/game/services/execution_manager.c)
records the scheduled deadline before the controller poll. The [input ring](../ports/xbox/native/game/input/replay_input.c)
publishes it alongside the actual observation times. Regular presentation
matches the consumed row to its completed pose step and keeps one clock
origin across consecutive deadlines. Independent rounding of the two tick
sequences can differ by one nanosecond. A missed deadline sequence, changed
epoch or row gap starts new camera and effect history. Decoding, Replay
and the independent physics clock still use actual input observations.

The [window presenter](../ports/xbox/native/game/host_frame_present.c) uses
the configured rate from startup. Applying or reverting a limit starts a new
pacing interval while retaining pause state. Pending receipts must retire first.
[Frontend draws](../ports/xbox/native/game/frontend/first_state_frame.c) can
redraw the actors and submit a captured UI between updates. The next update
or teardown releases the capture. Movies and fades keep their own timing.
Extra draws leave UI actions, sound, animation and input at their original cadence.

The [schedule](../ports/xbox/native/game/gameplay/gameplay_schedule.c) admits a
90 Hz clock after a completed update with an owned roster, matching poses,
an actual input seed and eligible [Replay](Replay.md#timed-physics-admission).
Incompatible starts keep regular timing before ownership transfers. The game
loop dispatches earned steps independently of legacy updates. Extra draws
require matched camera, rider, effect and HUD data and renderer readiness.
The frame limit is a target. Refresh, VSync and work per frame affect delivery.
Frame profiling distinguishes requested timing, admission, completed steps and
extra submissions. CPU checks cover clock arithmetic, pose sampling, delivery,
pause, storage and preferences. Populated behavior and frame rates are unverified.

### Owned Player step

[The Player step](../ports/xbox/native/game/player/player_step.c) binds the actual
manager tick and selected roster for the existing first-physics, animation, pose,
second-physics, matrix and nearby-loan retirement sequence. Human, Computer,
actor and Mission selection retains its real frame admission; the standalone
component route retains its existing two-Human boundary. Roster changes, reentry,
reset and Replay snapshots cannot overtake retained work. The real enclosing
manager publishes its legacy tick only after all its original later work completes.
Cancellation joins precursor operations and actual query loans before releasing
the bound roster; operation and cleanup failures remain distinct.

This is a native ownership prerequisite for separating physics from legacy logic,
not a new solver rate or an interpolated renderer. Main and independent review and optimized Debug title/lifecycle compilation passed.
A CPU-only check uses real gameplay/manager constructors, repeats no-step
cancellation, verifies cleared cancellation ownership and retires both owners.
It passed without media, window or gameplay execution. Positive physics/pose work,
nonempty query loans and cross-rate behavior are not qualified by that check. Cross-player contact/event ordering, current moving-world geometry, per-step
continuous/discrete adaptation, rate-aware Replay and coherent visual sampling
remain required below. Per-player retention is described below.

### Explicit Player step duration

The [step-time service](../ports/xbox/native/game/player/player_step_time.c)
binds duration to the actual executing Player transaction, its roster/sequence
and native manager lifetime. Stale, foreign, cancelled and unowned active-step
requests decline. Reset services refresh this borrow from the real manager;
completion/abort clears the step and manager reconstruction changes its lifetime.
Regular Player updates bind 60 Hz. The separate physics schedule binds 90 Hz.

Ground, air, board, mode-4 and wall continuous integration now read this duration.
Wall alignment receives explicit seconds. Contact prediction keeps its original
60 Hz internal sample grid and minimum-depth constants; changing those is not a
simulation-rate conversion. Material angular integration preserves its original
PC24 division at 60 Hz. Wind now scales its explicit velocity-gap relaxation by
legacy-frame duration, retaining the original 60 Hz gain/order. This is an Euler
conversion, not exact equality of trajectories across rates. Actor reactions and moving-world intervals have separate owners below.

[Mode 4](../ports/xbox/native/game/physics/player_mode4_frame.c) compares actual
post-displacement travel with two units per original frame, or four thirds
per 90 Hz sample. Only accepted body contacts update the position and timer.
The strict half-second escape threshold and collision impulses stay unchanged.
For a fixed unit normal the velocity correction preserves relative speed and
multiplies the tangent-to-normal ratio by the residual. Applying the residual
to the power of the step length in original frames preserves that ratio over
equal time. Extrapolating blends outside the decay range retain discrete 60 Hz
cadence. CPU checks cover matched time, moving surfaces, the travel boundary
and escape. Changing normals and sparse contacts still need comparison.

Player animation now receives independent absolute sampling and advancement
inputs: kind 11 retains its original absolute sample while channel/fade clocks
advance by the step duration. Transient channel approach scales by legacy-frame
units without rewriting stored rates; the 60 Hz path uses the original updater.
Button intensity preserves its original extended multiply/divide order. Animation
event/random ordering, tick-modulo selection and channel-rate producer units still
need cross-rate classification before activation. Paused/Script callers retain
the original animation wrapper.

The actual board override entry delegates its existing numerical integration to
a shared production routine. Main and independent source review and optimized Debug title/lifecycle builds
passed. A scoped CPU check passed declared numeric
60/90 Hz board motion, drag/gravity/damping, orientation and speed limits;
animation absolute/delta separation and event crossing over three 90 Hz steps;
and time-service refusal, legacy arithmetic and real empty-manager close/reuse.
This is not asset, nonempty
step, gameplay, GPU or independent-rendering acceptance. No game run is authorized.

### Control rates and input timers

The real input-mode callers now pass owned step time into
[boost control](../ports/xbox/native/game/physics/player_control.c). Drain uses
actual seconds while original press/event, Sound begin/empty/end, failure and
retirement behavior remain in place. The legacy entry retains 60 Hz. No control
binding changed. The
[control update](../ports/xbox/native/game/player/player_control22140.c) converts
its per-step attenuation factors with the legacy-frame exponent at 90 Hz; 60 Hz
uses the exact original constants. Direct effect and feet-weight approaches also
use the step units, while geometric/intensity thresholds remain original.

Start pumping and its smoothing timer, recovery phase, lean release/balance/turn
and nearby-reaction elapsed time now read the step duration. Their authored
legacy tick deadlines and discrete/random transitions have not been rescheduled.
[Wall balance](../ports/xbox/native/game/physics/player_wall_submode.c) separates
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

### Exact deadline ownership

[The fixed clock](../ports/xbox/native/game/services/fixed_clock.c) accounts for
monotonic elapsed time with integer rational deadlines. Earned opportunities,
actual completion, cancelled unstarted polling opportunities and remaining debt
are distinct. The grid rounds deadlines upward to nanoseconds without accumulating
fractional-period drift. Arithmetic overflow, backward observations and paying
unearned debt decline without changing state. Pure pause/resume retains prior
debt and fractional phase while excluding the paused interval; this API does not
yet control live gameplay pause or physics.

The real [callback scheduler](../ports/xbox/native/game/services/game_scheduler.c)
uses this owner at 60/1 and retains elapsed debt instead of collapsing multiple
notifications into one pending bit. Its existing public counters describe delivery
before registered callbacks finish; the read-only clock snapshot distinguishes
actual completion after those callbacks return. Registration changes and close
refuse a currently borrowed callback/context.

The [execution manager](../ports/xbox/native/game/services/execution_manager.c)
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
No game, media, window or GPU run occurred. See the [gap audit](Implementation%20gaps.md).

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

### Input observations and contact retention

[Raw capture](../ports/xbox/native/game/input/replay_input.c) records the actual
monotonic interval around polling all four controllers. The bounded
[input history](../ports/xbox/native/game/input/input_timeline.c) assigns a native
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
are described in [controller input](Controller%20input.md#cross-rate-observations).
The current 60 Hz Player step now borrows a completed immutable Source control
publication for its Human packet read; [input ownership](Controller%20input.md#immutable-controls-for-player-steps)
owns binding, rollback, lifecycle and qualification. The separate decoded reader
starts after the consumed seed and preserves later queued observations.

### Completed-step contact order and current queries

[Contact publication](../ports/xbox/native/game/physics/player_impact.c) preserves
last-contact selection within one actual Player step and retains sealed contacts
with their real object/definition/lifetime loans. Each owned transaction receives
a native ordering receipt. Cancellation may leave gaps; this is identity, not a
game clock or claimed physics completion. The manager publishes completion only
after the whole selected roster finishes its physics/pose/query retirement.

The [shared dispatcher](../ports/xbox/native/game/player/player_manager_contacts.c)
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
[fresh query](../ports/xbox/native/game/physics/player_nearby_query.c) refuses a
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

### Immutable trail commands

[Board-trail submission](../ports/xbox/native/game/physics/player_board_trail_draw.c)
previously retained mutable Player backing. Later per-view fading, index rebuilds,
reset or emission could change already queued geometry. Each draw now copies its
positions, colors, coordinates and selected index lists once; its actual passes
share that immutable snapshot until their commands are destroyed. Partial
submission and abort retain each attached command's own reference. Original
per-view fading and pass order remain unchanged.

This is one visual ownership dependency. Rider poses, cameras, moving-world
objects, particles, movie consumption, deferred retirement and post-draw Sound
still prevent treating repeated live drawing as independent rendering. Main and
independent source review and optimized Debug title/lifecycle compilation passed;
no visual, GPU or sustained performance qualification was performed.

### Retained skeletal poses

The actual [Scene matrix update](../ports/xbox/native/game/frontend/menu_scene_pose.c)
publishes immutable scaled/unscaled matrices and bone transforms. Initialization
copies the actual initialized arrays; later updates allocate before matrix mutation
and retain current/previous publication generations. Generations identify native
publications, not simulation ticks. A shared origin identifies one Scene lifetime
and stays alive with borrowed poses, so Scene close/reuse cannot confuse old and
new generations. Private backing exposes only const matrix views.

Primary and secondary mesh draws borrow the current published pose while retaining
the actual Scene for resource bindings. A directly translated intermediate pose
cannot draw before its matrix update publishes it. Allocation/overflow failures
retain the prior publication and propagate through Player/Replay callers; Scene
close drops its references while external pose loans retain their own storage.
Original scaled primary and unscaled secondary palette arithmetic stays unchanged.

Main and independent source review and optimized Debug title/lifecycle compilation
passed. A CPU check passed declared numeric pose updates, current/previous retention,
immutable old values, lifetime origin, Scene close and empty reuse. It uses the real
Scene constructor/update/close owners; it does not load an authored asset or draw.
Camera, attached effects, moving-world state, draw-side updates,
discontinuity/timestamp ownership and interpolation remain required before independent
rendering. Morph ownership is described below. No game/media/window/GPU run was performed.

### Morph publications and queued geometry

Scene poses now retain actual morph weights and an initialized-value mask. Loader
publication marks only prefixes written by real target construction; completed
animation evaluation marks its actual group outputs. Unwritten tails are not
presented as known values, and draws validate every target weight they consume.
Evaluation checkpoints only Scene outputs: a failed evaluation/publication restores
those outputs after the actual registry leave. It does not roll back enclosing
animation advancement, RNG or external services; failed registry retirement retains
the guard. Allocation/overflow errors propagate through errno-returning Player,
Replay and WScript callers while existing eligibility mappings remain intact.

Initial, weight-only and matrix publications have distinct kinds. Only actual
matrix updates advance matrix generation. Weight-only menu/WScript changes retain
the matrix values the original draw would use. Current/previous publications are
not necessarily adjacent physics poses and cannot yet serve as a timed physics
interpolation pair.

Both mesh producers compute morphs from the sampled weight slice using the original
math/cache order. Commands now own immutable copies of the resulting vertex stream;
execution does not reread a later mutable active bank. Actual command destruction
and existing frame/resource transfer own retirement, including partial submission.
The zero-target path keeps its actual stable zero stream and original draw gates.

Main and independent source reviews and optimized Debug title/lifecycle builds
passed. CPU numeric checks passed real target/buffer construction and updates,
known-prefix/unknown-tail publication, kind/matrix generation, zero-target behavior,
copy retention after later rebuilds and original buffer/Scene close. Actual authored
animation failure/registry recovery, mesh draw/GPU execution and sustained cost remain
unqualified. No game/media/window/GPU run was performed.

### Completed physics pose history and sampling

The real Player transaction now assigns a native owner/epoch/completed-step/rate
stamp. It retains each actual matrix publication after the pose phase, validates
the whole selected roster after query/contact retirement, then transfers all
candidate references and increments the completed-step counter without yielding.
An error or abort retains/releases the actual candidates without publishing a
completed physics step. First/second solver phases remain one update. These are
logical simulation stamps; no wall-clock 90 Hz coordinator is enabled.

[Scene physics history](../ports/xbox/native/game/player/menu_physics_pose.c)
keeps completed poses separately from initial, weight-only and other Scene
publications. Only consecutive stamps with matching owner, epoch, rate, cut,
origin, shape and captured matrix scale form an interpolation pair. Duplicate or
backward known stamps decline. Placement, Script entry, paused pose updates,
Replay restore and manager reset cut history. Scene close/reuse releases its
references while borrowed pairs remain independently owned. Mutable history
operations require Source serialization; retained snapshots do not require the
live Scene for their data lifetime.

The presentation sampler creates a separate immutable sampled pose. Endpoints
copy original bits; intermediate world-bone positions and known morph weights
interpolate, rotations use normalized shortest-arc spherical interpolation, and
the original affine builder plus captured row scales produces matrices. Unknown
weight cells are never read. Sampled publications have their own kind and zero
Scene generations; they neither mutate physics nor claim a simulation update.
The [presentation clock](../ports/xbox/native/game/services/fixed_clock.c) reads
a copy of the physics clock. It uses active time since the pause-adjusted origin
for both the fractional phase and the absolute render deadline. Missed render
slots coalesce. Overdue physics takes priority and retains its full debt.
The [rider presentation owner](../ports/xbox/native/game/player/player_presentation.h)
accepts a prior frame to suppress duplicate slots at the same rate and epoch.
It returns the earlier physics or render wake time. It requires two adjacent
completed poses for the full draw roster. Every entry must agree on the previous
and current step stamps, including the legacy ticks. Failed acquisition releases
the whole candidate. New history cuts invalidate further submissions.

Primary and secondary mesh commands can consume the same sampled Scene.
They evaluate sparse morph deltas into command-owned storage without advancing
the live double buffer or changing cached weights. Commands retain Scene and
morph resources independently after release of the presentation frame.
Live draws use the original path. Repeated draws, moving World objects,
effects and GPU retirement still need live qualification.

Each completed rider pose now includes position, orientation, shadow direction,
visibility bounds, occlusion sphere and the board bounds for override poses.
The sampled view pass uses the same phase as the skeleton. Board separation
and reattachment discard both earlier poses. Before scene commands start,
[frame acquisition](../ports/xbox/native/game/player/player_manager_draw.c)
checks the selected pair against the current rider, scene, effects and cameras.
A discontinuity uses the current scene for a regular draw and defers an extra
draw. Once commands begin, each view still checks its readers and reports
failures without repeating work. Lighting is
evaluated at the sampled hips. Visibility and detail selection stay local to
the draw. Only the original path writes gameplay visibility and suppression.
The sampled shadow uses both feet and the six bound bones. The first visible
view captures a target and retains it for the second view. Command and view
loans remain independent. Release the frame on the Source actor on abandonment.

[Scene submission](../ports/xbox/native/game/rendering/gameplay_scene_draw.c)
captures the committed cameras, viewports and controller selectors before
submitting either view. Audio continuation runs after visual submission at
the original boundary. A retry resumes the pending audio stage with the
original elapsed time. The sampled scene reuses eligible overlays and skips
extra frames when a coherent sample is unavailable. CPU checks covered root interpolation, override cuts,
shadow origin, projection, viewport, invalid bones and stale preparation.
Actual split-screen, texture and audio retries remain unqualified.

[Board presentation](../ports/xbox/native/game/player/player_board_presentation.h)
captures trails, rider markers and wakes in the sampled rider frame. Trail
colors fade in private storage and indices use separate strip and seam arrays.
The original draw still updates its own colors and index banks. Both paths use
the same index builder and command holds. Wakes copy the active columns and
oldest age from the actual ring. The marker uses the sampled head and a view
mask from the current mode. Frame texture readers cover submission through
both views or discard. The renderer owns queued commands independently.
Numeric checks covered the wrapped trail, every seam slot, truncation and
invalid indices. Real wake construction, advance, emission, wrap and close
passed at 20 and 30 columns with independent vertex copies. The sampled
marker, live effects and GPU output remain unqualified.

### Airborne presentation

[Board and flight sampling](../ports/xbox/native/game/physics/player_contact_sample.c)
keeps the original trajectory integrator. The 90 Hz sampler now applies the
fraction of each interval to position and velocity as a delta from its
last complete state. Rebasing replaces that time origin. The old 10 ms
cutoff remains on the 60 Hz path, including wall prediction. CPU checks
cover two seconds of samples at both rates and agreement where steps meet.
The [reported judder](Known%20behavior.md#three-step-disturbance-in-flight)
still needs a comparison under live collisions, rotations and landings.

[Camera history](../ports/xbox/native/game/gameplay/game_view_frame.c) stores
each view at the physics step it observed. At 90 Hz cameras can arrive one
or two steps apart. Regular and extra draws sample both camera and rider two
steps behind, about 22.2 ms. At 60 Hz they keep one step of history. A live
fallback sets a lower bound for reentry. Cuts require fresh history.

Before the start gate and after the finish, [scene draws](../ports/xbox/native/game/rendering/gameplay_scene_draw.c)
use the last two completed event updates. The camera and riders share one
step of delay. An ownership, projection, view, roster or pose discontinuity
starts a fresh pair. Unavailable scene data leaves the regular draw in place.
Extra frames reuse captured HUD commands. They do not run scripts or
advance effects, Replay, input or audio. Pause uses the frozen scene.
The next update retires the overlay. Exit releases both pose histories.

[Player steps](../ports/xbox/native/game/player/player_step.c) record the
rider transform, stance, clip and trick phase when composing the skeleton.
A later contact correction moves its reference point with the bones. Changes
to the rider after composition still reach physics and visibility independently.

[Pose history](../ports/xbox/native/game/player/menu_physics_pose.c) eases
the displayed skeleton through trick release, stance reversal and landing
over four steps at 60 Hz or six at 90 Hz. An intervening clip or immediate
jump can finish the blend. A landing starts from the last displayed pose.
The previous pose follows translation each step. It follows rotation only
within the same stance and movement mode, avoiding a second half turn.
A detached board, wipeout, incompatible skeleton, scale change or history
cut prevents carryover. Rendering samples both endpoints at the view time.
CPU checks cover both rates, early clip changes, stance reversal, release,
landing, immediate jump, wipeout and retained snapshots after a cut.

`NATIVE_AIR_SAMPLE` records time, stance, trick phase and sampled board
transform for the first rider. Compare consecutive samples within one
history. `NATIVE_AIR_BLEND_SKIP` leaves the completed pose available.

[Air and boost samples](../ports/xbox/native/game/player/player_ribbon_presentation.h)
build bounded vertex copies from the available rings and sampled hips,
board and rider axes. Air planes copy the three-slot owner by value. Each
rider retains the selected textures across views. The geometry builders
also serve the original draws. CPU checks covered both air styles, full
ring wrap, unwritten boost entries, edge-only output and independent storage.
PC13j keeps three completed effect updates alongside the camera timestamps.
Each presentation takes discrete values from the last row at or before
the delayed time rounded up to a nanosecond. The marker and ribbon anchors
use the interpolated pose. Trail geometry has separate history, frame and
command references. A missing row or failed publication blocks sampling.
CPU checks verified row selection at 180 FPS and independent ring copies.
Live roster changes, texture rebinding and GPU retirement remain unverified.

PC13k passes the scene camera snapshot to the sky transform and to World
visibility collection. Frustum bounds use the supplied camera depths with
the active renderer matrices. Direct callers retain their selected-view path.
Numeric checks covered translated and identity matrices and independent
near and far depth changes. The scene still takes its snapshot from the
active view layout. A complete sampled scene needs the remaining particles,
deferred work and lens updates to respect their original update cadence.

PC13l connects [sampled rider particles](../ports/xbox/native/game/player/player_particle_presentation.c)
to the effect rows. Active pairs and color tracks copy their full rings.
Each draw uses private emitter state and the original track producers.
Spark geometry, per-view anger indicators at the sampled head, spray,
forearm glow and attached effects follow the original roster pass order.
History and readers share ownership until retirement. Numeric checks covered
65 paired and 43 colored entries, independent copies and capacity rejection.
Real emitter submission and GPU texture retirement remain unqualified.

PC13m connects the [sampled scene entry](../ports/xbox/native/game/rendering/gameplay_scene_draw.c)
to the player frame owner, sky, World collection, effects, riders, objects,
fog, lens and terrain. The schedule retains the delivered slot without
keeping scene loans. Extra draws skip deferred advancement and use temporary
lens projections over held markers. They issue no lens queries. Renderer
tail callbacks distinguish sampled frames from original query banks. CPU
checks covered seven rates from 60 through 240 FPS, duplicate requests,
split-view bank reuse and counter wrap. The entry queues only 3D commands.
Host dispatch, overlay reuse, actual renderer submission, World effect side
effects, query retirement and shutdown remain open.

PC13n supplies the sampled camera through the World effect context.
Snow and rain use temporary wrapped origins relative to the last original
draw. Grouped emitters submit private per-object bounds and targets.
Sampled draws skip scripted splash resets and wait for pending transition
captures. CPU checks covered repeated offsets, wrap crossings and both
boundary signs. Dynamic actor and terrain weather commands still need
qualification across real command banks.

PC13o extends the guarded scene entry through renderer submission. The
[command banks](../ports/xbox/native/game/rendering/command_banks.c) copy the
original UI and timer commands before sorting. Glyph, billboard, line and
strip chains keep their vertex spans, matrix slots and texture references.
Each extra frame uses independent command ownership and aligned vertex
offsets. A stale row, changed display size, texture replacement, pre-scene
fade commands or unsupported UI commands prevent reuse. The packet retires
on replacement or schedule close. Numeric checks covered both strides and
out-of-range offsets. UI callbacks, sound and timer updates remain on the
original path. The host does not dispatch this entry yet. Align original
scene draws with the sampled timeline before enabling mixed cadence.
Real HUD capture, presentation and shutdown need qualification.

PC13p connects the production module to the idle Source loop. The guarded
schedule targets 180 FPS. A due input row or physics step takes priority.
A pending physics continuation waits before any draw. An idle submission
services callbacks and returns to dispatch without counting another update
or changing the original rate smoothing. The next wait uses the earlier
presentation or physics deadline.

Regular draws and idle submissions share the delayed two-view camera, rider
and effect samples. When late, the regular draw keeps the current render slot
and limits sampling to the committed physics window and newest camera.
A live fallback sets minimum camera and rider times for reentry. Extra draws
need a matching aligned overlay. Only regular draws advance the roster,
shadow flags, trail fade and indices, live emitters, lens queries, weather,
deferred retirement, UI and audio. The supplemental path holds an actor
operation through submission and treats failure after admission as terminal.

Optimized Debug title and lifecycle builds passed. CPU checks covered eight
rates including 180 FPS, unchanged outstanding physics debt, two-camera
alignment, fallback bounds and late draws. These checks did not exercise the
host loop, command retirement or actual presentation. Evidence is in
`.local/context/present-loop-20261211`.

PC13q separates regular draw count from physical bank rotation. Previously
every submitted draw advanced the same renderer counter. Two extra submissions
per regular draw would triple the warp phase increment and shorten waits for
model replacement, grid reload, map images and transition captures.
Both counters start with the four original setup rotations. Only regular
rotations advance the count used by those consumers. This also preserves
their time base across schedule handback. Supplemental submissions still
rotate real command banks, streams, matrices and query storage. Renderer
profiling includes both counts and marks supplemental frames. Reader releases,
texture cleanup and GPU completion retain their original owners.

Title and lifecycle builds passed. CPU checks compared the eight warp matrices
over 120 regular draws with two extra rotations per draw, checked the next
regular rotation and exercised signed counter wrap. GPU submission and live
retirement remain unqualified. See `.local/context/render-sequences-20261211`.

The optimized Debug title and lifecycle builds passed. CPU timing checks used
60 seconds of declared deadlines per rate at 30, 60, 90, 120, 144, 165, 180 and
240 FPS. Each finished 5,400 physics steps. At 180 FPS the 10,800 deadlines
alternated zero and one step. Checks also covered pause, debt, overflow, stale
pose refusal and sampled morph output with unchanged live backing. These are
numeric and lifetime checks. No window, game or GPU ran.

Main/independent source review and optimized Debug title/lifecycle builds passed.
One CPU check passed declared numeric matrix publication/history, weight-only
exclusion, scale/stamp/cut refusal, 60/90 rate metadata, exact endpoints, middle
translation/rotation/weights, antipodal quaternions, held-data close/reuse and real
empty-manager epoch/cancellation/reuse. This is not authored skeletal, actual
nonempty Player step, GPU, sustained high-refresh or 90 Hz gameplay acceptance.
No game, media, window or GPU run occurred.

### Manager and moving-world domains

The [Manager frame](../ports/xbox/native/game/player/player_manager_frame.c)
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

The [world domain](../ports/xbox/native/game/grid/grid_actor_process.c) binds
the real Source actor, caller identity, World, spatial/render owners and rail
coefficients. Body integration and spatial publication use the owned interval;
Script, activation, finish and attachment effects retain their legacy boundary.
[Path controller exits](Known%20behavior.md#leaving-a-moving-object-at-90-hz)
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
history. The [private Replay recovery frame](Replay.md#timed-seek-and-recovery)
preserves the intervals after handback. [BASIC admission](../ports/xbox/native/game/grid/grid_basic_owner.c)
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
PC12b binds the [physical packet writer](Replay.md#physical-input-track)
before World mutation and checks the selected roster and actual reads at step
completion. The inactive modes retain no packet data. Recording admission
still requires post-suffix capture and event history.
The recording entry uses the same scheduler as the live World and Player.

The [AI receipt](../ports/xbox/native/game/player/player_computer_receipt.h)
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

The [timing owner](../ports/xbox/native/game/replay/player_domain_timing.c) binds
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
See [causal input](Controller%20input.md#input-event-delivery-within-physics-steps).

The [schedule](../ports/xbox/native/game/gameplay/gameplay_schedule.c) and native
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
[input delivery](Controller%20input.md#input-event-delivery-within-physics-steps).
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
to the same Human or Mission controller. See [controller input](Controller%20input.md).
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

### What the current source establishes

- [Game loop](../ports/xbox/native/game/services/game_loop.c) initializes 60 Hz and
  a binary32 1/60-second interval; draw requires at least one consumed update.
  [Scheduler](../ports/xbox/native/game/services/game_scheduler.c) also initializes
  60 Hz. Current stalls and input/continuation gates prevent equating these nominal
  rates with an independently paced, sustained real-time solver.
- [Control](../ports/xbox/native/game/physics/player_control.c),
  [ground physics](../ports/xbox/native/game/physics/player_ground_physics_frame.c)
  and air/contact paths now read explicit step duration at the adapted continuous
  sites; control, per-call rates and discrete counters still need classification.
  [PlayerManager](../ports/xbox/native/game/player/player_manager_frame.c) publishes
  one successful tick after its full ordered roster/effects/Focus/Danger work.
  First and second physics phases belong to that update; they are not evidence
  of two independent time steps or a 120 Hz solver.
- [Replay recording](../ports/xbox/native/game/replay/replay_owner.c) uses tick
  coordinates and snapshots at tick modulo 60. Replay, Script, Player input,
  physics, effects, crowds and cameras share ordered simulation ownership.
- [Presenter](../ports/xbox/native/game/host_frame_present.c) has an optional
  144 Hz retained-command redraw path, with no production enable caller found.
  It repeats existing poses. Calling the current Source draw more often is also
  unsafe: [scene draw](../ports/xbox/native/game/rendering/gameplay_scene_draw.c)
  advances deferred ownership and Sound, while Player/effect draw mutates live
  state. Neither is an independent interpolated scene renderer.

### Proposed timing domains

| Domain | Target | Responsibility |
| --- | --- | --- |
| Host | Monotonic elapsed time | Real deadlines, window/input servicing, settings confirmation and suspend handling |
| Physics | Fixed 1/90 second, about 11.11 ms | Complete player/contact/constraint and coupled moving-world work; never tied to presented frame count |
| Legacy game logic | Original 60 Hz units where authored | Script, race/countdown/scoring, discrete actions, RNG and effect/animation events after their dependencies are classified |
| Rendering | Independent configurable frame cap and supported display pacing | Consume completed visual snapshots, interpolate presentation and submit real GPU work |
| Media | Actual movie/audio clocks | Preserve playback speed and synchronization across all other rates |

Use a monotonic accumulator with integer/rational deadline accounting to avoid
rounding nanoseconds to a drifting nominal 90 Hz period. Advance only completed
fixed physics steps; retain fractional time. Scale genuine slow-motion/time-scale
inputs deliberately. Pause/suspend rebases host deadlines without simulating the
paused interval. A fixed step with interpolated presentation is a documented way
to separate rates; it does not prove this game's changed solver preserves its
trajectories. See [Fiedler's timestep treatment](https://gafferongames.com/post/fix_your_timestep/).

A render iteration may see zero, one or several due physics steps. Bound catch-up
work and retain explicit debt; never enlarge the physics step or silently skip
contacts/events to catch up. Sustained overload means the requested real-time
rate is not met and must be reported. The 90 Hz cap specifies fixed physics time
advancement per unpaused simulated second, not 90 updates per rendered frame;
short recovery batches do not select a higher solver rate.

60 and 90 have a 3:2 ratio: their deadlines align every 1/30 second. Use one
ordered scheduler with a defined same-deadline order and explicit crossing events;
do not alternate whole PlayerManager updates or round 90 Hz into 60 Hz ticks.
Queue timestamped input edges exactly once, retain held analog state and classify
which commands belong to physics versus legacy gameplay. Contact/landing/finish
and moving-object events need stable identities, timestamps and one-time delivery
to their game-logic consumers. The exact event ordering is an implementation
prerequisite; independent worker threads are not required by independent rates.

Publish prior/current immutable visual states only after coherent completed work.
Interpolate positions/orientations and corresponding camera/pose data into render
storage; never write interpolation into collisions, scoring, saves or Replay.
Interpolation of two completed physics states normally adds one physics interval
of visual history, about 11.11 ms here. All animated/effect/HUD data need explicit
sampling rules; interpolating the camera alone is insufficient. Snap history on
teleport, respawn, camera cut, seek, restart, course transfer and mode changes.
Retain scene resources through every snapshot/command/image reader and real
fence. Move update/audio/RNG side effects out of repeated presentation first.

### Required adaptation and acceptance

This is a gameplay-affecting extension. Replacing 60 with 90 in a scheduler while
keeping 1/60 integration runs time-based motion too fast; replacing constants
alone still changes contact decisions, branch thresholds and rounding. Classify
continuous integration, impulses, per-tick damping, discrete counters, animation
root motion, moving-world contacts, query freshness and effect/random emission.
Convert units intentionally; impulses and dimensionless thresholds are not all
multiplied by 60/90. Preserve all-player phase order and pending child ownership.
Physics-related animation, terrain/actor backing and collision readers must be
available at the new tick; keep unrelated Script/RNG events at their authored
cadence. A single authoritative owner must reconcile the two domains.

Native 90 Hz Replay recordings need versioned timing metadata, both tick domains,
input/event sampling, physics state, scheduler phase and coherent restore/seek.
Keep original/legacy recordings on the original timing path; never reinterpret
60-based ticks as 90 or overwrite Xbox save/Replay formats. Render frames create
no extra recorded simulation ticks. Live settings changes must not change the
physics cadence when selecting a display refresh or render cap.

Implement in order: timing-domain/caller classification; fixed scheduler and
input/event ownership; complete 90 Hz physics/world adaptation; versioned Replay;
read-only render snapshots/interpolation and native frame-cap/pacing integration.
Only then perform separately authorized qualification across matched elapsed-time
inputs, ground/air/rails/wall/landing/boost, moving actors, two-player, low/high
render rates, overload, Pause/restart, Replay seek, media and shutdown. Compare
speed, jump/landing timing, collision outcomes, score and audio against the 60 Hz
reference; exact retail trajectories cannot be promised at a different step.
Measure CPU physics time separately: 90 Hz schedules 50% more steps than 60 Hz,
but neither total CPU cost nor FPS benefit follows from that arithmetic.
