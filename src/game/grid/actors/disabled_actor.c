#include "grid/actors/disabled_actor.h"
#include "grid/actors/actor_process.h"
#include "grid/actors/actor_change_queue.h"
#include "grid/objects/object.h"
#include "scripts/world/process.h"
#include "grid/effects/surface_effect_manager.h"
#include "replay/grid_replay_object.h"
#include "replay/replay_frames.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
int ssx3_wscript_object_controller_finish(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
static int fade_previous_finish(struct ssx3_grid_disabled_actor *);
static void destroy(void *p)
{
 struct ssx3_grid_disabled_actor *a=p;ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 if(a->object)ssx3_grid_object_query_release(a->object);if(a->script)ssx3_wscript_actor_release(a->script);free(a->fade_parts);free(a->debris_parts);free(a);
}
/* 1E0B00 uses 1D69C0 binding/enqueue and leaves the object's flags alone. */
int ssx3_grid_counter_actor_open(struct ssx3_grid_disabled_actor **out,struct ssx3_grid_actor_process *process,
 struct ssx3_wscript_process *script,struct ssx3_grid_object *object,int32_t count)
{
 if(!out||*out||!process||!process->changes||!script||!object||object->actor)return EINVAL;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 int e=ssx3_wscript_actor_acquire(script);if(e){free(a);return e;}a->script=script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(script);free(a);return EBUSY;}a->object=object;*out=a;
 e=ssx3_grid_actor_process_construct(process,&a->actor,1,7);if(e)goto fail;
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(process->changes,object);if(e)goto fail;}
 uint16_t low=(uint16_t)(uint32_t)count;int16_t signed_low;memcpy(&signed_low,&low,2);a->counter=signed_low;a->counter_mask=0;return 0;
 fail:*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
/* 1E0C00 compares literal float bits, including the Source unknown-value
 * event-500 decrement with mask zero. */
int ssx3_grid_counter_actor_event(struct ssx3_grid_disabled_actor *a,int32_t event,float value)
{
 if(!a||a->actor.source_class!=7||!a->actor.bound)return EINVAL;
 uint32_t bits;memcpy(&bits,&value,4);uint32_t mask=0;
 static const uint32_t words[10]={0x3f800000u,0x40000000u,0x40400000u,0x40800000u,0x40a00000u,
  0x40c00000u,0x40e00000u,0x41000000u,0x41100000u,0x41200000u};
 for(unsigned i=0;i<10;i++)if(bits==words[i]){mask=1u<<i;break;}
 if(event==500){if(a->counter_mask&mask)return 0;a->counter_mask|=mask;}
 else if(event==501){if(a->counter_mask&mask)return 0;
  if(bits==words[0])a->counter_mask|=1u;
  else {if(!(a->counter_mask&(mask>>1)))return 0;a->counter_mask|=mask;}}
 else if(event!=502)return 0;
 if(a->counter>0)--a->counter;return 0;
}
/* 1E0BA0 publishes -1 before +84/lane4, which may retain the actor. */
int ssx3_grid_counter_actor_frame(struct ssx3_grid_disabled_actor *a)
{
 if(!a||a->actor.source_class!=7||!a->actor.bound||!a->script)return EINVAL;
 if(a->counter!=0)return 0;if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
 a->counter=-1;int handled=0,e=ssx3_wscript_object_controller_finish(a->script,a->object,&handled);
 if(!e&&!handled){e=ssx3_grid_actor_base_finish_flags(&a->actor,0);if(!e){struct ssx3_grid_disabled_actor *owner=a;e=ssx3_grid_disabled_actor_close(&owner);}}
 ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
/* 1D6F70 / 1D7490 / 1D7530: real non-colliding actors. */
static int disabled_actor_open(struct ssx3_grid_disabled_actor **out,struct ssx3_grid_actor_process *process,
 struct ssx3_grid_object *object,unsigned cls,int replay)
{
 if(!out||*out||!process||!process->changes||!object||(object->actor&&(!replay||object->actor->object==object))||(cls!=6&&cls!=16&&cls!=19))return EINVAL;
 if(replay&&object->retired)return EBUSY;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 if(!ssx3_grid_object_query_retain(object)){free(a);return EBUSY;}a->object=object;*out=a;
 int e=ssx3_grid_actor_process_construct(process,&a->actor,cls==6?8:1,cls);if(e)goto fail;
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)&&cls==19){e=ssx3_grid_actor_change_enqueue(process->changes,object);if(e)goto fail;}
 uint32_t flags=object->draw.lighting_subject.flags;flags=(flags&~0x62u)|4u;
 object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;return 0;
 fail:*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
int ssx3_grid_disabled_actor_open(struct ssx3_grid_disabled_actor **out,struct ssx3_grid_actor_process *process,struct ssx3_grid_object *object,unsigned cls)
{return disabled_actor_open(out,process,object,cls,0);}
int ssx3_grid_disabled_actor_replay_open(struct ssx3_grid_disabled_actor **out,struct ssx3_grid_actor_process *process,struct ssx3_grid_object *object)
{return disabled_actor_open(out,process,object,6,1);}
int ssx3_grid_disabled_actor_close(struct ssx3_grid_disabled_actor **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_grid_disabled_actor *a=*slot;a->actor.retire_pending=0;int admission=ssx3_grid_actor_retire_admit(&a->actor);if(admission)return admission;
 int e=fade_previous_finish(a);if(e&&a->fade_previous)return e;
 if(a->actor.source_class==10&&a->surface_manager){
  struct ssx3_surface_effect_manager *m=a->surface_manager;
  e=ssx3_surface_effect_cancel_partial(m,a->object);if(e)return e;
  if(a->surface_member_owned){int found=0;e=ssx3_surface_effect_remove_object(m,a->object,&found);if(e)return e;a->surface_member_owned=0;}
  if(!m->actor_borrowers)return EINVAL;--m->actor_borrowers;a->surface_manager=NULL;
 }
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 struct ssx3_grid_object *object=a->object;a->object=NULL;ssx3_grid_object_query_release(object);
 int error=a->retire_error;*slot=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return error;
}

#include "grid/actors/script_actor_ops.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>

/* Native12 / 1D9780: class10 owns a binding while the real GameModule+70
 * manager owns its grouped drawable and object reference. */
int ssx3_grid_surface_actor_open(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_surface_effect_parameters *p)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->script||!s->process||!s->process->gameplay||!s->world||!s->render||!object||object->actor||!p)return EINVAL;
 struct ssx3_surface_effect_manager *m=s->process->gameplay->surface_effects;
 if(!m||m->retiring||m->process!=s->process||m->parent!=s->process->gameplay||m->render!=s->render||
    !m->parent->world||&m->parent->world->parent.grid.world!=s->world||s->world->world!=s->render||m->actor_borrowers==SIZE_MAX)return ENODATA;
 if(m->snapshot_active)return EBUSY;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 int e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}
 a->object=object;a->surface_manager=m;++m->actor_borrowers;*out=a;
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,10);if(e)goto fail;
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;}
 uint32_t flags=(object->draw.lighting_subject.flags&~2u)|4u;object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;
 int attached=0;e=ssx3_surface_effect_attach(m,object,p,&attached);a->surface_member_owned=attached!=0;if(e){a->surface_failure=e;return e;}
 return 0;
 fail:--m->actor_borrowers;a->surface_manager=NULL;*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}

