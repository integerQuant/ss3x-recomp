#include "grid/objects/child2.h"
#include "grid/objects/class0_owner.h"
#include "replay/grid_basic_replay.h"
#include "replay/grid_replay_object.h"
#include "replay/replay_frames.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "grid/actors/disabled_actor.h"
#include "grid/class4/owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class5_owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/class4/attachments.h"
#include "grid/objects/child3.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/matrix_math.h"
#include "player/presentation/animated_points_producer.h"
#include "grid/class4/controller.h"
#include "grid/motion/spline_instance.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/actors/actor_process.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "services/process/game_process_context.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/world/process.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int ssx3_grid_class4_controller_transform(struct ssx3_grid_class4_controller *,const float **);
int ssx3_grid_class4_controller_close(struct ssx3_grid_class4_controller **);
int ssx3_grid_controller_restore(struct ssx3_grid_actor *,struct ssx3_grid_class4_controller *);
int ssx3_grid_class4_controller_update(struct ssx3_grid_class4_controller *,int *);
int ssx3_grid_class4_controller_after_update(struct ssx3_grid_class4_controller *,int *);
int ssx3_grid_class4_controller_bounds(struct ssx3_grid_class4_controller *,const struct ssx3_scene_spatial_box **);
int ssx3_wscript_object_exit(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
int ssx3_wscript_object_controller_finish(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
int ssx3_grid_controller_open_fixed(struct ssx3_grid_class4_controller **,struct ssx3_grid_class0_actor *,const float [16]);
int ssx3_grid_controller_spatial(struct ssx3_grid_actor *,struct ssx3_grid_class4_controller *,const float [16]);
static void destroy(void *p)
{
 struct ssx3_grid_class0_actor *a=p;ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 if(a->object)ssx3_grid_object_query_release(a->object);if(a->script)ssx3_wscript_actor_release(a->script);free(a);
}
/* 1DC870 compares storage identity, not matrix contents. Only the admitted
 * type-2 controller and its actual owned children can precede replacement. */
static int previous_admit(struct ssx3_grid_actor *old)
{
 if(!old)return 0;if(!old->bound||!old->object||!old->lifetime)return EINVAL;
 struct ssx3_grid_class4_attachments *v=NULL;
 if(old->kind==SSX3_GRID_ACTOR_CLASS4&&old->class4){if(old->class4->controller_error)return old->class4->controller_error;if(old->class4->update_failure)return old->class4->update_failure;v=old->class4->attachments;}
 else if(old->kind==SSX3_GRID_ACTOR_BASIC&&old->basic){if(old->basic->base.controller_error)return old->basic->base.controller_error;if(old->basic->base.update_failure)return old->basic->base.update_failure;v=old->basic->base.attachments;}
 else if(old->kind==SSX3_GRID_ACTOR_CLASS14&&old->class14){if(old->class14->retiring)return EBUSY;if(old->class14->controller_error)return old->class14->controller_error;if(old->class14->update_failure)return old->class14->update_failure;v=old->class14->attachments;}
 else if(old->kind==SSX3_GRID_ACTOR_CLASS0&&old->class0){if(old->class0->retiring)return EBUSY;if(old->class0->init_failure)return old->class0->init_failure;v=old->class0->attachments;}
 else if(old->kind!=SSX3_GRID_ACTOR_CLASS15&&old->kind!=SSX3_GRID_ACTOR_CLASS5&&old->kind!=SSX3_GRID_ACTOR_CLASS9&&
         old->kind!=SSX3_GRID_ACTOR_HIDDEN_PATHS&&old->kind!=SSX3_GRID_ACTOR_FLOAT_RAIL&&
         old->kind!=SSX3_GRID_ACTOR_SPRING_RAIL&&old->kind!=SSX3_GRID_ACTOR_DISABLED)return ENOTSUP;
 return v&&v->controller&&v->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&
  v->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&v->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&v->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&v->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&v->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&v->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER?ENOTSUP:0;
}
static struct ssx3_grid_class4_controller *previous_controller(struct ssx3_grid_actor *old)
{
 struct ssx3_grid_class4_attachments *v=NULL;
 if(!old)return NULL;
 if(old->kind==SSX3_GRID_ACTOR_CLASS4&&old->class4)v=old->class4->attachments;
 else if(old->kind==SSX3_GRID_ACTOR_BASIC&&old->basic)v=old->basic->base.attachments;
 else if(old->kind==SSX3_GRID_ACTOR_CLASS14&&old->class14)v=old->class14->attachments;
 else if(old->kind==SSX3_GRID_ACTOR_CLASS0&&old->class0)v=old->class0->attachments;
 return v?v->controller:NULL;
}
static int retire_previous(struct ssx3_grid_class0_actor *a)
{
 if(!a->previous)return 0;int done=0,e=ssx3_grid_actor_retire_continue(a->previous,&done);
 if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->previous->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->previous->retire_cleanup_error;
 if(!done){a->actor.retire_pending=a->previous->retire_pending;return e?e:EBUSY;}
 if(e&&!a->retire_error)a->retire_error=e;a->previous=NULL;ssx3_scene_spatial_lifetime_release(a->previous_lifetime);a->previous_lifetime=NULL;return e;
}
int ssx3_grid_class0_open(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_class0_parameters *p)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->scene||!s->process||!s->script||!s->render||!object||!p)return EINVAL;
 struct ssx3_grid_actor *old=object->actor;if(old&&old->object!=object)return ENOTSUP;
 int e=previous_admit(old);if(e)return e;
 float previous_matrix[16];int nonroot=0;
 struct ssx3_grid_class4_controller *prior=previous_controller(old);
 if(prior){const float *root;e=ssx3_grid_class4_controller_transform(prior,&root);if(e)return e;
  if(root!=object->draw.lighting_subject.transform){memcpy(previous_matrix,root,sizeof previous_matrix);nonroot=1;}}
 int32_t frequency;e=ssx3_native_game_process_frequency(s->process,&frequency);if(e)return e;
 struct ssx3_grid_class0_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}
 a->object=object;a->scene=s->scene;a->process=s->process;a->render=s->render;*out=a;
 if(old){if(!ssx3_scene_spatial_lifetime_retain(old->lifetime)){e=EBUSY;goto fail;}a->previous=old;a->previous_lifetime=old->lifetime;}
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,0);if(e)goto fail;
 a->actor.lifetime=&a->lifetime;a->actor.kind=SSX3_GRID_ACTOR_CLASS0;a->actor.class0=a;a->actor.object=object;a->actor.bound=1;
 a->actor.source_flags|=1u;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;}
 double ticks=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(frequency),p->duration);
 uint32_t timer=ssx3_native_pc24_integer_low_word(ticks);memcpy(&a->timer,&timer,4);a->end_mode=p->end_mode;
 uint32_t prior_flags=object->draw.lighting_subject.flags;
 e=retire_previous(a);if(e){a->init_failure=e;return e;}
 if(nonroot){
  object->draw.lighting_subject.flags=prior_flags;object->spatial.kind=prior_flags;
  a->attachments=calloc(1,sizeof *a->attachments);if(!a->attachments){a->init_failure=ENOMEM;return ENOMEM;}
  e=ssx3_grid_controller_open_fixed(&a->attachments->controller,a,previous_matrix);
  if(e){a->init_failure=e;return e;}
  uint32_t adopted_flags=(object->draw.lighting_subject.flags&~0x20u)|0x40u;
  object->draw.lighting_subject.flags=adopted_flags;object->spatial.kind=adopted_flags;
  a->source_suppress_draw=1; /* 1DC900; 1DCABE is the retained draw consumer. */
  const float *root;e=ssx3_grid_class0_root(a,&root);
  if(!e){a->spatial_restored=0;e=ssx3_grid_controller_spatial(&a->actor,a->attachments->controller,root);}
  if(e){a->init_failure=e;return e;}
 }
 uint32_t flags=object->draw.lighting_subject.flags;
 if(p->flag_mode==0)flags&=~15u;
 else if(p->flag_mode==1)flags=(flags|1u)&~2u,flags|=4u;
 else if((flags&3u)==3u)flags=(flags&~2u)|4u;
 object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;return 0;
 fail:
 if(a->actor.bound){if(object->actor==&a->actor)object->actor=old;
  ssx3_grid_actor_process_detach(&a->actor);a->actor.bound=0;a->actor.object=NULL;}
 if(a->previous_lifetime){ssx3_scene_spatial_lifetime_release(a->previous_lifetime);a->previous=NULL;a->previous_lifetime=NULL;}
 *out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
