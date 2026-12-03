#include "native_player_rail_owner.h"
#include "native_player_rail_coefficients.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_grid_actor_process.h"
#include "native_renderer_numeric.h"
#include <xmmintrin.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
static void destroy(void *owner)
{
 struct ssx3_player_rail *r=owner;
 ssx3_grid_actor_process_detach(&r->actor);
 ssx3_grid_actor_destroy_binding(&r->actor);
 if(r->object)ssx3_grid_object_query_release(r->object);
 free(r->nodes);free(r->curves);free(r);
}
static int finish(struct ssx3_player_rail *r,const struct ssx3_player_rail_process *process,
 uint32_t flags,const struct ssx3_player_rail_node *nodes,size_t count)
{
 if(!r||!r->scene||!process||!nodes||r->nodes||r->registered)return EINVAL;
 if(count<3)return ENODATA;
 if(count>INT32_MAX||count>SIZE_MAX/sizeof *nodes||(count-1)>SIZE_MAX/sizeof(float[16]))return EOVERFLOW;
 r->flags=flags;r->count=count;
 memcpy(r->box.minimum,nodes[0].position,sizeof r->box.minimum);
 memcpy(r->box.maximum,nodes[0].position,sizeof r->box.maximum);
 for(size_t i=1;i<count;i++)for(unsigned k=0;k<3;k++){
  if(ssx3_native_original_compare_f32(r->box.minimum[k],nodes[i].position[k])==SSX3_NUM_GREATER)r->box.minimum[k]=nodes[i].position[k];
  if(ssx3_native_original_compare_f32(r->box.maximum[k],nodes[i].position[k])==SSX3_NUM_LESS)r->box.maximum[k]=nodes[i].position[k];
 }
 __m128 extent=_mm_set_ps(0,200,200,200);
 _mm_storeu_ps(r->box.minimum,_mm_sub_ps(_mm_loadu_ps(r->box.minimum),extent));
 _mm_storeu_ps(r->box.maximum,_mm_add_ps(_mm_loadu_ps(r->box.maximum),extent));
 r->nodes=malloc(count*sizeof *r->nodes);r->curves=malloc((count-1)*sizeof *r->curves);
 if(!r->nodes||!r->curves)return ENOMEM;
 memcpy(r->nodes,nodes,count*sizeof *nodes);
 for(size_t i=0;i<count-1;i++)ssx3_player_rail_coefficients(process->basis,
  nodes[i?i-1:0].position,nodes[i].position,nodes[i+1].position,
  nodes[i+2<count?i+2:count-1].position,r->curves[i]);
 if(!ssx3_scene_spatial_insert(r->scene->roots,&r->spatial,2,&r->box))return ENOMEM;
 r->registered=1;return 0;
}
static int allocate(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_object *object)
{
 if(!slot||*slot||!scene||!object)return EINVAL;
 struct ssx3_player_rail *r=calloc(1,sizeof *r);if(!r)return ENOMEM;
 r->lifetime.references=1;r->lifetime.destroy=destroy;r->lifetime.owner=r;
 r->scene=scene;r->spatial.kind=3;r->spatial.lifetime=&r->lifetime;
 if(!ssx3_grid_object_query_retain(object)){destroy(r);return EBUSY;}
 r->object=object;*slot=r;return 0;
}
int ssx3_player_rail_begin_script(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_object *object,struct ssx3_grid_actor_process *actors,enum ssx3_player_rail_class cls)
{
 if(!actors||!actors->changes||(cls!=SSX3_PLAYER_FLOAT_RAIL&&cls!=SSX3_PLAYER_SPRING_RAIL))return EINVAL;
 int e=allocate(slot,scene,object);if(e)return e;struct ssx3_player_rail *r=*slot;r->source_class=cls;
 e=ssx3_grid_actor_process_construct(actors,&r->actor,1,cls==SSX3_PLAYER_FLOAT_RAIL?20u:21u);if(e)return e;
 enum ssx3_grid_actor_kind kind=cls==SSX3_PLAYER_FLOAT_RAIL?SSX3_GRID_ACTOR_FLOAT_RAIL:SSX3_GRID_ACTOR_SPRING_RAIL;
 e=ssx3_grid_actor_bind_rail(&r->actor,r,object,kind);if(e)return e;
 if(!(object->draw.lighting_subject.flags&0x100u))e=ssx3_grid_actor_change_enqueue(actors->changes,object);
 return e;
}
int ssx3_player_rail_finish_script(struct ssx3_player_rail *r,const struct ssx3_player_rail_process *process,
 uint32_t flags,const struct ssx3_player_rail_node *nodes,size_t count)
{return finish(r,process,flags,nodes,count);}
int ssx3_player_rail_open(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_object *object,const struct ssx3_player_rail_process *process,
 uint32_t flags,const struct ssx3_player_rail_node *nodes,size_t count)
{
 int e=allocate(slot,scene,object);if(e)return e;
 e=finish(*slot,process,flags,nodes,count);
 if(e){struct ssx3_player_rail *r=*slot;*slot=NULL;ssx3_scene_spatial_lifetime_release(&r->lifetime);}
 return e;
}
int ssx3_player_rail_close(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene)
{
 if(!slot||!*slot||!scene)return EINVAL;
 struct ssx3_player_rail *r=*slot;int admission=ssx3_grid_actor_retire_admit(&r->actor);if(admission)return admission;r->retiring=1;
 if(r->registered){++scene->revision;if(!ssx3_scene_spatial_remove(scene->roots,&r->spatial,2,&r->box))return EIO;r->registered=0;}
 ssx3_grid_actor_process_detach(&r->actor);ssx3_grid_actor_destroy_binding(&r->actor);
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&r->lifetime);return 0;
}

