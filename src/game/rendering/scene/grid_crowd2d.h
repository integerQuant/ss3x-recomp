#ifndef SSX3_NATIVE_GRID_CROWD2D_H
#define SSX3_NATIVE_GRID_CROWD2D_H
#include "audio/process/sound_cancel_outcome.h"
#include "rendering/scene/crowd2d_animation.h"
#include <stdint.h>
struct ssx3_grid_object;struct ssx3_game_random;struct ssx3_renderer;struct ssx3_command_banks;
struct ssx3_native_sound_process;struct ssx3_native_game_process_context;
struct ssx3_grid_crowd2d_entry {uint32_t handle;struct ssx3_grid_object *object;float base[4],axis1[4],axis2[4];int32_t remaining;};
struct ssx3_grid_crowd2d_particle {float position[4];int32_t life;};
struct ssx3_grid_crowd2d {
 struct ssx3_crowd2d_animation animation;
 struct ssx3_game_random *random;struct ssx3_renderer *renderer;
 struct ssx3_native_sound_process *sound;struct ssx3_native_game_process_context *process;
 struct ssx3_grid_crowd2d_entry entries[128];
 struct ssx3_grid_crowd2d_particle particles[40];
 int32_t action;unsigned cursor,initialized,material_owned,snapshot_active;
};
int ssx3_grid_crowd2d_open(struct ssx3_grid_crowd2d *,struct ssx3_renderer *,struct ssx3_native_file_channel *,int,struct ssx3_native_game_process_context *,struct ssx3_native_sound_process *,struct ssx3_game_random *);
int ssx3_grid_crowd2d_material(struct ssx3_grid_crowd2d *,struct ssx3_grid_object *,int32_t,int32_t);
int ssx3_grid_crowd2d_add(struct ssx3_grid_crowd2d *,struct ssx3_grid_object *);
int ssx3_grid_crowd2d_remove(struct ssx3_grid_crowd2d *,uint32_t);
int ssx3_grid_crowd2d_remove_category(struct ssx3_grid_crowd2d *,uint8_t);
int ssx3_grid_crowd2d_frame(struct ssx3_grid_crowd2d *);
/* Explicit source-clock input for component qualification. */
int ssx3_grid_crowd2d_frame_at(struct ssx3_grid_crowd2d *,int32_t);
int ssx3_grid_crowd2d_draw(struct ssx3_grid_crowd2d *,struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_grid_crowd2d_restart(struct ssx3_grid_crowd2d *);
int ssx3_grid_crowd2d_close(struct ssx3_grid_crowd2d *,int);
struct ssx3_replay_frame;struct ssx3_grid_world;struct ssx3_grid_dynamic_object_pool;
struct ssx3_grid_crowd2d_restore {
 struct ssx3_grid_crowd2d *crowd;
 struct ssx3_grid_world *world;
 struct ssx3_grid_dynamic_object_pool **objects;
 struct ssx3_replay_frame *frame;
 unsigned stage,index;
 int error;
 uint32_t handles[128];
};
int ssx3_grid_crowd2d_snapshot_write(struct ssx3_grid_crowd2d *,struct ssx3_replay_frame *);
int ssx3_grid_crowd2d_snapshot_clear(struct ssx3_grid_crowd2d *);
int ssx3_grid_crowd2d_snapshot_prepare(struct ssx3_grid_crowd2d_restore *,struct ssx3_grid_crowd2d *,struct ssx3_grid_world *,struct ssx3_grid_dynamic_object_pool **,struct ssx3_replay_frame *);
int ssx3_grid_crowd2d_snapshot_finish(struct ssx3_grid_crowd2d_restore *,int *);
int ssx3_grid_crowd2d_snapshot_restore(struct ssx3_grid_crowd2d_restore *,struct ssx3_grid_crowd2d *,struct ssx3_grid_world *,struct ssx3_replay_frame *,int *);
int ssx3_grid_crowd2d_snapshot_abort(struct ssx3_grid_crowd2d_restore *);
int ssx3_grid_crowd2d_snapshot_abort_continue(struct ssx3_grid_crowd2d_restore *,struct ssx3_sound_cancel_outcome *);
#endif
