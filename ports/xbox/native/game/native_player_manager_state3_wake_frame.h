#ifndef SSX3_NATIVE_PLAYER_MANAGER_STATE3_WAKE_FRAME_H
#define SSX3_NATIVE_PLAYER_MANAGER_STATE3_WAKE_FRAME_H
struct ssx3_player_manager;
/* Through both actual 13EB20 children, not the complete Manager frame. */
int ssx3_player_manager_state3_through_wake(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_through_wake_abort(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_through_wake_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
