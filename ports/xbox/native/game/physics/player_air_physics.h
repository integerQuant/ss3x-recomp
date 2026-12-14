#ifndef SSX3_NATIVE_PLAYER_AIR_PHYSICS_H
#define SSX3_NATIVE_PLAYER_AIR_PHYSICS_H
struct ssx3_player;struct ssx3_player_reset_services;
/*1F990: shared actual environment-setting impulse for mode 0 and mode 1. */
int ssx3_player_environment_impulse(struct ssx3_player *,const struct ssx3_player_reset_services *);
/* Complete mode-1 phase operations will be admitted only with their actual
 * input and collision owners; no whole Player frame is implied. */
int ssx3_player_air_physics_first(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_air_physics_second(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
