# Input and pause fixes

[Known behavior](../Known%20behavior.md)

## On-screen keyboard

The Xbox keyboard changes the selected key's background through the UI
node's color setter. Copying the color into the base object left the drawn
vertices unchanged, so moving from Done to Caps looked like a missed input.
The [keyboard](../../../src/game/services/saves/autoload_popup.c) now uses
the [node setter](../../../src/game/frontend/ui/object.c) to update the
[mesh colors](../../../src/game/frontend/ui/mesh.c) on opening, movement
and edits.

On Linux at 1280 × 800, the dark key background moved from Done to Caps
and followed the letters after changing case. Canceling Rider Details
preserved the old name. Typing GRIFF on the save keyboard cleared the
default name, kept one key highlighted and saved to an empty slot.

## Held punches

The Xbox maps assigned punches to LT and RT on Default and X and Y on Pro.
The [action compiler](../../../src/game/scripts/actions/codegen.c) now binds
left punch to LB and right punch to RB on [both presets](../input/Controller%20mappings.md).
The [riding input handler](../../../src/game/physics/ground/ground_frame.c)
checks for an eligible handplant before using a shared bumper for a punch.

Leaving or regaining the snow used to fade the punch layer and resume
the arm animation. The [transition handler](../../../src/game/player/state/transition.c)
now keeps the local rider's punch through direct transitions between riding
and airborne punch control. Releasing the bumper still ends the hold.
Trick jumps, resets, wipeouts and computer riders retain their own transitions.

On Linux at 90 FPS, Zoe rode off the Crow's Nest ramp on Default with
each bumper held. Both punches kept full charge through landing and
released normally at 60 and 90 Hz physics. CPU checks covered both maps,
including the handplant input. An actual lip handplant remains unverified.

## Quitting during a course crossing

Riding across a course boundary can open the five-action pause menu.
Confirming Quit and declining the save stopped the game during cleanup.
The [game module](../../../src/game/gameplay/session/production_game_module.c)
accepted the Script reference acquired by map travel. Direct riding
acquires its reference later, when the new course phase starts.

Shutdown now recognizes a [direct crossing](../../../src/game/gameplay/course/course_phase.c)
from riding with a pending course phase or the selected phase's matching
Script reference. It cancels course requests, drains the renderer and
closes the Script channels before releasing the reference. On Linux at
60 Hz, the same Happiness route and Quit choices returned to Press Start.
Closing the window there completed normally.

## Controller request wakeups

The input timer holds the Replay lock while the main thread reads the
controllers. The [SDL bridge](../../../src/game/input/sdl_input_bridge.c)
posted an event for a queued request, but the title thread could be asleep
on the graphics condition. Its 1 ms timeout could delay the sample and
the next regular draw.

After a successful post the bridge now signals the
[graphics work queue](../../../src/game/startup/graphics.c) under its mutex.
The work sequence covers a request arriving between the pump and sleep.
Pending input still gets serviced when a direct image upload skips the
usual window pump. The main thread retains device ownership and the timer
publishes the actual result before acknowledging the step.

