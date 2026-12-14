#include "gameplay/session/ordering.h"
#include "gameplay/metrics/metrics.h"
#include "services/modes/game_mode.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "physics/control/human.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "services/process/execution_manager.h"
#include "player/state/lifecycle.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services_data.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>
int ssx3_gameplay_ordering_first_selected(const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data,int32_t *slot)
{
 if(!characters||!data||!slot)return EINVAL;
 *slot=-1;
 for(unsigned i=0;i<6;i++){
  uint32_t mapped=characters->active_selections[i];if(mapped>=6)return ERANGE;
  if(data->current_selections[mapped].identity>=0){*slot=(int32_t)i;break;}
 }
 return 0;
}
static int competitors_ready(const struct ssx3_player_manager *manager,int *ready)
{
 *ready=1;if(manager->human_count<=0)return 0;
 if(manager->human_count>2)return ERANGE;
 for(int32_t i=0;i<manager->human_count;i++){
  struct ssx3_player *player=manager->humans[i];
  if(!player)return ENODATA;
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){*ready=0;return 0;}
 }
 return 0;
}
int ssx3_gameplay_ordering_competitors_ready(const struct ssx3_player_manager *manager,int *ready)
{
 if(!manager||!ready)return EINVAL;
 if(manager->populated_init.stage)return EBUSY;
 return competitors_ready(manager,ready);
}
int ssx3_gameplay_ordering_competitors_ready_for_player(const struct ssx3_player_manager *m,const struct ssx3_player *p,int *ready)
{
 if(!m||!p||!ready)return EINVAL;
 if(!m->populated_init.stage)return ssx3_gameplay_ordering_competitors_ready(m,ready);
 const struct ssx3_native_gameplay_state *g=m->gameplay;
 if(!g||g->players!=m||!g->process||!g->process->callbacks||m->shutdown_stage||
    !p->reset.running||p->manager_owner!=m||p->selection_index<0||p->selection_index>=2)return EBUSY;
 unsigned i=(unsigned)p->selection_index;
 if(!m->owned_humans[i]||&m->owned_humans[i]->player!=p||m->players[i]!=p)return EBUSY;
 int leaving=ssx3_player_retiring_script_leave(p);
 if(g->loading_prefix&&g->loading_prefix->worker_task){
  if(!ssx3_gameplay_prefix_is_worker(g)){
   if(!leaving||!ssx3_process_callbacks_is_actor(g->process->callbacks)||!g->loading_prefix->worker_manager||
      ssx3_native_execution_manager_pending(g->loading_prefix->worker_manager)==g->loading_prefix->worker_task)return EBUSY;
  }
 }else if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EBUSY;
 if(m->populated_init.stage>=2&&m->populated_init.stage<=4){
  if(m->human_count)return EBUSY;
  if(!leaving&&(m->populated_init.stage!=3||m->populated_init.cancelling||m->populated_init.failure||
     i!=m->populated_init.index||!p->load_finalizing))return EBUSY;
 }else if(m->populated_init.stage==5){
  if(m->human_count!=(int32_t)m->populated_init.count||m->humans[i]!=p)return EBUSY;
  if(!leaving&&(m->populated_init.cancelling||m->populated_init.failure||m->course_reset_kind!=3||
     m->course_reset_stage!=4||m->course_reset_error||i!=m->course_reset_index))return EBUSY;
 }else return EBUSY;
 return competitors_ready(m,ready);
}
int ssx3_gameplay_ordering_invalidate(struct ssx3_game_mode_process *o,unsigned index)
{if(!o||index>=10)return EINVAL;o->ranks[index]=-1;return 0;}
void ssx3_gameplay_ordering_set_course_baseline(struct ssx3_player *player,float value)
{player->course_start_baseline_538=value;}
void ssx3_gameplay_ordering_capture_course_baseline(struct ssx3_player *player)
{ssx3_gameplay_ordering_set_course_baseline(player,player->track.course_remaining);}
int ssx3_gameplay_ordering_project_score(const struct ssx3_player *player,uint32_t *out)
{
 if(!player||!player->metrics||!out)return EINVAL;
 uint32_t score_bits;memcpy(&score_bits,&player->metrics->statistics.total_score,sizeof score_bits);
 ++score_bits;int32_t score;memcpy(&score,&score_bits,sizeof score);
 float current=player->track.course_remaining;
 float distance=ssx3_native_original_sub_f32(player->course_start_baseline_538,current);
 if(ssx3_native_original_compare_f32(distance,1.0f)==SSX3_NUM_LESS)distance=1.0f;
 float rate=ssx3_native_original_div_f32(ssx3_native_original_i32_f32(score),distance);
 float remaining=ssx3_native_original_sub_f32(current,1000.0f);
 if(ssx3_native_original_compare_f32(remaining,0.0f)==SSX3_NUM_LESS)remaining=0.0f;
 uint32_t addition=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(remaining,rate));
 *out=score_bits+addition;return 0;
}
int ssx3_gameplay_ordering_record_total(struct ssx3_game_mode_process *o,unsigned index,const struct ssx3_player *player)
{
 if(!o||index>=10||!player||(!player->score_disqualified_4e0&&!player->metrics))return EINVAL;
 if(player->score_disqualified_4e0){o->results[index]=0;o->player_status[index]=1;}
 else {uint32_t bits;memcpy(&bits,&player->metrics->statistics.total_score,sizeof bits);memcpy(&o->results[index],&bits,sizeof bits);o->player_status[index]=0;}
 return 0;
}
static int compare(const struct ssx3_game_mode_process *o,int32_t a,int32_t b,int which,int descending)
{
 if(which){int32_t x=o->slots[a],y=o->slots[b];return x>y?1:-1;}
 uint32_t x,y;memcpy(&x,&o->results[a],sizeof x);memcpy(&y,&o->results[b],sizeof y);
 if(x==y)return 0;
 return descending?(x>y?-1:1):(x>y?1:-1);
}
static void exchange(int32_t *v,ptrdiff_t a,ptrdiff_t b)
{int32_t t=v[a];v[a]=v[b];v[b]=t;}
/* Actual 212AB0 ordering, including its small-sort and median partition. */
static void sort(const struct ssx3_game_mode_process *o,int32_t *v,ptrdiff_t lo,ptrdiff_t hi,int which,int descending)
{
 if(lo>=hi)return;
 if(hi-lo+1<=8){
  while(hi>lo){ptrdiff_t largest=lo;
   for(ptrdiff_t i=lo+1;i<=hi;i++)if(compare(o,v[i],v[largest],which,descending)>0)largest=i;
   if(largest!=hi)exchange(v,largest,hi);--hi;}
  return;
 }
 ptrdiff_t mid=lo+(hi-lo+1)/2;
 if(compare(o,v[lo],v[mid],which,descending)>0)exchange(v,lo,mid);
 if(compare(o,v[lo],v[hi],which,descending)>0)exchange(v,lo,hi);
 if(compare(o,v[mid],v[hi],which,descending)>0)exchange(v,mid,hi);
 ptrdiff_t left=lo,right=hi;
 for(;;){
  if(mid>left){do{++left;}while(left<mid&&compare(o,v[left],v[mid],which,descending)<=0);}
  if(mid<=left){do{++left;}while(left<=hi&&compare(o,v[left],v[mid],which,descending)<=0);}
  do{--right;}while(right>mid&&compare(o,v[right],v[mid],which,descending)>0);
  if(left>right)break;
  if(left!=right)exchange(v,left,right);
  if(mid==right)mid=left;
 }
 ++right;
 if(mid<right){do{--right;}while(right>mid&&compare(o,v[right],v[mid],which,descending)==0);}
 if(mid>=right){do{--right;}while(right>lo&&compare(o,v[right],v[mid],which,descending)==0);}
 if(lo<right)sort(o,v,lo,right,which,descending);
 if(left<hi)sort(o,v,left,hi,which,descending);
}
int ssx3_gameplay_ordering_sort(struct ssx3_game_mode_process *o,unsigned count,int descending)
{
 if(!o||count>10)return EINVAL;
 for(int32_t i=0;i<10;i++)o->slots[i]=o->ranks[i]=i;
 if(count>1){sort(o,o->slots,0,(ptrdiff_t)count-1,0,descending!=0);
  sort(o,o->ranks,0,(ptrdiff_t)count-1,1,descending!=0);}
 return 0;
}
