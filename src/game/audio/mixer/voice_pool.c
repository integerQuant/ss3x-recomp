#include "audio/mixer/voice_pool.h"
#include "services/numeric/renderer_numeric.h"
#include "audio/mixer/layer.h"
#include "audio/effects/hardware_gain.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* These operations run under the owning sound actor's actual audio lock.
 * The backend and source callbacks are not admitted by this candidate. */
int ssx3_audio_voice_pool_open(struct ssx3_audio_voice_pool *p,struct ssx3_audio_channel_actor *a,struct ssx3_audio_voice_process_state *process)
{
 if(!p||!a||!process||p->slots||p->groups||!a->slots||!a->slot_count||a->slot_count>256)return EINVAL;
 int error=ssx3_native_audio_actor_lock(a);if(error)return error;
 if(a->effect_pool||a->mix_pending||a->render_pending){ssx3_native_audio_actor_unlock(a);return EBUSY;}
 p->actor=a;p->process=process;p->slots=a->slots;p->count=a->slot_count;a->effect_pool=p;
 /* 190C63 clears the entire audio heap before its allocator is initialized;
  * the slot allocation made at 190CC7 is therefore initially zero. */
 p->initialized=1;
 return ssx3_native_audio_actor_unlock(a);
}
static void clear_slot(struct ssx3_audio_voice_pool *p,size_t index)
{
 struct ssx3_audio_channel_slot *s=&p->slots[index];
 struct ssx3_audio_voice_group *g=s->group;
 s->group=NULL;s->kind=SSX3_AUDIO_CHANNEL_FREE;s->state=0;s->event_tag=0;s->event_last=0;s->age=p->actor->time;
 if(g){
  unsigned i;
  for(i=0;i<g->count;i++)if(p->slots[g->slots[i]].group==g)break;
  if(i==g->count){
   struct ssx3_audio_voice_group **link=&p->groups;
   while(*link&&*link!=g)link=&(*link)->next;
   if(*link==g){*link=g->next;free(g);}
  }
 }
}
/* 191A30 can keep the last primary slot in state 2 until a sibling
 * primary retires; every scan uses the current physical slot contents. */
static void retire_slot(struct ssx3_audio_voice_pool *p,size_t index)
{
 struct ssx3_audio_channel_slot *s=&p->slots[index];
 uint8_t tag=s->event_tag;
 if(!tag){clear_slot(p,index);return;}
 size_t last=p->count,active=0;
 for(size_t i=0;i<p->count;i++){
  struct ssx3_audio_channel_slot *t=&p->slots[i];
  if(t->event_tag==tag&&t->state&&t->group&&t->group->slots[0]==i){
   active++;if(t->event_last)last=i;
  }
 }
 if(active==1){clear_slot(p,index);return;}
 if(last<p->count&&p->slots[last].state==2&&last!=index&&active==2){
  clear_slot(p,index);clear_slot(p,last);return;
 }
 if(last==index&&last<p->count&&p->slots[last].state==1){
  p->slots[last].state=2;return;
 }
 clear_slot(p,index);
}
static int stop_one(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g)
{
 if(!p||!g||!g->count||g->external_effects)return EBUSY;
 if(g->stopped)return 0;
 if(p->mixer_channels>6)return ENOTSUP;
 for(unsigned i=0;i<g->count;i++){
  struct ssx3_audio_software_component *c=&g->component[i];
  if(c->active&&!g->hardware_family){
   /* 195FD0 stores the mono tail first, then each live bus, before
    * releasing the component's decoder/effect nodes. */
   p->process->mixer_tail=ssx3_native_original_mul_add_f32(c->mono_gain,c->last_sample,p->process->mixer_tail);
   for(unsigned j=0;j<p->mixer_channels;j++)
    p->process->mixer_bus_tail[j]=ssx3_native_original_mul_add_f32(c->last_sample,c->previous_bus_gain[j],p->process->mixer_bus_tail[j]);
  }
  c->active=0;
  c->gain_channel_ready=0;
  ssx3_audio_bank_rate_close(&g->rate[i]);ssx3_audio_lowpass_close(&c->lowpass);ssx3_audio_highpass_close(&c->highpass);ssx3_audio_hardware_filter_close(&c->hardware_filter);
 }
 if(g->voice.bank&&!ssx3_audio_bank_voice_close(&g->voice))return EBUSY;
 g->envelope=NULL;
 uint16_t slots[2]={g->slots[0],g->slots[1]};unsigned count=g->count;
 g->stopped=1;
 for(unsigned i=0;i<count;i++)retire_slot(p,slots[i]);
 return 0;
}
static int finish_component_locked(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g,unsigned channel)
{
 if(!p||!g||channel>=g->count||!g->component[channel].active||g->external_effects||p->mixer_channels>6)return EINVAL;
 struct ssx3_audio_software_component *c=&g->component[channel];
 if(!g->hardware_family){
  p->process->mixer_tail=ssx3_native_original_mul_add_f32(c->mono_gain,c->last_sample,p->process->mixer_tail);
  for(unsigned i=0;i<p->mixer_channels;i++)
   p->process->mixer_bus_tail[i]=ssx3_native_original_mul_add_f32(c->last_sample,c->previous_bus_gain[i],p->process->mixer_bus_tail[i]);
 }
 c->active=0;c->gain_channel_ready=0;ssx3_audio_bank_rate_close(&g->rate[channel]);ssx3_audio_lowpass_close(&c->lowpass);ssx3_audio_highpass_close(&c->highpass);ssx3_audio_hardware_filter_close(&c->hardware_filter);
 unsigned still_active=0;
 for(unsigned i=0;i<g->count;i++)still_active|=g->component[i].active;
 if(!still_active){
  if(g->voice.bank&&!ssx3_audio_bank_voice_close(&g->voice))return EBUSY;
  g->envelope=NULL;
  g->stopped=1;
 }
 size_t slot=g->slots[channel];
 retire_slot(p,slot);return 0;
}
int pool_release_locked(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g)
{
 if(!p||!g||!g->count)return EINVAL;
 if(p->actor->mix_pending||p->actor->render_pending)return EBUSY;
 size_t root=g->slots[0];
 if(root>=p->count||p->slots[root].group!=g)return EINVAL;
 uint8_t tag=p->slots[root].event_tag;
 if(!tag)return stop_one(p,g);
 /* No source/device callbacks are admitted until their owners are joined. */
 for(size_t i=0;i<p->count;i++){
  struct ssx3_audio_channel_slot *s=&p->slots[i];
  if(s->event_tag==tag&&s->state==1&&s->group&&s->group->slots[0]==i&&
     s->group->external_effects)return ENOTSUP;
 }
 size_t cursor=0;
 while(cursor<p->count){
  tag=p->slots[root].event_tag;
  if(!tag)break;
  struct ssx3_audio_channel_slot *s=&p->slots[cursor++];
  if(s->event_tag==tag&&s->state==1&&s->group&&s->group->slots[0]==cursor-1){
   int error=stop_one(p,s->group);if(error)return error;
  }
 }
 return 0;
}
/* 18DE50 walks the live physical slots and asks 18E6B0 to retire the
 * matching event. pool_release_locked follows its live event membership. */
