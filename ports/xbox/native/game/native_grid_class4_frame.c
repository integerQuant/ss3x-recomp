#include "native_grid_class4_owner.h"
#include "native_grid_object.h"
#include "native_grid_class4_controller.h"
#include "native_grid_basic_owner.h"
#include "native_grid_basic_variant.h"
#include "native_grid_class4_activation.h"
#include <stdint.h>
#include <string.h>
int ssx3_grid_class4_controller_update(struct ssx3_grid_class4_controller *,int *);
int ssx3_grid_class4_controller_bounds(struct ssx3_grid_class4_controller *,const struct ssx3_scene_spatial_box **);
int ssx3_grid_class4_controller_after_update(struct ssx3_grid_class4_controller *,int *);
int ssx3_grid_class4_finish_controller(struct ssx3_grid_class4_actor *);
int ssx3_wscript_object_exit(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);
#include "native_grid_class4_attachments.h"
#include "native_grid_spline_instance.h"
#include <errno.h>
/* 1DC9B0: actual controller, derived update and attached owner order. */
static int animated_frame(struct ssx3_grid_class4_actor *a,struct ssx3_grid_basic_actor *basic,int effects_only)
{
 if(!a||!a->object||!a->script)return EINVAL;
 if(a->update_failure)return a->update_failure;
 if(!effects_only&&!basic&&a->actor.contact_rate&&a->actor.contact_rate!=60)return EBUSY;
 if(a->pending_controller)return EBUSY;
 if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
 if(a->countdown_1c>0)--a->countdown_1c;
 int e=0;struct ssx3_grid_class4_controller *controller=a->attachments?a->attachments->controller:NULL;
 if(controller&&controller->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2){
  int32_t count;memcpy(&count,&controller->activation_count,4);
  if(count<=0){int handled=0;e=ssx3_wscript_object_exit(a->script,a->object,&handled);
   if(e||!a->actor.bound||!a->object)goto done;if(!handled){struct ssx3_grid_class4_actor *owner=a;e=ssx3_grid_class4_close(&owner);goto done;}}
 }
 controller=a->attachments?a->attachments->controller:NULL;
 if(controller){int changed=0;e=effects_only?ssx3_grid_class4_controller_update_effects(controller,&changed):ssx3_grid_class4_controller_update(controller,&changed);if(e)goto done;
  if(changed)a->actor.source_flags|=1u;}
 e=ssx3_grid_attachment_preframe(a->attachments);if(e||!a->actor.bound||!a->object)goto done;
 int alive=1;
 if(basic){
  if(effects_only)e=ssx3_grid_basic_update_effects(basic,&alive);
  else if(a->actor.source_class==2)e=ssx3_grid_basic_class2_update((void *)basic,&alive);
  else if(a->actor.source_class==3)e=ssx3_grid_basic_class3_update((void *)basic,&alive);
  else if(a->actor.source_class==1)e=ssx3_grid_basic_update(basic,&alive);
  else e=ENOTSUP;
 }else e=effects_only?ssx3_grid_class4_update_effects(a):ssx3_grid_class4_update(a);
 if(e||!alive||!a->actor.bound||!a->object||a->object->actor!=&a->actor)goto done;
 if(a->attachments){
  controller=a->attachments->controller;const struct ssx3_scene_spatial_box *box=NULL;
  if(controller){e=ssx3_grid_class4_controller_bounds(controller,&box);if(e)goto done;}
  e=ssx3_grid_particle_frame(a->attachments);if(e)goto done;
  for(struct ssx3_grid_spline_instance *s=a->attachments->splines;s;s=s->next){
   e=ssx3_grid_spline_instance_update(s,box);if(e)goto done;
  }
  if(controller){int finish=0;e=ssx3_grid_class4_controller_after_update(controller,&finish);if(e)goto done;
   if(finish)e=ssx3_grid_class4_finish_controller(a);}
 }
 done:if(e)a->update_failure=e;
 ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}

int ssx3_grid_class4_frame(struct ssx3_grid_class4_actor *a){return animated_frame(a,NULL,0);}
int ssx3_grid_basic_frame(struct ssx3_grid_basic_actor *a){return a?animated_frame(&a->base,a,0):EINVAL;}

int ssx3_grid_class4_frame_effects(struct ssx3_grid_class4_actor *a){return animated_frame(a,NULL,1);}

int ssx3_grid_basic_frame_effects(struct ssx3_grid_basic_actor *a){return a?animated_frame(&a->base,a,1):EINVAL;}
