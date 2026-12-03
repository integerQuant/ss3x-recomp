#ifndef SSX3_NATIVE_COURSE_PROGRESS_HUD_H
#define SSX3_NATIVE_COURSE_PROGRESS_HUD_H
#include <stdint.h>
#include <stddef.h>
struct ssx3_course_progress;struct ssx3_player;struct ssx3_game_mode_process;struct ssx3_frontend_rules;
struct ssx3_ui_texture_element;
struct ssx3_ui_textures;
struct ssx3_ui_fonts;
struct ssx3_native_font_resource;
struct ssx3_renderer;struct ssx3_command_banks;struct ssx3_native_view_matrix_stack;
/* Original 21DAE0/9FBF0: one process-scoped catalog shared by real HUD
 * instances. All elements and the actual fefont remain UI-owner borrows. */
struct ssx3_course_hud_asset {const char *name;float width,height;const struct ssx3_ui_texture_element *element;};
struct ssx3_course_hud_shared {
 struct ssx3_course_hud_asset assets[11];
 struct ssx3_native_font_resource *font;
 uint32_t instances;unsigned initialized;
};
struct ssx3_course_hud {
 float text_x,text_y,top,bottom,center_x,inner_top,inner_bottom,distance_scale;
 float viewport[4],viewport_distance_scale;
 int32_t previous_player;uint8_t previous_player_known;
};
void ssx3_course_hud_shared_construct(struct ssx3_course_hud_shared *);
int ssx3_course_hud_construct(struct ssx3_course_hud *,struct ssx3_course_hud_shared *);
/* The real GameModule UI asset/font owners must already have loaded. Source
 * stores lookup misses; do not substitute entries from a different owner. */
int ssx3_course_hud_bind(struct ssx3_course_hud *,struct ssx3_course_hud_shared *,const struct ssx3_ui_textures *,const struct ssx3_ui_fonts *,const float viewport[4]);
int ssx3_course_hud_destroy(struct ssx3_course_hud_shared *);
/* 9D750/9FBF0, using the real viewport and actual loaded fefont. */
int ssx3_course_hud_layout(struct ssx3_course_hud *,const struct ssx3_course_hud_shared *,const float viewport[4]);
/* The enclosing course HUD update/draw remains unadmitted. */
int ssx3_course_hud_draw(struct ssx3_course_hud *,struct ssx3_course_hud_shared *,
 struct ssx3_course_progress *,struct ssx3_player *,struct ssx3_player *const *,size_t,
 const struct ssx3_game_mode_process *,const struct ssx3_frontend_rules *,
 struct ssx3_renderer *,struct ssx3_command_banks *,struct ssx3_native_view_matrix_stack *);
int ssx3_course_hud_draw_split(struct ssx3_course_hud *,struct ssx3_course_hud_shared *,
 struct ssx3_course_progress *,struct ssx3_player *,struct ssx3_player *const *,size_t,
 const struct ssx3_game_mode_process *,const struct ssx3_frontend_rules *,
 struct ssx3_renderer *,struct ssx3_command_banks *,struct ssx3_native_view_matrix_stack *,unsigned);
#endif
