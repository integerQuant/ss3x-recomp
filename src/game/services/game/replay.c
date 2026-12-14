#include "services/game/game_services_internal.h"
#include "services/game/game_services_data.h"
#include "services/process/game_process_context.h"
#include "frontend/riders/character_process.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "replay/replay_frames.h"
#include "scripts/world/process.h"
#include "scripts/world/replay.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>

struct wscript_replay_service_call {struct services_call base;struct ssx3_wscript_process *script;struct ssx3_replay_frame *frame;int restore;};
static void wscript_replay_service_on_source(void *context)
{
 struct wscript_replay_service_call *call=context;struct ssx3_game_services_owner *owner=call->base.owner;
 if(!owner->ready||owner->closing||owner->state_load_loan||owner->active_calls){call->base.native_error=EBUSY;return;}
 if(!owner->process||!owner->process->gameplay||!owner->process->gameplay->world||!call->script->map_process||call->script->map_process->parent!=&owner->process->gameplay->world->parent){call->base.native_error=EINVAL;return;}
 ++owner->active_calls;
 call->base.native_error=call->restore?ssx3_wscript_replay_restore(call->script,call->frame):ssx3_wscript_replay_write(call->script,call->frame);
 call->base.result=call->base.native_error==0;--owner->active_calls;
}
static int wscript_replay_service_run(struct ssx3_game_services_owner *owner,struct ssx3_wscript_process *script,struct ssx3_replay_frame *frame,int restore)
{
 if(!owner||!script||!frame)return EINVAL;struct wscript_replay_service_call call={.base={.owner=owner},.script=script,.frame=frame,.restore=restore};int error=0;
 return ssx3_game_services_invoke(&call.base,wscript_replay_service_on_source,&error)?0:error?error:EIO;
}
int ssx3_game_services_wscript_replay_write(struct ssx3_game_services_owner *owner,struct ssx3_wscript_process *script,struct ssx3_replay_frame *frame)
{return wscript_replay_service_run(owner,script,frame,0);}
int ssx3_game_services_wscript_replay_restore(struct ssx3_game_services_owner *owner,struct ssx3_wscript_process *script,struct ssx3_replay_frame *frame)
{return wscript_replay_service_run(owner,script,frame,1);}

