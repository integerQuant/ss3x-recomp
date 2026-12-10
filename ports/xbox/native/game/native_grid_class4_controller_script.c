#include "native_grid_script_actor_ops.h"
#include "native_wscript_process.h"
#include "native_gameplay_owner.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include "native_player_nearby_query.h"
#include "native_grid_roller_controller.h"
#include "native_world_contact.h"
#include "native_grid_class4_owner.h"
#include "native_grid_basic_owner.h"
#include "native_grid_class14_owner.h"
#include "native_grid_class0_owner.h"
#include "native_grid_class4_controller.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_game_process_context.h"
#include <errno.h>
#include <stdlib.h>
int ssx3_grid_class4_controller_open(struct ssx3_grid_class4_controller **,
 const struct ssx3_grid_script_actor_services *,struct ssx3_grid_class4_actor *,
 const struct ssx3_grid_script_controller_parameters *);
int ssx3_grid_class4_controller_before_retire(struct ssx3_grid_class4_actor *);
int ssx3_grid_class4_controller_close(struct ssx3_grid_class4_controller **);
int ssx3_grid_controller_open_actor(struct ssx3_grid_class4_controller **,
 const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,const struct ssx3_grid_script_controller_parameters *);
int ssx3_grid_controller_open_position(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,struct ssx3_grid_object *,int32_t,const float [4]);
int ssx3_grid_controller_open_path1(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,const struct ssx3_grid_script_path1_parameters *);
int ssx3_grid_controller_open_custom(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *,const struct ssx3_grid_script_custom_parameters *);
int ssx3_grid_controller_open_snapshot(struct ssx3_grid_class4_controller **,const struct ssx3_grid_script_actor_services *,struct ssx3_grid_actor *);
int ssx3_grid_controller_restore(struct ssx3_grid_actor *,struct ssx3_grid_class4_controller *);
int ssx3_grid_controller_spatial(struct ssx3_grid_actor *,struct ssx3_grid_class4_controller *,const float [16]);
/* 1DCD10, the common +BC after controller adoption. */
static void controller_adopt_bounds(struct ssx3_grid_class4_controller *c,
 const struct ssx3_grid_object *object)
{
 c->records[0].box=object->box;
 c->records[0].box.minimum[3]=c->records[0].box.maximum[3]=1.0f;
 if(c->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM)c->extent=ssx3_grid_object_extent(object);
}
int ssx3_grid_controller_context_admit(const struct ssx3_wscript_process *script,const struct ssx3_grid_class4_controller *c)
{
 if(!script||!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2)return 0;if(!c->objects)return EINVAL;
 const struct ssx3_grid_script_actor_services *services=script->actor_services;
 const struct ssx3_native_gameplay_state *game=services&&services->process?services->process->gameplay:NULL;
 const struct ssx3_player_manager *manager=game&&game->players&&game->players->gameplay==game?game->players:NULL;
 for(size_t i=0;i<c->object_count;i++)if(c->objects[i]){
  if(script->current_object==c->objects[i]||(script->current_contact&&script->current_contact->object==c->objects[i]))return EDEADLK;
  if(manager)for(unsigned j=0;j<6;j++){const struct ssx3_player *player=manager->players[j];
   if(player&&player->manager_owner==manager&&
    ((player->impact_publication.query_owned&&player->impact_publication.contact.object==c->objects[i])||
     ssx3_player_nearby_functional_member(&player->nearby,c->objects[i])))return EDEADLK;
  }
 }
 return 0;
}
static int controller_reference_admit(const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_object *reference,const struct ssx3_grid_class4_attachments *attachments)
{
 if(!attachments||!attachments->controller)return 0;
 int e=ssx3_grid_controller_context_admit(s?s->script:NULL,attachments->controller);if(e)return e;
 if(!reference)return 0;
 const struct ssx3_grid_class4_controller *c=attachments->controller;if(c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2)return 0;
 if(!c->objects)return EINVAL;
 for(size_t i=0;i<c->object_count;i++)if(c->objects[i]==reference)return EDEADLK;
 return 0;
}
/* 15D700 → 1DC6E0 → 1DC300: construct first, retire the previous real
 * controller, attach the new one, then update the source object flags. */
