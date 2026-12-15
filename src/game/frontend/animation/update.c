#include "frontend/animation/update.h"
#include "frontend/animation/owner.h"
#include "frontend/animation/evaluate.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/animation/select.h"
#include "player/state/owner.h"
#include "player/animation/events.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void activate(struct ssx3_menu_animation_node *node,uint32_t key)
{
 unsigned shift=key&255u;
 uint64_t bit=shift<64?(UINT64_C(1)<<shift):0;
 node->event_new|=bit&~node->event_active;node->event_active|=bit;
}
static void event_at(struct ssx3_menu_animation_node *node,float time)
{
 for(struct ssx3_menu_animation_modifier *m=node->modifiers;m;m=m->next)
  if(!m->is_filter&&ssx3_native_float_equal(time,m->value))activate(node,m->key);
}
static void filters(struct ssx3_menu_animation_node *node)
{
 node->events_wrapped=1;
 for(struct ssx3_menu_animation_modifier *m=node->modifiers;m;m=m->next)
  if(m->is_filter)activate(node,m->key);
}
static void interval(struct ssx3_menu_animation_node *node,float from,float to)
{
 if(ssx3_native_float_equal(from,to))return;
 enum ssx3_numeric_order direction=ssx3_native_original_compare_f32(from,to);
 int forward=direction==SSX3_NUM_LESS||direction==SSX3_NUM_EQUAL;
 for(struct ssx3_menu_animation_modifier *m=node->modifiers;m;m=m->next) {
  if(m->is_filter)continue;
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(m->value,forward?from:to);
  if(forward) {
   if(a!=SSX3_NUM_GREATER)continue;
   enum ssx3_numeric_order b=ssx3_native_original_compare_f32(m->value,to);
   if(b==SSX3_NUM_LESS||b==SSX3_NUM_EQUAL)activate(node,m->key);
  } else {
   if(a==SSX3_NUM_LESS||a==SSX3_NUM_UNORDERED)continue;
   enum ssx3_numeric_order b=ssx3_native_original_compare_f32(m->value,from);
   if(b==SSX3_NUM_LESS)activate(node,m->key);
  }
 }
}
static void update_channel_index(struct ssx3_menu_animation_node *node,unsigned index,float delta)
{
 float old=node->channel[index].time,end=node->channel[index].end_time,rate;
 memcpy(&rate,&node->transform_parameter,sizeof rate);
 double t=ssx3_native_pc24_mul_pair_extended(node->channel[index].speed,rate);
 t=ssx3_native_pc24_mul_extended(t,delta);
 t=ssx3_native_pc24_add_memory_extended(t,old);
 float next=ssx3_native_pc24_store_extended(t);
 if(index==0){node->event_new=0;node->events_wrapped=0;
  if(node->changed){event_at(node,old);node->changed=0;} }
 enum ssx3_numeric_order zero=ssx3_native_original_compare_f32(next,0.0f);
 if(node->channel[index].mode==0) {
  if(zero==SSX3_NUM_LESS||zero==SSX3_NUM_EQUAL) {
   next=0.0f;if(index==0){filters(node);interval(node,old,next);}
  } else {
   enum ssx3_numeric_order last=ssx3_native_original_compare_f32(next,end);
   if(last==SSX3_NUM_GREATER||last==SSX3_NUM_EQUAL) {
    next=end;if(index==0){filters(node);interval(node,old,next);}
   } else if(index==0)interval(node,old,next);
  }
 } else {
  int wrap=zero==SSX3_NUM_LESS;
  if(!wrap) {
   enum ssx3_numeric_order last=ssx3_native_original_compare_f32(next,end);
   wrap=last==SSX3_NUM_GREATER||last==SSX3_NUM_EQUAL;
  }
  if(!wrap){if(index==0)interval(node,old,next);}
  else {
   float quotient=ssx3_native_original_div_f32(next,end);
   int32_t cycles=ssx3_native_original_floor_i32_f32(quotient);
   float cycle_f=ssx3_native_original_i32_f32(cycles);
   double product=ssx3_native_pc24_mul_pair_extended(cycle_f,end);
   next=ssx3_native_pc24_store_extended(
      ssx3_native_pc24_subtract_reverse_memory(product,next));
   if(index==0){
   filters(node);
   if(cycles>1)interval(node,0.0f,end);
   else if(cycles< -1)interval(node,end,0.0f);
   else if(cycles==1) {
    enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(next,old);
    if(cmp==SSX3_NUM_LESS||cmp==SSX3_NUM_UNORDERED) {
     interval(node,old,end);interval(node,0.0f,next);
    } else interval(node,0.0f,end);
   } else if(cycles== -1) {
    enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(next,old);
    if(cmp==SSX3_NUM_GREATER||cmp==SSX3_NUM_UNORDERED) {
     interval(node,old,0.0f);interval(node,end,next);
    } else interval(node,end,0.0f);
   }
   }
  }
 }
 node->channel[index].time=next;
}
static void update_channel(struct ssx3_menu_animation_node *node,float delta)
{update_channel_index(node,0,delta);}
static int update_transition(struct ssx3_menu_animation_node *node,float delta)
{
 if(ssx3_native_float_equal(node->transition_remaining,0.0f))return 0;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(node->transition_remaining,delta);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL) {
  node->gain=node->target_gain;node->transition_remaining=0.0f;
  return node->transition_removes!=0;
 }
 double difference=ssx3_native_pc24_sub_extended(node->target_gain,node->gain);
 double fraction=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(delta),node->transition_remaining);
 double gain=ssx3_native_pc24_mul_registers(difference,fraction);
 node->gain=ssx3_native_pc24_add_store(gain,node->gain);
 node->transition_remaining=ssx3_native_original_sub_f32(node->transition_remaining,delta);
 return 0;
}
static void remove_node(struct ssx3_menu_animation_list *list,struct ssx3_menu_animation_node *node)
{
 struct ssx3_menu_animation_node **p=&list->head;
 while(*p&&*p!=node)p=&(*p)->next;
 if(!*p)return;
 *p=node->next;--list->count;
 while(node->modifiers){struct ssx3_menu_animation_modifier *m=node->modifiers;node->modifiers=m->next;free(m);}
 free(node);
}
int ssx3_menu_animation_update(struct ssx3_menu_animation_owner *owner,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,uint32_t mask,const float identity[8],float elapsed)
{
 if(!owner||!owner->lists||!process||!catalog||!random||!identity)return 0;
 for(unsigned l=0;l<6;l++)for(struct ssx3_menu_animation_node *n=owner->lists[l].head;n;n=n->next){
  if(n->identifier>=SSX3_ANIMATION_SELECTION_COUNT)return 0;
  const struct ssx3_animation_game_metadata *m=&process->metadata[n->identifier];
  if(m->update_kind>2||(m->completion_kind!=0&&m->completion_kind!=5&&m->completion_kind!=10)||!n->channel[0].enabled||n->channel[0].mode>1)return 0;
 }
 for(unsigned l=0;l<6;l++) {
  struct ssx3_menu_animation_node *n=owner->lists[l].head;
  while(n) {
   struct ssx3_menu_animation_node *next=n->next;
   float delta=ssx3_native_original_mul_f32(elapsed,0x1.111112p-6f);
   update_channel(n,delta);
   if(update_transition(n,delta))remove_node(&owner->lists[l],n);
   n=next;
  }
 }
 if(ssx3_menu_animation_evaluate(owner)!=SSX3_MENU_ANIMATION_EVAL_OK)return 0;
 struct {struct ssx3_menu_animation_node *node;unsigned list;} pending[64];size_t used=0;
 for(unsigned l=0;l<6;l++)for(struct ssx3_menu_animation_node *n=owner->lists[l].head;n;n=n->next)
  if(n->event_active&(UINT64_C(1)<<63)){
   if(used==64)return 0;pending[used].node=n;pending[used].list=l;++used;
  }
 for(size_t i=0;i<used;i++){
  unsigned l=pending[i].list;struct ssx3_menu_animation_node *node=pending[i].node,*live=owner->lists[l].head;
  while(live&&live!=node)live=live->next;if(!live)return 0;
  if(process->metadata[node->identifier].completion_kind==0){remove_node(&owner->lists[l],node);owner->current[l]=0x1b6u;}
  else{
   uint64_t bit=UINT64_C(1)<<63;node->event_active&=~bit;node->event_new|=bit;
   uint32_t selection=process->metadata[node->identifier].completion_kind==5?0x1b4u:0x1b2u;
   uint32_t resolved,result;
   if(ssx3_menu_animation_select(catalog,selection,mask,random,&resolved)!=SSX3_MENU_ANIMATION_SELECTED)return 0;
   if(!ssx3_animation_process_apply(process,owner,selection,resolved,0,-1.0f,identity,&result))return 0;
   owner->current[l]=result;
  }
 }
 return 1;
}

