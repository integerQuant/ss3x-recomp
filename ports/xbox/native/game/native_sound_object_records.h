#ifndef SSX3_NATIVE_SOUND_OBJECT_RECORDS_H
#define SSX3_NATIVE_SOUND_OBJECT_RECORDS_H
#include <stdint.h>
#include <stddef.h>
struct ssx3_sound_cancel_outcome;
struct ssx3_native_sound_context;struct ssx3_grid_object;struct ssx3_wscript_process;struct ssx3_sound_object_position;
/* 112E10: the object is the actual resolved WScript object. */
int ssx3_sound_object_start(struct ssx3_native_sound_context *,struct ssx3_grid_object *,int32_t,int32_t,struct ssx3_wscript_process *,struct ssx3_grid_object *);
/* 113130: physical slot order, using each object's live +88 binding. */
int ssx3_sound_object_abort_failed(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
int ssx3_sound_object_observe(struct ssx3_native_sound_context *,const struct ssx3_grid_object *,size_t *,size_t *);
int ssx3_sound_object_update(struct ssx3_native_sound_context *);
/* 10FA80: stop and release the selected physical slot. */
int ssx3_sound_object_retire_slot(struct ssx3_native_sound_context *,unsigned,int *);
/* 10FA00 scans all physical records; its third argument is unused by Source. */
int ssx3_sound_object_stop_matching(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,struct ssx3_grid_object *,int32_t,int32_t,int *);
int ssx3_sound_object_retire_object_continue(struct ssx3_native_sound_context *,struct ssx3_grid_object *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_object_retire_slot_continue(struct ssx3_native_sound_context *,unsigned,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_object_abort_failed_continue(struct ssx3_native_sound_context *,struct ssx3_wscript_process *,struct ssx3_grid_object *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_object_stop_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_object_stop_abort_owned_continue(struct ssx3_native_sound_context *,const void *,uint64_t,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_object_stop_abort(struct ssx3_native_sound_context *);
/* Fatal VM cleanup may release only the operation created by that call. */
int ssx3_sound_object_stop_abort_owned(struct ssx3_native_sound_context *,const void *,uint64_t);
#endif
