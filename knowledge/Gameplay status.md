# Gameplay status

The old character-selection frontier is cleared. Normal Single Event entry reaches
an activated native GameModule and a rendered pre-event scene. The owner also
confirmed brief responsive gameplay with NPC models. Reliable sustained play and
a complete event remain open. Runtime launches are stopped until the owner asks.

## Evidence and limits

| Path | Established behavior | Remaining failure |
| --- | --- | --- |
| Single Event → Zoe → Peak 1 → Race → Snow Jam | Agent observed normal loading, activation, course scene, Radio BIG and intro skip. | That executable rejected countdown entry; its original-backed correction was integrated afterward. |
| Same selection after the countdown correction | Owner saw recognizable but broken geometry, NPC models and brief gameplay; control responded. | Process returned `EINVAL` from the game loop. Exact failing owner was not logged. |
| Conquer the Mountain | An earlier owner attempt completed course construction and entered rider loading. | Roster loading returned `EBUSY`; cleanup remained retained. |

That recorded title exited with a handled native error, not a recorded segmentation
fault. Retirement completed while preserving that error. This does not establish
successful normal gameplay shutdown. Overall process time and renderer frame
counters include menus and loading; they do not measure gameplay duration.
Owner observations establish brief control response, without proving every input,
physical-device qualification, collision correctness, animation or simulation fidelity.

## Production changes in this checkpoint

My Rules reads its selected row pair correctly. Computer allocation and tuning use
the existing Source rendezvous. Shared Sound startup follows original session
conditions. Countdown entry/update follow original category dispatch and timer
conversion. These changes are integrated into the launched production target;
broader mode/course variants and complete lifecycles remain unqualified.

Subsequent [frame repairs](Gameplay%20frames.md), [rider loading](Rider%20loading.md),
[CourseInput](Course%20input.md), [terrain lifetime](Terrain%20rendering.md),
[Speech](Gameplay%20speech.md) and [UI retirement](UI%20lifetime.md) are integrated
production source. The latest title compiles and links; it has not been launched.
The older recorded gameplay evidence does not qualify these source batches or
establish resolution of the recorded failures.

## Development entry points

1. Resolve the gameplay `EINVAL` through complete frame, state, Player/Manager,
   Script, Sound, Replay and draw ownership; preserve the first failing boundary.
2. Resolve the separate career roster `EBUSY` and retained cleanup through the
   complete load/callback/retirement contract.
3. Trace corrupt geometry through real World/category publication, camera/matrix,
   vertex/index/material decoding, rider pose/skinning and queued reader lifetimes.

Use saved original evidence before designing repairs. Finish connected dependencies
and review readiness before any later verification; runtime still requires an
explicit owner request. Do not bypass guards or prepare game state to reach a path.

The exact executable, native source snapshot, patch, logs, screenshots, original
analysis and receipt identity corrections are archived under ignored local context.
The installed title and original media/saves were preserved. This checkpoint does
not close [Replay](Replay.md), historical row 47 or the full gameplay checklist.

See [runtime](Runtime%20and%20startup.md), [riders/world](Riders%20and%20world.md),
[checklist](Work%20checklist.md) and [evidence rules](Evidence.md).
