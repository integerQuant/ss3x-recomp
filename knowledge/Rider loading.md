# Rider loading and selected rosters

Native ownership from the production loader through Human, Computer and Mission
loading, reset, frame selection and retirement. Runtime outcomes remain in
[gameplay status](Gameplay%20status.md); the launched source batch reaches normal racing. Career and broader variants remain open.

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
stay terminal; file, attachment and decompression failures survive cancellation. Completed failed
file statuses also survive cancellation when the file API supplies no native errno;
a genuine cancelled request remains distinct from a failed read.

Loading readiness, pending-rider selection, frame admission and draw visibility
honor the outstanding reset. Actual reset failures remain terminal. The Player
lifetime preserves a failed load's first error through cancellation and retirement;
retirement refuses to destroy a finalizer that is still executing. Roster teardown
joins typed music, Player/phase and initialization outcomes before owners clear.
The loading prefix retains those errors; a voluntary close invents no load failure.

[Manager reset](../ports/xbox/native/game/native_player_manager.c) consumes typed
reset outcomes. A Script callback may reset its real Player inside the Manager frame only under
that frame's exact active Source operation. Foreign/reentrant operations remain
refused. An unfinished admission with no operation or cleanup failure can
resume; a failed operation cannot become a wait solely because its errno is busy.
The populated loader now receives an explicit pending receipt only from its typed
unfinished Player reset. A parent cursor alone cannot turn a service refusal into
a wait. Frontend teardown retires autoload streams before this loader starts; no
foreign save stream is appropriated as a reset child. This latest join compiles in production; career qualification remains open.

Production loading/reset/frame services use the module-owned roster context,
which survives until Manager retirement. Empty and incremental rosters no longer
require Human 0. Independent Human callers keep their own context; the loader
processes one real pending Player in common roster order.
## Mission construction and simulation

The original Mission factory attempts to scale a null Scene before its real load
constructs that Scene. Native code previously silently discarded the request.
The authorized correction retains the authored half-scale request until actual
Scene construction, before emitter binding and asset loading. It preserves the
later ordinary service-scale update, without constructing or loading a Scene early.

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

Special reset now traverses the real published Human readiness during its owning
load/transition reset and active Script retirement leave. Generic callers retain
the populated guard. Cancellation joins every Human scope before releasing slots,
retains typed failures and waits for the real loading worker. This fixes a proved
admission conflict without attributing the older career failure to that route.
Career completion, cancellation and reuse still require production qualification.
See [gameplay frames](Gameplay%20frames.md), [riders/world](Riders%20and%20world.md)
and the [checklist](Work%20checklist.md).
