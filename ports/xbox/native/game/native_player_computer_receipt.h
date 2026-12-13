#ifndef SSX3_NATIVE_PLAYER_COMPUTER_RECEIPT_H
#define SSX3_NATIVE_PLAYER_COMPUTER_RECEIPT_H
#include <stdint.h>
struct ssx3_player;
struct ssx3_player_manager;
struct ssx3_player_reset_services;
struct ssx3_player_track_path;
struct ssx3_replay_input_record;
struct ssx3_player_computer_intent {
 uint8_t buttons[8];
 int8_t axes[4];
 int16_t selection;
 int8_t direction;
};
struct ssx3_player_computer_receipt {
 struct ssx3_player *player;
 const void *owner;
 uint64_t generation,epoch;
 uint32_t tick;
 int32_t submode;
 int error;
 unsigned active,complete,mode4_decisions,mode0_jump_consumed,mode0_shove_consumed;
 float mode4_axis[2];
 unsigned mode0_turn_valid;const struct ssx3_player_track_path *mode0_turn_path;
 float mode0_turn_begin,mode0_turn_end;int32_t mode0_turn_value;
 unsigned mode7_decision;float mode7_begin,mode7_end,mode7_axis[2];
 int32_t mode7_value;uint8_t mode7_flags[5];
 struct ssx3_player_computer_intent intent;
};
int ssx3_player_computer_intent_decode(int32_t,const struct ssx3_replay_input_record *,struct ssx3_player_computer_intent *);
int ssx3_player_computer_intent_encode(int32_t,const struct ssx3_player_computer_intent *,struct ssx3_replay_input_record *);
void ssx3_player_computer_shove_consumed(struct ssx3_player *,const struct ssx3_player_reset_services *);
void ssx3_player_computer_jump_consumed(struct ssx3_player *,const struct ssx3_player_reset_services *);
void ssx3_player_computer_receipts_clear(struct ssx3_player_manager *);
#endif