/*27EB0/27BA0: live lean selects adjacent authored clips. Unordered values
 * take the original final interval; do not clamp or interpolate game time. */
static int rider_blend(struct ssx3_menu_animation_node *node,
 struct ssx3_animation_process *process,const struct ssx3_player *player,float delta)
{
 uint32_t a,b,c,d,e;
 switch(node->identifier){
 case 6:a=14;b=13;c=10;d=11;e=12;break;
 case 8:a=22;b=21;c=18;d=19;e=20;break;
 case 14:a=32;b=31;c=27;d=29;e=30;break;
 case 15:a=32;b=31;c=28;d=29;e=30;break;
 default:a=9;b=8;c=5;d=6;e=7;break;
 }
 float value=player->channels[SSX3_PLAYER_CHANNEL_1].current;
 if(player->current_stance)value=ssx3_native_original_negate_f32(value);
 uint32_t first,second;double t=ssx3_native_pc24_load_extended(value);
 if(ssx3_native_original_compare_f32(value,0.5f)==SSX3_NUM_GREATER){
  first=e;second=d;t=ssx3_native_pc24_sub_memory_extended(t,0.5f);
  t=ssx3_native_pc24_divide_memory(t,0.5f);
 }else if(ssx3_native_original_compare_f32(value,0.0f)==SSX3_NUM_GREATER){
  first=d;second=c;t=ssx3_native_pc24_add_registers(t,t);
 }else if(ssx3_native_original_compare_f32(value,-0.5f)==SSX3_NUM_GREATER){
  first=c;second=b;t=ssx3_native_pc24_add_registers(t,t);
  t=ssx3_native_pc24_add_memory_extended(t,1.0f);
 }else{
  first=b;second=a;t=ssx3_native_pc24_add_memory_extended(t,1.0f);
  t=ssx3_native_pc24_divide_memory(t,0.5f);
 }
 float weight=ssx3_native_pc24_store_extended(t);
 uint32_t selector=process->selector[first];
 if(node->channel[0].clip_selector!=selector){
  float normalized=ssx3_native_original_div_f32(node->channel[0].time,node->channel[0].end_time);
  if(!ssx3_menu_animation_channel_set_clip(node,0,selector,process->registry))return ENODATA;
  node->channel[0].time=ssx3_native_original_mul_f32(node->channel[0].end_time,normalized);
  node->changed=1;
 }
 if(!ssx3_menu_animation_channel_set_clip(node,1,process->selector[second],process->registry))return ENODATA;
 node->channel[0].weight=weight;
 node->channel[1].weight=ssx3_native_original_sub_f32(1.0f,weight);
 node->channel[0].mode=1;update_channel(node,delta);
 float normalized=ssx3_native_original_div_f32(node->channel[0].time,node->channel[0].end_time);
 node->channel[1].time=ssx3_native_original_mul_f32(node->channel[1].end_time,normalized);
 node->changed=1;return 0;
}
/*28390/27D50 plays137 once, then changes to the actual looping138 clip. */
static int rider_intro_loop(struct ssx3_menu_animation_node *node,
 struct ssx3_animation_process *process,float delta)
{
 if(node->channel[0].clip_selector==process->selector[137]){
  node->channel[0].mode=0;update_channel(node,delta);
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(node->channel[0].time,node->channel[0].end_time);
  if(order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL){
   if(!ssx3_menu_animation_channel_set_clip(node,0,process->selector[138],process->registry))return ENODATA;
   node->channel[0].mode=1;node->channel[0].time=0.0f;node->changed=1;
  }
 }else update_channel(node,delta);
 return 0;
}
/*28B50 kind15 ->28480 ->27A80: three authored clips blend from wake.
 * Channel0 is the fixed middle clip; channel1 is the signed-side clip.
 *20F380 preserves enabled-channel time, then the original clock advances. */
