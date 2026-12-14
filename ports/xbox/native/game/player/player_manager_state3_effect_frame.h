#ifndef SSX3_NATIVE_PLAYER_MANAGER_STATE3_EFFECT_FRAME_H
#define SSX3_NATIVE_PLAYER_MANAGER_STATE3_EFFECT_FRAME_H
struct ssx3_player_manager;
/* Through both 224C0 callbacks, not the enclosing Manager frame. */
int ssx3_player_manager_state3_through_effects(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_through_effects_abort(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_through_effects_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