int ssx3_audio_voice_pool_retire_bank_locked(struct ssx3_audio_voice_pool *p,int16_t bank_slot)
{
 if(!p||!p->actor||bank_slot<0)return EINVAL;
 for(size_t i=0;i<p->count;i++){
  struct ssx3_audio_voice_group *g=p->slots[i].group;
  if(g&&g->bank_slot==bank_slot){int error=pool_release_locked(p,g);if(error)return error;}
 }
 return 0;
}
int pool_close_locked(struct ssx3_audio_voice_pool *p)
{
 if(!p)return EINVAL;
 if(p->groups)return EBUSY;
 struct ssx3_audio_channel_actor *actor=p->actor;
 if(actor->mix_pending||actor->render_pending)return EBUSY;
 actor->effect_pool=NULL;memset(p,0,sizeof *p);return 0;
}
static int selected(const uint16_t *slots,unsigned used,size_t candidate)
{for(unsigned i=0;i<used;i++)if(slots[i]==candidate)return 1;return 0;}
/* 192FD0 followed by the software branch of 192860. The pan gains are the
 * live per-component outputs of the actual 1929D0/195400 owner. */
static int apply_level(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g)
{
 uint32_t bits=UINT32_C(0x3c010204);float unit;memcpy(&unit,&bits,sizeof unit);
 double velocity=ssx3_native_pc24_mul_extended((double)g->event_velocity,g->source_amplitude);
 float level=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(velocity,unit));
 for(unsigned i=0;i<g->count;i++){
  struct ssx3_audio_software_component *c=&g->component[i];
  for(unsigned j=0;j<p->actor->pan_channels;j++){
   if(g->hardware_family){int error=ssx3_audio_hardware_bus_gain(g->source_amplitude,g->event_velocity,c->pan_gain[j],&c->bus_gain[j]);if(error)return error;}
   else c->bus_gain[j]=ssx3_native_original_mul_f32(level,c->pan_gain[j]);
  }
  if(p->actor->pan_channels)c->gain_dirty=1;
 }
 return 0;
}
int ssx3_audio_voice_pool_apply_gain_locked(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g)
{if(!p||!g||!g->mixer_ready)return EINVAL;return apply_level(p,g);}
static int update_gain(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g)
{
 int error=ssx3_audio_gain_channel_recalculate(&g->component[0].gain_channel,
  (int16_t)((uint32_t)g->event_volume_q16>>16),(int16_t)((uint32_t)g->envelope_level>>16),
  g->layer_volume,p->actor->master_volume,&g->source_amplitude);
 if(error)return error;
 return apply_level(p,g);
}
static int update_pitch(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g)
{
 g->base_pitch=ssx3_audio_layer_modulated_pitch(g->base_cents,g->bend_range,g->bend_controller,
  g->pitch_modulation.entries,g->pitch_phase,g->pitch_modulation_depth);
 g->final_pitch=(uint16_t)(((uint32_t)g->base_pitch*g->source_factor)>>12);
 for(unsigned c=0;c<g->count;c++)
  if(!(g->hardware_family?ssx3_audio_bank_rate_set_hardware(&g->rate[c],p->actor->output_rate,g->final_pitch):
      ssx3_audio_bank_rate_set(&g->rate[c],p->actor->output_rate,g->final_pitch)))return ENOTSUP;
 return 0;
}
static int pool_update_send_locked(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g)
{
 if(!p||!g||g->stopped||!g->mixer_ready||g->external_effects||!g->count)return ENOTSUP;
 if(g->slots[0]>=p->count||p->slots[g->slots[0]].group!=g)return EINVAL;
 for(unsigned i=0;i<g->count;i++)if(!g->component[i].active)return ENOTSUP;
 /* 193390 routes this family to the hardware effect mixbin, not the
  * software mono-send. The admitted silent send has no wet contribution. */
 if(g->hardware_family){if(g->layer_send&&g->event_send)return ENOTSUP;
  for(unsigned i=0;i<g->count;i++)g->component[i].next_mono_gain=0;return 0;}
 int32_t product=(int32_t)g->layer_send*(int32_t)g->event_send*(int32_t)p->actor->software_send_scale;
 uint32_t bits=(uint32_t)product;
 bits=(bits>>6)|((bits&0x80000000u)?0xfc000000u:0u);
 int16_t level=(int16_t)(uint16_t)bits;
 uint32_t constant_bits=0x38000100u;float constant;memcpy(&constant,&constant_bits,sizeof constant);
 float target=ssx3_native_original_mul3_f32((float)level,g->source_amplitude,constant);
 for(unsigned i=0;i<g->count;i++){
  g->component[i].next_mono_gain=target;g->component[i].gain_dirty=1;
 }
 return 0;
}
/* Effect part of 18E0C0. Full process-tick publication is still owned by
 * the real audio scheduler, including its other callback and music work. */