/* 1DD0E0: class17 owns the same 1DC2C0 attachment base, without the
 * timer/replacement behavior of class0. 157780 has retired any old owner. */
static int common_open(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,int static_collision,int force_draw,unsigned source_class)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->scene||!s->process||!s->script||!s->render||!object||object->actor)return EINVAL;
 struct ssx3_grid_class0_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 int e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}
 a->object=object;a->scene=s->scene;a->process=s->process;a->render=s->render;a->timer=-1;*out=a;
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,source_class);if(e)goto fail;
 a->actor.lifetime=&a->lifetime;a->actor.kind=SSX3_GRID_ACTOR_CLASS0;a->actor.class0=a;a->actor.object=object;a->actor.bound=1;
 a->actor.source_flags|=1u;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;}
 uint32_t flags=object->draw.lighting_subject.flags;
 if(source_class==17&&(force_draw||(flags&3u)==3u))flags=(flags&~2u)|4u;
 if(static_collision)flags=(flags&~0x40u)|0x20u;
 object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;return 0;
 fail:*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
int ssx3_grid_class17_open(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,int static_collision,int force_draw)
{ return common_open(out,s,object,static_collision,force_draw,17); }
static uint32_t class17_read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void class17_write32(unsigned char *p,uint32_t v)
{p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);}
static int class0_replay_write(const struct ssx3_grid_class0_actor *a,struct ssx3_replay_frame *f,unsigned cls)
{
 if(!a||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!a->actor.bound||a->actor.source_class!=cls||(cls!=0&&cls!=13&&cls!=17)||a->actor.kind!=SSX3_GRID_ACTOR_CLASS0)return EINVAL;
 if(a->init_failure)return a->init_failure;if(a->controller_error)return a->controller_error;if(a->update_failure)return a->update_failure;
 if(a->retiring||a->pending_controller||a->previous)return EBUSY;
 if(!a->object||a->actor.object!=a->object||a->object->actor!=&a->actor||!a->process||!a->process->gameplay||!a->process->gameplay->world)return ENODATA;
 unsigned char b[26]={0};class17_write32(b,cls|((uint32_t)a->actor.source_flags<<16));class17_write32(b+4,a->actor.source_id);
 class17_write32(b+8,a->object->draw.lighting_subject.handle);class17_write32(b+12,a->object->draw.lighting_subject.flags);
 uint32_t value;memcpy(&value,&a->countdown,4);class17_write32(b+16,value);memcpy(&value,&a->actor.draw_blend,4);class17_write32(b+20,value);
 b[24]=a->source_suppress_draw;b[25]=a->attachments!=NULL;int e=ssx3_replay_frame_write(f,b,sizeof b);
 if(!e&&a->attachments)e=ssx3_grid_replay_attachments_write(a->attachments,a->object,&a->process->gameplay->world->parent.grid.world,f);
 if(e)fprintf(stderr,"REPLAY_CLASS0_FAILURE class=%u id=%u error=%d bytes=%u attached=%u\n",cls,a->actor.source_id,e,f->bytes,b[25]);return e;
}
static int class0_replay_restore_begin(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f,unsigned cls,struct ssx3_grid_replay_actor_stage *stage)
{
 if(!stage||stage->stage||stage->error)return EINVAL;
 if(!out||*out||!s||!s->world||!s->actors||!s->actors->changes||!s->scene||!s->process||!s->render||!s->script||!f||bucket!=1)return EINVAL;
 if(s->world->closing||s->world->world!=s->render)return EBUSY;
 unsigned char b[26];int e=ssx3_replay_frame_read(f,b,sizeof b);if(e)return e;uint32_t type=class17_read32(b),id=class17_read32(b+4),handle=class17_read32(b+8),flags=class17_read32(b+12);
 if((cls!=0&&cls!=13&&cls!=17)||(type&0xffffu)!=cls)return EINVAL;
 struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,handle);
 if(!object)return ENODEV;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 struct ssx3_grid_class0_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}
 a->object=object;a->scene=s->scene;a->process=s->process;a->render=s->render;a->timer=-1;*out=a;
 e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,cls,id);if(e){*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.lifetime=&a->lifetime;a->actor.kind=SSX3_GRID_ACTOR_CLASS0;a->actor.class0=a;a->actor.object=object;a->actor.bound=1;a->actor.source_flags=(unsigned short)(type>>16);object->actor=&a->actor;
 uint32_t old=object->draw.lighting_subject.flags;object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);object->spatial.kind=object->draw.lighting_subject.flags;
 uint32_t value=class17_read32(b+16);memcpy(&a->countdown,&value,4);value=class17_read32(b+20);memcpy(&a->actor.draw_blend,&value,4);a->source_suppress_draw=b[24];
 stage->stage=1;stage->attached=b[25]!=0;
 if(stage->attached){e=ssx3_grid_replay_attachments_restore_begin(&a->attachments,&a->pending_controller,&a->actor,object,s,f,&stage->attachments);if(e)return stage->error=e;}
 stage->stage=2;return 0;
}

