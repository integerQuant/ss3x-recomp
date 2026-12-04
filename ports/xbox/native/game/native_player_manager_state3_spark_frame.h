#ifndef SSX3_NATIVE_PLAYER_MANAGER_STATE3_SPARK_FRAME_H
#define SSX3_NATIVE_PLAYER_MANAGER_STATE3_SPARK_FRAME_H
struct ssx3_player_manager;
/* Through both real 13A220 calls, bounded to the backed mode3 branch. */
int ssx3_player_manager_state3_through_spark(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_through_spark_abort(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_through_spark_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
