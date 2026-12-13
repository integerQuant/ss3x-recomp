# Replay actor coverage

The original restore factory defines required bucket-1 families. Bucket 8 has its
own object-ID format. All listed paired native codecs and Original conversion are
integrated on the work branch, unverified; this map does not establish acceptance.

| Actor family | Native implementation |
| --- | --- |
| 0, 13, 17 — attachment actors | Actual base, controllers, children and class-0 timer/terminal state |
| 1, 2, 3 — BASIC variants | Motion, secondary-part state and every supported attachment/controller variant |
| 4 — attachment base | Actual motion fields, part poses and count-sized transform backing |
| 5 — deforming actor | Count-sized motion/geometry, collision partitions and explicit renderer index bounds |
| 7, 8 — counter/boost | Full-width fields, real Script/object ownership and event consumers |
| 9 — fence | Exact stream, geometry, World/pool identity and partial construction cleanup |
| 10 — surface | Real manager membership, geometry and retirement |
| 11 — debris | Actual captured fields, World/pool resolution and ownership |
| 14, 15 — motion actors | Motion, attachments, spatial rebuild and draw suppression |
| 16, 19 — disabled/terminal | Captured base identity, real binding and retirement |
| 18 — hidden paths | Persistent process singleton, exact slots and partial restoration |
| 20, 21 — Float/Spring Rails | Actual node/control data, geometry, Script producers and dynamic references |
| 22 — fade | Actual timing, terminal action and matrices under the authorized capture correction |

The original bucket-1 factory declines classes 6 and 12. Class 6 uses bucket 8.
Original class 22 has a separate restore path described below.
Fence reference tracing establishes stream restoration and existing-Fence propagation,
with no additional impact producer established. No artificial producer was added.

## Original fade records

Xbox saves class 22 as a 16-byte base record. The original factory reads
the object and its flags, then immediately destroys the temporary actor.
The [importer](../ports/xbox/native/game/native_replay_original_actors.c)
previously rejected the record. It now preserves the class, ID, object
and flags. The [restore plan](../ports/xbox/native/game/native_grid_actor_restore_plan.c)
keeps the original order and clone dependencies. The [fade reader](../ports/xbox/native/game/native_grid_disabled_actor.c)
resolves the object, applies the saved flag mask and releases the binding
through normal actor destruction. No fade actor survives this operation.

A [frame tag](../ports/xbox/native/game/native_replay_file.c) distinguishes
these records when a converted frame is saved again. Older builds may reject
that tag. Standard native and timed captures retain their full fade records.
The [component check](../ports/xbox/native/tests/test_basic_motion_receipt.c)
covered conversion, the next record boundary, rejection of a short native
record, a retired object, flag restoration, loan release and frame reuse.
A genuine Xbox file and a complete re-save and reload still need review.

## Restoration and ownership

A typed plan validates real record spans, Source IDs, clone producers and object
references before actor construction. It retains the actual root frame, programs
and collision dictionaries. Clone controllers are produced in dependency order;
remaining actor initialization follows captured order, preserving particle randomness.
The actual Source-ID merge completes before the input cursor advances.

Surface, Crowd, effects and Focus release their actual loans before old producers
retire. Incoming object adoption follows clone creation. Whole owned-actor retirement
tries actual consumers before waiting on producers. Cancellation retains real partial
owners and frame views until resources are consumed, including completed children
from a later failed restore. Native typed constructors and real callers share backing.

Texture/impulse, Roller collision definitions and Float Rail nodes retain actual
resources. Live collision callbacks remain protected; completed publications retain
historical allocations through their original clear. Nearby caches distinguish
live functional queries from historical allocations and reacquire or refresh
before reuse. Mutation-safe iteration protects actual current and future nodes
through callbacks. These contracts are integrated, source-reviewed and unverified.

## Qualification

Two real course lifetimes restored 92 captured actors and passed truncated-frame
abort/recovery, repeated final RNG, saved return/reuse and body/module retirement.
This qualifies that observed native path; whole-family and full-service acceptance
remain open. The overall run later failed a reconciled outer cache assertion.
The historical class-zero recovery timeout has no newly verified cause.
See [Replay](Replay.md), [contract](Replay%20contract.md) and
[work checklist](Work%20checklist.md) for service-level status.
