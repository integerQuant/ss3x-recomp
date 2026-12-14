#ifndef SSX3_NATIVE_HUD_NOTICE_H
#define SSX3_NATIVE_HUD_NOTICE_H
#include <stdint.h>
#include "frontend/ui/context.h"
#include "gameplay/hud/course_progress_hud.h"
struct ssx3_ui_engine;struct ssx3_ui_texture_element;struct ssx3_native_font_resource;
struct ssx3_renderer;struct ssx3_command_banks;struct ssx3_player_manager;
struct ssx3_game_random;struct ssx3_ui_locale;struct ssx3_game_services_owner;struct ssx3_native_game_audio;
struct ssx3_game_configuration;struct ssx3_game_mode_process;struct ssx3_native_game_view_layout;
struct ssx3_character_process;struct ssx3_game_services_data;struct ssx3_player;struct ssx3_course_progress;
struct ssx3_frontend_rules;struct ssx3_wscript_process;struct ssx3_native_gameplay_state;
struct ssx3_glyph_command;
/* Original process 339720/33971C and shared 2FBB40/2FBB44. The course
 * HUD shared owner is process-lifetime and owns its actual resource borrows. */
struct ssx3_hud_button_asset {
 uint32_t label_id,texture_id; int32_t texture_selector;
 float width,height,coordinate[4];
};
struct ssx3_hud_music_line {char text[96];float width,height;};
struct ssx3_hud_score_line {char text[16];int32_t player;float right_offset;};
struct ssx3_hud_text_piece {
 float width;uint16_t *text;struct ssx3_hud_button_asset *button;
};
struct ssx3_hud_text {
 float width,height,y_offset,scale_x,scale_y;
 struct ssx3_native_font_resource *font;
 unsigned piece_count;struct ssx3_hud_text_piece pieces[6];uint16_t text[128];
};
struct ssx3_hud_notice_process {
 /* Process-lifetime BSS 339D10 / 339D18, shared by gameplay contexts. */
 int32_t screen_selection;uint8_t screen_selection_flag,pause_menu_index,choice_from_pause;
 float pause_colors[4][4];
 struct ssx3_course_hud_shared course;
 float duration,phase_period;
 float source_2fb9f8,source_2fbb7c,source_2fba88,source_2fba8c,source_2fbc14;
 float source_2fb9d4,source_2fb9d8,source_2fb9dc,source_2fb9fc,source_2fba00,source_2fba04,source_2fba08,source_2fba0c;
 float clock_color[4],combo_color[4],score_color[4],star_colors[5][4];float source_2fb9cc,source_2fb9e4;
 float source_2fba54,source_2fba58,source_2fba5c,source_2fba60;
 float aaa_text_color[4],source_2fbb9c;
 float source_2fba10,source_2fba14,source_2fba18;
 float source_2fba3c,source_2fba40,course_notice_color[4];
 float source_2fb954,source_2fb8a0,source_2fb8a4,source_2fb8a8,source_2fb8ac,source_2fb8b4,source_2fb8b8,source_2fb8bc;
 float bailout_color[4],bailout_inset[2];uint8_t bailout_inset_initialized;
 float source_2fb878,source_2fb87c,source_2fb880,source_2fb884,source_2fb888,source_2fb88c,source_2fb890,source_2fb894;
 float source_2fb898,source_2fb89c,source_2fb8c4,source_2fb9d0,source_2fbae0,source_2fba74;
 float effect_colors[4][4],meter_effect_colors[4][4];
 float source_2fb948,source_2fb94c,source_2fb950;
 float effect_two_color[4],source_2fbb0c,source_2fb8b0,source_2fb8c0;
 float effect_three_color[4],source_2fbaf8,source_339870,source_2fbc2c,source_2fbc30,source_2fbc34,source_2fbc38,source_2fbc3c;
 float goal_color[4],source_2fbae4,opponent_colors[3][4],source_2fb9e0,combo_alt_color[4],source_339880,combo_overlay_color[4],source_2fbb20,source_2fbb24,source_2fbb38,source_2fbb3c;
 float timed_color[4],source_2fbb80,source_2fbb84,source_2fbb88;
 float event_marker_colors[3][4],event_marker_scale[2],event_marker_inset[2],event_marker_size[2],source_2fbbd0;
 uint8_t event_marker_initialized;
 float score_list_highlight[4],source_339884,source_2fba2c,source_2fba30,source_2fba34,source_2fba38;
 float source_2fba98,source_2fba9c,source_2fbaa0,source_2fbaa4,source_2fbaa8,source_2fbadc;
 const char *station_name,*uber_glyphs;
 /* Mutable source process colors 339A38 and 339A48. */
 float color_first[4],color_second[4];
 float music_colors[3][4],text_background[4];
 float source_2fba90,source_2fba94,source_2fbb68;
 struct ssx3_hud_button_asset buttons[9];
 float text_scale[2],skip_scale[2];
};
struct ssx3_hud_view_activation {
 float source_48,source_4c,source_54[4],source_64,source_68,source_70,source_78;
 int32_t source_44,source_6c,source_7c,source_88;uint32_t source_80,source_84;uint8_t source_74;
};
struct ssx3_hud_notice;
struct ssx3_hud_notice_owner {struct ssx3_ui_context_owner context_owner;struct ssx3_hud_notice *hud;};
struct ssx3_hud_notice {
 struct ssx3_ui_context context;
 struct ssx3_hud_notice_process *process;
 struct ssx3_hud_notice_owner *owner;
 unsigned frame_native_completed; /* native diagnostic, not a Source field */
 void (*effect_observer)(void *,unsigned,int32_t,struct ssx3_renderer *,struct ssx3_glyph_command *,struct ssx3_glyph_command *);
 void *effect_observer_data;
 struct ssx3_native_gameplay_state *game; /* borrowed actual GameModule */
 struct ssx3_native_game_audio **audio; /* live process-owned slot */
 struct ssx3_course_hud course[2];
 /* AC1F0 Human array index and actual Player +83C view identifier. */
 int32_t player_slot_index[2],player_view_id[2];
 unsigned active_view_count;
 uint8_t frame_mode_gate,frame_show_players,frame_restricted_mode,frame_effect_latched;
 struct ssx3_hud_view_activation view_activation[2];
 float source_3d0,source_3c0,source_190,source_c94;
 int32_t source_3c4,source_3c8,source_3b4,source_3a4,source_3a8;
 float source_194,source_198;
 float source_a44;
 struct ssx3_hud_score_line score_lines[3];float score_max_width;
 uint16_t source_944[128],source_a48[128];
 uint8_t text_ready[2];
 const struct ssx3_game_configuration *configuration;
 struct ssx3_hud_text text_objects[4];
 struct ssx3_hud_music_line music_lines[5];float source_3ac,source_3b0;
 uint32_t source_55c;
 const char *source_430;
 float source_16c,source_170,source_174,source_178;
 float source_53c,source_544,source_54c,source_554;
 int32_t source_540,source_548,source_550,source_558;
 int32_t source_17c,source_180,source_184,source_188,source_18c;
 /* AC506, slots corresponding to HUD+494..4F8. */
 const struct ssx3_ui_texture_element *texture_slots[26];
 /* AC43F..AC744, indexed by (original offset - 0x434)/4. */
 const struct ssx3_ui_texture_element *number_slots[16];
 const struct ssx3_ui_texture_element *meter_slots[15],*sphere;
 struct ssx3_native_font_resource *fe_font,*hud_font;
 uint32_t hud_flags;
 /* A70B0 original +474..+490 fields, the selector and geometry owner. */
 int32_t source_474,source_490;
 float source_478,source_47c,source_480,source_484,source_488,source_48c;
 int32_t inhibit_depth;
 uint8_t inhibited,notice_active;
 float phase,elapsed;
 uint8_t course_constructed;
};
/* A7A34 bounded challenge flags; caller supplies the real selected timer mode. */
unsigned ssx3_hud_notice_challenge_flags(struct ssx3_hud_notice *,const struct ssx3_wscript_process *,unsigned);
void ssx3_hud_notice_process_construct(struct ssx3_hud_notice_process *);
/* A70B0: concrete base and two actual 9FBB0 embedded course owners. */
int ssx3_hud_notice_construct(struct ssx3_hud_notice_owner *,struct ssx3_ui_engine *,struct ssx3_hud_notice_process *);
/* AC090..AC0C3 writes real process-scoped copied texture descriptors. */
int ssx3_hud_notice_bind_button_assets(struct ssx3_hud_notice *);
/* AC1F0..AC256, using actual manager Players and live +846 flag. */
int ssx3_hud_notice_bind_players(struct ssx3_hud_notice *,const struct ssx3_player_manager *);
/* AC072, AC0C5..AC198, AC19D..AC1BC are separate activation stores. */
void ssx3_hud_notice_activation_identity(struct ssx3_hud_notice *);
void ssx3_hud_notice_activation_flags(struct ssx3_hud_notice *);
void ssx3_hud_notice_activation_initialize(struct ssx3_hud_notice *);
/* AC317/AC3C8/AC416: bind a real embedded course HUD to live UI owners. */
int ssx3_hud_notice_bind_course(struct ssx3_hud_notice *,unsigned index,const float viewport[4]);
/* AC256..AC416 selects and binds both original course rectangles. */
int ssx3_hud_notice_bind_course_layouts(struct ssx3_hud_notice *);
/* Ordered resource portions of AC050; full activation is still required. */
int ssx3_hud_notice_bind_fonts_and_first_assets(struct ssx3_hud_notice *);
int ssx3_hud_notice_bind_remaining_assets(struct ssx3_hud_notice *);
int ssx3_hud_notice_bind_meter_assets(struct ssx3_hud_notice *);
/* AC585..AC5F2 uses the live effect texture selector and texture table. */
int ssx3_hud_notice_bind_effect_dimensions(struct ssx3_hud_notice *,struct ssx3_renderer *);
/* AC9C5..ACA95 uses the live 33925C configuration flags and hudfont. */
int ssx3_hud_notice_measure_text(struct ssx3_hud_notice *,uint32_t configuration_flags);
/* AC7B0..AC9BF: immutable original layout templates and meter extents. */
void ssx3_hud_notice_initialize_meter_geometry(struct ssx3_hud_notice *);
/* ACAA0..ACC14: live RNG, locale, font and process button assets. */
int ssx3_hud_notice_initialize_text_objects(struct ssx3_hud_notice *,struct ssx3_game_random *,struct ssx3_ui_locale *,uint32_t flags);
/* AC506: bind all 26 original asset slots from the actual UI owner. */
int ssx3_hud_notice_bind_texture_slots(struct ssx3_hud_notice *);
/* AC52F..AC585 conditionally overrides the real slot from live flags. */
int ssx3_hud_notice_bind_trigger_override(struct ssx3_hud_notice *,uint32_t configuration_flags);
int ssx3_hud_notice_text_event(struct ssx3_hud_notice *,uint32_t,const uint16_t *,size_t);
int ssx3_hud_notice_frame_score_list(struct ssx3_hud_notice *,const struct ssx3_game_mode_process *,const struct ssx3_player_manager *);
int ssx3_hud_notice_frame(struct ssx3_hud_notice *);
int ssx3_hud_notice_frame_rider_flags(struct ssx3_hud_notice *,unsigned,struct ssx3_player *,
 struct ssx3_character_process *,const struct ssx3_game_services_data *,const struct ssx3_game_mode_process *);
