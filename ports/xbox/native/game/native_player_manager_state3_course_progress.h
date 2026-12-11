#ifndef SSX3_NATIVE_PLAYER_MANAGER_STATE3_COURSE_PROGRESS_H
#define SSX3_NATIVE_PLAYER_MANAGER_STATE3_COURSE_PROGRESS_H
struct ssx3_player_manager;
/* Both actual 24CD0 callbacks, in Player order, after the pose continuation.
 * completed means both callbacks returned. Award, path reselection and
 * finish branches retain their explicit native availability boundaries. */
int ssx3_player_manager_state3_course_progress_after_pose(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_course_progress_prefix(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_course_progress_abort(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_course_progress_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
