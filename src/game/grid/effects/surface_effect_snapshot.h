#ifndef SSX3_NATIVE_GRID_SURFACE_EFFECT_SNAPSHOT_H
#define SSX3_NATIVE_GRID_SURFACE_EFFECT_SNAPSHOT_H
#include "audio/process/sound_cancel_outcome.h"
#include <stddef.h>
struct ssx3_surface_effect_manager;
struct ssx3_replay_frame;
struct ssx3_surface_effect_snapshot_restore;
int ssx3_surface_effect_snapshot_write(struct ssx3_surface_effect_manager *,struct ssx3_replay_frame *);
int ssx3_surface_effect_snapshot_retire_members(struct ssx3_surface_effect_manager *,unsigned *,int *);
int ssx3_surface_effect_snapshot_prepare(struct ssx3_surface_effect_snapshot_restore **,struct ssx3_surface_effect_manager *,struct ssx3_replay_frame *,int *);
int ssx3_surface_effect_snapshot_finish(struct ssx3_surface_effect_snapshot_restore **,int *);
int ssx3_surface_effect_snapshot_restore(struct ssx3_surface_effect_snapshot_restore **,struct ssx3_surface_effect_manager *,struct ssx3_replay_frame *,int *);
int ssx3_surface_effect_snapshot_error(const struct ssx3_surface_effect_snapshot_restore *);
int ssx3_surface_effect_snapshot_abort(struct ssx3_surface_effect_snapshot_restore **);
int ssx3_surface_effect_snapshot_abort_continue(struct ssx3_surface_effect_snapshot_restore **,struct ssx3_sound_cancel_outcome *);
#endif
