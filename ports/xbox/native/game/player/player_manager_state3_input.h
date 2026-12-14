#ifndef SSX3_NATIVE_PLAYER_MANAGER_STATE3_INPUT_H
#define SSX3_NATIVE_PLAYER_MANAGER_STATE3_INPUT_H
struct ssx3_player_manager;
/* Real 11E90 prefix through both Humans' 1F360/30900 callbacks. Each reads
 * its actual Human input/Replay owner once, in Source order, after both
 * 24BA0 callbacks. No later Player phase or Manager tick is represented. */
int ssx3_player_manager_state3_through_input(struct ssx3_player_manager *,int *completed);
/* Native fatal cleanup retains accepted input and prior Source effects. */
int ssx3_player_manager_state3_through_input_abort(struct ssx3_player_manager *);
/* Real prefix through both 22140 callbacks in the backed mode3/submode6
 * domain. The following 219B0/22240 and full frame remain separate. */
int ssx3_player_manager_state3_through_control(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_state3_through_control_abort(struct ssx3_player_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_through_input_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_state3_through_control_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
