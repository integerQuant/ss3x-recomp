#include "grid/avalanche/owner.h"
#include "frontend/scenes/particles.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>

/* 139960's ordinary monotone/rewind path. Event and threshold delivery and
 * the distinct serialized-seek interpolation remain separate owners. */
static int admit(const struct ssx3_avalanche_active_instance *a,float elapsed)
{
 if(!a->definition||a->retire_started||!a->sound_counted||!a->danger_counted||
    a->definition->event_count||!a->nodes||
    (a->node_count&&!a->node_order))return ENOTSUP;
 for(const struct ssx3_avalanche_node *n=a->nodes;n;n=n->next_active){
  const struct ssx3_avalanche_node_definition *d=n->definition;
  if(!d)continue;

  float speed;memcpy(&speed,&d->source_flags,4);
  if(n->seek_restore){float maxclock=ssx3_native_original_div_f32(d->duration,30.0f);
   float ulp=nextafterf(maxclock,INFINITY)-maxclock;
   float step=ssx3_native_original_mul_f32(ssx3_avalanche_process_tuning()->playback_step,speed);
   if(!isfinite(step)||!isfinite(maxclock)||!isfinite(ulp)||maxclock<=0.0f||step<ulp||step<=0.0f)return ENOTSUP;}
  float time=ssx3_native_original_mul_f32(elapsed,speed);
  float frame=ssx3_native_original_mul_f32(time,30.0f);
  if(!isfinite(frame)||frame<0.0f||frame>214748352.0f)return ENOTSUP;
 }
 return 0;
}
static float product(float a,float b){return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(a,b));}
static void normalized_axis(float out[4],const unsigned char *s)
{
 float v[3];for(unsigned i=0;i<3;i++)v[i]=ssx3_native_original_div_f32((float)(int8_t)s[6+i],127.0f);
 double x=ssx3_native_pc24_mul_pair_extended(v[0],v[0]);
 double y=ssx3_native_pc24_mul_pair_extended(v[1],v[1]);
 double z=ssx3_native_pc24_mul_pair_extended(v[2],v[2]);
 float sum=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_add_registers(x,y),z));
 float length=ssx3_native_original_sqrt_f32(sum);
 if(length!=0.0f){float inverse=ssx3_native_original_div_f32(1.0f,length);for(unsigned i=0;i<3;i++)out[i]=product(inverse,v[i]);}
 else memcpy(out,v,3*sizeof(float));
 out[3]=0.0f;
}
/* 138FA0: while reconstructing one whole sample, replay the actual derived
 * particle updates at the Source 30152C*definition-speed spacing. */
static int seek_particles(struct ssx3_avalanche_active_instance *a,struct ssx3_avalanche_node *n,float *clock)
{
 const struct ssx3_avalanche_node_definition *d=n->definition;
 struct ssx3_avalanche_tuning *t=ssx3_avalanche_process_tuning();float speed;memcpy(&speed,&d->source_flags,4);
 float duration=ssx3_native_original_div_f32(d->duration,30.0f);
 while((int32_t)ssx3_native_original_mul_f32(*clock,30.0f)==n->sample_index){
  float frame=ssx3_native_original_mul_f32(*clock,30.0f);int32_t sample=(int32_t)frame;
  float fraction=ssx3_native_original_sub_f32(frame,ssx3_native_original_i32_f32(sample));
  int32_t last=(int32_t)d->duration-1;if(sample>=last){sample=last-1;fraction=1.0f;}
  float inverse=ssx3_native_original_sub_f32(1.0f,fraction);
  float next=ssx3_native_original_mul_add_f32(t->playback_step,speed,*clock);
  *clock=ssx3_native_original_compare_f32(next,duration)==SSX3_NUM_LESS?next:duration;
  if(ssx3_native_original_compare_f32(frame,d->duration)!=SSX3_NUM_LESS)break;
  const unsigned char *s=d->samples+(size_t)sample*10u;float delta[4],pos[4],color[4];
  for(unsigned i=0;i<3;i++){double x=ssx3_native_pc24_mul_pair_extended((float)(int8_t)s[i],fraction);
   delta[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(x,x));
   double c=ssx3_native_pc24_mul_pair_extended((float)s[3+i],inverse);
   double z=ssx3_native_pc24_mul_pair_extended((float)s[13+i],fraction);
   color[i]=ssx3_native_original_mul_f32(ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_add_registers(c,z),128.0f)),t->particle_color_scale);}
  delta[3]=0.0f;_mm_storeu_ps(pos,_mm_add_ps(_mm_loadu_ps(n->position),_mm_loadu_ps(delta)));
  color[3]=ssx3_native_original_mul_f32(n->sound_gain,t->particle_color_scale);
  n->effect.base->curve.color_variation_a[3]=n->sound_gain;
  int e=ssx3_game_derived_particle_update(&n->effect,pos,a->render->particle_zero_37e0a0,color,1,0x1.111112p-6f);if(e)return e;
 }
 return 0;
}
/* 138E50's real per-node transform; restore supplies serialized time
 * directly, while 139960 supplies elapsed multiplied by node speed. */
