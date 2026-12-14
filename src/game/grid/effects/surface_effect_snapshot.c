#include "grid/effects/surface_effect_snapshot.h"
#include "grid/effects/surface_effect_manager.h"
#include "grid/effects/surface_effect_geometry.h"
#include "grid/objects/object_quad.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "replay/grid_replay_object.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "services/process/game_process_context.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "replay/replay_frames.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
_Static_assert(sizeof(struct ssx3_surface_effect_configuration)==88, "surface snapshot configuration width");
struct ssx3_surface_effect_snapshot_restore {
 struct ssx3_surface_effect_manager *manager;
 struct ssx3_replay_frame *frame;
 struct ssx3_surface_effect_entry entries[15];
 uint32_t keys[15][60],counts[15];
 unsigned stage,index,member,commit,aborting,abort_commit,abort_entry;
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
 return ssx3_grid_replay_object(&game->world->parent.grid.world,game->dynamic_objects,key);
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
 struct ssx3_grid_object *object=NULL;
 for(size_t i=0;i<entry->object_count;i++)if(entry->objects[i]){object=entry->objects[i];break;}
 return ssx3_surface_effect_entry_build_prepared(restore->manager,entry,object);
}
static int failed(struct ssx3_surface_effect_snapshot_restore *restore,int error)
{if(!restore->error)restore->error=error?error:EIO;return restore->error;}
int ssx3_surface_effect_snapshot_retire_members(struct ssx3_surface_effect_manager *m,unsigned *cursor,int *completed)
{
 if(!m||!cursor||!completed||*cursor>15)return EINVAL;*completed=0;
 if(m->retiring||m->snapshot_active)return EBUSY;
 while(*cursor<15){struct ssx3_surface_effect_entry *entry=&m->entries[*cursor];
  int error=release_entry(entry);if(error)return error;
  entry->snapshot_restored=0;
  if(m->pending_add==entry){m->pending_add=NULL;m->pending_add_object=NULL;}
  if(m->pending_release==entry){m->pending_release=NULL;m->pending_model_key=0;m->pending_handle=0;}
  ++*cursor;
 }
 *completed=1;return 0;
}
int ssx3_surface_effect_snapshot_prepare(struct ssx3_surface_effect_snapshot_restore **slot,struct ssx3_surface_effect_manager *m,struct ssx3_replay_frame *frame,int *prepared)
{
 if(!slot||!m||!frame||!prepared)return EINVAL;*prepared=0;
 struct ssx3_surface_effect_snapshot_restore *restore=*slot;
 if(restore&&(restore->manager!=m||restore->frame!=frame))return EBUSY;
 if(restore&&restore->error)return restore->error;if(restore&&restore->aborting)return EBUSY;
 if(!restore){
  int error=admitted(m);if(error)return error;if(m->actor_borrowers)return EBUSY;
  restore=calloc(1,sizeof *restore);if(!restore)return ENOMEM;
  restore->manager=m;restore->frame=frame;restore->stage=1;++m->actor_borrowers;m->snapshot_active=1;*slot=restore;
 }
 if(restore->stage>=3){*prepared=1;return 0;}
 while(restore->index<15){
  struct ssx3_surface_effect_entry *entry=&restore->entries[restore->index];
  if(restore->stage==1){
   unsigned char header[96];int error=ssx3_replay_frame_read(frame,header,96);if(error)return failed(restore,error);
   memcpy(&entry->config,header,88);entry->model_key=get32(header+88);
   uint32_t bits=get32(header+92);memcpy(&restore->count,&bits,4);
   if(restore->count<0||restore->count>60)return failed(restore,ERANGE);
   restore->counts[restore->index]=(uint32_t)restore->count;
   entry->frame_parity=m->entries[restore->index].frame_parity;restore->member=0;restore->stage=2;
  }
  while(restore->member<(unsigned)restore->count){
   unsigned char bytes[4];int error=ssx3_replay_frame_read(frame,bytes,4);if(error)return failed(restore,error);
   restore->keys[restore->index][restore->member++]=get32(bytes);
  }
  if(restore->count){int error=ssx3_surface_effect_entry_prepare(m,entry);if(error)return failed(restore,error);}
  ++restore->index;restore->stage=1;
 }
 restore->index=restore->member=0;restore->stage=3;*prepared=1;return 0;
}
int ssx3_surface_effect_snapshot_finish(struct ssx3_surface_effect_snapshot_restore **slot,int *completed)
{
 if(!slot||!*slot||!completed)return EINVAL;*completed=0;
 struct ssx3_surface_effect_snapshot_restore *restore=*slot;
 struct ssx3_surface_effect_manager *m=restore->manager;
 if(restore->error)return restore->error;if(restore->aborting)return EBUSY;if(restore->stage<3)return EBUSY;
 while(restore->index<15){struct ssx3_surface_effect_entry *entry=&restore->entries[restore->index];
  while(restore->member<restore->counts[restore->index]){
   uint32_t key=restore->keys[restore->index][restore->member];struct ssx3_grid_object *object=key==UINT32_MAX?NULL:resolve(m,key);
   if(key!=UINT32_MAX&&!object)return failed(restore,ENODATA);
   if(object&&!ssx3_grid_object_query_retain(object))return failed(restore,EBUSY);
   entry->objects[entry->object_count++]=object;++restore->member;
  }
  if(entry->object_count){int error=build_entry(restore,entry);if(error)return failed(restore,error);}
  ++restore->index;restore->member=0;
 }
 while(restore->commit<15){struct ssx3_surface_effect_entry *entry=&m->entries[restore->commit];
  int error=release_entry(entry);if(error)return error;
  *entry=restore->entries[restore->commit];entry->snapshot_restored=entry->object_count!=0;
  memset(&restore->entries[restore->commit],0,sizeof *entry);++restore->commit;
 }
 m->snapshot_active=0;--m->actor_borrowers;free(restore);*slot=NULL;*completed=1;return 0;
}
int ssx3_surface_effect_snapshot_restore(struct ssx3_surface_effect_snapshot_restore **slot,struct ssx3_surface_effect_manager *m,struct ssx3_replay_frame *frame,int *completed)
{
 if(!completed)return EINVAL;*completed=0;int prepared=0;
 int error=ssx3_surface_effect_snapshot_prepare(slot,m,frame,&prepared);if(error)return error;
 return prepared?ssx3_surface_effect_snapshot_finish(slot,completed):EBUSY;
}

