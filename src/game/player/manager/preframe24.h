#ifndef SSX3_NATIVE_PLAYER_MANAGER_PREFRAME24_H
#define SSX3_NATIVE_PLAYER_MANAGER_PREFRAME24_H
struct ssx3_player_manager;
/* Actual 11E90 ordered 15440/14400 and both 24BA0 calls, bounded to two
 * loaded Humans in State3 and the real clear-33A548 branch. No following
 * Player/input/physics callbacks or Manager tick are run here. */
int ssx3_player_manager_state3_preframe24(struct ssx3_player_manager *,int *completed);
/* Fatal native unwind preserves all completed Source changes and releases
 * only the retained continuation. */
int ssx3_player_manager_state3_preframe24_abort(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_preframe24_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
