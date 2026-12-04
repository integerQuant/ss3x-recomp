# Pause and return

[Gameplay status](Gameplay%20status.md) establishes continued racing and Pause
admission. Resume/restart, confirmed quit, completed frontend return and reentry
remain unqualified. This note owns the connected implementation responsibility.

## Production path

The selected Pause action opens its real confirmation or profile child. Replay
must finish its actual stop before the caller requests gameplay State6 and
publishes the native pre-frontend loading successor. The game loop joins that
successor's worker and retires the current module before activating it. Frontend
loading uses the live selection/results branch and preserves its real UI/assets.

Choice and profile continuations retain the initiating controller slot across
later callbacks. The profile maps that slot to the actual selected rider.
Unused Pause rows must be disabled as well as hidden. The unread-message pulse
uses actual profile unread state; it does not create a notification.

## Connected work

Replay stop distinguishes completed work, an admitted resumable child and a
retained failed child. Caller identity prevents another menu or frame from
resuming or cancelling it. Scope refusal stays separate from ownership: a live
child cannot disappear merely because its scope is temporarily inaccessible.
Actual child receipts must establish waits through restore, actors, audio and
camera work; phase numbers or an error code alone do not establish progress.

Menu/profile input remains retained only by its actual continuation. Cancellation
joins that child before releasing its receipt or UI allocation. Partial resource
retirement and completed errors remain owned across shutdown and reuse.

Controller clones retain their real source objects. Sound positions, failed Script
sound requests and WorldAudio collision selection can retain a clone in turn.
Retirement must join those exact borrowers before releasing the clone; it cannot
wait for ordinary gameplay updates that Replay restoration has suspended.
Focus removes only the retiring clone's queue entries and invalidates its refresh
tick. Historical nearby/impact references retain allocations without blocking
destruction. Operation and cleanup errors survive merge/sweep, Avalanche,
category/section release and registry shutdown. Module cancellation joins a
retained course pass before releasing its frame continuation.
Actual file and stream progress belongs to its concrete child and
must reach the menu continuation without treating synchronous refusal as a wait.

Main and independent whole-component source reviews passed, followed by one
optimized Debug production-title compilation/link with audits off. Source stayed
unchanged during compilation. No fixture or game execution followed this batch.
Replay-active Pause and enclosing Replay/event/return contracts remain open.

Code: [choice](../ports/xbox/native/game/native_gameplay_choice.c),
[profile](../ports/xbox/native/game/native_gameplay_profile.c),
[Lodge](../ports/xbox/native/game/native_gameplay_lodge_prompt.c),
[Replay stop](../ports/xbox/native/game/native_replay_owner.c),
[frontend loading](../ports/xbox/native/game/native_loading_frontend.c).
