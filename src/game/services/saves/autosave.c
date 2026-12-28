#include "services/errors/diagnostics.h"
#include "services/saves/autosave.h"
#include "gameplay/session/owner.h"
#include "replay/replay_owner.h"
#include "services/saves/save_container.h"
#include "services/saves/game_save_encode.h"
#include "services/saves/save_manager.h"
#include "services/game/game_services_internal.h"
#include "services/process/game_process_context.h"
#include "services/io/file_channel.h"
#include "frontend/startup/owner.h"
#include "platform/common/install.h"
#include <SDL.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_autosave {
 struct ssx3_native_save_device *device;
 unsigned char pending[SSX3_GAME_SAVE_PROFILE_BYTES],signature[20];
 unsigned queued,writing,finalizing;
 int error;
};
static void report(struct ssx3_native_first_state_process *p,int error)
{
 ssx3_diagnostic("autosave finished error=%d",error);
 if(error)fprintf(stderr,"Career autosave failed (error %d)\n",error);
 uint64_t deadline=SDL_GetTicks64()+(error?5000:1600);
 atomic_store(&p->autosave_notice,(deadline<<2)|(error?3u:2u));
}
static void snapshot(void *context)
{
 struct services_call *call=context;
 struct ssx3_game_services_owner *owner=call->owner;
 struct ssx3_native_game_process_context *game=owner->process;
 call->result=1;
 if(!game||!game->frontend||game->game_mode.selection.session!=0)return;
 struct ssx3_native_first_state_process *p=game->frontend;
 if(!owner->ready||owner->closing||!owner->characters||p->save_close_active)return;
 int rider=owner->characters->selections[0].character;
 if(rider<0||rider>=10)return;
 struct ssx3_autosave *a=p->autosave;
 if(!a)a=calloc(1,sizeof *a);
 if(!a){report(p,ENOMEM);return;}
 int e=ssx3_game_save_snapshot_profile(owner->characters,0,a->pending);
 if(e){
  if(!p->autosave)free(a);
  report(p,e);
  return;
 }
 ssx3_diagnostic("autosave queued rider=%d",rider);
 a->queued=1;
 p->autosave=a;
 atomic_store(&p->autosave_notice,1);
}
void ssx3_autosave_request(struct ssx3_native_first_state_process *p)
{
 const struct ssx3_host_install *host=ssx3_host_install_current();
 if(!host||!host->autosave||!p||p->save_dir_fd!=host->saves||!p->services)return;
 struct services_call call={.owner=p->services};
 int e=0;
 if(!ssx3_game_services_invoke(&call,snapshot,&e))report(p,e?e:EIO);
}
void ssx3_autosave_rider_reward(struct ssx3_native_gameplay_state *g,int selection)
{
 if(selection||!g||!g->process||!g->replay||g->process->game_mode.selection.session)return;
 if(g->replay->state!=0&&g->replay->state<10)return;
 ssx3_autosave_request(g->process->frontend);
}
static int begin(struct ssx3_native_first_state_process *p,struct ssx3_autosave *a)
{
 a->queued=0;
 struct ssx3_save_trailer trailer;
 int e=ssx3_save_trailer_build(&trailer,ssx3_autosave_name,a->pending,sizeof a->pending,0);
 if(e)return e;
 ssx3_save_trailer_token(&trailer,a->signature);
 if(!memcmp(a->signature,p->last_autosave,sizeof a->signature))return 0;
 e=ssx3_native_save_device_open(&a->device,p->save_dir_fd);
 if(e)return e;
 if(!ssx3_native_save_device_local(a->device))return ENODEV;
 uint64_t unit,available,required;
 e=ssx3_native_save_device_capacity(a->device,&unit,&available);
 if(!e)e=ssx3_native_save_device_write_blocks(a->device,ssx3_autosave_name,sizeof a->pending,&required);
 if(e)return e;
 if(ssx3_native_save_available_blocks(unit,available)<required)return ENOSPC;
 int created=0;
 e=ssx3_native_save_device_create_profile(a->device,ssx3_autosave_name,&created);
 if(!e)e=ssx3_native_save_device_begin_data(a->device,ssx3_autosave_name,SSX3_SAVE_STORE_DATA,
    a->signature,a->pending,sizeof a->pending,NULL,NULL);
 if(!e)a->writing=1;
 return e;
}
static int advance(struct ssx3_native_first_state_process *p,struct ssx3_autosave *a)
{
 if(!a->device)return begin(p,a);
 struct ssx3_native_save_result result={0};
 int done=0,e;
 if(!a->finalizing){
  int ready=0;
  e=ssx3_native_save_device_poll_write_stage(a->device,&ready,&done,&result);
  if(e||(!ready&&!done))return e;
  if(!done){
   e=ssx3_native_save_device_finish_write(a->device);
   if(!e)a->finalizing=1;
   return e;
  }
 }else{
  e=ssx3_native_save_device_poll(a->device,&done,&result);
  if(e||!done)return e;
 }
 e=ssx3_native_save_device_retire(a->device,&result);
 if(e)return e;
 a->writing=a->finalizing=0;
 if(result.native_error)return result.native_error;
 if(result.short_io||result.consumer_cancelled||!result.published||!result.signature_checked||
    !result.signature_valid||result.payload_bytes!=sizeof a->pending||result.header_bytes!=SSX3_SAVE_TRAILER_BYTES)return EIO;
 memcpy(p->last_autosave,a->signature,sizeof a->signature);
 return 0;
}
void ssx3_autosave_update(struct ssx3_native_first_state_process *p)
{
 struct ssx3_autosave *a=p->autosave;
 if(!a)return;
 if(!a->error){
  a->error=advance(p,a);
  if(!a->error&&a->writing)return;
 }
 if(a->device){
  if(a->writing&&ssx3_native_save_device_busy(a->device)){
   int accepted=0;
   ssx3_native_save_device_cancel(a->device,&accepted);
  }
  int e=ssx3_native_save_device_close(&a->device);
  if(a->device)return;
  if(!a->error)a->error=e;
 }
 if(a->queued){
  if(a->error)report(p,a->error);
  a->writing=a->finalizing=0;a->error=0;
  return;
 }
 report(p,a->error);
 free(a);p->autosave=NULL;
}
int ssx3_autosave_drain(struct ssx3_native_first_state_process *p)
{
 while(p->autosave){
  if(!ssx3_native_file_is_designated_actor(p->files))return EPERM;
  ssx3_autosave_update(p);
  if(!p->autosave)break;
  SDL_Delay(1);
 }
 return 0;
}
