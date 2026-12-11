#ifndef SSX3_NATIVE_PLAYER_COMPUTER_RECEIPT_H
#define SSX3_NATIVE_PLAYER_COMPUTER_RECEIPT_H
#include <stdint.h>
struct ssx3_player;
struct ssx3_player_manager;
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
 unsigned active,complete;
 struct ssx3_player_computer_intent intent;
};
int ssx3_player_computer_intent_decode(int32_t,const struct ssx3_replay_input_record *,struct ssx3_player_computer_intent *);
int ssx3_player_computer_intent_encode(int32_t,const struct ssx3_player_computer_intent *,struct ssx3_replay_input_record *);
void ssx3_player_computer_receipts_clear(struct ssx3_player_manager *);
#endif
