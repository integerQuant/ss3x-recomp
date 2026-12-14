#ifndef SSX3_NATIVE_PLAYER_SPARK_H
#define SSX3_NATIVE_PLAYER_SPARK_H
#include "frontend/scenes/game_derived_particle.h"
#include "scene/particles/curve.h"
#include "rendering/renderer/renderer.h"
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_menu_particle_modes;
struct ssx3_command_banks;
struct ssx3_player;
struct ssx3_native_game_loop;
struct ssx3_surface_properties_cache;
struct ssx3_player_effect_process;
struct ssx3_render_world;
/* The process values copied by 13AD40 are mutable real tuning cells. */
struct ssx3_player_spark_tuning {struct ssx3_particle_curve_preset preset; float velocity_scale,forward_scale; uint32_t force_color_190,force_color_194; float sparkle_color[4],sparkle_uv0[2],sparkle_uv1[2];};
struct ssx3_player_spark {
 struct ssx3_game_derived_particle *emitter;
 struct ssx3_particle_curve_preset *emitter_data;
 struct ssx3_particle_curve *board_spark;
 float orientation[4], emission_position[4], spark_position[3][4], spark_size[3];
 struct ssx3_render_state state[2];
 uint8_t enabled,flags[3];
};
/* Startup initializers for the actual 301778.. and 3693D0.. tuning cells. */
void ssx3_player_spark_tuning_initialize(struct ssx3_player_spark_tuning *);
/* 13AD40. On native failure, the Player retains every partial owner for
 * the real 139F30 retirement; no Player readiness is implied. */
int ssx3_player_spark_construct(struct ssx3_player_spark *,const struct ssx3_player_spark_tuning *,struct ssx3_renderer *);
/* 13A0A0 reads the live renderer state/asset and resets the real fields. */
int ssx3_player_spark_reset(struct ssx3_player_spark *,struct ssx3_renderer *);
int ssx3_player_spark_update(struct ssx3_player_spark *,struct ssx3_player *,const struct ssx3_player_spark_tuning *,struct ssx3_render_world *,const struct ssx3_native_game_loop *,const struct ssx3_surface_properties_cache *,const struct ssx3_player_effect_process *);
int ssx3_player_spark_draw(struct ssx3_player_spark *,const struct ssx3_player_spark_tuning *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_menu_particle_modes *);
int ssx3_player_spark_curve_draw(const struct ssx3_particle_curve *,struct ssx3_renderer *,struct ssx3_command_banks *);
/* 139F30 destroys emitter, data, then the separately allocated curve. */
int ssx3_player_spark_close(struct ssx3_player_spark *);
#endif
