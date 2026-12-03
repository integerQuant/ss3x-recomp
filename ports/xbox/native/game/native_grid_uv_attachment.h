#ifndef SSX3_NATIVE_GRID_UV_ATTACHMENT_H
#define SSX3_NATIVE_GRID_UV_ATTACHMENT_H
#include <stdint.h>
struct ssx3_native_game_process_context;struct ssx3_render_world;struct ssx3_grid_uv_attachment;
struct ssx3_grid_uv_parameters {int32_t target,mode;float initial[2],velocity[2],on_time,off_time,angular_rate,axis[3];uint32_t reserved;};
int ssx3_grid_uv_attachment_open(struct ssx3_grid_uv_attachment **,const struct ssx3_native_game_process_context *,const struct ssx3_render_world *,const struct ssx3_grid_uv_parameters *);
int ssx3_grid_uv_attachment_frame(struct ssx3_grid_uv_attachment *);
void ssx3_grid_uv_attachment_event(struct ssx3_grid_uv_attachment *,int32_t,float);
int ssx3_grid_uv_attachment_matrix(struct ssx3_grid_uv_attachment *,float [16]);
void ssx3_grid_uv_attachment_close(struct ssx3_grid_uv_attachment **);
struct ssx3_replay_frame;
int ssx3_grid_uv_attachment_replay_write(const struct ssx3_grid_uv_attachment *,struct ssx3_replay_frame *);
int ssx3_grid_uv_attachment_replay_restore(struct ssx3_grid_uv_attachment **,const struct ssx3_native_game_process_context *,const struct ssx3_render_world *,struct ssx3_replay_frame *);
#endif
