#include "player/physics/step.h"
#include "physics/triggers/proximity.h"
#include "player/state/reset.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services_data.h"
#include "gameplay/session/ordering.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "player/state/lifecycle.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_player_special.h"
#include "physics/sound/player_queue.h"
#include "physics/contacts/pair_response.h"
#include "gameplay/metrics/metrics.h"
#include "services/game/game_services.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include <xmmintrin.h>
#include <errno.h>
#include <string.h>
/*50190's two stateless accessor objects borrow these already-established
 *native process/service owners. The selected character is the current
 *snapshot; the relation table below belongs to the saved profile. */
static int rival_character(const struct ssx3_player_reset_services *s,int *out)
{
 int32_t slot;int e=ssx3_gameplay_ordering_first_selected(s->characters,s->service_data,&slot);if(e)return e;
 if(slot<0||slot>=6)return ENODATA;
 uint32_t mapped=s->characters->active_selections[slot];if(mapped>=6)return ERANGE;
 int ch=s->service_data->current_selections[mapped].character;
 const struct ssx3_game_mode_process *m=&s->module->process->game_mode;
 if(m->selection.course<0||m->selection.course>=23)return ERANGE;
 int peak=m->map_catalog.course_peak[m->selection.course];
 *out=peak==0?(ch==3?5:3):peak==1?(ch==7?4:7):peak==2?(ch==8?6:8):3;
 return 0;
}
int ssx3_player_proximity_relationship(const struct ssx3_player_reset_services *s,unsigned first,unsigned second,int *kind)
{
 if(!s||!kind||!s->characters||!s->service_data||!s->module||!s->module->process||first>=6||second>=6)return EINVAL;
 const struct ssx3_character_process *c=s->characters;
 uint32_t a=c->active_selections[first],b=c->active_selections[second];
 if(a>=6||b>=6)return ERANGE;
 int32_t profile;if(!ssx3_character_selected_category(c,second,&profile)||profile<0||profile>=3)return ERANGE;
 int ca=c->selections[a].character,cb=c->selections[b].character;if(ca<0||ca>=10||cb<0||cb>=10)return ERANGE;
 int rival,e=rival_character(s,&rival);if(e)return e;
 if(ca==rival){*kind=3;return 0;}
 int8_t value;memcpy(&value,&c->profiles[profile][cb].mode_slots[ca].selection,1);*kind=value;return 0;
}

/* 4BEF0 uses the same saved row and rival accessor as 4BF50, but reads
 * its first byte and maps the rival directly to category two. */
int ssx3_player_proximity_category(const struct ssx3_player_reset_services *s,unsigned first,unsigned second,int *kind)
{
 if(!s||!kind||!s->characters||!s->service_data||!s->module||!s->module->process||first>=6||second>=6)return EINVAL;
 const struct ssx3_character_process *c=s->characters;
 uint32_t a=c->active_selections[first],b=c->active_selections[second];
 if(a>=6||b>=6)return ERANGE;
 int32_t profile;if(!ssx3_character_selected_category(c,second,&profile)||profile<0||profile>=3)return ERANGE;
 int ca=c->selections[a].character,cb=c->selections[b].character;if(ca<0||ca>=10||cb<0||cb>=10)return ERANGE;
 int rival,e=rival_character(s,&rival);if(e)return e;
 if(ca==rival){*kind=2;return 0;}
 int8_t value;memcpy(&value,&c->profiles[profile][cb].mode_slots[ca].kind,1);*kind=value;return 0;
}