static int attach_controller(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_script_controller_parameters *p,
 struct ssx3_grid_object *target,int32_t part,const float *position,const struct ssx3_grid_script_path1_parameters *p1,const struct ssx3_grid_script_custom_parameters *custom,int snapshot,const struct ssx3_grid_script_roller_parameters *roller,const struct ssx3_world_contact *contact,const struct ssx3_player_impact *impact)
{
 if(!object)return ENODATA;struct ssx3_grid_actor *actor=object->actor;if(!actor)return 0;
 if(actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL)return 0;
 if((actor->kind==SSX3_GRID_ACTOR_DISABLED&&actor->disabled)||
    (actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&actor->hidden_paths)||
    (actor->kind==SSX3_GRID_ACTOR_CLASS5&&actor->class5)||
    (actor->kind==SSX3_GRID_ACTOR_CLASS9&&actor->class9)||
    (actor->kind==SSX3_GRID_ACTOR_CLASS15&&actor->class15))return 0; /* +3C 1D68B0 false */
 if(actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0){
  struct ssx3_grid_class0_actor *a=actor->class0;if(a->retiring)return EBUSY;if(a->init_failure)return a->init_failure;if(a->controller_error)return a->controller_error;
  int dependency=controller_reference_admit(s,roller&&contact?contact->object:position?target:NULL,a->attachments);if(dependency){a->controller_error=dependency;return dependency;}
  int e=(roller?ssx3_grid_controller_open_roller(&a->pending_controller,s,actor,roller,contact,impact):snapshot?ssx3_grid_controller_open_snapshot(&a->pending_controller,s,actor):position?ssx3_grid_controller_open_position(&a->pending_controller,s,actor,target,part,position):p1?ssx3_grid_controller_open_path1(&a->pending_controller,s,actor,p1):custom?ssx3_grid_controller_open_custom(&a->pending_controller,s,actor,custom):ssx3_grid_controller_open_actor(&a->pending_controller,s,actor,p));if(e){a->controller_error=e;return e;}
  if(a->attachments&&a->attachments->controller){e=ssx3_grid_controller_restore(actor,a->attachments->controller);if(e){a->controller_error=e;return e;}
   a->spatial_restored=1;e=ssx3_grid_class4_controller_close(&a->attachments->controller);if(e){a->controller_error=e;return e;}}
  if(!a->attachments){a->attachments=calloc(1,sizeof *a->attachments);if(!a->attachments){a->controller_error=ENOMEM;return ENOMEM;}}
  a->attachments->controller=a->pending_controller;a->pending_controller=NULL;
  controller_adopt_bounds(a->attachments->controller,object);a->spatial_restored=1;
  uint32_t flags=object->draw.lighting_subject.flags;flags=(flags&~0x20u)|0x40u;
  object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;return 0;
 }
 if(actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14){
  struct ssx3_grid_class14_actor *a=actor->class14;if(a->retiring)return EBUSY;if(a->controller_error)return a->controller_error;
  int dependency=controller_reference_admit(s,roller&&contact?contact->object:position?target:NULL,a->attachments);if(dependency){a->controller_error=dependency;return dependency;}
  int e=(roller?ssx3_grid_controller_open_roller(&a->pending_controller,s,actor,roller,contact,impact):snapshot?ssx3_grid_controller_open_snapshot(&a->pending_controller,s,actor):position?ssx3_grid_controller_open_position(&a->pending_controller,s,actor,target,part,position):p1?ssx3_grid_controller_open_path1(&a->pending_controller,s,actor,p1):custom?ssx3_grid_controller_open_custom(&a->pending_controller,s,actor,custom):ssx3_grid_controller_open_actor(&a->pending_controller,s,actor,p));if(e){a->controller_error=e;return e;}
  e=ssx3_grid_class14_restore_spatial(a);if(e){a->controller_error=e;return e;}
  if(a->attachments&&a->attachments->controller){e=ssx3_grid_class4_controller_close(&a->attachments->controller);if(e){a->controller_error=e;return e;}}
  if(!a->attachments){a->attachments=calloc(1,sizeof *a->attachments);if(!a->attachments){a->controller_error=ENOMEM;return ENOMEM;}}
  a->attachments->controller=a->pending_controller;a->pending_controller=NULL;
  controller_adopt_bounds(a->attachments->controller,object);
  uint32_t flags=object->draw.lighting_subject.flags;flags=(flags&~0x20u)|0x40u;
  object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;return 0;
 }
 struct ssx3_grid_class4_actor *a=actor->kind==SSX3_GRID_ACTOR_CLASS4?actor->class4:
  actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic?&actor->basic->base:NULL;
 if(!a)return ENOTSUP;if(a->controller_error)return a->controller_error;
 int dependency=controller_reference_admit(s,roller&&contact?contact->object:position?target:NULL,a->attachments);if(dependency){a->controller_error=dependency;return dependency;}
 int e=(roller?ssx3_grid_controller_open_roller(&a->pending_controller,s,actor,roller,contact,impact):snapshot?ssx3_grid_controller_open_snapshot(&a->pending_controller,s,actor):position?ssx3_grid_controller_open_position(&a->pending_controller,s,actor,target,part,position):p1?ssx3_grid_controller_open_path1(&a->pending_controller,s,actor,p1):custom?ssx3_grid_controller_open_custom(&a->pending_controller,s,actor,custom):ssx3_grid_class4_controller_open(&a->pending_controller,s,a,p));
 if(e){a->controller_error=e;return e;}
 if(a->attachments&&a->attachments->controller){
  e=ssx3_grid_class4_controller_before_retire(a);if(e){a->controller_error=e;return e;}a->retire_restored_controller=a->attachments->controller;
  e=ssx3_grid_class4_controller_close(&a->attachments->controller);if(e){a->controller_error=e;return e;}a->retire_restored_controller=NULL;
 }
 if(!a->attachments){a->attachments=calloc(1,sizeof *a->attachments);if(!a->attachments){a->controller_error=ENOMEM;return ENOMEM;}}
 a->attachments->controller=a->pending_controller;a->pending_controller=NULL;
 /* 1DC300 invokes +BC after the previous controller is restored. */
 controller_adopt_bounds(a->attachments->controller,object);
 uint32_t flags=object->draw.lighting_subject.flags;flags=(flags&~0x20u)|0x40u;
 object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;return 0;
}

