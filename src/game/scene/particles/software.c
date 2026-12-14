#include "frontend/scenes/particles.h"
#include "frontend/scenes/particle_sample.h"
#include "frontend/scenes/particle_tracks.h"
#include "rendering/geometry/rotated_quad.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/effects/effect_geometry.h"
#include <xmmintrin.h>
#include <stdint.h>
#include <string.h>
void ssx3_renderer_produce_animated_tracks_gpu(struct ssx3_renderer *,struct ssx3_command_banks *,struct ssx3_menu_particle_effect *);
static __m128 add(__m128 a,__m128 b)
{__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 sub(__m128 a,__m128 b)
{__asm__ volatile("subps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 mul(__m128 a,__m128 b)
{__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static float sample(const float values[32768],uint32_t *cursor)
{
 float result=ssx3_native_pc24_store_extended(ssx3_menu_particle_sample(values,cursor));
 return ssx3_native_original_load_store_f32(result);
}
static float clamp_unit(float value)
{
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(value,0.0f);
 if(order==SSX3_NUM_LESS)return 0.0f;
 order=ssx3_native_original_compare_f32(value,1.0f);
 return order==SSX3_NUM_GREATER?1.0f:value;
}
static float trajectory(float time)
{
 float cap;uint32_t bits=0x402ccccdu;memcpy(&cap,&bits,sizeof cap);
 if(ssx3_native_original_compare_f32(time,cap)!=SSX3_NUM_LESS)time=cap;
 float a,b;bits=0x3de76c8bu;memcpy(&a,&bits,sizeof a);
 bits=0x3f3ae148u;memcpy(&b,&bits,sizeof b);
 double value=ssx3_native_pc24_mul_pair_extended(time,a);
 value=ssx3_native_pc24_sub_memory_extended(value,b);
 value=ssx3_native_pc24_mul_extended(value,time);
 return ssx3_native_pc24_store_extended(value);
}
static float depth_of(const struct ssx3_renderer *r,const float p[4])
{
 const float *m=r->combined_transform;
 __m128 plane=_mm_set_ps(m[14],m[10],m[6],m[2]);
 __m128 v=mul(plane,_mm_loadu_ps(p));
 __m128 shuffled=_mm_shuffle_ps(v,v,0xb1);
 v=add(v,shuffled);shuffled=_mm_shuffle_ps(v,v,0x4e);v=add(v,shuffled);
 float result;_mm_store_ss(&result,v);return result;
}
static void emit_particle(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_particle_curve *curve,const float target[4],const float motion[4],
 const float raw_color[4],float initial_size,float initial_time,float near_depth)
{
 __m128 destination=_mm_loadu_ps(curve->scaled_vector);
 __m128 difference=sub(destination,_mm_loadu_ps(motion));
 uint32_t total_bits=(uint32_t)curve->additional_copies+1u;int32_t total;
 memcpy(&total,&total_bits,sizeof total);
 float color[4];
 color[3]=clamp_unit(ssx3_native_original_div_f32(raw_color[2],128.0f));
 color[2]=clamp_unit(ssx3_native_original_div_f32(raw_color[1],128.0f));
 color[1]=clamp_unit(ssx3_native_original_div_f32(raw_color[0],128.0f));
 float time=initial_time,alpha=1.0f;
 for(int32_t i=0;i<total;i++) {
  float factor=trajectory(time),center[4];
  __m128 p=mul(destination,_mm_set1_ps(time));
  p=add(p,_mm_loadu_ps(target));
  p=add(p,mul(difference,_mm_set1_ps(factor)));
  _mm_storeu_ps(center,p);center[3]=1.0f;
  float depth=depth_of(r,center);
  if(ssx3_native_original_compare_f32(depth,near_depth)==SSX3_NUM_GREATER) {
   float size=initial_size;
   double coverage=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(size),depth);
   coverage=ssx3_native_pc24_mul_extended(coverage,r->globals->effect_size_scale);
   if(ssx3_native_pc24_compare_registers(coverage,ssx3_native_pc24_load_extended(128.0f))==SSX3_NUM_GREATER)
    size=ssx3_native_original_div_mul_f32(128.0f,r->globals->effect_size_scale,depth);
   color[0]=clamp_unit(ssx3_native_original_div_mul_f32(raw_color[3],128.0f,alpha));
   float extent[2]={size,size},uv0[2]={1.0f,1.0f},uv1[2]={0.0f,0.0f};
   struct ssx3_rotated_quad_input input={center,extent,uv0,uv1,color,0.0f,1};
   ssx3_native_produce_quad(r,banks,&input);
   if(ssx3_renderer_has_error(r))return;
  }
  alpha=ssx3_native_original_sub_f32(alpha,curve->copy_fraction);
  time=ssx3_native_original_sub_f32(time,curve->scaled_lifetime);
  if(ssx3_native_original_compare_f32(time,0.0f)==SSX3_NUM_LESS)break;
 }
}
/* 1C33A0 software branch. A synchronous native producer owns the current
 * effect and track arrays through all quad submissions and copy boundaries. */
void ssx3_renderer_produce_animated_tracks(struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,struct ssx3_menu_particle_effect *effect)
{
 if(!r||!banks||!effect||!r->globals){if(r)ssx3_renderer_native_fail(r);return;}
 if(r->globals->animated_tracks_disabled)return;
 if(!r->globals->force_software_effects&&!effect->owner_active) {
  ssx3_renderer_produce_animated_tracks_gpu(r,banks,effect);return;
 }
 if(!r->camera){ssx3_renderer_native_fail(r);return;}
 int32_t n=effect->track_count;
 if(n<=0||!effect->first_track||!effect->second_track||
    (size_t)n>effect->track_capacity||!r->effect_geometry||
    !r->effect_geometry->positions.bytes||r->effect_geometry->positions.size<32768u*sizeof(float)) {
  ssx3_renderer_native_fail(r);return;
 }
 const float *values=(const float *)r->effect_geometry->positions.bytes;
 const struct ssx3_particle_curve *curve=&effect->curve;
 int32_t each=curve->particle_count/n;
 float each_float=ssx3_native_original_i32_f32(each);
 float delta=ssx3_native_original_div_f32(1.0f,each_float);
 uint32_t cursor=curve->random_cursor;
 float base_time=0.0f,near_depth=r->camera->near_depth;
 for(int32_t start=0;start<n;) {
  int32_t chunk=n-start;if(chunk>64)chunk=64;
  float time=base_time;
  for(int32_t j=0;j<chunk;j++) {
   int32_t segment=start+j;
   uint32_t offset_bits=(uint32_t)effect->track_cursor+(uint32_t)segment+1u;
   int32_t offset;memcpy(&offset,&offset_bits,sizeof offset);
   int32_t i=offset%n;
   offset_bits+=(segment+1==n?0u:1u);
   memcpy(&offset,&offset_bits,sizeof offset);
   int32_t next=offset%n;
   if(i<0||next<0){ssx3_renderer_native_fail(r);return;}
   const float *a=effect->first_track[i],*b=effect->first_track[next];
   const float *c=effect->second_track[i],*d=effect->second_track[next];
   if(ssx3_native_float_equal(c[3],0.0f)) {
    double advance=ssx3_native_pc24_mul_pair_extended(each_float,curve->time_step);
    time=ssx3_native_pc24_add_store(advance,time);
    ssx3_menu_particle_skip(&cursor,(uint32_t)each*9u);
    continue;
   }
   float fraction=0.0f;
   for(int32_t k=0;k<each;k++) {
    float gate=ssx3_menu_particle_gate(values,&cursor,curve->phase_step,curve->phase_origin);
    enum ssx3_numeric_order compare=ssx3_native_original_compare_f32(time,gate);
    if(compare==SSX3_NUM_LESS) {
     float target[4],motion[4];
     float stored_time=ssx3_menu_particle_interpolate_tracks(target,motion,a,b,c,d,fraction,time);
     float target_b=sample(values,&cursor),target_a=sample(values,&cursor);
     __m128 t=_mm_loadu_ps(target);
     t=add(t,_mm_loadu_ps(curve->target_origin));
     t=add(t,mul(_mm_loadu_ps(curve->target_variation[0]),_mm_set1_ps(target_a)));
     t=add(t,mul(_mm_loadu_ps(curve->target_variation[1]),_mm_set1_ps(target_b)));
     t=add(t,mul(_mm_loadu_ps(curve->target_time_slope),_mm_set1_ps(stored_time)));
     _mm_storeu_ps(target,t);
     float motion_c=sample(values,&cursor),motion_b=sample(values,&cursor);
     float motion_a=sample(values,&cursor);
     __m128 v=_mm_loadu_ps(motion);v=add(v,_mm_loadu_ps(curve->motion_origin));
     v=add(v,mul(_mm_loadu_ps(curve->motion_variation[0]),_mm_set1_ps(motion_a)));
     v=add(v,mul(_mm_loadu_ps(curve->motion_variation[1]),_mm_set1_ps(motion_b)));
     v=add(v,mul(_mm_loadu_ps(curve->motion_variation[2]),_mm_set1_ps(motion_c)));
     _mm_storeu_ps(motion,v);
     float color_b=sample(values,&cursor),color_a=sample(values,&cursor);
     __m128 color=_mm_loadu_ps(curve->color_origin);
     color=add(color,mul(_mm_loadu_ps(curve->color_variation_a),_mm_set1_ps(color_a)));
     color=add(color,mul(_mm_loadu_ps(curve->color_variation_b),_mm_set1_ps(color_b)));
     color=add(color,mul(_mm_loadu_ps(curve->color_slope),_mm_set1_ps(stored_time)));
     float raw_color[4];_mm_storeu_ps(raw_color,color);
     float size=ssx3_menu_particle_gate(values,&cursor,curve->radius,curve->radius_origin);
     size=ssx3_native_original_mul_div_add_f32(time,curve->radius_delta,gate,size);
     emit_particle(r,banks,curve,target,motion,raw_color,size,time,near_depth);
     if(ssx3_renderer_has_error(r))return;
    } else ssx3_menu_particle_skip(&cursor,8);
    fraction=ssx3_native_original_add_f32(fraction,delta);
    time=ssx3_native_original_add_f32(time,curve->time_step);
   }
  }
  uint32_t product=(uint32_t)each*(uint32_t)chunk;int32_t signed_product;
  memcpy(&signed_product,&product,sizeof signed_product);
  float amount=ssx3_native_original_i32_f32(signed_product);
  base_time=ssx3_native_original_mul_add_f32(amount,curve->time_step,base_time);
  start+=chunk;
 }
}
