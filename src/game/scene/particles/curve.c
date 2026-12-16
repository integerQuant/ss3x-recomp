#include "scene/particles/curve.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
#include "frontend/scenes/particle_sample.h"
static __m128 mulps_ordered(__m128 a,__m128 b)
{ __asm__ volatile("mulps %1,%0" : "+x"(a) : "x"(b)); return a; }
static __m128 addps_ordered(__m128 a,__m128 b)
{ __asm__ volatile("addps %1,%0" : "+x"(a) : "x"(b)); return a; }
static __m128 subps_ordered(__m128 a,__m128 b)
{ __asm__ volatile("subps %1,%0" : "+x"(a) : "x"(b)); return a; }
static __m128 reciprocal_estimate(__m128 a)
{ __m128 result; __asm__ volatile("rcpps %1,%0" : "=x"(result) : "x"(a)); return result; }
/* 1C7FD0. RCPPS estimates are intentionally the host instruction; exact
 * original-silicon estimate fidelity remains a qualification requirement. */
void ssx3_particle_curve_initialize(struct ssx3_particle_curve *curve,
 int32_t count,int32_t copies,float duration,float lifetime,const float vector[4],
 float scale,const float initial_vector[4])
{
 double product=ssx3_native_pc24_mul_pair_extended(duration,scale);
 curve->particle_count=count;
 curve->additional_copies=copies;
 float denominator=ssx3_native_original_i32_f32(count);
 curve->time_step=ssx3_native_pc24_div_store(product,denominator);
 float stored_scale=ssx3_native_original_load_store_f32(scale);
 __m128 x=_mm_set1_ps(stored_scale);
 __m128 estimate=reciprocal_estimate(x);
 float converted=ssx3_native_original_i32_f32(copies);
 __m128 t=mulps_ordered(x,estimate);
 double divisor=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(converted),1.0f);
 t=mulps_ordered(t,estimate);
 __m128 twice=addps_ordered(estimate,estimate);
 __m128 v=_mm_loadu_ps(vector);
 double copy_fraction=ssx3_native_pc24_divide_reverse_memory(divisor,1.0f);
 __m128 corrected=subps_ordered(twice,t);
 __m128 estimate2=reciprocal_estimate(x);
 __m128 t2=mulps_ordered(x,estimate2);
 v=mulps_ordered(v,corrected);
 t2=mulps_ordered(t2,estimate2);
 __m128 twice2=addps_ordered(estimate2,estimate2);
 v=mulps_ordered(v,subps_ordered(twice2,t2));
 _mm_storeu_ps(curve->scaled_vector,v);
 curve->scale=scale;
 /* Source ECX has advanced by0x140: these are distinct +30/+34. */
 curve->copy_fraction=ssx3_native_pc24_store_extended(copy_fraction);
 curve->scaled_lifetime=ssx3_native_original_mul_f32(lifetime,scale);
 memcpy(curve->initial_vector,initial_vector,sizeof curve->initial_vector);
 curve->initial_uv[0]=1.0f;curve->initial_uv[1]=1.0f;
 curve->initial_uv[2]=0.0f;curve->initial_uv[3]=0.0f;
}

/* 1C8140 and 1C8170, called in this order by 1C9D50. */
void ssx3_particle_curve_set_radius(struct ssx3_particle_curve *curve,
 float center,float end,float radius)
{
 curve->radius=radius;
 curve->radius_origin=ssx3_native_original_sub_product(center,radius,1.5f);
 curve->radius_delta=ssx3_native_original_sub_f32(end,center);
}
void ssx3_particle_curve_set_phase(struct ssx3_particle_curve *curve,
 float start,float end)
{
 float step=ssx3_native_original_sub_mul_f32(end,start,curve->scale);
 curve->phase_step=step;
 curve->phase_origin=ssx3_native_original_mul_sub_f32(start,curve->scale,step);
}

/* 1C8860: all four input vectors remain live and disjoint from the curve
 * through this operation, as established at effect configuration. */