int ssx3_grid_class0_replay_write(const struct ssx3_grid_class0_actor *a,struct ssx3_replay_frame *f)
{
 int e=class0_replay_write(a,f,0);if(e)return e;unsigned char word[4];
 class17_write32(word,(uint32_t)a->timer);e=ssx3_replay_frame_write(f,word,4);if(e)return e;
 class17_write32(word,(uint32_t)a->end_mode);return ssx3_replay_frame_write(f,word,4);
}
int ssx3_grid_class0_replay_restore_begin(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{return class0_replay_restore_begin(out,s,bucket,f,0,stage);}
int ssx3_grid_class13_replay_restore_begin(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{return class0_replay_restore_begin(out,s,bucket,f,13,stage);}
int ssx3_grid_class17_replay_restore_begin(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{return class0_replay_restore_begin(out,s,bucket,f,17,stage);}
int ssx3_grid_class0_replay_restore_finish(struct ssx3_grid_class0_actor *a,const struct ssx3_grid_script_actor_services *s,struct ssx3_replay_frame *f,struct ssx3_grid_replay_actor_stage *stage)
{
 if(!a||!s||!f||!stage)return EINVAL;if(stage->error)return stage->error;if(stage->stage!=2)return EINVAL;stage->stage=3;
 if(stage->attached){int e=ssx3_grid_replay_attachments_restore_finish(a->attachments,a->object,s,f,&stage->attachments);if(e)return stage->error=e;}
 a->actor.source_flags|=1u;
 if(a->actor.source_class==0){unsigned char word[4];uint32_t value;int e=ssx3_replay_frame_read(f,word,4);if(e)return stage->error=e;
  value=class17_read32(word);memcpy(&a->timer,&value,4);e=ssx3_replay_frame_read(f,word,4);if(e)return stage->error=e;
  value=class17_read32(word);memcpy(&a->end_mode,&value,4);}
 stage->stage=4;return 0;
}
int ssx3_grid_class0_replay_restore(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f)
{
 struct ssx3_grid_replay_actor_stage stage={0};int e=ssx3_grid_class0_replay_restore_begin(out,s,bucket,f,&stage);if(e)return e;
 return ssx3_grid_class0_replay_restore_finish(*out,s,f,&stage);
}
int ssx3_grid_class17_replay_write(const struct ssx3_grid_class0_actor *a,struct ssx3_replay_frame *f)
{return class0_replay_write(a,f,17);}
int ssx3_grid_class13_replay_write(const struct ssx3_grid_class0_actor *a,struct ssx3_replay_frame *f)
{return class0_replay_write(a,f,13);}
int ssx3_grid_class17_replay_restore(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f)
{struct ssx3_grid_replay_actor_stage stage={0};int e=ssx3_grid_class17_replay_restore_begin(out,s,bucket,f,&stage);return e?e:ssx3_grid_class0_replay_restore_finish(*out,s,f,&stage);}
int ssx3_grid_class13_replay_restore(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f)
{struct ssx3_grid_replay_actor_stage stage={0};int e=ssx3_grid_class13_replay_restore_begin(out,s,bucket,f,&stage);return e?e:ssx3_grid_class0_replay_restore_finish(*out,s,f,&stage);}

static struct ssx3_grid_class4_attachments *previous_attachments(struct ssx3_grid_actor *old)
{
 if(!old)return NULL;
 if(old->kind==SSX3_GRID_ACTOR_CLASS4&&old->class4)return old->class4->attachments;
 if(old->kind==SSX3_GRID_ACTOR_BASIC&&old->basic)return old->basic->base.attachments;
 if(old->kind==SSX3_GRID_ACTOR_CLASS14&&old->class14)return old->class14->attachments;
 if(old->kind==SSX3_GRID_ACTOR_CLASS0&&old->class0)return old->class0->attachments;
 return NULL;
}
int ssx3_grid_class13_replace(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_particle_emitter_parameters *parameters)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->scene||!s->process||!s->script||!s->render||!object||!parameters)return EINVAL;
 struct ssx3_grid_actor *old=object->actor;if(!old||old->object!=object)return EINVAL;
 int e;if(old->kind==SSX3_GRID_ACTOR_CLASS5&&old->class5){if(!old->bound||!old->lifetime)return EINVAL;
  if(old->class5->retiring)return EBUSY;if(old->class5->failure)return old->class5->failure;}
 else {e=previous_admit(old);if(e)return e;}
 struct ssx3_grid_class4_attachments *prev=previous_attachments(old);
 for(struct ssx3_grid_particle_child *c=prev?prev->particles:NULL;c;c=c->next)
  if(c->source_kind<1||c->source_kind>3||(c->source_kind==2&&!c->track))return ENOTSUP;
 float previous_matrix[16];int nonroot=0;
 struct ssx3_grid_class4_controller *prior=previous_controller(old);
 if(prior){const float *root;e=ssx3_grid_class4_controller_transform(prior,&root);if(e)return e;
  if(root!=object->draw.lighting_subject.transform){memcpy(previous_matrix,root,sizeof previous_matrix);nonroot=1;}}
 struct ssx3_grid_class0_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}
 a->object=object;a->scene=s->scene;a->process=s->process;a->render=s->render;a->timer=-1;*out=a;
 if(!ssx3_scene_spatial_lifetime_retain(old->lifetime)){e=EBUSY;goto fail;}a->previous=old;a->previous_lifetime=old->lifetime;
 if(prev&&prev->particles){a->attachments=calloc(1,sizeof *a->attachments);if(!a->attachments){e=ENOMEM;goto fail;}}
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,13);if(e)goto fail;
 a->actor.lifetime=&a->lifetime;a->actor.kind=SSX3_GRID_ACTOR_CLASS0;a->actor.class0=a;a->actor.object=object;a->actor.bound=1;
 a->actor.source_flags|=1u;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;}
 if(prev&&prev->particles){
  for(struct ssx3_grid_particle_child *c=prev->particles;c;c=c->next)if(c->source_kind==2)ssx3_grid_child2_stop(c);
  a->attachments->particles=prev->particles;prev->particles=NULL;
 }
 uint32_t prior_flags=object->draw.lighting_subject.flags;
 e=retire_previous(a);if(e){a->init_failure=e;return e;}
 if(nonroot){
  object->draw.lighting_subject.flags=prior_flags;object->spatial.kind=prior_flags;
  if(!a->attachments){a->attachments=calloc(1,sizeof *a->attachments);if(!a->attachments){a->init_failure=ENOMEM;return ENOMEM;}}
  e=ssx3_grid_controller_open_fixed(&a->attachments->controller,a,previous_matrix);
  if(e){a->init_failure=e;return e;}
  uint32_t adopted_flags=(object->draw.lighting_subject.flags&~0x20u)|0x40u;
  object->draw.lighting_subject.flags=adopted_flags;object->spatial.kind=adopted_flags;a->source_suppress_draw=1;
  const float *root;e=ssx3_grid_class0_root(a,&root);
  if(!e){a->spatial_restored=0;e=ssx3_grid_controller_spatial(&a->actor,a->attachments->controller,root);}
  if(e){a->init_failure=e;return e;}
 }
 e=ssx3_grid_class0_attach_particle(a,s->process,s->render,parameters);if(e)a->init_failure=e;return e;
 fail:
 if(a->actor.bound){if(object->actor==&a->actor)object->actor=old;
  ssx3_grid_actor_process_detach(&a->actor);a->actor.bound=0;a->actor.object=NULL;}
 if(a->previous_lifetime){ssx3_scene_spatial_lifetime_release(a->previous_lifetime);a->previous=NULL;a->previous_lifetime=NULL;}
 free(a->attachments);a->attachments=NULL;*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
