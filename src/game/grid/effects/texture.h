#ifndef SSX3_NATIVE_GRID_TEXTURE_H
#define SSX3_NATIVE_GRID_TEXTURE_H
#include "rendering/textures/texture_table.h"
/* The actual kind9/10 allocation owns the native static texture slot, including
 * a slot created before a later upload/fence failure. Packed bytes are consumed
 * at load; native staging/images have their separate real GPU lifetime. */
struct ssx3_grid_texture {
 struct ssx3_renderer *renderer;
 int32_t id;
 unsigned attempted,ready;
 struct ssx3_texture_load_outcome outcome;
};
int ssx3_grid_texture_open(struct ssx3_grid_texture *,struct ssx3_renderer *,
 uint8_t kind,uint32_t selector,uint16_t texture_base,const void *,size_t);
int ssx3_grid_texture_close(struct ssx3_grid_texture *);
#endif