int ssx3_surface_effect_snapshot_error(const struct ssx3_surface_effect_snapshot_restore *restore)
{return restore?restore->error:0;}
int ssx3_surface_effect_snapshot_abort_continue(struct ssx3_surface_effect_snapshot_restore **slot,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!slot||!*slot)return EINVAL;struct ssx3_surface_effect_snapshot_restore *restore=*slot;
 out->operation_error=restore->error;
 if(!restore->aborting){restore->aborting=1;restore->abort_entry=restore->commit;}
 while(restore->abort_commit<restore->commit){struct ssx3_surface_effect_entry *entry=&restore->manager->entries[restore->abort_commit];
  int error=release_entry(entry);if(error)return error;entry->snapshot_restored=0;++restore->abort_commit;}
 while(restore->abort_entry<15){int error=release_entry(&restore->entries[restore->abort_entry]);if(error)return error;++restore->abort_entry;}
 restore->manager->snapshot_active=0;--restore->manager->actor_borrowers;free(restore);*slot=NULL;out->completed=1;return 0;
}
int ssx3_surface_effect_snapshot_abort(struct ssx3_surface_effect_snapshot_restore **slot)
{struct ssx3_sound_cancel_outcome out={0};int error=ssx3_surface_effect_snapshot_abort_continue(slot,&out);return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;}