int ssx3_grid_script_attach_controller(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_script_controller_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;if(p->path==-1)return 0;
 struct ssx3_grid_object *object=current;
 if(p->target!=-1){uint32_t key=(uint32_t)p->target;unsigned category=(unsigned char)key;size_t index=key>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:
   (category<s->world->category_count?s->world->categories[category]:NULL);
  object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;}
 return attach_controller(s,object,p,NULL,0,NULL,NULL,NULL,0,NULL,NULL,NULL);
}
/* 1DC4F0/1DC590: explicit native component inputs after caller resolution. */
int ssx3_grid_script_attach_position(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,struct ssx3_grid_object *target,int32_t part,const float position[4])
{
 if(!s||!s->world||!position)return EINVAL;
 return attach_controller(s,object,NULL,target,part,position,NULL,NULL,0,NULL,NULL,NULL);
}

int ssx3_grid_script_attach_path1(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_script_path1_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;if(p->path==-1)return 0;
 struct ssx3_grid_object *object=current;
 if(p->target!=-1){uint32_t key=(uint32_t)p->target;unsigned category=(unsigned char)key;size_t index=key>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:
   category<s->world->category_count?s->world->categories[category]:NULL;
  object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;}
 return attach_controller(s,object,NULL,NULL,0,NULL,p,NULL,0,NULL,NULL,NULL);
}

int ssx3_grid_script_attach_custom(const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *current,const struct ssx3_grid_script_custom_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;struct ssx3_grid_object *object=current;
 if(p->target!=-1){uint32_t key=(uint32_t)p->target;unsigned category=(unsigned char)key;size_t index=key>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:
   category<s->world->category_count?s->world->categories[category]:NULL;
  object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;}
 if(!object)return ENODATA;return attach_controller(s,object,NULL,NULL,0,NULL,NULL,p,0,NULL,NULL,NULL);
}

/* 164180 -> 1DC640: a true loading flag leaves the existing controller. */
int ssx3_grid_script_attach_snapshot(const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_object *object)
{
 if(!s||!s->process||!object)return EINVAL;
 if(!object->actor)return 0;
 if(s->process->avalanche.loading)return 0;
 return attach_controller(s,object,NULL,NULL,0,NULL,NULL,NULL,1,NULL,NULL,NULL);
}

int ssx3_grid_script_attach_roller(const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_object *current,
 const struct ssx3_grid_script_roller_parameters *p,const struct ssx3_world_contact *contact,const struct ssx3_player_impact *impact)
{
 if(!s||!s->world||!p)return EINVAL;struct ssx3_grid_object *object=current;
 if(p->target!=-1){uint32_t key=(uint32_t)p->target;unsigned category=(uint8_t)key;size_t index=key>>8;
  struct ssx3_world_resource_collection *collection=category==255?s->world->shared:category<s->world->category_count?s->world->categories[category]:NULL;
  object=collection&&collection->slots[3]&&index<collection->count[3]?collection->slots[3][index].object:NULL;}
 return attach_controller(s,object,NULL,NULL,0,NULL,NULL,NULL,0,p,contact,impact);
}