/* 147F0: preserve the original SIMD refinement, including zero/NaN input. */
static __m128 boost_normalize(__m128 v,const struct ssx3_render_world *w)
{
 __m128 q=_mm_mul_ps(v,v);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
 __m128 r=_mm_rsqrt_ps(q);
 return _mm_mul_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),
  _mm_mul_ps(_mm_mul_ps(q,r),r)),r),_mm_loadu_ps(w->normalization_half)),v);
}
/* 1E0900: class 8 binds the actual object through 1D69C0. */
int ssx3_grid_boost_actor_open(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_boost_parameters *p)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->script||!s->process||!s->render||!object||object->actor||!p)return EINVAL;
 int32_t frequency;int e=ssx3_native_game_process_frequency(s->process,&frequency);if(e)return e;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}a->object=object;*out=a;
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,8);if(e)goto fail;
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;}
 a->boost_process=s->process;a->boost_render=s->render;uint16_t low=(uint16_t)(uint32_t)p->mode;int16_t mode;memcpy(&mode,&low,2);a->boost_mode=mode;
 uint32_t ticks=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(frequency),p->duration));memcpy(&a->boost_duration,&ticks,4);
 a->boost_remaining=mode==0?0:a->boost_duration;a->boost_strength=p->strength;
 a->boost_speed=ssx3_native_original_mul_f32(p->speed,0x1.bc71c8p+4f);
 if(p->direction[0]==0.0f&&p->direction[1]==0.0f&&p->direction[2]==0.0f)
  memcpy(a->boost_direction,mode==2?s->render->unit_axes[1]:s->render->zero_vector,16);
 else {_mm_storeu_ps(a->boost_direction,boost_normalize(_mm_set_ps(0.0f,p->direction[2],p->direction[1],p->direction[0]),s->render));}
 if(mode==2){float v[4];_mm_storeu_ps(v,_mm_sub_ps(_mm_loadu_ps(s->process->player.impact_zero_direction),_mm_loadu_ps(a->boost_direction)));
  ssx3_native_project_vector(a->boost_direction,v,object->draw.lighting_subject.transform);a->boost_speed=ssx3_native_original_negate_f32(a->boost_speed);}
 return 0;
 fail:*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
int ssx3_grid_boost_actor_event(struct ssx3_grid_disabled_actor *a,int32_t event)
{if(!a||a->actor.source_class!=8||!a->actor.bound)return EINVAL;if(event==1)a->boost_remaining=a->boost_duration;return 0;}
static int boost_apply(struct ssx3_grid_disabled_actor *a,struct ssx3_player *p)
{
 if(!p->player_class||!p->player_class->apply_impulse)return ENOTSUP;
 __m128 velocity=_mm_loadu_ps(p->velocity),delta;
 if(ssx3_native_original_compare_f32(a->boost_strength,0.0f)==SSX3_NUM_LESS){
  float scale=ssx3_native_original_add_f32(a->boost_strength,1.0f);delta=_mm_mul_ps(velocity,_mm_set1_ps(scale));
 }else{
  __m128 direction=_mm_loadu_ps(a->boost_direction);
  if(a->boost_direction[0]==0.0f&&a->boost_direction[1]==0.0f&&a->boost_direction[2]==0.0f)direction=boost_normalize(velocity,a->boost_render);
  __m128 q=_mm_mul_ps(velocity,direction);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));float dot=_mm_cvtss_f32(q);
  float diff=ssx3_native_original_sub_f32(a->boost_speed,dot),scale;
  if(a->boost_mode==2){enum ssx3_numeric_order order=ssx3_native_original_compare_f32(dot,0.0f);if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)return 0;scale=a->boost_speed;}
  else {if(ssx3_native_original_compare_f32(diff,0.0f)!=SSX3_NUM_GREATER)return 0;scale=diff;}
  delta=_mm_mul_ps(_mm_mul_ps(direction,_mm_set1_ps(scale)),_mm_set1_ps(a->boost_strength));
 }
 float step;int e=ssx3_native_game_process_step(a->boost_process,&step);if(e)return e;
 float impulse[4];_mm_storeu_ps(impulse,_mm_mul_ps(delta,_mm_set1_ps(step)));
 struct ssx3_player_reset_services services={.module=a->boost_process->gameplay,.render_world=a->boost_render};
 return p->player_class->apply_impulse(p,&services,impulse);
}
/* 1E0520 consumes the Player's actual 29EB0 contact-key list. */
int ssx3_grid_boost_actor_frame(struct ssx3_grid_disabled_actor *a)
{
 if(!a||a->actor.source_class!=8||!a->actor.bound||!a->script||!a->boost_process||!a->boost_render)return EINVAL;
 if(a->boost_failure)return a->boost_failure;
 struct ssx3_native_gameplay_state *g=a->boost_process->gameplay;if(!g||!g->players)return ENODATA;
 struct ssx3_player_manager *m=g->players;if(!m->constructed)return ENODATA;if(m->player_count<0||m->player_count>6)return ERANGE;
 int keep=a->boost_mode!=1;if(a->boost_remaining>0){--a->boost_remaining;if(a->boost_remaining>0)keep=1;}
 if(a->boost_mode==1||a->boost_remaining<1){
  for(int i=0;i<m->player_count;i++){struct ssx3_player *p=m->players[i];if(!p||!p->player_class){a->boost_failure=ENODATA;return a->boost_failure;}
   if(p->manager_owner!=m){a->boost_failure=EINVAL;return a->boost_failure;}
   if(a->boost_mode==2){if(!p->player_class->track_class){a->boost_failure=ENOTSUP;return a->boost_failure;}if(p->player_class->track_class(p))continue;}
   int found=0;for(unsigned j=0;j<64&&p->collision_object_keys[j]!=-1;j++)if((uint32_t)p->collision_object_keys[j]==a->object->draw.lighting_subject.handle){found=1;break;}
   if(found){keep=1;int e=boost_apply(a,p);if(e){a->boost_failure=e;return e;}}
  }
 }
 if(!keep){if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
  int handled=0,e=ssx3_wscript_object_controller_finish(a->script,a->object,&handled);if(!e&&!handled){e=ssx3_grid_actor_base_finish_flags(&a->actor,0);if(!e){struct ssx3_grid_disabled_actor *owner=a;e=ssx3_grid_disabled_actor_close(&owner);}}
  if(e)a->boost_failure=e;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 return 0;
}

#include "grid/objects/class0_owner.h"
#include "grid/class4/owner.h"
#include "grid/class4/attachments.h"
#include "grid/class4/controller.h"
#include "grid/objects/basic_owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class14_transform.h"
#include "physics/world/object_transform.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/matrix_math.h"
#include "gameplay/world/world.h"
#include "grid/actors/actor.h"
#include "grid/world/sections.h"
#include "scene/patches/model_submit.h"
int ssx3_grid_class4_part_transform(struct ssx3_grid_class4_actor *,int32_t,float [16]);
int ssx3_grid_class4_controller_transform(struct ssx3_grid_class4_controller *,const float **);
static int fade_previous_finish(struct ssx3_grid_disabled_actor *a)
{
 if(!a->fade_previous)return 0;int done=0,e=ssx3_grid_actor_retire_continue(a->fade_previous,&done);
 if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->fade_previous->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->fade_previous->retire_cleanup_error;
 if(!done){a->actor.retire_pending=a->fade_previous->retire_pending;return e?e:EBUSY;}
 if(e&&!a->retire_error)a->retire_error=e;a->fade_previous=NULL;ssx3_scene_spatial_lifetime_release(a->fade_previous_lifetime);a->fade_previous_lifetime=NULL;return e;
}
/* 1D6FE0 samples the old actor before retiring it. +64 true consumes its
 * actual part array; the false branch composes the model under its +60 root. */
static int fade_snapshot_part(struct ssx3_grid_actor *old,struct ssx3_grid_object *o,int32_t part,float out[16])
{
 if(!old)return ssx3_player_object_static_part_transform(o,part,out);
 if(old->kind==SSX3_GRID_ACTOR_CLASS4&&old->class4)return ssx3_grid_class4_part_transform(old->class4,part,out);
 if(old->kind==SSX3_GRID_ACTOR_BASIC&&old->basic)return ssx3_grid_class4_part_transform(&old->basic->base,part,out);
 if(old->kind==SSX3_GRID_ACTOR_CLASS14&&old->class14)return ssx3_grid_class14_part_transform(old->class14,part,out);
 const float *root=o->draw.lighting_subject.transform;
 if(old->kind==SSX3_GRID_ACTOR_CLASS0&&old->class0){int e=ssx3_grid_class0_root(old->class0,&root);if(e)return e;}
 else if(old->kind!=SSX3_GRID_ACTOR_CLASS15&&old->kind!=SSX3_GRID_ACTOR_CLASS5&&old->kind!=SSX3_GRID_ACTOR_CLASS9&&
         old->kind!=SSX3_GRID_ACTOR_DISABLED&&old->kind!=SSX3_GRID_ACTOR_HIDDEN_PATHS&&
         old->kind!=SSX3_GRID_ACTOR_FLOAT_RAIL&&old->kind!=SSX3_GRID_ACTOR_SPRING_RAIL)return ENOTSUP;
 return ssx3_player_object_part_transform_root(o,part,root,out);
}
int ssx3_grid_fade_actor_open(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_fade_parameters *p)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->world||!s->process||!s->render||!object||!object->model||!p)return EINVAL;
 if(!s->process->gameplay||!s->process->gameplay->world||
    &s->process->gameplay->world->parent.grid.world!=s->world||s->world->world!=s->render)return EINVAL;
 struct ssx3_grid_actor *old=object->actor;if(old&&(!old->bound||old->object!=object||!old->lifetime))return EINVAL;
 if(old&&old->kind!=SSX3_GRID_ACTOR_CLASS4&&old->kind!=SSX3_GRID_ACTOR_BASIC&&old->kind!=SSX3_GRID_ACTOR_CLASS14&&
    old->kind!=SSX3_GRID_ACTOR_CLASS0&&old->kind!=SSX3_GRID_ACTOR_CLASS15&&old->kind!=SSX3_GRID_ACTOR_CLASS5&&old->kind!=SSX3_GRID_ACTOR_CLASS9&&
    old->kind!=SSX3_GRID_ACTOR_DISABLED&&old->kind!=SSX3_GRID_ACTOR_HIDDEN_PATHS&&old->kind!=SSX3_GRID_ACTOR_FLOAT_RAIL&&old->kind!=SSX3_GRID_ACTOR_SPRING_RAIL)return ENOTSUP;
 int32_t count=object->model->model.part_count;if(count<0||(size_t)count>object->model->model.part_capacity)return ERANGE;
 if((size_t)count>SIZE_MAX/sizeof(float[16]))return EOVERFLOW;
 int e=0;float step;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 if(!ssx3_grid_object_query_retain(object)){free(a);return EBUSY;}a->object=object;*out=a;
 if(old){if(!ssx3_scene_spatial_lifetime_retain(old->lifetime)){e=EBUSY;goto fail;}
  a->fade_previous=old;a->fade_previous_lifetime=old->lifetime;}
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,22);if(e)goto fail;
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;object->actor=&a->actor;
 /* 1D69C0 intentionally skips actor-change enqueue for class22. */
 a->boost_process=s->process;a->boost_render=s->render;a->fade_target=p->target;a->fade_mode=p->mode;
 e=ssx3_native_game_process_step(s->process,&step);if(e)goto incomplete;
 a->fade_delta=ssx3_native_original_div_f32(step,p->duration);
 e=ssx3_native_game_process_step(s->process,&step);if(e)goto incomplete;
 double angular_step=ssx3_native_pc24_mul_pair_extended(step,p->angular_speed);
 a->fade_alpha=1.0f;a->fade_phase=0.0f;a->fade_angular_step=ssx3_native_pc24_store_extended(angular_step);
 a->fade_part_count=(size_t)count;a->fade_parts=count?calloc((size_t)count,sizeof *a->fade_parts):NULL;
 if(count&&!a->fade_parts){e=ENOMEM;goto incomplete;}
 for(int32_t i=0;i<count;i++){e=fade_snapshot_part(old,object,i,a->fade_parts[i]);if(e)goto incomplete;}
 e=fade_previous_finish(a);if(e)goto incomplete;
 {uint32_t flags=(object->draw.lighting_subject.flags&~0x62u)|4u;object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;}
 return 0;
 incomplete:a->fade_failure=e;return e;
 fail:
 if(a->fade_previous_lifetime){ssx3_scene_spatial_lifetime_release(a->fade_previous_lifetime);a->fade_previous=NULL;a->fade_previous_lifetime=NULL;}
 *out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
