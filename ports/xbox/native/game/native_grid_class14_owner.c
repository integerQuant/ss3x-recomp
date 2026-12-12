#include "native_grid_actor_timing.h"
#include "native_grid_class14_owner.h"
#include "native_player_step_time.h"
#include "native_grid_class14_transform.h"
#include "native_grid_class4_controller.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_spline_instance.h"
#include "native_grid_actor_process.h"
#include "native_grid_class4_activation.h"
#include "native_grid_script_actor_ops.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_game_process_context.h"
#include "native_wscript_process.h"
#include "native_scene_light_region.h"
#include "native_renderer_numeric.h"
#include "native_replay_frames.h"
#include "native_grid_replay_object.h"
#include "native_grid_basic_replay.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_grid_class4_controller_transform(struct ssx3_grid_class4_controller *,const float **);
int ssx3_grid_class4_controller_update(struct ssx3_grid_class4_controller *,int *);
int ssx3_grid_class4_controller_after_update(struct ssx3_grid_class4_controller *,int *);
int ssx3_grid_class4_controller_bounds(struct ssx3_grid_class4_controller *,const struct ssx3_scene_spatial_box **);
int ssx3_grid_class4_controller_close(struct ssx3_grid_class4_controller **);
int ssx3_grid_controller_spatial(struct ssx3_grid_actor *,struct ssx3_grid_class4_controller *,const float [16]);
int ssx3_grid_controller_restore(struct ssx3_grid_actor *,struct ssx3_grid_class4_controller *);
int ssx3_wscript_object_exit(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
int ssx3_wscript_object_controller_finish(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
static int root_transform(struct ssx3_grid_class14_actor *a,const float **root)
{
 *root=a->object->draw.lighting_subject.transform;
 if(a->attachments&&a->attachments->controller)return ssx3_grid_class4_controller_transform(a->attachments->controller,root);
 return 0;
}
/* 1DE040: an empty attachment container returns NULL, not +74. */
int ssx3_grid_class14_bounds(struct ssx3_grid_class14_actor *a,const struct ssx3_scene_spatial_box **box)
{
 if(!a||!box)return EINVAL;
 if(a->retiring)return EBUSY;
 if(!a->attachments){*box=a->has_bounds?&a->bounds:NULL;return 0;}
 if(!a->attachments->controller){*box=NULL;return 0;}
 return ssx3_grid_class4_controller_bounds(a->attachments->controller,box);
}
static void destroy(void *owner)
{
 struct ssx3_grid_class14_actor *a=owner;
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 if(a->object)ssx3_grid_object_query_release(a->object);
 if(a->script)ssx3_wscript_actor_release(a->script);
 free(a->parts);free(a);
}
int ssx3_grid_class14_open(struct ssx3_grid_class14_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_class14_parameters *p)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->scene||!s->process||!s->script||!s->render||
  !object||!object->model||object->actor||!p)return EINVAL;
 const struct ssx3_patch_model *m=&object->model->model;
 if(m->part_count<0||(size_t)m->part_count>m->part_capacity||(!m->parts&&m->part_count))return EINVAL;
 struct ssx3_grid_class14_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.destroy=destroy;a->lifetime.owner=a;
 int e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}
 a->object=object;a->scene=s->scene;a->process=s->process;a->render=s->render;*out=a;
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,14);if(e)goto fail;
 a->actor.lifetime=&a->lifetime;a->actor.kind=SSX3_GRID_ACTOR_CLASS14;a->actor.class14=a;
 a->actor.object=object;a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){
  e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;
 }
 a->motion.stiffness_28=p->value[0];a->motion.damping_2c=p->value[1];
 a->motion.force_scale_30=p->value[4];a->motion.angular_stiffness_34=p->value[2];a->motion.angular_damping_38=p->value[3];
 a->motion.torque_scale_3c=ssx3_native_original_mul_f32(p->value[5],0x1.0c6f7ap-20f);
 a->motion.rest_48=a->motion.position_4c=object->draw.lighting_subject.transform[14];
 a->bounds=object->box;a->bounds.minimum[3]=a->bounds.maximum[3]=1.0f;a->extent=ssx3_grid_object_extent(object);a->has_bounds=1;
 a->part_count=(size_t)m->part_count;if(a->part_count){a->parts=calloc(a->part_count,sizeof *a->parts);if(!a->parts){e=ENOMEM;goto fail;}}
 a->actor.source_flags|=1u;uint32_t f=(object->draw.lighting_subject.flags&~2u)|4u;
 object->draw.lighting_subject.flags=f;object->spatial.kind=f;return 0;
 fail:*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