_Static_assert(sizeof(struct ssx3_character_record)==12, "record layout");
_Static_assert(offsetof(struct ssx3_character_record,value)==4, "record values");
_Static_assert(sizeof(struct ssx3_character_mode_slot)==3, "mode slot layout");
struct replay_service_call {struct services_call base;struct ssx3_replay_frame *frame;int restore;};
static int replay_service_transfer(struct replay_service_call *call,void *bytes,uint32_t count)
{
 return call->restore?ssx3_replay_frame_read(call->frame,bytes,count):ssx3_replay_frame_write(call->frame,bytes,count);
}
_Static_assert(sizeof(struct ssx3_game_random)==24,"game random size");
_Static_assert(offsetof(struct ssx3_game_random,accumulator)==0,"game random accumulator");
_Static_assert(offsetof(struct ssx3_game_random,sum1)==4,"game random sum1");
_Static_assert(offsetof(struct ssx3_game_random,sum2)==8,"game random sum2");
_Static_assert(offsetof(struct ssx3_game_random,sum3)==12,"game random sum3");
_Static_assert(offsetof(struct ssx3_game_random,sum4)==16,"game random sum4");
_Static_assert(offsetof(struct ssx3_game_random,counter)==20,"game random counter");
static void replay_process_on_source(void *context)
{
 struct replay_service_call *call=context;struct ssx3_game_services_owner *owner=call->base.owner;
 if(!owner->ready||owner->closing||owner->state_load_loan||owner->active_calls){call->base.native_error=EBUSY;return;}
 if(!owner->process){call->base.native_error=ENODATA;return;}++owner->active_calls;
 struct ssx3_native_game_process_context *process=owner->process;struct ssx3_game_random random=process->gameplay_random;
 uint32_t class6=process->actor_counters.next_class6_id,id=process->actor_counters.next_id;
 int e=replay_service_transfer(call,&random,24);if(e)goto done;if(call->restore)process->gameplay_random=random;
 e=replay_service_transfer(call,&class6,4);if(e)goto done;if(call->restore)process->actor_counters.next_class6_id=class6;
 e=replay_service_transfer(call,&id,4);if(e)goto done;if(call->restore)process->actor_counters.next_id=id;
 done:call->base.native_error=e;call->base.result=e==0;--owner->active_calls;
}
static int replay_process_run(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame,int restore)
{
 if(!owner||!frame)return EINVAL;struct replay_service_call call={.base={.owner=owner},.frame=frame,.restore=restore};int error=0;
 return ssx3_game_services_invoke(&call.base,replay_process_on_source,&error)?0:error?error:EIO;
}
int ssx3_game_services_replay_process_write(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame)
{return replay_process_run(owner,frame,0);}
int ssx3_game_services_replay_process_restore(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame)
{return replay_process_run(owner,frame,1);}
static int replay_service_profile(struct ssx3_character_process *characters,unsigned selection,unsigned *profile,unsigned *character)
{
 if(selection>=19||characters->active_selections[selection]>=6)return ERANGE;
 const struct ssx3_character_selection *item=&characters->selections[characters->active_selections[selection]];
 int32_t category=item->identity==-1?2:(int32_t)(item->flags&1u);
 if(item->character<0||item->character>=10)return ERANGE;
 *profile=(unsigned)category;*character=(unsigned)item->character;return 0;
}
static void replay_service_on_source(void *context)
{
 struct replay_service_call *call=context;struct ssx3_game_services_owner *owner=call->base.owner;
 ++owner->active_calls;
 if(!ssx3_game_services_ensure_source(owner)){ssx3_game_services_finish_call(&call->base);return;}
 int error=0;uint32_t provider=0;
 while(provider<3&&owner->providers[provider]!=owner->current)++provider;
 if(provider>=3){error=EINVAL;goto done;}
 error=replay_service_transfer(call,&provider,4);if(error)goto done;
 if(provider>=3){error=ERANGE;goto done;}
 if(call->restore)owner->current=owner->providers[provider];
 struct ssx3_character_process *characters=owner->current->characters;
 if(!characters){error=ENODATA;goto done;}
 for(unsigned kind=0;kind<14;kind++){
  int present=0;error=ssx3_game_services_kind_existing_source(owner,kind,&present);if(error)goto done;
  if(!present)continue;
  if(kind==10){
   unsigned category,character;error=replay_service_profile(characters,0,&category,&character);if(error)goto done;
   struct ssx3_character_settings *settings=&characters->profiles[0][character];
   error=replay_service_transfer(call,settings->records,0x114);if(error)goto done;
   error=replay_service_transfer(call,settings->descriptors,0x160);if(error)goto done;
   error=replay_service_transfer(call,&owner->services[10]->writable,1);if(error)goto done;
  }else if(kind==12){
   int32_t count=(int32_t)characters->active_selections[12];
   error=replay_service_transfer(call,&count,4);if(error)goto done;
   if(count>19){error=ERANGE;goto done;}
   for(int32_t i=0;i<count;i++){
    unsigned category,character;error=replay_service_profile(characters,(unsigned)i,&category,&character);if(error)goto done;
    struct ssx3_character_settings *settings=&characters->profiles[category][character];
    for(unsigned j=0;j<10;j++){
     error=replay_service_transfer(call,&settings->mode_slots[j],3);if(error)goto done;
    }
   }
  }
 }
done:
 call->base.native_error=error;call->base.result=error==0;--owner->active_calls;
}
static int replay_service_run(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame,int restore)
{
 if(!owner||!frame)return EINVAL;
 struct replay_service_call call={.base={.owner=owner},.frame=frame,.restore=restore};int error=0;
 return ssx3_game_services_invoke(&call.base,replay_service_on_source,&error)?0:error?error:EIO;
}
static void replay_scan_on_source(void *context)
{
 struct replay_service_call *call=context;struct ssx3_game_services_owner *owner=call->base.owner;
 if(!owner->ready||owner->closing||owner->state_load_loan||owner->active_calls){call->base.native_error=EBUSY;return;}
 if(!owner->process||!owner->current){call->base.native_error=ENODATA;return;}
 ++owner->active_calls;
 unsigned char bytes[0x160];uint32_t provider;int32_t count=0;int e=ssx3_replay_frame_read(call->frame,bytes,32);
 if(!e)e=ssx3_replay_frame_read(call->frame,&provider,4);
 if(!e&&provider>=3)e=ERANGE;
 struct ssx3_character_process *characters=!e&&owner->providers[provider]?owner->providers[provider]->characters:NULL;
 if(!e&&!characters)e=ENODATA;
 if(!e&&owner->services[10]){
  unsigned profile,character;e=replay_service_profile(characters,0,&profile,&character);
  if(!e)e=ssx3_replay_frame_read(call->frame,bytes,0x114);
  if(!e)e=ssx3_replay_frame_read(call->frame,bytes,0x160);
  if(!e)e=ssx3_replay_frame_read(call->frame,bytes,1);
 }
 if(!e&&owner->services[12]){
  e=ssx3_replay_frame_read(call->frame,&count,4);if(!e&&count>19)e=ERANGE;
  for(int32_t i=0;!e&&i<count;i++){
   unsigned profile,character;e=replay_service_profile(characters,(unsigned)i,&profile,&character);
   if(!e)e=ssx3_replay_frame_read(call->frame,bytes,30);
  }
 }
 call->base.native_error=e;call->base.result=!e;--owner->active_calls;
}
int ssx3_game_services_replay_scan(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame)
{
 if(!owner||!frame)return EINVAL;
 struct replay_service_call call={.base={.owner=owner},.frame=frame};int error=0;
 return ssx3_game_services_invoke(&call.base,replay_scan_on_source,&error)?0:error?error:EIO;
}
int ssx3_game_services_replay_write(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame)
{return replay_service_run(owner,frame,0);}
int ssx3_game_services_replay_restore(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame)
{return replay_service_run(owner,frame,1);}

