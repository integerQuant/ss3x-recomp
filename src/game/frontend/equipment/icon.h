#ifndef SSX3_NATIVE_EQUIPMENT_ICON_H
#define SSX3_NATIVE_EQUIPMENT_ICON_H
#include "scene/assets/owner.h"
#include "rendering/textures/texture_table.h"
/* One 71FA0 use and the dynamic renderer texture created from its ready XSH.
 * The manager owns the asynchronous operation; this owner holds its use and
 * any partial renderer selector until the actual release operations. */
struct ssx3_equipment_icon {
 struct ssx3_scene_asset_manager *manager;
 struct ssx3_renderer *renderer;
 unsigned group;
 int index;
 int32_t texture;
 int requested, release_attempted, upload_attempted, upload_ok, first_error;
 struct ssx3_texture_load_outcome outcome;
};
/* 4CDC0 returns the actual per-character archive member. */
const char *ssx3_equipment_icon_base(unsigned character);
/* 85980 builds the selected item XSH from the current character icon path. */
int ssx3_equipment_icon_path(char *,size_t,const char *base,const char *item);
void ssx3_equipment_icon_init(struct ssx3_equipment_icon *);
int ssx3_equipment_icon_request(struct ssx3_equipment_icon *,struct ssx3_scene_asset_manager *,
 struct ssx3_native_file_channel *,struct ssx3_renderer *,unsigned,const char *,const int32_t *,int *);
/* done=0 means the actual scene asset has not reached state 1. */
int ssx3_equipment_icon_poll(struct ssx3_equipment_icon *,int *done,int *native_error);
int ssx3_equipment_icon_close(struct ssx3_equipment_icon *,int *native_error);
#endif
