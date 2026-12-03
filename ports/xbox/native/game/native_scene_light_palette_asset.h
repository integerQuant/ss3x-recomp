#ifndef SSX3_NATIVE_SCENE_LIGHT_PALETTE_ASSET_H
#define SSX3_NATIVE_SCENE_LIGHT_PALETTE_ASSET_H
#include "native_scene_light_palette.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_scene_light_palette_asset {
 struct ssx3_scene_light_palette palette;
 char *name_backing;
 const char **names;
 struct ssx3_quadratic_lighting *entries;
 int opened;
};
/* 1B5050's irradiance asset: count, count 8-byte names, count 160-byte
 * lighting values. The source reader owns bytes throughout this decode. */
int ssx3_scene_light_palette_asset_open(struct ssx3_scene_light_palette_asset *,
 const uint8_t *bytes,size_t length);
void ssx3_scene_light_palette_asset_close(struct ssx3_scene_light_palette_asset *);
#endif
