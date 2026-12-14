#ifndef SSX3_NATIVE_MOUNTAIN_ROOM_UI_H
#define SSX3_NATIVE_MOUNTAIN_ROOM_UI_H
#include <stdint.h>
struct ssx3_ui_object;struct ssx3_ui_engine;struct ssx3_game_services_owner;struct ssx3_frontend_map_catalog;
struct ssx3_mountain_room_ui {
 struct ssx3_ui_object *pass_group,*pass_front,*pass_image,*help,*markers[6][5];
};
int ssx3_mountain_room_configure(struct ssx3_mountain_room_ui *,struct ssx3_ui_engine *,struct ssx3_ui_object *,int32_t rider_level,int *error);
int ssx3_mountain_room_refresh(struct ssx3_mountain_room_ui *,struct ssx3_ui_engine *,struct ssx3_game_services_owner *,const struct ssx3_frontend_map_catalog *,unsigned player,int *error);
#endif
