# Rider loading and selected rosters

Native ownership from the production loader through Human, Computer and Mission
loading, reset, frame selection and retirement. Runtime outcomes remain in
[gameplay status](Gameplay%20status.md); the source batch builds in the production title and has not been run.

## Loading and reset

[Player loading](../ports/xbox/native/game/native_player_load.c) creates real Scene,
animation, pose, collision and nearby-query backing before reset. Original publishes
its loaded state before executing reset. Native code now tracks the outstanding
reset separately: a genuine admission wait resumes that reset without repeating
prefix construction, Scene adoption or random animation selection.

Scene asset retirement consumes typed file outcomes. Incremental asset loading now
uses the same typed close contract: a real wait retains its file and buffer without
advancing attachment or Scene stages. The previous success-only wait check could
never recognize the legacy wrapper's busy result. Genuine operation/cleanup errors
stay terminal; file, attachment and decompression failures survive cancellation.

Loading readiness, pending-rider selection, frame admission and draw visibility
honor the outstanding reset. Actual reset failures remain terminal. The Player
lifetime preserves a failed load's first error through cancellation and retirement;
retirement refuses to destroy a finalizer that is still executing.

[Manager reset](../ports/xbox/native/game/native_player_manager.c) consumes typed
reset outcomes. A Script callback may reset its real Player inside the Manager frame only under
that frame's exact active Source operation. Foreign/reentrant operations remain
refused. An unfinished admission with no operation or cleanup failure can
resume; a failed operation cannot become a wait solely because its errno is busy.
The populated loader preserves this distinction and reports its first actual
construction/load/reset failure with the real child cursors.

Production incremental loading/reset/frame services now come from the GameModule's real roster context.
That context is created by the loader and survives until Manager retirement. The
previous unconditional dependency on Human 0 could reject a valid empty selected
roster or incremental rider load. Existing independent Human-owned callers retain
their actual context. The loader still processes one genuine pending Player in
common roster order; it does not construct a substitute Human or retry failed work.

## Mission construction and simulation

The original Mission factory attempts to scale a null Scene before its real load
constructs that Scene. Native code previously silently discarded the request.
The authorized correction retains the authored half-scale request until actual
Scene construction, before emitter binding and asset loading. It preserves the
later ordinary service-scale update, without constructing or loading a Scene early.
Original bytes and constructor/factory comparisons are archived locally.

The real update selector now follows the original CourseInput condition: with a
Mission present, mode zero updates Human 0; nonzero modes update Human 0 and the
Mission. The original Focus publication for the other/primary rider remains in
frame order. Physics effects use the same selected roster. Draw selection remains
its separate original responsibility. Counts and live ownership remain validated.

## Remaining dependency and qualification

[CourseInput](Course%20input.md) now implements native stream execution, independent
snapshot capture/restore, Mission replacement, camera transfer and retained
Script/UI stop callers. Its source checkpoint does not qualify full Mission entry;
the retail playback archive is empty and alternate trigger coverage remains open.

These changes do not establish the cause or resolution of the saved career busy
failure or gameplay invalid-argument failure. The next qualification must use real
production callers and cover completion, failure, cancellation and reuse together.
See [gameplay frames](Gameplay%20frames.md), [riders/world](Riders%20and%20world.md)
and the [checklist](Work%20checklist.md).
