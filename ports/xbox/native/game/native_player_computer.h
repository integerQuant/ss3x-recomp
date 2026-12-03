#ifndef SSX3_NATIVE_PLAYER_COMPUTER_H
#define SSX3_NATIVE_PLAYER_COMPUTER_H
#include "native_player_owner.h"
#include "native_player_process.h"
struct ssx3_render_world;
struct ssx3_native_game_process_context;
struct ssx3_character_process;
struct ssx3_game_services_owner;
/* Concrete 19E80 allocation, independent of Human and its Replay channel. */
struct ssx3_player_computer {
 struct ssx3_player player;
 float value_e74,value_e78,value_e7c;
 uint16_t value_e80;uint8_t flag_e82,flag_e83;
 int32_t action_e84;
 uint8_t flags_e88_e8e[7];
 float value_e90,value_e94,value_e98,value_e9c,value_ea0;
 float vector_eb0[4],vector_ec0[4];
 int32_t value_ea4; /* 15C50 uses -1 as a signed sentinel. */
 float value_e70;int32_t value_ed4,value_ed8;
 int32_t value_ed0;
 ssx3_player_computer_input_stage input_stage_fa8; /* actual typed 15C50 and Source stage transitions. */
 uint32_t samples_edc[15],samples_f18[15],samples_f54[15];
 uint16_t value_f96;
 float value_f90; /* 19050 Source action timer. */
 uint8_t value_f94;
};
int ssx3_player_computer_tune(struct ssx3_player_computer *,struct ssx3_native_game_process_context *,struct ssx3_character_process *,struct ssx3_game_services_owner *);
int ssx3_player_computer_initialize(struct ssx3_player_computer *,int,struct ssx3_native_game_process_context *,struct ssx3_character_process *,struct ssx3_game_services_owner *);
#endif
