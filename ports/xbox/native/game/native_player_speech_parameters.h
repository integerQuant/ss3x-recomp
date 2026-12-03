#ifndef SSX3_NATIVE_PLAYER_SPEECH_PARAMETERS_H
#define SSX3_NATIVE_PLAYER_SPEECH_PARAMETERS_H
#include <stdint.h>
/* Real 116430/1166F0 mappings, taking the current Player's values from the
 * actual kind-1 51D60/51DA0 selection service. */
uint32_t ssx3_player_speech_character_mask(int32_t character,int32_t variant);
uint32_t ssx3_player_speech_other_character_mask(int32_t character,int32_t variant);
/* 11A3F0/118F60. All arguments are the live selection/course/Player/ranking
 * owners at the call; sorted_first is the actual 33A578[0], not a default. */
uint32_t ssx3_player_speech_ranking_mask(int8_t session,int8_t category,int32_t course_id,int32_t player_rank,int32_t sorted_first);
#endif
