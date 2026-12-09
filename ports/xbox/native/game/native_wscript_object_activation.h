#ifndef SSX3_NATIVE_WSCRIPT_OBJECT_ACTIVATION_H
#define SSX3_NATIVE_WSCRIPT_OBJECT_ACTIVATION_H
struct ssx3_wscript_process;struct ssx3_grid_object;struct ssx3_grid_metadata_parent;struct ssx3_grid_actor;
/* Real 167080 / 168260 dispatch, over the retained WorldScript owner. */
int ssx3_wscript_object_abort_enter(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
int ssx3_wscript_object_enter(struct ssx3_wscript_process *,struct ssx3_grid_metadata_parent *,struct ssx3_grid_object *);
int ssx3_wscript_object_leave(struct ssx3_wscript_process *,struct ssx3_grid_metadata_parent *,struct ssx3_grid_object *);
int ssx3_wscript_actor_deactivate(struct ssx3_wscript_process *,struct ssx3_grid_actor *,int);
int ssx3_wscript_actor_finish(struct ssx3_grid_actor *);
struct ssx3_sound_cancel_outcome;
int ssx3_wscript_object_abort_enter_continue(struct ssx3_wscript_process *,struct ssx3_grid_object *,struct ssx3_sound_cancel_outcome *);
#endif
