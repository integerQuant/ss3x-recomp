# Native cancellation and shutdown

[Known behavior](../Known%20behavior.md)

## Gameplay window close

Closing Snow Jam at 120 FPS while the game checked whether a draw
could start produced an exit error of 125. The game loop recognized
the request, but module retirement recorded an additional frame failure.
The [gameplay module](../../../src/game/gameplay/session/production_game_module.c)
now identifies a close during update or draw admission after checking for
worker, callback and module errors. [Title retirement](../../../src/game/services/startup/title_entry.c)
accepts a duplicate cancellation only with a matching frame result and
the retained loop close request or a confirmed graphics close. Independent
operation and cleanup errors still propagate. At 144 FPS on Linux, a debugger held
the gameplay thread at draw entry after the timing window. The SDL
thread processed a normal window close. After resuming, the title
logged `NATIVE_FRAME_CLOSE method=draw` and exited with status zero.
Close during update admission has the same check but was not forced.

## Operation retirement

Interrupted native operations now retain their real children until retirement
completes. Earlier operation failures and new cleanup failures travel separately;
a completed stop can report an error while still allowing allocation destruction.
UI retirement retains the exact child after it leaves the context list. Replay
cancellation releases refresh queries and camera operations before incoming actors.
Module cancellation joins WScript before UI that depends on those Script owners.
Known graphics-host-close frame cancellations now retain their origin through
module/process retirement. Only the matching duplicate is filtered at the title;
independent operation and cleanup failures remain reportable. The final ordinary
close passed; exact canceled-draw branch qualification remains open.

File workers reject self-join before locking; pending requests retain their buffers.
Consumed close and unlock errors survive later waits. MIDI unregister removes its
actual callback even after backend configuration ends. Music and pause cancellation
respect the admitted caller, including refusal while another caller owns the work.
These native lifetime corrections preserve game progression and original inputs;
the combined integration checkpoint records their verification limits.

The integrated source builds. Movie startup and frontend menu progression now
pass the actual title; full Replay acceptance remains open. Normal frontend
window-close acceptance is recorded below.

Movie retirement previously pumped the real Source file callbacks while joining
stream cancellation and CLOSE. Integration replaced that wait with a blocking
stream join and both fresh callers failed before frontend entry. The repair restores
callback-driven waiting, retains explicit orphan-request consumption and keeps
operation failures separate from cleanup failures. Actual title movie playback,
skip and later frontend entry now pass.

Frontend rider setup uses a one-shot animation whose genuine completion selects
the normal character idle animation. The native frontend updater previously
rejected that authored update/completion pair. It now advances the original clip,
processes its real completion event and selects idle through the live catalog,
character mask and shared RNG, preserving the outgoing fade.

Sequence callbacks now defer while a published direct stream has an actual native
registry continuation. They cannot query or advance Sequence work against a stream
being reset or removed during a real file wait. Playback clocks and completion
remain with their existing owners; ordinary callbacks resume after the owner joins.

Map visibility previously searched the decorative template for panels actually
owned by the main Map graph. Original context helpers search every attached screen.
The native lookup now preserves that contract for map stages, info, confirmation,
indicators and frontend admission. Actual title Peak/Mode/Event navigation, Back
and reopening now render separate panels; gameplay-map qualification remains open.

Render commands previously replaced originating graphics cancellation with a generic
failure. They now use the existing first-error-preserving renderer failure owner.
A second shutdown defect dropped a file request's retirement receipt when its real
callback consumed it during a wait. The wait now publishes that actual retirement,
without treating it as an unconsumed completed request or clearing real errors.
The actual title passes normal window close after frontend navigation and My Rules:
all owners retire and the process exits successfully. These corrections are in
production and reversible in Git; broader gameplay/Replay shutdown remains open.

My Rules confirmation previously treated the selected row as a menu, rejecting
Continue before event loading. Original notifications pass the row pair and inspect
its second child’s rule command. The production handler now follows that contract:
Continue launches the selected event; A on a rule remains in the screen. Back,
selector changes and help retain their separate existing handlers. Actual title
confirmation now reaches module activation. Original menu, pair and rule-handler
evidence stays local; [gameplay status](../gameplay/Gameplay%20status.md) owns runtime limits.

Computer-roster construction used Source-only character-state borrows during
allocation and tuning on the loader worker. Both now use the existing synchronous
service rendezvous, preserving actual loaded owners, validation and errors. Ordinary
Source callers remain direct. Construction, selection publication, partial abort,
load/reset and shutdown were reviewed together. Single Event allocation/loading
passes; broader variants and complete lifecycle qualification remain open.

Gameplay Sound startup retained an obsolete category restriction despite its native
query, reset and rider-sound backing. Original startup applies these owners across
game categories. Native admission now preserves that shared contract, choosing
startup music and course-announcement speech by the original session conditions.
Actual Sound capabilities, partial failures and cancellation remain with their
existing owners. Normal Race activation reaches the real pre-event scene.
[Gameplay status](../gameplay/Gameplay%20status.md) records later play and remaining defects.

