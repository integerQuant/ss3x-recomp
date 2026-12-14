# UI lifetime

The UI engine owns registered contexts. Each context has a concrete allocation
owner and destructor; its screens, files, Sound work, popups and gameplay loans
remain real children until their own cancellation completes.

## Allocation retirement

[Context retirement](../ports/xbox/native/game/frontend/ui_engine.c) previously
unlinked a context before calling its destructor. If that destructor declined,
the allocation could fall outside the engine's lists without an owner able to
retry it. A native resource wait or failure could then strand teardown.

The engine now retains such allocations in a separate retirement queue. They do
not return to input, lookup or drawing. Every retry calls the real destructor;
only actual consumption removes the allocation. A retry batch visits the pending
owners without repeatedly spinning on one blocked child. Callbacks can retire
other contexts without invalidating a captured traversal pointer.

Retirement marks the executing destructor and pins the engine through that call.
Reentrant destruction and registration of a retiring allocation are refused.
Direct concrete close removes any retirement entry before its owner disposes the
allocation. Both frontend and transition constructors initialize native continuation
metadata, including activation-pending state. The independent transition constructor
previously left those fields indeterminate in its allocated owner. Title construction
zeros its full owner; other concrete contexts use the frontend constructor. No game
event or original timer is invented.

## Teardown and reuse

Frontend, loading and gameplay teardown drain retained allocations after their
ordinary child/context cleanup. The engine cannot release its final animation
owner while live contexts, pending input, retained allocations or destructor calls
remain. Existing Source teardown order and real error handling remain in force.
A failed destructor remains a failure; retention does not declare it successful.

[Registration](../ports/xbox/native/game/frontend/ui_context_registration.c) admits
only live contexts. Reuse follows actual destruction and normal reconstruction.
Concrete owners still cancel their own I/O and Script/Sound work; a different UI
context cannot consume those operations on their behalf.

## Related gameplay integration

[Replay UI](Replay%20UI.md) now backs the original saved-playback HUD variant.
State entry retires the actual selected context type, and Replay destruction clears
its weak HUD pointer. Its popup owns the exact camera-stack depth it pushed.

The connected production source is reviewed; the title compiles and links.
Runtime failure, cancellation, nested UI, host close and reentry qualification
remain open. Existing accepted frontend behavior is not new evidence for this
batch. See [the checklist](Work%20checklist.md) for the larger return/shutdown scope.

## Autoload draw integration

The concrete original Autoload context inherits the same screen-first draw and
conditional controller-disconnect overlay used by other save contexts. Its native
callback retained an obsolete unconditional graphics failure when gameplay was
present. It now delegates to the existing [common save-context draw](../ports/xbox/native/game/services/autoload_context.c),
which uses the real context engine, font/locale, process and disconnect mask.
Foreign-game guards remain; no gameplay Autoload constructor or new input/save
behavior is introduced. Source review and production-title compilation passed.
Runtime behavior remains unqualified.
