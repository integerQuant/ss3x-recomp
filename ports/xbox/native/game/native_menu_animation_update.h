#ifndef SSX3_NATIVE_MENU_ANIMATION_UPDATE_H
#define SSX3_NATIVE_MENU_ANIMATION_UPDATE_H
#include "native_animation_process.h"
/* 20E4F0/20E2E0 for the actual mode-2, removal-handler-zero actor path.
 * Unsupported metadata handlers decline before mutating any node. */
int ssx3_menu_animation_update(struct ssx3_menu_animation_owner *,
 struct ssx3_animation_process *,float elapsed);
struct ssx3_menu_animation_catalog;struct ssx3_game_random;struct ssx3_player;
/*1F0B0 RiderAnim: update kinds0/2/4/12, completion0 and27650's genuine
 * completion4->selection5 fade. Authored sound uses the actual Player loan. */
int ssx3_player_animation_update(struct ssx3_menu_animation_owner *,
 struct ssx3_animation_process *,const struct ssx3_menu_animation_catalog *,
 struct ssx3_game_random *,uint32_t character_mask,int filter,float elapsed,
 const float identity[8],const struct ssx3_player *);
#endif
