#ifndef SSX3_NATIVE_MOUNTAIN_PEAK_UI_H
#define SSX3_NATIVE_MOUNTAIN_PEAK_UI_H
#include <stdint.h>
struct ssx3_ui_texture_element;struct ssx3_ui_object;struct ssx3_ui_engine;struct ssx3_game_services_owner;struct ssx3_frontend_map_catalog;
struct ssx3_mountain_peak_ui {
 struct ssx3_ui_object *trophies[4],*medal[5],*back[5],*labels[5],*blocks[5],*checks[5],*unchecked[5],*help;
 const struct ssx3_ui_texture_element *check_texture,*unchecked_texture;
};
/* 97480 configures only nodes admitted by the actual opened screen. */
int ssx3_mountain_peak_configure(struct ssx3_mountain_peak_ui *,struct ssx3_ui_engine *,struct ssx3_ui_object *,
 struct ssx3_game_services_owner *,const struct ssx3_frontend_map_catalog *,unsigned player,unsigned peak,int *error);
/* 97850 refreshes the selected authored trophy's five goal rows. */
int ssx3_mountain_peak_refresh(struct ssx3_mountain_peak_ui *,struct ssx3_ui_engine *,
 struct ssx3_game_services_owner *,const struct ssx3_frontend_map_catalog *,unsigned player,unsigned peak,unsigned kind,int *error);
int ssx3_mountain_peak_help(struct ssx3_mountain_peak_ui *,struct ssx3_game_services_owner *,
 const struct ssx3_frontend_map_catalog *,unsigned player,unsigned peak,unsigned kind,int *error);
int ssx3_mountain_peak_goal_label(struct ssx3_ui_engine *,struct ssx3_ui_object *,const struct ssx3_frontend_map_catalog *,unsigned peak,unsigned kind,unsigned row,int *error);
#endif
