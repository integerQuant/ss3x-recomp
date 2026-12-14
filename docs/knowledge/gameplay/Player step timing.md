# Player step timing

[Gameplay frames](Gameplay%20frames.md)

## Owned Player step

[The Player step](../../../src/game/player/physics/step.c) binds the actual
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

## Explicit Player step duration

The [step-time service](../../../src/game/player/physics/step_time.c)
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

[Mode 4](../../../src/game/physics/control/mode4_frame.c) compares actual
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
