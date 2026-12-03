#include "native_speech_selection.h"
#include "native_speech_schedule.h"
#include "native_speech_events.h"
#include "native_speech_banks.h"
#include "native_sound_speech.h"
#include <errno.h>
#include <stdio.h>
#define SPEECH_UNSUPPORTED() (fprintf(stderr,"PLAYER_SPEECH_REFUSAL owner=selection line=%d\n",__LINE__), ENOTSUP)
#include <string.h>
uint32_t ssx3_process_speech_selection_flag=1;

static int request_value(const struct ssx3_speech_pending_event *pending,unsigned index,uint32_t *value)
{
 if(!index){*value=pending->request.event_id;return 0;}
 if(index>19)return SPEECH_UNSUPPORTED();
 if(index>pending->request.parameter_count)return ERANGE;
 memcpy(value,&pending->request.parameters[index-1],sizeof *value);return 0;
}
static struct ssx3_speech_event_bank *event_bank(struct ssx3_speech_schedule *schedule,const struct ssx3_speech_pending_event *pending)
{
 for(unsigned i=0;i<8;i++){struct ssx3_speech_event_bank *bank=&schedule->events->banks[i];
  if(bank->encoded&&bank->category==(uint8_t)(pending->request.event_id>>16)&&bank->group==(uint8_t)(pending->request.event_id>>24))return bank;}
 return NULL;
}
static int history_age(const struct ssx3_speech_bank *bank,unsigned record)
{
 if(!bank->history_count)return 0;
 int cursor=bank->history_cursor;
 for(size_t age=0;age<bank->history_count;age++){
  if(--cursor<0)cursor=(int)bank->history_count-1;
  if(bank->history[cursor]==record)return (int)age+1;
 }
 return 0;
}
static int append(struct ssx3_speech_candidates *out,unsigned record)
{if(out->count>=200)return 0;out->records[out->count++]=(uint8_t)record;return 1;}
static int eligible(const struct ssx3_speech_pending_event *pending,const struct ssx3_speech_event_group *group,const struct ssx3_speech_bank *bank,const struct ssx3_speech_event_bank *events,const struct ssx3_speech_event_record *event,size_t choice,unsigned index,int *match)
{
 *match=0;const struct ssx3_speech_bank_record *record=&bank->records[index];
 if(bank->layer_count>4||group->layer_count>4||group->layer_count>(int)bank->layer_count)return SPEECH_UNSUPPORTED();
 for(unsigned i=0;i<bank->layer_count;i++){
  unsigned key=group->layers[i];if(!key||key==0xfe||key==0xff)continue;
  uint32_t value;int error=request_value(pending,key,&value);if(error)return error;
  if(!(bank->layer_masks[i]&value))return 0;
 }
 for(int i=0;i<group->layer_count;i++){
  unsigned layer=record->layers[i];if(layer>=32||!(group->layer_masks[i]&(UINT32_C(1)<<layer)))return 0;
  unsigned key=group->layers[i];if(!key||key==0xfe)continue;
  if(key==0xff){unsigned ref=group->references[i];
   if(ref&0x80){ref&=0x7f;if(ref>=event->choice_dynamic_count[choice])return SPEECH_UNSUPPORTED();
    if(!(event->choice_dynamic_masks[choice][ref]&(UINT32_C(1)<<layer)))return 0;}
   else {if(!events||ref>=events->event_count)return SPEECH_UNSUPPORTED();if(events->event_state[ref]!=layer)return 0;}
  }else {uint32_t value;int error=request_value(pending,key,&value);if(error)return error;if(!(value&(UINT32_C(1)<<layer)))return 0;}
 }
 *match=1;return 0;
}
static int contribute(const struct ssx3_speech_event_group *group,const struct ssx3_speech_bank_record *record,const struct ssx3_speech_event_record *event,size_t choice)
{
 for(int i=0;i<group->layer_count;i++)if(group->layers[i]==0xfe&&(group->references[i]&0x80)){
  unsigned ref=group->references[i]&0x7f;if(ref>=event->choice_dynamic_count[choice])return SPEECH_UNSUPPORTED();
  event->choice_dynamic_masks[choice][ref]|=UINT32_C(1)<<(record->layers[i]&31u);
 }
 return 0;
}
static int populate_group(const struct ssx3_speech_pending_event *pending,const struct ssx3_speech_event_group *group,struct ssx3_speech_bank *bank,const struct ssx3_speech_event_bank *event_bank,const struct ssx3_speech_event_record *event,size_t choice,struct ssx3_speech_candidates *out,struct ssx3_speech_group_candidates *row)
{
 int newest=0,best=-1;unsigned before=out->count;int contributes=0;
 for(int i=0;i<group->layer_count;i++)if(group->layers[i]==0xfe)contributes=1;
 for(unsigned i=0;i<bank->record_count;i++){
  int match,error=eligible(pending,group,bank,event_bank,event,choice,i,&match);if(error)return error;if(!match)continue;
  if(row->selector!=-1){if(row->selector<0)return SPEECH_UNSUPPORTED();size_t bit=(size_t)(uint16_t)row->selector*bank->record_count+i;
   if(bit/8>=bank->selector_bytes)return SPEECH_UNSUPPORTED();if(!(bank->selector_bits[bit/8]&(1u<<(bit&7))))continue;}
  if((bank->flags&0x80u)&&(!(bank->selection[i/8]&(1u<<(i&7)))))continue;
  int age=history_age(bank,i);if(age>0){if(age>newest){newest=age;best=(int)i;}continue;}
  (void)append(out,i);if(contributes){error=contribute(group,&bank->records[i],event,choice);if(error)return error;}
 }
 if(out->count==before&&best>=0){(void)append(out,(unsigned)best);if(contributes){int error=contribute(group,&bank->records[best],event,choice);if(error)return error;}}
 row->count=(uint8_t)(out->count-before);return 0;
}
int ssx3_speech_candidates_build(struct ssx3_speech_schedule *schedule,struct ssx3_speech_banks *banks,unsigned slot,size_t choice,int32_t mode,uint8_t enabled,uint8_t disabled,struct ssx3_speech_candidates *out,int *accepted)
{
 if(!schedule||!schedule->started||!schedule->events||!banks||!banks->slots||slot>=16||!schedule->pending[slot].active||!schedule->pending[slot].record||!out||!accepted)return EINVAL;
 const struct ssx3_speech_pending_event *pending=&schedule->pending[slot];const struct ssx3_speech_event_record *event=pending->record;
 if(choice>=event->choice_count)return ERANGE;*accepted=0;memset(out,0,sizeof *out);
 int passes,error=ssx3_speech_schedule_choice_mode(schedule,slot,choice,mode,enabled,disabled,&passes);if(error||!passes)return error;
 unsigned count=event->choice_group_count[choice];out->group_count=(uint8_t)count;
 if(event->choice_dynamic_count[choice])memset(event->choice_dynamic_masks[choice],0,(size_t)event->choice_dynamic_count[choice]*sizeof(uint32_t));
 struct ssx3_speech_event_bank *events=event_bank(schedule,pending);
 for(unsigned attempt=0;attempt<200;attempt++){
  int all_ready=1;
  for(unsigned i=0;i<count;i++){
   struct ssx3_speech_group_candidates *row=&out->groups[i];const struct ssx3_speech_event_group *group=&event->choice_groups[choice][i];
   if(group->layer_count>4)return SPEECH_UNSUPPORTED();
   int ready=1;
   for(int l=0;l<group->layer_count;l++)if(group->layers[l]==0xff&&group->references[l]!=0xff&&(group->references[l]&0x80)){
    unsigned ref=group->references[l]&0x7f;if(ref>=event->choice_dynamic_count[choice])return SPEECH_UNSUPPORTED();
    if(!event->choice_dynamic_masks[choice][ref]){ready=0;break;}}
   if(!ready){all_ready=0;continue;}if(row->ready)continue;
   row->start=out->count;error=ssx3_speech_schedule_group_bank(schedule,banks,slot,choice,i,&row->bank,&row->selector);if(error)return error;
   if(row->bank<0)return 0;struct ssx3_speech_bank *bank=banks->slots[row->bank];
   error=populate_group(pending,group,bank,events,event,choice,out,row);if(error){fprintf(stderr,"PLAYER_SPEECH_GROUP event=%08x choice=%zu group=%u bank=%d identity=%04x selector=%d layers=%d bank_layers=%u error=%d\n",pending->request.event_id,choice,i,row->bank,group->bank_identity,row->selector,group->layer_count,bank->layer_count,error);return error;}
   if(!row->count)return 0;row->ready=1;
  }
  if(all_ready){*accepted=attempt<199;return 0;}
 }
 return 0;
}

