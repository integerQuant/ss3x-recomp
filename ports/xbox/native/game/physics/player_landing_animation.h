#ifndef SSX3_NATIVE_PLAYER_LANDING_ANIMATION_H
#define SSX3_NATIVE_PLAYER_LANDING_ANIMATION_H
struct ssx3_player;struct ssx3_player_reset_services;
/* 3B170 uses the original landing class and previous submode 4/5 flag. */
int ssx3_player_landing_animation(struct ssx3_player *,const struct ssx3_player_reset_services *,int previous_four_or_five);
#endif
