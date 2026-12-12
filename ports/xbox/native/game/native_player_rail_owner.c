#include "native_grid_actor_timing.h"
#include "native_player_rail_owner.h"
#include "native_player_rail_coefficients.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_grid_replay_object.h"
#include "native_grid_actor_process.h"
#include "native_renderer_numeric.h"
#include "native_replay_frames.h"
#include <xmmintrin.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
static void release_node_objects(struct ssx3_player_rail *r)
{
 struct ssx3_grid_object **objects=r->node_objects;r->node_objects=NULL;if(!objects)return;
 for(size_t i=0;i<r->count;i++)if(objects[i])ssx3_grid_object_query_release(objects[i]);
 free(objects);
}
static void release_object(struct ssx3_player_rail *r)
{
 struct ssx3_grid_object *object=r->object;r->object=NULL;
 if(object)ssx3_grid_object_query_release(object);
}
static void destroy(void *owner)
{
 struct ssx3_player_rail *r=owner;
 ssx3_grid_actor_process_detach(&r->actor);
 ssx3_grid_actor_destroy_binding(&r->actor);
 release_node_objects(r);release_object(r);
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
 if(r->source_class==SSX3_PLAYER_FLOAT_RAIL){
  if(count>SIZE_MAX/sizeof *r->node_objects)return EOVERFLOW;
  r->node_objects=calloc(count,sizeof *r->node_objects);if(!r->node_objects)return ENOMEM;
  for(size_t i=0;i<count;i++){uint32_t key;memcpy(&key,&nodes[i].attachment,4);
   struct ssx3_grid_object *o=ssx3_grid_replay_object(r->world,r->object_pool,key);if(!o)return ENODEV;
   if(!ssx3_grid_object_query_retain(o))return EBUSY;r->node_objects[i]=o;
  }
 }
 for(size_t i=0;i<count-1;i++)ssx3_player_rail_coefficients(process->basis,
  nodes[i?i-1:0].position,nodes[i].position,nodes[i+1].position,
  nodes[i+2<count?i+2:count-1].position,r->curves[i]);
 if(!ssx3_scene_spatial_insert(r->scene->roots,&r->spatial,2,&r->box))return ENOMEM;
 r->registered=1;return 0;
}
static int allocate(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,struct ssx3_grid_object *object)
{
 if(!slot||*slot||!scene||!world||!object)return EINVAL;
 struct ssx3_player_rail *r=calloc(1,sizeof *r);if(!r)return ENOMEM;
 r->lifetime.references=1;r->lifetime.destroy=destroy;r->lifetime.owner=r;
 r->scene=scene;r->world=world;r->object_pool=pool;r->spatial.kind=3;r->spatial.lifetime=&r->lifetime;
 if(!ssx3_grid_object_query_retain(object)){destroy(r);return EBUSY;}
 r->object=object;*slot=r;return 0;
}
int ssx3_player_rail_begin_script(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,struct ssx3_grid_object *object,struct ssx3_grid_actor_process *actors,enum ssx3_player_rail_class cls)
{
 if(!actors||!actors->changes||(cls!=SSX3_PLAYER_FLOAT_RAIL&&cls!=SSX3_PLAYER_SPRING_RAIL))return EINVAL;
 int e=allocate(slot,scene,world,pool,object);if(e)return e;struct ssx3_player_rail *r=*slot;r->source_class=cls;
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
 struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,struct ssx3_grid_object *object,const struct ssx3_player_rail_process *process,
 uint32_t flags,const struct ssx3_player_rail_node *nodes,size_t count)
{
 int e=allocate(slot,scene,world,pool,object);if(e)return e;
 e=finish(*slot,process,flags,nodes,count);
 if(e){struct ssx3_player_rail *r=*slot;*slot=NULL;ssx3_scene_spatial_lifetime_release(&r->lifetime);}
 return e;
}
int ssx3_player_rail_close(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene)
{
 if(!slot||!*slot||!scene||(*slot)->scene!=scene)return EINVAL;
 struct ssx3_player_rail *r=*slot;int admission=ssx3_grid_actor_retire_admit(&r->actor);if(admission)return admission;r->retiring=1;
 if(r->registered){++scene->revision;if(!ssx3_scene_spatial_remove(scene->roots,&r->spatial,2,&r->box))return EIO;r->registered=0;}
 ssx3_grid_actor_process_detach(&r->actor);ssx3_grid_actor_destroy_binding(&r->actor);
 release_node_objects(r);release_object(r);
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&r->lifetime);return 0;
}

