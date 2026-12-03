#ifndef SSX3_GRID_IMPULSE_ATTACHMENT_H
#define SSX3_GRID_IMPULSE_ATTACHMENT_H
#include <stdint.h>
struct ssx3_grid_impulse_attachment;
struct ssx3_native_game_process_context;
struct ssx3_render_world;
struct ssx3_grid_object;
struct ssx3_grid_impulse_parameters {int32_t target,mode;float duration,gain,speed,direction[3];uint32_t reserved;};
int ssx3_grid_impulse_attachment_open(struct ssx3_grid_impulse_attachment **,const struct ssx3_native_game_process_context *,const struct ssx3_render_world *,struct ssx3_grid_object *,const struct ssx3_grid_impulse_parameters *);
int ssx3_grid_impulse_attachment_frame(struct ssx3_grid_impulse_attachment *,int *);
void ssx3_grid_impulse_attachment_event(struct ssx3_grid_impulse_attachment *,int32_t);
void ssx3_grid_impulse_attachment_close(struct ssx3_grid_impulse_attachment **);
struct ssx3_grid_dynamic_object_pool;struct ssx3_replay_frame;struct ssx3_grid_world;
int ssx3_grid_impulse_attachment_replay_write(const struct ssx3_grid_impulse_attachment *,struct ssx3_replay_frame *);
int ssx3_grid_impulse_attachment_replay_restore(struct ssx3_grid_impulse_attachment **,const struct ssx3_native_game_process_context *,const struct ssx3_render_world *,struct ssx3_grid_world *,struct ssx3_grid_dynamic_object_pool *,struct ssx3_replay_frame *);
#endif
