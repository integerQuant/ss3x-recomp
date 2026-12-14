#ifndef SSX3_NATIVE_PLAYER_MANAGER_EMPTY_H
#define SSX3_NATIVE_PLAYER_MANAGER_EMPTY_H
#include "audio/process/sound_cancel_outcome.h"
struct ssx3_player_manager;
struct ssx3_player_reset_services;
struct ssx3_animation_runtime;
struct ssx3_native_file_channel;
struct ssx3_player_lifecycle_inputs;struct ssx3_native_game_action_owner;
/* 13860 including its zero-participant 139C0 operation. Inputs are the
 * retained service, animation and file owners, not simulated readiness. */
int ssx3_player_manager_initialize_empty(struct ssx3_player_manager *,
 const struct ssx3_player_reset_services *,struct ssx3_animation_runtime *,
 struct ssx3_native_file_channel *,const int *priority);
/* 13860/139C0 normal input path. The caller retains these genuine parents until
 * completion or cancel. Step advances actual loading once and returns ready=0
 * while the real file/render services progress; it creates no frames/events.
 * Replay binding refuses before mutation. Native errors latch until cancel. */
int ssx3_player_manager_begin_populated(struct ssx3_player_manager *,
 const struct ssx3_player_reset_services *,const struct ssx3_player_lifecycle_inputs *,
 struct ssx3_native_game_action_owner *,struct ssx3_animation_runtime *,
 struct ssx3_native_file_channel *,const int *priority);
int ssx3_player_manager_step_populated(struct ssx3_player_manager *,int *ready);
int ssx3_player_manager_cancel_populated(struct ssx3_player_manager *);
/* 11E90 with no active Player, Focus or Danger entries. Nonempty frame
 * consumers retain their separate admission boundary. */
int ssx3_player_manager_frame_empty(struct ssx3_player_manager *,const struct ssx3_player_reset_services *);
/* 132C0: release the actual manager animation source before manager close. */
int ssx3_player_manager_shutdown_initialization(struct ssx3_player_manager *,struct ssx3_native_file_channel *);
int ssx3_player_manager_close_initialization(struct ssx3_player_manager *,struct ssx3_native_file_channel *);
int ssx3_player_manager_cancel_populated_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_shutdown_initialization_continue(struct ssx3_player_manager *,struct ssx3_native_file_channel *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_close_initialization_continue(struct ssx3_player_manager *,struct ssx3_native_file_channel *,struct ssx3_sound_cancel_outcome *);
#endif
