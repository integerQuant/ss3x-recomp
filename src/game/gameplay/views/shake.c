#include "gameplay/views/view.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "replay/replay_owner.h"
#include "player/state/owner.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float save(double x){return ssx3_native_pc24_store_extended(x);}
static float add(float a,float b){return ssx3_native_original_add_f32(a,b);}
static float sub(float a,float b){return ssx3_native_original_sub_f32(a,b);}
static float mul(float a,float b){return ssx3_native_original_mul_f32(a,b);}
static int gt(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static int lt(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static __m128 reduce(__m128 x){x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));return _mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));}
static float length(__m128 x){return _mm_cvtss_f32(_mm_sqrt_ps(reduce(_mm_mul_ps(x,x))));}
/*62210/634C0 draw from202C60, NOT the independent gameplay202C70 stream.
 * A period is lower + unit*width, not a range(lower, upper) call. */
static double unit(struct ssx3_game_random *r)
{
 uint32_t bits=(ssx3_game_random_next(r)&0x7fffffu)|0x3f800000u;float value;memcpy(&value,&bits,4);
 return ssx3_native_pc24_sub_extended(value,1.0f);
}
static float period(struct ssx3_game_random *r,float lower,float width)
{
 double value=ssx3_native_pc24_mul_extended(unit(r),save(ssx3_native_pc24_sub_extended(width,0.0f)));
 value=ssx3_native_pc24_add_memory_extended(value,lower);
 return save(ssx3_native_pc24_add_memory_extended(value,0.0f));
}
static float amplitude(struct ssx3_game_random *r,float amount)
{
 float negative=ssx3_native_original_negate_f32(amount);
 /* Preserve the draw before the original subtraction/multiply/add chain. */
 double fraction=unit(r),width=ssx3_native_pc24_sub_extended(amount,negative);
 return save(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_registers(fraction,width),negative));
}
static void begin(struct ssx3_game_view_shake *s,struct ssx3_game_random *r,float lower,float width,float strength)
{
 for(unsigned i=0;i<3;i++)s->period[i]=period(r,lower,width);
 float vertical=mul(strength,1.6f);
 for(unsigned i=0;i<3;i++)s->current[i]=amplitude(r,i==2?vertical:strength);
 memset(s->previous,0,3*sizeof(float));memset(s->elapsed,0,3*sizeof(float));
 lower=mul(lower,0.5f);width=mul(width,0.5f);strength=mul(strength,0.5f);
 for(unsigned i=3;i<6;i++)s->period[i]=period(r,lower,width);
 for(unsigned i=3;i<6;i++)s->current[i]=amplitude(r,i==5?mul(vertical,0.5f):strength);
 memset(s->previous+3,0,3*sizeof(float));memset(s->elapsed+3,0,3*sizeof(float));s->active=0;s->fade=0.0f;
}
static void apply(struct ssx3_game_view_chase *o,struct ssx3_game_random *r,int active,
 const struct ssx3_game_view_shake_tuning *t,float strength)
{
 struct ssx3_game_view_shake *s=&o->shake;const float tick=0x1.111112p-6f;
 if(active)s->fade=0.0f;else if(s->active)s->fade=2.0f;s->active=(uint8_t)active;
 if(gt(s->fade,0.0f)){float next=sub(s->fade,tick);s->fade=lt(next,0.0f)?0.0f:next;}
 float fade=gt(s->fade,0.0f)?ssx3_native_original_div_f32(s->fade,2.0f):1.0f;
 if(!active&&!gt(s->fade,0.0f))return;
 for(unsigned i=0;i<3;i++)s->elapsed[i]=add(s->elapsed[i],tick);
 float vertical=mul(strength,1.6f);
 for(unsigned i=0;i<6;i++){
  float lower=t->period,width=t->width,amount=i%3==2?vertical:strength;
  if(i>=3){lower=mul(lower,0.5f);width=mul(width,0.5f);amount=mul(amount,0.5f);}
  /* Source advances only the first three elapsed cells here. The second
   * bank's frozen elapsed values are an original behavior, not a repair. */
  if(gt(s->elapsed[i],s->period[i])){
   s->previous[i]=s->current[i];s->period[i]=period(r,lower,width);s->current[i]=amplitude(r,amount);
   s->elapsed[i]=sub(s->elapsed[i],s->period[i]);
  }
 }
 float weight[6];for(unsigned i=0;i<6;i++)weight[i]=ssx3_game_view_smooth_remap(0.0f,s->period[i],s->elapsed[i]);
 float movement[4]={0};
 for(unsigned i=0;i<3;i++){
  double a=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,weight[i]),s->previous[i]);
  double b=ssx3_native_pc24_mul_pair_extended(weight[i],s->current[i]);float first=save(ssx3_native_pc24_add_registers(b,a));
  a=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,weight[i+3]),s->previous[i+3]);
  b=ssx3_native_pc24_mul_pair_extended(weight[i+3],s->current[i+3]);
  movement[i]=save(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_add_registers(b,a),first));
 }
 struct ssx3_game_view_calculation *c=&o->calculation;
 float distance=150.0f;
 if(t->scale_distance){float d=length(_mm_sub_ps(_mm_loadu_ps(c->target_position),_mm_loadu_ps(c->camera_position)));if(!lt(150.0f,d))distance=d;}
 float scale=mul(mul(distance,0.1f),fade);
 _mm_storeu_ps(c->target_position,_mm_add_ps(_mm_loadu_ps(c->target_position),_mm_mul_ps(_mm_loadu_ps(movement),_mm_set1_ps(scale))));
}
int ssx3_game_view_request_shake(struct ssx3_game_view *o,unsigned kind,float strength,float distance)
{
 if(!o||!o->constructed||!o->game||!o->game->replay||kind>=5)return EINVAL;
 int32_t replay=o->game->replay->state;
 if(replay!=0&&replay<10&&kind>=1&&kind<=4)return 0;
 const struct ssx3_game_view_shake_tuning *t=&o->chase.process->shake[kind];float scale=1.0f;
 if(gt(distance,0.0f)&&gt(t->distance,0.0f)){
  double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(distance),distance),t->distance);
  scale=save(ssx3_native_pc24_subtract_reverse_memory(ratio,2.0f));
  if(gt(scale,1.0f))scale=1.0f;else if(lt(scale,0.0f))scale=0.0f;
 }
 double value=ssx3_native_pc24_mul_pair_extended(scale,t->strength);
 strength=save(ssx3_native_pc24_mul_extended(value,strength));
 if(gt(strength,o->field_444)){o->field_440=(int32_t)kind;o->field_444=strength;}
 o->flag_448=1;return 0;
}
int ssx3_game_view_update_shake(struct ssx3_game_view *o)
{
 if(!o||!o->constructed||!o->game||!o->game->replay||!o->chase.constructed)return EINVAL;
 struct ssx3_game_view_chase *chase=&o->chase;struct ssx3_player *player=chase->calculation.target.player;
 if(!(chase->process->frame_flags&1u)&&gt(player->camera_scalar_368,0.1f)){
  float speed=mul(length(_mm_loadu_ps(player->velocity)),0.036f),fraction;
  if(lt(speed,60.0f))fraction=0.0f;else if(gt(speed,120.0f))fraction=1.0f;
  else fraction=save(ssx3_native_pc24_divide_registers(ssx3_native_pc24_sub_extended(speed,60.0f),ssx3_native_pc24_sub_extended(120.0f,60.0f)));
  unsigned kind=gt(fraction,0.7f)?3u:gt(fraction,0.4f)?2u:1u;
  int e=ssx3_game_view_request_shake(o,kind,fraction,0.0f);if(e)return e;
 }
 const struct ssx3_game_view_shake_tuning *t=&chase->process->shake[o->field_440];
 struct ssx3_game_random *random=&o->game->world->render->random;
 if(o->flag_448&&!o->flag_449)begin(&chase->shake,random,t->period,t->width,o->field_444);
 apply(chase,random,o->flag_448,t,o->field_444);
 o->flag_449=o->flag_448;o->flag_448=0;o->field_444=0.0f;return 0;
}