static int pool_tick_locked(struct ssx3_audio_voice_pool *p)
{
 if(!p||!p->actor||p->actor->mix_pending||p->actor->render_pending||p->mixer_channels>6||
    p->actor->pan_channels>p->mixer_channels)return EBUSY;
 for(size_t i=0;i<p->count;i++){
  struct ssx3_audio_channel_slot *s=&p->slots[i];
  if(s->kind==SSX3_AUDIO_CHANNEL_OTHER&&s->group&&s->state==1&&s->group->slots[0]==i&&
     (!s->group->mixer_ready||s->group->external_effects))return ENOTSUP;
 }
 for(size_t i=0;i<p->count;i++){
  struct ssx3_audio_channel_slot *s=&p->slots[i];
  if(s->kind==SSX3_AUDIO_CHANNEL_MUSIC&&s->state==1&&s->music&&
     ssx3_native_music_voice_is_primary(s->music,i)){
   int error=ssx3_native_music_voice_tick_volume(s->music);if(error)return error;continue;
  }
  if(s->kind!=SSX3_AUDIO_CHANNEL_OTHER||s->state!=1||!s->group||s->group->slots[0]!=i)continue;
  struct ssx3_audio_voice_group *g=s->group;
  if(g->pitch_modulation.entries){
   g->pitch_phase=(uint8_t)(g->pitch_phase+1u);
   if(g->pitch_phase>=g->pitch_period)g->pitch_phase=0;
   int error=update_pitch(p,g);if(error)return error;
  }
  int gain_changed=g->component[0].gain_channel.velocity_table.entries!=NULL;
  if(gain_changed)for(unsigned c=0;c<g->count;c++){
   struct ssx3_audio_gain_channel *channel=&g->component[c].gain_channel;
   channel->table_index=(uint8_t)(channel->table_index+1u);
   if(channel->table_index>=g->gain_period)channel->table_index=0;
  }
  int volume_changed=g->event_volume_step!=0;
  if(volume_changed){
   int32_t step=g->event_volume_step;
   uint32_t bits=(uint32_t)g->event_volume_q16+(uint32_t)step;
   memcpy(&g->event_volume_q16,&bits,sizeof bits);
   if((step<0&&g->event_volume_q16<=g->event_volume_target)||
      (step>=0&&g->event_volume_q16>=g->event_volume_target)){
    g->event_volume_q16=g->event_volume_target;g->event_volume_step=0;
   }
   if(g->event_volume_q16<0){
    int error=pool_release_locked(p,g);if(error)return error;continue;
   }
  }
  uint32_t remaining=(uint32_t)g->envelope_remaining-1u;
  memcpy(&g->envelope_remaining,&remaining,sizeof remaining);
  int changed=g->envelope_step!=0;
  if(changed){uint32_t level=(uint32_t)g->envelope_level+(uint32_t)g->envelope_step;
   memcpy(&g->envelope_level,&level,sizeof level);}
  if(!remaining){
   uint8_t next=(uint8_t)(g->envelope_index+1u);g->envelope_index=next;
   if((int8_t)next>=(int8_t)g->envelope_count){
    int error=pool_release_locked(p,g);if(error)return error;continue;
   }
   if(!g->envelope||next>=g->envelope_count)return EINVAL;
   int32_t duration=g->envelope[next].duration;if(duration<0)duration=INT32_MAX;
   g->envelope_remaining=duration;if(!duration)return ENOTSUP;
   uint32_t numerator=((uint32_t)g->envelope[next].value<<16)-(uint32_t)g->envelope_level;
   int32_t signed_numerator;memcpy(&signed_numerator,&numerator,sizeof numerator);
   g->envelope_step=signed_numerator/duration;
  }
  if(changed||volume_changed||gain_changed){int error=update_gain(p,g);if(error)return error;}
 }
 return 0;
}
static void mix_tail(float *tail,float output[16])
{
 static const uint32_t coefficients[16]={
  0x3f70f0f1,0x3f61e1e2,0x3f52d2d3,0x3f43c3c4,
  0x3f34b4b5,0x3f25a5a6,0x3f169697,0x3f078788,
  0x3ef0f0f1,0x3ed2d2d3,0x3eb4b4b5,0x3e969697,
  0x3e70f0f1,0x3e34b4b5,0x3df0f0f1,0x3d70f0f1
 };
 if(ssx3_native_float_equal(*tail,0.0f))return;
 for(unsigned i=0;i<16;i++){
  float coefficient;memcpy(&coefficient,&coefficients[i],sizeof coefficient);
  output[i]=ssx3_native_original_mul_add_f32(*tail,coefficient,output[i]);
 }
 *tail=0.0f;
}
int pool_mix_tails_locked(struct ssx3_audio_voice_pool *p,float mono[16],float *const buses[6])
{
 if(!p||(p->mixer_mono_enabled&&!mono)||p->mixer_channels>6||(p->mixer_channels&&!buses))return EINVAL;
 for(unsigned i=0;i<p->mixer_channels;i++)if(!buses[i])return EINVAL;
 if(p->mixer_mono_enabled)mix_tail(&p->process->mixer_tail,mono);
 for(unsigned i=0;i<p->mixer_channels;i++){
  memset(buses[i],0,16*sizeof(float));
  mix_tail(&p->process->mixer_bus_tail[i],buses[i]);
 }
 return 0;
}
struct ssx3_audio_voice_group *pool_lookup_locked(struct ssx3_audio_voice_pool *p,uint32_t handle)
{
 if(!p||(handle&0x80000000u))return NULL;
 size_t index=handle&0xffu;
 if(index>=p->count)return NULL;
 struct ssx3_audio_voice_group *g=p->slots[index].group;
 return g&&p->slots[index].state&&g->slots[0]==index&&g->handle==handle?g:NULL;
}
uint8_t pool_next_event_tag_locked(struct ssx3_audio_voice_pool *p)
{
 if(!p||!p->slots)return 0;
 for(unsigned attempt=0;attempt<255;attempt++){
  if(!++p->process->next_event_tag)++p->process->next_event_tag;
  size_t i;
  for(i=0;i<p->count;i++)
   if(p->slots[i].state&&p->slots[i].event_tag==p->process->next_event_tag)break;
  if(i==p->count)return p->process->next_event_tag;
 }
 return 0; /* The original would continue searching indefinitely. */
}
int pool_publish_event_locked(struct ssx3_audio_voice_pool *p,
 struct ssx3_audio_voice_group *const *groups,size_t count,uint8_t tag)
{
 if(!p||!groups||!count||(count>1&&!tag))return EINVAL;
 for(size_t i=0;i<count;i++){
  struct ssx3_audio_voice_group *g=groups[i];
  if(!g||g->stopped||pool_lookup_locked(p,g->handle)!=g)return EINVAL;
  for(size_t j=0;j<i;j++)if(groups[j]==g)return EINVAL;
 }
 for(size_t i=0;i<count;i++){
  struct ssx3_audio_channel_slot *s=&p->slots[groups[i]->slots[0]];
  s->event_tag=count>1?tag:0;s->event_last=(uint8_t)(count>1&&i+1==count);
 }
 return 0;
}
int ssx3_audio_voice_pool_set_bend_locked(struct ssx3_audio_voice_pool *p,uint32_t handle,int32_t controller,int32_t *game_result)
{
 if(!p||!p->actor||!game_result)return EINVAL;*game_result=-8;
 struct ssx3_audio_voice_group *root=pool_lookup_locked(p,handle);
 if(!root)return ssx3_native_music_voice_lookup_locked(p->actor,handle)?ENOTSUP:0;
 if(p->actor->mix_pending||p->actor->render_pending)return EBUSY;
 size_t index=root->slots[0];uint8_t tag=p->slots[index].event_tag;*game_result=(int32_t)index;
 for(size_t i=tag?0:index;i<p->count;i++){
  struct ssx3_audio_channel_slot *slot=&p->slots[i];
  if(tag&&(slot->event_tag!=tag||slot->state!=1))continue;
  struct ssx3_audio_voice_group *g=slot->group;
  if(!g||g->slots[0]!=i){if(!tag)return EINVAL;continue;}
  if(g->external_effects||!g->mixer_ready||g->stopped)return ENOTSUP;
  if(g->bend_controller==controller||!g->bend_range){*game_result=0;return 0;}
  g->bend_controller=(int8_t)(uint8_t)controller;
  int error=update_pitch(p,g);if(error)return error;
  if(!tag)break;
 }
 return 0;
}
int ssx3_audio_voice_pool_set_pan_locked(struct ssx3_audio_voice_pool *p,uint32_t handle,
 int32_t pan,int32_t secondary,int32_t *game_result)
{
 if(!p||!p->actor||!game_result)return EINVAL;*game_result=-8;
 struct ssx3_audio_voice_group *root=pool_lookup_locked(p,handle);
 struct ssx3_native_music_voice *music=root?NULL:ssx3_native_music_voice_lookup_locked(p->actor,handle);
 if(!root&&!music)return 0;
 if(p->actor->mix_pending||p->actor->render_pending)return EBUSY;
 if(secondary>16383)secondary=16383;else if(secondary< -16384)secondary=-16384;
 size_t index=root?root->slots[0]:(size_t)(handle&0xffu);uint8_t tag=p->slots[index].event_tag;*game_result=(int32_t)index;
 uint32_t scale_bits=UINT32_C(0x3b808081);float scale;memcpy(&scale,&scale_bits,sizeof scale);
 for(size_t i=tag?0:index;i<p->count;i++){
  struct ssx3_audio_channel_slot *slot=&p->slots[i];
  if(tag&&(slot->event_tag!=tag||slot->state!=1))continue;
  if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC&&slot->music&&ssx3_native_music_voice_is_primary(slot->music,i)){
   int error=ssx3_native_music_voice_set_pan(slot->music,pan,secondary);if(error)return error;
   if(!tag)break;continue;
  }
  struct ssx3_audio_voice_group *g=slot->group;
  if(!g||g->slots[0]!=i){if(!tag)return EINVAL;continue;}
  if(g->external_effects||!g->mixer_ready||g->stopped)return ENOTSUP;
  g->pan_secondary=(int16_t)secondary;
  if(g->count==1){uint16_t value=(uint16_t)((uint16_t)g->base_pan+(uint16_t)pan);
   for(unsigned j=0;j<p->actor->pan_channels;j++)g->component[0].pan_gain[j]=
    ssx3_native_original_mul_f32((float)p->actor->pan_tables[j][value>>8],scale);
  }
  int error=update_gain(p,g);if(error)return error;
  if(!tag)break;
 }
 return 0;
}
int ssx3_audio_voice_pool_note_off_locked(struct ssx3_audio_voice_pool *p,uint32_t handle,int32_t *game_result)
{
 if(!p||!p->actor||!game_result)return EINVAL;*game_result=-8;
 struct ssx3_audio_voice_group *root=pool_lookup_locked(p,handle);
 if(!root)return ssx3_native_music_voice_lookup_locked(p->actor,handle)?ENOTSUP:0;
 if(p->actor->mix_pending||p->actor->render_pending)return EBUSY;
 size_t index=root->slots[0];uint8_t tag=p->slots[index].event_tag;*game_result=(int32_t)index;
 for(size_t i=tag?0:index;i<p->count;i++){
  struct ssx3_audio_channel_slot *slot=&p->slots[i];
  if(tag&&(slot->event_tag!=tag||slot->state!=1))continue;
  struct ssx3_audio_voice_group *g=slot->group;
  if(!g||g->slots[0]!=i){if(!tag)return EINVAL;continue;}
  if(g->external_effects||!g->mixer_ready||g->stopped)return ENOTSUP;
  int release=g->envelope_release;
  if(release<0){int error=stop_one(p,g);if(error)return error;}
  else if((int8_t)g->envelope_index<release){
   if(!g->envelope||(unsigned)release>=g->envelope_count)return EINVAL;
   int32_t duration=g->envelope[release].duration;if(!duration)return ENOTSUP;
   uint32_t bits=((uint32_t)g->envelope[release].value<<16)-(uint32_t)g->envelope_level;
   int32_t numerator;memcpy(&numerator,&bits,sizeof numerator);
   if(numerator==INT32_MIN&&duration==-1)return ERANGE;
   g->envelope_index=(uint8_t)release;g->envelope_remaining=duration;g->envelope_step=numerator/duration;
  }
  if(!tag)break;
 }
 return 0;
}
int ssx3_audio_voice_pool_set_volume_locked(struct ssx3_audio_voice_pool *p,uint32_t handle,int32_t volume,int32_t *game_result)
{
 if(!p||!p->actor||!game_result)return EINVAL;*game_result=-8;
 struct ssx3_audio_voice_group *root=pool_lookup_locked(p,handle);
 if(!root)return ssx3_native_music_voice_lookup_locked(p->actor,handle)?ENOTSUP:0;
 if(p->actor->mix_pending||p->actor->render_pending)return EBUSY;
 size_t index=root->slots[0];uint8_t tag=p->slots[index].event_tag;
 uint32_t bits=(uint32_t)volume<<16;int32_t requested;memcpy(&requested,&bits,sizeof requested);
 *game_result=(int32_t)index;
 for(size_t i=tag?0:index;i<p->count;i++){
  struct ssx3_audio_channel_slot *slot=&p->slots[i];
  if(tag&&(slot->event_tag!=tag||slot->state!=1))continue;
  struct ssx3_audio_voice_group *g=slot->group;
  if(!g||g->slots[0]!=i){if(!tag)return EINVAL;continue;}
  if(g->external_effects||!g->mixer_ready||g->stopped)return ENOTSUP;
  g->event_volume_step=0;
  if(g->event_volume_q16==requested){*game_result=0;return 0;}
  g->event_volume_q16=requested;{int error=update_gain(p,g);if(error)return error;}
  int32_t product=(int32_t)g->layer_send*(int32_t)g->event_send*(int32_t)p->actor->software_send_scale;
  uint32_t level_bits=(uint32_t)product;
  level_bits=(level_bits>>6)|((level_bits&UINT32_C(0x80000000))?UINT32_C(0xfc000000):0u);
  uint16_t low=(uint16_t)level_bits;int16_t level;memcpy(&level,&low,sizeof level);
  if(level>0){int error=pool_update_send_locked(p,g);if(error)return error;}
  if(!tag)break;
 }
 return 0;
}
/*1943D0/193300 uses the same physical root/tag traversal as the native
 * volume controls. Real software filters retain their history on updates. */
