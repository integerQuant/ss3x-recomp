#include "native_grid_script_actor_ops.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_owner.h"
#include "native_grid_class14_owner.h"
#include "native_grid_class0_owner.h"
#include "native_grid_basic_owner.h"
#include "native_grid_class4_controller.h"
int ssx3_grid_class4_controller_bounds(struct ssx3_grid_class4_controller *,const struct ssx3_scene_spatial_box **);
#include "native_grid_spline_instance.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_grid_replay_object.h"
#include "native_renderer_owner.h"
#include <errno.h>
#include <stdlib.h>
static struct ssx3_world_resource_collection *collection(struct ssx3_grid_world *w,uint32_t selector)
{
 unsigned category=(unsigned char)selector;
 return category==255?w->shared:(category<w->category_count?w->categories[category]:NULL);
}
int ssx3_grid_script_attach_spline(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_script_spline_parameters *p)
{
 if(!s||!s->world||!s->scene||!s->render||!p)return EINVAL;
 if(p->path==-1)return 0;
 struct ssx3_grid_object *object=current;
 if(p->target!=-1)object=ssx3_grid_replay_object(s->world,s->object_pool,(uint32_t)p->target);
 if(!object)return ENODATA;
 struct ssx3_grid_actor *actor=object->actor;if(!actor)return 0;
 if(!actor->bound||!actor->object)return EBUSY;object=actor->object;
 if(actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL)return 0;
 struct ssx3_grid_class4_attachments **attachments;const struct ssx3_scene_spatial_box *box=NULL;
 if(actor->kind==SSX3_GRID_ACTOR_CLASS4&&actor->class4)attachments=&actor->class4->attachments;
 else if(actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic)attachments=&actor->basic->base.attachments;
 else if(actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0){if(actor->class0->retiring)return EBUSY;if(actor->class0->init_failure)return actor->class0->init_failure;
  if(actor->class0->controller_error)return actor->class0->controller_error;if(actor->class0->update_failure)return actor->class0->update_failure;attachments=&actor->class0->attachments;}
 else if(actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14){if(actor->class14->retiring)return EBUSY;attachments=&actor->class14->attachments;if(!*attachments&&actor->class14->has_bounds)box=&actor->class14->bounds;}
 else return EINVAL;
 uint32_t key=(uint32_t)p->path;
 if(*attachments)for(struct ssx3_grid_spline_instance *it=(*attachments)->splines;it;it=it->next)
  if(it->selector==key)return it->admission_error;
 struct ssx3_world_resource_collection *c=collection(s->world,key);size_t i=key>>8;
 struct ssx3_grid_path *path=c&&c->slots[8]&&i<c->count[8]?c->slots[8][i].object:NULL;
 if(!path)return ENODATA;
 if(*attachments&&(*attachments)->controller){int e=ssx3_grid_class4_controller_bounds((*attachments)->controller,&box);if(e)return e;}
 if(!*attachments){*attachments=calloc(1,sizeof **attachments);if(!*attachments)return ENOMEM;}
 struct ssx3_grid_spline_instance *instance=NULL;
 int e=ssx3_grid_spline_instance_open(&instance,s->scene,object,path,p->part,box,s->render->zero_vector);
 if(instance){instance->admission_error=e;instance->selector=key;instance->next=(*attachments)->splines;(*attachments)->splines=instance;}
 return e;
}
