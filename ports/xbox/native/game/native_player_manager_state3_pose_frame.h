#ifndef SSX3_NATIVE_PLAYER_MANAGER_STATE3_POSE_FRAME_H
#define SSX3_NATIVE_PLAYER_MANAGER_STATE3_POSE_FRAME_H
struct ssx3_player_manager;
/* 11E90 through both 1F390, 1F3A0 24CC0, 1F3C0 and 1F430 calls. This is a component,
 * not a completed Manager frame: it does not increment the Manager clock. */
int ssx3_player_manager_state3_through_pose(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_through_pose_abort(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_through_pose_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
