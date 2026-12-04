#ifndef SSX3_NATIVE_PLAYER_MANAGER_STATE3_POST_EFFECTS_H
#define SSX3_NATIVE_PLAYER_MANAGER_STATE3_POST_EFFECTS_H
#include "native_sound_cancel_outcome.h"
struct ssx3_player_manager;
/* 11E90 through both 25FF0 callbacks, in Player order. This operation does
 * not run Physics effect children, Focus/Danger frame or the Manager tick. */
int ssx3_player_manager_state3_through_sound_danger(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_through_sound_danger_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_state3_through_sound_danger_abort(struct ssx3_player_manager *);
#endif
