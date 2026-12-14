#ifndef SSX3_NATIVE_AUDIO_BANKS_CONFIG_H
#define SSX3_NATIVE_AUDIO_BANKS_CONFIG_H
#include "services/scene_sync_io.h"
#include <stddef.h>
#include <stdint.h>
/* 101E60's file and parser storage belong to this native operation until its
 * real close. Paths and names are copied into owned native strings. */
struct ssx3_audio_banks_config {
 struct ssx3_native_file_channel *channel;
 struct ssx3_native_file *file;
 struct ssx3_native_file_result result;
 char *bytes,*base_path,**front_end_banks;
 size_t length,bank_count;
 int priority;
};
int ssx3_audio_banks_config_open(struct ssx3_audio_banks_config *,struct ssx3_native_file_channel *,int priority);
/* 10A0F0 reads GLOBAL and WORLD only; unrelated FE is not admitted. */
int ssx3_audio_banks_config_open_world(struct ssx3_audio_banks_config *,struct ssx3_native_file_channel *,int priority);
/* Read a value from the retained original config; caller owns *out. */
int ssx3_audio_banks_config_world_crowd_next(const struct ssx3_audio_banks_config *,size_t *cursor,int *in_world,int *world_entered,char **out);
/* Same cursor and case-folded key semantics for 10A0F0 WORLD records. */
int ssx3_audio_banks_config_world_next(const struct ssx3_audio_banks_config *,const char *key,size_t *cursor,int *in_world,int *world_entered,char **out);
/* Ordered WORLD key scan for 109F80.  The operation owns *base and *name. */
int ssx3_audio_banks_config_world_ordered(const struct ssx3_audio_banks_config *,size_t *,int *,char **,char **,int *);
int ssx3_audio_banks_config_close(struct ssx3_audio_banks_config *);
#endif
