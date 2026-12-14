#ifndef SSX3_NATIVE_PLAYER_SPRAY_H
#define SSX3_NATIVE_PLAYER_SPRAY_H
#include "frontend/scenes/game_derived_particle.h"
#include "scene/particles/curve.h"
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_menu_particle_modes;
struct ssx3_animation_process;struct ssx3_surface_properties_cache;struct ssx3_player_process;
struct ssx3_player;
struct ssx3_game_splash_views;
struct ssx3_player_distance_tuning {float near_limit,far_limit;};
void ssx3_player_distance_tuning_initialize(struct ssx3_player_distance_tuning *);
int ssx3_player_update_effect_distance(struct ssx3_player *,const struct ssx3_renderer *,const struct ssx3_player_distance_tuning *);
struct ssx3_splash_tuning { float radius,threshold,state_threshold,scale; };
void ssx3_splash_tuning_initialize(struct ssx3_splash_tuning *);
int ssx3_splash_impact_all(const struct ssx3_game_splash_views *,const struct ssx3_splash_tuning *,float,const float [4]);
struct ssx3_player_spray_preset { struct ssx3_particle_curve_preset curve; float extra[4]; };
struct ssx3_player_spray_tuning { struct ssx3_player_spray_preset preset[10]; float timer_scale;
 float parameter_1928,parameter_192c,parameter_1930,parameter_1934,parameter_1938,parameter_193c;
 float parameter_1940,parameter_1944,parameter_1948,parameter_194c,parameter_1950,parameter_1954;
 float parameter_1958,parameter_195c,parameter_1960,parameter_1964,parameter_369468;
};
struct ssx3_player_spray {
 struct ssx3_game_derived_particle emitter[10];
 struct ssx3_player_spray_preset *preset;
 int32_t *bone_indices;
 unsigned constructed;
 uint8_t dirty, bound, human, tracks_active;
 float color[4],previous_speed,bend,speed,abs_speed,velocity[4];
 float basis0[4],basis1[4],basis2[4],board_position[4],rider_color[4];
 int32_t mode,previous_bone;
 float maximum, baseline, timer_10, phase_130, direction_13c;
 float impact_point[4],impact_normal[4];
 int32_t impact_material,impact_flag;
 float value_1c,value_28,emission_accumulator,toggle_elapsed,toggle_period;
 uint8_t toggle_active;
 int32_t bone_cursor;
 uint8_t initial_flag;
};
void ssx3_player_spray_tuning_initialize(struct ssx3_player_spray_tuning *);
int ssx3_player_spray_construct(struct ssx3_player_spray *,const struct ssx3_player_spray_tuning *,struct ssx3_renderer *,const struct ssx3_player *);
int ssx3_player_spray_reset(struct ssx3_player_spray *,const struct ssx3_player_spray_tuning *,struct ssx3_renderer *,const struct ssx3_player *);
/*1431B0/300C0: strongest/distant impact admission and retained publication.
 * Particle emission belongs to the distinct update consumer. */
int ssx3_player_spray_impact(struct ssx3_player_spray *,const struct ssx3_player *,
 const float point[4],const float normal[4],float strength,int32_t material,int32_t flag,int *accepted);
int ssx3_player_spray_update(struct ssx3_player_spray *,const struct ssx3_player *,struct ssx3_renderer *,const struct ssx3_animation_process *,const struct ssx3_player_spray_tuning *,const struct ssx3_surface_properties_cache *,const struct ssx3_game_splash_views *,const struct ssx3_splash_tuning *,const struct ssx3_player_process *);
int ssx3_player_spray_configure_all(struct ssx3_player_spray *,struct ssx3_renderer *);
int ssx3_player_spray_draw(struct ssx3_player_spray *,const struct ssx3_player *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_menu_particle_modes *);
int ssx3_player_spray_close(struct ssx3_player_spray *);
#endif