int ssx3_grid_class14_refresh(struct ssx3_grid_class14_actor *a)
{
 if(!a||!a->object)return EINVAL;
 if(a->retiring)return EBUSY;
 const float *root;int e=root_transform(a,&root);if(e)return e;if(!root)return ENODATA;
 e=ssx3_grid_class14_compose(a->object,&a->motion,root,a->parts,a->part_count);if(e)return e;
 a->actor.source_flags&=(unsigned short)~1u;return 0;
}
int ssx3_grid_class14_part_transform(struct ssx3_grid_class14_actor *a,int32_t part,float out[16])
{
 if(!a||!a->object||!out)return EINVAL;
 if(a->retiring)return EBUSY;
 if(part==-1){const float *root;int e=root_transform(a,&root);if(e)return e;if(!root)return ENODATA;memcpy(out,root,16*sizeof(float));return 0;}
 if(part<0||(size_t)part>=a->part_count)return ERANGE;
 if(a->actor.source_flags&1u){int e=ssx3_grid_class14_refresh(a);if(e)return e;}
 memcpy(out,a->parts[part],16*sizeof(float));return 0;
}
/* 1DC9B0 with real controller, derived +38 and spline ordering. */
static int class14_frame(struct ssx3_grid_class14_actor *a,int effects_only)
{
 if(!a||!a->actor.bound||!a->process)return EINVAL;
 if(a->retiring)return EBUSY;
 if(a->update_failure)return a->update_failure;
 if(!effects_only&&a->actor.contact_rate&&a->actor.contact_rate!=60)return EBUSY;
 if(a->controller_error)return a->controller_error;if(a->pending_controller)return EBUSY;
 if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
 if(a->countdown>0)--a->countdown;
 int e=0;struct ssx3_grid_class4_controller *controller=a->attachments?a->attachments->controller:NULL;
 if(controller){int32_t count;memcpy(&count,&controller->activation_count,4);
  if(controller->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&count<=0){int handled=0;e=ssx3_wscript_object_exit(a->script,a->object,&handled);if(e||!a->actor.bound||!a->object)goto done;
   if(!handled){struct ssx3_grid_class14_actor *owner=a;e=ssx3_grid_class14_close(&owner);goto done;}}
  controller=a->attachments?a->attachments->controller:NULL;
  if(controller){int changed=0;e=effects_only?ssx3_grid_class4_controller_update_effects(controller,&changed):ssx3_grid_class4_controller_update(controller,&changed);if(e)goto done;
   if(changed)a->actor.source_flags|=1u;}}
 e=ssx3_grid_attachment_preframe(a->attachments);if(e||!a->actor.bound||!a->object)goto done;
 controller=a->attachments?a->attachments->controller:NULL;
 if(!effects_only){int32_t frequency;e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)goto done;
  ssx3_grid_class14_integrate(&a->motion,frequency);a->actor.contact_rate=0;a->actor.source_flags|=1u;}
 if(a->attachments){
  const struct ssx3_scene_spatial_box *box=NULL;
  if(controller){e=ssx3_grid_class4_controller_bounds(controller,&box);if(e)goto done;}
  e=ssx3_grid_particle_frame(a->attachments);if(e)goto done;
  for(struct ssx3_grid_spline_instance *s=a->attachments->splines;s;s=s->next){
   e=ssx3_grid_spline_instance_update(s,box);if(e)goto done;}
  if(controller){int finish=0;e=ssx3_grid_class4_controller_after_update(controller,&finish);if(e)goto done;
   if(finish){int handled=0;e=ssx3_wscript_object_controller_finish(a->script,a->object,&handled);
    if(!e&&!handled){struct ssx3_grid_class14_actor *owner=a;e=ssx3_grid_class14_close(&owner);}goto done;}}}
 done:if(e)a->update_failure=e;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
