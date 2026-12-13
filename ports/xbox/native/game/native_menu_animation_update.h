#ifndef SSX3_NATIVE_MENU_ANIMATION_UPDATE_H
#define SSX3_NATIVE_MENU_ANIMATION_UPDATE_H
#include "native_animation_process.h"
struct ssx3_menu_animation_catalog;struct ssx3_game_random;struct ssx3_player;
int ssx3_menu_animation_update(struct ssx3_menu_animation_owner *,
 struct ssx3_animation_process *,const struct ssx3_menu_animation_catalog *,
 struct ssx3_game_random *,uint32_t,const float identity[8],float elapsed);
/*1F0B0 RiderAnim: update kinds0/2/4/12, completion0 and27650's genuine
 * completion4->selection5 fade. Authored sound uses the actual Player loan. */
int ssx3_player_animation_update_timed(struct ssx3_menu_animation_owner *,
 struct ssx3_animation_process *,const struct ssx3_menu_animation_catalog *,
 struct ssx3_game_random *,uint32_t,int,float,float,
 const float identity[8],const struct ssx3_player *);
int ssx3_player_animation_update(struct ssx3_menu_animation_owner *,
 struct ssx3_animation_process *,const struct ssx3_menu_animation_catalog *,
 struct ssx3_game_random *,uint32_t character_mask,int filter,float elapsed,
 const float identity[8],const struct ssx3_player *);
#endif
