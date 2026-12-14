#ifndef SSX3_NATIVE_MESH_SECONDARY_POOL_H
#define SSX3_NATIVE_MESH_SECONDARY_POOL_H
#include "rendering/renderer/renderer.h"
#include "scene/mesh/part_palette.h"
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_native_mesh;
struct ssx3_mesh_morph_snapshot;
struct ssx3_menu_scene_lifetime;
struct ssx3_command_banks;
/* 1CD0C0 reads the live mesh and selected renderer palette, and uploads the
 * captured four-component draw vector before traversing all mesh parts. */
struct ssx3_mesh_secondary_command {
 struct ssx3_command base;
 struct ssx3_menu_scene_lifetime *scene_owner;
 struct ssx3_native_mesh *mesh;
 struct ssx3_mesh_morph_snapshot *morph_snapshot;
 uint32_t palette_selector;
 struct ssx3_mesh_part_palette *part_palettes;size_t part_palette_count;
 float draw_vector[4];
};
extern const struct ssx3_command_ops ssx3_mesh_secondary_command_ops;
int ssx3_renderer_mesh_secondary_pools_open(struct ssx3_renderer *);
int ssx3_renderer_mesh_secondary_pools_close(struct ssx3_renderer *);
/* The recovered 20BFE0 caller receives both candidate vectors from the live
 * 022D20 stack frame. The native caller retains that synchronous frame across
 * this operation; the caller also holds a strong scene operation loan.
 * Additional callers require their own real backing owner. */
void ssx3_native_produce_mesh_secondary(struct ssx3_renderer *,struct ssx3_command_banks *,
 struct ssx3_menu_scene_lifetime *,struct ssx3_native_mesh *,const float *,size_t,const float draw_vector[4]);
void ssx3_native_produce_mesh_secondary_sample(struct ssx3_renderer *,struct ssx3_command_banks *,
 struct ssx3_menu_scene_lifetime *,struct ssx3_native_mesh *,const float *,size_t,const float [4]);
#endif