/* A812B..A8287: Player +164 rank animation within the full frame. */
int ssx3_hud_notice_frame_rank(struct ssx3_hud_notice *,unsigned,const struct ssx3_player *);
/* A8287..A860A: actual RiderMetrics HUD slots and process effects. */
int ssx3_hud_notice_frame_effect_timers(struct ssx3_hud_notice *,unsigned,struct ssx3_player *,
 struct ssx3_game_services_owner *,const struct ssx3_game_configuration *);
int ssx3_hud_notice_frame_score_threshold(struct ssx3_hud_notice *,unsigned,const struct ssx3_player *,const struct ssx3_game_mode_process *);
int ssx3_hud_notice_frame_final_effects(struct ssx3_hud_notice *,unsigned,const struct ssx3_player *);
/* Other A7170 branches and HUD draw remain guarded. */
/* AC050 concrete source activation, requires these live process owners.
 * The enclosing HUD frame/draw methods and other event cases remain guarded. */
int ssx3_hud_notice_activate(struct ssx3_hud_notice *,struct ssx3_player_manager *,
 struct ssx3_renderer *,struct ssx3_game_services_owner *,const struct ssx3_game_configuration *,struct ssx3_game_random *);
/* 1AAA30: activation before ordinary-list publication. The caller must have
 * the real retirement owner available; full HUD scheduling stays guarded. */
int ssx3_hud_notice_register(struct ssx3_hud_notice *,struct ssx3_player_manager *,
 struct ssx3_renderer *,struct ssx3_game_services_owner *,const struct ssx3_game_configuration *,struct ssx3_game_random *);
/* A7130/1A8550: must only be called after the real HUD activation, drawing,
 * and audio consumers have retired. */
int ssx3_hud_notice_destroy(struct ssx3_hud_notice **);
#endif
