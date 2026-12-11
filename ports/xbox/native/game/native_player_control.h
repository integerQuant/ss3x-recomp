#ifndef SSX3_NATIVE_PLAYER_CONTROL_H
#define SSX3_NATIVE_PLAYER_CONTROL_H
#include <stdint.h>
struct ssx3_player;struct ssx3_player_process;struct ssx3_player_reset_services;struct ssx3_player_step_time;
/*2C7C0/2C8D0/2C950 write the actual Player motion channels. They do not
 * admit the enclosing ground-input consumer or stand in for a Physics frame. */
void ssx3_player_control_steer_channel(struct ssx3_player *,const struct ssx3_player_process *,float);
void ssx3_player_control_channel_29c(struct ssx3_player *,const struct ssx3_player_process *,float);
void ssx3_player_control_pose_channels(struct ssx3_player *,const struct ssx3_player_process *,float,float);
/*2CBC0: actual press event, authored boost level, Sound begin/empty/end and
 * fixed-step drain. The input caller retains any failure and must not replay it. */
int ssx3_player_control_boost(struct ssx3_player *,const struct ssx3_player_process *,int held,int pressed);
int ssx3_player_control_boost_step(struct ssx3_player *,const struct ssx3_player_process *,int held,int pressed,const struct ssx3_player_reset_services *);
int ssx3_player_control_boost_timed(struct ssx3_player *,const struct ssx3_player_process *,int held,int pressed,const struct ssx3_player_step_time *);
struct ssx3_character_process;struct ssx3_game_services_data;struct ssx3_surface_properties_cache;
struct ssx3_player_manager;struct ssx3_native_sound_context;
/*2EDC0 records a real pending reaction/time; it does not execute2DD80. */
int ssx3_player_queue_reaction(struct ssx3_player *,const struct ssx3_player_manager *,int32_t kind,float delay);
/*2F040: actual score contribution -> boost/Sound/reaction producers. */
int ssx3_player_control_score_gain(struct ssx3_player *,const struct ssx3_player_process *,
 const struct ssx3_character_process *,const struct ssx3_game_services_data *,
 const struct ssx3_player_manager *,struct ssx3_native_sound_context *,float amount,uint32_t mask);
/*36550: source-ordered stat/material/lean interpolation, boost tiers and
 * actual Player+350 publication. Does not admit a packet or Physics frame. */
int ssx3_player_control_speed_limit(struct ssx3_player *,const struct ssx3_player_process *,
 const struct ssx3_character_process *,const struct ssx3_game_services_data *,const struct ssx3_surface_properties_cache *);
#endif
