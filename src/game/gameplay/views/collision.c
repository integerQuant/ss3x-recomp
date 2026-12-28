#include "gameplay/views/view.h"
#include "gameplay/session/owner.h"
#include "physics/triggers/placement_query.h"
#include "physics/triggers/placement_shape.h"
#include "physics/world/world_contact.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float save(double x){return ssx3_native_pc24_store_extended(x);}
static float add(float a,float b){return ssx3_native_original_add_f32(a,b);}
static float sub(float a,float b){return ssx3_native_original_sub_f32(a,b);}
static float mul(float a,float b){return ssx3_native_original_mul_f32(a,b);}
static float absolute(float x){uint32_t bits;memcpy(&bits,&x,4);bits&=0x7fffffffu;memcpy(&x,&bits,4);return x;}
static int gt(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
static int lt(float a,float b){return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static __m128 reduce(__m128 x){x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));return _mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));}
static float length(__m128 x){return _mm_cvtss_f32(_mm_sqrt_ps(reduce(_mm_mul_ps(x,x))));}
/*5A3E0 is division by the SSE length, not reciprocal refinement and not a
 * zero-vector fallback. Retain the original zero/NaN behavior. */
static __m128 rescale(__m128 x,float desired)
{return _mm_mul_ps(x,_mm_set1_ps(ssx3_native_original_div_f32(desired,length(x))));}
static int query(struct ssx3_game_view *o,__m128 start,__m128 end,struct ssx3_world_contact *contact,float *result,int hint)
{
 float a[4],b[4];_mm_storeu_ps(a,start);_mm_storeu_ps(b,end);
 struct ssx3_player_placement_shape shape;
 int e=ssx3_player_placement_shape_init(&shape,a,b,0.5f,2);if(e)return e;
 return ssx3_player_world_placement_hint(o->game->player_world,&shape,contact,result,hint?&o->placement_hint:NULL);
}
int ssx3_game_view_avoid_collision(struct ssx3_game_view *o)
{
 if(!o||!o->constructed||!o->game||!o->game->player_world||!o->controller||!o->chase.constructed)return EINVAL;
 struct ssx3_game_view_calculation *c=&o->chase.calculation;
 const struct ssx3_render_world *w=o->chase.world;
 __m128 up=_mm_loadu_ps(w->unit_axes[2]),eye=_mm_loadu_ps(c->camera_position),target=_mm_loadu_ps(c->target_position);
 __m128 difference=_mm_sub_ps(target,_mm_add_ps(eye,_mm_mul_ps(up,_mm_set1_ps(o->field_44c))));
 float d[4];_mm_storeu_ps(d,difference);float full=length(difference);d[2]=0.0f;float horizontal=length(_mm_loadu_ps(d));
 double sum=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(full,full),ssx3_native_pc24_mul_pair_extended(horizontal,horizontal));
 float denominator=ssx3_native_original_sqrt_f32(save(sum));
 float ratio=ssx3_native_original_div_f32(horizontal,denominator);if(lt(ratio,0.05f))ratio=0.05f;
 float inverse=ssx3_native_original_div_f32(1.0f,ratio),span=mul(inverse,300.0f),step=mul(inverse,50.0f);
 float original_distance=length(_mm_sub_ps(target,eye));
 __m128 middle=_mm_add_ps(eye,_mm_mul_ps(up,_mm_set1_ps(o->field_44c)));
 __m128 start=_mm_add_ps(middle,_mm_mul_ps(up,_mm_set1_ps(span)));
 __m128 end=_mm_sub_ps(middle,_mm_mul_ps(up,_mm_set1_ps(span)));
 __m128 uc=_mm_shuffle_ps(up,up,0xc9),cross=_mm_mul_ps(difference,uc);
 cross=_mm_sub_ps(_mm_shuffle_ps(cross,cross,0xc9),_mm_mul_ps(uc,_mm_shuffle_ps(difference,difference,0xd2)));
 float dot=_mm_cvtss_f32(reduce(_mm_mul_ps(_mm_loadu_ps(o->vector_450),cross)));
 float sign=gt(dot,0.0f)?-1.0f:1.0f;cross=rescale(cross,mul(sign,50.0f));
 struct ssx3_world_contact contact;float fraction;
 int e=query(o,_mm_add_ps(start,cross),_mm_add_ps(end,cross),&contact,&fraction,1);if(e)return e;
 float prior_lift=o->field_44c;
 if(gt(fraction,0.0f)){
  float change;
  if(gt(fraction,0.5f)){
   change=save(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(fraction),fraction),1.0f),span));
   if(gt(contact.normal[2],0.0f)){
    change=lt(change,step)?sub(step,change):0.0f;o->field_44c=add(change,o->field_44c);
   }else {change=add(change,step);if(gt(change,150.0f))change=0.0f;o->field_44c=sub(o->field_44c,change);}
  }else{
   change=save(ssx3_native_pc24_mul_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(fraction),fraction),1.0f),span));
   if(gt(contact.normal[2],0.0f)){
    change=add(change,step);if(gt(change,150.0f))change=0.0f;o->field_44c=add(change,o->field_44c);
   }else {change=gt(step,change)?sub(step,change):0.0f;o->field_44c=sub(o->field_44c,change);}
  }
  memcpy(o->vector_450,contact.normal,sizeof o->vector_450);
 }
 o->avoidance_changed=o->field_44c!=prior_lift;
 eye=_mm_add_ps(eye,_mm_mul_ps(up,_mm_set1_ps(o->field_44c)));
 eye=_mm_sub_ps(target,rescale(_mm_sub_ps(target,eye),original_distance));
 o->field_44c=mul(o->field_44c,0.97f);_mm_storeu_ps(c->camera_position,eye);
 /*5E880 gates the separate target-to-eye occlusion query, not the first. */
 if(!(o->controller->flags&2u)||o->controller->active_selection==0x5d||o->controller->active_selection==0x3c){
  o->flag_480=o->flag_481=0;return 0;
 }
 e=query(o,_mm_add_ps(target,_mm_mul_ps(up,_mm_set1_ps(100.0f))),eye,&contact,&fraction,0);if(e)return e;
 if(gt(fraction,0.0f)){
  if(!o->flag_481)eye=_mm_loadu_ps(o->vector_470);
  else eye=_mm_add_ps(_mm_add_ps(target,_mm_mul_ps(up,_mm_set1_ps(180.0f))),_mm_mul_ps(_mm_loadu_ps(w->unit_axes[0]),_mm_set1_ps(180.0f)));
  if(!o->flag_480)eye=_mm_add_ps(eye,_mm_mul_ps(_mm_loadu_ps(contact.normal),_mm_set1_ps(50.0f)));
  difference=_mm_sub_ps(target,eye);_mm_storeu_ps(d,difference);o->flag_480=1;
  if(lt(length(difference),2.0f)||(lt(absolute(d[0]),1.0f)&&lt(absolute(d[1]),1.0f))){
   eye=_mm_add_ps(_mm_add_ps(target,_mm_mul_ps(up,_mm_set1_ps(150.0f))),_mm_mul_ps(_mm_loadu_ps(w->unit_axes[0]),_mm_set1_ps(100.0f)));
  }
 }else o->flag_480=0;
 _mm_storeu_ps(c->camera_position,eye);_mm_storeu_ps(o->vector_470,eye);o->flag_481=0;return 0;
}
