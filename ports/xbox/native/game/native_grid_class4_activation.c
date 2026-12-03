#include "native_grid_class4_activation.h"
#include "native_grid_class4_owner.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_controller.h"
#include <errno.h>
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
