#include "services/saves/save_container.h"
#include "services/saves/autoload_restore.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/saves/game_save_restore.h"
#include "services/game/game_start_services.h"
#include <errno.h>

int ssx3_autoload_restore_begin(struct ssx3_autoload_restore *op,
 struct ssx3_native_first_state_process *process,enum ssx3_autoload_record_kind kind,unsigned profile,
 const void *payload,size_t bytes,const struct ssx3_native_save_result *result,int *error)
{
 if(!error)return 0;*error=0;
 if(!op||op->process||!process||!process->services||!payload||!result||
    (kind!=SSX3_AUTOLOAD_PROFILE&&kind!=SSX3_AUTOLOAD_SETTINGS)||
    (kind==SSX3_AUTOLOAD_PROFILE&&(profile>=3||bytes!=SSX3_GAME_SAVE_PROFILE_BYTES))||
    (kind==SSX3_AUTOLOAD_SETTINGS&&bytes!=SSX3_GAME_SAVE_SETTINGS_BYTES)){
  *error=EINVAL;return 0;
 }
 if(result->native_error){*error=result->native_error;return 0;}
 if(result->progress_error){*error=result->progress_error;return 0;}
 if(result->consumer_cancelled){*error=ECANCELED;return 0;}
 if(result->short_io||result->payload_bytes!=bytes||(result->header_bytes!=20&&result->header_bytes!=SSX3_SAVE_TRAILER_BYTES)||!result->signature_checked){*error=EIO;return 0;}
 *op=(struct ssx3_autoload_restore){.process=process,.payload=payload,.bytes=bytes,.kind=kind,.profile=profile};
 if(!result->signature_valid){op->result=SSX3_AUTOLOAD_RESTORE_SIGNATURE_DECLINED;op->phase=4;}
 return 1;
}

int ssx3_autoload_restore_run(struct ssx3_autoload_restore *op,int *error)
{
 if(!error)return 0;*error=0;
 if(!op||!op->process||!op->payload){*error=EINVAL;return 0;}
 if(op->phase==0){
  int accepted=0,okay=op->kind==SSX3_AUTOLOAD_PROFILE?
   ssx3_game_services_restore_profile(op->process->services,op->profile,op->payload,op->bytes,&accepted,error):
   ssx3_game_services_restore_settings(op->process->services,op->payload,op->bytes,&accepted,error);
  if(!okay){op->result=SSX3_AUTOLOAD_RESTORE_NATIVE_ERROR;return 0;}
  if(!accepted){op->result=SSX3_AUTOLOAD_RESTORE_CRC_DECLINED;op->phase=4;return 1;}
  if(op->kind==SSX3_AUTOLOAD_PROFILE&&op->process->published_frontend){
   struct ssx3_native_first_state *frontend=op->process->published_frontend;
   for(unsigned i=0;i<2;i++){
    struct ssx3_menu_actor *actor=&frontend->actors[i];
    if(actor->asset_group>=0&&actor->asset_category==(int32_t)op->profile)actor->equipment_changed=1;
   }
  }
  op->phase=op->kind==SSX3_AUTOLOAD_PROFILE?3:1;
 }
 if(op->phase==1){
  if(!ssx3_native_process_locale_settings(op->process,error)){op->result=SSX3_AUTOLOAD_RESTORE_NATIVE_ERROR;return 0;}
  op->phase=2;
 }
 if(op->phase==2){
  if(!ssx3_native_process_renderer_settings(op->process,error)){op->result=SSX3_AUTOLOAD_RESTORE_NATIVE_ERROR;return 0;}
  op->phase=3;
 }
 if(op->phase==3){op->result=SSX3_AUTOLOAD_RESTORE_APPLIED;op->phase=4;}
 return 1;
}

int ssx3_autoload_restore_release(struct ssx3_autoload_restore *op)
{
 if(!op||!op->process)return EINVAL;
 if(op->phase!=4)return EBUSY;
 *op=(struct ssx3_autoload_restore){0};
 return 0;
}
