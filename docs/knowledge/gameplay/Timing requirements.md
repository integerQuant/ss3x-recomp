# Timing requirements

[Gameplay frames](Gameplay%20frames.md)

## What the current source establishes

- [Game loop](../../../src/game/services/process/game_loop.c) initializes 60 Hz and
  a binary32 1/60-second interval; draw requires at least one consumed update.
  [Scheduler](../../../src/game/services/process/game_scheduler.c) also initializes
  60 Hz. Current stalls and input/continuation gates prevent equating these nominal
  rates with an independently paced, sustained real-time solver.
- [Control](../../../src/game/physics/control/control.c),
  [ground physics](../../../src/game/physics/ground/ground_physics_frame.c)
  and air/contact paths now read explicit step duration at the adapted continuous
  sites; control, per-call rates and discrete counters still need classification.
  [PlayerManager](../../../src/game/player/manager/frame.c) publishes
  one successful tick after its full ordered roster/effects/Focus/Danger work.
  First and second physics phases belong to that update; they are not evidence
  of two independent time steps or a 120 Hz solver.
- [Replay recording](../../../src/game/replay/replay_owner.c) uses tick
  coordinates and snapshots at tick modulo 60. Replay, Script, Player input,
  physics, effects, crowds and cameras share ordered simulation ownership.
- [Presenter](../../../src/platform/common/frame_present.c) has an optional
  144 Hz retained-command redraw path, with no production enable caller found.
  It repeats existing poses. Calling the current Source draw more often is also
  unsafe: [scene draw](../../../src/game/rendering/frames/gameplay_scene_draw.c)
  advances deferred ownership and Sound, while Player/effect draw mutates live
  state. Neither is an independent interpolated scene renderer.

## Proposed timing domains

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

## Required adaptation and acceptance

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
