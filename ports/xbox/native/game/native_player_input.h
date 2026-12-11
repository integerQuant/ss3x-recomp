#ifndef SSX3_NATIVE_PLAYER_INPUT_H
#define SSX3_NATIVE_PLAYER_INPUT_H
#include "native_replay_input_history.h"
struct ssx3_native_ui_controller;
struct ssx3_player_human;
struct ssx3_native_decoded_input;
struct ssx3_native_decoded_loan;
struct ssx3_player;
/* 1C380's actual Physics-submode-dependent action evaluation and packet
 * encoding. These two words are meaningful game data, not runtime pointers.
 * The low12 bits remain clear until Replay stores a repetition count. */
int ssx3_player_input_encode(const struct ssx3_native_ui_controller *,int32_t submode,
 struct ssx3_replay_input_record *);
/* The real Human joins its live binding, embedded Physics submode and its
 * acquired Replay channel. This does not run the enclosing Player update. */
int ssx3_player_human_encode_decoded(struct ssx3_player_human *,const struct ssx3_native_decoded_input *,const struct ssx3_native_decoded_loan *,struct ssx3_replay_input_record *);
int ssx3_player_human_read_input(struct ssx3_player_human *,struct ssx3_replay_input_record *);
/* Actual class virtual: no input-class substitution for unfinished AI. */
int ssx3_player_read_input(struct ssx3_player *,struct ssx3_replay_input_record *);
/* Signed six-bit packet field, original float store after division by31. */
float ssx3_player_input_axis6(uint32_t word,unsigned shift);
#endif
