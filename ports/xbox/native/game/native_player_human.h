#ifndef SSX3_NATIVE_PLAYER_HUMAN_H
#define SSX3_NATIVE_PLAYER_HUMAN_H
#include "native_player_owner.h"
#include "native_replay_input_history.h"
#include "native_input_delivery.h"
/* 1CC30's real Human Player extends the common Player. Human/AI creation
 * and publication remain separate real manager operations. */
struct ssx3_player_human {
 struct ssx3_player player;
 struct ssx3_replay_input_history *replay_input_owner;
 struct ssx3_replay_input_channel *replay_input;
 struct ssx3_native_input_delivery input_delivery;
 float maximum_measurement,current_measurement;
};
/* Shared Player virtual 23DA0 used by both concrete classes. */
int ssx3_player_common_apply_impulse(struct ssx3_player *,const struct ssx3_player_reset_services *,const float [4]);
/* 1CC30's two Human-owned value stores, after real base construction. */
int ssx3_player_human_initialize_measurements(struct ssx3_player_human *);
/* The Human virtual +3C resolves through 11710 to 1BCE0. */
void ssx3_player_human_reset_measurements(struct ssx3_player_human *);
/* The Human's other real virtual consumers are 1BCF0 and 1BD20. */
void ssx3_player_human_observe_maximum(struct ssx3_player_human *,float);
void ssx3_player_human_set_measurement(struct ssx3_player_human *,float);
/* Actual1CC30 final EE390 acquisition and1CE30 initial EEBF0 retirement.
 * The real Replay constructor supplies this owner before Player construction. */
int ssx3_player_human_acquire_replay_input(struct ssx3_player_human *,struct ssx3_replay_input_history *);
int ssx3_player_human_release_replay_input(struct ssx3_player_human *);
int ssx3_player_human_update_vibration(struct ssx3_player_human *,struct ssx3_native_gameplay_state *);
#endif
