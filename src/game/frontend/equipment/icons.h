#ifndef SSX3_NATIVE_EQUIPMENT_ICONS_H
#define SSX3_NATIVE_EQUIPMENT_ICONS_H
#include "frontend/equipment/icon.h"
/* 86E50/85980/88120 ownership for the base icon asset, a delayed selected
 * icon request, and the current/previous real renderer selectors. */
struct ssx3_equipment_icons {
 struct ssx3_scene_asset_manager *manager;
 struct ssx3_native_file_channel *channel;
 struct ssx3_renderer *renderer;
 const int32_t *priority;
 unsigned group;
 int base_index,base_owned,base_release_attempted,base_ready;
 int32_t base_texture,current,previous;
 struct ssx3_texture_load_outcome base_outcome;
 int countdown,first_error;
 char base_path[256],selected_path[256];
 struct ssx3_equipment_icon pending;
};
void ssx3_equipment_icons_init(struct ssx3_equipment_icons *);
int ssx3_equipment_icons_open(struct ssx3_equipment_icons *,struct ssx3_scene_asset_manager *,
 struct ssx3_native_file_channel *,struct ssx3_renderer *,unsigned,const char *,const int32_t *,int *);
/* 85700 resolves the authored four-byte directory name and owns one reusable texture. */
int ssx3_equipment_icons_base_image(struct ssx3_equipment_icons *,const char *,int32_t *selector,int *);
int ssx3_equipment_icons_select(struct ssx3_equipment_icons *,const char *item,int animated,int *);
/* changed reports real base readiness or selected-image publication. */
int ssx3_equipment_icons_tick(struct ssx3_equipment_icons *,int buy_mode,int *changed,int *);
int ssx3_equipment_icons_close(struct ssx3_equipment_icons *,int *);
#endif