static int selected_record(const struct ssx3_speech_banks *banks,const struct ssx3_speech_candidates *c,unsigned group,const struct ssx3_speech_bank_record **record)
{
 const struct ssx3_speech_group_candidates *row=&c->groups[group];
 if(row->bank<0||(size_t)row->bank>=banks->count||!banks->slots[row->bank]||row->current>=c->count)return EINVAL;
 *record=ssx3_speech_bank_record(banks->slots[row->bank],c->records[row->current]);return *record?0:EINVAL;
}
static int update_event_state(struct ssx3_speech_schedule *schedule,const struct ssx3_speech_pending_event *pending,const struct ssx3_speech_event_record *event,size_t choice,const struct ssx3_speech_banks *banks,const struct ssx3_speech_candidates *c)
{
 struct ssx3_speech_event_bank *bank=event_bank(schedule,pending);if(!bank)return 0;
 for(unsigned g=0;g<c->group_count;g++){
  const struct ssx3_speech_event_group *group=&event->choice_groups[choice][g];const struct ssx3_speech_bank_record *record;
  int error=selected_record(banks,c,g,&record);if(error)return error;
  for(int l=0;l<group->layer_count;l++)if(group->layers[l]==0xfe&&!(group->references[l]&0x80)){
   unsigned index=group->references[l];if(index>=bank->event_count)return SPEECH_UNSUPPORTED();bank->event_state[index]=record->layers[l];}
 }
 return 0;
}
static int combination_matches(const struct ssx3_speech_event_record *event,size_t choice,const struct ssx3_speech_banks *banks,struct ssx3_speech_candidates *c,int *matches)
{
 size_t n=event->choice_dynamic_count[choice];uint32_t *masks=event->choice_dynamic_masks[choice];
 if(n)memset(masks,0,n*sizeof *masks);
 for(unsigned g=0;g<c->group_count;g++)c->groups[g].ready=0;
 int all_ready;
 do {all_ready=1;
  for(unsigned g=0;g<c->group_count;g++){
   struct ssx3_speech_group_candidates *row=&c->groups[g];if(row->ready)continue;row->ready=1;
   const struct ssx3_speech_event_group *group=&event->choice_groups[choice][g];const struct ssx3_speech_bank_record *record;
   int error=selected_record(banks,c,g,&record);if(error)return error;
   for(int l=0;l<group->layer_count;l++){
    unsigned ref=group->references[l],key=group->layers[l];if(ref==0xff||!(ref&0x80))continue;ref&=0x7f;
    if(ref>=n)return SPEECH_UNSUPPORTED();
    uint32_t bit=UINT32_C(1)<<(record->layers[l]&31u);
    if(key==0xff){if(!masks[ref]){row->ready=0;all_ready=0;continue;}if(!(masks[ref]&bit)){*matches=0;return 0;}}
    else if(key==0xfe)masks[ref]=bit;
   }
  }
 }while(!all_ready);
 *matches=1;return 0;
}
int ssx3_speech_candidates_choose(struct ssx3_speech_schedule *schedule,struct ssx3_speech_banks *banks,unsigned slot,size_t choice,int32_t mode,int32_t maximum_time,int32_t bytes_per_second,struct ssx3_speech_candidates *c,int *selected)
{
 if(!schedule||!schedule->started||!banks||!c||!selected||bytes_per_second<0||slot>=16||!schedule->pending[slot].active||!schedule->pending[slot].record)return EINVAL;
 const struct ssx3_speech_pending_event *pending=&schedule->pending[slot];const struct ssx3_speech_event_record *event=pending->record;
 if(choice>=event->choice_count||c->group_count!=event->choice_group_count[choice]||c->group_count>12)return EINVAL;
 *selected=0;
 if(mode!=1&&!event->choice_dynamic_count[choice]){
  for(unsigned g=0;g<c->group_count;g++){struct ssx3_speech_group_candidates *row=&c->groups[g];if(!row->count)return 0;
   uint16_t draw;int error=ssx3_speech_random_select(&schedule->random,row->count,row->bank,&draw);if(error)return error;row->current=(uint8_t)(row->start+draw);}
  *selected=1;
 }else {
  for(unsigned g=0;g<c->group_count;g++){struct ssx3_speech_group_candidates *row=&c->groups[g];
   if(!row->count)return 0;
   for(unsigned remaining=row->count;remaining>1;remaining--){uint16_t draw;int error=ssx3_speech_random_select(&schedule->random,(int32_t)remaining,-1,&draw);if(error)return error;
    unsigned a=row->start+draw,b=row->start+remaining-1;uint8_t tmp=c->records[a];c->records[a]=c->records[b];c->records[b]=tmp;}
   row->current=row->start;
  }
  int32_t limit=mode==2?0:maximum_time;int exhausted=0;
  while(!exhausted){int valid=1;
   if(limit){uint32_t sum=0;for(unsigned g=0;g<c->group_count;g++){const struct ssx3_speech_bank_record *record;int error=selected_record(banks,c,g,&record);if(error)return error;sum+=record->length;}
    uint32_t product=sum*100u;int32_t signed_product;memcpy(&signed_product,&product,sizeof product);
    int32_t duration=bytes_per_second?signed_product/bytes_per_second:0;if(duration>limit)valid=0;}
   if(valid&&event->choice_dynamic_count[choice]){int error=combination_matches(event,choice,banks,c,&valid);if(error)return error;}
   if(valid){*selected=1;break;}
   if(!c->group_count){exhausted=1;break;}
   int g=(int)c->group_count-1;
   while(g>=0){struct ssx3_speech_group_candidates *row=&c->groups[g];row->current++;
    if((unsigned)row->current<(unsigned)row->start+row->count)break;row->current=row->start;--g;}
   if(g<0)exhausted=1;
  }
 }
 /* 1A1640 calls 1A1A50 even when the combination search declines. */
 return update_event_state(schedule,pending,event,choice,banks,c);
}
int ssx3_speech_select_event(struct ssx3_speech_schedule *schedule,struct ssx3_speech_banks *banks,unsigned slot,int32_t bytes_per_second,struct ssx3_speech_candidates *out,size_t *choice,int *selected)
{
 if(!schedule||!schedule->started||!banks||!out||!choice||!selected||slot>=16||!schedule->pending[slot].active||!schedule->pending[slot].record)return EINVAL;
 *selected=0;const struct ssx3_speech_pending_event *pending=&schedule->pending[slot];const struct ssx3_speech_event_record *event=pending->record;
 if(!ssx3_speech_schedule_repeat_allowed(schedule,slot))return 0;
 struct ssx3_speech_event_bank *bank=event_bank(schedule,pending);if(!bank)return 0;
 int32_t mode=(int32_t)schedule->group_mode[pending->category];int32_t limit=0;
 if(!(event->flags&1u)&&mode==1)mode=0;else if(mode)limit=bank->duration_limit;
 uint8_t enabled=0;
 for(size_t i=0;i<event->mapping_count;i++){
  unsigned argument=event->mapping_arguments[i];if(argument>=20)continue;
  if(argument&&argument>pending->request.parameter_count)return ERANGE;
  if(i<8)enabled|=(uint8_t)(0x80u>>i);
 }
 if(!event->choice_count)return 0;
 uint8_t order[255];int error=ssx3_speech_schedule_choice_order(schedule,slot,order,sizeof order);if(error)return error;
 uint32_t argument_mask=0;if(event->flags&8u){error=ssx3_speech_schedule_argument_mask(schedule,slot,&argument_mask);if(error)return error;}
 for(size_t i=0;i<event->choice_count;i++){
  size_t index=order[i];int pass;
  error=ssx3_speech_schedule_choice_passes(schedule,slot,index,&pass);if(error)return error;if(!pass)continue;
  error=ssx3_speech_schedule_choice_conditions(schedule,slot,index,&pass);if(error)return error;if(!pass)continue;
  error=ssx3_speech_schedule_choice_matches_mask(schedule,slot,index,argument_mask,&pass);if(error)return error;if(!pass)continue;
  error=ssx3_speech_candidates_build(schedule,banks,slot,index,mode,enabled,0,out,&pass);if(error){fprintf(stderr,"PLAYER_SPEECH_SELECT stage=build event=%08x slot=%u choice=%zu error=%d\n",pending->request.event_id,slot,index,error);return error;}if(!pass)continue;
  error=ssx3_speech_candidates_choose(schedule,banks,slot,index,mode,limit,bytes_per_second,out,&pass);if(error){fprintf(stderr,"PLAYER_SPEECH_SELECT stage=choose event=%08x slot=%u choice=%zu error=%d\n",pending->request.event_id,slot,index,error);return error;}if(pass){*choice=index;*selected=1;return 0;}
 }
 return 0;
}
int ssx3_speech_candidates_request(const struct ssx3_speech_schedule *schedule,const struct ssx3_speech_banks *banks,unsigned slot,const struct ssx3_speech_candidates *c,unsigned group,struct ssx3_speech_play_request *out)
{
 if(!schedule||!schedule->started||!banks||!c||!out||slot>=16||!schedule->pending[slot].active||group>=c->group_count)return EINVAL;
 const struct ssx3_speech_pending_event *pending=&schedule->pending[slot];const struct ssx3_speech_group_candidates *row=&c->groups[group];
 const struct ssx3_speech_bank_record *record;int error=selected_record(banks,c,group,&record);if(error)return error;
 struct ssx3_speech_event_bank *event=event_bank((struct ssx3_speech_schedule *)schedule,pending);if(!event)return ENOENT;
 const struct ssx3_speech_bank *bank=banks->slots[row->bank];uint32_t offset=record->start;
 if(row->selector!=-1)offset+=(uint32_t)(int32_t)row->selector*bank->variant_stride;
 *out=(struct ssx3_speech_play_request){row->bank,offset,record->length,pending->request.event_id,event->owner_token,bank->variant,event->category,c->records[row->current]};return 0;
}
void ssx3_speech_bank_take_record(struct ssx3_speech_bank *bank,uint8_t record,uint32_t live_flag)
{
 if(bank&&live_flag&&(bank->flags&0x80u)&&record<bank->record_count)
  bank->selection[record/8]&=(uint8_t)~(1u<<(record&7));
}
void ssx3_speech_bank_record_attempt(struct ssx3_speech_bank *bank,uint8_t record)
{
 if(!bank||!bank->history_count)return;
 if(bank->history_cursor<bank->history_count)bank->history[bank->history_cursor]=record;
 if(++bank->history_cursor>=bank->history_count)bank->history_cursor=0;
}
int ssx3_speech_prefetch_initial(struct ssx3_speech_schedule *schedule,struct ssx3_speech_banks *banks,unsigned group,int *selected)
{
 if(!schedule||!schedule->started||!banks||!selected||group>=8)return EINVAL;
 *selected=0;
 if(schedule->dispatch.building)return EBUSY;
 if(schedule->dispatch.held_bank)return EBUSY;
 struct ssx3_speech_dispatch *dispatch=&schedule->dispatch;int error=0;
  int root=-1;error=ssx3_speech_schedule_select(schedule,group,&root);if(error||root<0)return error;
  error=ssx3_speech_schedule_prepare(schedule,(unsigned)root);if(error)return error;
  memset(dispatch,0,sizeof *dispatch);dispatch->group=-1;dispatch->building=1;int index=root,found=0;
  while(index>=0){
   struct ssx3_speech_candidates candidates;size_t choice=0;found=0;
   error=ssx3_speech_select_event(schedule,banks,(unsigned)index,schedule->bytes_per_second,&candidates,&choice,&found);if(error){fprintf(stderr,"PLAYER_SPEECH_PREFETCH event=%08x slot=%d group=%u error=%d\n",schedule->pending[index].request.event_id,index,group,error);return error;}
   if(!found)break;
   if(dispatch->selected_count>=8||candidates.group_count>48-dispatch->request_count)return SPEECH_UNSUPPORTED();
   unsigned i=dispatch->selected_count;dispatch->group=(int32_t)group;
   dispatch->selected[i].event_id=schedule->pending[index].request.event_id;
   dispatch->selected[i].first=dispatch->request_count;dispatch->selected[i].count=candidates.group_count;
   for(unsigned g=0;g<candidates.group_count;g++){
    error=ssx3_speech_candidates_request(schedule,banks,(unsigned)index,&candidates,g,&dispatch->requests[dispatch->request_count]);if(error)return error;++dispatch->request_count;
   }
   ++dispatch->selected_count;index=schedule->pending[index].next;
  }
  error=ssx3_speech_schedule_finish(schedule,(unsigned)root);if(error)return error;dispatch->building=0;*selected=found;return 0;
}
int ssx3_speech_process_initial(struct ssx3_speech_schedule *schedule,struct ssx3_speech_banks *banks,struct ssx3_sound_speech *speech,unsigned group,const uint32_t *live_selection_flag,int32_t *group_count)
{
 if(!schedule||!schedule->started||!banks||!speech||!live_selection_flag||!group_count||group>=8)return EINVAL;
 *group_count=0;
 if(schedule->dispatch.building)return EBUSY;
 if(schedule->dispatch.held_bank&&schedule->dispatch.group!=(int32_t)group)return EBUSY;
 if(schedule->reading){schedule->reading=0;return 0;}schedule->reading=1;
 struct ssx3_speech_dispatch *dispatch=&schedule->dispatch;int error=0;
 if(dispatch->group!=(int32_t)group||!dispatch->selected_count){int found=0;error=ssx3_speech_prefetch_initial(schedule,banks,group,&found);if(error||!found)goto done;}
 while(dispatch->current<dispatch->selected_count){
  unsigned i=dispatch->current;
  while(dispatch->current_request<dispatch->selected[i].count){
   struct ssx3_speech_play_request *request=&dispatch->requests[dispatch->selected[i].first+dispatch->current_request];
   if(!dispatch->held_bank){error=ssx3_speech_bank_operation_begin(banks,request->bank_slot,&dispatch->held_bank);if(error)goto done;}
   struct ssx3_speech_bank *bank=dispatch->held_bank;
   if(!dispatch->selection_taken){ssx3_speech_bank_take_record(bank,request->record,*live_selection_flag);dispatch->selection_taken=1;}
   int32_t game_result;error=ssx3_sound_speech_play_from_update(speech,request,&game_result);
   if(error){fprintf(stderr,"PLAYER_SPEECH_PLAY event=%08x bank=%d record=%u request=%u error=%d\n",request->event_id,request->bank_slot,request->record,dispatch->current_request,error);goto done;}ssx3_speech_bank_record_attempt(bank,request->record);
   ssx3_speech_bank_operation_end(bank);dispatch->held_bank=NULL;dispatch->selection_taken=0;++dispatch->current_request;
  }
  if(i==0){error=ssx3_speech_schedule_note_started(schedule,group,dispatch->selected[i].event_id);if(error)goto done;}
  dispatch->group_count+=(int32_t)dispatch->selected[i].count;dispatch->current++;dispatch->current_request=0;
 }
 *group_count=dispatch->group_count;memset(dispatch,0,sizeof *dispatch);dispatch->group=-1;
done:schedule->reading=0;return error;
}
