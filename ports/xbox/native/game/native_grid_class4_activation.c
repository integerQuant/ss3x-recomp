#include "native_grid_class4_activation.h"
#include "native_grid_class4_owner.h"
#include "native_grid_class0_owner.h"
#include "native_grid_class14_owner.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_controller.h"
#include <errno.h>
int ssx3_grid_type2_motion_admit(const struct ssx3_grid_actor *a,const struct ssx3_grid_class4_controller *c)
{
 if(!a||!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2)return EINVAL;
 if(!a->bound||a->pending||a->retire_pending||!a->process||c->retire_pending)return EBUSY;
 if(!c->process||!c->path.path)return ENODATA;
 if(!!c->actor+!!c->class0+!!c->class14!=1)return ESTALE;
 const struct ssx3_grid_actor *owner=c->actor?&c->actor->actor:c->class0?&c->class0->actor:&c->class14->actor;
 return owner==a?0:ESTALE;
}
static int change(struct ssx3_grid_class4_actor *a,struct ssx3_grid_object *o,int *handled,int increment)
{
 if(!a||!o||!handled)return EINVAL;*handled=0;
 struct ssx3_grid_class4_controller *c=a->attachments?a->attachments->controller:NULL;
 if(c&&c->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2){
  c->activation_count+=increment?1u:UINT32_MAX;*handled=1;
 }
 return 0;
}
int ssx3_grid_class4_object_enter(struct ssx3_grid_class4_actor *a,struct ssx3_grid_object *o,int *handled)
{return change(a,o,handled,1);}
int ssx3_grid_class4_object_leave(struct ssx3_grid_class4_actor *a,struct ssx3_grid_object *o,int *handled)
{return change(a,o,handled,0);}
