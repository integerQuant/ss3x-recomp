#include "native_scene_asset_owner.h"
#include "native_scene_asset_start.h"
#include <errno.h>
#include "native_scene_sync_io.h"
#include <string.h>
#include <stdlib.h>
#include <errno.h>

static int below_source_limit(uint32_t used,uint32_t requested)
{
 uint32_t bits=used+requested;int32_t signed_sum;
 memcpy(&signed_sum,&bits,sizeof signed_sum);
 return signed_sum<10000000;
}
static int eligible(const struct ssx3_scene_asset_entry *entry)
{return entry->bytes && !entry->use_marker && !entry->state;}

int ssx3_scene_asset_evict_for_allocation(struct ssx3_scene_asset_manager *manager,
 unsigned group,uint32_t requested)
{
 if(!manager || group>=10)return 0;
 if(below_source_limit(manager->allocation_bytes,requested))return 1;
 /* Original first releases unused entries in other groups, ascending order. */
 for(unsigned g=0;g<10;++g) {
  if(g==group)continue;
  for(unsigned i=0;i<256;++i) {
   if(!eligible(&manager->groups[g][i]))continue;
   if(!ssx3_scene_asset_evict(manager,g,i))return 0;
   if(below_source_limit(manager->allocation_bytes,requested))return 1;
  }
 }
 /* Then it repeatedly releases the oldest eligible entry in this group.
  * The source compares timestamps as unsigned and leaves the first on ties. */
 for(;;) {
  unsigned found=256;uint32_t oldest=0;
  for(unsigned i=0;i<256;++i) {
   const struct ssx3_scene_asset_entry *entry=&manager->groups[group][i];
   if(eligible(entry) && (found==256 || entry->last_use<oldest)) {
    found=i;oldest=entry->last_use;
   }
  }
  if(found==256)return 1; /* Original returns even if it cannot free enough. */
  if(!ssx3_scene_asset_evict(manager,group,found))return 0;
  if(below_source_limit(manager->allocation_bytes,requested))return 1;
 }
}

int ssx3_scene_asset_evict(struct ssx3_scene_asset_manager *manager,unsigned group,unsigned index)
{
 if(!manager || group>=10 || index>=256)return 0;
 struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
 int ok=1;
 if(entry->sync_file) {
  struct ssx3_native_file_result close_result={0};
  if(!ssx3_scene_sync_close(manager->channel,entry->sync_priority,&entry->sync_file,&close_result)) {
   manager->last_failure=close_result;ok=0;
  }
  if(entry->sync_file)return 0;
 }
 if(entry->operation && !(entry->state==2 && entry->async_active))return 0;
 if(entry->state==2 && entry->async_active) {
  if(!entry->operation)return 0;
  struct ssx3_native_file_result result={0};size_t transferred=0;
  if(!ssx3_native_async_file_join(entry->operation,&transferred,&result)) {
   manager->last_failure=result;ok=0;
  }
  struct ssx3_native_file_result close_result={0};
  if(!ssx3_native_async_file_close(&entry->operation,&close_result)) {
   if(ok)manager->last_failure=close_result;
   ok=0;
  }
  /* A failed/incomplete join must not free bytes while callbacks can touch
   * them. A completed operation may be disposed even after an I/O error. */
  if(entry->operation)return 0;
 }
 manager->allocation_bytes-=entry->allocation_size;
 ssx3_scene_backing_release(&entry->backing);
 entry->bytes=NULL;entry->allocation_size=0;entry->state=0;
 entry->path[0]=0;entry->operation=NULL;entry->async_active=0;entry->sync_priority=0;
 entry->use_marker=0;entry->related_index=-1;
 return ok;
}

static int source_remaining_nonpositive(uint32_t bits)
{
 int32_t value;memcpy(&value,&bits,sizeof value);return value<=0;
}
int ssx3_scene_asset_force_evict(struct ssx3_scene_asset_manager *manager,
 unsigned group,uint32_t requested)
{
 if(!manager || group>=10)return 0;
 uint32_t remaining=requested;
 for(unsigned g=0;g<10;++g) {
  if(g==group)continue;
  for(unsigned i=0;i<256;++i) {
   struct ssx3_scene_asset_entry *entry=&manager->groups[g][i];
   if(!eligible(entry))continue;
   remaining-=entry->allocation_size;
   if(!ssx3_scene_asset_evict(manager,g,i))return 0;
   if(source_remaining_nonpositive(remaining))return 1;
  }
 }
 for(;;) {
  unsigned found=256;uint32_t oldest=0;
  for(unsigned i=0;i<256;++i) {
   const struct ssx3_scene_asset_entry *entry=&manager->groups[group][i];
   if(eligible(entry) && (found==256 || entry->last_use<oldest)) {
    found=i;oldest=entry->last_use;
   }
  }
  if(found==256)return 1;
  remaining-=manager->groups[group][found].allocation_size;
  if(!ssx3_scene_asset_evict(manager,group,found))return 0;
  if(source_remaining_nonpositive(remaining))return 1;
 }
}

