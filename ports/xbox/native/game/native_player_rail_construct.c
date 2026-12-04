#include "native_player_rail_construct.h"
#include "native_grid_actor_binding.h"
#include "native_grid_actor_process.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_grid_replay_object.h"
#include "native_grid_basic_owner.h"
#include "native_grid_class14_owner.h"
#include "native_grid_class0_owner.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_controller.h"
#include "native_player_object_transform.h"
#include "native_grid_class4_owner.h"
#include "native_renderer_owner.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static int replacement_admit(const struct ssx3_grid_actor *old,struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,const struct ssx3_player_rail_parameters *p)
{
 const struct ssx3_grid_class4_attachments *a=NULL;
 if(old->kind==SSX3_GRID_ACTOR_CLASS4&&old->class4)a=old->class4->attachments;
 else if(old->kind==SSX3_GRID_ACTOR_BASIC&&old->basic)a=old->basic->base.attachments;
 else if(old->kind==SSX3_GRID_ACTOR_CLASS14&&old->class14)a=old->class14->attachments;
 else if(old->kind==SSX3_GRID_ACTOR_CLASS0&&old->class0)a=old->class0->attachments;
 const struct ssx3_grid_class4_controller *c=a?a->controller:NULL;
 if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2)return 0;if(!c->objects)return EINVAL;
 for(unsigned i=0;i<8;i++)if(p->node_object[i]!=-1){uint32_t key;memcpy(&key,&p->node_object[i],4);
  struct ssx3_grid_object *o=ssx3_grid_replay_object(world,pool,key);if(!o)return ENODEV;
  for(size_t j=0;j<c->object_count;j++)if(c->objects[j]==o)return EDEADLK;
 }
 return 0;
}
int ssx3_player_rail_construct_from_script(struct ssx3_player_rail **out,int *created,
 struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,struct ssx3_scene_spatial_owner *scene,struct ssx3_grid_object *target,
 const struct ssx3_player_rail_process *process,struct ssx3_grid_actor_process *actors,const struct ssx3_render_world *render,
 enum ssx3_player_rail_class cls,const struct ssx3_player_rail_parameters *p)
{
 if(!out||*out||!created||!world||!scene||!target||!process||!actors||!render||!p)return EINVAL;
 *created=0;
 if(cls!=SSX3_PLAYER_FLOAT_RAIL&&cls!=SSX3_PLAYER_SPRING_RAIL)return EINVAL;
 enum ssx3_grid_actor_kind kind=cls==SSX3_PLAYER_FLOAT_RAIL?SSX3_GRID_ACTOR_FLOAT_RAIL:SSX3_GRID_ACTOR_SPRING_RAIL;
 if(target->actor){
  struct ssx3_grid_actor *old=target->actor;
  if(!old->bound)return EINVAL;if(old->object!=target)return EDEADLK;
  if(old->source_class==6||old->source_class==9||old->source_class==22)return 0;
  if(old->kind==kind){*out=old->rail;return 0;}
  int e=replacement_admit(old,world,pool,p);if(e)return e;e=ssx3_grid_actor_retire(old);if(e)return e;
 }
 struct ssx3_player_rail *rail=NULL;int e=ssx3_player_rail_begin_script(&rail,scene,world,pool,target,actors,cls);
 if(e)goto fail;
 struct ssx3_player_rail_node nodes[8];size_t count=0;memset(nodes,0,sizeof nodes);
 for(unsigned i=0;i<8;i++)if(p->node_object[i]!=-1){
  uint32_t key;memcpy(&key,&p->node_object[i],4);struct ssx3_grid_object *o=ssx3_grid_replay_object(world,pool,key);if(!o){e=ENODEV;goto fail;}
  float matrix[16];e=ssx3_grid_actor_object_part_transform(o,p->node_part[i],matrix);if(e)goto fail;
  struct ssx3_player_rail_node *n=&nodes[count++];n->attachment=p->node_object[i];n->material_part=p->node_part[i];
  memcpy(n->position,matrix+12,16);
  for(unsigned j=0;j<4;j++)memcpy(n->other_vectors[j],render->zero_vector,16);
  if(cls==SSX3_PLAYER_FLOAT_RAIL)memcpy(n->other_vectors[2],n->position,16);
 }
 if(count<3){e=ENODATA;goto fail;}
 if(cls==SSX3_PLAYER_SPRING_RAIL)for(size_t i=0;i+1<count;i++)
  _mm_storeu_ps(nodes[i].other_vectors[0],_mm_sub_ps(_mm_loadu_ps(nodes[i+1].position),_mm_loadu_ps(nodes[i].position)));
 e=ssx3_player_rail_finish_script(rail,process,p->flags,nodes,count);if(e)goto fail;
 memcpy(rail->control_words,p->controls,sizeof rail->control_words);
 *created=1;*out=rail;return 0;
 fail:
 if(rail){rail->update_failure=e;ssx3_player_rail_close(&rail,scene);if(rail)*out=rail;}
 return e;
}
