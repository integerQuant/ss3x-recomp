#ifndef SSX3_NATIVE_PATCH_GROUP_ASSET_H
#define SSX3_NATIVE_PATCH_GROUP_ASSET_H
#include <stddef.h>
#include <stdint.h>
#include "scene/patches/producer.h"
/* A decoded group owns its native strips and index data. Section retirement
 * must wait until all command-bank readers have executed or been discarded. */
struct ssx3_patch_group_asset {
 struct ssx3_patch_source_group source;
 struct ssx3_patch_strip_source *strips;
};
enum ssx3_patch_group_decode_result {
 SSX3_PATCH_GROUP_OK, SSX3_PATCH_GROUP_INVALID, SSX3_PATCH_GROUP_NOMEM
};
/* 1A6EA0/1A68E0 decode. group_offset is relative to the real model backing;
 * every strip offset is model-relative, while a strip's index offset is
 * strip-relative. Source bytes need only survive this call. */
enum ssx3_patch_group_decode_result ssx3_patch_group_decode(
 struct ssx3_patch_group_asset *,const void *model,size_t bytes,size_t group_offset,
 size_t binding_count);
void ssx3_patch_group_close(struct ssx3_patch_group_asset *);
#endif