/* 157930: terminal mode chooses the actual disabled owner or flag update. */
int ssx3_grid_object_terminal(struct ssx3_grid_actor_process *process,struct ssx3_grid_object *object,int32_t mode)
{
 if(!process||!object)return EINVAL;if(mode!=0&&mode!=1&&mode!=3)return 0;
 struct ssx3_grid_actor *old=object->actor;
 if(old&&(old->source_class==6||(mode==3&&old->source_class==19)))return 0;
 if(!ssx3_grid_object_query_retain(object))return EBUSY;
 int e=old?ssx3_grid_actor_retire(old):0;
 if(!e&&mode==1){uint32_t flags=object->draw.lighting_subject.flags&0xffff0300u;
  uint32_t high=(flags|0x20000u)>>16;if(flags&0x80000000u)high|=0xffff0000u;
  object->draw.lighting_subject.flags=flags|high;object->spatial.kind=object->draw.lighting_subject.flags;}
 else if(!e){struct ssx3_grid_disabled_actor *next=NULL;e=ssx3_grid_disabled_actor_open(&next,process,object,mode==0?6u:19u);}
 ssx3_grid_object_query_release(object);return e;
}
int ssx3_grid_fade_actor_frame(struct ssx3_grid_disabled_actor *a)
{
 if(!a||a->actor.source_class!=22||!a->actor.bound)return EINVAL;if(a->fade_failure)return a->fade_failure;
 a->fade_phase=ssx3_native_original_add_f32(a->fade_angular_step,a->fade_phase);
 if(ssx3_native_original_compare_f32(a->fade_alpha,0.0f)==SSX3_NUM_GREATER){a->fade_alpha=ssx3_native_original_sub_f32(a->fade_alpha,a->fade_delta);return 0;}
 if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
 int e=ssx3_grid_object_terminal(a->actor.process,a->object,a->fade_mode);if(e)a->fade_failure=e;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
static int fade_submit(struct ssx3_grid_disabled_actor *,struct ssx3_renderer *,struct ssx3_patch_source_world *);
/* 1D7300: sections/groups are actual scheduler owners. 1C31B0 uses the
 * projection stack and live view stack, without the preceding object base. */
int ssx3_grid_fade_actor_draw(struct ssx3_grid_disabled_actor *a,struct ssx3_renderer *r,struct ssx3_patch_source_world *world)
{
 if(!a||a->actor.source_class!=22||!a->actor.bound||!r||!world)return EINVAL;if(a->fade_failure)return a->fade_failure;
 struct ssx3_grid_object *o=a->object;unsigned section=(o->key>>8)&255u;int16_t group=(int16_t)(o->key>>16);
 if(section!=255){struct ssx3_native_gameplay_state *g=a->boost_process?a->boost_process->gameplay:NULL;
  if(!g||!g->world)return ENODATA;struct ssx3_native_grid_actor *grid=&g->world->parent.grid;
  struct ssx3_grid_sections *sections=&grid->sections;struct ssx3_grid_scheduler *scheduler=&grid->scheduler;
  if(!sections->scheduler||sections->scheduler!=scheduler||!scheduler->descriptor||!sections->sections)return ENODATA;
  if(section>=scheduler->descriptor->section_count)return ERANGE;
  if(sections->sections[section].state!=6)return 0;
  if(!scheduler->groups)return ENODATA;
  if(group<0||(size_t)group>=scheduler->descriptor->group_count)return ERANGE;
  if(scheduler->groups[group].state!=3)return 0;
 }
 if(!r->camera_matrix||!r->owner||!r->owner->world)return ENODATA;
 if(r->owner->world!=a->boost_render)return EINVAL;
 float matrix[16];memcpy(matrix,r->first_transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,r->camera_matrix);
 if(ssx3_native_box_visibility(o->box.minimum,o->box.maximum,matrix)==1)return 0;
 return fade_submit(a,r,world);
}
/* Source +180 after the real draw gates. */
static int fade_submit(struct ssx3_grid_disabled_actor *a,struct ssx3_renderer *r,struct ssx3_patch_source_world *world)
{
 if(!a||a->actor.source_class!=22||!a->actor.bound||!r||!world)return EINVAL;if(a->fade_failure)return a->fade_failure;
 if(!r->owner||!r->owner->world||!a->object||!a->object->model)return ENODATA;
 struct ssx3_grid_object *o=a->object;
 float root[16];memcpy(root,r->owner->world->identity_matrix,sizeof root);root[14]=ssx3_native_original_negate_f32(a->fade_phase);
 struct ssx3_patch_model_request request={.object=&o->draw,.bindings=o->model->bindings,.binding_count=o->model->binding_count,
  .transform=root,.blend=a->fade_alpha,.part_transforms=(const float (*)[16])a->fade_parts,.part_transform_count=a->fade_part_count,.uv_offset=NULL,.flags=0};
 return ssx3_renderer_submit_patch_model(r,world,&request)?0:EIO;
}

#include "gameplay/views/pose.h"
#include "player/animation/pose_math.h"
#include "services/numeric/game_random.h"
#include "physics/contacts/impact.h"
#include "grid/world/world.h"
/* 202C60 uses the renderer-owned 37E15C generator. */
static float debris_random_unit(struct ssx3_render_world *w)
{
 uint32_t bits=(ssx3_game_random_next(&w->random)&0x7fffffu)|0x3f800000u;float f;memcpy(&f,&bits,4);return f;
}
static float debris_random_axis(float sample)
{
 double fraction=ssx3_native_pc24_sub_extended(sample,1.0f);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_add_registers(fraction,fraction),1.0f));
}
static int debris_random_velocity(struct ssx3_grid_disabled_actor *a,float range,int sign,float *out,float *step)
{
 float sample=debris_random_unit(a->debris_render);int32_t frequency;
 double fraction=ssx3_native_pc24_sub_extended(sample,1.0f);
 double width=ssx3_native_pc24_sub_extended(range,0.0f);
 double value=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_registers(fraction,width),0.0f);
 int e=ssx3_native_game_process_frequency(a->boost_process,&frequency);if(e)return e;
 if(step){e=ssx3_native_game_process_step(a->boost_process,step);if(e)return e;}
 float f=ssx3_native_original_i32_f32(frequency);
 double inverse=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),f);
 *out=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_registers(value,inverse));
 if(sign&&(ssx3_game_random_next(&a->debris_render->random)&1u))*out=ssx3_native_original_negate_f32(*out);
 return 0;
}
static struct ssx3_grid_object *debris_resolve(struct ssx3_grid_world *w,int32_t key)
{
 uint32_t k;memcpy(&k,&key,4);unsigned section=(uint8_t)k;size_t index=k>>8;
 struct ssx3_world_resource_collection *c=section==255?w->shared:section<w->category_count?w->categories[section]:NULL;
 return c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
}
static int debris_actor_root(struct ssx3_grid_actor *a,const float **root)
{
 if(!a||!a->bound||!a->object||!root)return EINVAL;
 if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0)return ssx3_grid_class0_root(a->class0,root);
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4){struct ssx3_grid_class4_actor *v=a->class4;
  if(v->attachments&&v->attachments->controller)return ssx3_grid_class4_controller_transform(v->attachments->controller,root);}
 if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){struct ssx3_grid_class4_actor *v=&a->basic->base;
  if(v->attachments&&v->attachments->controller)return ssx3_grid_class4_controller_transform(v->attachments->controller,root);}
 if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){struct ssx3_grid_class14_actor *v=a->class14;
  if(v->retiring)return EBUSY;if(v->controller_error)return v->controller_error;if(v->update_failure)return v->update_failure;
  if(v->attachments&&v->attachments->controller)return ssx3_grid_class4_controller_transform(v->attachments->controller,root);
  *root=v->object->draw.lighting_subject.transform;return 0;}
 if(a->kind!=SSX3_GRID_ACTOR_CLASS4&&a->kind!=SSX3_GRID_ACTOR_BASIC&&a->kind!=SSX3_GRID_ACTOR_CLASS15&&
    a->kind!=SSX3_GRID_ACTOR_CLASS5&&a->kind!=SSX3_GRID_ACTOR_CLASS9&&a->kind!=SSX3_GRID_ACTOR_DISABLED&&a->kind!=SSX3_GRID_ACTOR_HIDDEN_PATHS&&a->kind!=SSX3_GRID_ACTOR_FLOAT_RAIL&&a->kind!=SSX3_GRID_ACTOR_SPRING_RAIL)return ENOTSUP;
 *root=a->object->draw.lighting_subject.transform;return 0;
}
static int debris_has_parts(const struct ssx3_grid_actor *a)
{return a&&(a->kind==SSX3_GRID_ACTOR_CLASS4||a->kind==SSX3_GRID_ACTOR_BASIC||a->kind==SSX3_GRID_ACTOR_CLASS14);}
/* 1DEAA0: source object override chooses a live actor. A real +64 actor can
 * supply all part matrices or one part as the root of the target hierarchy. */