static uint32_t le32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p)
{uint32_t word=le32(p);float out;memcpy(&out,&word,4);return out;}
int ssx3_player_rail_open_serialized(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,struct ssx3_grid_object *object,struct ssx3_grid_actor_process *actors,unsigned bucket,uint32_t source_id,uint32_t object_flags,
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
 int e=allocate(slot,scene,world,pool,object);
 if(e){free(nodes);return e;}
 struct ssx3_player_rail *rail=*slot;rail->source_class=cls;
 e=ssx3_grid_actor_process_restore(actors,&rail->actor,bucket,cls==SSX3_PLAYER_FLOAT_RAIL?20u:21u,source_id);
 if(!e)e=ssx3_grid_actor_restore_rail(&rail->actor,rail,object,
  cls==SSX3_PLAYER_FLOAT_RAIL?SSX3_GRID_ACTOR_FLOAT_RAIL:SSX3_GRID_ACTOR_SPRING_RAIL,object_flags);
 if(!e)e=finish(rail,process,le32(h+4),nodes,count);
 free(nodes);
 if(e){rail->update_failure=e;ssx3_player_rail_close(slot,scene);return e;}
 (*slot)->header_words[0]=le32(h+8);(*slot)->header_words[1]=le32(h+12);
 for(unsigned i=0;i<3;i++)(*slot)->control_words[i]=le32(c+4*i);
 return 0;
}

int ssx3_player_rail_restore_stream(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,struct ssx3_grid_actor_process *actors,unsigned bucket,
 const struct ssx3_player_rail_process *process,const void *data,size_t size,size_t *consumed)
{
 if(!slot||*slot||!world||!data||!consumed)return EINVAL;
 *consumed=0;
 if(size<16+0x30+12)return EINVAL;
 const unsigned char *b=data;uint32_t type=le32(b),id=le32(b+4),selector=le32(b+8);
 unsigned cls=type&0xffffu;if(cls!=20&&cls!=21)return EINVAL;
 struct ssx3_grid_object *object=ssx3_grid_replay_object(world,pool,selector);if(!object)return ENODEV;
 if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 int32_t count;uint32_t raw=le32(b+16);memcpy(&count,&raw,4);
 if(count<3)return ENODATA;
 size_t stride=cls==20?0x50u:0x60u,at=16+0x30+12;
 if((size_t)count>(size-at)/stride)return EINVAL;
 size_t record_bytes=(size_t)count*stride;
 int e=ssx3_player_rail_open_serialized(slot,scene,world,pool,object,actors,bucket,id,le32(b+12),
  process,cls==20?SSX3_PLAYER_FLOAT_RAIL:SSX3_PLAYER_SPRING_RAIL,b+16,0x30,b+16+0x30,12,b+at,record_bytes);
 if(e)return e;
 (*slot)->actor.source_flags=(unsigned short)(type>>16);
 *consumed=at+record_bytes;return 0;
}

