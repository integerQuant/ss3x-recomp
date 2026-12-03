#include "native_grid_surface_effect_snapshot.h"
#include "native_grid_surface_effect_manager.h"
#include "native_grid_surface_effect_geometry.h"
#include "native_grid_object_quad.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_grid_dynamic_object_pool.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_world.h"
#include "native_game_process_context.h"
#include "native_renderer_owner.h"
#include "native_renderer_numeric.h"
#include "native_replay_frames.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
_Static_assert(sizeof(struct ssx3_surface_effect_configuration)==88, "surface snapshot configuration width");
struct ssx3_surface_effect_snapshot_restore {
 struct ssx3_surface_effect_manager *manager;
 struct ssx3_replay_frame *frame;
 struct ssx3_surface_effect_entry entries[15];
 unsigned stage,index,member,commit;
 int32_t count;
 int error;
};
static uint32_t get32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(unsigned char *p,uint32_t v)
{p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);}
static struct ssx3_grid_object *resolve(struct ssx3_surface_effect_manager *m,uint32_t key)
{
 if(key==UINT32_MAX||!m->parent||!m->parent->world)return NULL;
 struct ssx3_native_gameplay_state *game=m->parent;
 struct ssx3_grid_world *world=&game->world->parent.grid.world;
 unsigned category=(uint8_t)key;size_t index=key>>8;
 if(game->dynamic_objects&&category==game->dynamic_objects->category){
  struct ssx3_grid_object *object=ssx3_grid_dynamic_object_find(game->dynamic_objects,key);
  if(object)return object;
 }
 struct ssx3_world_resource_collection *collection=category==255?world->shared:category<world->category_count?world->categories[category]:NULL;
 return collection&&collection->slots[3]&&index<collection->count[3]?collection->slots[3][index].object:NULL;
}
static int admitted(struct ssx3_surface_effect_manager *m)
{
 if(!m||!m->parent||!m->parent->constructed||!m->process||!m->render||!m->render->renderer)return EINVAL;
 if(m->retiring||m->pending_add||m->pending_release||m->snapshot_active)return EBUSY;
 return 0;
}
int ssx3_surface_effect_snapshot_write(struct ssx3_surface_effect_manager *m,struct ssx3_replay_frame *frame)
{
 int error=admitted(m);if(error)return error;if(!frame)return EINVAL;
 for(unsigned i=0;i<15;i++){
  struct ssx3_surface_effect_entry *entry=&m->entries[i];
  if(entry->object_count>60||entry->object_count>INT32_MAX)return ERANGE;
  unsigned char header[96];memcpy(header,&entry->config,88);
  put32(header+88,entry->model_key);put32(header+92,(uint32_t)entry->object_count);
  error=ssx3_replay_frame_write(frame,header,96);if(error)return error;
  for(size_t j=0;j<entry->object_count;j++){
   uint32_t key=entry->objects[j]?entry->objects[j]->draw.lighting_subject.handle:UINT32_MAX;
   unsigned char bytes[4];put32(bytes,key);error=ssx3_replay_frame_write(frame,bytes,4);if(error)return error;
  }
 }
 return 0;
}
static int release_entry(struct ssx3_surface_effect_entry *entry)
{
 if(!ssx3_mesh_strip_effect_release(&entry->strip))return EBUSY;
 for(size_t i=0;i<entry->object_count;i++)if(entry->objects[i])ssx3_grid_object_query_release(entry->objects[i]);
 entry->object_count=0;memset(entry->objects,0,sizeof entry->objects);return 0;
}
static int build_entry(struct ssx3_surface_effect_snapshot_restore *restore,struct ssx3_surface_effect_entry *entry)
{
 struct ssx3_surface_effect_manager *m=restore->manager;
 if(!entry->objects[0]||!entry->objects[0]->model)return ENODATA;
 if(entry->config.flags[2])return ENOTSUP;
 entry->columns=8;
 enum ssx3_numeric_order a=ssx3_native_original_compare_f32(entry->config.low[2],0.01f);
 enum ssx3_numeric_order b=ssx3_native_original_compare_f32(entry->config.low[3],0.01f);
 entry->rows=(a==SSX3_NUM_LESS&&b==SSX3_NUM_LESS)?2:5;
 entry->column_denominator=7.0f;entry->row_denominator=(float)(entry->rows-1);
 for(unsigned i=0;i<4;i++)entry->phase[i]=ssx3_native_pc24_store_extended(ssx3_game_random_range(&m->render->random,0.0f,1.0f));
 entry->scroll[0]=entry->scroll[1]=0.0f;
 struct ssx3_grid_object_quad quad;int error=ssx3_grid_object_read_quad(entry->objects[0],0,&quad);if(error)return error;
 if(!ssx3_renderer_create_mesh_strip(m->render->renderer,8,entry->rows,&entry->strip.drawable))return EIO;
 size_t vertices=(size_t)entry->rows*8;
 entry->strip.positions=malloc(vertices*3*sizeof(float));if(!entry->strip.positions)return ENOMEM;
 struct ssx3_surface_effect_geometry geometry;
 error=ssx3_surface_effect_geometry_initial(&geometry,&quad,entry->rows);if(error)return error;
 memcpy(entry->strip.positions,geometry.positions,vertices*3*sizeof(float));float positions[40][3];
 error=ssx3_surface_effect_geometry_animate(&geometry,&entry->config,entry->phase,m->current,m->process->surface_effect_tuning.wave,m->process->player.sine_table,positions);if(error)return error;
 if(!ssx3_native_mesh_strip_update_all(entry->strip.drawable,&positions[0][0],vertices*3*sizeof(float),&geometry.colors[0][0],vertices*4*sizeof(float),&geometry.uv[0][0],vertices*2*sizeof(float)))return EIO;
 return 0;
}
static int failed(struct ssx3_surface_effect_snapshot_restore *restore,int error)
{if(!restore->error)restore->error=error?error:EIO;return restore->error;}
int ssx3_surface_effect_snapshot_restore(struct ssx3_surface_effect_snapshot_restore **slot,struct ssx3_surface_effect_manager *m,struct ssx3_replay_frame *frame,int *completed)
{
 if(!slot||!m||!frame||!completed)return EINVAL;*completed=0;
 struct ssx3_surface_effect_snapshot_restore *restore=*slot;
 if(restore&&(restore->manager!=m||restore->frame!=frame))return EBUSY;
 if(restore&&restore->error)return restore->error;
 if(!restore){
  int error=admitted(m);if(error)return error;
  if(m->actor_borrowers)return EBUSY;
  for(unsigned i=0;i<15;i++)if(m->entries[i].object_count&&!m->entries[i].snapshot_restored)return EBUSY;
  restore=calloc(1,sizeof *restore);if(!restore)return ENOMEM;
  restore->manager=m;restore->frame=frame;restore->stage=1;++m->actor_borrowers;m->snapshot_active=1;*slot=restore;
 }
 while(restore->index<15){
  struct ssx3_surface_effect_entry *entry=&restore->entries[restore->index];
  if(restore->stage==1){
   unsigned char header[96];int error=ssx3_replay_frame_read(frame,header,96);if(error)return failed(restore,error);
   memcpy(&entry->config,header,88);entry->model_key=get32(header+88);
   uint32_t bits=get32(header+92);memcpy(&restore->count,&bits,4);
   if(restore->count<0||restore->count>60)return failed(restore,ERANGE);
   entry->frame_parity=m->entries[restore->index].frame_parity;restore->member=0;restore->stage=2;
  }
  while(restore->member<(unsigned)restore->count){
   unsigned char bytes[4];int error=ssx3_replay_frame_read(frame,bytes,4);if(error)return failed(restore,error);
   struct ssx3_grid_object *object=resolve(m,get32(bytes));if(!object)return failed(restore,ENODATA);
   if(!ssx3_grid_object_query_retain(object))return failed(restore,EBUSY);
   entry->objects[entry->object_count++]=object;++restore->member;
  }
  if(restore->count){int error=build_entry(restore,entry);if(error)return failed(restore,error);}
  ++restore->index;restore->stage=1;
 }
 while(restore->commit<15){
  struct ssx3_surface_effect_entry *entry=&m->entries[restore->commit];
  int error=release_entry(entry);if(error)return error;
  *entry=restore->entries[restore->commit];entry->snapshot_restored=entry->object_count!=0;
  memset(&restore->entries[restore->commit],0,sizeof *entry);++restore->commit;
 }
 m->snapshot_active=0;--m->actor_borrowers;free(restore);*slot=NULL;*completed=1;return 0;
}
int ssx3_surface_effect_snapshot_error(const struct ssx3_surface_effect_snapshot_restore *restore)
{return restore?restore->error:0;}
int ssx3_surface_effect_snapshot_abort(struct ssx3_surface_effect_snapshot_restore **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_surface_effect_snapshot_restore *restore=*slot;
 for(unsigned i=restore->commit;i<15;i++){int error=release_entry(&restore->entries[i]);if(error)return error;}
 int error=restore->error;restore->manager->snapshot_active=0;--restore->manager->actor_borrowers;free(restore);*slot=NULL;return error;
}
