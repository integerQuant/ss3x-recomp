#include "grid/avalanche/owner.h"
#include "scripts/world/vm.h"
#include "scripts/world/process.h"
#include "grid/actors/script_actor_ops.h"
#include "services/process/game_process_context.h"
#include "grid/world/world.h"
#include "grid/objects/object.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/startup/owner.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "gameplay/session/owner.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
/* Native93 163D20 -> 157550: original 49 default cells and eight ordered
 * object registrations. Resolve selectors through the actual World owner. */
int ssx3_avalanche_script_define(struct ssx3_wscript_process *p,
 const struct ssx3_wscript_vm_argument *args,size_t count)
{
 if(!p||(!args&&count))return EINVAL;
 if(!p->actor_services||!p->actor_services->process||!p->actor_services->world)return ENODATA;
 uint32_t words[49]={0};
 for(unsigned i=1;i<=8;i++)words[i]=UINT32_MAX;
 for(unsigned i=17;i<=24;i++)words[i]=UINT32_C(0x41200000);
 for(unsigned i=33;i<=40;i++)words[i]=UINT32_C(0x40400000);
 for(unsigned i=41;i<=48;i++)words[i]=UINT32_C(0x3f800000);
 for(size_t i=0;i<count;i++){
  unsigned slot=args[i].slot;if(slot>=49)return ERANGE;
  uint32_t bits=args[i].value.value.bits;
  if(slot>=17&&args[i].value.type!=2){float value=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&value,4);}
  words[slot]=bits;
 }
 struct ssx3_grid_world *w=p->actor_services->world;
 for(unsigned i=0;i<8;i++){
  uint32_t key=words[1+i];if(key==UINT32_MAX)continue;
  unsigned category=(uint8_t)key;size_t index=key>>8;
  struct ssx3_world_resource_collection *c=category==255?w->shared:
   category<w->category_count?w->categories[category]:NULL;
  struct ssx3_grid_object *object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
  if(!object)return ENODATA; /* Source dereferences the resolved object. */
  float duration,fade_in,fade_out;
  memcpy(&duration,&words[17+i],4);memcpy(&fade_in,&words[25+i],4);memcpy(&fade_out,&words[33+i],4);
  int e=ssx3_avalanche_register_definition(&p->actor_services->process->avalanche,words[0],object,
   duration,fade_in,fade_out,(int32_t)words[41+i],(int32_t)words[9+i]);if(e)return e;
 }
 return 0;
}

/* Native94 159560 leaves the script's default return intact. The process
 * loading byte is tested before calling 1386A0. */
int ssx3_avalanche_script_start(struct ssx3_wscript_process *p,
 const struct ssx3_wscript_vm_argument *args,size_t count)
{
 if(!p||(!args&&count))return EINVAL;
 if(!p->actor_services||!p->actor_services->process)return ENODATA;
 uint32_t words[2]={0,0};
 for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
 struct ssx3_avalanche_owner *o=&p->actor_services->process->avalanche;
 if(o->loading)return 0;
 struct ssx3_native_game_process_context *process=p->actor_services->process;
 struct ssx3_native_sound_context *sound=process->frontend&&process->frontend->audio?process->frontend->audio->owner:NULL;
 int32_t source_result;
 return ssx3_avalanche_start_live(o,words[0],process->gameplay,p->actor_services->render,sound,sound?&sound->avalanche:NULL,&source_result);
}

/* Native96 1641B0 -> 138610: 56 real scalar defaults, and Source copies
 * exactly the first 54 words into the first matching non-kind2 definition. */
int ssx3_avalanche_script_particle(struct ssx3_wscript_process *p,
 const struct ssx3_wscript_vm_argument *args,size_t count)
{
 if(!p||(!args&&count))return EINVAL;
 if(!p->actor_services||!p->actor_services->process||!p->actor_services->world)return ENODATA;
 if(p->actor_services->process->avalanche.restore_active||p->actor_services->process->avalanche.clear_active||p->actor_services->process->avalanche.install)return EBUSY;
 uint32_t words[56]={1,0,0xbf800000u,0x3f800000u,0x40800000u};
 words[33]=words[37]=words[38]=words[39]=words[40]=words[41]=words[45]=0x3f800000u;
 words[49]=16;words[52]=1;words[53]=0x41a00000u;words[54]=UINT32_MAX;
 for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=56)return ERANGE;
  uint32_t bits=args[i].value.value.bits;int isfloat=(slot>=2&&slot<=48)||slot==51||slot==53;
  if(isfloat&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
 uint32_t key=words[54];if(key==UINT32_MAX)return 0;
 struct ssx3_grid_world *w=p->actor_services->world;unsigned category=(uint8_t)key;size_t index=key>>8;
 struct ssx3_world_resource_collection *c=category==255?w->shared:category<w->category_count?w->categories[category]:NULL;
 struct ssx3_grid_object *object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
 for(struct ssx3_avalanche_definition_root *r=p->actor_services->process->avalanche.definitions;r;r=r->next)
  for(struct ssx3_avalanche_node_definition *n=r->nodes;n;n=n->next)if(n->object==object){
   if(n->kind!=2){memcpy(&n->particle,words,54*sizeof *words);n->particle_present=1;}return 0;
  }
 return 0;
}
