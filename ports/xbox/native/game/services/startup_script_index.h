#ifndef SSX3_NATIVE_STARTUP_SCRIPT_INDEX_H
#define SSX3_NATIVE_STARTUP_SCRIPT_INDEX_H
#include "frontend/ui_file.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_script_object;
struct ssx3_native_script_slot { struct ssx3_native_script_object *object; uint16_t state; };
struct ssx3_native_startup_script_entry { uint32_t key, value; const unsigned char *debug; };
/* Owns real source buffers until all script users have joined. */
struct ssx3_native_startup_script_index {
 struct ssx3_ui_file master,debug;
 struct ssx3_native_startup_script_entry *entries;
 size_t count;
 struct ssx3_native_script_slot *slots;
};
int ssx3_native_startup_script_index_open(struct ssx3_native_startup_script_index *,struct ssx3_native_file_channel *,const int *live_priority);
int ssx3_native_script_slots_open(struct ssx3_native_startup_script_index *,int *native_error);
int ssx3_native_script_slots_close(struct ssx3_native_startup_script_index *);
/* Slot index is admitted by the decoded master owner before use. F2F90
 * publishes only to an empty slot; F2FC0 transfers its existing pointer. */
int ssx3_native_script_slot_publish(struct ssx3_native_startup_script_index *,size_t,struct ssx3_native_script_object *);
struct ssx3_native_script_object *ssx3_native_script_slot_take(struct ssx3_native_startup_script_index *,size_t);
int ssx3_native_startup_script_index_close(struct ssx3_native_startup_script_index *,struct ssx3_native_file_channel *);
#endif
