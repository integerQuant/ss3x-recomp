#ifndef SSX3_NATIVE_PLAYER_SPRAY_INTERNAL_H
#define SSX3_NATIVE_PLAYER_SPRAY_INTERNAL_H
#include <stdint.h>
struct ssx3_player_spray;
struct ssx3_player;
struct ssx3_renderer;struct ssx3_surface_properties_cache;
int ssx3_player_spray_prepare(struct ssx3_player_spray *,const struct ssx3_player *,struct ssx3_renderer *,const struct ssx3_surface_properties_cache *);
struct ssx3_render_world;
struct ssx3_surface_properties;
struct ssx3_player_process;
struct ssx3_player_spray_tuning;
int ssx3_player_spray_writer7(struct ssx3_player_spray *,const struct ssx3_player *,const struct ssx3_surface_properties *,struct ssx3_render_world *,const struct ssx3_player_process *,const struct ssx3_player_spray_tuning *);
int ssx3_player_spray_writer12(struct ssx3_player_spray *,const struct ssx3_player *,const struct ssx3_surface_properties *,struct ssx3_render_world *,const struct ssx3_player_process *);
int ssx3_player_spray_writer3(struct ssx3_player_spray *,const struct ssx3_player *,const struct ssx3_surface_properties *,struct ssx3_render_world *,const struct ssx3_player_process *);
struct ssx3_game_splash_views;struct ssx3_splash_tuning;struct ssx3_animation_process;
struct ssx3_player_spray_tuning;
int ssx3_player_spray_writer4(struct ssx3_player_spray *,const struct ssx3_player *,const struct ssx3_animation_process *,struct ssx3_render_world *,const struct ssx3_player_spray_tuning *);
int ssx3_player_spray_writer56(struct ssx3_player_spray *,const struct ssx3_player *,const struct ssx3_surface_properties *,struct ssx3_render_world *,const struct ssx3_game_splash_views *,const struct ssx3_splash_tuning *,const struct ssx3_player_spray_tuning *);
int ssx3_player_spray_writer8(struct ssx3_player_spray *,const struct ssx3_player *,const struct ssx3_surface_properties *,struct ssx3_render_world *);
int ssx3_player_spray_writer0(struct ssx3_player_spray *,const struct ssx3_player *,const struct ssx3_surface_properties *,struct ssx3_render_world *);
void ssx3_player_spray_scatter(const struct ssx3_player_spray *,struct ssx3_render_world *,float [4]);
struct ssx3_player_spray_tuning;
int ssx3_player_spray_writer9(struct ssx3_player_spray *,const struct ssx3_player *,const struct ssx3_player_spray_tuning *);
int ssx3_player_spray_bind_bones(struct ssx3_player_spray *,const struct ssx3_player *);
void ssx3_player_spray_select_emitters(struct ssx3_player_spray *,int32_t,int);
#endif
