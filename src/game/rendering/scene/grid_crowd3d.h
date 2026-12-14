#ifndef SSX3_NATIVE_GRID_CROWD3D_H
#define SSX3_NATIVE_GRID_CROWD3D_H
#include "audio/process/sound_cancel_outcome.h"
#include <stdint.h>
#include <stddef.h>
struct ssx3_native_gameplay_state;struct ssx3_grid_object;struct ssx3_renderer;
struct ssx3_patch_model;struct ssx3_patch_binding;struct ssx3_patch_source_world;
struct ssx3_grid_crowd3d;
int ssx3_grid_crowd3d_open(struct ssx3_grid_crowd3d **,struct ssx3_native_gameplay_state *);
int ssx3_grid_crowd3d_change(struct ssx3_grid_crowd3d *,struct ssx3_grid_object *,int32_t);
int ssx3_grid_crowd3d_remove_category(struct ssx3_grid_crowd3d *,uint8_t);
int ssx3_grid_crowd3d_frame(struct ssx3_grid_crowd3d *);
int ssx3_grid_crowd3d_draw(struct ssx3_grid_crowd3d *,struct ssx3_renderer *,struct ssx3_patch_source_world *);
int ssx3_grid_crowd3d_restart(struct ssx3_grid_crowd3d *);
int ssx3_grid_crowd3d_close(struct ssx3_grid_crowd3d **);
/* Renderer admission must compare this typed owner, model and exact pointer
 * array; queued commands snapshot these values and retain the model. */
int ssx3_grid_crowd3d_bindings_match(const struct ssx3_grid_crowd3d *,const struct ssx3_patch_model *,struct ssx3_patch_binding **,size_t);
size_t ssx3_grid_crowd3d_object_loans(const struct ssx3_grid_crowd3d *,const struct ssx3_grid_object *);
struct ssx3_replay_frame;
int ssx3_grid_crowd3d_snapshot_write(struct ssx3_grid_crowd3d *,struct ssx3_replay_frame *);
int ssx3_grid_crowd3d_snapshot_active(const struct ssx3_grid_crowd3d *);
int ssx3_grid_crowd3d_snapshot_prepare(struct ssx3_grid_crowd3d *,struct ssx3_replay_frame *);
int ssx3_grid_crowd3d_snapshot_finish(struct ssx3_grid_crowd3d *);
int ssx3_grid_crowd3d_snapshot_restore(struct ssx3_grid_crowd3d *,struct ssx3_replay_frame *);
int ssx3_grid_crowd3d_snapshot_abort(struct ssx3_grid_crowd3d *);
int ssx3_grid_crowd3d_snapshot_inventory(const struct ssx3_grid_crowd3d *,size_t *,size_t *);
int ssx3_grid_crowd3d_snapshot_abort_continue(struct ssx3_grid_crowd3d *,struct ssx3_sound_cancel_outcome *);
#endif
