#include "native_grid_class4_owner.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_object.h"
#include "native_grid_basic_owner.h"
#include "native_grid_basic_variant.h"
#include "native_grid_class14_owner.h"
#include "native_grid_class0_owner.h"
#include "native_grid_class5_owner.h"
#include "native_grid_class9_owner.h"
#include "native_grid_class14_transform.h"
#include "native_player_object_transform.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
int ssx3_grid_class4_controller_transform(struct ssx3_grid_class4_controller *,const float **);
/* 1D6A50 / 1E2750 / 1EBBC0: lazy update uses the actor's actual controller
 * transform or its actual object transform and clears the same dirty bit. */
int ssx3_grid_class4_part_transform(struct ssx3_grid_class4_actor *a,int32_t part,float out[16])
{
 if(!a||!a->object||!a->object->model||!out)return EINVAL;
 const float *base=a->object->draw.lighting_subject.transform;
 if((part==-1||(a->actor.source_flags&1u))&&a->attachments&&a->attachments->controller){
  int e=ssx3_grid_class4_controller_transform(a->attachments->controller,&base);if(e)return e;
  if(!base)return ENODATA;
 }
 if(part==-1){memcpy(out,base,16*sizeof(float));return 0;}
 if(part<0||(size_t)part>=a->part_count)return ERANGE;
 if(a->actor.source_flags&1u){
  const float (*snapshot)[16]=NULL;
  if(a->actor.source_class==3&&a->actor.kind==SSX3_GRID_ACTOR_BASIC){
   const struct ssx3_grid_basic_class3 *v=(const void *)a;
   if(v->active||(v->keep_final&&v->finished))snapshot=(const float (*)[16])v->snapshot;
  }
  int e=ssx3_grid_class4_compose_snapshot(&a->object->model->model,a->motions,a->position_2c,
   a->object->draw.scale,base,a->part_world,a->part_count,snapshot);if(e)return e;
  a->changed=1;a->actor.source_flags&=(unsigned short)~1u;
 }
 memcpy(out,a->part_world[part],16*sizeof(float));return 0;
}

/* 1D6A50/1E8440/1E8470: evaluate an actual visited object, including
 * type-2 clones whose shared actor is bound to a different root object. */
int ssx3_grid_actor_object_part_transform(struct ssx3_grid_object *o,int32_t part,float out[16])
{
 if(!o||!out)return EINVAL;
 struct ssx3_grid_actor *actor=o->actor;
 if(!actor)return ssx3_player_object_static_part_transform(o,part,out);
 if(actor->kind==SSX3_GRID_ACTOR_DISABLED&&actor->disabled)return ssx3_player_object_static_part_transform(o,part,out); /* +64 false */
 if(actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&actor->hidden_paths)return ssx3_player_object_static_part_transform(o,part,out);
 if(actor->kind==SSX3_GRID_ACTOR_CLASS5&&actor->class5){if(actor->class5->retiring)return EBUSY;if(actor->class5->failure)return actor->class5->failure;return ssx3_player_object_static_part_transform(o,part,out);}
 if(actor->kind==SSX3_GRID_ACTOR_CLASS9&&actor->class9){if(actor->class9->retiring)return EBUSY;if(actor->class9->failure)return actor->class9->failure;return ssx3_player_object_static_part_transform(o,part,out);}
 if(actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0){const float *root=o->draw.lighting_subject.transform;
  if(o==actor->object){int e=ssx3_grid_class0_root(actor->class0,&root);if(e)return e;}
  return ssx3_player_object_part_transform_root(o,part,root,out);
 }
 if(actor->kind==SSX3_GRID_ACTOR_CLASS15&&actor->class15){
  /* 1D6A50 sees the false +64 predicate, then composes the requested
   * scaled static part under the actual 1D6900 root. */
  return ssx3_player_object_static_part_transform(o,part,out);
 }
 if(actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14){struct ssx3_grid_class14_actor *a=actor->class14;
  if(a->retiring)return EBUSY;
  if(o==a->object)return ssx3_grid_class14_part_transform(a,part,out);
  if(part<0){memcpy(out,o->draw.lighting_subject.transform,16*sizeof(float));return 0;}
  if(!o->model||(size_t)part>=a->part_count)return ENODATA;
  if(a->part_count>SIZE_MAX/sizeof(float[16]))return EOVERFLOW;
  float (*parts)[16]=malloc(a->part_count*sizeof *parts);if(!parts)return ENOMEM;int e=ssx3_grid_class14_compose(o,&a->motion,o->draw.lighting_subject.transform,parts,a->part_count);
  if(!e)memcpy(out,parts[part],16*sizeof(float));free(parts);return e;
 }
 struct ssx3_grid_class4_actor *base=actor->kind==SSX3_GRID_ACTOR_CLASS4?actor->class4:
  actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic?&actor->basic->base:NULL;
 if(!base){
  if(actor->rail&&(actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL))
   return ssx3_player_object_static_part_transform(o,part,out);
  return ENOTSUP;
 }
 if(o==base->object)return ssx3_grid_class4_part_transform(base,part,out);
 if(part<0){memcpy(out,o->draw.lighting_subject.transform,16*sizeof(float));return 0;}
 if(!o->model||(size_t)part>=base->part_count)return ENODATA;
 const float (*snapshot)[16]=NULL;
 if(base->actor.source_class==3&&base->actor.kind==SSX3_GRID_ACTOR_BASIC){
  const struct ssx3_grid_basic_class3 *v=(const void *)base;
  if(v->active||(v->keep_final&&v->finished))snapshot=(const float (*)[16])v->snapshot;
 }
 if(base->part_count>SIZE_MAX/sizeof(float[16]))return EOVERFLOW;
 float (*parts)[16]=malloc(base->part_count*sizeof *parts);if(!parts)return ENOMEM;int e=ssx3_grid_class4_compose_snapshot(&o->model->model,base->motions,base->position_2c,
  o->draw.scale,o->draw.lighting_subject.transform,parts,base->part_count,snapshot);
 if(!e)memcpy(out,parts[part],16*sizeof(float));free(parts);return e;
}
