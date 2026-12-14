#ifndef SSX3_NATIVE_GRID_TEXTURE_ATTACHMENT_H
#define SSX3_NATIVE_GRID_TEXTURE_ATTACHMENT_H
#include <stdint.h>
#include <stddef.h>
struct ssx3_patch_model;struct ssx3_grid_object;struct ssx3_render_world;struct ssx3_native_game_process_context;struct ssx3_patch_binding;
struct ssx3_grid_texture_attachment;
struct ssx3_grid_texture_parameters {int32_t target,mode,random_start,reverse;float rate;uint32_t reserved;};
int ssx3_grid_texture_attachment_open(struct ssx3_grid_texture_attachment **,struct ssx3_grid_object *,const struct ssx3_native_game_process_context *,struct ssx3_render_world *,const struct ssx3_grid_texture_parameters *);
int ssx3_grid_texture_attachment_frame(struct ssx3_grid_texture_attachment *);
int ssx3_grid_texture_attachment_event(struct ssx3_grid_texture_attachment *,int32_t,float);
struct ssx3_patch_binding **ssx3_grid_texture_attachment_bindings(struct ssx3_grid_texture_attachment *,size_t *);
int ssx3_grid_texture_attachment_matches(const struct ssx3_grid_texture_attachment *,const struct ssx3_patch_model *,struct ssx3_patch_binding **,size_t);
void ssx3_grid_texture_attachment_close(struct ssx3_grid_texture_attachment **);
struct ssx3_grid_dynamic_object_pool;struct ssx3_replay_frame;struct ssx3_grid_world;
int ssx3_grid_texture_attachment_replay_write(const struct ssx3_grid_texture_attachment *,struct ssx3_replay_frame *);
int ssx3_grid_texture_attachment_replay_restore(struct ssx3_grid_texture_attachment **,const struct ssx3_native_game_process_context *,struct ssx3_render_world *,struct ssx3_grid_world *,struct ssx3_grid_dynamic_object_pool *,struct ssx3_replay_frame *);
#endif
