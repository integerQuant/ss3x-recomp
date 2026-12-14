#include "player/physics/computer_receipt.h"
#include "replay/replay_input_history.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
#define FIELD(s,w) (((UINT32_C(1)<<(w))-1u)<<(s))
int ssx3_test_computer_intent(void)
{
 static const struct ssx3_replay_input_record references[15]={
  {FIELD(12,8)|FIELD(20,6)|FIELD(26,6),FIELD(0,6)|FIELD(6,6)},
  {FIELD(12,6)|FIELD(18,6)|FIELD(24,6),FIELD(0,6)|FIELD(6,6)},
  {FIELD(12,3)|FIELD(15,6)|FIELD(21,6),FIELD(0,6)|FIELD(6,6)},
  {FIELD(12,3)|FIELD(15,6)|FIELD(21,6),0},
  {FIELD(12,4)|FIELD(16,8)|FIELD(24,6),FIELD(0,6)},
  {FIELD(12,4)|FIELD(16,8)|FIELD(24,6),FIELD(0,6)|FIELD(6,6)|FIELD(12,6)|FIELD(18,2)},
  {FIELD(12,6),0},
  {FIELD(12,5)|FIELD(17,8)|FIELD(25,6),FIELD(0,6)|FIELD(6,6)},
  {FIELD(12,2),0},{0,0},{FIELD(12,6),0},{FIELD(12,2)|FIELD(14,6),0},
  {FIELD(12,3)|FIELD(15,8)|FIELD(23,6),0},{0,0},{0,0}
 };
 struct ssx3_player_computer_intent intent,unchanged_intent;struct ssx3_replay_input_record packet,unchanged_packet;
 for(int32_t mode=0;mode<15;mode++){
  memset(&intent,0xa5,sizeof intent);
  if(ssx3_player_computer_intent_decode(mode,&references[mode],&intent))return 0;
  if(ssx3_player_computer_intent_encode(mode,&intent,&packet)||memcmp(&packet,&references[mode],sizeof packet))return 0;
 }
 for(int axis=-32;axis<=31;axis++){
  memset(&intent,0,sizeof intent);intent.axes[0]=(int8_t)axis;
  if(ssx3_player_computer_intent_encode(6,&intent,&packet))return 0;
  if(packet.first!=((uint32_t)axis&63u)<<12||packet.second)return 0;
  memset(&intent,0,sizeof intent);if(ssx3_player_computer_intent_decode(6,&packet,&intent)||intent.axes[0]!=axis)return 0;
 }
 for(int selection=-128;selection<=127;selection++){
  memset(&intent,0,sizeof intent);intent.selection=(int16_t)selection;
  if(ssx3_player_computer_intent_encode(4,&intent,&packet)||packet.first!=((uint32_t)selection&255u)<<16||packet.second)return 0;
  memset(&intent,0,sizeof intent);if(ssx3_player_computer_intent_decode(4,&packet,&intent)||intent.selection!=selection)return 0;
 }
 for(int direction=-2;direction<=1;direction++){
  memset(&intent,0,sizeof intent);intent.direction=(int8_t)direction;
  if(ssx3_player_computer_intent_encode(5,&intent,&packet)||packet.second!=((uint32_t)direction&3u)<<18||packet.first)return 0;
  memset(&intent,0,sizeof intent);if(ssx3_player_computer_intent_decode(5,&packet,&intent)||intent.direction!=direction)return 0;
 }
 memset(&intent,0x5a,sizeof intent);memcpy(&unchanged_intent,&intent,sizeof intent);
 packet=(struct ssx3_replay_input_record){1,0};
 if(ssx3_player_computer_intent_decode(0,&packet,&intent)!=ENOTSUP||memcmp(&intent,&unchanged_intent,sizeof intent))return 0;
 packet=(struct ssx3_replay_input_record){0,UINT32_C(0x80000000)};
 if(ssx3_player_computer_intent_decode(0,&packet,&intent)!=ENOTSUP||memcmp(&intent,&unchanged_intent,sizeof intent))return 0;
 packet=(struct ssx3_replay_input_record){0,1};
 if(ssx3_player_computer_intent_decode(14,&packet,&intent)!=ENOTSUP||memcmp(&intent,&unchanged_intent,sizeof intent))return 0;
 if(ssx3_player_computer_intent_decode(-1,&packet,&intent)!=ENOTSUP||memcmp(&intent,&unchanged_intent,sizeof intent))return 0;
 unchanged_packet=(struct ssx3_replay_input_record){0x12345678u,0x9abcdef0u};
 memset(&intent,0,sizeof intent);intent.axes[0]=32;packet=unchanged_packet;
 if(ssx3_player_computer_intent_encode(6,&intent,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 intent.axes[0]=-33;packet=unchanged_packet;
 if(ssx3_player_computer_intent_encode(6,&intent,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 memset(&intent,0,sizeof intent);intent.buttons[0]=2;packet=unchanged_packet;
 if(ssx3_player_computer_intent_encode(0,&intent,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 memset(&intent,0,sizeof intent);intent.selection=128;packet=unchanged_packet;
 if(ssx3_player_computer_intent_encode(4,&intent,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 intent.selection=-129;packet=unchanged_packet;
 if(ssx3_player_computer_intent_encode(4,&intent,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 memset(&intent,0,sizeof intent);intent.direction=2;packet=unchanged_packet;
 if(ssx3_player_computer_intent_encode(5,&intent,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 intent.direction=-3;packet=unchanged_packet;
 if(ssx3_player_computer_intent_encode(5,&intent,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 memset(&intent,0,sizeof intent);intent.buttons[0]=1;packet=unchanged_packet;
 if(ssx3_player_computer_intent_encode(9,&intent,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 if(ssx3_player_computer_intent_encode(14,&intent,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 if(ssx3_player_computer_intent_encode(-1,&intent,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 memset(&intent,0,sizeof intent);
 if(ssx3_player_computer_intent_encode(-1,&intent,&packet)||packet.first||packet.second)return 0;
 if(ssx3_player_computer_intent_decode(-1,&packet,&intent))return 0;
 packet=unchanged_packet;
 if(ssx3_player_computer_intent_encode(0,NULL,&packet)!=EINVAL||memcmp(&packet,&unchanged_packet,sizeof packet))return 0;
 if(ssx3_player_computer_intent_encode(0,&intent,NULL)!=EINVAL)return 0;
 memcpy(&intent,&unchanged_intent,sizeof intent);
 if(ssx3_player_computer_intent_decode(0,NULL,&intent)!=EINVAL||memcmp(&intent,&unchanged_intent,sizeof intent))return 0;
 if(ssx3_player_computer_intent_decode(0,&packet,NULL)!=EINVAL)return 0;
 return 1;
}
#undef FIELD
