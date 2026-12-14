#ifndef SSX3_NATIVE_SCENE_LIGHT_PALETTE_FILE_H
#define SSX3_NATIVE_SCENE_LIGHT_PALETTE_FILE_H
#include "scene/scene_light_palette_asset.h"
#include "frontend/ui/file.h"
/* Real file-operation and decoded palette owners survive any partial failure. */
struct ssx3_scene_light_palette_file {
 struct ssx3_ui_file source;
 struct ssx3_scene_light_palette_asset asset;
 size_t world_borrowers; /* live World settings referencing asset.palette */
};
int ssx3_scene_light_palette_file_open(struct ssx3_scene_light_palette_file *,
 struct ssx3_native_file_channel *,int live_priority);
int ssx3_scene_light_palette_file_close(struct ssx3_scene_light_palette_file *,
 struct ssx3_native_file_channel *);
#endif
