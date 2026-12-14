#include "scripts/player/target.h"
#include "player/manager/manager.h"
#include "player/manager/selection.h"
#include "player/state/owner.h"
#include "scripts/runtime/script_scope.h"
#include "scripts/runtime/script_program_asset.h"
#include <errno.h>

int ssx3_player_script_target(const struct ssx3_player_manager *m,const int32_t roles[3],
 int32_t selector,struct ssx3_player **out)
{
 if(!m||!out)return EINVAL;
 *out=0;
 if(selector<0||selector>20)return 0;
 if(selector<3){
  if(!roles)return EINVAL;
  int32_t index=roles[selector];if(index<0)return 0;
  if(index>=m->player_count||index>=6)return ERANGE;
  *out=m->players[index];return 0;
 }
 if(selector<5){
  int32_t i=selector-3;if(i>=m->human_count)return 0;
  if(i>=2)return ERANGE;*out=m->humans[i];return 0;
 }
 if(selector<15){
  int32_t n=selector<10?selector-5:selector-10;
  int32_t first=selector<10?m->computer_count:m->computer_actor_count;
  int32_t second=selector<10?m->computer_actor_count:m->computer_count;
  if(first<0||second<0||first>5||second>5)return ERANGE;
  if(n>=first+second)return 0;
  struct ssx3_player *r;
  if(n<first)r=selector<10?m->computers[n]:m->computer_actors[n];
  else r=selector<10?m->computer_actors[n-first]:m->computers[n-first];
  *out=r;
  return 0;
 }
 int32_t i=selector-15;if(i>=m->player_count)return 0;
 if(i>=6)return ERANGE;*out=m->players[i];return 0;
}
int ssx3_player_script_target_matches(const struct ssx3_player_manager *m,const int32_t roles[3],
 int32_t selector,const struct ssx3_player *player,int *matches)
{
 if(!matches)return EINVAL;
 *matches=0;if(selector==0){*matches=1;return 0;}
 if(selector<1||selector>21)return 0;
 if(!m)return EINVAL;
 struct ssx3_player *resolved;int error=ssx3_player_script_target(m,roles,selector-1,&resolved);
 if(error)return error;*matches=resolved==player;return 0;
}
int ssx3_player_script_accept(const struct ssx3_player *p,const struct ssx3_character_process *characters,
 const struct ssx3_game_services_data *data,const struct ssx3_player_manager *manager,const int32_t roles[3],
 const struct ssx3_native_script_scope *scope,uint32_t command,int *accepted)
{
 if(!p||!scope||!accepted)return EINVAL;
 *accepted=0;
 if(command!=5||p->load_state!=7)return 0;
 if(!scope->command||p->selection_index<0)return EINVAL;
 int32_t character;int error=ssx3_player_manager_character(characters,data,(unsigned)p->selection_index,&character);
 if(error)return error;
 if(character<0||character>=10)return ERANGE;
 const struct ssx3_script_rider_metadata *r=&scope->command->rider;
 /* 2D9994 is the ten-entry actual rider-bit table; a signed metadata
  * halfword is sign-extended before the original bitwise intersection. */
 if(r->player_mask && !((uint32_t)(int32_t)r->player_mask & (UINT32_C(1)<<(unsigned)character)))return 0;
 return ssx3_player_script_target_matches(manager,roles,(int32_t)r->target,p,accepted);
}
