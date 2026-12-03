#include "native_animation_runtime.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum ssx3_animation_runtime_result ssx3_animation_runtime_open_selection(struct ssx3_animation_runtime *runtime)
{
 if(!runtime||runtime->selection)return SSX3_ANIMATION_RUNTIME_INVALID;
 runtime->selection=ssx3_animation_selection_create();
 return runtime->selection?SSX3_ANIMATION_RUNTIME_OK:SSX3_ANIMATION_RUNTIME_NOMEM;
}
void ssx3_animation_runtime_close_selection(struct ssx3_animation_runtime *runtime)
{if(runtime)ssx3_animation_selection_destroy(&runtime->selection);}
enum ssx3_animation_runtime_result ssx3_animation_runtime_open_mapping(struct ssx3_animation_runtime *runtime)
{
 if(!runtime||runtime->mapping)return SSX3_ANIMATION_RUNTIME_INVALID;
 struct ssx3_animation_process *mapping=calloc(1,sizeof *mapping);
 if(!mapping)return SSX3_ANIMATION_RUNTIME_NOMEM;
 ssx3_animation_process_initialize(mapping,runtime->registry);
 runtime->mapping=mapping;return SSX3_ANIMATION_RUNTIME_OK;
}
enum ssx3_animation_runtime_result ssx3_animation_runtime_open_registry(struct ssx3_animation_runtime *runtime)
{
 if(!runtime||!runtime->mapping||runtime->registry)return SSX3_ANIMATION_RUNTIME_INVALID;
 struct ssx3_animation_registry *registry=calloc(1,sizeof *registry);
 if(!registry)return SSX3_ANIMATION_RUNTIME_NOMEM;
 int error=ssx3_animation_registry_open(registry);
 if(error){runtime->native_error=error;free(registry);return SSX3_ANIMATION_RUNTIME_NATIVE;}
 runtime->registry=registry;runtime->mapping->registry=registry;
 error=ssx3_animation_source_construct(&runtime->front_end,runtime->mapping,registry);
 if(error){runtime->native_error=error;return SSX3_ANIMATION_RUNTIME_NATIVE;}
 return SSX3_ANIMATION_RUNTIME_OK;
}
static enum ssx3_animation_runtime_result source_result(struct ssx3_animation_runtime *runtime,
 enum ssx3_animation_runtime_result result)
{
 runtime->native_error=runtime->front_end.native_error;
 return result;
}
enum ssx3_animation_runtime_result ssx3_animation_runtime_load_front_end(
 struct ssx3_animation_runtime *runtime,struct ssx3_native_file_channel *channel,const int *live_priority)
{
 if(!runtime)return SSX3_ANIMATION_RUNTIME_INVALID;
 return source_result(runtime,ssx3_animation_source_load(&runtime->front_end,channel,live_priority,"|data/char/fe.afl"));
}
enum ssx3_animation_runtime_result ssx3_animation_runtime_unload_front_end(
 struct ssx3_animation_runtime *runtime,struct ssx3_native_file_channel *channel)
{
 if(!runtime)return SSX3_ANIMATION_RUNTIME_INVALID;
 return source_result(runtime,ssx3_animation_source_unload(&runtime->front_end,channel));
}
enum ssx3_animation_runtime_result ssx3_animation_runtime_cleanup_archive(
 struct ssx3_animation_runtime *runtime,struct ssx3_native_file_channel *channel)
{
 if(!runtime)return SSX3_ANIMATION_RUNTIME_INVALID;
 return source_result(runtime,ssx3_animation_source_cleanup_archive(&runtime->front_end,channel));
}
enum ssx3_animation_runtime_result ssx3_animation_runtime_close_registry(struct ssx3_animation_runtime *runtime)
{
 if(!runtime||!runtime->registry)return SSX3_ANIMATION_RUNTIME_INVALID;
 if(runtime->front_end.bank||runtime->front_end.file.bytes||runtime->front_end.file.file||runtime->front_end.archive||runtime->front_end.archive_request_live)
  return SSX3_ANIMATION_RUNTIME_BUSY;
 /* The enclosing process has joined users and excludes new admissions. A
  * refused close must not consume its FE source while another source/asset
  * still owns the registry. Test that boundary under the real registry gate. */
 int preflight=ssx3_animation_registry_enter(runtime->registry);
 if(preflight){runtime->native_error=preflight;return SSX3_ANIMATION_RUNTIME_NATIVE;}
 unsigned own=runtime->front_end.registry==runtime->registry?1u:0u;
 int occupied=runtime->registry->source_owners!=own;
 for(unsigned i=0;i<255;i++)if(runtime->registry->bank[i])occupied=1;
 preflight=ssx3_animation_registry_leave(runtime->registry);
 if(preflight){runtime->native_error=preflight;return SSX3_ANIMATION_RUNTIME_NATIVE;}
 if(occupied)return SSX3_ANIMATION_RUNTIME_BUSY;
 enum ssx3_animation_runtime_result retired=ssx3_animation_source_destruct(&runtime->front_end);
 if(retired!=SSX3_ANIMATION_RUNTIME_OK)return source_result(runtime,retired);
 int error=ssx3_animation_registry_close(runtime->registry);
 if(error){
  /* No successful registry retirement occurred. Restore the FE source borrow
   * on the still-live registry if an unexpected native close failure arose. */
  int rebound=ssx3_animation_source_construct(&runtime->front_end,runtime->mapping,runtime->registry);
  runtime->native_error=rebound?rebound:error;
  return error==EBUSY&&!rebound?SSX3_ANIMATION_RUNTIME_BUSY:SSX3_ANIMATION_RUNTIME_NATIVE;
 }
 if(runtime->mapping)runtime->mapping->registry=NULL;
 free(runtime->registry);runtime->registry=NULL;runtime->front_end.registry=NULL;return SSX3_ANIMATION_RUNTIME_OK;
}
enum ssx3_animation_runtime_result ssx3_animation_runtime_close_mapping(struct ssx3_animation_runtime *runtime)
{
 if(!runtime||!runtime->mapping)return SSX3_ANIMATION_RUNTIME_INVALID;
 if(runtime->registry||runtime->front_end.bank||runtime->front_end.file.bytes||runtime->front_end.file.file||runtime->front_end.archive||runtime->front_end.archive_request_live)
  return SSX3_ANIMATION_RUNTIME_BUSY;
 free(runtime->mapping);runtime->mapping=NULL;runtime->front_end.mapping=NULL;return SSX3_ANIMATION_RUNTIME_OK;
}