int ssx3_grid_class13_open(struct ssx3_grid_class0_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_particle_emitter_parameters *parameters)
{
 if(!parameters)return EINVAL;
 int e=common_open(out,s,object,0,0,13);if(e)return e;
 e=ssx3_grid_class0_attach_particle(*out,s->process,s->render,parameters);
 if(e)(*out)->init_failure=e;
 return e;
}
int ssx3_grid_class0_root(struct ssx3_grid_class0_actor *a,const float **root)
{
 if(!a||!a->object||!root)return EINVAL;if(a->retiring)return EBUSY;
 if(a->init_failure)return a->init_failure;if(a->controller_error)return a->controller_error;if(a->update_failure)return a->update_failure;
 *root=a->object->draw.lighting_subject.transform;
 if(a->attachments&&a->attachments->controller)return ssx3_grid_class4_controller_transform(a->attachments->controller,root);
 return 0;
}
/* 1DCD60 / 1DC2C0 retirement: keep the actual owners on partial failure. */
int ssx3_grid_class0_close(struct ssx3_grid_class0_actor **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_grid_class0_actor *a=*slot;a->actor.retire_pending=0;int admission=ssx3_grid_actor_retire_admit(&a->actor);if(admission)return admission;a->retiring=1;
 if(a->attachments)ssx3_grid_attachment_close_extra(a->attachments);
 int e=retire_previous(a);if(e&&a->previous)return e;
 if(a->pending_controller){if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->pending_controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->pending_controller->retire_cleanup_error;e=ssx3_grid_class4_controller_close(&a->pending_controller);if(e){a->actor.retire_pending=a->pending_controller->retire_pending;if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->pending_controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->pending_controller->retire_cleanup_error;return e;}}
 if(a->attachments){
  if(a->attachments->controller){if(!a->spatial_restored){e=ssx3_grid_controller_restore(&a->actor,a->attachments->controller);if(e)return e;a->spatial_restored=1;}
   if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->attachments->controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->attachments->controller->retire_cleanup_error;
   e=ssx3_grid_class4_controller_close(&a->attachments->controller);if(e){a->actor.retire_pending=a->attachments->controller->retire_pending;if(!a->actor.retire_operation_error)a->actor.retire_operation_error=a->attachments->controller->retire_operation_error;if(!a->actor.retire_cleanup_error)a->actor.retire_cleanup_error=a->attachments->controller->retire_cleanup_error;return e;}}
  ssx3_grid_particle_close(a->attachments);
  while(a->attachments->splines){struct ssx3_grid_spline_instance *cur=a->attachments->splines,*next=cur->next;
   e=ssx3_grid_spline_instance_close(&cur);if(e)return e;a->attachments->splines=next;}
  free(a->attachments);a->attachments=NULL;
 }
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 struct ssx3_grid_object *object=a->object;a->object=NULL;ssx3_grid_object_query_release(object);
 int error=a->retire_error;*slot=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return error;
}
/* 1E37D0: actual Script exit may retain the actor; terminal modes create
 * the real class-6/class-19 owner after retirement. */
