#ifndef SSX3_NATIVE_FRONTEND_MAP_UI_H
#define SSX3_NATIVE_FRONTEND_MAP_UI_H
#include <stdint.h>
struct ssx3_ui_screen;
struct ssx3_ui_object;
struct ssx3_frontend_map_catalog;
struct ssx3_frontend_map_location_stats;
struct ssx3_character_settings;
struct ssx3_ui_locale;
struct ssx3_game_services_owner;
struct ssx3_game_mode_process;
struct ssx3_frontend_map_image;
struct ssx3_map_textures;
struct ssx3_ui_sprite;
/* B6620 retains partial writes on failure; the owning context must retire
 * rather than replay a failed update. Profile and locale borrows remain live
 * until this synchronous Source operation returns. */
int ssx3_frontend_map_refresh_location(struct ssx3_ui_screen *map,struct ssx3_ui_screen *background,const struct ssx3_frontend_map_catalog *,
 struct ssx3_game_services_owner *,struct ssx3_game_mode_process *,struct ssx3_ui_locale *,
 int32_t peak,int32_t group,int32_t stage,int32_t context_kind,int hidden,
 const uint8_t unavailable[3][3][8],int *native_error);
int ssx3_frontend_map_refresh_world_location(struct ssx3_ui_screen *,struct ssx3_ui_screen *,const struct ssx3_frontend_map_catalog *,
 struct ssx3_game_services_owner *,struct ssx3_game_mode_process *,struct ssx3_ui_locale *,int32_t peak,int32_t group,int32_t stage,int hidden,
 const uint8_t unavailable[3][3][8],const uint8_t completed[3][3][8],int *native_error);
int ssx3_frontend_map_refresh_location_detail(struct ssx3_ui_screen *map,struct ssx3_ui_screen *background,struct ssx3_ui_locale *,
 unsigned group,const struct ssx3_frontend_map_location_stats *,int *native_error);
int ssx3_frontend_map_refresh_world_group(struct ssx3_ui_screen *,struct ssx3_ui_screen *,const struct ssx3_frontend_map_catalog *,
 struct ssx3_game_services_owner *,struct ssx3_ui_locale *,int32_t peak,int32_t stage,int *native_error);
int ssx3_frontend_map_refresh_world_peak(struct ssx3_ui_screen *,struct ssx3_ui_screen *,const struct ssx3_frontend_map_catalog *,
 struct ssx3_game_services_owner *,struct ssx3_ui_locale *,const uint8_t unavailable_peaks[3],int32_t stage,int hidden,int *native_error);
int ssx3_frontend_map_refresh_peak(struct ssx3_ui_screen *map,struct ssx3_ui_screen *background,const struct ssx3_frontend_map_catalog *,
 struct ssx3_game_services_owner *,const uint8_t unavailable_peaks[3],int32_t stage,
 int32_t context_kind,int hidden,int *native_error);
int ssx3_frontend_map_refresh_career(struct ssx3_ui_screen *map,struct ssx3_ui_screen *background,const struct ssx3_frontend_map_catalog *,
 struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw,int *native_error);
int ssx3_frontend_map_refresh_group(struct ssx3_ui_screen *map,struct ssx3_ui_screen *background,const struct ssx3_frontend_map_catalog *,
 struct ssx3_game_services_owner *,int32_t peak,int32_t stage,int32_t context_kind,int *native_error);
int ssx3_frontend_map_update(struct ssx3_ui_screen *,const struct ssx3_frontend_map_catalog *,
 struct ssx3_game_services_owner *,struct ssx3_ui_locale *,int32_t context_kind,
 const uint8_t unavailable_peaks[3],const uint8_t unavailable_goals[4],
 uint8_t unavailable[3][3][8],uint8_t completed[3][3][8],int *native_error);
