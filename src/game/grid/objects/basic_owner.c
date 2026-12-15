#include "grid/objects/basic_owner.h"
#include "grid/objects/basic_variant.h"
#include "player/physics/step_time.h"
#include "grid/actors/actor_process.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "services/process/game_process_context.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <string.h>
static float divide(float a,float b)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(a),b));}
/* 1E32B0 after the actual shared 1EC4F0 allocation. */
int ssx3_grid_basic_open_derived(struct ssx3_grid_basic_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_basic_parameters *p,size_t allocation_size,unsigned source_class)
{
 if(!out||*out||!s||!s->process||!object||!p||allocation_size<sizeof(struct ssx3_grid_basic_actor))return EINVAL;
 int32_t frequency;int e=ssx3_native_game_process_frequency(s->process,&frequency);if(e)return e;
 struct ssx3_grid_class4_actor *base=NULL;
 e=ssx3_grid_animated_base_open(&base,s,object,allocation_size,SSX3_GRID_ACTOR_BASIC,source_class,p->force_object_flag!=0);if(e)return e;
 struct ssx3_grid_basic_actor *a=(void *)base;*out=a;base->actor.basic=a;
 float initial=base->position_28,upper=object->model->model.source_2c;
 a->motion.mode=(int16_t)p->mode;a->motion.lower=initial;a->motion.upper=upper;
 if(ssx3_native_original_compare_f32(p->lower,0.0f)!=SSX3_NUM_LESS)a->motion.lower=divide(p->lower,30.0f);
 if(ssx3_native_original_compare_f32(p->upper,0.0f)!=SSX3_NUM_LESS)a->motion.upper=divide(p->upper,30.0f);
 float start=a->motion.lower;
 if(ssx3_native_original_compare_f32(p->start,0.0f)!=SSX3_NUM_LESS)start=divide(p->start,30.0f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(start,a->motion.lower);
 if(order==SSX3_NUM_LESS)start=a->motion.lower;
 if(ssx3_native_original_compare_f32(start,a->motion.upper)==SSX3_NUM_GREATER)start=a->motion.upper;
 if(p->random_start)start=ssx3_native_pc24_store_extended(ssx3_game_random_range(&s->process->gameplay_random,a->motion.lower,a->motion.upper));
 base->position_28=base->position_2c=start;
 double speed=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(p->speed),30.0f);
 if(ssx3_native_original_compare_f32(p->speed_range,0.0f)!=SSX3_NUM_EQUAL){
  float mean=ssx3_native_pc24_store_extended(speed),range=divide(p->speed_range,30.0f);
  double value=ssx3_game_random_range(&s->process->gameplay_random,-1.0f,1.0f);
  float chosen=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_extended(value,range),mean));
  speed=ssx3_native_pc24_load_extended(chosen);
 }
 a->motion.step=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(speed,ssx3_native_original_i32_f32(frequency)));
 if(p->direction==1)a->motion.step=ssx3_native_original_negate_f32(a->motion.step);
 a->motion.enabled=1;a->motion.finished=0;a->motion.delay=0;base->actor.source_flags|=1u;
 return 0;
}
int ssx3_grid_basic_open(struct ssx3_grid_basic_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_basic_parameters *p)
{return ssx3_grid_basic_open_derived(out,s,object,p,sizeof(struct ssx3_grid_basic_actor),1);}
int ssx3_wscript_execute_object_lane5(struct ssx3_wscript_process *,struct ssx3_grid_object *);
int ssx3_wscript_object_controller_finish(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
/* 1E34C0, called by the shared 1DC9B0 actor frame. */
int ssx3_grid_basic_update(struct ssx3_grid_basic_actor *a,int *alive)
{
 if(!a||!alive||!a->base.object||!a->base.script)return EINVAL;
 a->physics_segments_active=0;a->physics_receipt_count=0;
 struct ssx3_grid_class4_actor *b=&a->base;uint32_t bits=0x501502f9u;
 memcpy(&b->previous_30,&bits,4);memcpy(&b->previous_34,&bits,4);
 *alive=1;if(a->motion.finished)return 0;
 if(a->motion.enabled&&a->motion.delay>=0){
  if(a->motion.delay>0)--a->motion.delay;
  else {
   b->previous_30=b->position_28;
   ssx3_grid_basic_motion_step(&a->motion,&b->position_28,&b->previous_34);
   int e=ssx3_wscript_execute_object_lane5(b->script,b->object);if(e)return e;
   if(!b->actor.bound||!b->object||b->object->actor!=&b->actor){*alive=0;return 0;}
  }
 }
 b->actor.source_flags|=1u;b->position_2c=b->position_28;
 if(a->motion.finished){int handled=0;int e=ssx3_wscript_object_controller_finish(b->script,b->object,&handled);if(e)return e;*alive=0;}
 return 0;
}
/* 15AEB0 native 3: resolve the actual current or explicitly selected object. */
int ssx3_grid_script_create_basic(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_basic_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;
 struct ssx3_grid_object *object=current;
 if(p->target!=-1){uint32_t selector;memcpy(&selector,&p->target,4);unsigned category=(unsigned char)selector;size_t index=selector>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:
   category<s->world->category_count?s->world->categories[category]:NULL;
  object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;}
 if(!object)return 0;
 if(object->actor){struct ssx3_grid_actor *old=object->actor;
  if(old->source_class==6||old->source_class==9||old->source_class==22||old->source_class==1)return 0;
  int e=ssx3_grid_actor_retire(old);if(e)return e;}
 struct ssx3_grid_basic_actor *actor=NULL;return ssx3_grid_basic_open(&actor,s,object,p);
}

static int basic_at_endpoint(const struct ssx3_grid_basic_actor *a)
{
 const struct ssx3_grid_basic_motion *m=&a->motion;if(m->mode==1||m->mode==2)return 0;
 enum ssx3_numeric_order sign=ssx3_native_original_compare_f32(m->step,0.0f);
 float edge=sign==SSX3_NUM_LESS||sign==SSX3_NUM_UNORDERED?m->lower:m->upper;
 return ssx3_native_original_compare_f32(a->base.position_28,edge)==SSX3_NUM_EQUAL;
}
static void basic_physics_start(struct ssx3_grid_basic_actor *a)
{
 if(!a->physics_started){
  if(!a->physics_segments_active){uint32_t previous;memcpy(&previous,&a->base.previous_30,sizeof previous);a->physics_receipt_count=0;
   if(previous!=UINT32_C(0x501502f9)){a->physics_receipt[0][0]=a->base.previous_30;a->physics_receipt[0][1]=a->base.previous_34;a->physics_receipt_count=1;}
   a->physics_segments_active=1;}a->physics_endpoint_armed=basic_at_endpoint(a);a->physics_started=1;
 }
}
int ssx3_grid_basic_receipt_native(const struct ssx3_grid_basic_actor *a,float *first,float *last,int *present)
{
 if(!a||!first||!last||!present)return EINVAL;*present=0;
 if(a->physics_receipt_count>17)return ERANGE;
 if(!a->physics_segments_active)return 0;
 float lower[17],upper[17],zero=0;unsigned count=0;int have_zero=0,last_zero=0,last_direction=1;
 for(unsigned i=0;i<a->physics_receipt_count;i++){
  float x=a->physics_receipt[i][0],y=a->physics_receipt[i][1];uint32_t bits;memcpy(&bits,&x,4);
  if(bits==UINT32_C(0x501502f9))continue;
  if(!isfinite(x)||!isfinite(y))return ENOTSUP;
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(x,y);
  if(order==SSX3_NUM_EQUAL){zero=x;have_zero=last_zero=1;continue;}
  last_zero=0;last_direction=order==SSX3_NUM_LESS?1:-1;
  lower[count]=last_direction>0?x:y;upper[count]=last_direction>0?y:x;++count;
 }
 if(!count){if(have_zero){*first=zero;*last=zero;*present=1;}return 0;}
 if(last_zero)return ENOTSUP;
 for(unsigned i=1;i<count;i++){float lo=lower[i],hi=upper[i];unsigned j=i;
  while(j&&lower[j-1]>lo){lower[j]=lower[j-1];upper[j]=upper[j-1];--j;}lower[j]=lo;upper[j]=hi;}
 float lo=lower[0],hi=upper[0];
 for(unsigned i=1;i<count;i++){if(lower[i]>hi)return ENOTSUP;if(upper[i]>hi)hi=upper[i];}
 float start=last_direction>0?lo:hi,end=last_direction>0?hi:lo;uint32_t bits;memcpy(&bits,&start,4);
 if(bits==UINT32_C(0x501502f9)){start=end;end=last_direction>0?lo:hi;}
 *first=start;*last=end;*present=1;
 return 0;
}
void ssx3_grid_basic_physics_rebase_endpoint(struct ssx3_grid_basic_actor *a)
{if(a&&a->physics_started)a->physics_endpoint_armed=basic_at_endpoint(a);}
int ssx3_grid_basic_handback(struct ssx3_grid_basic_actor *a,int commit)
{
 if(!a)return EINVAL;
 if(a->physics_script_due||a->physics_crossing_due||a->physics_segment_count||a->physics_receipt_borrowed)return EBUSY;
 if(!a->physics_segments_active)return a->physics_receipt_count||a->physics_started?ESTALE:0;
 if(a->physics_receipt_count>17)return ERANGE;
 for(unsigned i=0;i<a->physics_receipt_count;i++)
  if(!isfinite(a->physics_receipt[i][0])||!isfinite(a->physics_receipt[i][1]))return ENOTSUP;
 float first=0,last=0;int present=0;
 int e=ssx3_grid_basic_receipt_native(a,&first,&last,&present);
 if(e&&e!=ENOTSUP)return e;
 if(!commit)return 0;
 a->physics_started=a->physics_endpoint_armed=a->physics_step_seen=0;
 if(e==ENOTSUP)return 0;
 if(present){a->base.previous_30=first;a->base.previous_34=last;}
 else {uint32_t sentinel=UINT32_C(0x501502f9);memcpy(&a->base.previous_30,&sentinel,4);memcpy(&a->base.previous_34,&sentinel,4);}
 a->physics_receipt_count=a->physics_segments_active=0;
 return 0;
}
struct basic_merge {unsigned earlier,later;float start,end;};
static int basic_segment_room(const struct ssx3_grid_basic_actor *a,struct basic_merge *merge)
{
 int e=ssx3_grid_basic_effects_admit(a);if(e)return e;
 if(a->physics_crossing_due||a->physics_segment_count<16)return 0;
 for(unsigned i=0;i<16;i++){
  float x=a->physics_segments[i][0],y=a->physics_segments[i][1];
  uint32_t bits;memcpy(&bits,&x,sizeof bits);
  if(bits==UINT32_C(0x501502f9)||!isfinite(x)||!isfinite(y))continue;
  for(unsigned j=i+1;j<16;j++){
   float u=a->physics_segments[j][0],v=a->physics_segments[j][1];
   memcpy(&bits,&u,sizeof bits);
   if(bits==UINT32_C(0x501502f9)||!isfinite(u)||!isfinite(v))continue;
   if(x<y&&u<v&&u<=y&&x<=v)*merge=(struct basic_merge){i,j,x<u?x:u,y>v?y:v};
   else if(x>y&&u>v&&u>=y&&x>=v)*merge=(struct basic_merge){i,j,x>u?x:u,y<v?y:v};
   else if(x==y&&u==v&&x==u)*merge=(struct basic_merge){i,j,u,v};
   else continue;
   return 0;
  }
 }
 return EAGAIN;
}
int ssx3_grid_basic_physics_admit(const struct ssx3_grid_basic_actor *a)
{
 struct basic_merge merge;
 return basic_segment_room(a,&merge);
}
int ssx3_grid_basic_physics_step(struct ssx3_grid_basic_actor *a,const struct ssx3_player_step_time *time)
{
 if(!a||!a->base.actor.bound||a->base.actor.kind!=SSX3_GRID_ACTOR_BASIC||!a->base.object)return EINVAL;
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 struct ssx3_grid_actor_process *p=a->base.actor.process;
 if(time->rate==90&&(!p||p->physics_rate!=90||!p->physics_running))return EBUSY;
 if(a->base.update_failure)return a->base.update_failure;
 struct basic_merge merge={0};
 e=basic_segment_room(a,&merge);if(e)return e;
 if(a->physics_crossing_due)return 0;
 unsigned cls=a->base.actor.source_class;if(cls<1||cls>3)return ENOTSUP;
 struct ssx3_grid_class4_actor *b=&a->base;struct ssx3_grid_basic_motion *m=&a->motion;
 basic_physics_start(a);a->physics_step_seen=1;
 if(cls==3){struct ssx3_grid_basic_class3 *v=(void *)a;
  if(v->finished)return 0;
  if(v->active){if(m->delay!=0)return 0;b->previous_30=b->previous_34=b->position_28;
   float delta=ssx3_native_original_mul_f32(v->rate,time->legacy_frames);
   v->progress=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(delta),v->progress);
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(v->progress,v->upper);
   if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){v->progress=v->upper;if(v->stop_at_end)v->finished=1;v->active=0;a->physics_crossing_due=1;}
   a->physics_script_due=1;b->actor.source_flags|=1u;return 0;
  }
 }
 if(m->finished||m->delay!=0)return 0;
 if(cls==2&&ssx3_native_original_compare_f32(((struct ssx3_grid_basic_class2 *)a)->remaining,0.0f)!=SSX3_NUM_GREATER)return 0;
 int enabled=m->enabled;
 if(enabled){a->physics_script_due=1;
  if(!basic_at_endpoint(a)){float original=m->step;float scaled=ssx3_native_original_mul_f32(original,time->legacy_frames);
   float start=b->position_28;m->step=scaled;b->previous_30=start;ssx3_grid_basic_motion_step(m,&b->position_28,&b->previous_34);
   if(a->physics_segment_count==16){
    a->physics_segments[merge.later][0]=merge.start;
    a->physics_segments[merge.later][1]=merge.end;
    --a->physics_segment_count;
    memmove(a->physics_segments+merge.earlier,a->physics_segments+merge.earlier+1,
            (a->physics_segment_count-merge.earlier)*sizeof a->physics_segments[0]);
   }
   a->physics_segments[a->physics_segment_count][0]=start;a->physics_segments[a->physics_segment_count][1]=b->previous_34;++a->physics_segment_count;
   if(memcmp(&m->step,&scaled,sizeof scaled))original=ssx3_native_original_negate_f32(original);m->step=original;}}
 b->actor.source_flags|=1u;b->position_2c=b->position_28;return 0;
}
int ssx3_grid_basic_crossed(const struct ssx3_grid_basic_actor *a,float threshold)
{
 if(!a||!a->physics_segments_active||a->physics_receipt_count>17)return 0;
 for(unsigned i=0;i<a->physics_receipt_count;i++){
  float x=a->physics_receipt[i][0],y=a->physics_receipt[i][1];uint32_t bits;memcpy(&bits,&x,4);if(bits==UINT32_C(0x501502f9))continue;
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(x,y);float lo=order==SSX3_NUM_LESS?x:y,hi=order==SSX3_NUM_LESS?y:x;
  enum ssx3_numeric_order lower=ssx3_native_original_compare_f32(threshold,lo);
  if(lower!=SSX3_NUM_LESS&&lower!=SSX3_NUM_UNORDERED&&ssx3_native_original_compare_f32(threshold,hi)==SSX3_NUM_LESS)return 1;
 }
 return 0;
}
int ssx3_grid_basic_effects_admit(const struct ssx3_grid_basic_actor *a)
{
 if(!a)return EINVAL;
 if(a->physics_receipt_borrowed)return EBUSY;
 if(a->physics_segment_count>16||a->physics_receipt_count>17)return ERANGE;
 if(a->physics_crossing_due){
  if(a->base.actor.source_class!=3||!a->physics_script_due||((const struct ssx3_grid_basic_class3 *)a)->active)return ESTALE;
 }else if(!a->physics_step_seen&&(a->physics_script_due||a->physics_segment_count))return ESTALE;
 if((a->physics_script_due||a->physics_step_seen)&&(!a->physics_started||!a->physics_segments_active))return ESTALE;
 return 0;
}
int ssx3_grid_basic_update_effects(struct ssx3_grid_basic_actor *a,int *alive)
{
 if(!a||!alive||!a->base.object||!a->base.script)return EINVAL;
 int admission=ssx3_grid_basic_effects_admit(a);if(admission)return admission;
 unsigned stepped=a->physics_step_seen;
 struct ssx3_grid_class4_actor *b=&a->base;*alive=1;a->physics_step_seen=0;
 unsigned cls=b->actor.source_class;basic_physics_start(a);
 uint32_t sentinel=0x501502f9u;memcpy(&b->previous_30,&sentinel,4);memcpy(&b->previous_34,&sentinel,4);
 struct ssx3_grid_basic_class3 *v3=cls==3?(void *)a:NULL;
 int active3=v3&&(v3->active||a->physics_crossing_due);
 int skip=0,base=0,script=0,post_enabled=0,endpoint_finish=0;
 if(v3&&v3->finished&&!a->physics_crossing_due)skip=1;
 else if(active3){
  if(a->motion.delay<0)skip=1;
  else if(a->motion.delay>0){--a->motion.delay;skip=1;}
  else script=a->physics_script_due!=0;
 }else if(a->motion.finished)skip=1;
 else if(cls==2){
  struct ssx3_grid_basic_class2 *v=(void *)a;
  if(ssx3_native_original_compare_f32(v->remaining,0.0f)!=SSX3_NUM_GREATER){if(a->motion.delay>0)--a->motion.delay;skip=1;}
  else if(a->motion.delay<0||(!stepped&&a->motion.delay==0&&a->motion.enabled))skip=1;
  else {if(a->motion.delay==0){uint32_t bits;float magnitude;memcpy(&bits,&a->motion.step,4);bits&=0x7fffffffu;memcpy(&magnitude,&bits,4);
    v->remaining=ssx3_native_original_sub_f32(v->remaining,magnitude);
    if(ssx3_native_original_compare_f32(v->remaining,0.0f)==SSX3_NUM_LESS)v->remaining=0.0f;}
   base=1;post_enabled=1;}
 }else base=1;
 if(base&&a->motion.enabled&&a->motion.delay>=0){
  if(a->motion.delay>0)--a->motion.delay;
  else {script=a->physics_script_due!=0;
   endpoint_finish=script&&a->physics_endpoint_armed&&basic_at_endpoint(a);
   if(endpoint_finish){b->previous_30=b->position_28;ssx3_grid_basic_motion_step(&a->motion,&b->position_28,&b->previous_34);}}
 }
 if(active3&&!skip&&script)b->previous_30=b->previous_34=b->position_28;
 int retain_crossing=active3&&a->physics_crossing_due&&skip;
 if(retain_crossing)a->physics_receipt_count=0;
 else {a->physics_script_due=a->physics_crossing_due=0;
  a->physics_receipt_count=a->physics_segment_count;memcpy(a->physics_receipt,a->physics_segments,a->physics_segment_count*sizeof a->physics_segments[0]);
  if(endpoint_finish||(active3&&!skip&&script)){a->physics_receipt[a->physics_receipt_count][0]=b->previous_30;a->physics_receipt[a->physics_receipt_count][1]=b->previous_34;++a->physics_receipt_count;}
  a->physics_segment_count=0;}
 a->physics_segments_active=1;
 if(script){a->physics_receipt_borrowed=1;int e=ssx3_wscript_execute_object_lane5(b->script,b->object);a->physics_receipt_borrowed=0;if(e)return e;
  if(!b->actor.bound||!b->object||b->object->actor!=&b->actor){
   if(cls==1||active3)*alive=0;
   if(post_enabled)((struct ssx3_grid_basic_class2 *)a)->basic.motion.enabled=ssx3_native_original_compare_f32(((struct ssx3_grid_basic_class2 *)a)->remaining,0.0f)==SSX3_NUM_GREATER;
   return 0;
  }}
 if((active3&&skip)||(cls==2&&skip&&!a->motion.finished))b->actor.source_flags|=1u;
 if(active3&&!skip)b->actor.source_flags|=1u;
 if(base){b->actor.source_flags|=1u;b->position_2c=b->position_28;
  if(a->motion.finished){int handled=0;int e=ssx3_wscript_object_controller_finish(b->script,b->object,&handled);if(e)return e;if(cls==1)*alive=0;}}
 if(post_enabled)a->motion.enabled=ssx3_native_original_compare_f32(((struct ssx3_grid_basic_class2 *)a)->remaining,0.0f)==SSX3_NUM_GREATER;
 a->physics_endpoint_armed=basic_at_endpoint(a);return 0;
}
