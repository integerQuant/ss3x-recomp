#ifndef SSX3_NATIVE_PLAYER_PARTICLE_PRESENTATION_H
#define SSX3_NATIVE_PLAYER_PARTICLE_PRESENTATION_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_player;
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_game_texture;
struct ssx3_player_effects_process;
struct ssx3_menu_pose_snapshot;
struct ssx3_player_particle_sample;
struct ssx3_player_anger_view;
struct ssx3_player_spark;
struct ssx3_player_spark_tuning;
struct ssx3_menu_particle_modes;
enum ssx3_particle_pass { SSX3_PASS_SPARK,SSX3_PASS_ANGER,SSX3_PASS_SPRAY,SSX3_PASS_GLOW,SSX3_PASS_ATTACHED,SSX3_PASS_COUNT };
struct ssx3_particle_readers {
 struct ssx3_player_particle_sample *sample;
 struct ssx3_game_texture *textures[21*4+2*4+2];
 unsigned count;
};
int ssx3_particle_tracks_copy(float (*)[4],size_t,const float (*)[4],const float (*)[4],const float (*)[4],size_t,int32_t);
int ssx3_player_particle_capture(const struct ssx3_player *,const struct ssx3_player_effects_process *,
 struct ssx3_renderer *,struct ssx3_player_particle_sample **);
void ssx3_player_particle_release(struct ssx3_player_particle_sample **);
int ssx3_player_particle_acquire(struct ssx3_particle_readers *,struct ssx3_player_particle_sample *,struct ssx3_renderer *);
void ssx3_player_particle_drop(struct ssx3_particle_readers *);
int ssx3_player_particle_advance(struct ssx3_player *,enum ssx3_particle_pass,struct ssx3_renderer *,const struct ssx3_menu_particle_modes *);
int ssx3_player_particle_submit(const struct ssx3_particle_readers *,enum ssx3_particle_pass,unsigned,unsigned,
 const struct ssx3_menu_pose_snapshot *,struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_menu_particle_modes *);
int ssx3_player_spark_geometry(const struct ssx3_player_spark *,const struct ssx3_player_spark_tuning *,
 struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_player_anger_submit(const struct ssx3_player_anger_view *,const float *,struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
