#ifndef SSX3_NATIVE_SCRIPT_PROGRAM_RESOURCE_H
#define SSX3_NATIVE_SCRIPT_PROGRAM_RESOURCE_H
#include "scripts/runtime/script_program_asset.h"
#include "services/startup/startup_script_index.h"
struct ssx3_native_script_object {
 struct ssx3_script_program_asset asset;
 size_t references;
};
/* Each running task retains its native object through scope destruction. */
int ssx3_native_script_object_retain(struct ssx3_native_script_object *);
int ssx3_native_script_object_release(struct ssx3_native_script_object **);
int ssx3_native_script_object_task_retain(struct ssx3_native_script_object *);
int ssx3_native_script_object_task_release(struct ssx3_native_script_object **);
/* F7760/F2F90: decode once and transfer the real object to the source slot.
 * Duplicate source slots preserve the original existing binding. */
int ssx3_script_program_publish(struct ssx3_native_startup_script_index *,struct ssx3_native_owned_archive *,const struct ssx3_native_archive_node *,uint32_t source_key,int *native_error);
/* F7850/F2FC0: source type zero reads the asset's real resource ID, clears
 * the then-live slot and drops its native object ownership. */
int ssx3_script_program_unpublish(struct ssx3_native_startup_script_index *,const struct ssx3_native_archive_node *,struct ssx3_native_script_object **pending,int *native_error);
#endif
