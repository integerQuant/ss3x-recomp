#include "services/modes/mode_notice.h"
#include "services/modes/mode_progress_notice.h"
#include "services/numeric/game_random.h"

/* Detached inboxes. Exercise every deletion position and every possible
 * single read bit without changing the loaded rider or the game's RNG. */
static int check_career_inbox(void)
{
 struct ssx3_character_settings box={0};
 const uint32_t reserved=UINT32_C(0xaa000000);
 for(unsigned count=1;count<=SSX3_INBOX_CAPACITY;count++){
  for(unsigned slot=0;slot<count;slot++)for(unsigned read=0;read<count;read++){
   box.result_enabled=(uint8_t)count;
   box.challenge_flags=reserved|(UINT32_C(1)<<read);
   for(unsigned i=0;i<count;i++)box.challenges[i]=(struct ssx3_character_pair){115,i};
   if(ssx3_mode_notice_remove_at(&box,slot)||box.result_enabled!=count-1)return EIO;
   uint32_t expected=reserved;
   if(read!=slot)expected|=UINT32_C(1)<<(read-(read>slot));
   if(box.challenge_flags!=expected)return EIO;
   for(unsigned i=0;i<count-1;i++)
    if(box.challenges[i].value!=115||box.challenges[i].retained!=i+(i>=slot))return EIO;
  }
 }
 /* Replace an invitation group interleaved with unrelated messages and
  * ending in adjacent matches, then remove every remaining outcome. */
 box.result_enabled=5;box.challenge_flags=reserved|14;
 const unsigned ids[]={115,0,116,1,2};
 for(unsigned i=0;i<5;i++)box.challenges[i]=(struct ssx3_character_pair){ids[i],i};
 if(ssx3_mode_notice_remove_group(&box,1)||box.result_enabled!=2||
    box.challenges[0].value!=115||box.challenges[1].value!=116||
    box.challenges[1].retained!=2||box.challenge_flags!=(reserved|2))return EIO;
 if(ssx3_mode_notice_remove_group(&box,22)||box.result_enabled||box.challenge_flags!=reserved)return EIO;
 if(ssx3_mode_notice_remove_at(&box,0)!=ERANGE)return EIO;
 struct ssx3_game_random rng;
 ssx3_game_random_seed(&rng,1);
 for(unsigned i=0;i<=SSX3_INBOX_CAPACITY;i++){
  if(i==SSX3_INBOX_CAPACITY)box.challenge_flags|=UINT32_C(1)<<(i-1);
  if(ssx3_mode_notice_enqueue(&box,&rng,NULL,0,(uint8_t)i))return EIO;
 }
 if(box.result_enabled!=SSX3_INBOX_CAPACITY||
    box.challenge_flags!=(reserved|(UINT32_C(1)<<(SSX3_INBOX_CAPACITY-2))))return EIO;
 for(unsigned i=0;i<SSX3_INBOX_CAPACITY;i++)if((uint8_t)box.challenges[i].retained!=i+1)return EIO;

 for(unsigned discipline=0;discipline<2;discipline++){
  struct ssx3_character_settings mapped={0},scores={0},inbox={0};
  for(int stage=0;stage<3;stage++){
   unsigned offset=3*discipline+(unsigned)stage;
   mapped.selection_flags=UINT32_C(7)<<(6+3*discipline);
   if(ssx3_mode_next_rival_invitation(&mapped,&scores,&inbox,discipline)!=-1)return EIO;
   mapped.selection_flags=UINT32_C(1)<<(6+offset);
   if(ssx3_mode_next_rival_invitation(&mapped,&scores,&inbox,discipline)!=(stage==2?-1:stage+1))return EIO;
   mapped.selection_flags=0;
   if(ssx3_mode_next_rival_invitation(&mapped,&scores,&inbox,discipline)!=stage)return EIO;
   inbox.result_flags[0]=UINT32_C(1)<<(1+offset);
   if(ssx3_mode_next_rival_invitation(&mapped,&scores,&inbox,discipline)!=(stage==2?-1:stage+1))return EIO;
   inbox.result_flags[0]=0;
   struct ssx3_character_score *score=ssx3_character_score_for_event(&scores,14+stage,4+(int)discipline);
   if(!score)return ENODATA;
   score->state=1;
  }
  if(ssx3_mode_next_rival_invitation(&mapped,&scores,&inbox,discipline)!=-1)return EIO;
 }
 return 0;
}
