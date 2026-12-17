# Replay UI

The native Replay context owns the authored playback screen, timeline/help state,
real controls, camera selection, save child and return action. It consumes the
actual Replay service and the gameplay HUD/viewport owners.

## Entry paths

Saved-file loading already selects the dedicated playback gameplay state and
registers this context. The ordinary HUD selector also has an original branch
for the live saved-playback flag. Native previously rejected that branch despite
having the concrete Replay context; it now registers the same native owner.
This additional variant does not establish a failure in the initial saved-file
route, and it is not attributed to the recorded normal gameplay error.

The real loader owns the selected stream, validates its participants, constructs
the roster and publishes the Replay before releasing the file buffer. No flag,
recording, input, saved file or UI selection is manufactured for this integration.

## Exiting at the finish

The last checkpoint of a 60 Hz Launch Time recording stored the finish
sequence. Skipping to it restored that state directly. Exit Replay then
stopped the title with a busy error because shutdown rejected the finish
state even after its script and camera work had ended.

The [game module](../../../src/game/gameplay/session/production_game_module.c)
now accepts the finish and results states once their owners have released
them. [Component checks](../../../tests/native/gameplay/test_results_return.c)
cover states 5, 7 and 12, including pending cancellation, script and audio
work. Only state 5 has a confirmed in-game exit at a restored checkpoint.

On desktop Linux, manual Replay returned to standings after saving to an
empty slot. After reloading that recording and playing to the end, two LT
presses rewound to the start and two RT presses reached the last checkpoint.
Changing camera, toggling the timeline and choosing Exit Replay returned to
Press Start. Closing the window at the same checkpoint with the menu open
also succeeded. The copied profile and both Replay files stayed unchanged.

## Replay Menu backdrop

The Xbox menu places its shade three units below the top edge. The
[widescreen renderer](../../../src/game/frontend/ui/mesh.c) missed that
rectangle and left both sides bright in live and saved playback. It now
accounts for the offset when fitting the shade to the viewport. A saved
Replay at 1280 × 800 showed full coverage with the menu still centered.

## Ownership and return

[The context](../../../src/game/gameplay/ui/replay_ui.c) retains its
viewport child and HUD inhibition until close finishes. Its popup records the
camera-stack depth it pushed; it refuses to pop another owner's matching value.
Timeline/control operations and any real save child retire before those loans.
File playback uses its actual return-to-frontend operation; ordinary playback
uses the original loop request. The save option remains disabled for loaded files.

The UI and [timeline](../../../src/game/replay/replay_timeline.c)
both poll controls with direct exit disabled. The separate exit completion
operation consumes a pending exit after the timeline closes. Neither caller
currently requests that transition.

[HUD selection](../../../src/game/gameplay/hud/ui.c) pairs construction
with retirement of the selected concrete type. State cancellation now dispatches
Replay children to their own close service, rather than treating every HUD child
as a pre-event screen. Physical destruction clears the state's weak context pointer.
[UI lifetime](../presentation/UI%20lifetime.md) retains allocations after an unconsumed destructor.

## Evidence and limits

Original mapped selection, factory registration, context activation and frame-stack
operations were reviewed with the native file, UI, return and cancellation callers.
The connected source batch is reviewed; the production title compiles and links.
Nested failures, full Replay and Mission acceptance remain open.

## Save Replay failure

The live Replay menu stopped with `ENODATA` on the first confirmation.
The original activates its screen before reading the selected child. The
[native menu](../../../src/game/gameplay/ui/replay_ui.c) skipped activation
and had no selection notification handler. It now activates the screen,
accepts the original passive notifications and excludes Save from navigation
during file playback. The [save screen](../../../src/game/gameplay/ui/replay_save.c)
also looked up device arrows by sprite texture. It now uses the authored
node names. The frontend uses a separate screen with different names.

Exit Replay restored the event but left the timeline over it. The original
requests the overlay's `TransitionOut` action. The port requested `Map`,
which this overlay lacks. After correcting the action, a live Crow's Nest
Replay returned to standings and Next Heat started the second run.

At 90 Hz on Linux, two separate Career qualifiers wrote numbered slots on
an isolated device. The first [saved Replay](../behavior/Save%20and%20playback%20fixes.md#timed-replay-loading)
played from the frontend and exited to Press Start. The second save left
the first file intact. Overwriting, cancellation during transfer and device
failure still need live checks.