Countdown entry/update retained category guards from earlier component coverage,
rejecting Race after the real intro skip. Original entry uses the same countdown
for categories outside its immediate-transition cases. Native entry/update now use
that shared contract, including immediate transitions for categories four through
six and retained category/session consistency. Countdown cue conversion preserves
the original integer-to-float rounding across the full signed timer range. Real
Manager ticks, Script start-light/gate calls, Replay and Sound owners remain required.

Gameplay frame repairs restore original Replay/optional-input/camera gating and
empty-roster ordering. Native Script phase-end waits now retain their real Sound
child; operation errors survive frame release. [Gameplay frames](../gameplay/Gameplay%20frames.md)
records the original contracts, defects, resulting behavior and evidence limits.
The production title compiles; runtime behavior remains unverified and no gameplay
error closure is claimed.

[Rider loading](../gameplay/Rider%20loading.md) retains unfinished resets, typed asset-close
waits and actual file/attachment/decode failures through retirement. Incremental
loading/reset/frame services use the real module-owned roster context. Mission
construction defers its original null-Scene scale call until actual Scene creation;
update selection and Focus follow the original branches. Script reset requires
its exact owning Manager frame operation. These source repairs do not establish
the recorded career busy failure's cause or resolution. Roster/prefix teardown
now joins typed child outcomes before consumption; failed file statuses survive
cancellation, and voluntary close does not synthesize a startup error.

CourseInput now follows the original completed-missing-file decline and consumes
playback/recording frames before deciding whether simulation is blocked. Native
previously required a payload for readiness and blocked all frames in those modes.
[Course input](../input/Course%20input.md) owns the contracts, lifecycle repairs and remaining
producer/qualification limits. These source changes do not resolve the recorded
normal gameplay error by themselves.

Terrain queue ownership now ends at actual submission or explicit cancellation,
while generated commands keep their own range loans. Streaming retirement now
recognizes pending entries and last-owner draw readers; requests during partial
cleanup reload after retirement rather than reviving missing resources. World
detach releases its retained normal table. [Terrain rendering](../presentation/Terrain%20rendering.md)
records the defect, native ownership contract and qualification limits. No visible
geometry or recorded gameplay-error closure is claimed.

Gameplay speech now uses separate reset receipts across course entry, pause,
announcements and deferred cues. Native waits retain the interrupted action and
voice-update stage instead of failing busy or repeating dispatch. The original
announcement priority chain replaces an extra native cue case. [Gameplay speech](../gameplay/Gameplay%20speech.md)
records the original behavior, ownership corrections and remaining qualification.
Empty deferred dispatch now declines before gameplay-owner admission, correcting
the frontend `ENODATA` exposed by the resumed title run.

UI allocation retirement now retains a context after an unconsumed destructor,
blocks republication and keeps teardown attached to the actual owner. The normal
and transition constructors initialize native continuation metadata, including
fields previously left indeterminate in transition allocations. [UI lifetime](../presentation/UI%20lifetime.md)
records the defect and retry/shutdown contract. [Replay UI](../replay/Replay%20UI.md) also
restores the original saved-playback HUD variant, dispatches its concrete retirement,
clears the weak HUD pointer and checks its actual owned popup-stack depth.

Wake emission originally reads its real zero offset from process backing. Native
production supplied the other borrowed inputs but left that pointer unset, causing
`EINVAL` when an actual rider first emitted. The frame caller now borrows the World
zero vector; the real route now reaches racing beyond that stop.
[Gameplay frames](../gameplay/Gameplay%20frames.md) records the qualification limits.

Special reset invokes the real Human-readiness traversal during populated loading.
Native rejected that owning reset as busy. [Rider loading](../gameplay/Rider%20loading.md) now
admits the precise reset/Script-leave owner and joins all Human scopes before
cancellation releases their published slots. Runtime qualification remains open.

The populated loader now distinguishes a typed unfinished Player reset from a
synchronous service refusal. It previously inferred a wait from any retained
parent cursor. [Rider loading](../gameplay/Rider%20loading.md) records ownership and limits.
The title also reports its retained MAIN graphics cause before generic Source
presentation-abort reporting can hide it; [graphics presentation](../presentation/Graphics%20presentation.md)
remains unresolved.

Captured output preparation now retains its actual snapshot copy and partial image
loan across a fence timeout. Native previously published that wait as a failure and
blocked the required retry. [Graphics presentation](../presentation/Graphics%20presentation.md) owns
image/queue readiness, failed-copy retirement and abort/reuse; the recorded MAIN
cause remains unattributed.

Roster shutdown now consumes completed quiescence failures, accounts for Mission
loans, joins all Player scopes before destruction and continues after synchronous
record failures. Phase preflight no longer strands an unowned cancellation.
[Rider loading](../gameplay/Rider%20loading.md) records the contract and qualification limits.

Motorless gameplay rumble now reports unavailable without creating a nonexistent
uncertain effect that kills MAIN input dispatch. Typed input retirement preserves
actual token consumption and separate cleanup failures, including failed open,
background quiescence and sampling/refresh races. [Controller input](../input/Controller%20input.md)
owns the full native contract and runtime qualification limits.
