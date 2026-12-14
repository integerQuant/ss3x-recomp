#ifndef SSX3_NATIVE_MESH_STRIP_PRODUCER_H
#define SSX3_NATIVE_MESH_STRIP_PRODUCER_H
#include "rendering/renderer/owner.h"
struct ssx3_mesh_strip_input {
 int16_t texture_selector;
 uint32_t index_count;
 const uint16_t *indices;
 struct ssx3_native_buffer *index_owner;
 const float *transform;
 const float *uv_offset; /* optional two floats; otherwise process zero */
 uint32_t group_id;
 int32_t selection;
 const float (*sample)[3];
 uint32_t sample_count;
};
/* The owning drawable holds the original live group and index storage. */
struct ssx3_mesh_strip_drawable {
 struct ssx3_deferred_node deferred;
 struct ssx3_renderer *renderer;
 unsigned swap_pending;
 int32_t selection;
 uint32_t group_id,index_count;
 int32_t columns,rows;
 const uint16_t *indices;
 struct ssx3_native_buffer *index_owner;
 struct ssx3_native_stream index_storage;
 struct ssx3_native_buffer owned_index;
 unsigned group_owned;
};
/* The resource actor zero-initializes and owns the drawable and retires queued CPU readers before
 * close. Partial construction stays in the same object for cleanup. */
int ssx3_native_mesh_strip_drawable_open(struct ssx3_mesh_strip_drawable *,
                                        struct ssx3_renderer *,int32_t columns,int32_t rows);
int ssx3_native_mesh_strip_drawable_close(struct ssx3_mesh_strip_drawable *);
/* The renderer factory retains a partial native drawable in *out on failure;
 * its actor destroys that exact object after queued readers are retired. */
int ssx3_renderer_create_mesh_strip(struct ssx3_renderer *,int32_t columns,int32_t rows,
                                    struct ssx3_mesh_strip_drawable **out);
int ssx3_renderer_destroy_mesh_strip(struct ssx3_mesh_strip_drawable **);
int ssx3_renderer_defer_mesh_strip(struct ssx3_mesh_strip_drawable **);
int ssx3_renderer_mesh_strip_instances_open(struct ssx3_renderer *);
void ssx3_renderer_mesh_strip_instances_initialize(struct ssx3_renderer *);
void ssx3_renderer_mesh_strip_instances_close(struct ssx3_renderer *);
int ssx3_renderer_mesh_strip_pools_open(struct ssx3_renderer *);
void ssx3_renderer_mesh_strip_pools_close(struct ssx3_renderer *);
void ssx3_renderer_mesh_strip_instances_reset(struct ssx3_renderer *);
void ssx3_native_produce_mesh_strip(struct ssx3_renderer *,struct ssx3_command_banks *,
                                    const struct ssx3_mesh_strip_input *);
void ssx3_native_mesh_strip_draw_sample(struct ssx3_mesh_strip_drawable *,int16_t,
 const float [16],const float *,const float (*)[3],uint32_t);
void ssx3_native_mesh_strip_draw(struct ssx3_mesh_strip_drawable *,int16_t texture_selector,
                                 const float transform[16],const float *uv_offset);
int ssx3_native_mesh_strip_update_positions(struct ssx3_mesh_strip_drawable *,
                                            const float *positions,size_t source_bytes);
int ssx3_native_mesh_strip_update_uv(struct ssx3_mesh_strip_drawable *,
                                    const float *uv,size_t source_bytes);
int ssx3_native_mesh_strip_update_positions_colors(struct ssx3_mesh_strip_drawable *,
 const float *positions,size_t position_bytes,const float *colors,size_t color_bytes);
int ssx3_native_mesh_strip_update_all(struct ssx3_mesh_strip_drawable *,
 const float *positions,size_t position_bytes,const float *colors,size_t color_bytes,
 const float *uv,size_t uv_bytes);
#endif