int ssx3_grid_debris_actor_open(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_debris_parameters *p,const struct ssx3_player_impact *impact)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->world||!s->process||!s->render||!s->script||!object||!object->model||!p)return EINVAL;
 if(!s->process->gameplay||!s->process->gameplay->world||&s->process->gameplay->world->parent.grid.world!=s->world||s->world->world!=s->render)return EINVAL;
 struct ssx3_grid_actor *old=object->actor;if(old&&(!old->bound||old->object!=object||!old->lifetime))return EINVAL;
 int32_t count=object->model->model.part_count;if(count<0||(size_t)count>object->model->model.part_capacity||count>24)return ERANGE;
 struct ssx3_grid_actor *source=old;if(p->source_object!=-1){struct ssx3_grid_object *o=debris_resolve(s->world,p->source_object);if(o&&o->actor)source=o->actor;}
 if(source&&(!source->bound||!source->object||!source->lifetime))return EINVAL;
 if(source&&source->kind!=SSX3_GRID_ACTOR_CLASS4&&source->kind!=SSX3_GRID_ACTOR_BASIC&&source->kind!=SSX3_GRID_ACTOR_CLASS14&&source->kind!=SSX3_GRID_ACTOR_CLASS0&&source->kind!=SSX3_GRID_ACTOR_CLASS15&&source->kind!=SSX3_GRID_ACTOR_CLASS5&&source->kind!=SSX3_GRID_ACTOR_CLASS9&&source->kind!=SSX3_GRID_ACTOR_DISABLED&&source->kind!=SSX3_GRID_ACTOR_HIDDEN_PATHS&&source->kind!=SSX3_GRID_ACTOR_FLOAT_RAIL&&source->kind!=SSX3_GRID_ACTOR_SPRING_RAIL)return ENOTSUP;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 a->debris_parts=count?calloc((size_t)count,sizeof *a->debris_parts):NULL;if(count&&!a->debris_parts){free(a);return ENOMEM;}
 int e=ssx3_wscript_actor_acquire(s->script);if(e){free(a->debris_parts);free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a->debris_parts);free(a);return EBUSY;}a->object=object;*out=a;
 if(old){if(!ssx3_scene_spatial_lifetime_retain(old->lifetime)){e=EBUSY;goto fail;}a->fade_previous=old;a->fade_previous_lifetime=old->lifetime;}
 if(source&&!ssx3_scene_spatial_lifetime_retain(source->lifetime)){e=EBUSY;goto fail;}
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,11);if(e)goto source_fail;
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto incomplete;}
 a->boost_process=s->process;a->boost_render=s->render;a->debris_render=s->render;a->debris_count=(size_t)count;
 a->debris_finish_mode=p->finish_mode;a->debris_remaining=p->duration;a->debris_alpha_limit=p->alpha_limit;a->debris_gravity=p->gravity;
 float step;e=ssx3_native_game_process_step(s->process,&step);if(e)goto incomplete;
 float angular=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_mul_pair_extended(step,p->angular_speed),0x1.1df46ap-6f));
 a->debris_angular_step=angular;
 const float *root=object->draw.lighting_subject.transform;float selected_root[16];
 if(source){e=debris_actor_root(source,&root);if(e)goto incomplete;
  if(debris_has_parts(source)&&p->source_part!=-1){e=fade_snapshot_part(source,source->object,p->source_part,selected_root);if(e)goto incomplete;root=selected_root;}}
 for(int32_t i=0;i<count;i++){
  float matrix[16];if(debris_has_parts(source)&&p->source_part==-1)e=fade_snapshot_part(source,source->object,i,matrix);
  else e=ssx3_player_object_part_transform_root(object,i,root,matrix);
  if(e)goto incomplete;memcpy(a->debris_parts[i].position,matrix+12,16);ssx3_game_view_matrix_orientation(a->debris_parts[i].orientation,matrix);
 }
 if(source){ssx3_scene_spatial_lifetime_release(source->lifetime);source=NULL;}
 e=fade_previous_finish(a);if(e)goto incomplete;
 for(unsigned i=0;i<3;i++){a->debris_random_range[i]=p->random_velocity[i];a->debris_base_velocity[i]=p->velocity[i];}
 a->debris_random_range[3]=0.0f;a->debris_base_velocity[3]=0.0f;
 if(impact){uint32_t bits;memcpy(&bits,&impact->strength,4);bits&=0x7fffffffu;float strength;memcpy(&strength,&bits,4);
  strength=ssx3_native_original_load_store_f32(strength);float gain=ssx3_native_original_load_store_f32(p->impact_gain);
  __m128 v=_mm_mul_ps(_mm_mul_ps(_mm_loadu_ps(impact->origin),_mm_set1_ps(strength)),_mm_set1_ps(gain));
  _mm_storeu_ps(a->debris_base_velocity,_mm_add_ps(_mm_loadu_ps(a->debris_base_velocity),v));}
 {uint32_t flags=(object->draw.lighting_subject.flags&~2u)|4u;object->draw.lighting_subject.flags=flags;
  flags&=~0x60u;object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;}
 for(int32_t i=0;i<count;i++){
  float sample=debris_random_unit(a->debris_render);double fraction=ssx3_native_pc24_sub_extended(sample,1.0f);
  double val=ssx3_native_pc24_add_memory_extended(fraction,1.0f);val=ssx3_native_pc24_mul_extended(val,angular);
  a->debris_parts[i].angle=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(val,0.5f));
  float z=debris_random_unit(a->debris_render),y=debris_random_unit(a->debris_render),x=debris_random_unit(a->debris_render);
  float axis_x=debris_random_axis(x),axis_y=debris_random_axis(y),axis_z=debris_random_axis(z);
  __m128 axis=_mm_set_ps(0.0f,axis_z,axis_y,axis_x);
  _mm_storeu_ps(a->debris_parts[i].axis,boost_normalize(axis,s->render));
 }
 for(int32_t i=0;i<count;i++){
  float v[4]={0,0,0,0};e=debris_random_velocity(a,a->debris_random_range[0],1,&v[0],NULL);if(e)goto incomplete;
  e=debris_random_velocity(a,a->debris_random_range[1],1,&v[1],NULL);if(e)goto incomplete;
  e=debris_random_velocity(a,a->debris_random_range[2],0,&v[2],&step);if(e)goto incomplete;
  _mm_storeu_ps(a->debris_parts[i].velocity,_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(a->debris_base_velocity),_mm_set1_ps(step)),_mm_loadu_ps(v)));
 }
 return 0;
 incomplete:if(source)ssx3_scene_spatial_lifetime_release(source->lifetime);a->debris_failure=e;return e;
 source_fail:if(source)ssx3_scene_spatial_lifetime_release(source->lifetime);
 fail:if(a->fade_previous_lifetime){ssx3_scene_spatial_lifetime_release(a->fade_previous_lifetime);a->fade_previous=NULL;a->fade_previous_lifetime=NULL;}
 *out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
