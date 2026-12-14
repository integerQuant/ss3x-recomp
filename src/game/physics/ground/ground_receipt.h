#ifndef SSX3_NATIVE_PLAYER_GROUND_RECEIPT_H
#define SSX3_NATIVE_PLAYER_GROUND_RECEIPT_H
#include <stdint.h>
struct ssx3_player;
struct ssx3_player_manager;
struct ssx3_player_ground_receipt {
 struct ssx3_player *player;
 const void *owner;
 uint64_t generation,epoch;
 uint32_t tick,choice;
 int error;
 unsigned active,complete,has_choice;
};
void ssx3_player_ground_receipts_clear(struct ssx3_player_manager *);
#endif