static int allocate_entry(struct ssx3_scene_asset_manager *manager,
 struct ssx3_native_file_channel *channel,unsigned group,unsigned index,uint32_t file_size)
{
 if(!manager || !channel || group>=10 || index>=256)return 0;
 struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
 if(entry->backing || entry->bytes || entry->operation || entry->sync_file || !entry->path[0] ||
    !memchr(entry->path,0,sizeof entry->path) || (manager->channel && manager->channel!=channel))return 0;
 if(!file_size || file_size>INT32_MAX) {
  manager->last_failure=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_UNSUPPORTED};
  return 0;
 }
 manager->channel=channel;
 if(!ssx3_scene_asset_evict_for_allocation(manager,group,file_size))return 0;
 struct ssx3_scene_backing *backing=ssx3_scene_backing_create(file_size);
 while(!backing) {
  uint32_t before=manager->allocation_bytes;
  if(!ssx3_scene_asset_force_evict(manager,group,file_size))return 0;
  if(manager->allocation_bytes==before) {
   manager->last_failure=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=ENOMEM};
   return 0;
  }
  backing=ssx3_scene_backing_create(file_size);
 }
 entry->backing=backing;entry->bytes=ssx3_scene_backing_data(backing);entry->allocation_size=file_size;
 manager->allocation_bytes+=file_size;
 return 1;
}
int ssx3_scene_asset_start_admitted(struct ssx3_scene_asset_manager *manager,
 struct ssx3_native_file_channel *channel,unsigned group,unsigned index,uint32_t file_size,const int32_t *live_priority)
{
 if(!live_priority)return 0;
 if(!allocate_entry(manager,channel,group,index,file_size))return 0;
 struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
 /* Original reloads this field after eviction and allocation. */
 if(entry->async_active) {
  entry->state=2;
  struct ssx3_native_file_result result={0};
  int started=ssx3_native_async_file_start(&entry->operation,channel,entry->path,
                                            entry->bytes,file_size,&result);
  ++manager->async_load_count;
  if(!started) {
   manager->last_failure=result;
   if(!entry->operation) {
    --manager->async_load_count;
    manager->allocation_bytes-=entry->allocation_size;
    ssx3_scene_backing_release(&entry->backing);entry->bytes=NULL;entry->allocation_size=0;entry->state=0;
   }
   return 0;
  }
  return 1;
 }
 entry->sync_priority=*live_priority;
 struct ssx3_native_file_result result={0};
 if(!ssx3_scene_sync_read(channel,entry->path,entry->bytes,file_size,entry->sync_priority,&entry->sync_file,&result)) {
  manager->last_failure=result;return 0;
 }
 entry->state=1;
 return 1;
}

int ssx3_scene_asset_request(struct ssx3_scene_asset_manager *manager,struct ssx3_native_file_channel *channel,unsigned group,const char *path,
 int32_t related,int reset_age,const int32_t *live_priority,int *index,int *native_error)
{
 if(!index||!native_error)return 0;*index=-1;*native_error=0;
 if(!manager||group>=10||!path||(!reset_age&&(!channel||!live_priority))){*native_error=EINVAL;return 0;}
 size_t len=strlen(path);if(len>=sizeof manager->groups[0][0].path){*native_error=ENAMETOOLONG;return 0;}
 for(unsigned i=0;i<256;i++){
  struct ssx3_scene_asset_entry *e=&manager->groups[group][i];
  if(e->path[0]&&!strcmp(e->path,path)){
   e->last_use=reset_age?0:manager->group_sequence[group]++;
   if(e->state==0)e->state=1;++e->use_marker;*index=(int)i;return 1;
  }
 }
 int selected=-1;uint32_t oldest=0;
 for(unsigned i=0;i<256;i++){
  struct ssx3_scene_asset_entry *e=&manager->groups[group][i];if(e->state)continue;
  if(!e->bytes){selected=(int)i;break;}
  if(selected<0||e->last_use<oldest){selected=(int)i;oldest=e->last_use;}
 }
 if(selected<0){*native_error=ENOSPC;return 0;}
 if(!ssx3_scene_asset_evict(manager,group,(unsigned)selected)){*native_error=EIO;return 0;}
 struct ssx3_scene_asset_entry *e=&manager->groups[group][selected];
 memcpy(e->path,path,len+1);e->related_index=related;e->async_active=1;
 e->last_use=reset_age?0:manager->group_sequence[group]++;++e->use_marker;e->state=3;*index=selected;
 int32_t active;memcpy(&active,&manager->async_load_count,sizeof active);
 if(!reset_age&&active<1&&!ssx3_scene_asset_start(manager,channel,NULL,group,(unsigned)selected,live_priority)){
  *native_error=manager->last_failure.native_error?manager->last_failure.native_error:EIO;return 0;}
 return 1;
}
