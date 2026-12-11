#ifndef SSX3_NATIVE_PLAYER_CAUSAL_INPUT_H
#define SSX3_NATIVE_PLAYER_CAUSAL_INPUT_H
#include <stdint.h>
struct ssx3_player_manager;struct ssx3_player;struct ssx3_native_ui_controller;
struct ssx3_player_causal_inputs;struct ssx3_sound_cancel_outcome;
struct ssx3_player_causal_status {int operation_error,cleanup_error;};
struct ssx3_player_causal_status ssx3_player_causal_inputs_status(const struct ssx3_player_causal_inputs *);
int ssx3_player_causal_inputs_prepare(struct ssx3_player_manager *,struct ssx3_player_causal_inputs **,uint64_t);
int ssx3_player_causal_inputs_release(struct ssx3_player_causal_inputs *);
int ssx3_player_causal_inputs_baseline(struct ssx3_player_manager *,struct ssx3_player_causal_inputs *);
int ssx3_player_causal_inputs_sync(struct ssx3_player_manager *,struct ssx3_player_causal_inputs *,uint64_t);
int ssx3_player_causal_inputs_commit(struct ssx3_player_manager *,struct ssx3_player_causal_inputs *);
int ssx3_player_causal_inputs_close(struct ssx3_player_causal_inputs **,struct ssx3_sound_cancel_outcome *,uint64_t *);
int ssx3_player_causal_input_view(struct ssx3_player_manager *,struct ssx3_player *,uint64_t,struct ssx3_native_ui_controller *);
int ssx3_player_causal_input_read(struct ssx3_player_manager *,struct ssx3_player *);
int ssx3_player_causal_inputs_quiescent(const struct ssx3_player_causal_inputs *,uint64_t);
#endif