static void rail_write32(unsigned char *p,uint32_t value)
{p[0]=(unsigned char)value;p[1]=(unsigned char)(value>>8);p[2]=(unsigned char)(value>>16);p[3]=(unsigned char)(value>>24);}
int ssx3_player_rail_replay_write(const struct ssx3_player_rail *r,struct ssx3_replay_frame *f)
{
 if(!r||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!r->actor.bound||r->retiring)return EINVAL;
 if(r->actor.process&&r->actor.process->physics_rate&&!ssx3_grid_timing_writing(r->actor.process,f))return EBUSY;
 unsigned cls=r->source_class==SSX3_PLAYER_FLOAT_RAIL?20u:r->source_class==SSX3_PLAYER_SPRING_RAIL?21u:0u;
 if(!cls||r->actor.source_class!=cls||!r->object||r->actor.object!=r->object||r->object->actor!=&r->actor||r->object->retired||!r->registered||!r->nodes||!r->curves)return ENODATA;
 if(r->update_failure)return r->update_failure;if(r->count<3||r->count>INT32_MAX)return ERANGE;
 if(!r->world||ssx3_grid_replay_object(r->world,r->object_pool,r->object->draw.lighting_subject.handle)!=r->object)return ENODATA;
 if(cls==20){if(!r->node_objects)return ENODATA;for(size_t i=0;i<r->count;i++){uint32_t key;memcpy(&key,&r->nodes[i].attachment,4);
  if(!r->node_objects[i]||ssx3_grid_replay_object(r->world,r->object_pool,key)!=r->node_objects[i])return ENODATA;}}
 unsigned char header[76];rail_write32(header,cls|((uint32_t)r->actor.source_flags<<16));rail_write32(header+4,r->actor.source_id);
 rail_write32(header+8,r->object->draw.lighting_subject.handle);rail_write32(header+12,r->object->draw.lighting_subject.flags);
 rail_write32(header+16,(uint32_t)r->count);rail_write32(header+20,r->flags);
 for(unsigned i=0;i<2;i++)rail_write32(header+24+4*i,r->header_words[i]);
 memcpy(header+32,r->box.minimum,16);memcpy(header+48,r->box.maximum,16);
 for(unsigned i=0;i<3;i++)rail_write32(header+64+4*i,r->control_words[i]);
 int e=ssx3_replay_frame_write(f,header,sizeof header);if(e)return e;
 unsigned vectors=cls==20?4u:5u,position=cls==20?2u:0u;uint32_t stride=cls==20?80u:96u;
 for(size_t i=0;i<r->count;i++){
  const struct ssx3_player_rail_node *node=&r->nodes[i];unsigned char row[96];unsigned other=0;
  for(unsigned v=0;v<vectors;v++)memcpy(row+v*16,v==position?node->position:node->other_vectors[other++],16);
  memcpy(row+vectors*16,&node->attachment,4);memcpy(row+vectors*16+4,&node->material_part,4);
  for(unsigned j=0;j<2;j++)rail_write32(row+vectors*16+8+4*j,node->source_words[j]);
  e=ssx3_replay_frame_write(f,row,stride);if(e)return e;
 }
 return 0;
}
int ssx3_player_rail_replay_restore(struct ssx3_player_rail **slot,struct ssx3_scene_spatial_owner *scene,
 struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,struct ssx3_grid_actor_process *actors,unsigned bucket,
 const struct ssx3_player_rail_process *process,struct ssx3_replay_frame *f)
{
 if(!slot||*slot||!scene||!world||!actors||!process||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(actors->physics_rate)return EBUSY;
 unsigned char header[76];int e=ssx3_replay_frame_read(f,header,sizeof header);if(e)return e;
 unsigned cls=le32(header)&0xffffu;if(cls!=20&&cls!=21)return EINVAL;
 uint32_t count=le32(header+16);if(count<3||count>INT32_MAX)return ERANGE;
 size_t stride=cls==20?80u:96u,offset=(size_t)(f->read_cursor-f->payload);
 if(offset>f->bytes||count>(f->bytes-offset)/stride)return ENODATA;
 size_t bytes=(size_t)count*stride;if(bytes>SIZE_MAX-sizeof header)return EOVERFLOW;
 unsigned char *record=malloc(sizeof header+bytes);if(!record)return ENOMEM;memcpy(record,header,sizeof header);
 e=ssx3_replay_frame_read(f,record+sizeof header,(uint32_t)bytes);
 if(!e){size_t consumed=0;e=ssx3_player_rail_restore_stream(slot,scene,world,pool,actors,bucket,process,record,sizeof header+bytes,&consumed);
  if(!e&&consumed!=sizeof header+bytes)e=EIO;}
 free(record);return e;
}
