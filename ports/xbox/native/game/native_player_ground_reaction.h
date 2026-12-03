#ifndef SSX3_NATIVE_PLAYER_GROUND_REACTION_H
#define SSX3_NATIVE_PLAYER_GROUND_REACTION_H
struct ssx3_player;struct ssx3_player_reset_services;struct ssx3_player_process;
/* 2B240 uses the same embedded Physics+D0 owner entered by 1F0E0. */
int ssx3_player_ground_reaction(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_player_process *,int *found);
#endif
