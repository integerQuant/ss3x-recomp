#ifndef SSX3_NATIVE_SCRIPT_SOUND_RESOURCES_H
#define SSX3_NATIVE_SCRIPT_SOUND_RESOURCES_H
#include "scripts/sound/script_sound_effects.h"
#include <stdint.h>
struct ssx3_native_sound_process;
struct ssx3_script_sound_resource {
 int32_t source_key,effect_id;
 struct ssx3_native_owned_archive *archive;
 const struct ssx3_native_archive_node *node;
  unsigned ready,attach_started,reset_done;
  int error,retire_error;
  size_t scope_users; /* Source scope admission/retirement owns this loan. */
};
/* F6AC0's process owner: F87E0 supplies first effect ID 16 and 10
 * entries. The lower bank registry is the actual audio process owner. */
struct ssx3_script_sound_resources {
 struct ssx3_native_sound_process *sound;
 struct ssx3_script_sound_resource *entries;
 size_t count,operations;
 unsigned closing;int close_error;
};
int ssx3_script_sound_resources_open(struct ssx3_script_sound_resources *,struct ssx3_native_sound_process *,int32_t first_id,size_t count,int *native_error);
/* Node is admitted by its archive owner; the Source actor serializes this
 * manager with its real audio process and bank consumers.
 * F6C40→FDA20→18DFF0 retains actual upper/effect/bank ownership on a native
 * failure and returns a game ID only after actual registration. */
int ssx3_script_sound_resources_publish(struct ssx3_script_sound_resources *,int32_t source_key,struct ssx3_native_owned_archive *,const struct ssx3_native_archive_node *,int32_t *effect_id,int *native_error);
/* F6CA0/F6BC0: real 18DE50 channel/event teardown precedes release. */
int ssx3_script_sound_resources_remove_continue(struct ssx3_script_sound_resources *,int32_t,int *);
int ssx3_script_sound_resources_remove_error(const struct ssx3_script_sound_resources *,int32_t);
int ssx3_script_sound_resources_close_continue(struct ssx3_script_sound_resources *,int *);
int ssx3_script_sound_resources_remove(struct ssx3_script_sound_resources *,int32_t source_key,int *native_error);
int ssx3_script_sound_resources_close(struct ssx3_script_sound_resources *,int *native_error);
#endif