/* 1DE290: Script lane4 may retain the real actor. Mode 0 creates class6,
 * mode 2 retires, and the other modes retain the existing actor. */
static int debris_finish(struct ssx3_grid_disabled_actor *a,int script_check)
{
 if(script_check){int handled=0;int e=ssx3_wscript_object_controller_finish(a->script,a->object,&handled);if(e||handled)return e;}
 if(a->debris_finish_mode==0)return ssx3_grid_object_terminal(a->actor.process,a->object,0);
 if(a->debris_finish_mode==2){struct ssx3_grid_disabled_actor *owner=a;return ssx3_grid_disabled_actor_close(&owner);}
 return 0;
}
/* 1DE2D0: the base exit path restores flags before the actual destructor. */
int ssx3_grid_debris_actor_exit(struct ssx3_grid_disabled_actor *a)
{
 if(!a||a->actor.source_class!=11||!a->actor.bound)return EINVAL;if(a->debris_failure)return a->debris_failure;
 if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
 int e;if(a->debris_finish_mode==0)e=ssx3_grid_object_terminal(a->actor.process,a->object,0);
 else {e=ssx3_grid_actor_base_finish_flags(&a->actor,0);if(!e){struct ssx3_grid_disabled_actor *owner=a;e=ssx3_grid_disabled_actor_close(&owner);}}
 if(e)a->debris_failure=e;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
/* 1DE7B0 uses live step, updates the quaternion before position, and adds
 * gravity after the old velocity has moved each source-owned part. */
int ssx3_grid_debris_actor_frame(struct ssx3_grid_disabled_actor *a)
{
 if(!a||a->actor.source_class!=11||!a->actor.bound||!a->script||!a->debris_render||!a->boost_process)return EINVAL;
 if(a->debris_failure)return a->debris_failure;
 if(ssx3_native_original_compare_f32(a->debris_remaining,0.0f)!=SSX3_NUM_GREATER)return 0;
 float step;int e=ssx3_native_game_process_step(a->boost_process,&step);if(e)return e;
 a->debris_remaining=ssx3_native_original_sub_f32(a->debris_remaining,step);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(a->debris_remaining,0.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
  e=debris_finish(a,1);if(e)a->debris_failure=e;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 if(order!=SSX3_NUM_GREATER)return 0;
 for(size_t i=0;i<a->debris_count;i++){
  struct ssx3_grid_debris_part *part=&a->debris_parts[i];float rotation[4],result[4];
  float cosine,sine,half=ssx3_native_original_mul_f32(part->angle,0.5f);
  if(!ssx3_native_original_sincos_f32(half,&cosine,&sine)){a->debris_failure=EDOM;return EDOM;}
  rotation[2]=ssx3_native_original_mul_f32(sine,part->axis[2]);rotation[1]=ssx3_native_original_mul_f32(sine,part->axis[1]);
  rotation[0]=ssx3_native_original_mul_f32(part->axis[0],sine);rotation[3]=cosine;
  ssx3_animation_quaternion_product(result,part->orientation,rotation);
  _mm_storeu_ps(part->orientation,boost_normalize(_mm_loadu_ps(result),a->debris_render));
 }
 for(size_t i=0;i<a->debris_count;i++){struct ssx3_grid_debris_part *part=&a->debris_parts[i];
  _mm_storeu_ps(part->position,_mm_add_ps(_mm_loadu_ps(part->position),_mm_loadu_ps(part->velocity)));
  e=ssx3_native_game_process_step(a->boost_process,&step);if(e){a->debris_failure=e;return e;}
  float gravity=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_mul_pair_extended(step,-980.0f),a->debris_gravity));
  __m128 gravity_vector=_mm_set_ps(0.0f,gravity,0.0f,0.0f);
  _mm_storeu_ps(part->velocity,_mm_add_ps(_mm_loadu_ps(part->velocity),gravity_vector));}
 return 0;
}

