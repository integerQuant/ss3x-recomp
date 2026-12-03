#ifndef SSX3_NATIVE_PLAYER_SCRIPT_ANIMATION_EVENT_H
#define SSX3_NATIVE_PLAYER_SCRIPT_ANIMATION_EVENT_H
#include <stdint.h>
struct ssx3_player_script;struct ssx3_native_script_event_item;
struct ssx3_animation_process;struct ssx3_game_mode_selection;
struct ssx3_menu_animation_catalog;struct ssx3_game_random;
/* 25091..25302: the actual due animation event and its admitted metadata. */
int ssx3_player_script_start_animation_event(struct ssx3_player_script *,
 const struct ssx3_native_script_event_item *,struct ssx3_animation_process *,
 const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,const struct ssx3_game_mode_selection *,const float identity[8],const float origin[4],
 const float zero[4],const float axis[4],const float refinement[4],const float half[4]);
#endif
