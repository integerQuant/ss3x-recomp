#ifndef SSX3_NATIVE_MESH_PALETTE_PAGE_H
#define SSX3_NATIVE_MESH_PALETTE_PAGE_H
#include "native_mesh_influence.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_renderer;
/* 1BB6F0. Source matrices and descriptor views belong to the actor's live
 * scene operation loan. The renderer owns its 64 actual native palette pages.
 * Both original mathematical branches are represented; the caller obtains the
 * live algorithm flags from their real process owner. */
int ssx3_renderer_mesh_palette_build(struct ssx3_renderer *,
 const float (*source)[16],size_t source_count,
 const struct ssx3_mesh_influence_view *,size_t descriptor_count,
 int packed_algorithm,int non_temporal_variant);
#endif
