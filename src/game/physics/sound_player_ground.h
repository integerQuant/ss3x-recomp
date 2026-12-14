#ifndef SSX3_NATIVE_SOUND_PLAYER_GROUND_H
#define SSX3_NATIVE_SOUND_PLAYER_GROUND_H
struct ssx3_player;struct ssx3_player_reset_services;
/* 1134A0: real positional ground impact cue and 111A30 queue. */
int ssx3_sound_player_ground_impact(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
