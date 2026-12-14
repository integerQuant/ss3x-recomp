#include "frontend/equipment/bolt_catalog.h"
#include "services/io/scene_sync_io.h"
#include <stdlib.h>
#include <limits.h>
#include <errno.h>
enum ssx3_bolt_result ssx3_bolt_catalog_load(struct ssx3_bolt_catalog *owner,
 struct ssx3_native_file_channel *channel,const int *live_priority)
{
 if(!owner||!channel||!live_priority)return SSX3_BOLT_INVALID;
 if(owner->loaded)return SSX3_BOLT_OK;
 if(owner->loading_bytes||owner->loading_file)return SSX3_BOLT_BUSY;
 uint32_t size=0;
 if(!ssx3_native_file_path_info(channel,NULL,"data/char/boltxbx.dat",&size,&owner->last_failure))return SSX3_BOLT_FILE;
 if(!size||size>INT32_MAX)return SSX3_BOLT_INVALID;
 owner->loading_bytes=malloc(size);
 if(!owner->loading_bytes){owner->last_failure.native_error=ENOMEM;return SSX3_BOLT_NOMEM;}
 owner->loading_size=size;owner->loading_priority=*live_priority;
 if(!ssx3_scene_sync_read_attempt(channel,"data/char/boltxbx.dat",owner->loading_bytes,size,
     owner->loading_priority,&owner->loading_file,&owner->last_failure))return SSX3_BOLT_FILE;
 enum ssx3_bolt_result result=ssx3_bolt_catalog_decode(owner,owner->loading_bytes,owner->loading_size);
 if(result!=SSX3_BOLT_OK)return result;
 free(owner->loading_bytes);owner->loading_bytes=NULL;owner->loading_size=0;return SSX3_BOLT_OK;
}
enum ssx3_bolt_result ssx3_bolt_catalog_close(struct ssx3_bolt_catalog *owner,
 struct ssx3_native_file_channel *channel)
{
 if(!owner)return SSX3_BOLT_INVALID;
 if(owner->equipment_owners||owner->borrowers)return SSX3_BOLT_BUSY;
 if(owner->loading_file&&(!channel||!ssx3_scene_sync_close(channel,owner->loading_priority,
     &owner->loading_file,&owner->last_failure)))return SSX3_BOLT_FILE;
 free(owner->loading_bytes);owner->loading_bytes=NULL;owner->loading_size=0;
 return ssx3_bolt_catalog_close_decoded(owner);
}
