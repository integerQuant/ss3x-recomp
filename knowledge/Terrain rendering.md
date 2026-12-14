# Terrain rendering

World streams terrain patches into live section collections. Scene drawing queues
those actual patches; the renderer generates cached vertex ranges and command banks
consume them. Patch objects, generated ranges and native GPU buffers have distinct
owners. Course streaming must preserve every live consumer through retirement.

## Production path

[Scene collection](../ports/xbox/native/game/rendering/gameplay_lens_collect.c) selects
real visible patches and detail masks. [The cache](../ports/xbox/native/game/rendering/renderer_grid_cache.c)
evaluates their polynomial positions, normal indices and UV/lightmap coordinates.
[Submission](../ports/xbox/native/game/rendering/renderer_grid_scene.c) performs both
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

The owner reports that recent geometry corrections improved ground seams, but
some views still show sparse gray pixels along adjacent ground edges. Keep this
minor terrain-seam defect distinct from the whole-screen tiling report. Neither
window scaling nor a particular geometry/raster mismatch is established as its
cause. Shared edge positions, detail transitions and raster coverage remain the
relevant production paths to inspect using the actual affected patch pair.
The corrected right-edge indices and current sixteen collapsed-edge families
remain in place. The shared vertex helper also snaps window coordinates to a
1/16-pixel grid before Vulkan clip conversion; matching patch-edge coverage and
that snap policy have not been qualified for the reported sparse-pixel defect.
Direct retail comparison now confirms all sixteen native strip families, the
coarse sampling, LOD-mask packing and SSE polynomial order. Authentic candidate
adjacent edges can differ slightly under that same original arithmetic; the
reported surface/view remains unidentified. Shared vertex shaders now declare
position invariance so matching calculations across variants retain consistent
output; this does not weld or alter distinct authored positions. Production-title
compilation and static shader-invariance inspection passed; in-game seam acceptance
remains open. Original raster subpixel rounding remains
unproved, so no unsupported snap or coverage adjustment was made.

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
[The checklist](Work%20checklist.md) tracks these under the geometry responsibility.
