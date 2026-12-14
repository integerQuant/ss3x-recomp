#ifndef SSX3_NATIVE_PATCH_MATERIAL_H
#define SSX3_NATIVE_PATCH_MATERIAL_H
#include "scene/spatial/patch.h"
#include <stddef.h>
#include <stdint.h>
/* Native ownership of the 1A6F90 material, including its inline tail. */
struct ssx3_patch_material {
 struct ssx3_patch_binding binding;
 uint32_t word4,word8;
 unsigned char *tail;
 size_t tail_size,model_references;
 int16_t *animation_frames;size_t animation_count;unsigned animation_valid;
 unsigned published;
};
int ssx3_patch_material_open(struct ssx3_patch_material *,const void *,size_t);
int ssx3_patch_material_close(struct ssx3_patch_material *);
#endif