/* 1DD870 with the actor's real +74 spatial record. */
int ssx3_grid_class14_frame(struct ssx3_grid_class14_actor *a){return class14_frame(a,0);}
int ssx3_grid_class14_frame_effects(struct ssx3_grid_class14_actor *a){return class14_frame(a,1);}
int ssx3_grid_class14_spatial(struct ssx3_grid_class14_actor *a)
{
 if(!a||!a->object||!a->scene||a->detached||!a->object->registered)return EINVAL;
 if(a->retiring)return EBUSY;
 if(a->update_failure)return a->update_failure;
 const float *root;int e=root_transform(a,&root);if(e){a->update_failure=e;return e;}if(!root){a->update_failure=ENODATA;return ENODATA;}
 if(!a->has_bounds){struct ssx3_grid_class4_controller *c=a->attachments?a->attachments->controller:NULL;
  if(!c)return 0;a->restored=0;e=ssx3_grid_controller_spatial(&a->actor,c,root);
  if(e){a->update_failure=e;return e;}return 0;}
 struct ssx3_scene_spatial_box old=a->bounds;
 __m128 radius=_mm_set_ps(0,a->extent,a->extent,a->extent),origin=_mm_loadu_ps(root+12);
 _mm_storeu_ps(a->bounds.minimum,_mm_sub_ps(origin,radius));_mm_storeu_ps(a->bounds.maximum,_mm_add_ps(origin,radius));
 int removed=0;++a->scene->revision;
 if(!ssx3_scene_spatial_move(a->scene->roots,&a->object->spatial,0,&old,&a->bounds,&removed)){
  if(removed){a->object->registered=0;a->detached=1;}else a->bounds=old;a->update_failure=EIO;return EIO;
 }
 a->restored=0;
 return 0;
}
int ssx3_grid_class14_frame_time(struct ssx3_grid_class14_actor *a,const struct ssx3_player_step_time *time)
{
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 if(!a||!a->actor.bound||!a->process)return EINVAL;
 if(a->retiring)return EBUSY;if(a->update_failure)return a->update_failure;
 if(time->rate==90&&(!a->actor.process||a->actor.process->physics_rate!=90||!a->actor.process->physics_running))return EBUSY;
 if(a->actor.contact_rate&&a->actor.contact_rate!=time->rate)return EBUSY;
 if(a->controller_error)return a->controller_error;if(a->pending_controller)return EBUSY;
 if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
 e=ssx3_grid_class14_integrate_time(&a->motion,time);
 if(!e){a->actor.contact_rate=0;a->actor.source_flags|=1u;e=ssx3_grid_class14_spatial(a);}
 if(e)a->update_failure=e;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
int ssx3_grid_class14_restore_spatial(struct ssx3_grid_class14_actor *a)
{
 if(!a||!a->object||!a->scene)return EINVAL;
 if(a->restored)return 0;
 if(!a->has_bounds){struct ssx3_grid_class4_controller *c=a->attachments?a->attachments->controller:NULL;
  if(c){int e=ssx3_grid_controller_restore(&a->actor,c);if(e)return e;}
  a->restored=1;return 0;}
 if(a->detached){struct ssx3_scene_spatial_box original=a->object->box;
  original.minimum[3]=original.maximum[3]=1.0f;
  if(!ssx3_scene_spatial_insert(a->scene->roots,&a->object->spatial,0,&original))return ENOMEM;
  a->object->registered=1;a->detached=0;a->bounds=original;++a->scene->revision;
 }
 if(!a->object->registered)return EINVAL;
 if(a->object&&a->object->registered){struct ssx3_scene_spatial_box old=a->bounds,next=a->object->box;
  next.minimum[3]=next.maximum[3]=1.0f;int removed=0;++a->scene->revision;
  if(!ssx3_scene_spatial_move(a->scene->roots,&a->object->spatial,0,&old,&next,&removed)){
   if(removed){a->object->registered=0;a->detached=1;}return EIO;}
  a->bounds=next;
 }
 a->has_bounds=0;a->restored=1;return 0;
}
int ssx3_grid_class14_close(struct ssx3_grid_class14_actor **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_grid_class14_actor *a=*slot;a->actor.retire_pending=0;int admission=ssx3_grid_actor_retire_admit(&a->actor);if(admission)return admission;
 a->retiring=1;
 int e=ssx3_grid_class14_restore_spatial(a);if(e)return e;
 if(a->attachments)ssx3_grid_attachment_close_extra(a->attachments);
 if(a->pending_controller){if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->pending_controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->pending_controller->retire_cleanup_error;e=ssx3_grid_class4_controller_close(&a->pending_controller);if(e){a->actor.retire_pending=a->pending_controller->retire_pending;if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->pending_controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->pending_controller->retire_cleanup_error;return e;}}
 if(a->attachments){if(a->attachments->controller){if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->attachments->controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->attachments->controller->retire_cleanup_error;
   e=ssx3_grid_class4_controller_close(&a->attachments->controller);if(e){a->actor.retire_pending=a->attachments->controller->retire_pending;if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->attachments->controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->attachments->controller->retire_cleanup_error;return e;}}
  ssx3_grid_particle_close(a->attachments);
  while(a->attachments->splines){struct ssx3_grid_spline_instance *current=a->attachments->splines,*next=current->next;
   int e=ssx3_grid_spline_instance_close(&current);if(e)return e;a->attachments->splines=next;}
  free(a->attachments);a->attachments=NULL;
 }
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 struct ssx3_grid_object *object=a->object;a->object=NULL;ssx3_grid_object_query_release(object);
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return 0;
}
int ssx3_grid_script_create_class14(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_class14_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;struct ssx3_grid_object *object=current;
 if(p->target!=-1){uint32_t selector;memcpy(&selector,&p->target,4);unsigned category=(unsigned char)selector;size_t index=selector>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:
   category<s->world->category_count?s->world->categories[category]:NULL;
  object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;}
 if(!object)return 0;
 if(object->actor){struct ssx3_grid_actor *old=object->actor;
  if(old->kind==SSX3_GRID_ACTOR_CLASS14&&old->class14&&old->class14->retiring)return EBUSY;
  if(old->source_class==6||old->source_class==9||old->source_class==22||old->source_class==14)return 0;
  int e=ssx3_grid_actor_retire(old);if(e)return e;}
 struct ssx3_grid_class14_actor *a=NULL;return ssx3_grid_class14_open(&a,s,object,p);
}

static void class14_word(unsigned char *p,uint32_t value)
{p[0]=(unsigned char)value;p[1]=(unsigned char)(value>>8);p[2]=(unsigned char)(value>>16);p[3]=(unsigned char)(value>>24);}
static uint32_t class14_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void class14_scalar(unsigned char *p,const void *value)
{uint32_t bits;memcpy(&bits,value,4);class14_word(p,bits);}
static void class14_read_scalar(void *out,const unsigned char *p)
{uint32_t bits=class14_read_word(p);memcpy(out,&bits,4);}
int ssx3_grid_class14_replay_write(const struct ssx3_grid_class14_actor *a,const struct ssx3_grid_world *world,struct ssx3_replay_frame *f)
{
 if(!a||!world||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!a->actor.bound||a->actor.kind!=SSX3_GRID_ACTOR_CLASS14||a->actor.source_class!=14)return EINVAL;
 if(a->actor.process&&a->actor.process->physics_rate&&!ssx3_grid_timing_writing(a->actor.process,f))return EBUSY;
 if(a->retiring||a->detached||a->pending_controller)return EBUSY;
 if(a->controller_error)return a->controller_error;if(a->update_failure)return a->update_failure;
 if(!a->object||a->actor.object!=a->object||a->object->actor!=&a->actor||a->object->retired)return ENODATA;
 unsigned char prefix[26],motion[72]={0},has_bounds=(unsigned char)(a->has_bounds!=0);
 class14_word(prefix,14u|((uint32_t)a->actor.source_flags<<16));class14_word(prefix+4,a->actor.source_id);
 class14_word(prefix+8,a->object->draw.lighting_subject.handle);class14_word(prefix+12,a->object->draw.lighting_subject.flags);
 class14_scalar(prefix+16,&a->countdown);class14_scalar(prefix+20,&a->actor.draw_blend);prefix[24]=a->source_suppress_draw;prefix[25]=a->attachments!=NULL;
 const struct ssx3_grid_class14_motion *m=&a->motion;
 const void *fields[18]={&m->stiffness_28,&m->damping_2c,&m->force_scale_30,&m->angular_stiffness_34,&m->angular_damping_38,&m->torque_scale_3c,
  &m->force_40,&m->velocity_44,&m->rest_48,&m->position_4c,&m->angle_50,NULL,&m->velocity_58,&m->torque_5c,&m->angle_60,NULL,&m->velocity_68,&m->torque_6c};
 for(unsigned i=0;i<18;i++)if(fields[i])class14_scalar(motion+4*i,fields[i]);
 int e=ssx3_replay_frame_write(f,prefix,sizeof prefix);if(e)return e;
 if(a->attachments){e=ssx3_grid_replay_attachments_write(a->attachments,a->object,world,f);if(e)return e;}
 e=ssx3_replay_frame_write(f,&has_bounds,1);if(e)return e;
 return ssx3_replay_frame_write(f,motion,sizeof motion);
}
static int class14_replay_begin(struct ssx3_grid_class14_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{
 if(!out||*out||!s||!s->world||!s->scene||!s->actors||!s->actors->changes||!s->render||!s->process||!s->script||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(s->world->closing||bucket!=1)return EBUSY;
 unsigned char prefix[26];int e=ssx3_replay_frame_read(f,prefix,sizeof prefix);if(e)return e;
 uint32_t type=class14_read_word(prefix);if((type&0xffffu)!=14)return EINVAL;
 struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,class14_read_word(prefix+8));
 if(!object||!object->model)return ENODATA;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 const struct ssx3_patch_model *model=&object->model->model;
 if(model->part_count<0||(size_t)model->part_count>model->part_capacity||(!model->parts&&model->part_count))return EINVAL;
 struct ssx3_grid_class14_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.destroy=destroy;a->lifetime.owner=a;a->scene=s->scene;a->process=s->process;a->render=s->render;
 e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}a->object=object;
 e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,14,class14_read_word(prefix+4));if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.lifetime=&a->lifetime;a->actor.kind=SSX3_GRID_ACTOR_CLASS14;a->actor.class14=a;a->actor.object=object;a->actor.bound=1;
 a->actor.source_flags=(unsigned short)(type>>16);class14_read_scalar(&a->countdown,prefix+16);class14_read_scalar(&a->actor.draw_blend,prefix+20);a->source_suppress_draw=prefix[24];
 object->actor=&a->actor;uint32_t flags=class14_read_word(prefix+12),old=object->draw.lighting_subject.flags;
 object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);object->spatial.kind=object->draw.lighting_subject.flags;*out=a;
 stage->attached=prefix[25];
 if(stage->attached){e=ssx3_grid_replay_attachments_restore_begin(&a->attachments,&a->pending_controller,&a->actor,object,s,f,&stage->attachments);if(e)return e;}
 return 0;
}
static int class14_replay_finish(struct ssx3_grid_class14_actor *a,const struct ssx3_grid_script_actor_services *s,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{
 unsigned char motion[72],has_bounds;int e;struct ssx3_grid_object *object=a->object;
 const struct ssx3_patch_model *model=&object->model->model;
 if(stage->attached){e=ssx3_grid_replay_attachments_restore_finish(a->attachments,a->object,s,f,&stage->attachments);if(e)return e;}
 a->actor.source_flags|=1u;
 e=ssx3_replay_frame_read(f,&has_bounds,1);if(e)return e;
 if(has_bounds){a->bounds=object->box;a->bounds.minimum[3]=a->bounds.maximum[3]=1.0f;a->extent=ssx3_grid_object_extent(object);a->has_bounds=1;}
 e=ssx3_replay_frame_read(f,motion,sizeof motion);if(e)return e;
 struct ssx3_grid_class14_motion *m=&a->motion;
 void *fields[18]={&m->stiffness_28,&m->damping_2c,&m->force_scale_30,&m->angular_stiffness_34,&m->angular_damping_38,&m->torque_scale_3c,
  &m->force_40,&m->velocity_44,&m->rest_48,&m->position_4c,&m->angle_50,NULL,&m->velocity_58,&m->torque_5c,&m->angle_60,NULL,&m->velocity_68,&m->torque_6c};
 for(unsigned i=0;i<18;i++)if(fields[i])class14_read_scalar(fields[i],motion+4*i);
 a->part_count=(size_t)model->part_count;
 if(a->part_count){if(a->part_count>SIZE_MAX/sizeof *a->parts)return EOVERFLOW;a->parts=calloc(a->part_count,sizeof *a->parts);if(!a->parts)return ENOMEM;}
 a->actor.source_flags|=1u;return 0;
}
int ssx3_grid_class14_replay_restore_begin(struct ssx3_grid_class14_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{
 if(!stage)return EINVAL;if(s&&s->actors&&s->actors->physics_rate)return EBUSY;if(stage->stage)return stage->error?stage->error:EBUSY;stage->stage=1;
 int e=class14_replay_begin(out,s,bucket,f,stage);if(e)return stage->error=e;stage->stage=2;return 0;
}
int ssx3_grid_class14_replay_restore_finish(struct ssx3_grid_class14_actor *a,const struct ssx3_grid_script_actor_services *s,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{
 if(!a||!a->object||!a->object->model||!s||!f||!stage)return EINVAL;if(s->actors&&s->actors->physics_rate)return EBUSY;if(stage->error)return stage->error;if(stage->stage!=2)return EINVAL;stage->stage=3;
 int e=class14_replay_finish(a,s,f,stage);if(e)return stage->error=e;stage->stage=4;return 0;
}
int ssx3_grid_class14_replay_restore(struct ssx3_grid_class14_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f)
{
 struct ssx3_grid_replay_actor_stage stage={0};int e=ssx3_grid_class14_replay_restore_begin(out,s,bucket,f,&stage);if(e)return e;
 return ssx3_grid_class14_replay_restore_finish(*out,s,f,&stage);
}
