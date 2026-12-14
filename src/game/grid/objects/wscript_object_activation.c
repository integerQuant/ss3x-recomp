#include "audio/process/sound_cancel_outcome.h"
#include "grid/objects/wscript_object_activation.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_binding.h"
#include "grid/actors/actor_process.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/class4/owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/objects/basic_variant.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/class4/attachments.h"
#include "grid/class4/controller.h"
#include "grid/actors/disabled_actor.h"
#include "grid/resources/metadata_parent.h"
#include "scripts/world/process.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_music.h"
#include "audio/world/sound_object_records.h"
#include <errno.h>
#include <stdint.h>
int ssx3_wscript_object_exit(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
int ssx3_wscript_object_controller_finish(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
/* Vtable slots +4C/+50/+54: 1DCF80/A0/D0 on the animated
 * class4, BASIC, class14 and class0 families; 1D68C0 returns false on
 * the ordinary base actor. */
static int controller(struct ssx3_grid_actor *a,struct ssx3_grid_class4_controller **out)
{
 struct ssx3_grid_class4_attachments *v=NULL;*out=NULL;
 switch(a->kind){
 case SSX3_GRID_ACTOR_CLASS4: if(!a->class4)return ENODATA;
  if(a->class4->pending_controller)return EBUSY;if(a->class4->controller_error)return a->class4->controller_error;v=a->class4->attachments;break;
 case SSX3_GRID_ACTOR_BASIC: if(!a->basic)return ENODATA;
  if(a->basic->base.pending_controller)return EBUSY;if(a->basic->base.controller_error)return a->basic->base.controller_error;v=a->basic->base.attachments;break;
 case SSX3_GRID_ACTOR_CLASS14: if(!a->class14)return ENODATA;
  if(a->class14->retiring||a->class14->pending_controller)return EBUSY;if(a->class14->controller_error)return a->class14->controller_error;v=a->class14->attachments;break;
 case SSX3_GRID_ACTOR_CLASS0: if(!a->class0)return ENODATA;
  if(a->source_class!=0&&a->source_class!=13&&a->source_class!=17)return ENOTSUP;
  if(a->class0->retiring||a->class0->pending_controller)return EBUSY;if(a->class0->controller_error)return a->class0->controller_error;v=a->class0->attachments;break;
 case SSX3_GRID_ACTOR_FLOAT_RAIL:case SSX3_GRID_ACTOR_SPRING_RAIL:
 case SSX3_GRID_ACTOR_CLASS15:case SSX3_GRID_ACTOR_CLASS5:
 case SSX3_GRID_ACTOR_CLASS9:case SSX3_GRID_ACTOR_DISABLED:
 case SSX3_GRID_ACTOR_HIDDEN_PATHS:break;
 default:return ENOTSUP;
 }
 if(v)*out=v->controller;return 0;
}
int ssx3_wscript_object_enter(struct ssx3_wscript_process *s,struct ssx3_grid_metadata_parent *m,struct ssx3_grid_object *o)
{
 if(!s||!m||!o)return EINVAL;
 if(o->actor){struct ssx3_grid_class4_controller *c;int e=controller(o->actor,&c);if(e)return e;
  if(c&&c->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2)++c->activation_count;
  return 0;
 }
 unsigned category=(unsigned char)o->draw.lighting_subject.handle;
 if(category>=m->count||m->slots[category].state!=3)return 0;
 return ssx3_wscript_execute_object_lane1(s,o);
}
static int finish_actor(struct ssx3_grid_actor *a)
{
 if(a->source_class==6)return 0; /* 168294 and 1D6FC0 */
 if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->source_class==3&&((struct ssx3_grid_basic_class3 *)a->basic)->finished)return 0; /* 1E2AD0 +75 */
 if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->source_class==0){
  struct ssx3_grid_class0_actor *v=a->class0;
  if(v->timer<0)return 0;
  struct ssx3_grid_object *o=a->object;struct ssx3_grid_actor_process *p=a->process;int mode=v->end_mode;
  if(!ssx3_grid_object_query_retain(o))return EBUSY;
  int e=ssx3_grid_class0_close(&v);
  if(!e&&mode==0){struct ssx3_grid_disabled_actor *disabled=NULL;e=ssx3_grid_disabled_actor_open(&disabled,p,o,6);}
  ssx3_grid_object_query_release(o);return e;
 }
 if(a->source_class==16)return 0; /* 1D74E0 */
 if(a->source_class==11)return a->disabled?ssx3_grid_debris_actor_exit(a->disabled):ENODATA;
 if(a->source_class==22){
  struct ssx3_grid_disabled_actor *v=a->disabled;if(!v)return ENODATA;
  if(v->fade_failure)return v->fade_failure;
  if(!ssx3_scene_spatial_lifetime_retain(&v->lifetime))return EBUSY;
  int e=ssx3_grid_object_terminal(a->process,a->object,v->fade_mode);
  if(e)v->fade_failure=e;ssx3_scene_spatial_lifetime_release(&v->lifetime);return e;
 }
 int e=ssx3_grid_actor_retire_admit(a);if(e)return e;
 e=ssx3_grid_actor_base_finish_flags(a,1);if(e)return e;
 return ssx3_grid_actor_retire(a);
}
int ssx3_wscript_actor_finish(struct ssx3_grid_actor *a)
{
 if(!a)return EINVAL;
 return finish_actor(a);
}
int ssx3_wscript_actor_deactivate(struct ssx3_wscript_process *s,struct ssx3_grid_actor *a,int check_exit)
{
 if(!s||!a)return EINVAL;
 if(a->source_class==6||a->source_class==16||a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS)return 0;
 if(check_exit){int handled=0,e=ssx3_wscript_object_controller_finish(s,a->object,&handled);if(e||handled)return e;}
 if(a->kind==SSX3_GRID_ACTOR_BASIC)return 0;
 if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->source_class==0){
  struct ssx3_grid_class0_actor *v=a->class0;if(!v)return ENODATA;
  if(v->timer<0)return 0;
  struct ssx3_grid_object *o=a->object;struct ssx3_grid_actor_process *p=a->process;int mode=v->end_mode;
  if(!o||!p)return ENODATA;
  if(!ssx3_grid_object_query_retain(o))return EBUSY;
  int e=ssx3_grid_class0_close(&v);
  if(!e&&(mode==0||mode==3)){struct ssx3_grid_disabled_actor *disabled=NULL;
   e=ssx3_grid_disabled_actor_open(&disabled,p,o,mode==0?6u:19u);}
  ssx3_grid_object_query_release(o);return e;
 }
 int e=ssx3_grid_actor_retire_admit(a);if(e)return e;
 e=ssx3_grid_actor_base_finish_flags(a,0);if(e)return e;
 return ssx3_grid_actor_retire(a);
}
int ssx3_wscript_object_leave(struct ssx3_wscript_process *s,struct ssx3_grid_metadata_parent *m,struct ssx3_grid_object *o)
{
 if(!s||!m||!o)return EINVAL;
 struct ssx3_grid_actor *a=o->actor;
 if(a){struct ssx3_grid_class4_controller *c;int e=controller(a,&c);if(e)return e;
  if(c&&c->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2){c->activation_count+=UINT32_MAX;return 0;}
  if(a->source_class==6)return 0;
  o=a->object;if(!o)return ENODATA;
 }
 int handled=0,e=ssx3_wscript_object_exit(s,o,&handled);
 if(e||handled||!a)return e;
 return finish_actor(a);
}

int ssx3_wscript_object_abort_enter_continue(struct ssx3_wscript_process *s,struct ssx3_grid_object *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!s||!o)return EINVAL;
 if(!s->actor_services||!s->actor_services->process||!s->actor_services->process->frontend||
    !s->actor_services->process->frontend->audio||!s->actor_services->process->frontend->audio->owner)return ENODATA;
 return ssx3_sound_object_abort_failed_continue(s->actor_services->process->frontend->audio->owner,s,o,out);
}
int ssx3_wscript_object_abort_enter(struct ssx3_wscript_process *s,struct ssx3_grid_object *o,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_wscript_object_abort_enter_continue(s,o,&out);*done=(int)out.completed;return out.operation_error?out.operation_error:e;
}