int ssx3_audio_voice_pool_set_filter_locked(struct ssx3_audio_voice_pool *p,uint32_t handle,
 int32_t cutoff,int32_t *game_result)
{
 if(!p||!p->actor||!game_result)return EINVAL;*game_result=-8;
 struct ssx3_audio_voice_group *root=pool_lookup_locked(p,handle);
 struct ssx3_native_music_voice *music=root?NULL:ssx3_native_music_voice_lookup_locked(p->actor,handle);
 if(!root&&!music)return 0;
 if(p->actor->mix_pending||p->actor->render_pending)return EBUSY;
 size_t index=root?root->slots[0]:(size_t)(handle&0xffu);uint8_t tag=p->slots[index].event_tag;
 *game_result=(int32_t)index;
 for(size_t i=tag?0:index;i<p->count;i++){
  struct ssx3_audio_channel_slot *slot=&p->slots[i];
  if(tag&&(slot->event_tag!=tag||slot->state!=1))continue;
  if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC&&slot->music&&ssx3_native_music_voice_is_primary(slot->music,i)){
   int error=ssx3_native_music_voice_set_filter(slot->music,cutoff);if(error)return error;
   if(!tag)break;continue;
  }
  struct ssx3_audio_voice_group *g=slot->group;
  if(!g||g->slots[0]!=i){if(!tag)return EINVAL;continue;}
  if(g->external_effects||!g->mixer_ready||g->stopped)return ENOTSUP;
  for(unsigned channel=0;channel<g->count;channel++){
   int error=g->hardware_family?ssx3_audio_hardware_filter_set(&g->component[channel].hardware_filter,cutoff):ssx3_audio_lowpass_set(&g->component[channel].lowpass,p->actor->output_rate,cutoff);
   if(error)return error;
  }
  if(!tag)break;
 }
 return 0;
}
int ssx3_audio_voice_pool_ramp_volume_locked(struct ssx3_audio_voice_pool *p,uint32_t handle,
 int32_t duration,int32_t target,int32_t *game_result)
{
 if(!p||!p->actor||!game_result)return EINVAL;*game_result=-8;
 struct ssx3_audio_voice_group *root=pool_lookup_locked(p,handle);
 struct ssx3_native_music_voice *music=root?NULL:ssx3_native_music_voice_lookup_locked(p->actor,handle);
 if(!root&&!music)return 0;
 if(p->actor->mix_pending||p->actor->render_pending)return EBUSY;
 if(duration<=0)duration=1;
 size_t index=root?root->slots[0]:(size_t)(handle&0xffu);uint8_t tag=p->slots[index].event_tag;
 uint32_t target_bits=(uint32_t)target<<16;int32_t target_q16;
 memcpy(&target_q16,&target_bits,sizeof target_q16);*game_result=(int32_t)index;
 for(size_t i=tag?0:index;i<p->count;i++){
  struct ssx3_audio_channel_slot *slot=&p->slots[i];
  if(tag&&(slot->event_tag!=tag||slot->state!=1))continue;
  if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC&&slot->music&&
     ssx3_native_music_voice_is_primary(slot->music,i)){
   int error=ssx3_native_music_voice_ramp_volume(slot->music,duration,target);if(error)return error;
   if(!tag)break;continue;
  }
  struct ssx3_audio_voice_group *g=slot->group;
  if(!g||g->slots[0]!=i){if(!tag)return EINVAL;continue;}
  if(g->external_effects||!g->mixer_ready||g->stopped)return ENOTSUP;
  uint32_t difference=target_bits-(uint32_t)g->event_volume_q16;int32_t signed_difference;
  memcpy(&signed_difference,&difference,sizeof signed_difference);
  g->event_volume_target=target_q16;g->event_volume_step=signed_difference/duration;
  if(!tag)break;
 }
 return 0;
}
static int set_channel_control_locked(struct ssx3_audio_voice_pool *p,uint32_t handle,int8_t value,
 int is_send,int32_t *game_result)
{
 if(!p||!p->actor||!game_result)return EINVAL;*game_result=-8;
 struct ssx3_audio_voice_group *root=pool_lookup_locked(p,handle);
 if(!root)return ssx3_native_music_voice_lookup_locked(p->actor,handle)?ENOTSUP:0;
 if(p->actor->mix_pending||p->actor->render_pending)return EBUSY;
 size_t index=root->slots[0];uint8_t tag=p->slots[index].event_tag;*game_result=(int32_t)index;
 for(size_t i=tag?0:index;i<p->count;i++){
  struct ssx3_audio_channel_slot *slot=&p->slots[i];
  if(tag&&(slot->event_tag!=tag||slot->state!=1))continue;
  struct ssx3_audio_voice_group *g=slot->group;
  if(!g||g->slots[0]!=i){if(!tag)return EINVAL;continue;}
  if(g->external_effects||!g->mixer_ready||g->stopped)return ENOTSUP;
  if(is_send){g->event_send=value;int error=pool_update_send_locked(p,g);if(error)return error;}
  else {g->event_velocity=value;int error=apply_level(p,g);if(error)return error;}
  if(!tag)break;
 }
 return 0;
}
int ssx3_audio_voice_pool_set_level_locked(struct ssx3_audio_voice_pool *p,uint32_t handle,int8_t value,int32_t *game_result)
{return set_channel_control_locked(p,handle,value,0,game_result);}
int ssx3_audio_voice_pool_set_send_locked(struct ssx3_audio_voice_pool *p,uint32_t handle,int8_t lane,int8_t value,int32_t *game_result)
{
 if(!p||!p->actor||!game_result)return EINVAL;
 if(lane!=0){*game_result=-8;return pool_lookup_locked(p,handle)||
  ssx3_native_music_voice_lookup_locked(p->actor,handle)?ENOTSUP:0;}
 return set_channel_control_locked(p,handle,value,1,game_result);
}
int ssx3_audio_voice_pool_set_factor_locked(struct ssx3_audio_voice_pool *p,uint32_t handle,int32_t factor,int32_t *game_result)
{
 if(!p||!p->actor||!game_result)return EINVAL;*game_result=-8;
 struct ssx3_audio_voice_group *root=pool_lookup_locked(p,handle);
 if(!root)return ssx3_native_music_voice_lookup_locked(p->actor,handle)?ENOTSUP:0;
 if(p->actor->mix_pending||p->actor->render_pending)return EBUSY;
 size_t index=root->slots[0];uint8_t tag=p->slots[index].event_tag;*game_result=(int32_t)index;
 for(size_t i=tag?0:index;i<p->count;i++){
  struct ssx3_audio_channel_slot *slot=&p->slots[i];
  if(tag&&(slot->event_tag!=tag||slot->state!=1))continue;
  struct ssx3_audio_voice_group *g=slot->group;
  if(!g||g->slots[0]!=i){if(!tag)return EINVAL;continue;}
  if(g->external_effects||!g->mixer_ready||g->stopped)return ENOTSUP;
  /* 18E539 compares the full argument before storing its low word and
   * stops the entire event traversal on equality. */
  if((int32_t)g->source_factor==factor){*game_result=0;return 0;}
  g->source_factor=(uint16_t)factor;
  g->final_pitch=(uint16_t)(((uint32_t)g->base_pitch*g->source_factor)>>12);
  for(unsigned channel=0;channel<g->count;channel++)
   if(!(g->hardware_family?ssx3_audio_bank_rate_set_hardware(&g->rate[channel],p->actor->output_rate,g->final_pitch):ssx3_audio_bank_rate_set(&g->rate[channel],p->actor->output_rate,g->final_pitch)))return ENOTSUP;
  if(!tag)break;
 }
 return 0;
}
static int acquire_abort(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g,
 struct ssx3_audio_voice_group **out,int error)
{
 int cleanup=pool_release_locked(p,g);
 if(cleanup){g->acquire_cleanup_error=cleanup;*out=g;}
 return error;
}
int pool_acquire_locked(struct ssx3_audio_voice_pool *p,
 struct ssx3_script_sound_bank *bank,int16_t bank_slot,size_t instrument,size_t layer,
 size_t first,size_t end,int32_t priority,const struct ssx3_audio_layer_event *event,struct ssx3_audio_random *random,struct ssx3_audio_voice_group **out)
{
 if(!p||!out||!bank||!event||!random||!p->slots||first>end||end>p->count||
    (!bank->archive&&!bank->owned_file_bytes&&!bank->borrowed_buffer)||bank_slot<0)return EINVAL;
 *out=NULL;
 /* Selected hardware slots retain their original allocation/priority range;
  * their real sample voices are rendered by the native mixer. */
 size_t software_first=p->actor->hardware_count+p->actor->alternate_count;
 if(software_first>p->count||!((first==0&&end==p->actor->hardware_count)||(first==software_first&&end==p->count)))return ENOTSUP;
 if(p->actor->mix_pending||p->actor->render_pending)return EBUSY;
 if(!p->initialized)return ENOTSUP;
 int decode_error=0;
 struct ssx3_script_sound_instrument *entry=ssx3_script_sound_bank_instrument(bank,instrument,&decode_error);
 if(!entry)return decode_error?decode_error:ENOENT;
 if(layer>=entry->ranges.count)return EINVAL;
 const struct ssx3_audio_instrument_range *instrument_layer=&entry->ranges.layers[layer];
 int hardware_pcm=first==0&&end==p->actor->hardware_count&&end&&instrument_layer->sample.codec==4;
 if(hardware_pcm){int e=ssx3_audio_bank_voice_hardware_pcm_admit(bank,&instrument_layer->sample);if(e)return e;}
 if(instrument_layer->unsupported_modulation)return ENOTSUP;
 if(!instrument_layer->pan_random&&(instrument_layer->pan<0||instrument_layer->pan>127))return ENOTSUP;
 unsigned need=instrument_layer->sample.channels;
 if(!need||need>2)return ENOTSUP;
 if(!instrument_layer->envelope||instrument_layer->envelope_count<=0)return ENOTSUP;
 if(!p->actor->output_rate||!p->actor->pan_tables||!p->actor->pan_channels||p->actor->pan_channels>p->mixer_channels||p->mixer_channels>6)return ENOTSUP;
 uint16_t *chosen=p->process->selection;
 for(unsigned i=0;i<need;i++)chosen[i]=UINT16_MAX;
 uint32_t next=p->process->generation+0x100u;
 p->process->generation=(next&0x80000000u)?0:next;
 unsigned used=0;
 while(used<need){
  size_t best=end;uint32_t age=UINT32_MAX;
  for(size_t i=first;i<end;i++)if(p->slots[i].kind==SSX3_AUDIO_CHANNEL_FREE&&
      !selected(chosen,used,i)&&p->slots[i].age<age){
   best=i;age=p->slots[i].age;
  }
  if(best==end)break;
  chosen[used++]=(uint16_t)best;
 }
 int32_t threshold=priority;
 if(!p->actor->allow_equal_priority)threshold=(int32_t)((uint32_t)threshold-1u);
 while(used<need){
  size_t best=end;uint32_t age=UINT32_MAX;int best_priority=threshold;
  for(size_t i=first;i<end;i++){
   struct ssx3_audio_channel_slot *s=&p->slots[i];
   if(selected(chosen,used,i)||s->priority>=101)continue;
   if(s->priority<best_priority||(s->priority==best_priority&&s->age<age)){
    best=i;best_priority=s->priority;age=s->age;
   }
  }
  if(best==end)return ENOSPC;
  chosen[used++]=(uint16_t)best;
 }
 if(need==2&&chosen[0]>chosen[1]){uint16_t x=chosen[0];chosen[0]=chosen[1];chosen[1]=x;}
 uint32_t handle=p->process->generation|chosen[0];
 /* Refuse before any irreversible victim stop if its real backend or source
  * callback owner has not yet been joined. */
 for(unsigned i=0;i<need;i++)if(p->slots[chosen[i]].group&&
     p->slots[chosen[i]].group->external_effects)return ENOTSUP;
 for(unsigned i=0;i<need;i++)if(p->slots[chosen[i]].kind!=SSX3_AUDIO_CHANNEL_FREE&&
     !p->slots[chosen[i]].group&&!p->slots[chosen[i]].music)return ENOTSUP;
 for(unsigned i=0;i<need;i++){
  if(chosen[i]>=p->count)return ENOTSUP;
  struct ssx3_audio_channel_slot *slot=&p->slots[chosen[i]];
  struct ssx3_audio_voice_group *victim=slot->group;
  if(victim){int error=pool_release_locked(p,victim);if(error)return error;}
  else if(slot->kind==SSX3_AUDIO_CHANNEL_MUSIC){
   int error=ssx3_native_music_voice_steal_locked(slot->music);if(error)return error;
  }
 }
 for(unsigned i=0;i<need;i++)if(chosen[i]>=p->count)return ENOTSUP;
 struct ssx3_audio_voice_group *g=calloc(1,sizeof *g);
 if(!g)return ENOMEM;
 g->next=p->groups;p->groups=g;
 g->handle=handle;g->bank_slot=bank_slot;
 g->hardware_family=(first==0&&end==p->actor->hardware_count&&end!=0);
 g->count=(uint8_t)need;
 for(unsigned i=0;i<need;i++){
  g->slots[i]=chosen[i];p->slots[chosen[i]].group=g;p->slots[chosen[i]].kind=SSX3_AUDIO_CHANNEL_OTHER;p->slots[chosen[i]].state=1;
  p->slots[chosen[i]].priority=(uint8_t)priority;p->slots[chosen[i]].age=p->actor->time;
 }
 /* 1935C0 performs its pan, pitch and volume random draws only after
  * successful slot reservation, in that source order. */
 struct ssx3_audio_layer_parameters parameters;
 ssx3_audio_layer_parameters_prepare(&parameters,instrument_layer,random,event->note,event->pan,event->layer_volume,event->extra_pitch);
 {uint16_t base=(uint16_t)((uint16_t)parameters.pan-(uint16_t)event->pan);memcpy(&g->base_pan,&base,sizeof base);}
 g->pan_secondary=event->alternate_pan;
 g->event_volume_q16=(int32_t)((uint32_t)(int32_t)event->volume<<16);
 g->event_velocity=event->velocity;g->layer_volume=parameters.volume;
 g->layer_send=instrument_layer->send_level;g->event_send=event->send;
 int32_t duration=instrument_layer->envelope[0].duration;
 if(duration<0)duration=INT32_MAX;
 if(!duration)return acquire_abort(p,g,out,ENOTSUP);
 uint32_t level=(uint32_t)(int32_t)instrument_layer->initial_level<<16;
 uint32_t numerator=((uint32_t)instrument_layer->envelope[0].value<<16)-level;
 int32_t signed_level,signed_numerator;
 memcpy(&signed_level,&level,sizeof level);memcpy(&signed_numerator,&numerator,sizeof numerator);
 g->envelope=instrument_layer->envelope;g->envelope_count=(uint8_t)instrument_layer->envelope_count;
 g->envelope_release=instrument_layer->envelope_start;
 g->envelope_level=signed_level;g->envelope_remaining=duration;g->envelope_step=signed_numerator/duration;
 g->gain_period=instrument_layer->gain_period;g->pitch_period=instrument_layer->pitch_period;
 g->pitch_modulation=instrument_layer->pitch_modulation;
 g->pitch_modulation_depth=instrument_layer->pitch_modulation_depth;
 uint8_t gain_phase=0;
 if(instrument_layer->gain_random_phase)gain_phase=(uint8_t)(ssx3_audio_random_next(random)%
   (uint32_t)(int32_t)instrument_layer->gain_random_phase);
 if(instrument_layer->pitch_random_phase){
  if(!g->pitch_period)return acquire_abort(p,g,out,EINVAL);
  g->pitch_phase=(uint8_t)(ssx3_audio_random_next(random)%g->pitch_period);
 }
 for(unsigned i=0;i<need;i++)g->component[i].gain_channel=(struct ssx3_audio_gain_channel){
  .table_index=gain_phase,.velocity_table=instrument_layer->gain_modulation};
 int voice_error=0;
 if(!(hardware_pcm?ssx3_audio_bank_voice_open_hardware_pcm(&g->voice,bank,&instrument_layer->sample,&voice_error):
      ssx3_audio_bank_voice_open(&g->voice,bank,instrument,layer,&voice_error))){
  return acquire_abort(p,g,out,voice_error?voice_error:ENOENT);
 }
 if(!g->hardware_family)g->voice.software_actor=p->actor;
 /* 196E30 installs the real code-10 components and 192CD0 assigns the
  * source pitch before the software node becomes renderable. */
 g->source_frames=instrument_layer->sample.frames;
 g->base_cents=parameters.pitch_cents;g->bend_range=(int16_t)((int32_t)instrument_layer->pitch_bend_range*100);
 g->bend_controller=event->controller;
 g->base_pitch=ssx3_audio_layer_modulated_pitch(g->base_cents,g->bend_range,g->bend_controller,
  g->pitch_modulation.entries,g->pitch_phase,g->pitch_modulation_depth);
 g->source_factor=event->pitch_scale;g->time_scale=event->time_scale;
 uint16_t pitch=(uint16_t)(((uint32_t)g->base_pitch*g->source_factor)>>12);g->final_pitch=pitch;
 uint32_t scale_bits=0x3b808081u;float scale;memcpy(&scale,&scale_bits,sizeof scale);
 for(unsigned i=0;i<need;i++){
  if(!(g->hardware_family?ssx3_audio_bank_rate_open_hardware(&g->rate[i],&g->voice,i,p->actor->output_rate,pitch):ssx3_audio_bank_rate_open(&g->rate[i],&g->voice,i,p->actor->output_rate,pitch))){
   return acquire_abort(p,g,out,ENOTSUP);
  }
  uint16_t pan=need==1?(uint16_t)parameters.pan:
   (uint16_t)(p->actor->stereo_pan_offset[i]+(p->actor->output_mode==2?0:instrument_layer->channel_pan_offset[i]));
  struct ssx3_audio_software_component *component=&g->component[i];
  for(unsigned j=0;j<p->actor->pan_channels;j++)component->pan_gain[j]=
   ssx3_native_original_mul_f32((float)p->actor->pan_tables[j][pan>>8],scale);
  int filter_error=g->hardware_family?ssx3_audio_hardware_filter_set(&component->hardware_filter,event->filter_cutoff):ssx3_audio_lowpass_set(&component->lowpass,p->actor->output_rate,event->filter_cutoff);
  if(!filter_error&&!g->hardware_family)filter_error=ssx3_audio_highpass_set(&component->highpass,p->actor->output_rate,event->effect_amount);
  if(filter_error)return acquire_abort(p,g,out,filter_error);
  /* 1937A2's table spans remain borrowed through the live bank voice. */
  component->gain_channel_ready=1;
  component->active=1;
 }
 /* 193390's send target and 192860's bus targets precede 195F80, which
  * copies each target to the live component gains before starting it. */
 g->mixer_ready=1;int gain_error=update_gain(p,g);if(gain_error)return acquire_abort(p,g,out,gain_error);
 int send_error=pool_update_send_locked(p,g);
 if(send_error)return acquire_abort(p,g,out,send_error);
 for(unsigned i=0;i<need;i++){
  struct ssx3_audio_software_component *component=&g->component[i];
  component->mono_gain=component->next_mono_gain;
  memcpy(component->previous_bus_gain,component->bus_gain,sizeof component->bus_gain);
  component->gain_dirty=0;
 }
 *out=g;return 0;
}

