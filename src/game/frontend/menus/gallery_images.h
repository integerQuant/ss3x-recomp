#ifndef SSX3_NATIVE_FE_GALLERY_IMAGES_H
#define SSX3_NATIVE_FE_GALLERY_IMAGES_H
#include "scene/assets/owner.h"
#include "rendering/textures/texture_table.h"
struct ssx3_gallery_image {char key[5];int32_t selector;};
struct ssx3_fe_gallery_images {
 struct ssx3_scene_asset_manager *manager;struct ssx3_renderer *renderer;
 struct ssx3_gallery_image images[180];size_t count,remove_cursor;
 unsigned group;int index,requested,released,ready,first_error;struct ssx3_texture_load_outcome outcome;
};
void ssx3_fe_gallery_images_init(struct ssx3_fe_gallery_images *);
int ssx3_fe_gallery_images_start(struct ssx3_fe_gallery_images *,struct ssx3_scene_asset_manager *,struct ssx3_native_file_channel *,struct ssx3_renderer *,unsigned group,unsigned kind,const int32_t *,int *);
int ssx3_fe_gallery_images_poll(struct ssx3_fe_gallery_images *,int *ready,int *error);
int32_t ssx3_fe_gallery_images_find(const struct ssx3_fe_gallery_images *,const char *);
int ssx3_fe_gallery_images_close(struct ssx3_fe_gallery_images *,int *);
#endif
