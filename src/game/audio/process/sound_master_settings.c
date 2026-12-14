#include "audio/process/sound_master_settings.h"
#include "audio/mixer/master_gain.h"
#include "services/numeric/renderer_numeric.h"
#include "audio/music/context.h"
#include <errno.h>
#include <string.h>
/* Writable process setting from the original image's 2FFCC0 initializer. */
float ssx3_process_sound_monitor_release_seconds=0.5f;
float ssx3_process_sound_surface_stop_seconds=0x1.41eb42p+2f;
static void apply_fade(struct ssx3_sound_master_settings *s,uint32_t channels,float value)
{
 static const unsigned indices[]={1,5,4,2,3,6,7,8,9,10};
 static const uint32_t masks[]={1,2,4,8,128,32,64,16,256,512};
 for(unsigned i=0;i<10;i++)if(channels&masks[i]){
  unsigned index=indices[i];s->factors[index]=value;
  struct ssx3_sound_gain_value *v=&s->values[index];
  v->factored=ssx3_native_original_mul_f32(value,v->scaled);
  v->effective=ssx3_native_original_mul_f32(v->factored,s->modifiers[index]);
  if(index==4)for(unsigned j=0;j<10;j++)
   s->effect_gains[j]=ssx3_native_original_mul_f32(v->effective,s->globals->effect_multipliers[j]);
 }
}
/* 108C90 retains the target and the actual F32 step. */
void ssx3_sound_settings_fade(struct ssx3_sound_master_settings *s,uint32_t channels,float target,float seconds)
{
 if(!s)return;
 int zero=ssx3_native_float_equal(seconds,0.0f);
 if(zero){apply_fade(s,channels,target);return;}
 s->fade_target=target;s->fade_channels=channels;
 double step=ssx3_native_pc24_sub_extended(target,s->fade_value);
 step=ssx3_native_pc24_divide_memory(step,seconds);
 step=ssx3_native_pc24_divide_memory(step,60.0f);
 s->fade_step=ssx3_native_pc24_store_extended(step);
 zero=ssx3_native_float_equal(0.0f,s->fade_step);
 if(!zero)s->fade_active=1;
}
/* 108FB0 updates the same factors and channel values used by 108940. */
void ssx3_sound_settings_update_fade(struct ssx3_sound_master_settings *s)
{
 if(!s||!s->fade_active)return;
 float next=ssx3_native_original_add_f32(s->fade_step,s->fade_value);
 enum ssx3_numeric_order direction=ssx3_native_original_compare_f32(s->fade_step,0.0f);
 s->fade_value=next;
 enum ssx3_numeric_order position=ssx3_native_original_compare_f32(next,s->fade_target);
 if((direction==SSX3_NUM_LESS&&position==SSX3_NUM_LESS)||
    (direction!=SSX3_NUM_LESS&&position==SSX3_NUM_GREATER)){
  s->fade_value=s->fade_target;s->fade_active=0;
 }
 apply_fade(s,s->fade_channels,s->fade_value);
}
/* 109400 records the target even when no timed change is admitted. */
int ssx3_sound_settings_factor_target(struct ssx3_sound_master_settings *s,unsigned index,float target,float seconds,uint8_t timed)
{
 if(!s||index>=11)return EINVAL;
 s->factor_target[index]=target;
 int equal=ssx3_native_float_equal(target,s->modifiers[index]);
 if(equal){
  s->factor_step[index]=0.0f;return 0;
 }
 if(timed){
  double step=ssx3_native_pc24_sub_extended(target,s->modifiers[index]);
  step=ssx3_native_pc24_divide_memory(step,seconds);
  step=ssx3_native_pc24_divide_memory(step,60.0f);
  s->factor_step[index]=ssx3_native_pc24_store_extended(step);
 }
 return 0;
}
/* 109320: only the real stream-zero monitor affects the channel mask. */
void ssx3_sound_settings_monitor(struct ssx3_sound_master_settings *s,int32_t stream,float seconds,float target)
{
 if(!s)return;
 if(stream==3){
  if(s->monitor_enabled){
   uint32_t channels=s->monitored_stream==0?UINT32_C(0x173):0;
   ssx3_sound_settings_fade(s,channels,1.0f,seconds);
   s->monitored_stream=stream;s->monitor_enabled=0;s->monitored_target=target;
  }
 }else if(!s->monitor_enabled){
  uint32_t channels=stream==0?UINT32_C(0x173):0;
  ssx3_sound_settings_fade(s,channels,target,seconds);
  s->monitored_target=target;s->monitor_enabled=1;s->monitored_stream=stream;s->monitor_seen=0;
 }
}
/* 109460 mutates factors and their factored channels in physical order. */
void ssx3_sound_settings_update_factors(struct ssx3_sound_master_settings *s)
{
 if(!s||!s->factor_ramping)return;
 s->factor_ramping=0;
 for(unsigned i=0;i<11;i++){
  float step=s->factor_step[i];
  /* FUCOM admits unordered steps; loading preserves the source
   * signalling-NaN exception. */
  int zero=ssx3_native_float_equal(0.0f,step);
  if(zero)continue;
  float next=ssx3_native_original_add_f32(step,s->modifiers[i]);
  enum ssx3_numeric_order direction=ssx3_native_original_compare_f32(step,0.0f);
  s->modifiers[i]=next;
  enum ssx3_numeric_order position=ssx3_native_original_compare_f32(next,s->factor_target[i]);
  int done=direction==SSX3_NUM_LESS?
   (position==SSX3_NUM_LESS||position==SSX3_NUM_EQUAL):
   (position==SSX3_NUM_GREATER||position==SSX3_NUM_EQUAL);
  if(done){s->modifiers[i]=s->factor_target[i];s->factor_step[i]=0.0f;}
  else s->factor_ramping=1;
  s->values[i].effective=ssx3_native_original_mul_f32(s->values[i].factored,s->modifiers[i]);
 }
 for(unsigned i=0;i<10;i++)
  s->effect_gains[i]=ssx3_native_original_mul_f32(s->globals->effect_multipliers[i],s->values[4].effective);
}
struct ssx3_sound_gain_globals ssx3_process_sound_gain_globals={
 .multipliers={1.0f,1.0f,1.0f,1.0f,1.0f,1.0f,1.0f,1.0f,1.0f,1.0f},
 .effect_multipliers={1.0f,1.0f,1.0f,1.0f,1.0f,1.0f,1.0f,1.0f,1.0f,1.0f}
};
int ssx3_sound_master_settings_construct(struct ssx3_sound_master_settings *owner,struct ssx3_audio_channel_actor *actor,struct ssx3_sound_gain_globals *globals,struct ssx3_native_music_context *music)
{
 if(!owner||!actor||!globals||!music)return EINVAL;
 memset(owner,0,sizeof *owner);owner->actor=actor;owner->globals=globals;owner->music=music;
 owner->fade_value=1.0f;
 owner->monitored_stream=3;owner->monitored_target=1.0f;
 for(unsigned i=0;i<11;i++){owner->factors[i]=1.0f;owner->modifiers[i]=1.0f;}
 /* 10BBFF supplies this exact original default to index zero. */
 const uint32_t initial_bits=0x3f68ba2fu;float initial;
 memcpy(&initial,&initial_bits,sizeof initial);
 return ssx3_sound_master_settings_set(owner,initial);
}
int ssx3_sound_master_settings_set(struct ssx3_sound_master_settings *owner,float value)
{return ssx3_sound_gain_settings_set_channel(owner,0,value);}
int ssx3_sound_gain_settings_set_channel(struct ssx3_sound_master_settings *owner,unsigned index,float value)
{
 if(!owner||!owner->actor||!owner->globals||!owner->music||index>10)return EINVAL;
 if(owner->music_update_error)return owner->music_update_error;
 enum ssx3_numeric_order first=ssx3_native_original_compare_f32(value,1.0f);
 int clamped_low=0;
 if(first==SSX3_NUM_LESS){
  enum ssx3_numeric_order zero=ssx3_native_original_compare_f32(0.0f,value);
  if(zero==SSX3_NUM_GREATER){value=0.0f;clamped_low=1;}
 }
 if(!clamped_low){
  enum ssx3_numeric_order upper=ssx3_native_original_compare_f32(value,1.0f);
  if(upper!=SSX3_NUM_LESS)value=1.0f;
 }
 struct ssx3_sound_gain_value *gain=&owner->values[index];
 gain->requested=value;
 if(index==0)gain->scaled=value;
 else {
  /* Mapping from the authenticated 108B48 jump table to the original
   * writable process multipliers at 2FFC50 through 2FFC74. */
  static const unsigned map[11]={0,1,3,4,2,0,5,6,7,8,9};
  gain->scaled=ssx3_native_original_mul_f32(owner->globals->multipliers[map[index]],value);
 }
 /* 104F10 is reached here for channel 1, then again after the effective
  * value store. Its empty-slot path has no effect. Preserve each live load
  * and the already completed source stores on native refusal. */
 if(index==1&&owner->music->current_sequence){
  int error=owner->music_update?owner->music_update(owner->music_update_context):ENOTSUP;
  if(error){owner->music_update_error=error;return error;}
 }
 gain->factored=ssx3_native_original_mul_f32(owner->factors[index],gain->scaled);
 gain->effective=ssx3_native_original_mul_f32(gain->factored,owner->modifiers[index]);
 if(index==1&&owner->music->current_sequence){
  int error=owner->music_update?owner->music_update(owner->music_update_context):ENOTSUP;
  if(error){owner->music_update_error=error;return error;}
 }
 if(index==4){
  for(unsigned i=0;i<10;i++)
   owner->effect_gains[i]=ssx3_native_original_mul_f32(owner->globals->effect_multipliers[i],gain->effective);
 }
 if(index!=0)return 0;
 double retained=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(gain->effective),127.0f);
 uint32_t bits=ssx3_native_pc24_integer_low_word(retained);
 uint8_t low=(uint8_t)bits;int8_t master;memcpy(&master,&low,sizeof master);
 return ssx3_audio_actor_set_master_gain(owner->actor,master);
}

