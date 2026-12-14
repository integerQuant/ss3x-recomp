#include "audio/sequence/sound_midi_tick.h"
#include "audio/mixer/voice_pool_actor.h"
#include "services/strm_owner.h"
#include "audio/world/crowd.h"
#include "audio/device/tick_owner.h"
#include "audio/mixer/layer.h"
#include "audio/device/sound_device.h"
#include "audio/process/sound_inherited.h"
#include "audio/music/voice.h"
#include <errno.h>
#include <stdatomic.h>
#include <string.h>

static void tick_error(struct ssx3_audio_tick_owner *ticks,int error)
{if(error){int expected=0;atomic_compare_exchange_strong(&ticks->error,&expected,error);}}
static int channel_live(struct ssx3_sound_midi_tick *o,struct ssx3_sound_midi_channel *c)
{return c->handle>=0&&ssx3_audio_voice_pool_lookup(o->ticks->pool,(uint32_t)c->handle)!=NULL;}
static int any_notes(struct ssx3_sound_midi_tick *o,unsigned player)
{for(unsigned i=0;i<24;i++)if(o->channels[i].player==(int)player&&channel_live(o,&o->channels[i]))return 1;return 0;}
static int stop_player(struct ssx3_sound_midi_tick *o,unsigned player)
{
 struct ssx3_sound_midi_player *p=&o->players[player];
 for(unsigned i=0;i<24;i++){struct ssx3_sound_midi_channel *c=&o->channels[i];
  if(c->player!=(int)player)continue;
  struct ssx3_audio_voice_group *voice=c->handle>=0?pool_lookup_locked(o->ticks->pool,(uint32_t)c->handle):NULL;
  if(voice){int error=ssx3_audio_voice_pool_release_locked(o->ticks->pool,voice);if(error)return error;}
  c->handle=-1;c->channel=-1;c->note=0;c->pressed=0;
 }
 if(p->source){int error=ssx3_world_crowd_release(p->source);if(error)return error;p->source=NULL;}
 p->cue=NULL;p->handle=-1;p->state=2;p->pause_pending=0;p->pause_cursor=0;return 0;
}
static int set_channel_volume(struct ssx3_sound_midi_tick *o,unsigned player,unsigned lane)
{
 struct ssx3_sound_midi_player *p=&o->players[player];
 int32_t volume=(int32_t)((int64_t)(p->volume_q16>>16)*p->lanes[lane].volume>>7);
 for(unsigned i=0;i<24;i++){struct ssx3_sound_midi_channel *c=&o->channels[i];
  if(c->player==(int)player&&c->channel==(int)lane&&channel_live(o,c)){
   int32_t ignored;int error=ssx3_audio_voice_pool_set_volume_locked(o->ticks->pool,(uint32_t)c->handle,volume,&ignored);if(error)return error;
  }}return 0;
}
static int set_channel_pan(struct ssx3_sound_midi_tick *o,unsigned player,unsigned lane)
{
 struct ssx3_sound_midi_player *p=&o->players[player];uint16_t pan=(uint16_t)(p->base_pan+(uint16_t)(p->lanes[lane].pan<<6));
 for(unsigned i=0;i<24;i++){struct ssx3_sound_midi_channel *c=&o->channels[i];
  if(c->player==(int)player&&c->channel==(int)lane&&channel_live(o,c)){
   int32_t ignored;int error=ssx3_audio_voice_pool_set_pan_locked(o->ticks->pool,(uint32_t)c->handle,pan,0,&ignored);if(error)return error;
  }}return 0;
}
static int set_channel_bend(struct ssx3_sound_midi_tick *o,unsigned player,unsigned lane)
{
 for(unsigned i=0;i<24;i++){struct ssx3_sound_midi_channel *c=&o->channels[i];
  if(c->player==(int)player&&c->channel==(int)lane&&channel_live(o,c)){
   int32_t ignored;int error=ssx3_audio_voice_pool_set_bend_locked(o->ticks->pool,(uint32_t)c->handle,o->players[player].lanes[lane].pitch,&ignored);if(error)return error;
  }}return 0;
}
static int note_on(struct ssx3_sound_midi_tick *o,unsigned player,unsigned lane,uint8_t note,uint8_t velocity)
{
 struct ssx3_sound_midi_player *p=&o->players[player];struct ssx3_sound_midi_channel *cell=NULL;
 for(unsigned i=0;i<24;i++){*o->channel_cursor=(*o->channel_cursor+1)%24;
  if(!channel_live(o,&o->channels[*o->channel_cursor])){cell=&o->channels[*o->channel_cursor];break;}}
 if(!cell)return 0;
 struct ssx3_audio_event_request request;ssx3_audio_event_initialize(&request);
 int32_t volume=(int32_t)((int64_t)(p->volume_q16>>16)*p->lanes[lane].volume>>7);
 request.layer.volume=(int8_t)(uint8_t)volume;request.layer.pan=(int16_t)(uint16_t)(p->base_pan+(uint16_t)(p->lanes[lane].pan<<6));
 request.layer.controller=(int8_t)p->lanes[lane].pitch;request.layer.pitch_scale=p->pitch_scale;
 request.velocity=(int8_t)note;request.key=(int8_t)velocity;
 int16_t bank=lane==9&&p->drum_bank>=0?p->drum_bank:p->bank;
 int32_t instrument=lane==9&&p->drum_bank>=0?(int32_t)note:(int32_t)(int8_t)p->lanes[lane].program;
 if(lane==9&&p->drum_bank>=0)request.velocity=60;
 if(instrument<0){cell->handle=-8;cell->pressed=(int8_t)velocity;return 0;}
 struct ssx3_audio_event_result result=ssx3_audio_event_start(&o->device->banks,o->ticks->pool,&o->device->notifications,&o->device->random,bank,instrument,&request);
 /* An unlock failure can follow a published voice. Preserve the returned
  * handle before reporting that failure so player shutdown can consume it. */
 cell->handle=result.game_result;
 cell->pressed=(int8_t)velocity;
 if(result.game_result>=0){cell->player=(int8_t)player;cell->channel=(int8_t)lane;cell->note=(int8_t)note;}
 if(result.native_error||result.partial)return result.native_error?result.native_error:EIO;
 return 0;
}
static int note_off(struct ssx3_sound_midi_tick *o,unsigned player,unsigned lane,uint8_t note)
{
 for(unsigned i=0;i<24;i++){struct ssx3_sound_midi_channel *c=&o->channels[i];
  if(c->player==(int)player&&c->channel==(int)lane&&c->note==(int8_t)note&&c->pressed>=0){
   int32_t ignored;int error=ssx3_audio_voice_pool_note_off_locked(o->ticks->pool,(uint32_t)c->handle,&ignored);if(error)return error;
   c->pressed=-1;break;
  }}return 0;
}
static struct ssx3_sound_midi_player *find_player(struct ssx3_sound_midi_tick *o,int32_t handle,unsigned *index)
{
 if(handle<0)return NULL;unsigned i=(unsigned)handle&31u;
 if(i>=16||o->players[i].handle!=handle)return NULL;
 if(index)*index=i;return &o->players[i];
}
static int monitor_live(void *receiver,int32_t handle,int *live)
{
 struct ssx3_sound_midi_tick *o=receiver;if(!o||!live)return EINVAL;
 struct ssx3_sound_midi_player *p=find_player(o,handle,NULL);*live=p&&p->state!=2;return 0;
}
static int monitor_stop(void *receiver,int32_t handle,int32_t *game_result)
{
 struct ssx3_sound_midi_tick *o=receiver;if(!o||!game_result)return EINVAL;*game_result=-8;
 unsigned index;struct ssx3_sound_midi_player *p=find_player(o,handle,&index);if(!p)return 0;
 if(!p->state){*game_result=-1;return 0;}
 int error=stop_player(o,index);if(error)return error;*game_result=0;return 0;
}
static int monitor_set_volume(void *receiver,int32_t handle,int32_t value,int32_t *game_result)
{
 struct ssx3_sound_midi_tick *o=receiver;if(!o||!game_result)return EINVAL;*game_result=-8;
 unsigned index;struct ssx3_sound_midi_player *p=find_player(o,handle,&index);if(!p)return 0;
 uint32_t bits=(uint32_t)value<<16;int32_t target;memcpy(&target,&bits,sizeof target);p->volume_step=0;
 if(p->volume_q16==target){*game_result=0;return 0;}
 if(p->state!=3){*game_result=-1;return 0;}p->volume_q16=target;
 for(unsigned i=0;i<24;i++){struct ssx3_sound_midi_channel *channel=&o->channels[i];
  if(channel->player==(int)index&&channel_live(o,channel)){
   unsigned lane=(unsigned)channel->channel;
   int32_t volume=(int32_t)((int64_t)value*p->lanes[lane].volume>>7),ignored;
   int error=ssx3_audio_voice_pool_set_volume_locked(o->ticks->pool,(uint32_t)channel->handle,volume,&ignored);if(error)return error;
  }
 }
 *game_result=0;return 0;
}
static int monitor_ramp_volume(void *receiver,int32_t handle,int32_t ticks,int32_t target,int32_t *game_result)
{
 struct ssx3_sound_midi_tick *o=receiver;if(!o||!game_result)return EINVAL;*game_result=-8;
 struct ssx3_sound_midi_player *p=find_player(o,handle,NULL);if(!p)return 0;
 if(p->state==3){if(ticks<=0)ticks=1;uint32_t bits=(uint32_t)target<<16;
  int32_t destination,numerator;memcpy(&destination,&bits,sizeof destination);bits-=(uint32_t)p->volume_q16;memcpy(&numerator,&bits,sizeof numerator);
  if(numerator==INT32_MIN&&ticks==-1)return ERANGE;
  p->volume_target=destination;p->volume_step=numerator/ticks;
 }
 *game_result=0;return 0;
}
static int monitor_set_pan(void *receiver,int32_t handle,int32_t pan,int32_t secondary,int32_t *game_result)
{
 struct ssx3_sound_midi_tick *o=receiver;if(!o||!game_result)return EINVAL;*game_result=-8;
 unsigned index;struct ssx3_sound_midi_player *p=find_player(o,handle,&index);if(!p)return 0;
 if((int32_t)p->base_pan==pan){*game_result=0;return 0;}
 if(p->state!=3){*game_result=-1;return 0;}p->base_pan=(uint16_t)pan;
 for(unsigned i=0;i<24;i++){struct ssx3_sound_midi_channel *c=&o->channels[i];
  if(c->player==(int)index&&c->handle>=0){int32_t ignored;uint16_t value=(uint16_t)(p->base_pan+(p->lanes[(unsigned)c->channel].pan<<6));
   int error=ssx3_audio_voice_pool_set_pan_locked(o->ticks->pool,(uint32_t)c->handle,value,secondary,&ignored);if(error)return error;}}
 *game_result=0;return 0;
}
static int monitor_set_factor(void *receiver,int32_t handle,int32_t factor,int32_t *game_result)
{
 struct ssx3_sound_midi_tick *o=receiver;if(!o||!game_result)return EINVAL;*game_result=-8;
 unsigned index;struct ssx3_sound_midi_player *p=find_player(o,handle,&index);if(!p)return 0;
 if((int32_t)p->pitch_scale==factor){*game_result=0;return 0;}
 if(p->state!=3){*game_result=-1;return 0;}p->pitch_scale=(uint16_t)factor;
 for(unsigned i=0;i<24;i++){struct ssx3_sound_midi_channel *c=&o->channels[i];
  if(c->player==(int)index&&c->handle>=0){int32_t ignored;int error=ssx3_audio_voice_pool_set_factor_locked(o->ticks->pool,(uint32_t)c->handle,factor,&ignored);if(error)return error;}}
 *game_result=0;return 0;
}
static int monitor_pause(void *receiver,int32_t handle,int pause,int32_t *result)
{
 struct ssx3_sound_midi_tick *o=receiver;if(!o||!result)return EINVAL;*result=-8;unsigned index;
 struct ssx3_sound_midi_player *p=find_player(o,handle,&index);if(!p)return 0;
 if(!pause){if(p->pause_pending)return EBUSY;if(p->state==5)p->state=3;*result=p->state==3&&p->volume_step?6:p->state;return 0;}
 if(!p->pause_pending){if(p->state!=3){*result=p->state;return 0;}p->state=5;p->pause_pending=1;p->pause_cursor=0;}
 while(p->pause_cursor<24){struct ssx3_sound_midi_channel *c=&o->channels[p->pause_cursor];
  if(c->player==(int)index&&c->handle>=0){struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(o->ticks->pool,(uint32_t)c->handle);
   if(v){int e=ssx3_audio_voice_pool_release_locked(o->ticks->pool,v);if(e)return e;}}
  ++p->pause_cursor;
 }
 p->pause_pending=0;p->pause_cursor=0;*result=p->state;return 0;
}
static int monitor_retain(void *receiver)
{struct ssx3_sound_midi_tick *o=receiver;if(!o||!o->initialized)return EINVAL;if(o->monitor_references==SIZE_MAX)return EOVERFLOW;++o->monitor_references;return 0;}
static void monitor_release(void *receiver)
{
 struct ssx3_sound_midi_tick *o=receiver;
 if(!o||!o->monitor_references)return;
 if(!--o->monitor_references&&o->retired){o->ticks=NULL;o->device=NULL;o->generation=o->channel_cursor=NULL;o->retired=0;}
}
static int midi_start_progress(struct ssx3_sound_midi_tick *,struct ssx3_world_crowd_config *,const struct ssx3_world_crowd_cue *,int16_t,int16_t,const struct ssx3_audio_event_request *,int32_t *,int *);
static const struct ssx3_sound_group_monitor_ops monitor_ops={
 .live_locked=monitor_live,.stop_locked=monitor_stop,.set_volume_locked=monitor_set_volume,
 .ramp_volume_locked=monitor_ramp_volume,.set_pan_locked=monitor_set_pan,
 .set_factor_locked=monitor_set_factor,.pause_locked=monitor_pause,.retain=monitor_retain,.release=monitor_release
};
int ssx3_sound_midi_monitor_binding(struct ssx3_sound_midi_tick *o,struct ssx3_sound_group_monitor_binding *out)
{if(!o||!o->initialized||!out)return EINVAL;*out=(struct ssx3_sound_group_monitor_binding){.ops=&monitor_ops,.receiver=o};return 0;}
/* A monitor outlives its current MIDI player. Capture the actual player's
 * decoded cue and bank while the audio actor still owns that player. */
