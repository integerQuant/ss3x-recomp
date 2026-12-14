#ifndef SSX3_NATIVE_PATCH_STREAM_ASSET_H
#define SSX3_NATIVE_PATCH_STREAM_ASSET_H
#include "scene/patches/tile_asset.h"
/* 1A6900 / 1C3350 type-23 input and 1C3390 type-24 input. The section
 * actor retains the resulting native object until all queued readers retire. */
enum ssx3_patch_tile_decode_result ssx3_patch_type23_decode(
 struct ssx3_patch_tile_asset *,const void *,size_t);
enum ssx3_patch_tile_decode_result ssx3_patch_type24_decode(
 struct ssx3_patch_tile_asset *,const void *,size_t);
#endif
