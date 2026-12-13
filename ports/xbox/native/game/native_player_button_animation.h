#ifndef SSX3_NATIVE_PLAYER_BUTTON_ANIMATION_H
#define SSX3_NATIVE_PLAYER_BUTTON_ANIMATION_H
#include <stdint.h>
struct ssx3_player;struct ssx3_player_reset_services;
/*2E870: source button pair and actual category3/13 Rider transitions. */
int ssx3_player_update_button_animation_outcome(struct ssx3_player *,const struct ssx3_player_reset_services *,uint8_t,uint8_t,int *active,int *selected);
int ssx3_player_update_button_animation(struct ssx3_player *,const struct ssx3_player_reset_services *,uint8_t,uint8_t,int *active);
#endif
