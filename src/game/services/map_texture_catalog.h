#ifndef SSX3_NATIVE_MAP_TEXTURE_CATALOG_H
#define SSX3_NATIVE_MAP_TEXTURE_CATALOG_H
#include <stddef.h>
#include <stdint.h>
/* Original title data decoded once. No executable span or serialized pointer
 * is retained by ordinary map requests. */
struct ssx3_course_descriptor { int32_t key;char name[20];uint32_t tail[5]; };
struct ssx3_map_texture_catalog {
 char peak[4][64];
 struct ssx3_course_descriptor maps[22];
};
int ssx3_map_texture_catalog_decode(struct ssx3_map_texture_catalog *,const void *,size_t);
#endif
