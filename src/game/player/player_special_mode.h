#ifndef SSX3_NATIVE_PLAYER_SPECIAL_MODE_H
#define SSX3_NATIVE_PLAYER_SPECIAL_MODE_H
#include <stdint.h>
/* Actual process-lifetime 36944C and mutable nine-byte 301828 sequence. */
struct ssx3_player_special_process {int32_t cooldown;uint8_t sequence[9];};
struct ssx3_player_special_mode {int8_t state,index;uint8_t taps,flags;};
void ssx3_player_special_process_initialize(struct ssx3_player_special_process *);
void ssx3_player_special_reset(struct ssx3_player_special_mode *);
void ssx3_player_special_event(struct ssx3_player_special_mode *,int32_t);
/* Real input state machine 13FB90; called by 13FC70 after the process
 * countdown. Error retains all preceding source mutations. */
int ssx3_player_special_consume_events(struct ssx3_player_special_mode *,struct ssx3_player_special_process *);
struct ssx3_player;struct ssx3_game_mode_process;struct ssx3_game_services_owner;
/* 13FC70 operates on the actual Player and process-owned game services.
 * Vector inputs are the actual process 37E0B0/D0/C0 constants. */
int ssx3_player_special_update(struct ssx3_player_special_mode *,struct ssx3_player_special_process *,
 struct ssx3_player *,struct ssx3_game_mode_process *,struct ssx3_game_services_owner *,
 const float refinement[4],const float half[4],const float fallback[4],int *native_error);
#endif
