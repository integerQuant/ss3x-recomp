# Course input

CourseInput owns the separate Mission controller stream and one independent saved
world snapshot. Ordinary Human input still comes from its real controller owner.
Current ownership and Mission-polling changes passed independent source review
and production-title compilation. Runtime qualification remains open in the
[checklist](Work%20checklist.md).

## Data and frame execution

[The stream](../ports/xbox/native/game/native_course_input_stream.c) decodes packed
playback at the file boundary into native values, cursor, used length, Manager tick
and the six-word gameplay RNG state. Each record contains its actual control count
and quantized byte values. Bounds and complete record boundaries are checked before
publication. No saved Xbox object layout remains in the runtime representation.

[The packed decoder](../ports/xbox/native/game/native_huffman_pack.c) implements the
original canonical Huffman table, symbol permutation, literal/repeat/end escapes
and both delta variants. It bounds input, output, table sizes and repetitions.

Playback consumes one record per admitted simulation frame and updates the real
Mission controls. Recording quantizes the actual Human values and delivers the
quantized values through the same pressed/released/repeat updater as normal input.
Simulation is blocked only when playback is exhausted or recording capacity is
reached. The previous native mode-only check incorrectly blocked every such frame.

## Modes and ownership

[CourseInput](../ports/xbox/native/game/native_gameplay_course_input.c) retains real
file requests, controller loans, the typed stream and its own native Replay frame.
A completed missing file is ready to decline playback, matching the original.
The earlier native readiness check required a payload and could wait forever.
The shipped playback archive is empty. No playback payload or trigger is fabricated.

Playback start retires the old Mission, constructs and resets the new Mission,
selects the original Replay state, captures the current world once, resets the
stream cursor, restores its RNG/tick and transfers the view target. Stop rebuilds
the Mission again, restores the saved Replay state/world and returns the camera to
Human zero. Preview mode uses the same independent snapshot without consuming input.
Camera transfer moves actual Player loans for the outer Chase and its algorithms.

Mission loading originally polls synchronously with an alertable wait derived from
the configured game frequency. Native loading keeps explicit runnable polls separate
from file-worker waits; neither creates a gameplay tick. Each real file/reset child
returns its own completion and error receipt through Scene, Player and Mission.

Source reservations retain the operation across admitted children. Exact callers
own Mission construction/retirement, course reset and the outer stop. Cancellation
joins those children and restore before releasing the reservation. Operation and
cleanup failures stay separate; parent ownership survives a failure before its
outer stage advances. Saved programs/collision records use the native frame owner.

## Production callers and limits

Simulation invokes the frame producer. WScript playback requests and frame cases
five/six implement the original entry/exit sequence. Challenge UI stop/restore
retains the actual accepted menu action, validates its selected object and resumes
without another input or repeated menu suffix. Independent work remains refused.

Root restart with an active CourseInput mode remains guarded before mutation.
Opening it requires complete ownership across the retained Pause/state parent and
Module snapshot restoration, which restores real selectors and state scalars. A
State4-only exception or skipping those fields would not complete the contract.
Module admission must precede destructive actor work, and equal selectors alone
do not establish State2, State10 or special-state Script/HUD/stack ownership.
Ordinary mode-zero restart does not require that restoration.

The alternate recording-mode writer and a normal retail preview-menu producer
have not been recovered. Those triggers are not invented. The shipped archive
provides no successful playback payload for qualification. Source implementation
and compilation cannot establish complete Mission, Replay or gameplay acceptance.
The optional module delayed-input queue is a different owner and remains guarded.
See [rider loading](Rider%20loading.md) and [gameplay frames](Gameplay%20frames.md).
