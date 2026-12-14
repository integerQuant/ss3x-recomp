#ifndef SSX3_NATIVE_GRID_OBJECT_SET_UPDATE_H
#define SSX3_NATIVE_GRID_OBJECT_SET_UPDATE_H
#include "services/process/runtime_cancel.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_grid_actor_change_queue;struct ssx3_scene_spatial_owner;
struct ssx3_grid_metadata_parent;struct ssx3_wscript_process;struct ssx3_grid_object;
/* Retains the displaced queue's object loans until all 168260/167080 calls
 * complete or abort. The enclosing Manager must block queue/Focus/scene/script
 * reset, retirement and concurrent updates throughout this operation. */
struct ssx3_grid_focus_operation {
 struct ssx3_grid_actor_change_queue *queue;
 struct ssx3_scene_spatial_owner *scene;
 struct ssx3_grid_metadata_parent *metadata;
 struct ssx3_wscript_process *scripts;
 struct ssx3_grid_object *old[512],*selected[512],*added[256],*removed[256];
 size_t old_count,selected_count,added_count,removed_count,index;
 unsigned stage;int error;
 struct ssx3_runtime_cancel cancel;
};
int ssx3_grid_object_set_update(struct ssx3_grid_focus_operation *,struct ssx3_grid_actor_change_queue *,
 struct ssx3_scene_spatial_owner *,struct ssx3_grid_metadata_parent *,
 struct ssx3_wscript_process *,const float reach[4],int32_t tick,int *completed);
/* Abort releases only native loans; already published Source effects remain. */
int ssx3_grid_object_set_abort(struct ssx3_grid_focus_operation *);
int ssx3_grid_object_set_abort_continue(struct ssx3_grid_focus_operation *,struct ssx3_sound_cancel_outcome *);
#endif
