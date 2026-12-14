#ifndef SSX3_NATIVE_MESH_MATERIAL_LOAD_H
#define SSX3_NATIVE_MESH_MATERIAL_LOAD_H
#include "scene/mesh/owner.h"
#include "rendering/textures/texture_registry.h"
/* Five four-byte asset-name fields are admitted by the mesh asset owner.  The
 * fifth field selects a live environment texture; it is not a registry load. */
int ssx3_mesh_resolve_part_material(struct ssx3_renderer *,
 struct ssx3_texture_registry *,struct ssx3_mesh_part *,
 const char names[5][4],const int32_t environment_selectors[10],
 struct ssx3_texture_load_outcome *,int32_t *partial_texture);
#endif