/* 1DE970 checks each actual shared kind9 pointer before constructing poses.
 * Source admits unordered countdown and declines ordered less/equal. */
int ssx3_grid_debris_actor_draw(struct ssx3_grid_disabled_actor *a,struct ssx3_renderer *r,struct ssx3_patch_source_world *world)
{
 if(!a||a->actor.source_class!=11||!a->actor.bound||!a->object||!r||!world)return EINVAL;
 if(a->debris_failure)return a->debris_failure;
 enum ssx3_numeric_order time=ssx3_native_original_compare_f32(a->debris_remaining,0.0f);
 if(time==SSX3_NUM_LESS||time==SSX3_NUM_EQUAL)return 0;
 if(!a->boost_process||!a->boost_process->gameplay||!a->boost_process->gameplay->world)return ENODATA;
 struct ssx3_grid_world *grid=&a->boost_process->gameplay->world->parent.grid.world;
 struct ssx3_world_resource_collection *shared=grid->shared;struct ssx3_grid_object *object=a->object;
 if(!object->model||!r->owner||r->owner->world!=a->debris_render)return EINVAL;
 if(!ssx3_patch_model_crowd_binding_ready(object->model))return EBUSY;
 if(object->model->binding_count&&!object->model->bindings)return ENODATA;
 for(size_t i=0;i<object->model->binding_count;i++){
  struct ssx3_patch_binding *binding=object->model->bindings[i];if(!binding)return ENODATA;
  if(!shared)return ENODATA;
  uint32_t selector=((uint32_t)(int32_t)binding->texture[0]<<8)|0xffu;size_t index=selector>>8;
  if(index>shared->count[9])return 0;
  if(index==shared->count[9])return ENOTSUP; /* Source reads one slot beyond backing. */
  if(!shared->slots[9])return ENODATA;
  if(!shared->slots[9][index].object)return 0;
 }
 if(a->debris_count>24||a->debris_count!=(size_t)object->model->model.part_count)return ERANGE;
 float parts[24][16];for(size_t i=0;i<a->debris_count;i++){
  ssx3_native_matrix_quaternion(parts[i],a->debris_parts[i].orientation);
  memcpy(parts[i]+12,a->debris_parts[i].position,16);
 }
 float blend=1.0f;enum ssx3_numeric_order limit=ssx3_native_original_compare_f32(a->debris_alpha_limit,0.0f);
 if(limit==SSX3_NUM_EQUAL||limit==SSX3_NUM_GREATER){enum ssx3_numeric_order c=ssx3_native_original_compare_f32(a->debris_remaining,a->debris_alpha_limit);
  if(c==SSX3_NUM_LESS||c==SSX3_NUM_EQUAL)blend=a->debris_remaining;}
 struct ssx3_patch_model_request request={.object=&object->draw,.bindings=object->model->bindings,.binding_count=object->model->binding_count,
  .transform=r->owner->world->identity_matrix,.blend=blend,.part_transforms=(const float (*)[16])parts,.part_transform_count=a->debris_count,.uv_offset=NULL,.flags=0x420};
 return ssx3_renderer_submit_patch_model(r,world,&request)?0:EIO;
}