void ssx3_particle_curve_set_color(struct ssx3_particle_curve *curve,
 const float start[4],const float end[4],const float variation_a[4],
 const float variation_b[4],float duration)
{
 __m128 a=_mm_loadu_ps(variation_a),b=_mm_loadu_ps(variation_b);
 double scaled=ssx3_native_pc24_mul_pair_extended(duration,curve->scale);
 __m128 sum=addps_ordered(a,b);
 __m128 base=_mm_loadu_ps(start);
 sum=mulps_ordered(sum,_mm_set1_ps(1.5f));
 _mm_storeu_ps(curve->color_origin,subps_ordered(base,sum));
 __m128 end_value=_mm_loadu_ps(end);
 float scaled_time=ssx3_native_pc24_store_extended(scaled);
 scaled_time=ssx3_native_original_load_store_f32(scaled_time);
 __m128 difference=subps_ordered(end_value,_mm_loadu_ps(start));
 __m128 x=_mm_set1_ps(scaled_time), estimate=reciprocal_estimate(x);
 __m128 product=mulps_ordered(x,estimate);
 product=mulps_ordered(product,estimate);
 __m128 twice=addps_ordered(estimate,estimate);
 difference=mulps_ordered(difference,subps_ordered(twice,product));
 _mm_storeu_ps(curve->color_slope,difference);
 memcpy(curve->color_variation_a,variation_a,sizeof curve->color_variation_a);
 memcpy(curve->color_variation_b,variation_b,sizeof curve->color_variation_b);
}

static __m128 reciprocal_refined(float value)
{
 __m128 x=_mm_set1_ps(ssx3_native_original_load_store_f32(value));
 __m128 estimate=reciprocal_estimate(x);
 __m128 product=mulps_ordered(x,estimate);
 product=mulps_ordered(product,estimate);
 return subps_ordered(addps_ordered(estimate,estimate),product);
}
static void project3(float out[4],const float xyz[3],float w,const float matrix[16])
{
 float v[4]={xyz[0],xyz[1],xyz[2],w};
 ssx3_native_project_vector(out,v,matrix);
}
/* 1C9D50 transform and centering of the actual preset's spatial curves. */
void ssx3_particle_curve_set_vectors(struct ssx3_particle_curve *curve,
 const struct ssx3_particle_vector_preset *preset,const float matrix[16],
 const float initial_vector[4])
{
 float v[4];
 memcpy(curve->target_time_slope,initial_vector,sizeof curve->target_time_slope);
 project3(curve->target_origin,preset->target_center,1.0f,matrix);
 project3(curve->target_variation[0],preset->target_variation[0],0.0f,matrix);
 project3(curve->target_variation[1],preset->target_variation[1],0.0f,matrix);
 __m128 a=_mm_loadu_ps(curve->target_variation[0]);
 __m128 b=_mm_loadu_ps(curve->target_variation[1]);
 __m128 center=_mm_loadu_ps(curve->target_origin);
 __m128 sum=mulps_ordered(addps_ordered(a,b),_mm_set1_ps(1.5f));
 _mm_storeu_ps(curve->target_origin,subps_ordered(center,sum));
 project3(v,preset->motion_center,0.0f,matrix);
 _mm_storeu_ps(curve->motion_origin,mulps_ordered(_mm_loadu_ps(v),reciprocal_refined(preset->motion_divisor)));
 for(unsigned i=0;i<3;i++) {
  project3(v,preset->motion_variation[i],0.0f,matrix);
  _mm_storeu_ps(curve->motion_variation[i],mulps_ordered(_mm_loadu_ps(v),reciprocal_refined(preset->motion_divisor)));
 }
 sum=addps_ordered(_mm_loadu_ps(curve->motion_variation[0]),_mm_loadu_ps(curve->motion_variation[1]));
 sum=addps_ordered(sum,_mm_loadu_ps(curve->motion_variation[2]));
 sum=mulps_ordered(sum,_mm_set1_ps(1.5f));
 center=_mm_loadu_ps(curve->motion_origin);
 _mm_storeu_ps(curve->motion_origin,subps_ordered(center,sum));
}