static uint32_t le32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p)
{uint32_t word=le32(p);float out;memcpy(&out,&word,4);return out;}
int ssx3_player_rail_open_serialized(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_object *object,struct ssx3_grid_actor_process *actors,unsigned bucket,uint32_t source_id,uint32_t object_flags,
 const struct ssx3_player_rail_process *process,enum ssx3_player_rail_class cls,
 const void *header,size_t header_size,const void *controls,size_t control_size,const void *records,size_t records_size)
{
 if(!slot||*slot||!scene||!object||!actors||!process||!header||!controls||!records)return EINVAL;
 if(cls!=SSX3_PLAYER_FLOAT_RAIL&&cls!=SSX3_PLAYER_SPRING_RAIL)return EINVAL;
 if(header_size<0x30||control_size<12)return EINVAL;
 const unsigned char *h=header,*c=controls,*bytes=records;uint32_t raw=le32(h);int32_t signed_count;
 memcpy(&signed_count,&raw,4);if(signed_count<3)return ENODATA;
 size_t count=(size_t)signed_count,stride=cls==SSX3_PLAYER_FLOAT_RAIL?0x50u:0x60u;
 if(count>records_size/stride||count>SIZE_MAX/sizeof(struct ssx3_player_rail_node))return EINVAL;
 struct ssx3_player_rail_node *nodes=calloc(count,sizeof *nodes);if(!nodes)return ENOMEM;
 for(size_t i=0;i<count;i++){
  const unsigned char *row=bytes+i*stride;struct ssx3_player_rail_node *node=&nodes[i];
  unsigned vectors=cls==SSX3_PLAYER_FLOAT_RAIL?4u:5u,position=cls==SSX3_PLAYER_FLOAT_RAIL?2u:0u,other=0;
  for(unsigned v=0;v<vectors;v++){
   float *dst=v==position?node->position:node->other_vectors[other++];
   for(unsigned lane=0;lane<4;lane++)dst[lane]=f32(row+v*16+lane*4);
  }
  const unsigned char *tail=row+vectors*16;uint32_t word=le32(tail);
  memcpy(&node->attachment,&word,4);word=le32(tail+4);memcpy(&node->material_part,&word,4);
  node->source_words[0]=le32(tail+8);node->source_words[1]=le32(tail+12);
 }
 int e=allocate(slot,scene,object);
 if(e){free(nodes);return e;}
 struct ssx3_player_rail *rail=*slot;rail->source_class=cls;
 e=ssx3_grid_actor_process_restore(actors,&rail->actor,bucket,cls==SSX3_PLAYER_FLOAT_RAIL?20u:21u,source_id);
 if(!e)e=ssx3_grid_actor_restore_rail(&rail->actor,rail,object,
  cls==SSX3_PLAYER_FLOAT_RAIL?SSX3_GRID_ACTOR_FLOAT_RAIL:SSX3_GRID_ACTOR_SPRING_RAIL,object_flags);
 if(!e)e=finish(rail,process,le32(h+4),nodes,count);
 free(nodes);
 if(e){int cleanup=ssx3_player_rail_close(slot,scene);return cleanup?cleanup:e;}
 (*slot)->header_words[0]=le32(h+8);(*slot)->header_words[1]=le32(h+12);
 for(unsigned i=0;i<3;i++)(*slot)->control_words[i]=le32(c+4*i);
 return 0;
}

int ssx3_player_rail_restore_stream(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_world *world,struct ssx3_grid_actor_process *actors,unsigned bucket,
 const struct ssx3_player_rail_process *process,const void *data,size_t size,size_t *consumed)
{
 if(!slot||*slot||!world||!data||!consumed)return EINVAL;
 *consumed=0;
 if(size<16+0x30+12)return EINVAL;
 const unsigned char *b=data;uint32_t type=le32(b),id=le32(b+4),selector=le32(b+8);
 unsigned cls=type&0xffffu;if(cls!=20&&cls!=21)return EINVAL;
 unsigned category=(unsigned char)selector;size_t index=selector>>8;
 struct ssx3_world_resource_collection *c=category==255?world->shared:
  (category<world->category_count?world->categories[category]:NULL);
 if(!c||!c->slots[3]||index>=c->count[3]||!c->slots[3][index].object)return ENODEV;
 int32_t count;uint32_t raw=le32(b+16);memcpy(&count,&raw,4);
 if(count<3)return ENODATA;
 size_t stride=cls==20?0x50u:0x60u,at=16+0x30+12;
 if((size_t)count>(size-at)/stride)return EINVAL;
 size_t record_bytes=(size_t)count*stride;
 int e=ssx3_player_rail_open_serialized(slot,scene,c->slots[3][index].object,actors,bucket,id,le32(b+12),
  process,cls==20?SSX3_PLAYER_FLOAT_RAIL:SSX3_PLAYER_SPRING_RAIL,b+16,0x30,b+16+0x30,12,b+at,record_bytes);
 if(e)return e;
 (*slot)->actor.source_flags=(unsigned short)(type>>16);
 *consumed=at+record_bytes;return 0;
}
