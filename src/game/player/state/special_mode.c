#include "player/state/special_mode.h"
#include "player/state/owner.h"
#include "services/modes/game_mode.h"
#include "services/game/game_services.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

void ssx3_player_special_process_initialize(struct ssx3_player_special_process *p)
{static const uint8_t sequence[9]={5,1,0,4,1,0,3,1,0};p->cooldown=0;memcpy(p->sequence,sequence,9);}
void ssx3_player_special_reset(struct ssx3_player_special_mode *s)
{s->state=0;s->index=0;s->taps=0;s->flags=0;}
void ssx3_player_special_event(struct ssx3_player_special_mode *s,int32_t event)
{if((uint32_t)event<3u)s->flags|=(uint8_t)(0x10u<<(unsigned)event);}

/*13FB90 reads and clears the queued edges even when the debounce bit declines
 * them. Simultaneous edges are not separate button presses. */
int ssx3_player_special_consume_events(struct ssx3_player_special_mode *s,struct ssx3_player_special_process *p)
{
 if(!s||!p)return EINVAL;
 uint8_t pending=s->flags&0x70u;s->flags&=0x8fu;
 if(!pending){s->flags&=0xfeu;return 0;}
 if(s->flags&1u)return 0;
 s->flags|=1u;
 if(s->state==-1){if(pending&0x40u)ssx3_player_special_reset(s);return 0;}
 if(s->state==1){if(pending==0x60u)p->cooldown=8;else if(pending&0x40u)s->flags^=2u;return 0;}
 if(s->state!=0)return 0;
 if(pending&0x10u){s->taps=(uint8_t)(s->taps+1u);return 0;}
 if(!(pending&0x20u))return 0;
 /*The source indexes a nine-byte process table with a signed byte. Establish
  * that native bound at the table operation, not at every ordinary field read. */
 if(s->index<0||s->index>=9)return ERANGE;
 if(s->taps!=p->sequence[(unsigned)s->index]){s->state=-1;return 0;}
 s->index=(int8_t)(s->index+1);s->taps=0;
 if(s->index==9){s->state=1;s->index=0;}
 return 0;
}
static __m128 square_sum(__m128 v)
{
 __m128 x=_mm_mul_ps(v,v);x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));
 return _mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));
}
static float length(__m128 v){return _mm_cvtss_f32(_mm_sqrt_ps(square_sum(v)));}
/*147F0: preserve all four lanes and the authored rsqrt refinement order. */
static __m128 normalize(__m128 v,const float refinement[4],const float half[4])
{
 __m128 sum=square_sum(v),r=_mm_rsqrt_ps(sum);
 __m128 x=_mm_mul_ps(_mm_mul_ps(sum,r),r);
 x=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(refinement),x),r),_mm_loadu_ps(half));
 return _mm_mul_ps(x,v);
}
int ssx3_player_special_update(struct ssx3_player_special_mode *s,struct ssx3_player_special_process *process,
 struct ssx3_player *p,struct ssx3_game_mode_process *mode,struct ssx3_game_services_owner *services,
 const float refinement[4],const float half[4],const float fallback[4],int *native_error)
{
 if(!s||!process||!p||!native_error)return EINVAL;
 *native_error=0;
 /*The actual virtual+20 is118D0 (!Player+844), not118C0 itself. */
 if(!ssx3_player_view_icon_class(p))return 0;
 if(!mode||!services||!refinement||!half||!fallback)return EINVAL;
 /*This is deliberately per eligible Player call, NOT once per game frame.
  * A value of one is retained, and the reset discards pending input too. */
 if(process->cooldown>1){ssx3_player_special_reset(s);--process->cooldown;}
 int e=ssx3_player_special_consume_events(s,process);if(e)return e;
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(services,&characters,native_error))return *native_error?*native_error:EIO;
 if(mode->replay_active)s->state=0;
 if(s->state==1){
  p->effect_mode_360=11;p->effect_flag_374=(s->flags&2u)==2u;
  p->effect_scalar_364=1.0f;p->effect_intensity_35c=60.0f;
  p->air_stream_intensity=60.0f;p->effect_intensity_354=60.0f;p->effect_value_370=0;
 }else{
  p->effect_flag_374=1;
  if(p->effect_mode_360==11){
   p->effect_mode_360=0;p->effect_scalar_364=0.0f;p->effect_intensity_35c=0.0f;
   p->air_stream_intensity=0.0f;p->effect_intensity_354=0.0f;p->effect_value_370=1;
  }
 }
 if(p->effect_mode_360!=11||ssx3_native_original_compare_f32(p->camera_scalar_368,0.0f)!=SSX3_NUM_GREATER)return 0;
 __m128 velocity=_mm_loadu_ps(p->velocity);float speed=length(velocity);
 if(ssx3_native_original_compare_f32(speed,p->effect_scalar_378)==SSX3_NUM_LESS&&!ssx3_native_float_equal(speed,0.0f)){
  velocity=normalize(velocity,refinement,half);_mm_storeu_ps(p->velocity,velocity);
  double old=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(1.0f),p->effect_scalar_380);
  old=ssx3_native_pc24_mul_extended(old,speed);
  double target=ssx3_native_pc24_mul_pair_extended(p->effect_scalar_378,p->effect_scalar_380);
  float adjusted=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(old,target));
  velocity=_mm_mul_ps(velocity,_mm_set1_ps(adjusted));_mm_storeu_ps(p->velocity,velocity);
  speed=length(velocity);
 }
 if(ssx3_native_float_equal(p->effect_scalar_37c,0.0f))return 0;
 __m128 tangent=_mm_loadu_ps(p->surface_tangent);
 if(ssx3_native_original_compare_f32(length(tangent),0.001f)!=SSX3_NUM_GREATER||
    ssx3_native_original_compare_f32(length(velocity),0.0001f)!=SSX3_NUM_GREATER)return 0;
 double inverse=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(1.0f),p->effect_scalar_37c);
 float old_weight=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(inverse,speed));
 __m128 old=_mm_mul_ps(normalize(velocity,refinement,half),_mm_set1_ps(old_weight));
 float new_weight=ssx3_native_original_mul_f32(speed,p->effect_scalar_37c);
 __m128 steer=_mm_mul_ps(normalize(tangent,refinement,half),_mm_set1_ps(new_weight));
 _mm_storeu_ps(p->velocity,_mm_add_ps(steer,old));
 /*13FFC4/13FFD6 together test unordered. A finite negative X is retained. */
 if(ssx3_native_original_compare_f32(p->velocity[0],0.0f)==SSX3_NUM_UNORDERED)
  memcpy(p->velocity,fallback,4*sizeof(float));
 return 0;
}