static void pair_geometry(const float first[4],const float second[4],float *distance,float *heading_first,float *heading_second)
{
 float delta[4];_mm_storeu_ps(delta,_mm_sub_ps(_mm_loadu_ps(first),_mm_loadu_ps(second)));
 double yy=ssx3_native_pc24_mul_pair_extended(delta[1],delta[1]);
 double xx=ssx3_native_pc24_mul_pair_extended(delta[0],delta[0]);
 *distance=ssx3_action_sqrt(ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(yy,xx)));
 *heading_second=ssx3_action_atan2(delta[1],delta[0]);
 *heading_first=ssx3_action_wrap_angle(ssx3_native_original_add_f32(*heading_second,0x1.921fb6p+1f));
}
int ssx3_player_proximity_pair(struct ssx3_player *p,struct ssx3_player *q,unsigned first,unsigned second,const struct ssx3_player_reset_services *s)
{
 if(!p||!q||!s||first>=6||second>=6||first==second)return EINVAL;
 struct ssx3_player_proximity *a=&p->proximity[second],*b=&q->proximity[first];
 if(!a->active)return 0;
 pair_geometry(p->motion.position,q->motion.position,&a->distance,&a->heading,&b->heading);b->distance=a->distance;
 int kind,e=ssx3_player_proximity_relationship(s,first,second,&kind);if(e)return e;
 a->contact=kind>1;return 0;
}
static int update_relationships(struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s)
{
 if(m->computer_count<=0)return 0;
 for(int32_t i=0;i<m->player_count;i++){
  struct ssx3_player *p=m->players[i];p->reset.flag_168=0;p->reset.value_170=-1;
  for(int32_t j=0;j<m->player_count;j++)if(i!=j){
   int kind,e=ssx3_player_proximity_relationship(s,(unsigned)i,(unsigned)j,&kind);if(e)return e;
   if(kind==4){p->reset.flag_168=1;p->reset.value_170=j;}
   p->relationship_kind_174=kind;
  }
 }
 return 0;
}
/* 113A70, Source rank-change Sound entry. 4BD20/4BB70 execute on
 * every changed rank; nonzero category also invokes 119090's same access.
 * The Race category-zero, real GameModule state3 path reaches FD430 and
 * returns at 113AA5, before any speech, queue or audio effect. */
static int rank_change_sound(const struct ssx3_player_reset_services *s,struct ssx3_player *player,
 struct ssx3_player *next,struct ssx3_player *previous,int32_t old_rank,int32_t new_rank)
{
 if(!s->service_data||!s->service_data->owner||!s->mode||!s->module)return ENODATA;
 int present=0,e=ssx3_game_services_kind_access(s->service_data->owner,0,&present);if(e)return e;if(!present)return ENODATA;
 if(s->mode->category!=0){
  e=ssx3_game_services_kind_access(s->service_data->owner,0,&present);if(e)return e;if(!present)return ENODATA;
  if(s->mode->event!=4)return 0; /* 119090, then 113A93. */
 }
 /* CD1AF initializes the actual +204 word to zero even before CAC90
  * selects a child. current_present models that separate child lifetime. */
 if(!s->module->state_service.source_fields_initialized)return ENODATA;
 if(s->module->state_service.current!=4)return 0; /* FD430 -> +204, 113A9E. */
 struct ssx3_native_sound_context *sound=NULL;
 e=ssx3_player_sound_binding(player,&sound);if(e)return e;
 int available=!sound->player_special.launch_active;
 int queue_available=!sound->player_queue_evict.active;
 e=ssx3_sound_player_rank_change(sound,player,next,previous,old_rank,new_rank,s);
 if(e&&available&&sound->player_special.launch_active)s->players->proximity_rank_launch=sound;
 if(e&&queue_available&&sound->player_queue_evict.active)s->players->proximity_queue_evict=sound;
 return e;
}
/* 141E0 and 17A900: six native roster entries, source Shell gaps 4,1,
 * signed descending score, source FILD/FSTP/212958 and wrapped negation.
 * The paired indices move with each score, including during the gap-4 pass. */