static int finish(struct ssx3_grid_class0_actor *a,int check_script)
{
 if(!a||!a->object||!a->actor.process)return EINVAL;
 if(check_script){int handled=0;int e=ssx3_wscript_object_controller_finish(a->script,a->object,&handled);if(e||handled)return e;}
 if((a->actor.source_class==17||a->actor.source_class==13)){int e=ssx3_grid_actor_base_finish_flags(&a->actor,0);if(e)return e;
  struct ssx3_grid_class0_actor *owner=a;return ssx3_grid_class0_close(&owner);}
 if(a->timer<0)return 0;
 struct ssx3_grid_object *object=a->object;struct ssx3_grid_actor_process *process=a->actor.process;
 if(!ssx3_grid_object_query_retain(object))return EBUSY;int mode=a->end_mode;
 struct ssx3_grid_class0_actor *owner=a;int e=ssx3_grid_class0_close(&owner);
 if(!e&&(mode==0||mode==3)){struct ssx3_grid_disabled_actor *disabled=NULL;
  e=ssx3_grid_disabled_actor_open(&disabled,process,object,mode==0?6u:19u);}
 ssx3_grid_object_query_release(object);return e;
}
/* 1DC9B0 + 1E3750. All elapsed frames are supplied by the actor process. */
int ssx3_grid_class0_frame(struct ssx3_grid_class0_actor *a)
{
 if(!a||!a->actor.bound)return EINVAL;if(a->retiring)return EBUSY;
 if(a->init_failure)return a->init_failure;if(a->update_failure)return a->update_failure;
 if(a->controller_error)return a->controller_error;if(a->pending_controller)return EBUSY;
 if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
 if(a->countdown>0)--a->countdown;
 int e=0;struct ssx3_grid_class4_controller *controller=a->attachments?a->attachments->controller:NULL;
 if(controller){int32_t count;memcpy(&count,&controller->activation_count,4);
  if(controller->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&count<=0){int handled=0;e=ssx3_wscript_object_exit(a->script,a->object,&handled);if(e||!a->actor.bound||!a->object)goto done;
   if(!handled){/* class17 +88 is the real base retirement. */
    if((a->actor.source_class==17||a->actor.source_class==13)){e=ssx3_grid_actor_base_finish_flags(&a->actor,1);
     if(!e){struct ssx3_grid_class0_actor *owner=a;e=ssx3_grid_class0_close(&owner);}goto done;}
    if(a->timer>=0){int mode=a->end_mode;struct ssx3_grid_object *o=a->object;struct ssx3_grid_actor_process *process=a->actor.process;
     if(!ssx3_grid_object_query_retain(o)){e=EBUSY;goto done;}
     struct ssx3_grid_class0_actor *owner=a;e=ssx3_grid_class0_close(&owner);
     if(!e&&mode==0){struct ssx3_grid_disabled_actor *disabled=NULL;e=ssx3_grid_disabled_actor_open(&disabled,process,o,6);}
     ssx3_grid_object_query_release(o);}goto done;}}
  controller=a->attachments?a->attachments->controller:NULL;
  if(controller){int changed=0;e=a->actor.process&&a->actor.process->physics_rate?ssx3_grid_class4_controller_update_effects(controller,&changed):ssx3_grid_class4_controller_update(controller,&changed);if(e)goto done;
   if(changed)a->actor.source_flags|=1u;}}
 e=ssx3_grid_attachment_preframe(a->attachments);if(e||!a->actor.bound||!a->object)goto done;
 controller=a->attachments?a->attachments->controller:NULL;
 if(a->timer>0&&!--a->timer){e=finish(a,1);goto done;}
 if(a->attachments){const struct ssx3_scene_spatial_box *box=NULL;
  if(controller){e=ssx3_grid_class4_controller_bounds(controller,&box);if(e)goto done;}
  e=ssx3_grid_particle_frame(a->attachments);if(e)goto done;
  for(struct ssx3_grid_spline_instance *s=a->attachments->splines;s;s=s->next){e=ssx3_grid_spline_instance_update(s,box);if(e)goto done;}
  if(controller){int done_flag=0;e=ssx3_grid_class4_controller_after_update(controller,&done_flag);if(e)goto done;if(done_flag)e=finish(a,1);}}
 done:if(!e&&a->actor.source_class==13&&a->actor.bound&&(!a->attachments||!a->attachments->particles)){struct ssx3_grid_class0_actor *owner=a;e=ssx3_grid_class0_close(&owner);}
 if(e)a->update_failure=e;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
/* 1DBEE0 -> 1E4C40: child owns its parameter copy and configured emitter;
 * 1E4A00 inserts it at the head of the parent's genuine +14 list. */
int ssx3_grid_particle_attach(struct ssx3_grid_class4_attachments **slot,
 struct ssx3_native_game_process_context *process,struct ssx3_render_world *render,
 const float root[16],const struct ssx3_particle_emitter_parameters *parameters)
{
 if(!slot||!process||!render||!root||!parameters)return EINVAL;
 struct ssx3_grid_particle_child *child=calloc(1,sizeof *child);if(!child)return ENOMEM;
 child->process=process;child->source_kind=1;child->parameters=*parameters;memcpy(child->transform,root,sizeof child->transform);
 int e=ssx3_particle_emitter_configure(&child->emitter,&child->parameters,child->transform,render->zero_vector,&render->random);
 if(e){free(child);return e;}
 ++process->attachment_count_37de30;++process->emitter_count_37de34;
 if(!*slot){*slot=calloc(1,sizeof **slot);if(!*slot){--process->emitter_count_37de34;--process->attachment_count_37de30;free(child);return ENOMEM;}}
 child->next=(*slot)->particles;(*slot)->particles=child;return 0;
}
int ssx3_grid_particle_frame(struct ssx3_grid_class4_attachments *a)
{
 if(!a)return EINVAL;
 for(struct ssx3_grid_particle_child *child=a->particles;child;child=child->next){
  if(child->source_kind==3){ssx3_grid_child3_frame(child);continue;}
  if(child->source_kind==2){int e=ssx3_grid_child2_frame(child);if(e)return e;continue;}
  if(child->source_kind!=1)return ENOTSUP;
  int32_t frequency;int e=ssx3_native_game_process_frequency(child->process,&frequency);if(e)return e;
  e=ssx3_particle_emitter_frame(&child->emitter,frequency);if(e)return e;
 }return 0;
}
void ssx3_grid_particle_command(struct ssx3_grid_class4_attachments *a,int mode)
{
 if(!a)return;
 if(mode==0){for(struct ssx3_grid_particle_child *c=a->particles;c;c=c->next)if(c->source_kind==2)ssx3_grid_child2_stop(c);return;}
 if(mode!=1)return;
 struct ssx3_grid_particle_child **link=&a->particles;
 while(*link){struct ssx3_grid_particle_child *child=*link;
  if(child->source_kind==3){*link=child->next;--child->process->icon_count_37de3c;--child->process->attachment_count_37de30;free(child);}
  else link=&child->next;}
}
void ssx3_grid_particle_close(struct ssx3_grid_class4_attachments *a)
{
 if(!a)return;while(a->particles){struct ssx3_grid_particle_child *child=a->particles;
  a->particles=child->next;if(child->source_kind==2)ssx3_grid_child2_close(child);if(child->source_kind==3)--child->process->icon_count_37de3c;else if(child->source_kind==1)--child->process->emitter_count_37de34;--child->process->attachment_count_37de30;free(child);}
}
int ssx3_grid_class0_attach_particle(struct ssx3_grid_class0_actor *a,
 struct ssx3_native_game_process_context *process,struct ssx3_render_world *render,
 const struct ssx3_particle_emitter_parameters *parameters)
{
 if(!a||!process||!render||!parameters||a->process!=process||a->render!=render||!a->actor.bound)return EINVAL;
 if(a->retiring||a->update_failure||a->init_failure)return EBUSY;
 const float *root=NULL;int e=ssx3_grid_class0_root(a,&root);if(e)return e;
 return ssx3_grid_particle_attach(&a->attachments,process,render,root,parameters);
}
/* 1E4AD0/1CA6C0. This is the real child draw, reached after the
 * surrounding actor's object/attachment traversal is admitted. */
int ssx3_grid_particle_draw(struct ssx3_grid_class4_attachments *attachments,const struct ssx3_render_world *render,struct ssx3_renderer *r)
{
 if(!r||!render)return EINVAL;
 if(!r->owner||r->owner->world!=render||!r->camera_matrix)return ENODATA;
 if(!attachments)return 0;
 static const uint32_t raster_modes[7]={7,5,9,1,1,1,UINT32_MAX};
 for(struct ssx3_grid_particle_child *child=attachments->particles;child;child=child->next){
  if(child->source_kind==3){int err=ssx3_grid_child3_draw(child,r);if(err)return err;continue;}
  if(child->source_kind==2){int err=ssx3_grid_child2_draw(child,r);if(err)return err;continue;}
  if(child->source_kind!=1)return ENOTSUP;
  struct ssx3_particle_emitter *e=&child->emitter;struct ssx3_particle_curve *c=&e->curve;
  if(e->finished)continue;
  float matrix[16];memcpy(matrix,r->first_transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,r->camera_matrix);
  if(ssx3_native_box_visibility(e->bounds.minimum,e->bounds.maximum,matrix)==1)continue;
  if(!e->enabled)continue;
  if(e->raster_mode<0||e->raster_mode>=7||!r->effect_assets)return ENOTSUP;
  uint32_t bits=(uint32_t)e->texture_base+ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(e->texture_frame));
  int32_t texture;memcpy(&texture,&bits,4);if(texture<0||texture>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
  if(!r->animated_points_pools[0]||!r->animated_points_cursor||!ssx3_renderer_state_scope_available(r))return ENODATA;
  struct ssx3_render_state *state=r->current_draw_state;state[1]=state[0];r->current_draw_state=state+1;
  struct ssx3_render_state *current=r->current_draw_state;
  current->sort_mode=(current->sort_mode&0x03ffffffu)|0x1c000000u;
  current->raster|=0x20000u;current->raster&=~0x1d8000u;
  current->raster=(current->raster&~0x7f80u)|(20u<<7);
  current->raster=(current->raster&~0x7cu)|((raster_modes[e->raster_mode]<<2)&0x7cu);
  current->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[texture];
  struct ssx3_animated_points_input input={0};
  memcpy(&input.count_word,&c->particle_count,4);input.frame_index=c->additional_copies;
  input.phase_initial=c->elapsed;input.phase_step=c->time_step;
  input.size_input[0]=c->radius;input.size_input[1]=c->phase_step;input.size_input[2]=c->radius_origin;
  input.size_input[3]=c->phase_origin;input.size_input[4]=c->radius_delta;
  input.progress_rate=c->copy_fraction;input.time_step=c->scaled_lifetime;input.first_word=c->random_cursor;
  memcpy(input.destination,c->scaled_vector,16);memcpy(input.target[0],c->target_origin,16);
  memcpy(input.target[1],c->target_variation[0],16);memcpy(input.target[2],c->target_variation[1],16);
  memcpy(input.target[3],c->target_time_slope,16);memcpy(input.motion[0],c->motion_origin,16);
  for(unsigned i=0;i<3;i++)memcpy(input.motion[i+1],c->motion_variation[i],16);
  memcpy(input.color[0],c->color_origin,16);memcpy(input.color[1],c->color_variation_a,16);
  memcpy(input.color[2],c->color_variation_b,16);memcpy(input.color[3],c->color_slope,16);
  ssx3_native_produce_animated_points(r,&r->owner->commands,&input);r->current_draw_state=state;
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 }
 return 0;
}
int ssx3_grid_class0_draw_particles(struct ssx3_grid_class0_actor *a,struct ssx3_renderer *r)
{
 if(!a||!a->actor.bound||a->retiring)return EINVAL;
 return ssx3_grid_particle_draw(a->attachments,a->render,r);
}
int ssx3_grid_script_create_class0(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_class0_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;struct ssx3_grid_object *object=current;
 if(p->target!=-1){uint32_t key;memcpy(&key,&p->target,4);unsigned category=(unsigned char)key;size_t index=key>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:category<s->world->category_count?s->world->categories[category]:NULL;
  object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;}
 if(!object)return 0;
 if(object->actor){struct ssx3_grid_actor *old=object->actor;
  if(old->kind==SSX3_GRID_ACTOR_CLASS0&&old->class0&&old->class0->retiring)return EBUSY;
  if(old->kind==SSX3_GRID_ACTOR_CLASS0&&old->class0&&old->class0->init_failure)return old->class0->init_failure;
  if(old->kind==SSX3_GRID_ACTOR_CLASS0&&old->class0&&old->class0->controller_error)return old->class0->controller_error;
  if(old->kind==SSX3_GRID_ACTOR_CLASS0&&old->class0&&old->class0->update_failure)return old->class0->update_failure;
  if(old->source_class==6||old->source_class==9||old->source_class==22||old->source_class==0)return 0;}
 struct ssx3_grid_class0_actor *a=NULL;return ssx3_grid_class0_open(&a,s,object,p);
}
