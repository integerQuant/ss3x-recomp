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

## Ownership and return

[The context](../ports/xbox/native/game/gameplay/gameplay_replay_ui.c) retains its
viewport child and HUD inhibition until close finishes. Its popup records the
camera-stack depth it pushed; it refuses to pop another owner's matching value.
Timeline/control operations and any real save child retire before those loans.
File playback uses its actual return-to-frontend operation; ordinary playback
uses the original loop request. The save option remains disabled for loaded files.

The UI and [timeline](../ports/xbox/native/game/replay/replay_timeline.c)
both poll controls with direct exit disabled. The separate exit completion
operation consumes a pending exit after the timeline closes. Neither caller
currently requests that transition.

[HUD selection](../ports/xbox/native/game/gameplay/gameplay_hud_ui.c) pairs construction
with retirement of the selected concrete type. State cancellation now dispatches
Replay children to their own close service, rather than treating every HUD child
as a pre-event screen. Physical destruction clears the state's weak context pointer.
[UI lifetime](UI%20lifetime.md) retains allocations after an unconsumed destructor.

## Evidence and limits

Original mapped selection, factory registration, context activation and frame-stack
operations were reviewed with the native file, UI, return and cancellation callers.
The connected source batch is reviewed; the production title compiles and links.
No runtime evidence establishes file playback, saved-file return, nested failure
or reentry for these changes. Full Replay and Mission acceptance remain open.

## Save Replay failure

The owner reports a crash on Save Replay. The saved manual log identifies a
terminal missing-data error during the live Replay context's input phase, before
the save screen activates. The menu first stops its timeline and restores live
state/cameras, then constructs the save context. The existing log cannot identify
which child failed; no particular missing provider is established as the cause.

Failure-only diagnostics now name stop versus open, timeline/saved-restore/camera
stages, stage-zero restore providers and save-manager construction admission.
They preserve actual failures, partial work and cancellation. This is diagnostic
coverage, not a save fix. Source/independent review and production-title compilation passed.
A future authorized observation must identify the actual failing dependency before
changing it. Original media, Replay formats and actual saves remain unchanged.