The [queue check](../../../tests/native/input/test_input_delivery.c) covers
cross-thread port lookup, a busy close and reuse without a game window.
In the [Snow Jam quarter](Host%20and%20installation%20fixes.md#windows-4k-pacing)
all 763 input waits ended on acknowledgment within 0.120 ms. Across 5,149
capture requests the 95th percentile from queue to return was 0.520 ms.
Eight took over 1 ms. The slowest two waited on a busy main thread.

## Player input

The Original AI landing reader uses an unwritten marker flag when its actual
path query finds no jump marker. The port previously returned `ENOTSUP` for that
case. Under the owner's documented bug-fix authorization, an absent marker now
clears only the marker-dependent special flag and takes the existing no-marker
landing branch. It does not create a marker, jump action, speed or endpoint.
The shared query returns explicit presence; all cruise, jump, avoid/chase and
landing callers consume flags only from a completed hit. Authored hits retain
their original packed fields, speed, positions and random-number order.
This is a deliberate correction of undefined Original behavior, not reconstruction
of a known stack byte. Source-reviewed and production title compiled; runtime qualification pending.

The Original Player input dispatcher reads the actual virtual packet before
selecting a consumer and returns without a consumer for submodes beyond its table.
The port's earlier admission guard rejected those values before the read, including
the constructor's initial submode. Native dispatch now preserves the read and
decline order. Read failures remain errors; reporting distinguishes them from
consumer failures and names the actual Player selection and physics submode.
The latest captured NPC stop remains unattributed between its possible child paths.

The Xbox computer reader clears the packet and updates its target before
dispatch. The 90 Hz [computer input reader](../../../src/game/player/physics/computer_input.c)
could reject the empty packet in the initial submode or when a held decision
crossed into an undispatched submode. It now preserves the empty packet
through encoding and playback comparison. Unknown packet bits still fail.
The isolated AI check passed for empty packets and invalid bits.
The older Snow Jam input failure predates this code.

Shutdown previously folded GameModule and worker-manager operation errors into a
single result, which title retirement could report as cleanup failure. Native
retirement now preserves independent operation and cleanup outcomes before freeing
their owners and through pending retries. Actual callback/timer failures remain
operation errors; actor-service and timer/worker destruction failures remain separate.
Actor-close refusal for live borrowers stays pending without becoming a permanent
cleanup error. Actual pthread destruction failure retains the manager and its
per-resource progress, allowing retry without destroying a consumed object twice.
Input-owner close also retains failed mutex destruction; completed MAIN lifecycle
work stays consumed across Source wait failure. Outer/title retain its real error.
Legacy aggregate callers remain supported. Source-reviewed and compiled; runtime qualification
of failure/cancel/reuse variants remains open.

## Pause and return

Unused Pause rows previously changed visibility without disabling selection. The
Original applies both operations; native configuration now follows that contract.
The additional authored Pause variant and unread-mail pulse use their real command
table and live profile result flags. The observed hat input does not establish
which defect affected that run.

The Original profile constructor cumulatively shifts an already numeric controller
slot, mapping the four slots to only two outputs. The authorized correction uses
the actual slot to select the rider. Save-before-quit retains its real initiating
slot across deferred callbacks, where the UI's temporary controller field is absent.

Replay stop and begin previously lacked distinct caller identity and exact wait
receipts. UI actions could fail on an actual child wait or cancel another retained
timeline. [Pause and return](../gameplay/Pause%20and%20return.md) owns the new caller-bound
continuations, checked cancellation, HUD ready receipt and dependency work.
Source reviewed and production-title compiled; no runtime closure is claimed.

Native cloned objects copy their source actor pointer and acquire real reader
loans. Sound positions and WorldAudio collision selection could keep those loans
while controller destruction waited for them, with ordinary updates suspended.
Retirement now joins the exact Sound records and failed Script requests, removes
only the retiring object's audio selection/cache references and clears its copied
actor pointer before releasing the retained allocation. Unrelated live selections
keep their order and state. This corrects a native lifetime cycle; it does not
fabricate a completed sound or discard a live reader.
Focus also releases only the retiring clone's queued references before destruction,
instead of waiting for the later category-wide removal stage.

Actor retirement previously returned only one error through several callers.
Operation and cleanup errors now remain separate through actor sweeps, Avalanche,
effect buckets, category/section release and registry shutdown. Completed children
advance their caller even when carrying errors; cancellation retains unfinished
children. Menu callback failure is terminal even if its input receipt remains
held for cancellation. Camera restart cancellation also restores the prior view
flag if the operation failed after changing it. Source reviewed and production
title compiled; runtime qualification remains open.

Pause/restart continuations previously inferred resumable work from stage numbers,
shared music tuples or an `EBUSY` result. These could adopt another caller's work,
hide a synchronous refusal or lose a cleanup failure. The connected native owners
now return actual child receipts and retain their initiating caller through cancel,
shutdown and reuse. A completed restart body retains its later Sound finish until
consumed or explicitly acknowledged. Movie preparation completes its real file
callback join before returning; an active phase alone cannot claim an async wait.
[Pause and return](../gameplay/Pause%20and%20return.md) owns the implementation and qualification
boundary. Main and independent source reviews and combined production-title compilation
passed. Runtime limits remain in the linked system note.

Original Pause restart accepts the active game and requests State1 with argument2;
State4 update and exit are no-ops. Native previously refused State4 and could retry
mode startup after partial mutation, repeating state writes or RNG consumption.
Caller-owned startup now retains that failure until checked abort. WScript and
roster reconstruction also retain exact callers, separate child waits from refusal
and preserve operation/cleanup errors through cancellation. Reached gameplay/UI
service borrows now rendezvous with Source. [Pause and return](../gameplay/Pause%20and%20return.md)
owns the implementation and current verification boundary.

## Replay event weights

Ordinary Replay associates score changes with the last recording frame.
A timed checkpoint publishes after the Player update, so using the last
published frame during that update would change the preceding checkpoint.
[Replay](../replay/Recording%20and%20storage.md#recording-events) now keeps the pending frame through the
row and transfers its loans on publication. During development an optimized
copy of all four offsets faulted on an aligned load. The backup now walks
the recorded frames and copies the two mutable weights separately. The
isolated two-step cancellation check passed after the change. Populated
score comparisons remain open.
