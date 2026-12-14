#include "services/process/process_services.h"
#include "services/process/actor.h"
#include "services/process/process_callbacks.h"
#include "services/process/timer_service.h"
#include <errno.h>
#include <stdlib.h>
struct ssx3_native_process_services {
 struct ssx3_native_actor *actor;struct ssx3_process_callbacks callbacks;
 struct ssx3_native_timer_service *timers;struct ssx3_native_game_scheduler *scheduler;
 struct ssx3_native_file_channel *files;
 int clock_error;
};
static int owner(struct ssx3_native_process_services *s)
{return s&&ssx3_native_actor_is_current(s->actor);}
/* A removed callback may still be executing with its original context. A
 * registered but inactive callback is also a live borrower; neither can be
 * silently erased while retiring the process-owned callback storage. */
static int ordinary_callbacks_empty(const struct ssx3_process_callbacks *callbacks)
{
 if(callbacks->registration_depth)return 0;
 for(unsigned i=0;i<16;i++)
  if(callbacks->slots[i].callback||callbacks->slots[i].active)return 0;
 return 1;
}
int ssx3_native_process_services_actor_open(struct ssx3_native_process_services **out,int *error)
{
 if(!out||*out||!error)return 0;*error=0;struct ssx3_native_process_services *s=calloc(1,sizeof *s);if(!s){*error=ENOMEM;return 0;}
 if(!ssx3_native_actor_open(&s->actor,error)){free(s);return 0;}
 ssx3_process_callbacks_init(&s->callbacks,s->actor);*out=s;return 1;
}
int ssx3_native_process_services_clock_open(struct ssx3_native_process_services *s,int *error)
{
 if(!error)return 0;*error=0;if(!owner(s)||s->scheduler){*error=EINVAL;return 0;}
 if(s->clock_error){*error=s->clock_error;return 0;}
 if(!s->timers&&!ssx3_native_timer_service_open(&s->timers,error))return 0;
 *error=ssx3_native_timer_service_status(s->timers);if(*error)return 0;
 return ssx3_native_game_scheduler_open(&s->scheduler,&s->callbacks,s->timers,error);
}
int ssx3_native_process_services_files_open(struct ssx3_native_process_services *s,ssx3_image_fs *fs,struct ssx3_native_file_result *result)
{
 if(!result)return 0;if(!owner(s)||!s->scheduler||s->files){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID,.native_error=EINVAL};return 0;}
 return ssx3_native_file_channel_open(&s->files,fs,&s->callbacks,result);
}
struct ssx3_process_callbacks *ssx3_native_process_services_callbacks(struct ssx3_native_process_services *s){return s?&s->callbacks:NULL;}
struct ssx3_native_game_scheduler *ssx3_native_process_services_scheduler(struct ssx3_native_process_services *s){return s?s->scheduler:NULL;}
struct ssx3_native_timer_service *ssx3_native_process_services_timers(struct ssx3_native_process_services *s){return s?s->timers:NULL;}
struct ssx3_native_file_channel *ssx3_native_process_services_files(struct ssx3_native_process_services *s){return s?s->files:NULL;}
int ssx3_native_process_services_files_close(struct ssx3_native_process_services *s,struct ssx3_native_file_result *result)
{if(!result)return 0;if(!owner(s)||!s->files){*result=(struct ssx3_native_file_result){.status=SSX3_NATIVE_FILE_INVALID,.native_error=EINVAL};return 0;}return ssx3_native_file_channel_close(&s->files,result);}
int ssx3_native_process_services_clock_close(struct ssx3_native_process_services *s,int *error,int *retired)
{
 if(!error||!retired)return 0;*error=0;*retired=0;if(!owner(s)||s->files){*error=EBUSY;return 0;}
 if(!ordinary_callbacks_empty(&s->callbacks)){*error=EBUSY;return 0;}
 if(s->scheduler&&!ssx3_native_game_scheduler_tick_callbacks_empty(s->scheduler)){*error=EBUSY;return 0;}
 if(!s->scheduler)for(unsigned i=0;i<8;i++)if(s->callbacks.tick_slots[i].callback){*error=EBUSY;return 0;}
 if(s->scheduler){
  int e=0;if(!ssx3_native_game_scheduler_close(&s->scheduler,&e)){
   if(s->scheduler){*error=e?e:EIO;return 0;}
   if(!s->clock_error)s->clock_error=e?e:EIO;
  }
 }
 if(s->timers){
  int e=0;if(!ssx3_native_timer_service_close(&s->timers,&e)){
   if(s->timers){*error=e?e:EIO;return 0;}
   if(!s->clock_error)s->clock_error=e?e:EIO;
  }
 }
 /* A child may have been consumed while reporting an actual failure. Report
  * it once after all owned children retire, then permit an explicit retry to
  * proceed to actor destruction or a real new clock construction. */
 *retired=1;*error=s->clock_error;s->clock_error=0;return !*error;
}
int ssx3_native_process_services_actor_close(struct ssx3_native_process_services **owner_slot,int *error)
{
 if(!owner_slot||!*owner_slot||!error)return 0;struct ssx3_native_process_services *s=*owner_slot;*error=0;
 if(!owner(s)||s->files||s->scheduler||s->timers||s->callbacks.timers||s->clock_error){*error=EBUSY;return 0;}
 if(!ordinary_callbacks_empty(&s->callbacks)){*error=EBUSY;return 0;}
 for(unsigned i=0;i<8;i++)if(s->callbacks.tick_slots[i].callback){*error=EBUSY;return 0;}
 if(!ssx3_native_actor_close(&s->actor,error))return 0;free(s);*owner_slot=NULL;return 1;
}