static void scaled_argb_to_rgba(float out[4],const float argb[4])
{
 float rgba[4]={argb[1],argb[2],argb[3],argb[0]};
 _mm_storeu_ps(out,mulps_ordered(_mm_loadu_ps(rgba),_mm_set1_ps(128.0f)));
}
void ssx3_particle_curve_configure_values(struct ssx3_particle_curve *curve,
 const struct ssx3_particle_curve_preset *preset,const float matrix[16],
 const float initial_vector[4],float random_selector,struct ssx3_game_random *random)
{
 ssx3_particle_curve_set_radius(curve,preset->radius_center,preset->radius_end,preset->radius);
 float half=ssx3_native_original_mul_f32(preset->phase_width,0.5f);
 float end=ssx3_native_original_add_f32(preset->phase_center,half);
 float start=ssx3_native_original_sub_f32(preset->phase_center,half);
 ssx3_particle_curve_set_phase(curve,start,end);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(random_selector,0.0f);
 if(order==SSX3_NUM_LESS)
  curve->random_cursor=ssx3_game_random_next(random)&0x7fffu;
 else
  memcpy(&curve->random_cursor,&random_selector,sizeof curve->random_cursor);
 ssx3_particle_curve_set_vectors(curve,&preset->vectors,matrix,initial_vector);
 float color_start[4],color_end[4],variation_a[4],variation_b[4];
 scaled_argb_to_rgba(variation_b,preset->color_variation_b_argb);
 float color_duration=ssx3_native_original_mul_add_f32(preset->phase_width,0.5f,preset->phase_center);
 scaled_argb_to_rgba(variation_a,preset->color_variation_a_argb);
 scaled_argb_to_rgba(color_end,preset->color_end_argb);
 scaled_argb_to_rgba(color_start,preset->color_start_argb);
 ssx3_particle_curve_set_color(curve,color_start,color_end,variation_a,variation_b,color_duration);
 order=ssx3_native_original_compare_f32(preset->duration,0.0f);
 float end_time=order==SSX3_NUM_LESS ?
  ssx3_native_original_mul_add_f32(preset->phase_width,0.5f,preset->phase_center) : 0.0f;
 curve->elapsed=ssx3_native_original_mul_f32(end_time,curve->scale);
}

static void bounds_include(struct ssx3_particle_bounds *bounds,const float point[4])
{
 for(unsigned i=0;i<3;i++)
  if(ssx3_native_original_compare_f32(bounds->minimum[i],point[i])==SSX3_NUM_GREATER)
   memcpy(&bounds->minimum[i],&point[i],sizeof(float));
 for(unsigned i=0;i<3;i++)
  if(ssx3_native_original_compare_f32(bounds->maximum[i],point[i])==SSX3_NUM_LESS)
   memcpy(&bounds->maximum[i],&point[i],sizeof(float));
}
static void bounds_init(struct ssx3_particle_bounds *bounds,__m128 point)
{
 _mm_storeu_ps(bounds->minimum,point);
 _mm_storeu_ps(bounds->maximum,point);
}
/* Initial target and motion boxes of 1C8F60. This does not calculate the
 * later trajectory extrema and therefore is not a complete bounds result. */
void ssx3_particle_curve_bounds_extents(const struct ssx3_particle_curve *curve,
 struct ssx3_particle_bounds *target,struct ssx3_particle_bounds *motion)
{
 float point[4];
 __m128 base=_mm_loadu_ps(curve->target_origin);
 __m128 first=_mm_loadu_ps(curve->target_variation[0]);
 __m128 second=_mm_loadu_ps(curve->target_variation[1]);
 __m128 twice_first=mulps_ordered(first,_mm_set1_ps(2.0f));
 __m128 twice_second=mulps_ordered(second,_mm_set1_ps(2.0f));
 bounds_init(target,addps_ordered(addps_ordered(base,first),second));
 for(unsigned i=1;i<4;i++) {
  __m128 a=(i&1)?twice_first:first,b=(i&2)?twice_second:second;
  _mm_storeu_ps(point,addps_ordered(addps_ordered(base,a),b));
  bounds_include(target,point);
 }
 for(unsigned i=1;i<4;i++) {
  float count=ssx3_native_original_i32_f32(curve->particle_count);
  count=ssx3_native_original_load_store_f32(count);
  __m128 a=(i&1)?twice_first:first,b=(i&2)?twice_second:second;
  __m128 slope=mulps_ordered(_mm_loadu_ps(curve->target_time_slope),_mm_set1_ps(count));
  _mm_storeu_ps(point,addps_ordered(addps_ordered(addps_ordered(base,a),b),slope));
  bounds_include(target,point);
 }
 base=_mm_loadu_ps(curve->motion_origin);
 __m128 variation[3],twice[3];
 for(unsigned i=0;i<3;i++) {
  variation[i]=_mm_loadu_ps(curve->motion_variation[i]);
  twice[i]=mulps_ordered(variation[i],_mm_set1_ps(2.0f));
 }
 bounds_init(motion,addps_ordered(addps_ordered(addps_ordered(base,variation[0]),variation[1]),variation[2]));
 static const unsigned corner_order[7]={1,2,4,3,5,6,7};
 for(unsigned corner=0;corner<7;corner++) {
  unsigned mask=corner_order[corner];
  __m128 v=base;
  for(unsigned i=0;i<3;i++)v=addps_ordered(v,(mask&(1u<<i))?twice[i]:variation[i]);
  _mm_storeu_ps(point,v);bounds_include(motion,point);
 }
}

