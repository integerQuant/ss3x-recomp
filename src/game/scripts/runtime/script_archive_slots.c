#include "scripts/runtime/script_archive_slots.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int ssx3_native_script_archive_slots_open(struct ssx3_native_script_archive_slots *owner,struct ssx3_native_file_channel *channel,int *error)
{
 if(!owner||owner->channel||!channel||!error)return 0;*error=0;
 if(!ssx3_script_archive_record_pool_open(&owner->records,0x100u,error))return 0;
 for(unsigned i=0;i<10;i++)owner->slots[i].number=-1;
 owner->channel=channel;return 1;
}
int ssx3_native_script_archive_slots_close(struct ssx3_native_script_archive_slots *owner,int *error)
{
 if(!owner||!owner->channel||!error)return 0;*error=0;
 for(unsigned i=0;i<10;i++)if(owner->slots[i].retiring||owner->slots[i].joining||owner->slots[i].publishing||owner->slots[i].operation||owner->slots[i].archive||owner->slots[i].publication||owner->slots[i].unindexed||owner->slots[i].borrowed_backing){*error=EBUSY;return 0;}
 int cleared=ssx3_script_archive_record_pool_clear_roots(&owner->records,error);
 if(owner->records.retire_error&&!owner->retire_error)owner->retire_error=owner->records.retire_error;
 if(!cleared)return 0;
 if(!ssx3_script_archive_record_pool_close(&owner->records,error))return 0;
 owner->channel=NULL;return 1;
}
static int begin(struct ssx3_native_script_archive_slots *owner,int32_t number,struct ssx3_scene_backing *backing,size_t offset,size_t bytes,struct ssx3_native_script_archive_slot **out,struct ssx3_native_file_result *result)
{
 if(!owner||!owner->channel||!out||*out||!result)return 0;
 struct ssx3_native_script_archive_slot *slot=NULL;
 for(unsigned i=2;i<10;i++)if(!owner->slots[i].retiring&&!owner->slots[i].joining&&!owner->slots[i].publishing&&!owner->slots[i].operation&&!owner->slots[i].archive&&!owner->slots[i].publication&&!owner->slots[i].unindexed&&!owner->slots[i].borrowed_backing){slot=&owner->slots[i];break;}
 if(!slot){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=ENOSPC};return 0;}
 int length=snprintf(slot->path,sizeof slot->path,"data/scripts/scdat.big|data/scripts/%08d.big",(int)number);
 if(length<0||(size_t)length>=sizeof slot->path){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID,.native_error=EOVERFLOW};return 0;}
 slot->number=number;
 void *destination=NULL;
 if(backing){size_t capacity=ssx3_scene_backing_size(backing);
  if(offset>capacity||bytes>capacity-offset||bytes>INT32_MAX){slot->number=-1;*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID,.native_error=ERANGE};return 0;}
  if(!ssx3_scene_backing_retain(backing)){slot->number=-1;*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EOVERFLOW};return 0;}
  slot->borrowed_backing=backing;slot->borrowed_offset=offset;
  destination=(unsigned char *)ssx3_scene_backing_data(backing)+offset;
 }
 int started=backing?ssx3_native_async_file_start(&slot->operation,owner->channel,slot->path,destination,bytes,result):
  ssx3_native_async_file_start_allocated(&slot->operation,owner->channel,slot->path,result);
 if(slot->operation){++owner->pending;*out=slot;}
 else {ssx3_scene_backing_release(&slot->borrowed_backing);slot->number=-1;}
 return started;
}
int ssx3_native_script_archive_begin(struct ssx3_native_script_archive_slots *owner,int32_t number,struct ssx3_native_script_archive_slot **out,struct ssx3_native_file_result *result)
{return begin(owner,number,NULL,0,0,out,result);}
int ssx3_native_script_archive_begin_buffer(struct ssx3_native_script_archive_slots *owner,int32_t number,struct ssx3_scene_backing *backing,size_t offset,size_t bytes,struct ssx3_native_script_archive_slot **out,struct ssx3_native_file_result *result)
{if(!backing)return 0;return begin(owner,number,backing,offset,bytes,out,result);}
int ssx3_native_script_archive_begin_main(struct ssx3_native_script_archive_slots *owner,struct ssx3_native_file_result *result)
{
 if(!owner||!owner->channel||!result)return 0;
 struct ssx3_native_script_archive_slot *slot=&owner->slots[0];
 if(slot->retiring||slot->joining||slot->publishing||slot->operation||slot->archive||slot->publication||slot->unindexed||slot->borrowed_backing){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EBUSY};return 0;}
 memcpy(slot->path,"data/scripts/scdat.big|data/scripts/scdat_main.big",sizeof "data/scripts/scdat.big|data/scripts/scdat_main.big");
 slot->number=0;
 int started=ssx3_native_async_file_start_allocated(&slot->operation,owner->channel,slot->path,result);
 if(slot->operation)++owner->pending;else slot->number=-1;
 return started;
}
int ssx3_native_script_archive_begin_course(struct ssx3_native_script_archive_slots *owner,const char *section,struct ssx3_native_file_result *result)
{
 if(!owner||!owner->channel||!section||!result)return 0;
 struct ssx3_native_script_archive_slot *slot=&owner->slots[1];
 if(slot->retiring||slot->joining||slot->publishing||slot->operation||slot->archive||slot->publication||slot->unindexed||slot->borrowed_backing){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_RESOURCE,.native_error=EBUSY};return 0;}
 int n=snprintf(slot->path,sizeof slot->path,"data/scripts/scdat.big|data/scripts/scdat_%s.big",section);
 if(n<0||(size_t)n>=sizeof slot->path){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID,.native_error=EOVERFLOW};return 0;}
 /* F8B40 supplies -1 as F7B80 source key, independent of slot 1. */
 slot->number=-1;
 int started=ssx3_native_async_file_start_allocated(&slot->operation,owner->channel,slot->path,result);
 if(slot->operation)++owner->pending;else slot->number=-1;
 return started;
}
static int join_slot(struct ssx3_native_script_archive_slots *owner,struct ssx3_native_script_archive_slot *slot,struct ssx3_native_file_result *result,int *error)
{
 if(!owner||!slot||!result||!error)return 0;*error=0;*result=(struct ssx3_native_file_result){0};
 int found=0;for(unsigned i=0;i<10;i++)if(slot==&owner->slots[i]){found=1;break;}
 if(!found){*error=EINVAL;return 0;}
 if(slot->retiring){*error=EBUSY;return 0;}
 if(slot->operation){
  size_t transferred=0;
  if(!ssx3_native_async_file_join(slot->operation,&transferred,result)){*error=result->native_error?result->native_error:EIO;return 0;}
  if(!ssx3_native_async_file_can_publish(slot->operation)){*error=ECANCELED;return 0;}
  if(slot->borrowed_backing)slot->borrowed_bytes=transferred;
  else if(!ssx3_native_async_file_take_buffer(slot->operation,&slot->unindexed,&slot->unindexed_bytes)){*error=EBUSY;return 0;}
  if(!ssx3_native_async_file_close(&slot->operation,result)){*error=result->native_error?result->native_error:EIO;return 0;}
  --owner->pending;
 }
 if(!slot->archive&&slot->borrowed_backing){
  int n=snprintf(slot->publication_name,sizeof slot->publication_name,"async%08d",(int)slot->number);
  if(n<0||(size_t)n>=sizeof slot->publication_name){*error=EOVERFLOW;return 0;}
  int e=ssx3_native_owned_archive_open_backing(&slot->archive,slot->borrowed_backing,slot->borrowed_offset,slot->borrowed_bytes);
  if(e){*error=e;return 0;}
 }
 if(!slot->archive&&slot->unindexed){
  int n=snprintf(slot->publication_name,sizeof slot->publication_name,"async%08d",(int)slot->number);
  if(n<0||(size_t)n>=sizeof slot->publication_name){*error=EOVERFLOW;return 0;}
  int e=ssx3_native_owned_archive_open(&slot->archive,&slot->unindexed,slot->unindexed_bytes);if(e){*error=e;return 0;}slot->unindexed_bytes=0;
 }
 if(!slot->archive){*error=EINVAL;return 0;}return 1;
}
int ssx3_native_script_archive_join(struct ssx3_native_script_archive_slots *owner,struct ssx3_native_script_archive_slot *slot,struct ssx3_native_file_result *result,int *error)
{
 if(!owner||!slot||!result||!error)return 0;*error=0;
 int found=0;for(unsigned i=0;i<10;i++)if(slot==&owner->slots[i]){found=1;break;}
 if(!found){*error=EINVAL;return 0;}
 if(slot->retiring||slot->joining||slot->publishing){*error=EBUSY;return 0;}
 slot->joining=1;int ok=join_slot(owner,slot,result,error);slot->joining=0;return ok;
}
static int publish_slot(struct ssx3_native_script_archive_slots *owner,struct ssx3_native_script_archive_slot *slot,struct ssx3_animation_assets *animations,struct ssx3_script_sound_resources *sounds,struct ssx3_native_startup_script_index *scripts,const int32_t *source_key,int *error)
{
 if(!owner||!slot||!slot->archive||!animations||!sounds||!scripts||!source_key||!error)return 0;*error=0;
 int found=0;for(unsigned i=0;i<10;i++)if(slot==&owner->slots[i]){found=1;break;}if(!found){*error=EINVAL;return 0;}
 if(slot->retiring){*error=EBUSY;return 0;}
 if(!slot->publication&&!ssx3_script_archive_publication_open(&slot->publication,slot->archive,slot->publication_name,animations,source_key,sounds,scripts,&owner->records,error))return 0;
 return ssx3_script_archive_publication_continue(slot->publication,error);
}
int ssx3_native_script_archive_publish(struct ssx3_native_script_archive_slots *owner,struct ssx3_native_script_archive_slot *slot,struct ssx3_animation_assets *animations,struct ssx3_script_sound_resources *sounds,struct ssx3_native_startup_script_index *scripts,const int32_t *source_key,int *error)
{
 if(!owner||!slot||!error)return 0;*error=0;
 int found=0;for(unsigned i=0;i<10;i++)if(slot==&owner->slots[i]){found=1;break;}
 if(!found){*error=EINVAL;return 0;}
 if(slot->retiring||slot->joining||slot->publishing){*error=EBUSY;return 0;}
 slot->publishing=1;slot->publication_incomplete=1;
 int ok=publish_slot(owner,slot,animations,sounds,scripts,source_key,error);
 if(ok)slot->publication_incomplete=0;slot->publishing=0;return ok;
}
int ssx3_native_script_archive_finish(struct ssx3_native_script_archive_slots *owner,struct ssx3_native_script_archive_slot *slot,struct ssx3_animation_assets *animations,struct ssx3_script_sound_resources *sounds,struct ssx3_native_startup_script_index *scripts,const int32_t *source_key,struct ssx3_native_file_result *result,int *error)
{
 if(!ssx3_native_script_archive_join(owner,slot,result,error))return 0;
 return ssx3_native_script_archive_publish(owner,slot,animations,sounds,scripts,source_key,error);
}
static int close_slot(struct ssx3_native_script_archive_slots *owner,struct ssx3_native_script_archive_slot *slot,
 struct ssx3_native_file_result *result,struct ssx3_script_close_outcome *out)
{
 if(slot->operation){struct ssx3_native_async_file_retirement child={0};int error=0;
  if(slot->close_stage==0){int32_t game_result=0;
   error=ssx3_native_async_file_stop_continue(slot->operation,&game_result,&child);
   if(child.operation_error&&!slot->operation_error)slot->operation_error=child.operation_error;
   if(child.cleanup_error&&!slot->close_error)slot->close_error=child.cleanup_error;
   if(!child.completed)return error?error:EBUSY;slot->close_stage=1;
  }
  if(slot->close_stage==1){size_t transferred=0;
   error=ssx3_native_async_file_retire_continue(slot->operation,&transferred,result,&child);
   if(child.operation_error&&!slot->operation_error)slot->operation_error=child.operation_error;
   if(child.cleanup_error&&!slot->close_error)slot->close_error=child.cleanup_error;
   if(!child.completed)return error?error:EBUSY;slot->close_stage=2;
  }
  if(slot->close_stage==2){error=ssx3_native_async_file_close_continue(&slot->operation,result,&child);
   if(child.operation_error&&!slot->operation_error)slot->operation_error=child.operation_error;
   if(child.cleanup_error&&!slot->close_error)slot->close_error=child.cleanup_error;
   if(!child.completed)return error?error:EBUSY;--owner->pending;slot->close_stage=3;
  }
 }
 if(slot->publication){int done=0,error=ssx3_script_archive_publication_close_continue(&slot->publication,&done);
  int first=ssx3_script_archive_publication_close_error(slot->publication);
  if(first&&!slot->close_error)slot->close_error=first;
  if(slot->close_error&&!owner->retire_error)owner->retire_error=slot->close_error;
  if(!done)return error?error:EBUSY;
  if(error&&!slot->close_error)slot->close_error=error;
 }
 if(slot->close_error&&!owner->retire_error)owner->retire_error=slot->close_error;
 out->cleanup_error=slot->close_error;out->operation_error=slot->operation_error;
 ssx3_native_owned_archive_release(&slot->archive);ssx3_scene_backing_release(&slot->borrowed_backing);free(slot->unindexed);
 memset(slot,0,sizeof *slot);slot->number=-1;out->completed=1;return out->cleanup_error;
}
int ssx3_native_script_archive_close_continue(struct ssx3_native_script_archive_slots *owner,struct ssx3_native_script_archive_slot *slot,
 struct ssx3_native_file_result *result,struct ssx3_script_close_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_script_close_outcome){0};
 if(!owner||!slot||!result)return EINVAL;*result=(struct ssx3_native_file_result){0};
 int found=0;for(unsigned i=0;i<10;i++)if(slot==&owner->slots[i]){found=1;break;}
 if(!found)return EINVAL;
 out->cleanup_error=slot->close_error;out->operation_error=slot->operation_error;
 if(slot->closing)return EBUSY;
 if(slot->joining||slot->publishing){slot->retiring=1;return EBUSY;}
 slot->retiring=1;slot->closing=1;
 int error=close_slot(owner,slot,result,out);slot->closing=0;
 if(!out->completed){out->cleanup_error=slot->close_error;out->operation_error=slot->operation_error;}
 if(out->cleanup_error&&!owner->retire_error)owner->retire_error=out->cleanup_error;
 return error;
}
int ssx3_native_script_archive_close(struct ssx3_native_script_archive_slots *owner,struct ssx3_native_script_archive_slot *slot,
 struct ssx3_native_file_result *result,int *error)
{
 if(!error)return 0;struct ssx3_script_close_outcome out={0};int current=ssx3_native_script_archive_close_continue(owner,slot,result,&out);
 *error=out.operation_error?out.operation_error:current;return out.completed&&!*error;
}