static uint32_t debris_read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void debris_write32(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t debris_float_word(float f){uint32_t x;memcpy(&x,&f,4);return x;}
static float debris_word_float(uint32_t x){float f;memcpy(&f,&x,4);return f;}
static struct ssx3_grid_object *debris_stream_object(struct ssx3_grid_world *w,uint32_t selector)
{
 unsigned category=(unsigned char)selector;size_t index=selector>>8;
 struct ssx3_world_resource_collection *c=category==255?w->shared:category<w->category_count?w->categories[category]:NULL;
 return c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
}
int ssx3_grid_boost_write_stream(const struct ssx3_grid_disabled_actor *a,void *data,size_t size,size_t *written)
{
 if(!a||!data||!written||!a->actor.bound||a->actor.source_class!=8||a->actor.kind!=SSX3_GRID_ACTOR_DISABLED)return EINVAL;
 *written=0;if(size<64)return EINVAL;if(a->boost_failure)return a->boost_failure;
 if(!a->object||!a->boost_process||!a->boost_process->gameplay||!a->boost_process->gameplay->world)return ENODATA;
 struct ssx3_grid_world *w=&a->boost_process->gameplay->world->parent.grid.world;
 uint32_t selector=a->object->draw.lighting_subject.handle;
 struct ssx3_gameplay_actor_registry *registry=a->boost_process->gameplay->actor_registry;
 struct ssx3_grid_dynamic_object_pool *pool=registry?registry->services.object_pool:NULL;
 struct ssx3_grid_object *resolved=pool&&(unsigned char)selector==pool->category?ssx3_grid_dynamic_object_find(pool,selector):debris_stream_object(w,selector);
 if(w->closing||resolved!=a->object||a->object->actor!=&a->actor)return ENODATA;
 unsigned char *b=data;debris_write32(b,8u|((uint32_t)a->actor.source_flags<<16));debris_write32(b+4,a->actor.source_id);
 debris_write32(b+8,selector);debris_write32(b+12,a->object->draw.lighting_subject.flags);
 for(unsigned i=0;i<4;i++)debris_write32(b+16+4*i,debris_float_word(a->boost_direction[i]));
 debris_write32(b+32,debris_float_word(a->boost_speed));debris_write32(b+36,debris_float_word(a->boost_strength));
 debris_write32(b+40,(uint32_t)a->boost_duration);debris_write32(b+44,(uint32_t)a->boost_remaining);debris_write32(b+48,(uint32_t)a->boost_mode);
 for(unsigned i=0;i<3;i++)debris_write32(b+52+4*i,a->boost_tail_44[i]);*written=64;return 0;
}
int ssx3_grid_boost_restore_stream(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,const void *data,size_t size,size_t *consumed)
{
 if(!out||*out||!s||!s->world||!s->actors||!s->actors->changes||!s->process||!s->render||!s->script||!data||!consumed)return EINVAL;
 *consumed=0;if(size<64)return ENODATA;
 if(s->world->closing||s->world->world!=s->render||!s->process->gameplay||!s->process->gameplay->world||&s->process->gameplay->world->parent.grid.world!=s->world)return ENODATA;
 const unsigned char *b=data;uint32_t type=debris_read32(b),id=debris_read32(b+4),selector=debris_read32(b+8),flags=debris_read32(b+12);
 if((type&0xffffu)!=8)return EINVAL;struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,selector);
 if(!object)return ENODEV;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 int e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}a->object=object;
 e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,8,id);if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;
 a->actor.source_flags=(uint16_t)(type>>16);object->actor=&a->actor;
 uint32_t old=object->draw.lighting_subject.flags;object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);object->spatial.kind=object->draw.lighting_subject.flags;
 a->boost_process=s->process;a->boost_render=s->render;
 for(unsigned i=0;i<4;i++)a->boost_direction[i]=debris_word_float(debris_read32(b+16+4*i));
 a->boost_speed=debris_word_float(debris_read32(b+32));a->boost_strength=debris_word_float(debris_read32(b+36));
 uint32_t x=debris_read32(b+40);memcpy(&a->boost_duration,&x,4);x=debris_read32(b+44);memcpy(&a->boost_remaining,&x,4);x=debris_read32(b+48);memcpy(&a->boost_mode,&x,4);
 for(unsigned i=0;i<3;i++)a->boost_tail_44[i]=debris_read32(b+52+4*i);*out=a;*consumed=64;return 0;
}
static int disabled_write_stream(const struct ssx3_grid_disabled_actor *a,void *data,size_t size,size_t *written,unsigned cls)
{
 if(!a||!data||!written||!a->actor.bound||a->actor.source_class!=cls||a->actor.kind!=SSX3_GRID_ACTOR_DISABLED)return EINVAL;*written=0;
 size_t needed=cls==7?24:16;if(size<needed)return EINVAL;
 if(!a->object||a->actor.object!=a->object||a->object->actor!=&a->actor||a->object->retired)return ENODATA;
 if(cls==7&&!a->script)return ENODATA;
 unsigned char *b=data;debris_write32(b,cls|((uint32_t)a->actor.source_flags<<16));debris_write32(b+4,a->actor.source_id);
 debris_write32(b+8,a->object->draw.lighting_subject.handle);debris_write32(b+12,a->object->draw.lighting_subject.flags);
 if(cls==7){debris_write32(b+16,(uint32_t)a->counter);debris_write32(b+20,a->counter_mask);}
 *written=needed;return 0;
}
static int disabled_restore_stream(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,
 unsigned bucket,const void *data,size_t size,size_t *consumed,unsigned cls)
{
 if(!out||*out||!s||!s->world||!s->actors||!s->actors->changes||!data||!consumed||(cls==7&&!s->script))return EINVAL;
 *consumed=0;size_t needed=cls==7?24:16;if(size<needed)return EINVAL;if(bucket!=1||s->world->closing)return EBUSY;
 const unsigned char *b=data;uint32_t type=debris_read32(b),id=debris_read32(b+4),selector=debris_read32(b+8),flags=debris_read32(b+12);
 if((type&0xffffu)!=cls)return EINVAL;struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,selector);
 if(!object)return ENODEV;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 if(cls==7){int e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;}
 if(!ssx3_grid_object_query_retain(object)){ssx3_scene_spatial_lifetime_release(&a->lifetime);return EBUSY;}a->object=object;
 int e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,cls,id);if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;
 a->actor.bound=1;a->actor.source_flags=(unsigned short)(type>>16);object->actor=&a->actor;
 uint32_t old=object->draw.lighting_subject.flags;object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);
 object->spatial.kind=object->draw.lighting_subject.flags;
 if(cls==7){uint32_t value=debris_read32(b+16);memcpy(&a->counter,&value,4);a->counter_mask=debris_read32(b+20);}
 *out=a;*consumed=needed;return 0;
}
int ssx3_grid_class16_write_stream(const struct ssx3_grid_disabled_actor *a,void *data,size_t size,size_t *written)
{return disabled_write_stream(a,data,size,written,16);}
int ssx3_grid_class16_restore_stream(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,
 unsigned bucket,const void *data,size_t size,size_t *consumed)
{return disabled_restore_stream(out,s,bucket,data,size,consumed,16);}
int ssx3_grid_counter_write_stream(const struct ssx3_grid_disabled_actor *a,void *data,size_t size,size_t *written)
{return disabled_write_stream(a,data,size,written,7);}
int ssx3_grid_counter_restore_stream(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,
 unsigned bucket,const void *data,size_t size,size_t *consumed)
{return disabled_restore_stream(out,s,bucket,data,size,consumed,7);}
int ssx3_grid_class19_write_stream(const struct ssx3_grid_disabled_actor *a,void *data,size_t size,size_t *written)
{return disabled_write_stream(a,data,size,written,19);}
int ssx3_grid_class19_restore_stream(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,
 unsigned bucket,const void *data,size_t size,size_t *consumed)
{return disabled_restore_stream(out,s,bucket,data,size,consumed,19);}
int ssx3_grid_surface_actor_write_stream(const struct ssx3_grid_disabled_actor *a,void *data,size_t size,size_t *written)
{
 if(!a||!data||!written||!a->actor.bound||a->actor.source_class!=10)return EINVAL;*written=0;
 if(size<16)return EINVAL;if(a->surface_failure)return a->surface_failure;
 if(!a->object||!a->surface_manager||!a->surface_manager->parent||!a->surface_manager->parent->world)return ENODATA;
 struct ssx3_grid_world *w=&a->surface_manager->parent->world->parent.grid.world;
 uint32_t selector=a->object->draw.lighting_subject.handle;
 struct ssx3_gameplay_actor_registry *registry=a->surface_manager->parent->actor_registry;
 struct ssx3_grid_dynamic_object_pool *pool=registry?registry->services.object_pool:NULL;
 struct ssx3_grid_object *resolved=pool&&(unsigned char)selector==pool->category?ssx3_grid_dynamic_object_find(pool,selector):debris_stream_object(w,selector);
 if(w->closing||resolved!=a->object||a->actor.object!=a->object||a->object->actor!=&a->actor||a->object->retired)return ENODATA;
 unsigned char *b=data;debris_write32(b,10u|((uint32_t)a->actor.source_flags<<16));debris_write32(b+4,a->actor.source_id);
 debris_write32(b+8,selector);debris_write32(b+12,a->object->draw.lighting_subject.flags);*written=16;return 0;
}
int ssx3_grid_surface_actor_restore_stream(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,
 unsigned bucket,const void *data,size_t size,size_t *consumed)
{
 if(!out||*out||!s||!s->world||!s->actors||!s->actors->changes||!s->process||!s->render||!s->script||!data||!consumed)return EINVAL;
 *consumed=0;if(size<16)return EINVAL;
 if(s->world->closing||s->world->world!=s->render||!s->process->gameplay||!s->process->gameplay->world||
    &s->process->gameplay->world->parent.grid.world!=s->world)return ENODATA;
 struct ssx3_surface_effect_manager *m=s->process->gameplay->surface_effects;
 if(!m||m->process!=s->process||m->parent!=s->process->gameplay||m->render!=s->render)return ENODATA;
 if(m->retiring||m->snapshot_active||m->actor_borrowers==SIZE_MAX)return EBUSY;
 const unsigned char *b=data;uint32_t type=debris_read32(b),id=debris_read32(b+4),selector=debris_read32(b+8),flags=debris_read32(b+12);
 if((type&0xffffu)!=10)return EINVAL;struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,selector);
 if(!object)return ENODEV;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 int e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}a->object=object;
 e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,10,id);if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;
 a->actor.bound=1;a->actor.source_flags=(unsigned short)(type>>16);object->actor=&a->actor;
 uint32_t old=object->draw.lighting_subject.flags;object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);
 object->spatial.kind=object->draw.lighting_subject.flags;a->surface_manager=m;++m->actor_borrowers;
 for(unsigned i=0;i<15&&!a->surface_member_owned;i++)for(size_t j=0;j<m->entries[i].object_count;j++)
  if(m->entries[i].objects[j]==object){a->surface_member_owned=1;break;}
 *out=a;*consumed=16;return 0;
}
int ssx3_grid_debris_actor_write_stream(const struct ssx3_grid_disabled_actor *a,void *data,size_t size,size_t *written)
{
 if(!a||!data||!written||!a->actor.bound||a->actor.source_class!=11)return EINVAL;*written=0;
 if(a->debris_failure)return a->debris_failure;if(size<28)return EINVAL;
 if(!a->object||!a->boost_process||!a->boost_process->gameplay||!a->boost_process->gameplay->world)return ENODATA;
 struct ssx3_grid_world *w=&a->boost_process->gameplay->world->parent.grid.world;
 uint32_t selector=a->object->draw.lighting_subject.handle;
 struct ssx3_gameplay_actor_registry *registry=a->boost_process->gameplay->actor_registry;
 struct ssx3_grid_dynamic_object_pool *pool=registry?registry->services.object_pool:NULL;
 if(w->closing||ssx3_grid_replay_object(w,pool,selector)!=a->object)return ENODATA;
 unsigned char *b=data;debris_write32(b,11u|((uint32_t)a->actor.source_flags<<16));debris_write32(b+4,a->actor.source_id);
 debris_write32(b+8,selector);debris_write32(b+12,a->object->draw.lighting_subject.flags);
 debris_write32(b+16,debris_float_word(a->debris_remaining));debris_write32(b+20,debris_float_word(a->debris_angular_step));
 debris_write32(b+24,debris_float_word(a->debris_alpha_limit));*written=28;return 0;
}
int ssx3_grid_debris_actor_restore_stream(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,
 unsigned bucket,const void *data,size_t size,size_t *consumed)
{
 if(!out||*out||!s||!s->world||!s->actors||!s->actors->changes||!s->process||!s->render||!s->script||!data||!consumed)return EINVAL;
 *consumed=0;if(size<28)return EINVAL;
 if(s->world->closing||s->world->world!=s->render||!s->process->gameplay||!s->process->gameplay->world||
 &s->process->gameplay->world->parent.grid.world!=s->world)return ENODATA;
 const unsigned char *b=data;uint32_t type=debris_read32(b),id=debris_read32(b+4),selector=debris_read32(b+8),flags=debris_read32(b+12);
 if((type&0xffffu)!=11)return EINVAL;struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,selector);
 if(!object)return ENODEV;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 int e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}a->object=object;
 e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,11,id);if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;
 a->actor.bound=1;a->actor.source_flags=(unsigned short)(type>>16);object->actor=&a->actor;
 uint32_t old=object->draw.lighting_subject.flags;object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);
 object->spatial.kind=object->draw.lighting_subject.flags;
 a->boost_process=s->process;a->boost_render=s->render;a->debris_render=s->render;
 a->debris_remaining=-1.0f;a->debris_angular_step=debris_word_float(debris_read32(b+20));a->debris_alpha_limit=debris_word_float(debris_read32(b+24));
 *out=a;*consumed=28;return 0;
}