static int rank_roster(struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s)
{
 if(m->ranking_kind==0)return 0;
 if(m->ranking_kind!=1&&m->ranking_kind!=2)return ENOTSUP;
 if(m->player_count<0||m->player_count>6)return ERANGE;
 for(int32_t i=0;i<m->player_count;i++){
  if(!m->players[i])return ENODATA;
  if(m->players[i]->load_state!=7)return 0; /* 113A0 checks the whole roster. */
 }
 int32_t score[6];unsigned order[6];
 for(int32_t i=0;i<m->player_count;i++){
  const struct ssx3_player *p=m->players[i];order[i]=(unsigned)i;
  if(m->ranking_kind==2){
   if(p->excluded_845)score[i]=-65535;
   else {if(!p->metrics)return ENODATA;score[i]=p->metrics->statistics.total_score;}
  }else if(p->excluded_845)score[i]=65535;
  else {
   /* The two 14262 paths both use 355F0; retain its original comparison. */
   (void)ssx3_native_original_compare_f32(p->contact_elapsed_4d0,10.0f);
   uint32_t product=(uint32_t)p->course_rank_164*20u;int32_t signed_product;
   memcpy(&signed_product,&product,4);
   float rank_spill=ssx3_native_pc24_store_extended((double)signed_product);
   double sum=ssx3_native_pc24_add_memory_extended(
    ssx3_native_pc24_load_extended(p->track.course_remaining),rank_spill);
   uint32_t word=0u-ssx3_native_pc24_integer_low_word(sum);
   memcpy(&score[i],&word,4);
  }
 }
 for(int gap=m->player_count>4?4:1;gap>=1;gap=gap==4?1:0){
  for(int i=gap;i<m->player_count;i++){
   int32_t value=score[i];unsigned index=order[i];int j=i-gap;
   while(j>=0&&score[j]<value){score[j+gap]=score[j];order[j+gap]=order[j];j-=gap;}
   score[j+gap]=value;order[j+gap]=index;
  }
 }
 for(int32_t i=0;i<m->player_count;i++){
  struct ssx3_player *player=m->players[order[i]];
  if(player->course_rank_164!=i){
   struct ssx3_player *previous=i>0?m->players[order[i-1]]:NULL;
   struct ssx3_player *next=i+1<m->player_count?m->players[order[i+1]]:NULL;
   int e=rank_change_sound(s,player,next,previous,player->course_rank_164,i);if(e)return e;
  }
  player->course_rank_164=i;
 }
 return 0;
}

int ssx3_player_manager_update_proximity(struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s)
{return ssx3_player_manager_update_proximity_owned(m,s,NULL);}
int ssx3_player_manager_update_proximity_owned(struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s,const struct ssx3_player_step *owner)
{
 if(m&&ssx3_player_step_admit(m,owner)){return EBUSY;}
 if(!m||!s||s->players!=m||!s->module||!s->module->process||m->gameplay!=s->module||!m->constructed)return EINVAL;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->proximity_failure)return m->proximity_failure;
 int32_t tick;memcpy(&tick,&m->tick,4);if(tick%6)return 0;
 /*141E0 precedes every pair update. Do not skip its ranking/Sound effects. */
 if(m->ranking_kind){int e=rank_roster(m,s);if(e){m->proximity_failure=e;return e;}}
 if(m->player_count<0||m->player_count>6||m->computer_actor_count<0||m->computer_actor_count>m->player_count)return ERANGE;
 for(int32_t i=0;i<m->player_count;i++)if(!m->players[i])return ENODATA;
 int32_t count=m->player_count-m->computer_actor_count;if(count<2)return 0;
 const struct ssx3_player_process *t=&s->module->process->player;
 for(int32_t i=0;i<count;i++){
  struct ssx3_player *p=m->players[i];
  p->reset.value_154=ssx3_native_original_mul_f32(t->proximity_reset_limits[0],100.0f);
  p->reset.value_158=ssx3_native_original_mul_f32(t->proximity_reset_limits[1],100.0f);
  for(int32_t j=i+1;j<count;j++){
   int e=ssx3_player_proximity_pair(p,m->players[j],(unsigned)i,(unsigned)j,s);if(e){m->proximity_failure=e;return e;}
  }
 }
 int e=update_relationships(m,s);if(e)m->proximity_failure=e;return e;
}

int ssx3_player_manager_proximity_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{return ssx3_player_manager_proximity_abort_continue_owned(m,out,NULL);}
int ssx3_player_manager_proximity_abort_continue_owned(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out,const struct ssx3_player_step *owner)
{
 if(m&&ssx3_player_step_admit(m,owner)){if(out)*out=(struct ssx3_sound_cancel_outcome){0};return EBUSY;}
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 struct ssx3_runtime_cancel *c=&m->cancellations.proximity;ssx3_runtime_cancel_begin(c,m->proximity_failure);
 if(m->proximity_queue_evict){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_player_queue_abort_eviction_continue(m->proximity_queue_evict,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);m->proximity_queue_evict=NULL;}
 if(m->proximity_rank_launch){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_player_rank_cue_abort_continue(m->proximity_rank_launch,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);m->proximity_rank_launch=NULL;}
 m->proximity_failure=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_proximity_abort(struct ssx3_player_manager *m,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_proximity_abort_continue(m,&out);*completed=(int)out.completed;return out.operation_error?out.operation_error:e;
}
