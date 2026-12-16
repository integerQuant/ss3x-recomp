# Terrain rendering

World streams terrain patches into live section collections. Scene drawing queues
those actual patches; the renderer generates cached vertex ranges and command banks
consume them. Patch objects, generated ranges and native GPU buffers have distinct
owners. Course streaming must preserve every live consumer through retirement.

## Production path

[Scene collection](../../../src/game/rendering/frames/gameplay_lens_collect.c) selects
real visible patches and detail masks. [The cache](../../../src/game/rendering/renderer/grid_cache.c)
evaluates their polynomial positions, normal indices and UV/lightmap coordinates.
[Submission](../../../src/game/rendering/renderer/grid_scene.c) performs both
original command-producer passes in reverse queue order. Generated commands retain
their actual cache range; Vulkan submission owns its copied buffers and fences.

## Ownership corrections

Native submission previously kept consumed patch loans until a later slot reuse.
Streaming retirement checked generated commands but omitted pending patch entries.
It could remove a live collection slot still required by terrain submission.

Each successful entry now releases its queue loan after both producer passes.
A failed submission preserves only unconsumed entries for explicit cancellation;
the renderer retains its real failure and does not replay a partial prefix.
Failed enqueue rolls back its unpublished loan and pending flag. Reset and close
release all pending entries, clear queue flags and preserve real command readers.

Streaming now waits for pending terrain submission before dismantling a group.
Before releasing a last resource owner, it also checks actual terrain ranges,
models, textures and category readers, including repeated uses in the same group.
The scheduler distinguishes this retained wait from failure, allowing rendering
and independent groups to continue. A request arriving during partial retirement
retains its priority/tick and reloads only after cleanup; it cannot revive a
partly destroyed resource group. Genuine failures remain failures.

Category invalidation refuses pending entries and generated range readers.
World detach releases the retained global normal-table owner after renderer reset.
Ordinary category changes preserve the original global-table selection behavior.

## Evidence and remaining work

Snow Jam showed isolated blue-gray dots in a line across otherwise
continuous snow at the first orange ramp. This is separate from whole-screen
tiling. In the lossless capture the dark pixels differed in color and
followed a patch edge. Changing the presentation scale alone cannot account
for these pixels in the 1280×800 source window.

The sixteen strip families, collapsed edges, coarse sampling, mask packing
and single-precision polynomial order match the original. Even with shared
endpoints, candidate boundaries in the course data differed by up to about
0.089 world units at interior samples. Position invariance alone cannot make
different vertex inputs agree. The [terrain cache](../../../src/game/rendering/renderer/grid_cache.c)
now compares all eight positions of each incoming edge in both directions.
The 0.125 world-unit limit per coordinate covers the observed rounding
differences while rejecting larger differences in curvature. This tolerance
is a port choice. Only the new slot's rendered XYZ values change. An existing
reader keeps its original bytes. Collision, UVs, normals, detail selection
and window snapping are unchanged. Invalidated slots cannot supply edges.

The grid component check covered a reversed edge, a different curve with
matching endpoints, a borrowed neighbor, UVs and a cache reset. In a Linux
Snow Jam capture at 60 Hz the original dotted line was visible shortly
after takeoff. Four subsequent runs, including restarts at 60 and 90 Hz,
showed no similar row of dark pixels in that view. The camera, competitors
and sample counts varied. A later 90 Hz capture at 1024×768 shows a thin
dotted line in the snow below the trees on the left at 7% progress.
Its source has not been isolated. Remaining work
includes other terrain, unwelded boundaries, different detail levels and
the cost of scanning occupied slots on cache misses on Deck.

Original polynomial evaluation and vertex/index layouts were reviewed against the
native implementation. Read-only analysis of thousands of authentic terrain patches
supports the current coefficient layout; it does not establish rendering fidelity.
The observed corrupt gameplay geometry has not been attributed to these lifetimes.
Original camera snapshots, matrix order, static patch declarations/material branch
and strip layout were also reviewed. No concrete mismatch explains the corruption.
Independent renderer reconstructions disagree on normalized negative endpoints;
that small discrepancy is not a proved cause. Preserve current values until the
actual instance transforms, scales, streams and shader behavior establish a repair.

The connected source batch is reviewed; the production title compiles and links.
Runtime qualification remains open: visible geometry, streaming expiration and
re-request, partial failure/cancellation, course unload and renderer reuse.
[The checklist](../Work%20checklist.md) tracks these under the geometry responsibility.
