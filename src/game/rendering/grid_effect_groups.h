#ifndef SSX3_NATIVE_GRID_EFFECT_GROUPS_H
#define SSX3_NATIVE_GRID_EFFECT_GROUPS_H
#include "audio/process/sound_cancel_outcome.h"
#include <stdint.h>
#include <stddef.h>
struct ssx3_native_game_process_context;
struct ssx3_grid_dynamic_object_pool;
struct ssx3_grid_world;struct ssx3_render_world;struct ssx3_renderer;struct ssx3_grid_effect_group;
/* 1D4C30: the actual GameModule owner holds four independent Source slots. */
struct ssx3_grid_effect_groups {
 struct ssx3_grid_effect_group *slots[4];
 struct ssx3_grid_world *world;struct ssx3_render_world *render;
 struct ssx3_grid_dynamic_object_pool **objects;
 int failure;unsigned constructed,snapshot_stage;
};
/* Exactly the 0xD8 descriptor bytes copied by 1D5220, in Source word order. */
struct ssx3_grid_effect_descriptor {uint32_t words[54];};
int ssx3_grid_effect_groups_construct(struct ssx3_grid_effect_groups *,struct ssx3_grid_world *,struct ssx3_render_world *,struct ssx3_grid_dynamic_object_pool **);
int ssx3_grid_effect_groups_open_slot(struct ssx3_grid_effect_groups *,unsigned,const struct ssx3_grid_effect_descriptor *,int32_t capacity);
int ssx3_grid_effect_groups_add(struct ssx3_grid_effect_groups *,unsigned,uint32_t handle);
int ssx3_grid_effect_groups_remove(struct ssx3_grid_effect_groups *,unsigned,uint32_t handle);
int ssx3_grid_effect_groups_remove_category(struct ssx3_grid_effect_groups *,uint8_t category);
int ssx3_grid_effect_groups_frame(struct ssx3_grid_effect_groups *,const struct ssx3_native_game_process_context *);
int ssx3_grid_effect_groups_draw(struct ssx3_grid_effect_groups *,struct ssx3_renderer *);
int ssx3_grid_effect_groups_restart(struct ssx3_grid_effect_groups *);
int ssx3_grid_effect_groups_close(struct ssx3_grid_effect_groups *);
struct ssx3_replay_frame;
int ssx3_grid_effect_groups_snapshot_write(struct ssx3_grid_effect_groups *,struct ssx3_replay_frame *);
int ssx3_grid_effect_groups_snapshot_active(const struct ssx3_grid_effect_groups *);
int ssx3_grid_effect_groups_snapshot_prepare(struct ssx3_grid_effect_groups *,struct ssx3_replay_frame *);
int ssx3_grid_effect_groups_snapshot_finish(struct ssx3_grid_effect_groups *);
int ssx3_grid_effect_groups_snapshot_restore(struct ssx3_grid_effect_groups *,struct ssx3_replay_frame *);
int ssx3_grid_effect_groups_snapshot_abort(struct ssx3_grid_effect_groups *);
int ssx3_grid_effect_groups_snapshot_inventory(const struct ssx3_grid_effect_groups *,size_t *,size_t *);
int ssx3_grid_effect_groups_snapshot_abort_continue(struct ssx3_grid_effect_groups *,struct ssx3_sound_cancel_outcome *);
int ssx3_grid_effect_groups_sample(struct ssx3_grid_effect_groups *,struct ssx3_renderer *);
#endif