static float f32_bits(uint32_t bits)
{ float result;memcpy(&result,&bits,sizeof result);return result; }
static float trajectory_polynomial(float time)
{
 double x=ssx3_native_pc24_mul_pair_extended(time,f32_bits(0x3de76c8bu));
 x=ssx3_native_pc24_sub_memory_extended(x,f32_bits(0x3f3ae148u));
 x=ssx3_native_pc24_mul_extended(x,time);
 return ssx3_native_pc24_store_extended(x);
}
static void include_trajectory(struct ssx3_particle_bounds *result,
 const struct ssx3_particle_bounds *target,__m128 velocity,__m128 from_max,
 __m128 from_min,float polynomial_time,float linear_time)
{
 float factor=ssx3_native_original_load_store_f32(trajectory_polynomial(polynomial_time));
 float time=ssx3_native_original_load_store_f32(linear_time);
 __m128 linear=mulps_ordered(velocity,_mm_set1_ps(time));
 __m128 high=mulps_ordered(from_max,_mm_set1_ps(factor));
 __m128 low=mulps_ordered(from_min,_mm_set1_ps(factor));
 float point[4];
 __m128 p=addps_ordered(_mm_loadu_ps(target->minimum),linear);
 _mm_storeu_ps(point,addps_ordered(p,high));bounds_include(result,point);
 p=addps_ordered(_mm_loadu_ps(target->minimum),linear);
 _mm_storeu_ps(point,addps_ordered(p,low));bounds_include(result,point);
 p=addps_ordered(_mm_loadu_ps(target->maximum),linear);
 _mm_storeu_ps(point,addps_ordered(p,high));bounds_include(result,point);
 p=addps_ordered(_mm_loadu_ps(target->maximum),linear);
 _mm_storeu_ps(point,addps_ordered(p,low));bounds_include(result,point);
}
/* 1C8F60: original target/motion corner order and six per-axis trajectory
 * candidates. RCPPS estimate qualification remains part of curve admission. */
void ssx3_particle_curve_calculate_bounds(const struct ssx3_particle_curve *curve,
 struct ssx3_particle_bounds *result)
{
 double single=ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_load_extended(curve->phase_step),curve->phase_origin);
 double doubled=ssx3_native_pc24_load_extended(curve->phase_step);
 doubled=ssx3_native_pc24_add_registers(doubled,doubled);
 doubled=ssx3_native_pc24_add_memory_extended(doubled,curve->phase_origin);
 enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(doubled,single);
 double limit=ssx3_native_pc24_load_extended(curve->phase_step);
 if(order!=SSX3_NUM_LESS)limit=ssx3_native_pc24_add_registers(limit,limit);
 limit=ssx3_native_pc24_add_memory_extended(limit,curve->phase_origin);
 float end=ssx3_native_pc24_store_extended(limit);
 struct ssx3_particle_bounds target,motion;
 ssx3_particle_curve_bounds_extents(curve,&target,&motion);
 *result=target;
 float cap=f32_bits(0x402ccccdu);
 order=ssx3_native_original_compare_f32(end,cap);
 float clamped=order==SSX3_NUM_LESS?end:cap;
 __m128 velocity=_mm_loadu_ps(curve->scaled_vector);
 __m128 from_max=subps_ordered(velocity,_mm_loadu_ps(motion.maximum));
 __m128 from_min=subps_ordered(velocity,_mm_loadu_ps(motion.minimum));
 /* 1C93C0 clamps the polynomial input; 1C941D reloads the original
  * end time for the linear term. These are deliberately different. */
 include_trajectory(result,&target,velocity,from_max,from_min,clamped,end);
 float candidate[6];
 for(unsigned axis=0;axis<3;axis++) {
  const float values[2]={motion.minimum[axis],motion.maximum[axis]};
  for(unsigned side=0;side<2;side++) {
   double denominator=ssx3_native_pc24_sub_extended(values[side],curve->scaled_vector[axis]);
   double value=ssx3_native_pc24_divide_reverse_memory(denominator,curve->scaled_vector[axis]);
   value=ssx3_native_pc24_sub_memory_extended(value,f32_bits(0xbf3ae148u));
   value=ssx3_native_pc24_mul_extended(value,f32_bits(0x408d97cau));
   candidate[axis*2+side]=ssx3_native_pc24_store_extended(value);
  }
 }
 for(unsigned i=0;i<6;i++) {
  order=ssx3_native_original_compare_f32(candidate[i],0.0f);
  if(order!=SSX3_NUM_GREATER)continue;
  order=ssx3_native_original_compare_f32(candidate[i],cap);
  float time=order==SSX3_NUM_LESS?candidate[i]:cap;
  include_trajectory(result,&target,velocity,from_max,from_min,time,time);
 }
}

