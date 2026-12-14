#ifndef SSX3_NATIVE_MESH_PRODUCER_H
#define SSX3_NATIVE_MESH_PRODUCER_H
#include "rendering/fonts/glyph_producer.h"
#include "scene/mesh/owner.h"
/* Mesh loader and renderer actor admit live texture-table slots, part ranges,
 * palette backing and stream lifetimes before this operation. */
struct ssx3_mesh_draw_input {
 /* The converted caller has already acquired a strong scene operation loan. */
 struct ssx3_menu_scene_lifetime *scene_owner;
 struct ssx3_native_mesh *mesh;
 const float *morph_weights;size_t morph_weight_count;
 uint32_t material_selector;
 uint8_t special_raster;
 int32_t raster_mode;
 unsigned sampled;
};
int ssx3_renderer_mesh_draw_pools_open(struct ssx3_renderer *);
int ssx3_renderer_mesh_draw_pools_close(struct ssx3_renderer *);
void ssx3_renderer_mesh_draw_pool_reset(struct ssx3_renderer *,unsigned);
void ssx3_native_produce_mesh(struct ssx3_renderer *,struct ssx3_command_banks *,
 const struct ssx3_mesh_draw_input *);
#endif