/* Source and the audio callback share the same recursive actor mutex. */
#define LOCKED_BEGIN(p) \
 if(!(p)||!(p)->actor)return EINVAL; \
 struct ssx3_audio_channel_actor *actor=(p)->actor; \
 int error=ssx3_native_audio_actor_lock(actor);if(error)return error
#define LOCKED_END(expr) do { int result=(expr); int unlock=ssx3_native_audio_actor_unlock(actor); return result?result:unlock; } while(0)
int ssx3_audio_voice_pool_close(struct ssx3_audio_voice_pool *p)
{LOCKED_BEGIN(p);LOCKED_END(pool_close_locked(p));}
int ssx3_audio_voice_pool_release(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g)
{LOCKED_BEGIN(p);LOCKED_END(pool_release_locked(p,g));}
int ssx3_audio_voice_pool_release_locked(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g)
{return pool_release_locked(p,g);}
int ssx3_audio_voice_pool_finish_component(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g,unsigned channel)
{LOCKED_BEGIN(p);LOCKED_END(finish_component_locked(p,g,channel));}
int ssx3_audio_voice_pool_acquire(struct ssx3_audio_voice_pool *p,struct ssx3_script_sound_bank *b,int16_t bank_slot,size_t instrument,size_t layer,size_t first,size_t end,int32_t priority,const struct ssx3_audio_layer_event *event,struct ssx3_audio_random *random,struct ssx3_audio_voice_group **out)
{LOCKED_BEGIN(p);LOCKED_END(pool_acquire_locked(p,b,bank_slot,instrument,layer,first,end,priority,event,random,out));}
int ssx3_audio_voice_pool_publish_event(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *const *groups,size_t count,uint8_t tag)
{LOCKED_BEGIN(p);LOCKED_END(pool_publish_event_locked(p,groups,count,tag));}
int ssx3_audio_voice_pool_mix_tails(struct ssx3_audio_voice_pool *p,float mono[16],float *const buses[6])
{LOCKED_BEGIN(p);LOCKED_END(pool_mix_tails_locked(p,mono,buses));}
int ssx3_audio_voice_pool_tick(struct ssx3_audio_voice_pool *p)
{LOCKED_BEGIN(p);LOCKED_END(pool_tick_locked(p));}
int ssx3_audio_voice_pool_update_send(struct ssx3_audio_voice_pool *p,struct ssx3_audio_voice_group *g)
{LOCKED_BEGIN(p);LOCKED_END(pool_update_send_locked(p,g));}
uint8_t ssx3_audio_voice_pool_next_event_tag(struct ssx3_audio_voice_pool *p)
{if(!p||!p->actor||ssx3_native_audio_actor_lock(p->actor))return 0;uint8_t tag=pool_next_event_tag_locked(p);ssx3_native_audio_actor_unlock(p->actor);return tag;}
struct ssx3_audio_voice_group *ssx3_audio_voice_pool_lookup(struct ssx3_audio_voice_pool *p,uint32_t handle)
{if(!p||!p->actor||ssx3_native_audio_actor_lock(p->actor))return NULL;struct ssx3_audio_voice_group *g=pool_lookup_locked(p,handle);ssx3_native_audio_actor_unlock(p->actor);return g;}
#undef LOCKED_BEGIN
#undef LOCKED_END