int ssx3_sound_midi_recipe_capture(const struct ssx3_sound_group_monitor_binding *binding,int32_t handle,struct ssx3_sound_midi_recipe *recipe)
{
 if(!binding||binding->ops!=&monitor_ops||!binding->receiver||!recipe||recipe->source)return EINVAL;
 struct ssx3_sound_midi_tick *o=binding->receiver;if(!o->ticks||!o->ticks->actor)return ENODEV;
 int error=ssx3_native_audio_actor_lock(o->ticks->actor);if(error)return error;
 struct ssx3_sound_midi_recipe actual=binding->recipe;
 if(!actual.source){struct ssx3_sound_midi_player *p=find_player(o,handle,NULL);
  if(p&&p->source&&p->cue)actual=(struct ssx3_sound_midi_recipe){p->source,p->cue,p->bank,p->drum_bank};}
 if(actual.source){
  int owned=0;
  if(!actual.source->closing&&actual.source->complete)
   for(unsigned a=0;a<3;a++)for(unsigned b=0;b<3;b++)for(size_t c=0;c<actual.source->profiles[a].cue_count[b];c++)
    if(actual.cue==&actual.source->profiles[a].cues[b][c])owned=1;
  if(!owned)error=EBUSY;
  else if(!ssx3_world_crowd_retain(actual.source))error=EBUSY;
  else *recipe=actual;
 }
 int unlock=ssx3_native_audio_actor_unlock(o->ticks->actor);return error?error:unlock;
}
int ssx3_sound_midi_recipe_release(const struct ssx3_sound_group_monitor_binding *binding,struct ssx3_sound_midi_recipe *recipe)
{
 if(!recipe||!recipe->source)return 0;
 if(!binding||binding->ops!=&monitor_ops||!binding->receiver)return EINVAL;
 struct ssx3_sound_midi_tick *o=binding->receiver;if(!o->ticks||!o->ticks->actor)return ENODEV;
 int error=ssx3_native_audio_actor_lock(o->ticks->actor);if(error)return error;
 error=ssx3_world_crowd_release(recipe->source);if(!error)*recipe=(struct ssx3_sound_midi_recipe){0};
 int unlock=ssx3_native_audio_actor_unlock(o->ticks->actor);return error?error:unlock;
}
int ssx3_sound_midi_recipe_start(const struct ssx3_sound_group_monitor_binding *binding,const struct ssx3_sound_midi_recipe *recipe,const struct ssx3_audio_event_request *request,int32_t *handle,int *actor_entered)
{
 if(!binding||binding->ops!=&monitor_ops||!recipe||!recipe->source||!recipe->cue||!actor_entered)return ENOTSUP;
 return midi_start_progress(binding->receiver,recipe->source,recipe->cue,recipe->bank,recipe->drum_bank,request,handle,actor_entered);
}
static int play_event(struct ssx3_sound_midi_tick *o,unsigned player)
{
 struct ssx3_sound_midi_player *p=&o->players[player];
 if(!p->cue||p->cursor>=p->cue->event_count)return EINVAL;
 const struct ssx3_world_crowd_event *peek=&p->cue->events[p->cursor];
 --p->delay;
 if(peek->kind==0xf0&&peek->data==0x2f){
  if(!any_notes(o,player))return stop_player(o,player);
  return 0;
 }
 if(p->delay)return 0;
 for(;;){
  if(p->cursor>=p->cue->event_count)return EINVAL;
  const struct ssx3_world_crowd_event *event=&p->cue->events[p->cursor++];
  unsigned lane=event->channel,kind=event->kind;int error=0;
  if(kind==0x80)error=note_off(o,player,lane,event->data);
  else if(kind==0x90)error=note_on(o,player,lane,event->data,event->extra);
  else if(kind==0xb0){
   if(event->data==7){p->lanes[lane].volume=event->extra&0x7fu;error=set_channel_volume(o,player,lane);}
   else if(event->data==10){int16_t pan;if(!ssx3_audio_layer_pan_curve(event->extra,&pan))return EINVAL;
    p->lanes[lane].pan=(uint16_t)((uint16_t)(pan>>6)&1023u);error=set_channel_pan(o,player,lane);}
   else if(event->data==20){p->loop_start=p->cursor;p->loop_valid=1;}
   else if(event->data==30){if(p->repeat>=127)p->repeat=event->extra;
    if(p->repeat){--p->repeat;if(!p->loop_valid||p->loop_start>=p->cue->event_count)return EINVAL;p->cursor=p->loop_start;}}
  }else if(kind==0xc0)p->lanes[lane].program=event->data;
  else if(kind==0xe0){p->lanes[lane].pitch=(uint8_t)((((unsigned)event->extra*128u+event->data)>>7)&0x7fu);error=set_channel_bend(o,player,lane);}
  else if(kind==0xf0&&event->data==0x2f){
   if(!any_notes(o,player))return stop_player(o,player);
   --p->cursor;p->delay=1;return 0;
  }
  if(error)return error;
  if(event->delay){p->delay=event->delay;return 0;}
 }
}
static void midi_tick(void *context)
{
 struct ssx3_sound_midi_tick *o=context;
 for(unsigned i=0;i<16;i++){struct ssx3_sound_midi_player *p=&o->players[i];if(p->state!=3)continue;
  if(p->volume_step){
   uint32_t bits=(uint32_t)p->volume_q16+(uint32_t)p->volume_step;memcpy(&p->volume_q16,&bits,sizeof bits);
   if((p->volume_step<0&&p->volume_q16<=p->volume_target)||(p->volume_step>0&&p->volume_q16>=p->volume_target)){
    p->volume_q16=p->volume_target;p->volume_step=0;
   }
   if(p->volume_q16<0){int error=stop_player(o,i);if(error){tick_error(o->ticks,error);return;}continue;}
   for(unsigned c=0;c<24;c++){struct ssx3_sound_midi_channel *channel=&o->channels[c];
    if(channel->player==(int)i&&channel_live(o,channel)){
     unsigned lane=(unsigned)channel->channel;
     int32_t volume=(int32_t)((int64_t)(p->volume_q16>>16)*p->lanes[lane].volume>>7),ignored;
     int error=ssx3_audio_voice_pool_set_volume_locked(o->ticks->pool,(uint32_t)channel->handle,volume,&ignored);
     if(error){tick_error(o->ticks,error);return;}
    }
   }
  }
  uint32_t target=(p->clock*(uint32_t)p->tempo)/100u;++p->clock;
  while(p->state==3&&p->processed<=target){int error=play_event(o,i);if(error){tick_error(o->ticks,error);return;}++p->processed;}
 }
}
static int midi_shutdown(void *context){return ssx3_sound_midi_tick_close(context);}
static int midi_shutdown_continue(void *context,struct ssx3_native_strm_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_strm_retirement){0};struct ssx3_sound_cancel_outcome child={0};
 int e=ssx3_sound_midi_tick_close_continue(context,&child);out->completed=child.completed;
 out->operation_error=child.operation_error;out->cleanup_error=child.cleanup_error;return e;
}
int ssx3_sound_midi_tick_construct(struct ssx3_sound_midi_tick *o,struct ssx3_audio_tick_owner *ticks)
{
 if(!o||!ticks||!ticks->actor||o->initialized||o->retired||o->monitor_references)return EINVAL;
 int error=ssx3_native_audio_actor_lock(ticks->actor);if(error)return error;o->ticks=ticks;
 for(unsigned i=0;i<24;i++){o->channels[i].handle=-1;o->channels[i].player=0;o->channels[i].channel=-1;o->channels[i].note=o->channels[i].pressed=0;}
 for(unsigned i=0;i<16;i++){o->players[i].handle=-1;o->players[i].state=0;}
 o->initialized=1;struct ssx3_audio_tick_hook hook={midi_tick,o};int committed=0;
 error=ssx3_audio_tick_register(ticks,hook,&committed);o->registered=committed!=0;ticks->shutdown=midi_shutdown;ticks->shutdown_continue=midi_shutdown_continue;ticks->shutdown_context=o;
 int unlock=ssx3_native_audio_actor_unlock(ticks->actor);return error?error:unlock;
}
int ssx3_sound_midi_tick_bind(struct ssx3_sound_midi_tick *o,struct ssx3_sound_device *device,uint32_t *generation,uint32_t *channel_cursor)
{if(!o||!o->initialized||!device||!generation||!channel_cursor||&device->tick!=o->ticks||o->device)return EINVAL;o->device=device;o->generation=generation;o->channel_cursor=channel_cursor;return 0;}
static int midi_start_progress(struct ssx3_sound_midi_tick *o,struct ssx3_world_crowd_config *source,const struct ssx3_world_crowd_cue *cue,int16_t bank,int16_t drum_bank,const struct ssx3_audio_event_request *request,int32_t *game_result,int *actor_entered)
{
 *actor_entered=0;
 if(!o||!o->initialized||!o->device||!source||!cue||!request||!game_result)return EINVAL;
 *game_result=-9;int error=ssx3_native_audio_actor_lock(o->ticks->actor);if(error)return error;
 *actor_entered=1;
 /* The config's file retirement runs outside the actor only after closing
  * admission forbids new readers. Do not inspect freed cue storage first. */
 if(o->closing||source->closing||!source->complete)error=EBUSY;
 else {
  int owned=0;for(unsigned a=0;a<3;a++)for(unsigned b=0;b<3;b++)for(size_t c=0;c<source->profiles[a].cue_count[b];c++)
   if(cue==&source->profiles[a].cues[b][c])owned=1;
  if(!owned||!cue->events||!cue->event_count)error=EINVAL;
 }
 if(error){int unlock=ssx3_native_audio_actor_unlock(o->ticks->actor);return error?error:unlock;}
 *o->generation+=32;if((int32_t)*o->generation<0)*o->generation=0;
 unsigned index;for(index=0;index<16;index++)if(o->players[index].handle<0)break;
 if(index<16){
  if(!ssx3_world_crowd_retain(source))error=EBUSY;
  else {struct ssx3_sound_midi_player *p=&o->players[index];
   for(unsigned lane=0;lane<16;lane++){p->lanes[lane].program=255;p->lanes[lane].volume=127;p->lanes[lane].pitch=64;p->lanes[lane].pan=0;}
   p->source=source;p->cue=cue;p->cursor=p->loop_start=0;p->loop_valid=0;p->clock=p->processed=0;
   p->tempo=(uint16_t)(((uint32_t)request->layer.modulation*100u)>>12);
   p->base_pan=(uint16_t)request->layer.pan;p->pitch_scale=request->layer.pitch_scale;
   p->volume_q16=(int32_t)((uint32_t)(int32_t)request->layer.volume<<16);p->volume_step=0;
   p->bank=bank;p->drum_bank=drum_bank;p->delay=1;p->repeat=255;p->state=3;
   p->handle=(int32_t)(*o->generation|index);*game_result=p->handle;
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(o->ticks->actor);return error?error:unlock;
}
int ssx3_sound_midi_start(struct ssx3_sound_midi_tick *o,struct ssx3_world_crowd_config *source,const struct ssx3_world_crowd_cue *cue,int16_t bank,int16_t drum_bank,const struct ssx3_audio_event_request *request,int32_t *game_result)
{
 if(o&&o->closing)return EBUSY;int actor_entered=0;return midi_start_progress(o,source,cue,bank,drum_bank,request,game_result,&actor_entered);}
int ssx3_sound_midi_tick_close_continue(struct ssx3_sound_midi_tick *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o)return EINVAL;
 *out=o->close_out;if(!o->initialized){out->completed=1;return out->cleanup_error;}if(!o->ticks)return EINVAL;
 struct ssx3_audio_tick_owner *ticks=o->ticks;int error=ssx3_native_audio_actor_lock(ticks->actor);if(error)return error;o->closing=1;
 for(unsigned i=0;i<16;i++)if(o->players[i].handle!=-1){error=stop_player(o,i);if(error)goto pending;}
 if(o->registered){struct ssx3_audio_tick_hook hook={midi_tick,o};int committed=0;
  error=ssx3_audio_tick_unregister(ticks,hook,&committed);if(committed){o->registered=0;if(error&&!o->close_out.cleanup_error)o->close_out.cleanup_error=error;}
  if(!committed)goto pending;}
 ticks->shutdown=NULL;ticks->shutdown_continue=NULL;ticks->shutdown_context=NULL;o->initialized=0;
 if(o->monitor_references)o->retired=1;
 else {o->ticks=NULL;o->device=NULL;o->generation=o->channel_cursor=NULL;o->retired=0;}
 *out=o->close_out;out->completed=1;o->closing=0;o->close_out=(struct ssx3_sound_cancel_outcome){0};
 {int unlock=ssx3_native_audio_actor_unlock(ticks->actor);if(unlock&&!out->cleanup_error)out->cleanup_error=unlock;return out->cleanup_error;}
pending:
 {int unlock=ssx3_native_audio_actor_unlock(ticks->actor);if(unlock&&!o->close_out.cleanup_error)o->close_out.cleanup_error=unlock;
  *out=o->close_out;return error?error:unlock?unlock:EBUSY;}
}
int ssx3_sound_midi_tick_close(struct ssx3_sound_midi_tick *o)
{struct ssx3_sound_cancel_outcome out={0};return ssx3_sound_midi_tick_close_continue(o,&out);}