struct replay_file_service_call {struct services_call base;const void *borrower;const void **bytes;size_t *size;int release;};
static void replay_file_on_source(void *context)
{
 struct replay_file_service_call *c=context;struct ssx3_game_services_owner *o=c->base.owner;
 if(!o->ready||o->closing||o->state_load_loan){c->base.native_error=EBUSY;return;}
 if(c->release){if(o->replay_file_borrower!=c->borrower){c->base.native_error=EINVAL;return;}if(!o->data){c->base.native_error=ENODATA;return;}
  ssx3_game_services_data_stream_close(o->data);o->replay_file_borrower=NULL;c->base.result=1;return;}
 if(o->replay_file_borrower&&o->replay_file_borrower!=c->borrower){c->base.native_error=EBUSY;return;}
 if(!o->data||(!o->replay_file_borrower&&!o->data->save_status)){c->base.native_error=ENODATA;return;}
 if(!ssx3_game_services_data_stream_view(o->data,c->bytes,c->size)){c->base.native_error=ENODATA;return;}o->replay_file_borrower=c->borrower;c->base.result=1;
}
int ssx3_game_services_state_buffer_view(struct ssx3_game_services_owner *o,const void *borrower,const void **bytes,size_t *size)
{
 if(!o||!borrower||!bytes||!size)return EINVAL;*bytes=NULL;*size=0;struct replay_file_service_call c={.base={.owner=o},.borrower=borrower,.bytes=bytes,.size=size};int e=0;
 return ssx3_game_services_invoke(&c.base,replay_file_on_source,&e)?0:e?e:EIO;
}
int ssx3_game_services_replay_file_release(struct ssx3_game_services_owner *o,const void *borrower)
{
 if(!o||!borrower)return EINVAL;struct replay_file_service_call c={.base={.owner=o},.borrower=borrower,.release=1};int e=0;
 return ssx3_game_services_invoke(&c.base,replay_file_on_source,&e)?0:e?e:EIO;
}
