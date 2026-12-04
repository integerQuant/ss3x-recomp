#ifndef SSX3_NATIVE_PLAYER_MANAGER_STATE3_ANIMATION_H
#define SSX3_NATIVE_PLAYER_MANAGER_STATE3_ANIMATION_H
struct ssx3_player_manager;
/* Real 11E90 through both 22240 callbacks, after both 22140 callbacks. */
int ssx3_player_manager_state3_through_animation(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_through_animation_abort(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_through_animation_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
