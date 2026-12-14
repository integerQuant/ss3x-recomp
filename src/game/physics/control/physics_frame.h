#ifndef SSX3_NATIVE_PLAYER_PHYSICS_FRAME_H
#define SSX3_NATIVE_PLAYER_PHYSICS_FRAME_H
struct ssx3_player;struct ssx3_player_reset_services;
/* Bounded 2FE50 / 2FEC0 dispatch. Modes without their complete backing
 * refuse at their actual admission boundary; outer Player scheduling is
 * still a separate owner. */
int ssx3_player_physics_first_phase(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_physics_second_phase(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
