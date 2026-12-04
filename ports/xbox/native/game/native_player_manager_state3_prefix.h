#ifndef SSX3_NATIVE_PLAYER_MANAGER_STATE3_PREFIX_H
#define SSX3_NATIVE_PLAYER_MANAGER_STATE3_PREFIX_H
struct ssx3_player_manager;
/* 11E90's actual ordered 15440 and 14400 prefix. Caller is responsible for
 * invoking it at a real Manager frame point. It does not run Player callbacks,
 * Focus/Danger, increment the tick, or claim the whole 11E90 frame. */
int ssx3_player_manager_state3_prefix(struct ssx3_player_manager *,int *completed);
/* Native fatal unwind retains already-published Source changes. */
int ssx3_player_manager_state3_prefix_abort(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_prefix_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