_Static_assert(offsetof(struct ssx3_particle_emitter_parameters,radius)==6u*4u,"1C9D50 radius spread");
_Static_assert(offsetof(struct ssx3_particle_emitter_parameters,radius_end)==51u*4u,"1C9D50 terminal radius");
_Static_assert(sizeof(struct ssx3_particle_emitter_parameters)==56u*4u,"15DFB0 scalar parameter span");
int ssx3_particle_emitter_configure(struct ssx3_particle_emitter *emitter,
 const struct ssx3_particle_emitter_parameters *p,const float matrix[16],const float zero[4],struct ssx3_game_random *random)
{
 if(!emitter||!p||!matrix||!zero||!random)return EINVAL;
 struct ssx3_particle_curve_preset preset={0};
 preset.samples_per_track=p->count;preset.additional_copies=p->copies;
 preset.duration=p->duration;preset.scale=p->scale;preset.curve_lifetime=p->lifetime;
 preset.radius_center=p->radius_center;preset.radius_end=p->radius_end;preset.radius=p->radius;
 preset.phase_center=p->phase_center;preset.phase_width=p->phase_width;
 memcpy(preset.vectors.target_center,p->target_center,sizeof p->target_center);
 memcpy(preset.vectors.target_variation,p->target_variation,sizeof p->target_variation);
 memcpy(preset.vectors.motion_center,p->motion_center,sizeof p->motion_center);
 memcpy(preset.vectors.motion_variation,p->motion_variation,sizeof p->motion_variation);
 preset.vectors.motion_divisor=p->scale;
 memcpy(preset.color_start_argb,p->color_start,sizeof p->color_start);
 memcpy(preset.color_end_argb,p->color_end,sizeof p->color_end);
 memcpy(preset.color_variation_a_argb,p->color_variation_a,sizeof p->color_variation_a);
 memcpy(preset.color_variation_b_argb,p->color_variation_b,sizeof p->color_variation_b);
 emitter->texture_base=p->texture_base;emitter->raster_mode=p->raster_mode;
 emitter->texture_limit=p->texture_limit;emitter->texture_rate=p->texture_rate;emitter->texture_frame=0.0f;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->duration,0.0f);
 double tail=ssx3_native_pc24_mul_pair_extended(p->phase_width,0.5f);
 tail=ssx3_native_pc24_add_memory_extended(tail,p->phase_center);
 if(order==SSX3_NUM_LESS)emitter->remaining=p->duration;
 else emitter->remaining=ssx3_native_pc24_add_store(tail,p->duration);
 float duration=order==SSX3_NUM_LESS?ssx3_native_pc24_store_extended(tail):p->duration;
 float velocity[4]={p->velocity[0],p->velocity[1],p->velocity[2],0.0f};
 ssx3_particle_curve_initialize(&emitter->curve,p->count,p->copies,duration,p->lifetime,velocity,p->scale,zero);
 ssx3_particle_curve_configure_values(&emitter->curve,&preset,matrix,zero,-1.0f,random);
 ssx3_particle_curve_calculate_bounds(&emitter->curve,&emitter->bounds);
 emitter->enabled=0;emitter->finished=0;return 0;
}
int ssx3_particle_curve_advance_loop(struct ssx3_particle_curve *c,float step)
{
 if(!c)return EINVAL;
 c->elapsed=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(step,c->scale),c->elapsed);
 double threshold=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(c->particle_count),c->time_step);
 while(ssx3_native_pc24_compare_registers(threshold,ssx3_native_pc24_load_extended(c->elapsed))==SSX3_NUM_LESS){
  float next=ssx3_native_original_sub_f32(c->elapsed,c->time_step);
  enum ssx3_numeric_order progress=ssx3_native_original_compare_f32(next,c->elapsed);
  if(progress==SSX3_NUM_EQUAL||progress==SSX3_NUM_GREATER)return ENOTSUP;
  c->elapsed=next;
  _mm_storeu_ps(c->target_origin,_mm_add_ps(_mm_loadu_ps(c->target_origin),_mm_loadu_ps(c->target_time_slope)));
  ssx3_menu_particle_skip(&c->random_cursor,9u);
 }
 return 0;
}
int ssx3_particle_emitter_frame(struct ssx3_particle_emitter *emitter,int32_t frequency)
{
 if(!emitter)return EINVAL;if(emitter->finished)return 0;
 enum ssx3_numeric_order initial=ssx3_native_original_compare_f32(emitter->remaining,0.0f);
 if(initial==SSX3_NUM_EQUAL){emitter->finished=1;return 0;}
 float step=ssx3_native_original_div_f32(1.0f,ssx3_native_original_i32_f32(frequency));
 struct ssx3_particle_curve *c=&emitter->curve;
 if(initial==SSX3_NUM_LESS){
  int error=ssx3_particle_curve_advance_loop(c,step);if(error)return error;
 }else{
  c->elapsed=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(step,c->scale),c->elapsed);
  emitter->remaining=ssx3_native_original_sub_f32(emitter->remaining,step);
  if(ssx3_native_original_compare_f32(emitter->remaining,0.0f)==SSX3_NUM_LESS)emitter->remaining=0.0f;
 }
 emitter->texture_frame=ssx3_native_original_mul_add_f32(0x1.111112p-6f,emitter->texture_rate,emitter->texture_frame);
 if((int32_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(emitter->texture_frame))>=emitter->texture_limit)emitter->texture_frame=0.0f;
 emitter->enabled=1;
 enum ssx3_numeric_order after=ssx3_native_original_compare_f32(emitter->remaining,0.0f);
 if(initial!=SSX3_NUM_LESS&&(after==SSX3_NUM_LESS||after==SSX3_NUM_EQUAL))emitter->finished=1;
 return 0;
}

