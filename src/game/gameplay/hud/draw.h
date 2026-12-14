#ifndef SSX3_NATIVE_HUD_DRAW_H
#define SSX3_NATIVE_HUD_DRAW_H
#include "gameplay/hud/notice.h"
struct ssx3_hud_layout;
struct ssx3_native_font_resource;
struct ssx3_hud_draw_scope {const struct ssx3_hud_layout *layouts;unsigned active_views;};
int ssx3_hud_text_draw(struct ssx3_hud_text *,struct ssx3_renderer *,struct ssx3_command_banks *,
 const float position[2],const float scale[2],const float color[4],int horizontal,int vertical,unsigned sort);
int ssx3_hud_draw_layout_text(struct ssx3_hud_notice *,struct ssx3_renderer *,struct ssx3_command_banks *,
 const struct ssx3_hud_draw_scope *,struct ssx3_native_font_resource *,unsigned,const char *,uint8_t,
 const float *,const float *,const float *,float *,int,int);
int ssx3_hud_notice_draw_mission_banner(struct ssx3_hud_notice *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_go(struct ssx3_hud_notice *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_countdown(struct ssx3_hud_notice *,int32_t,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_views(struct ssx3_hud_notice *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_prefix(struct ssx3_hud_notice *,struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_hud_notice_draw_skip(struct ssx3_hud_notice *,struct ssx3_renderer *,struct ssx3_command_banks *);
void ssx3_hud_notice_draw_callback(struct ssx3_ui_context *,struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_hud_currency_format(struct ssx3_hud_notice *,int32_t,char [32]);
int ssx3_hud_meter_fraction(struct ssx3_hud_notice *,unsigned,unsigned,unsigned,float,float,const float [4],struct ssx3_renderer *,struct ssx3_command_banks *,float [4],const struct ssx3_hud_draw_scope *);
int ssx3_hud_meter_full(struct ssx3_hud_notice *,unsigned,unsigned,unsigned,float,const float [4],struct ssx3_renderer *,struct ssx3_command_banks *,float [4],const struct ssx3_hud_draw_scope *);
int ssx3_hud_meter_glow(struct ssx3_hud_notice *,struct ssx3_renderer *,struct ssx3_command_banks *,const float [4],float,float,float,float,float,float,float,float,float);
int ssx3_hud_notice_draw_course_notice(struct ssx3_hud_notice *,unsigned,const struct ssx3_player *,float,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_speed(struct ssx3_hud_notice *,unsigned,const struct ssx3_player *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_course(struct ssx3_hud_notice *,unsigned,uint32_t,struct ssx3_player *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_combo_stars(struct ssx3_hud_notice *,unsigned,int32_t,float,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_draw_wrapped_ascii(struct ssx3_hud_notice *,unsigned,const char *,struct ssx3_native_font_resource *,unsigned,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_effect_text(struct ssx3_hud_notice *,unsigned,const char *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_clock(struct ssx3_hud_notice *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_view_icon(struct ssx3_hud_notice *,unsigned,unsigned,unsigned,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_aaa_score(struct ssx3_hud_notice *,unsigned,const struct ssx3_player *,const struct ssx3_hud_view_activation *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_stance_icon(struct ssx3_hud_notice *,unsigned,const struct ssx3_player *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
int ssx3_hud_notice_draw_icon(struct ssx3_hud_notice *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_hud_draw_scope *);
#endif
