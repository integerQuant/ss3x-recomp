#include "audio/speech/schedule.h"
#include "audio/speech/banks.h"
#include "audio/speech/events.h"
#include "services/process/process_callbacks.h"
#include <errno.h>
#include <string.h>
#include <stdatomic.h>
static uint32_t tick(const struct ssx3_speech_schedule *s)
{return atomic_load_explicit(&s->callbacks->elapsed_ticks,memory_order_relaxed);}
int ssx3_speech_schedule_start(struct ssx3_speech_schedule *s,struct ssx3_process_callbacks *callbacks,struct ssx3_speech_events *events,struct ssx3_game_random *game_random)
{
 if(!s||!callbacks||!events||!game_random||s->started)return EINVAL;
 for(unsigned i=0;i<8;i++)if(events->banks[i].encoded)return EBUSY;
 s->callbacks=callbacks;s->events=events;s->bank_selector=ssx3_game_random_next(game_random);ssx3_speech_random_seed(&s->random,s->bank_selector);
 for(unsigned i=0;i<8;i++){s->count[i]=0;s->last[i]=s->first[i]=-1;s->previous_event[i]=UINT32_MAX;s->previous_count[i]=0;s->group_mode[i]=0;}
 for(unsigned i=0;i<16;i++){s->pending[i].active=0;s->pending[i].chained=0;s->pending[i].next=-1;}
 /* 108690 passes 1A00B0(22050,16,1), which yields 8820. */
 s->bytes_per_second=8820;s->last_tick=0;s->sequence=0;s->time_offset=0;s->busy=0;s->reading=0;s->newer_guaranteed=0;memset(&s->dispatch,0,sizeof s->dispatch);s->dispatch.group=-1;s->started=1;return 0;
}
int ssx3_speech_schedule_set_bank_selector(struct ssx3_speech_schedule *s,struct ssx3_speech_banks *banks,uint32_t selector)
{if(!s||!banks)return EINVAL;if(!s->started)return 0;return ssx3_speech_banks_set_selector(banks,&s->bank_selector,selector);}
static void retire(struct ssx3_speech_schedule *s,unsigned index)
{
 struct ssx3_speech_pending_event *entry=&s->pending[index];if(entry->chained)return;
 unsigned group=entry->category;if(group>=8)return;entry->active=0;
 if(s->first[group]==(int32_t)index)s->first[group]=-1;
 if(s->last[group]==(int32_t)index)s->last[group]=-1;
 int next=entry->next;
 for(unsigned visited=0;next>=0&&next<16&&visited<16;visited++){
  struct ssx3_speech_pending_event *child=&s->pending[next];
  if(!child->chained||!child->active)break;
  if(s->last[group]==next)s->last[group]=-1;child->active=0;next=child->next;
 }
 if(--s->count[group]<0)s->count[group]=0;
}
static int find_slot(struct ssx3_speech_schedule *s,uint16_t priority,unsigned group,int chained)
{
 for(unsigned i=0;i<16;i++)if(!s->pending[i].active)return (int)i;
 int exclude=chained?s->first[group]:-1;uint32_t now=tick(s);
 for(unsigned i=0;i<16;i++){
  struct ssx3_speech_pending_event *e=&s->pending[i];
  if(!e->chained&&e->record&&e->record->duration&&(uint32_t)(now-e->tick)>e->record->duration&&(int)i!=exclude){retire(s,i);return (int)i;}
 }
 for(unsigned i=0;i<16;i++){
  struct ssx3_speech_pending_event *e=&s->pending[i];
  if(!e->chained&&e->record&&e->record->priority<=priority&&e->category==group&&(int)i!=exclude){
   e->active=0;--s->count[group];return (int)i;
  }
 }
 return -1;
}
int ssx3_speech_schedule_enqueue(struct ssx3_speech_schedule *s,const struct ssx3_speech_request *request,int *queued)
{
 if(!s||!s->started||!request||!queued||request->parameter_count>19)return EINVAL;*queued=0;
 if(s->busy){s->busy=0;return 0;}s->busy=1;
 uint16_t key=(uint16_t)request->event_id;uint8_t category=(uint8_t)(request->event_id>>16),group=(uint8_t)(request->event_id>>24);
 int32_t owner=-1;const struct ssx3_speech_event_record *record=ssx3_speech_events_find(s->events,category,group,key,&owner);
 if(!record||owner<0||owner>=8)goto done;
 unsigned slot_group=(unsigned)owner;int chained=(record->flags&0x20u)!=0,root=-1,previous=-1;uint16_t priority=record->priority;
 if(chained){root=s->first[slot_group];previous=s->last[slot_group];
  if(root<0||root>=16||previous<0||previous>=16||!s->pending[root].record)goto done;
  priority=s->pending[root].record->priority;
 }else{uint16_t chance;int error=ssx3_speech_random_select(&s->random,100,-1,&chance);if(error){s->busy=0;return error;}
  if((int32_t)chance>(int32_t)record->chance)goto done;}
 int index=find_slot(s,priority,slot_group,chained);
 if(index<0){if(chained)retire(s,(unsigned)root);goto done;}
 uint32_t now=tick(s);if(now==s->last_tick)++s->sequence;else s->sequence=0;s->last_tick=now;
 struct ssx3_speech_pending_event *entry=&s->pending[index];entry->record=record;entry->tick=now;entry->sequence=s->sequence;
 entry->category=(uint8_t)slot_group;entry->chained=(uint16_t)chained;entry->next=-1;
 if(chained)s->pending[previous].next=(int16_t)index;else{++s->count[slot_group];s->first[slot_group]=index;}
 entry->request.event_id=request->event_id;entry->request.parameter_count=request->parameter_count;
 memcpy(entry->request.parameters,request->parameters,request->parameter_count*sizeof request->parameters[0]);
 entry->active=1;s->last[slot_group]=index;*queued=1;
 done:s->busy=0;return 0;
}
static int select_pass(struct ssx3_speech_schedule *s,unsigned group,const struct ssx3_speech_event_record *filter,int *slot)
{
 *slot=-1;
 uint32_t now=tick(s)+s->time_offset,best_age=UINT32_MAX;uint16_t best_sequence=0,best_priority=0;
 for(unsigned i=0;i<16;i++){
  struct ssx3_speech_pending_event *entry=&s->pending[i];
  if(!entry->active||entry->category!=group||entry->chained||!entry->record)continue;
  uint32_t age=now-entry->tick;
  if(entry->record->duration&&age>entry->record->duration){retire(s,i);continue;}
  if(s->group_mode[group]==1&&(entry->record->flags&1u)){
   uint32_t id=entry->request.event_id;uint16_t limit;
   if(ssx3_speech_events_mode_limit(s->events,(uint8_t)(id>>16),(uint8_t)(id>>24),&limit)&&entry->record->priority<limit)continue;
  }
  if(filter){size_t j=0;while(j<filter->predecessor_filter_count&&filter->predecessor_filter[j]!=entry->record->key)++j;
   if(j==filter->predecessor_filter_count)continue;}
  uint16_t priority=entry->record->priority;
  if(priority>best_priority||(priority==best_priority&&(age<best_age||(age==best_age&&entry->sequence>best_sequence)))){
   *slot=(int)i;best_priority=priority;best_age=age;best_sequence=entry->sequence;
  }
 }
 return 0;
}
int ssx3_speech_schedule_select(struct ssx3_speech_schedule *s,unsigned group,int *slot)
{
 if(!s||!s->started||!slot||group>=8)return EINVAL;
 if((uint16_t)s->previous_event[group]!=UINT16_MAX){
  uint32_t id=s->previous_event[group];int32_t token=-1;
  const struct ssx3_speech_event_record *previous=ssx3_speech_events_find(s->events,(uint8_t)(id>>16),(uint8_t)(id>>24),(uint16_t)id,&token);
  if(previous&&(previous->flags&0x10u)){int error=select_pass(s,group,previous,slot);if(error||*slot>=0)return error;}
 }
 return select_pass(s,group,NULL,slot);
}
int ssx3_speech_schedule_prepare(struct ssx3_speech_schedule *s,unsigned selected)
{
 if(!s||!s->started||selected>=16||!s->pending[selected].active)return EINVAL;
 const struct ssx3_speech_pending_event *chosen=&s->pending[selected];
 uint32_t chosen_tick=chosen->tick;uint16_t chosen_sequence=chosen->sequence;unsigned group=chosen->category;
 s->newer_guaranteed=0;
 for(unsigned i=0;i<16;i++){
  struct ssx3_speech_pending_event *entry=&s->pending[i];
  if(i==selected||!entry->active||entry->category!=group||entry->chained||!entry->record)continue;
  if(entry->tick<chosen_tick||(entry->tick==chosen_tick&&entry->sequence<chosen_sequence)){
   if(!(entry->record->flags&4u))retire(s,i);
  }else if(entry->record->chance==100)s->newer_guaranteed=1;
 }
 return 0;
}
int ssx3_speech_schedule_repeat_allowed(const struct ssx3_speech_schedule *s,unsigned slot)
{
 if(!s||!s->started||slot>=16||!s->pending[slot].active||!s->pending[slot].record)return 0;
 const struct ssx3_speech_pending_event *entry=&s->pending[slot];unsigned group=entry->category;
 return group<8&&((uint16_t)s->previous_event[group]!=entry->record->key||entry->record->repeat_limit<=0||s->previous_count[group]<entry->record->repeat_limit);
}
int ssx3_speech_schedule_note_started(struct ssx3_speech_schedule *s,unsigned group,uint32_t event_id)
{
 if(!s||!s->started||group>=8)return EINVAL;
 if((uint16_t)s->previous_event[group]==(uint16_t)event_id){uint32_t next=(uint32_t)s->previous_count[group]+1;memcpy(&s->previous_count[group],&next,sizeof next);}
 else {s->previous_event[group]=event_id;s->previous_count[group]=1;}
 return 0;
}
int ssx3_speech_schedule_finish(struct ssx3_speech_schedule *s,unsigned slot)
{if(!s||!s->started||slot>=16)return EINVAL;retire(s,slot);return 0;}
int ssx3_speech_schedule_choice_order(struct ssx3_speech_schedule *s,unsigned slot,uint8_t *out,size_t capacity)
{
 if(!s||!s->started||slot>=16||!s->pending[slot].active||!s->pending[slot].record||!out)return EINVAL;
 const struct ssx3_speech_event_record *record=s->pending[slot].record;
 if(capacity<record->choice_count||record->choice_count>255)return ERANGE;
 uint32_t weights[255],total=0;size_t count=record->choice_count,used=0;
 for(size_t i=0;i<count;i++){weights[i]=record->choice_weights[i];total+=weights[i];}
 while(total){uint16_t draw;int error=ssx3_speech_random_select(&s->random,(int32_t)total,-1,&draw);if(error)return error;
  int32_t value=draw;size_t selected=0;
  while(selected<count){value-=(int32_t)weights[selected];if(value<0)break;++selected;}
  if(selected==count)return ERANGE;
  out[used++]=(uint8_t)selected;total-=weights[selected];weights[selected]=0;
 }
 for(size_t i=0;i<count;i++)if(!record->choice_weights[i])out[used++]=(uint8_t)i;
 return used==count?0:EINVAL;
}
int ssx3_speech_schedule_choice_passes(struct ssx3_speech_schedule *s,unsigned slot,size_t choice,int *passes)
{
 if(!s||!s->started||slot>=16||!s->pending[slot].active||!s->pending[slot].record||!passes)return EINVAL;
 const struct ssx3_speech_event_record *record=s->pending[slot].record;if(choice>=record->choice_count)return ERANGE;
 uint16_t draw;int error=ssx3_speech_random_select(&s->random,100,-1,&draw);if(error)return error;
 *passes=draw<record->choice_chance[choice];return 0;
}
int ssx3_speech_schedule_choice_conditions(const struct ssx3_speech_schedule *s,unsigned slot,size_t choice,int *passes)
{
 if(!s||!s->started||slot>=16||!s->pending[slot].active||!s->pending[slot].record||!passes)return EINVAL;
 const struct ssx3_speech_pending_event *entry=&s->pending[slot];const struct ssx3_speech_event_record *record=entry->record;
 if(choice>=record->choice_count)return ERANGE;*passes=1;
 for(size_t i=0;i<record->condition_count;i++){
  uint32_t mask=record->choice_masks[choice*record->condition_count+i];if(!mask)continue;
  unsigned argument=record->condition_arguments[i];uint32_t value;
  if(!argument)value=entry->request.event_id;
  else {if(argument>entry->request.parameter_count)return ERANGE;memcpy(&value,&entry->request.parameters[argument-1],sizeof value);}
  if(!(value&mask)){*passes=0;break;}
 }
 return 0;
}
int ssx3_speech_schedule_choice_mode(const struct ssx3_speech_schedule *s,unsigned slot,size_t choice,int32_t mode,uint8_t enabled,uint8_t disabled,int *passes)
{
 if(!s||!s->started||slot>=16||!s->pending[slot].active||!s->pending[slot].record||!passes)return EINVAL;
 const struct ssx3_speech_event_record *record=s->pending[slot].record;if(choice>=record->choice_count)return ERANGE;
 if(record->choice_group_count[choice]>12){*passes=0;return 0;}
 unsigned kind=record->choice_mode[choice];
 if((kind==1&&mode!=2)||(kind==2&&mode==2)||kind==3){*passes=0;return 0;}
 uint8_t allowed=(uint8_t)(record->choice_required[choice]&(uint8_t)~disabled);
 *passes=(uint8_t)(allowed&enabled)==(uint8_t)(allowed&record->choice_forbidden[choice]);return 0;
}
int ssx3_speech_schedule_argument_mask(const struct ssx3_speech_schedule *s,unsigned slot,uint32_t *mask)
{
 if(!s||!s->started||slot>=16||!s->pending[slot].active||!s->pending[slot].record||!mask)return EINVAL;
 const struct ssx3_speech_pending_event *entry=&s->pending[slot];uint32_t selector=entry->record->argument_selector,result=0;
 if(!(entry->record->flags&8u)){*mask=0;return 0;}
 /* The sole source consumer compares AX; the four upper bits are dead. */
 for(unsigned i=0;i<16;i++){
  unsigned kind=(selector>>((i*2u)&31u))&3u;if(kind!=1&&kind!=2)continue;
  uint32_t value;
  if(i>=entry->request.parameter_count)return ERANGE;memcpy(&value,&entry->request.parameters[i],sizeof value);
  if((kind==1&&value!=0)||(kind==2&&value!=UINT32_MAX))result|=UINT32_C(1)<<i;
 }
 *mask=result;return 0;
}
int ssx3_speech_schedule_choice_matches_mask(const struct ssx3_speech_schedule *s,unsigned slot,size_t choice,uint32_t mask,int *matches)
{
 if(!s||!s->started||slot>=16||!s->pending[slot].active||!s->pending[slot].record||!matches)return EINVAL;
 const struct ssx3_speech_event_record *record=s->pending[slot].record;if(choice>=record->choice_count)return ERANGE;
 *matches=!(record->flags&8u)||(uint16_t)mask==record->choice_argument_masks[choice];return 0;
}
int ssx3_speech_schedule_group_bank(const struct ssx3_speech_schedule *s,const struct ssx3_speech_banks *banks,unsigned slot,size_t choice,size_t group,int16_t *bank,int16_t *selector)
{
 if(!s||!s->started||!banks||!banks->slots||slot>=16||!s->pending[slot].active||!s->pending[slot].record||!bank||!selector)return EINVAL;
 const struct ssx3_speech_pending_event *entry=&s->pending[slot];
 const struct ssx3_speech_event_record *record=entry->record;
 if(choice>=record->choice_count||group>=record->choice_group_count[choice])return ERANGE;
 const struct ssx3_speech_event_group *item=&record->choice_groups[choice][group];
 *bank=-1;*selector=-1;
 if(item->bank_mode==0){*bank=(int16_t)ssx3_speech_banks_find(banks,item->bank_identity,0,0);return 0;}
 if(item->bank_mode!=1&&item->bank_mode!=2)return 0;
 unsigned argument=item->argument;if(argument>=20){if(item->bank_mode==1)return 0;return ENOTSUP;}
 uint32_t value;
 if(!argument)value=entry->request.event_id;
 else {if(argument>entry->request.parameter_count)return ERANGE;memcpy(&value,&entry->request.parameters[argument-1],sizeof value);}
 if(item->bank_mode==1){*bank=(int16_t)ssx3_speech_banks_find(banks,item->bank_identity,(uint16_t)value,1);return 0;}
 int32_t found=ssx3_speech_banks_find(banks,item->bank_identity,0,0);
 if(found>=0){const struct ssx3_speech_bank *selected=banks->slots[found];
  if(selected->selector_limit!=UINT16_MAX&&value<selected->selector_limit){*bank=(int16_t)found;*selector=(int16_t)value;}}
 return 0;
}
int ssx3_speech_schedule_release_failed_borrow(struct ssx3_speech_schedule *s)
{
 if(!s)return EINVAL;if(s->busy||s->reading)return EBUSY;
 if(s->dispatch.held_bank){ssx3_speech_bank_operation_end(s->dispatch.held_bank);s->dispatch.held_bank=NULL;}
 return 0;
}
int ssx3_speech_schedule_stop(struct ssx3_speech_schedule *s)
{if(!s)return EINVAL;if(s->busy||s->reading||s->dispatch.held_bank)return EBUSY;for(unsigned i=0;i<16;i++){s->pending[i].active=0;s->pending[i].record=NULL;}memset(&s->dispatch,0,sizeof s->dispatch);s->dispatch.group=-1;s->started=0;s->callbacks=NULL;s->events=NULL;return 0;}