int ssx3_avalanche_node_pose_at(struct ssx3_avalanche_active_instance *a,
 struct ssx3_avalanche_node *n,float time,int skip_expired,int publish,int *expired)
{
 if(!a||!n||!n->definition||!expired)return EINVAL;
 *expired=0;int e=0;struct ssx3_avalanche_tuning *t=ssx3_avalanche_process_tuning();
  const struct ssx3_avalanche_node_definition *d=n->definition;const unsigned char *s=d->samples;
  e=ssx3_avalanche_node_fade(n,time);if(e)return e;
  float sample_time=ssx3_native_original_mul_f32(time,30.0f);
  int32_t sample=(int32_t)sample_time;float fraction=ssx3_native_original_sub_f32(sample_time,ssx3_native_original_i32_f32(sample));
  int32_t last=(int32_t)d->duration-1;
  if(sample>=last){sample=last-1;fraction=1.0f;}
  float inverse=ssx3_native_original_sub_f32(1.0f,fraction);
  if(sample<n->sample_index){n->sample_index=0;memcpy(n->position,d->position,sizeof n->position);memcpy(n->matrix,a->render->identity_matrix,sizeof n->matrix);}
  float catchup_clock=0.0f;int advanced=n->sample_index<sample;
  while(n->sample_index<sample){
   if(n->seek_restore){e=seek_particles(a,n,&catchup_clock);if(e)return e;}
   const unsigned char *full=d->samples+(size_t)n->sample_index*10u;
   float delta[4]={2.0f*(float)(int8_t)full[0],2.0f*(float)(int8_t)full[1],2.0f*(float)(int8_t)full[2],0.0f};
   _mm_storeu_ps(n->position,_mm_add_ps(_mm_loadu_ps(n->position),_mm_loadu_ps(delta)));
   float axis[4];normalized_axis(axis,full);
   double angle=ssx3_native_pc24_mul_pair_extended((float)full[9],0x1.0c1524p+1f);
   float angle32=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(angle,255.0f));
   if(!ssx3_native_matrix_rotate_axis(n->matrix,axis,angle32,a->render->homogeneous_origin))return ENOTSUP;
   ++n->sample_index;
  }
  if(n->seek_restore&&advanced)n->seek_restore=0;
  s=d->samples+(size_t)sample*10u;
  float delta[4];for(unsigned i=0;i<3;i++){
   double v=ssx3_native_pc24_mul_pair_extended((float)(int8_t)s[i],fraction);
   delta[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(v,v));}
  float out_position[4],out_color[4];delta[3]=0.0f;_mm_storeu_ps(out_position,_mm_add_ps(_mm_loadu_ps(n->position),_mm_loadu_ps(delta)));
  for(unsigned i=0;i<3;i++){
   double x=ssx3_native_pc24_mul_pair_extended((float)s[3+i],inverse);
   double y=ssx3_native_pc24_mul_pair_extended((float)s[13+i],fraction);
   float color=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_add_registers(x,y),128.0f));
   out_color[i]=ssx3_native_original_mul_f32(color,t->particle_color_scale);
  }
  out_color[3]=ssx3_native_original_mul_f32(n->sound_gain,t->particle_color_scale);
  float axis[4],matrix[16];normalized_axis(axis,s);memcpy(matrix,n->matrix,sizeof matrix);
  /* 13976D pushes one word, so 139790's stack+30 is the earlier
   * stack+2C interpolation fraction. */
  double angle=ssx3_native_pc24_mul_pair_extended((float)s[9],fraction);
  angle=ssx3_native_pc24_mul_extended(angle,0x1.0c1524p+1f);
  float angle32=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(angle,255.0f));
  if(!ssx3_native_matrix_rotate_axis(matrix,axis,angle32,a->render->homogeneous_origin))return ENOTSUP;
  enum ssx3_numeric_order end=ssx3_native_pc24_compare_registers(ssx3_native_pc24_mul_pair_extended(time,30.0f),ssx3_native_pc24_load_extended(d->duration));
  if(skip_expired&&end!=SSX3_NUM_LESS){*expired=1;return 0;}
  if(publish){memcpy(n->sound_position,out_position,sizeof out_position);memcpy(n->sound_color,out_color,sizeof out_color);memcpy(n->sound_matrix,matrix,sizeof matrix);}
  if(publish&&d->particle_present&&d->kind!=2){
   n->effect.base->curve.color_variation_a[3]=n->sound_gain;
   e=ssx3_game_derived_particle_update(&n->effect,out_position,a->render->particle_zero_37e0a0,out_color,1,0x1.111112p-6f);if(e)return e;
  }
 return 0;
}
int ssx3_avalanche_instance_frame(struct ssx3_avalanche_owner *o,size_t slot)
{
 if(!o||!o->constructed||slot>=16)return EINVAL;
 if(o->clear_active||o->install||(o->restore_active&&!o->restore_internal))return EBUSY;
 struct ssx3_avalanche_active_instance *a=o->active_instances[slot];if(!a)return EINVAL;
 if(a->retire_started)return ssx3_avalanche_retire_instance(o,slot);
 struct ssx3_avalanche_tuning *t=ssx3_avalanche_process_tuning();
 int e=0;
 if(!a->frame_active){float elapsed=ssx3_native_original_add_f32(a->elapsed,t->playback_step);
  e=admit(a,elapsed);if(e)return e;a->elapsed=elapsed;a->frame_cursor=0;a->frame_active=1;}
 while(a->frame_cursor<a->node_count){
  struct ssx3_avalanche_node *n=a->node_order[a->frame_cursor];
  if(!n){++a->frame_cursor;continue;}
  if(a->frame_retire_node)goto retire_node;
  const struct ssx3_avalanche_node_definition *d=n->definition;
  float speed;memcpy(&speed,&d->source_flags,4);float time=ssx3_native_original_mul_f32(a->elapsed,speed);
  int expired=0;e=ssx3_avalanche_node_pose_at(a,n,time,1,1,&expired);if(e)return e;
  if(expired){if(d->kind==2){++a->frame_cursor;continue;}a->frame_retire_node=1;goto retire_node;}
  ++a->frame_cursor;continue;
retire_node:
  {int retired=0;e=ssx3_avalanche_node_retire_continue(n,0,a->render,&retired);
   if(n->retire_error&&!a->retire_error)a->retire_error=n->retire_error;
   if(!retired)return e?e:EBUSY;
   a->node_order[a->frame_cursor]=NULL;a->frame_retire_node=0;++a->frame_cursor;
   if(e){if(!a->retire_error)a->retire_error=e;return e;}}
 }
 /* 139AC6: compare the Source instance clock at 30 Hz against each
  * authored threshold, in order. FD390 is a global getter and 10FBE0 is
  * exactly `ret 4`, so its existing-node branch has no further effect. */
 while(a->threshold_cursor<a->definition->threshold_count){
  const struct ssx3_avalanche_threshold *threshold=&a->definition->thresholds[a->threshold_cursor];
  enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(
   ssx3_native_pc24_mul_pair_extended(a->elapsed,30.0f),
   ssx3_native_pc24_load_extended((float)threshold->low));
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)break;
  /* The non-null node branch calls FD390 then the effect-free 10FBE0. */
  ++a->threshold_cursor;
 }
 a->frame_active=0;for(size_t i=0;i<a->node_count;i++)if(a->node_order[i])return 0;
 return ssx3_avalanche_retire_instance(o,slot);
}
