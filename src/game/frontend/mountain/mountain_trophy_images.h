#ifndef SSX3_NATIVE_MOUNTAIN_TROPHY_IMAGES_H
#define SSX3_NATIVE_MOUNTAIN_TROPHY_IMAGES_H
#include "scene/assets/owner.h"
#include "rendering/textures/texture_table.h"
struct ssx3_character_process;
struct ssx3_mountain_trophy_slot {int index;int32_t selector;unsigned requested,released;};
struct ssx3_mountain_trophy_images {
 struct ssx3_scene_asset_manager *manager;struct ssx3_renderer *renderer;
 struct ssx3_mountain_trophy_slot slot[5];unsigned group,pending;int first_error;
 struct ssx3_texture_load_outcome outcome;
};
void ssx3_mountain_trophy_images_init(struct ssx3_mountain_trophy_images *);
int ssx3_mountain_trophy_images_start(struct ssx3_mountain_trophy_images *,struct ssx3_scene_asset_manager *,struct ssx3_native_file_channel *,struct ssx3_renderer *,const struct ssx3_character_process *,unsigned character,unsigned peak,unsigned kind,const int32_t *priority,int *);
int ssx3_mountain_pass_image_start(struct ssx3_mountain_trophy_images *,struct ssx3_scene_asset_manager *,struct ssx3_native_file_channel *,struct ssx3_renderer *,unsigned character,const char *path,const int32_t *priority,int *);
int ssx3_mountain_trophy_images_poll(struct ssx3_mountain_trophy_images *,int *changed,int *);
int ssx3_mountain_trophy_images_close(struct ssx3_mountain_trophy_images *,int *);
#endif