/* These are the real 10A930 / 10A980 / 10A9E0 calls; each retains the
 * successfully completed prefix if a later native operation fails. */
#include "audio/device/settings_numeric.h"
int ssx3_sound_settings_option_a(struct ssx3_sound_master_settings *owner,int32_t option)
{
 if(!owner)return EINVAL;float value=ssx3_native_audio_option_gain(option);int e;
 if((e=ssx3_sound_gain_settings_set_channel(owner,1,value)))return e;
 if((e=ssx3_sound_gain_settings_set_channel(owner,8,value)))return e;
 if(owner->secondary_enabled&&owner->output_mode!=2)
  return ssx3_sound_gain_settings_set_channel(owner,2,value);
 return 0;
}
int ssx3_sound_settings_option_b(struct ssx3_sound_master_settings *owner,int32_t option)
{
 if(!owner)return EINVAL;float value=ssx3_native_audio_option_gain(option);int e;
 static const unsigned channels[]={5,3,6,7};
 for(unsigned i=0;i<4;i++)if((e=ssx3_sound_gain_settings_set_channel(owner,channels[i],value)))return e;
 if(owner->extra_enabled){
  if((e=ssx3_sound_gain_settings_set_channel(owner,9,value)))return e;
  if((e=ssx3_sound_gain_settings_set_channel(owner,10,value)))return e;
 }
 return 0;
}
int ssx3_sound_settings_option_c(struct ssx3_sound_master_settings *owner,int32_t option)
{
 if(!owner)return EINVAL;
 return ssx3_sound_gain_settings_set_channel(owner,4,ssx3_native_audio_option_gain(option));
}
int ssx3_sound_settings_secondary(struct ssx3_sound_master_settings *owner,uint8_t enabled)
{
 if(!owner)return EINVAL;int e;
 if(enabled&&owner->output_mode!=2&&owner->output_mode!=3){
  if((e=ssx3_sound_gain_settings_set_channel(owner,2,owner->values[1].requested)))return e;
  owner->secondary_enabled=1;
 }else{
  if((e=ssx3_sound_gain_settings_set_channel(owner,2,0.0f)))return e;
  owner->secondary_enabled=0;
 }
 return 0;
}
int ssx3_sound_settings_extra(struct ssx3_sound_master_settings *owner,uint8_t enabled)
{
 if(!owner)return EINVAL;int e;
 float first=enabled?owner->values[5].requested:0.0f;
 if((e=ssx3_sound_gain_settings_set_channel(owner,9,first)))return e;
 /* Original reloads channel 5 after the first call. */
 float second=enabled?owner->values[5].requested:0.0f;
 if((e=ssx3_sound_gain_settings_set_channel(owner,10,second)))return e;
 owner->extra_enabled=enabled;return 0;
}
