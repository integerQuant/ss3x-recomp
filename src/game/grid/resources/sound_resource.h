#ifndef SSX3_GRID_SOUND_RESOURCE_H
#define SSX3_GRID_SOUND_RESOURCE_H
#include <stddef.h>
#include <stdint.h>
#include "audio/process/sound_inherited.h"
struct ssx3_native_owned_archive;
struct ssx3_native_sound_process;
struct ssx3_grid_sound_resource {
 struct ssx3_native_owned_archive *archive;
 struct ssx3_native_sound_process *sound;
 uint32_t selector;unsigned index,attach_started,ready,retire_phase;
 struct ssx3_sound_bank_stop bank_stop;
 int error,retire_error;
};
int ssx3_grid_sound_resource_open(struct ssx3_grid_sound_resource **,struct ssx3_native_sound_process *,uint32_t,const void *,size_t);
int ssx3_grid_sound_resource_close(struct ssx3_grid_sound_resource **);
#endif
