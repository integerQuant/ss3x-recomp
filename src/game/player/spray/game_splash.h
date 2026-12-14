#ifndef SSX3_NATIVE_GAME_SPLASH_H
#define SSX3_NATIVE_GAME_SPLASH_H
#include "rendering/effects/game_effect_buckets.h"
#include <stddef.h>
#include <stdint.h>
/* The 14DF10 allocation and 14C8E0 reset fields. The two per-effect
 * producers/drawers are not yet admitted; their real record fields must be
 * added to these owned records before those operations can run. */
struct ssx3_game_splash_spray {
 uint8_t active;float x,y,size_x,size_y,velocity_x,velocity_y,elapsed,duration,color[4],angle,angular_velocity;
};
/* Mutable Source .data cells consumed by 14CDA0/14D090. */
struct ssx3_splash_spray_tuning {
 float size_min,size_spread,duration_min,duration_max,angle_speed;
 float jitter_x_min,jitter_x_max,jitter_y_min,jitter_y_max;
 float growth_min,growth_max,radial_min,radial_max,speed_limit,displacement,speed_threshold;
 int32_t spray_limit,wave_limit,wave_batch_low,wave_batch_high,wave_generations; /* 30AAA4..30AAB8 */
 float wave_probability,spray_size,wave_split_probability,emission_threshold,emission_rate; /* distinct 30AAAC/30AAE8 */
 float color_a[4],color_b[4];
 float screen_center[2],baseline_displacement;
};
extern struct ssx3_splash_spray_tuning ssx3_splash_spray_tuning;
void ssx3_splash_spray_construct(struct ssx3_game_splash_spray *,float,float,const float [2],
 const float [2],uint32_t *);
void ssx3_splash_spray_update(struct ssx3_game_splash_spray *,float,uint32_t *);
struct ssx3_render_world;struct ssx3_game_splash_manager;struct ssx3_native_gameplay_state;
int ssx3_game_splash_emit_spray(struct ssx3_game_splash_manager *,struct ssx3_render_world *,
 const float [2],const float [2]);
struct ssx3_renderer;struct ssx3_command_banks;
int ssx3_splash_spray_draw(const struct ssx3_game_splash_spray *,struct ssx3_renderer *,
 struct ssx3_command_banks *,const float [4]);

struct ssx3_game_splash_wave {
 int32_t generation;uint8_t active;float x,y,size_x,size_y,velocity_x,velocity_y;
 float elapsed,duration,color[4],angle,angular_velocity,change_timer,change_x,change_y;
};
struct ssx3_splash_wave_tuning {
 float size_min,size_max,size_spread,duration_min,duration_max,angle_speed;
 float change_x_min,change_x_max,change_y_max,change_time_min,change_time_max;
 float growth_min,growth_max,radial_min,radial_max,speed_limit,baseline_y,offset_x,offset_y;
 float color_a[4],color_b[4];
};
extern struct ssx3_splash_wave_tuning ssx3_splash_wave_tuning;
void ssx3_splash_wave_construct(struct ssx3_game_splash_wave *,float,float,int32_t,const float [2],uint32_t *);
void ssx3_splash_wave_update(struct ssx3_game_splash_wave *,float,uint32_t *);
int ssx3_splash_wave_draw(const struct ssx3_game_splash_wave *,struct ssx3_renderer *,
 struct ssx3_command_banks *,const float [4]);
struct ssx3_game_splash_manager {
 struct ssx3_game_effect_node node;
 struct ssx3_game_splash_manager **owner_slot; /* Real GameModule +68 owner. */
 struct ssx3_game_splash_spray spray[30];
 struct ssx3_game_splash_wave wave[30];
 int32_t view_index,first_count,second_count;
 float field_1028;
 float speed,emission_accumulator;
 float position[4];
 uint8_t active;
 int update_failure;
};
void ssx3_game_splash_add_emission(struct ssx3_game_splash_manager *,float);
int ssx3_game_splash_frame_spray(struct ssx3_game_splash_manager *,const struct ssx3_native_gameplay_state *,struct ssx3_render_world *);
int ssx3_game_splash_create(struct ssx3_game_splash_manager **,struct ssx3_game_effect_buckets *,int32_t view_index);
void ssx3_game_splash_reset(struct ssx3_game_splash_manager *);
void ssx3_game_splash_close(struct ssx3_game_splash_manager **);
struct ssx3_renderer;struct ssx3_native_view_matrix_stack;
/* Original process globals: .data 30AA9C/30AAA0 and BSS 36A192. */
struct ssx3_splash_draw_globals {int32_t enabled,draw_enabled;uint8_t script_reset;};
extern struct ssx3_splash_draw_globals ssx3_splash_draw_globals;
int ssx3_game_splash_draw(struct ssx3_game_splash_manager *,const struct ssx3_native_gameplay_state *,
 struct ssx3_renderer *,struct ssx3_native_view_matrix_stack *);
struct ssx3_game_view;
/* Actual GameViewMan camera identities and GameModule +68 Splash owners.
 * The GameModule owns both borrows for the entire operation. */
struct ssx3_game_splash_views {
 const struct ssx3_game_view *views[2];
 struct ssx3_game_splash_manager *splash[2];
 const float *camera_positions[2]; /* Actual GameView +30 native position. */
 size_t count;
 size_t current_view;
};
int ssx3_game_splash_reset_for_view(const struct ssx3_game_splash_views *,const struct ssx3_game_view *);
/* Active-record update/draw bodies remain private until their producers
 * and command ownership have been converted. */
#endif