int ssx3_frontend_map_update_locations(struct ssx3_ui_screen *,
 const struct ssx3_frontend_map_catalog *,struct ssx3_character_settings *,
 struct ssx3_character_settings *,struct ssx3_ui_locale *,int32_t context_kind,uint8_t unavailable[3][3][8],
 uint8_t completed[3][3][8],int *native_error);
int ssx3_frontend_map_paths(struct ssx3_ui_screen *,const struct ssx3_frontend_map_catalog *,
 int32_t selected_peak,const char *selected_path,int *native_error);
void ssx3_frontend_map_goal_style(struct ssx3_ui_object *,int disabled);
int ssx3_frontend_map_update_goal_nodes(struct ssx3_ui_screen *,const uint8_t unavailable_peaks[3],
 const uint8_t unavailable_goals[4],int32_t context_kind,int *native_error);
/* Real per-context map state; screen, locale and services are retained by
 * the enclosing Event context, and the process owner stores title globals. */
struct ssx3_frontend_map_ui_state {
 struct ssx3_ui_screen *map,*background;
 const struct ssx3_frontend_map_catalog *catalog;
 struct ssx3_game_services_owner *services;
 struct ssx3_game_mode_process *mode;
 struct ssx3_ui_locale *locale;
 struct ssx3_frontend_map_image *image;
 struct ssx3_map_textures *textures;
 struct ssx3_ui_sprite *sprite;
 uint8_t unavailable_peaks[3],unavailable_goals[4];
 uint8_t unavailable[3][3][8],completed[3][3][8];
 int tab,hidden,confirming,confirmation_kind,closing;
};
/* BCB20/BC3E0: a native failure may follow completed UI effects; the owner
 * retains the context for retirement and does not replay that update. */
int ssx3_frontend_map_set_world_stage(struct ssx3_frontend_map_ui_state *,int32_t requested,int *native_error);
int ssx3_frontend_map_change_world_stage(struct ssx3_frontend_map_ui_state *,int32_t requested,int *native_error);
int ssx3_frontend_map_change_stage(struct ssx3_frontend_map_ui_state *,int32_t requested,int *native_error);
int ssx3_frontend_map_refresh_stage(struct ssx3_frontend_map_ui_state *,int *native_error);
int ssx3_frontend_map_refresh_world_stage(struct ssx3_frontend_map_ui_state *,int *native_error);
int ssx3_frontend_map_set_stage(struct ssx3_frontend_map_ui_state *,int32_t requested,int *native_error);
int ssx3_frontend_map_refresh_world_confirmation(struct ssx3_frontend_map_ui_state *,int *native_error);
int ssx3_frontend_map_refresh_confirmation(struct ssx3_frontend_map_ui_state *,int *native_error);
int ssx3_frontend_map_focus(struct ssx3_frontend_map_ui_state *,struct ssx3_ui_object *,int selected,int *native_error);
/* BCB80 returns a transition request only after its real effects finish. */
int ssx3_frontend_map_notice(struct ssx3_frontend_map_ui_state *,struct ssx3_ui_object *,
 uint32_t code,int *transition,int *native_error);
/* B6290 stores the real tab selection and publishes its matching label. */
int ssx3_frontend_map_set_tab(struct ssx3_ui_screen *,int *map_tab,int value,int *native_error);
/* BC3E0 begins by clearing the current menus. The caller runs the real
 * B6FF0 or BA300 stage update between begin and finish for stages 0/1.
 * Completed node changes are retained if a native callback fails. */
int ssx3_frontend_map_stage_begin(struct ssx3_ui_screen *,int32_t *stage,int *map_tab,
 int32_t requested,int *native_error);
int ssx3_frontend_map_stage_finish(struct ssx3_ui_screen *,int32_t stage,int32_t peak,
 int32_t group,int32_t context_kind,int confirming,int confirmation_kind,int *native_error);
int ssx3_frontend_map_stage_event(struct ssx3_ui_screen *,int32_t *stage,int *map_tab,
 int32_t peak,int32_t group,int32_t context_kind,int confirming,int confirmation_kind,int *native_error);
#endif