/* 1C82F0: the three vectors belong to the live Spark update. */
void ssx3_particle_curve_set_target_direct(struct ssx3_particle_curve *curve,
 const float center[4],const float variation_a[4],const float variation_b[4])
{
 __m128 a=_mm_loadu_ps(variation_a),b=_mm_loadu_ps(variation_b);
 __m128 sum=mulps_ordered(addps_ordered(a,b),_mm_set1_ps(3.0f));
 _mm_storeu_ps(curve->target_origin,subps_ordered(_mm_loadu_ps(center),sum));
 _mm_storeu_ps(curve->target_variation[0],mulps_ordered(a,_mm_set1_ps(2.0f)));
 _mm_storeu_ps(curve->target_variation[1],mulps_ordered(b,_mm_set1_ps(2.0f)));
}

/* 1C86B0: scale each motion input independently, then center the result. */
void ssx3_particle_curve_set_motion_direct(struct ssx3_particle_curve *curve,
 const float center[4],const float a[4],const float b[4],const float c[4])
{
 _mm_storeu_ps(curve->motion_variation[0],mulps_ordered(_mm_loadu_ps(a),reciprocal_refined(curve->scale)));
 _mm_storeu_ps(curve->motion_variation[1],mulps_ordered(_mm_loadu_ps(b),reciprocal_refined(curve->scale)));
 _mm_storeu_ps(curve->motion_variation[2],mulps_ordered(_mm_loadu_ps(c),reciprocal_refined(curve->scale)));
 __m128 sum=addps_ordered(_mm_loadu_ps(curve->motion_variation[0]),_mm_loadu_ps(curve->motion_variation[1]));
 sum=addps_ordered(sum,_mm_loadu_ps(curve->motion_variation[2]));
 sum=mulps_ordered(sum,_mm_set1_ps(1.5f));
 _mm_storeu_ps(curve->motion_origin,subps_ordered(mulps_ordered(_mm_loadu_ps(center),reciprocal_refined(curve->scale)),sum));
}