static int rider_lean_blend(struct ssx3_menu_animation_node *node,
 struct ssx3_animation_process *process,const struct ssx3_player *p,float delta)
{
 double x=ssx3_native_pc24_load_extended(p->channels[SSX3_PLAYER_WAKE_2E4].current);
 x=ssx3_native_pc24_add_registers(x,x);
 float amount=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(x,1.0f));
 if(ssx3_native_original_compare_f32(amount,-1.0f)==SSX3_NUM_LESS)amount=-1.0f;
 else if(ssx3_native_original_compare_f32(amount,1.0f)==SSX3_NUM_GREATER)amount=1.0f;
 uint32_t middle=node->identifier==0x1cu?0x30u:0x3au;
 int positive=ssx3_native_original_compare_f32(amount,0.0f)==SSX3_NUM_GREATER;
 uint32_t side=node->identifier==0x1cu?(positive?0x32u:0x31u):(positive?0x3bu:0x3cu);
 if(!ssx3_menu_animation_channel_set_clip(node,0,process->selector[middle],process->registry)||
    !ssx3_menu_animation_channel_set_clip(node,1,process->selector[side],process->registry))return ENODATA;
 if(!positive)amount=ssx3_native_original_negate_f32(amount);
 node->channel[0].weight=ssx3_native_original_sub_f32(1.0f,amount);node->channel[1].weight=amount;
 node->channel[0].mode=1;update_channel(node,delta);
 float normalized=ssx3_native_original_div_f32(node->channel[0].time,node->channel[0].end_time);
 node->channel[1].time=ssx3_native_original_mul_f32(node->channel[1].end_time,normalized);
 node->changed=1;return 0;
}
/*27E40/27F90/28020 ->27A80: authored three-clip signed blend. */
static int rider_three_way(struct ssx3_menu_animation_node *node,struct ssx3_animation_process *process,
 const struct ssx3_player *p,float delta,uint32_t kind)
{
 uint32_t middle,left,right;float amount;
 if(kind==3){
  amount=p->channels[SSX3_PLAYER_CHANNEL_1].current;
  if(p->current_stance)amount=ssx3_native_original_negate_f32(amount);
  if(node->identifier==7){middle=0xf;left=0x11;right=0x10;}
  else {middle=node->identifier==10?0x17:0x18;left=0x1a;right=0x19;}
 }else if(kind==5){
  amount=p->channels[SSX3_PLAYER_CHANNEL_6].current;
  if(p->current_stance)amount=ssx3_native_original_negate_f32(amount);
  if(node->identifier==0x12){middle=0x3f;left=0x41;right=0x40;}
  else if(node->identifier==0x13){middle=0x42;left=0x44;right=0x43;}
  else {middle=0x45;left=0x47;right=0x46;}
 }else{
  amount=p->channels[SSX3_PLAYER_BEND_284].current;
  if(!p->current_stance)amount=ssx3_native_original_negate_f32(amount);
  middle=0x21;left=0x24;right=0x22;
 }
 int positive=ssx3_native_original_compare_f32(amount,0.0f)==SSX3_NUM_GREATER;
 if(!ssx3_menu_animation_channel_set_clip(node,0,process->selector[middle],process->registry)||
    !ssx3_menu_animation_channel_set_clip(node,1,process->selector[positive?right:left],process->registry))return ENODATA;
 if(!positive)amount=ssx3_native_original_negate_f32(amount);
 node->channel[0].weight=ssx3_native_original_sub_f32(1.0f,amount);node->channel[1].weight=amount;
 node->channel[0].mode=1;update_channel(node,delta);
 float normalized=ssx3_native_original_div_f32(node->channel[0].time,node->channel[0].end_time);
 node->channel[1].time=ssx3_native_original_mul_f32(node->channel[1].end_time,normalized);node->changed=1;
 return 0;
}
/*28120,283C0,28500 and285C0 set absolute channel0 time (20EA60) and run the node's
 * fade, not20F680 time/event advancement.283C0 reads the start subowner's
 * +10 via Physics+2C0, NOT Player's unrelated channel at+2C0. */