static void fade_replay_scalar(unsigned char *p,const void *value)
{uint32_t bits;memcpy(&bits,value,4);debris_write32(p,bits);}
static void fade_replay_read_scalar(void *out,const unsigned char *p)
{uint32_t bits=debris_read32(p);memcpy(out,&bits,4);}
int ssx3_grid_fade_replay_write(const struct ssx3_grid_disabled_actor *a,struct ssx3_replay_frame *f)
{
 if(!a||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!a->actor.bound||a->actor.kind!=SSX3_GRID_ACTOR_DISABLED||a->actor.source_class!=22)return EINVAL;
 if(a->fade_failure)return a->fade_failure;if(a->fade_previous||a->fade_previous_lifetime)return EBUSY;
 if(!a->object||a->actor.object!=a->object||a->object->actor!=&a->actor||a->object->retired||!a->object->model||!a->boost_process||!a->boost_render)return ENODATA;
 if(!a->boost_process->gameplay||!a->boost_process->gameplay->world)return ENODATA;
 const struct ssx3_grid_world *world=&a->boost_process->gameplay->world->parent.grid.world;
 if(world->closing||world->world!=a->boost_render)return EBUSY;
 const struct ssx3_patch_model *model=&a->object->model->model;
 if(model->part_count<0||(size_t)model->part_count>model->part_capacity||(!model->parts&&model->part_count))return EINVAL;
 if(a->fade_part_count!=(size_t)model->part_count||(a->fade_part_count&&!a->fade_parts))return ENODATA;
 if(a->fade_part_count>(UINT32_MAX-44u)/64u)return EOVERFLOW;
 unsigned char header[44],part[64];debris_write32(header,22u|((uint32_t)a->actor.source_flags<<16));debris_write32(header+4,a->actor.source_id);
 debris_write32(header+8,a->object->draw.lighting_subject.handle);debris_write32(header+12,a->object->draw.lighting_subject.flags);
 fade_replay_scalar(header+16,&a->fade_target);fade_replay_scalar(header+20,&a->fade_mode);
 fade_replay_scalar(header+24,&a->fade_alpha);fade_replay_scalar(header+28,&a->fade_delta);
 fade_replay_scalar(header+32,&a->fade_phase);fade_replay_scalar(header+36,&a->fade_angular_step);
 debris_write32(header+40,(uint32_t)a->fade_part_count);
 int e=ssx3_replay_frame_write(f,header,sizeof header);if(e)return e;
 for(size_t i=0;i<a->fade_part_count;i++){
  for(unsigned j=0;j<16;j++)fade_replay_scalar(part+4*j,&a->fade_parts[i][j]);
  e=ssx3_replay_frame_write(f,part,sizeof part);if(e)return e;
 }
 return 0;
}
static int restore_xbox_fade(const struct ssx3_grid_script_actor_services *s,struct ssx3_replay_frame *f)
{
 unsigned char header[16];int e=ssx3_replay_frame_read(f,header,sizeof header);if(e)return e;
 uint32_t type=debris_read32(header);if((type&65535u)!=22)return EILSEQ;
 uint32_t handle=debris_read32(header+8);if(handle==UINT32_MAX)return ENODATA;
 struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,handle);
 if(!object)return ENODATA;
 if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 struct ssx3_grid_actor actor={.source_class=22,.source_flags=(uint16_t)(type>>16),.source_id=debris_read32(header+4),
  .object=object,.kind=SSX3_GRID_ACTOR_DISABLED,.bound=1};
 uint32_t old=object->draw.lighting_subject.flags,saved=debris_read32(header+12);
 object->actor=&actor;
 object->draw.lighting_subject.flags=old^((saved^old)&0xfcffu);
 ssx3_grid_actor_destroy_binding(&actor);
 return 0;
}
int ssx3_grid_fade_replay_restore(struct ssx3_grid_disabled_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f)
{
 if(!out||*out||!s||!s->world||!s->actors||!s->actors->changes||!s->process||!s->render||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(bucket!=1||s->world->closing)return EBUSY;
 if(s->world->world!=s->render||!s->process->gameplay||!s->process->gameplay->world||&s->process->gameplay->world->parent.grid.world!=s->world)return ENODATA;
 if(f->xbox_fade_records)return restore_xbox_fade(s,f);
 unsigned char header[44],part[64];int e=ssx3_replay_frame_read(f,header,sizeof header);if(e)return e;
 uint32_t type=debris_read32(header);if((type&0xffffu)!=22)return EINVAL;
 struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,debris_read32(header+8));
 if(!object||!object->model)return ENODATA;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 const struct ssx3_patch_model *model=&object->model->model;uint32_t count=debris_read32(header+40);
 if(model->part_count<0||(size_t)model->part_count>model->part_capacity||(!model->parts&&model->part_count))return EINVAL;
 if(count!=(uint32_t)model->part_count)return ENODATA;
 if(count>(UINT32_MAX-44u)/64u||(size_t)count>SIZE_MAX/sizeof(float[16]))return EOVERFLOW;
 struct ssx3_grid_disabled_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 a->fade_part_count=count;a->fade_parts=count?calloc((size_t)count,sizeof *a->fade_parts):NULL;
 if(count&&!a->fade_parts){ssx3_scene_spatial_lifetime_release(&a->lifetime);return ENOMEM;}
 for(uint32_t i=0;i<count;i++){
  e=ssx3_replay_frame_read(f,part,sizeof part);if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
  for(unsigned j=0;j<16;j++)fade_replay_read_scalar(&a->fade_parts[i][j],part+4*j);
 }
 if(!ssx3_grid_object_query_retain(object)){ssx3_scene_spatial_lifetime_release(&a->lifetime);return EBUSY;}a->object=object;
 e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,22,debris_read32(header+4));if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.kind=SSX3_GRID_ACTOR_DISABLED;a->actor.disabled=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;
 a->actor.source_flags=(unsigned short)(type>>16);object->actor=&a->actor;
 uint32_t old=object->draw.lighting_subject.flags,flags=debris_read32(header+12);
 object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);object->spatial.kind=object->draw.lighting_subject.flags;
 a->boost_process=s->process;a->boost_render=s->render;
 fade_replay_read_scalar(&a->fade_target,header+16);fade_replay_read_scalar(&a->fade_mode,header+20);
 fade_replay_read_scalar(&a->fade_alpha,header+24);fade_replay_read_scalar(&a->fade_delta,header+28);
 fade_replay_read_scalar(&a->fade_phase,header+32);fade_replay_read_scalar(&a->fade_angular_step,header+36);
 *out=a;return 0;
}
