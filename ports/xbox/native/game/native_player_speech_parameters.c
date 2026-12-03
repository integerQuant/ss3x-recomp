#include "native_player_speech_parameters.h"
uint32_t ssx3_player_speech_character_mask(int32_t character,int32_t variant)
{
 static const uint16_t mask[10]={4,16,512,2,32,256,1,64,8,128};
 return variant==0&&(uint32_t)character<10?mask[character]:0;
}
uint32_t ssx3_player_speech_other_character_mask(int32_t character,int32_t variant)
{
 static const uint16_t mask[10]={4,16,512,2,32,256,1,128,8,64};
 return variant==0&&(uint32_t)character<10?mask[character]:0x1000;
}
uint32_t ssx3_player_speech_ranking_mask(int8_t session,int8_t category,int32_t course_id,int32_t player_rank,int32_t sorted_first)
{
 if(session!=2){
  static const uint16_t mask[10]={1,2,4,8,16,512,64,128,256,512};
  return (uint32_t)sorted_first<10?mask[sorted_first]:0;
 }
 if(!((uint32_t)course_id<=4||category==0||category==5))return player_rank!=0?2:1;
 static const uint16_t mask[5]={1,2,4,8,16};
 return (uint32_t)player_rank<5?mask[player_rank]:512;
}