static void rider_absolute_sample(struct ssx3_menu_animation_node *n,const struct ssx3_player *p,uint32_t kind)
{
 float amount=kind==8?p->physics.animation_state.current:p->channels[SSX3_PLAYER_CHANNEL_10].current;
 if(kind==7){
  float first=p->channels[SSX3_PLAYER_ANIMATION_314].current;
  float second=p->channels[SSX3_PLAYER_ANIMATION_320].current;
  uint32_t first_bits,second_bits;memcpy(&first_bits,&first,4);memcpy(&second_bits,&second,4);
  first_bits&=UINT32_C(0x7fffffff);second_bits&=UINT32_C(0x7fffffff);
  memcpy(&first,&first_bits,4);memcpy(&second,&second_bits,4);
  amount=ssx3_native_original_compare_f32(first,second)==SSX3_NUM_GREATER?first:second;
 }
 if(kind==13){
  amount=p->channels[SSX3_PLAYER_CHANNEL_12].current;
  uint32_t bits;memcpy(&bits,&amount,4);bits&=0x7fffffffu;memcpy(&amount,&bits,4);
  if(n->identifier==0x25u||n->identifier==0x26u)amount=ssx3_native_original_sub_f32(1.0f,amount);
 }
 if(kind==13||(kind==14&&(n->identifier==0x19u||n->identifier==0x21u))){
  /*The two lean return clips use the clamped complement. Unordered
   * comparisons leave the original NaN untouched. */
  if(kind==14)amount=ssx3_native_original_sub_f32(1.0f,amount);
  if(ssx3_native_original_compare_f32(amount,0.0f)==SSX3_NUM_LESS)amount=0.0f;
  else if(ssx3_native_original_compare_f32(amount,1.0f)==SSX3_NUM_GREATER)amount=1.0f;
 }
 n->channel[0].time=ssx3_native_original_mul_f32(n->channel[0].end_time,amount);
 n->changed=1;
}
/*28430→279D0: select the authored wall lean side and sample directly at
 *end-time times the real channel7 magnitude. Only its fade clock advances. */
