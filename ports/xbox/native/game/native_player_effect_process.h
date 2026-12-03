#ifndef SSX3_NATIVE_PLAYER_EFFECT_PROCESS_H
#define SSX3_NATIVE_PLAYER_EFFECT_PROCESS_H
#include "native_mesh_owner.h"
#include "native_player_effect_setting.h"
struct ssx3_player_effect_course;
struct ssx3_player_effect_process_record {
 struct ssx3_player_effect_setting *settings[9];
 float blend;
 float color[4],ambient[4];
 struct ssx3_quadratic_lighting lighting;
};
/* Process backing persists across GameModule instances, as the original
 * global records do. Each GameModule constructs and retires its72 actual
 * queries at148230/CC7CF; closing them preserves prior lighting values. */
struct ssx3_player_effect_process {
 struct ssx3_player_effect_process_record records[8];
 /* Process values written by 2237C0/F0/820, independently of 148230. */
 float surface_tint[4],mode_color[4],mode_ambient[4];
 float luminance_first,luminance_second,luminance_power;
 float color_smoothing;
 float lighting_smoothing;
 float blend_rate,contact_depth_minimum;
 struct ssx3_scene_setting_name override_name;
 uint8_t override_enabled;
 uint8_t course_auto,transition_pending;
 uint32_t selected_section;
 int32_t course_auto_setting; /* Actual148210 tuning-property backing. */
 struct ssx3_scene_setting_world *world;
 int constructed;
};
void ssx3_player_effect_process_initialize(struct ssx3_player_effect_process *);
void ssx3_player_effect_set_course_auto(struct ssx3_player_effect_process *,uint8_t);
int32_t *ssx3_player_effect_course_auto_setting(struct ssx3_player_effect_process *);
void ssx3_player_effect_override_palette(struct ssx3_player_effect_process *,const struct ssx3_scene_setting_name *);
/* 148980, including its real native game-exp failure receipt. */
int ssx3_player_effect_luminance(const struct ssx3_player_effect_process *,const float color[4],float *out,int *native_error);
/* 149410/430/450 resolve the live kind-11 name through the real palette. */
const struct ssx3_quadratic_lighting *ssx3_player_effect_palette(struct ssx3_player_effect_process *,unsigned player,unsigned name);
/* 148320 / 1484B0, actual vector inputs owned for this Source call. */
void ssx3_player_effect_blend_color(struct ssx3_player_effect_process_record *,const float color[4],const float ambient[4],float amount);
void ssx3_player_effect_smooth_color(struct ssx3_player_effect_process *,unsigned player,const float color[4],const float ambient[4],uint8_t immediate);
int ssx3_player_effect_update_lighting(struct ssx3_player_effect_process *,unsigned player,int *native_error);
struct ssx3_player;struct ssx3_renderer;struct ssx3_native_grid_actor;
int ssx3_player_effect_update(struct ssx3_player_effect_process *,struct ssx3_player *,
 struct ssx3_renderer *,const struct ssx3_native_grid_actor *,const struct ssx3_player_effect_course *,int *native_error);
int ssx3_player_effect_process_construct(struct ssx3_player_effect_process *,struct ssx3_scene_setting_world *);
void ssx3_player_effect_process_close(struct ssx3_player_effect_process *);
/*149490 indices6/7 update all nine real queries, then return before the
 * Player-only lighting/section branches.148C10 reads kind4's current value. */
int ssx3_player_effect_camera_settings(struct ssx3_player_effect_process *,unsigned view,float x,float y,float *far_depth);
#endif
