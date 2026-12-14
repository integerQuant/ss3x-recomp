#ifndef SSX3_NATIVE_MOUNTAIN_TROPHY_UI_H
#define SSX3_NATIVE_MOUNTAIN_TROPHY_UI_H
struct ssx3_ui_engine;struct ssx3_ui_text_globals;struct ssx3_ui_object;struct ssx3_game_services_owner;struct ssx3_frontend_map_catalog;struct ssx3_mountain_trophy_images;
/* 97A30 refreshes the actual selected image after each real asset completion. */
int ssx3_mountain_trophy_image(struct ssx3_ui_object *,struct ssx3_mountain_trophy_images *,
 struct ssx3_game_services_owner *,const struct ssx3_frontend_map_catalog *,unsigned player,unsigned peak,unsigned kind,int selected,int *error);
/* 97AE0/94400 refresh the actual score text for a selected goal. */
int ssx3_mountain_trophy_stats(struct ssx3_ui_object *,struct ssx3_ui_engine *,struct ssx3_ui_text_globals *,
 struct ssx3_game_services_owner *,const struct ssx3_frontend_map_catalog *,unsigned player,unsigned peak,unsigned kind,int selected,int *error);
#endif