static int rider_wall_sample(struct ssx3_menu_animation_node *n,struct ssx3_animation_process *process,const struct ssx3_player *p,uint32_t kind)
{
 float amount=p->channels[kind==10?SSX3_PLAYER_CHANNEL_6:SSX3_PLAYER_CHANNEL_7].current;
 int negative=ssx3_native_original_compare_f32(amount,0.0f)==SSX3_NUM_LESS;
 uint32_t name;
 if(kind==10){
  uint32_t base=n->identifier==0xdau?0x16au:n->identifier==0xe2u?0x173u:n->identifier==0xeau?0x17cu:0x185u;
  name=base+(unsigned)negative;
 }else name=(n->identifier==0x2du?0x161u:0x15bu)-(unsigned)negative;
 if(!ssx3_menu_animation_channel_set_clip(n,0,process->selector[name],process->registry))return ENODATA;
 float time=ssx3_native_original_mul_f32(n->channel[0].end_time,amount);
 n->channel[0].time=negative?ssx3_native_original_negate_f32(time):time;n->changed=1;return 0;
}
/* 281D0: retain the current clip on channel 0, bind the authored
 * directional overlay on channel 1, then advance that channel's real clock. */
static int rider_air_offset(struct ssx3_menu_animation_node *n,struct ssx3_animation_process *process,
 const struct ssx3_player *p,float elapsed,float delta)
{
 static const uint32_t names[8]={0xa5u,0xabu,0xa8u,0xacu,0xa6u,0xaau,0xa7u,0xa9u};
 uint32_t index=n->identifier>=0x129u&&n->identifier<=0x130u?n->identifier-0x129u:0u;
 if(!ssx3_menu_animation_channel_set_clip(n,1,process->selector[names[index]],process->registry))return ENODATA;
 n->channel[1].mode=1;
 float first=p->channels[SSX3_PLAYER_CHANNEL_14].current,second=p->channels[SSX3_PLAYER_CHANNEL_13].current;
 uint32_t bits;memcpy(&bits,&first,4);bits&=0x7fffffffu;memcpy(&first,&bits,4);
 memcpy(&bits,&second,4);bits&=0x7fffffffu;memcpy(&second,&bits,4);
 float amount=ssx3_native_original_compare_f32(first,second)==SSX3_NUM_GREATER?first:second;
 if(ssx3_native_original_compare_f32(amount,0.0f)==SSX3_NUM_LESS)amount=0.0f;
 else if(ssx3_native_original_compare_f32(amount,1.0f)==SSX3_NUM_GREATER)amount=1.0f;
 double weight=ssx3_native_pc24_mul_pair_extended(amount,0.75f);
 float overlay=ssx3_native_pc24_add_store(weight,0.25f);
 n->channel[0].weight=ssx3_native_original_sub_f32(1.0f,overlay);
 n->channel[1].weight=overlay;
 n->channel[0].time=ssx3_native_original_mul_f32(n->channel[0].end_time,elapsed);
 n->changed=1;update_channel_index(n,1,delta);
 return 0;
}
static int player_animation_run(struct ssx3_menu_animation_owner *owner,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,uint32_t mask,int filter,float elapsed,float delta_seconds,int delta_supplied,
 const float identity[8],const struct ssx3_player *player)
{
 if(!owner||!owner->lists||!process||!catalog||!random||!identity||!player)return EINVAL;
 if(player->view_icon_class&&player->animation_events_enabled){
  int error=ssx3_player_rider_sound_admit(player);if(error)return error;
 }
 /*28B50 reads record+4;288F0 reads+8. Record+0 is category, not dispatch.
  * Unimplemented update/completion effects still refuse before mutation. */
 for(unsigned l=0;l<6;l++)for(struct ssx3_menu_animation_node *n=owner->lists[l].head;n;n=n->next){
  if(n->identifier>=SSX3_ANIMATION_SELECTION_COUNT)return ENOTSUP;
  const struct ssx3_animation_game_metadata *m=&process->metadata[n->identifier];
    if((m->update_kind!=0&&m->update_kind!=1&&m->update_kind!=2&&m->update_kind!=3&&m->update_kind!=4&&m->update_kind!=5&&m->update_kind!=6&&m->update_kind!=7&&m->update_kind!=8&&m->update_kind!=9&&m->update_kind!=10&&m->update_kind!=11&&m->update_kind!=12&&m->update_kind!=13&&m->update_kind!=14&&m->update_kind!=15)||
       (m->completion_kind!=0&&m->completion_kind!=1&&m->completion_kind!=2&&m->completion_kind!=3&&m->completion_kind!=4&&m->completion_kind!=5&&m->completion_kind!=6&&m->completion_kind!=7&&m->completion_kind!=8&&m->completion_kind!=9)||
     !n->channel[0].enabled||n->channel[0].mode>1)return ENOTSUP;
 }
 for(unsigned l=0;l<6;l++){
  struct ssx3_menu_animation_node *n=owner->lists[l].head;
  while(n){
   struct ssx3_menu_animation_node *next=n->next;
   float delta=delta_supplied?delta_seconds:ssx3_native_original_mul_f32(elapsed,0x1.111112p-6f);
    uint32_t kind=process->metadata[n->identifier].update_kind;int error=0;
    if(kind==3||kind==5||kind==6)error=rider_three_way(n,process,player,delta,kind);
    else if(kind==4)error=rider_blend(n,process,player,delta);
    else if(kind==11)error=rider_air_offset(n,process,player,elapsed,delta);
    else if(kind==12)error=rider_intro_loop(n,process,delta);
    else if(kind==15)error=rider_lean_blend(n,process,player,delta);
    else if(kind==9||kind==10)error=rider_wall_sample(n,process,player,kind);
    else if(kind==7||kind==8||kind==13||kind==14)rider_absolute_sample(n,player,kind);
    else update_channel(n,delta);
    if(error)return error;
   if(update_transition(n,delta))remove_node(&owner->lists[l],n);
    else {int error=ssx3_player_rider_sound_events(owner,n,player);if(error)return error;}
   n=next;
  }
 }
  enum ssx3_menu_animation_eval_result evaluated=ssx3_menu_animation_evaluate_filtered(owner,filter);
  if(evaluated!=SSX3_MENU_ANIMATION_EVAL_OK)return ssx3_menu_animation_eval_error(owner,evaluated,EIO,ENOTSUP);
 struct {struct ssx3_menu_animation_node *node;unsigned list;} pending[32];size_t used=0;
 for(unsigned l=0;l<6;l++)for(struct ssx3_menu_animation_node *n=owner->lists[l].head;n;n=n->next)
  if(n->event_active&(UINT64_C(1)<<63)){
   if(used==32){fprintf(stderr,"PLAYER_ANIMATION_OVERFLOW pending=%zu list=%u\n",used,l);return EOVERFLOW;}pending[used].node=n;pending[used].list=l;++used;
  }
 for(size_t i=0;i<used;i++){
  unsigned list=pending[i].list;struct ssx3_menu_animation_node *old=pending[i].node;
  /* A prior real installation can retire another captured node. Refuse its
   * stale callback rather than dereference released native storage. */
  struct ssx3_menu_animation_node *live=owner->lists[list].head;
  while(live&&live!=old)live=live->next;
  if(!live)return EINVAL;
    uint32_t completion=process->metadata[old->identifier].completion_kind;
    if(completion==0){
     /*Actual completion0->27690 removes this node and publishes1B6. */
     remove_node(&owner->lists[list],old);owner->current[list]=0x1b6u;
    }else{
     /*27650/27620 ->20E420. Consume bit63, then select5 or the real
      * Player398-dependent lean with normal authored fade/matching. The old node
      * remains owned until that actual transition retires it. */
     static const uint16_t spin_next[18]={0x121,0x122,0x123,0x124,0x125,0x126,0x127,0x128,
      0x1b6,0x121,0x122,0x124,0x124,0x1b6,0x121,0x122,0x123,0x124};
     uint32_t selection=completion==1?0x11fu:completion==2?
      (old->identifier>=0x10du&&old->identifier<=0x11eu?spin_next[old->identifier-0x10du]:0x1b6u):
      /* Player's actual 288D0 binding clears Rider+74. The shared scene is
       * Source+64; only frontend 27720 binds a non-NULL +74. */
      completion==5?0x11fu:completion==9?(player->animation_state_398==1?0x1cu:0x24u):
      completion==6?(old->identifier==0x45u?0x14u:old->identifier==0x46u?0x13u:0x12u):completion==7?3u:completion==8?0x13u:5u;
     float old_gain=old->gain,old_target=old->target_gain,old_duration=old->transition_remaining;
     if(completion==2&&selection==0x1b6u){owner->current[list]=selection;continue;}
     uint64_t bit=UINT64_C(1)<<63;old->event_active&=~bit;old->event_new|=bit;
     int replace=completion==1||completion==2||completion==3||completion==7||completion==8;
     if(replace)remove_node(&owner->lists[list],old);
     uint32_t resolved,result;
     enum ssx3_menu_animation_select_result selected=ssx3_menu_animation_select(catalog,selection,mask,random,&resolved);
     if(selected==SSX3_MENU_ANIMATION_DIVIDE_BY_ZERO)return EDOM;
     if(selected!=SSX3_MENU_ANIMATION_SELECTED)return EINVAL;
     if(!ssx3_animation_process_apply(process,owner,selection,resolved,0,-1.0f,identity,&result))return EIO;
     owner->current[list]=result;
     if(replace){struct ssx3_menu_animation_node *created=owner->lists[list].head;
      if(!created)return ENODATA;
      created->gain=created->target_gain=old_gain;
      if(!ssx3_native_float_equal(old_duration,0.0f)){
       created->target_gain=old_target;created->transition_remaining=old_duration;created->transition_removes=0;
      }
     }
    }
 }
 return 0;
}

int ssx3_player_animation_update_timed(struct ssx3_menu_animation_owner *owner,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,uint32_t mask,int filter,float elapsed,float delta_seconds,
 const float identity[8],const struct ssx3_player *player)
{return player_animation_run(owner,process,catalog,random,mask,filter,elapsed,delta_seconds,1,identity,player);}
int ssx3_player_animation_update(struct ssx3_menu_animation_owner *owner,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,uint32_t mask,int filter,float elapsed,
 const float identity[8],const struct ssx3_player *player)
{return player_animation_run(owner,process,catalog,random,mask,filter,elapsed,0.0f,0,identity,player);}
