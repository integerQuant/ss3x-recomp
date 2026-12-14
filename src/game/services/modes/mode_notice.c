#include "services/modes/mode_notice.h"
#include "frontend/riders/character_settings.h"
#include "services/numeric/game_random.h"
#include "gameplay/awards/notices.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/first_state_context.h"
#include <errno.h>
#include <string.h>
/* Authored descriptor modes/groups reconstructed by executing original
 * 21DCA0 with its name-hash call stubbed in an offline 32-bit fixture.
 * Zero means direct supplied payload; other values select A0790 RNG type. */
static const uint8_t random_kind[256]={
 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
 0,0,0,0,0,5,5,5,5,5,5,5,5,5,5,5,
 5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
 5,5,5,3,3,3,3,3,3,3,3,3,3,3,3,3,
 3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,
 4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
 4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
 4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
 4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
 4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
 4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,0,
 0,0,0,0,0,0,0,8,8,8,8,8,8,8,8,8
};
int ssx3_mode_notice_enqueue(struct ssx3_character_settings *o,struct ssx3_game_random *rng,
 struct ssx3_ui_engine *ui,uint32_t id,uint8_t payload)
{
 if(!o||!rng||id>=256||o->result_enabled>25)return EINVAL;
 if(o->result_enabled==25){
  memmove(&o->challenges[0],&o->challenges[1],24*sizeof o->challenges[0]);
  o->challenge_flags=(o->challenge_flags&0xfe000000u)|((o->challenge_flags>>1)&0x00ffffffu);--o->result_enabled;
 }
 switch(random_kind[id]){
 case 3:case 4:payload=(uint8_t)(ssx3_game_random_next(rng)%10);break;
 case 5:payload=(uint8_t)(ssx3_game_random_next(rng)%11);break;
 case 8:payload=(uint8_t)(ssx3_game_random_next(rng)&3);break;
 default:break;
 }
 unsigned n=o->result_enabled;o->challenges[n].value=id;
 o->challenges[n].retained=(o->challenges[n].retained&0xffffff00u)|payload;
 o->challenge_flags&=~(UINT32_C(1)<<n);
 if(ui){struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(ui,ssx3_ui_name_id("hud"));
  if(hud){int e=ssx3_rider_notice_hud_event(hud,8,0);if(e)return e;}}
 ++o->result_enabled;return 0;
}

/* A08C0 removes every queued entry from an original descriptor group. */
static const uint8_t descriptor_group[256]={
 1,1,1,1,1,1,2,2,2,2,2,2,3,3,3,3,
 3,3,4,4,4,4,4,4,5,5,5,5,5,5,6,6,
 6,6,6,6,7,7,7,7,7,7,7,7,7,7,7,8,
 8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,
 9,9,9,9,9,9,9,10,10,10,10,10,10,11,11,11,
 11,11,11,11,11,12,12,12,13,13,13,14,14,14,15,15,
 15,16,16,16,17,17,17,18,18,18,19,19,19,20,20,20,
 21,21,21,22,22,22,22,23,23,23,23,24,24,24,24,25,
 25,25,25,26,26,26,26,27,27,27,27,28,28,28,28,28,
 28,28,28,28,28,28,28,28,28,28,28,29,29,29,29,29,
 29,29,29,29,29,29,29,29,29,29,29,30,30,30,30,30,
 30,30,30,30,30,30,30,30,30,30,30,31,31,31,31,31,
 31,31,31,31,31,31,31,31,31,31,31,32,32,32,32,32,
 32,32,32,32,32,32,32,32,32,32,32,33,33,33,33,33,
 33,33,33,33,33,33,33,33,33,33,33,34,34,35,35,36,
 36,37,37,38,38,39,39,52,53,54,55,56,57,58,59,60
};
int ssx3_mode_notice_remove_group(struct ssx3_character_settings *o,unsigned group)
{
 if(!o||o->result_enabled>25)return EINVAL;
 unsigned i=0,visited=0;while(visited<o->result_enabled){
  unsigned id=o->challenges[i].value;if(id>=256)return ERANGE;
  if(descriptor_group[id]!=group){++i;++visited;continue;}
  unsigned count=o->result_enabled;
  for(unsigned j=i;j+1<count;j++){
   o->challenges[j]=o->challenges[j+1];
   uint32_t bit=UINT32_C(1)<<j;
   if(o->challenge_flags&(bit<<1))o->challenge_flags|=bit;else o->challenge_flags&=~bit;
  }
  --o->result_enabled;++visited;
 }
 return 0;
}
