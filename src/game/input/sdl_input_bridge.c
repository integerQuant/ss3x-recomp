#include "input/sdl_input_bridge.h"
#include "input/sdl_input_queue.h"
#include "platform/common/frame_profile.h"
#include <SDL.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>
struct ssx3_native_sdl_input_bridge {struct ssx3_native_input_owner *owner;ssx3_host_input_sdl *sdl;struct ssx3_native_input_signal signal;Uint32 event_type;pthread_t actor;ssx3_host_input_selection ports[4];uint64_t tokens[4];};
struct notification_scan {struct ssx3_native_input_notifications counts;Uint32 inactive;};
static const Uint32 reports[][2]={
 {SDL_JOYAXISMOTION,SDL_JOYBUTTONUP},
 {SDL_CONTROLLERAXISMOTION,SDL_CONTROLLERBUTTONUP},
 {SDL_CONTROLLERTOUCHPADDOWN,SDL_CONTROLLERSENSORUPDATE}
};
static int SDLCALL collect_notification(void *context,SDL_Event *event)
{
 struct notification_scan *s=context;
 for(unsigned i=0;i<sizeof reports/sizeof *reports;i++){
  if(event->type>=reports[i][0]&&event->type<=reports[i][1]){
   if(i)++s->counts.controller;else ++s->counts.joystick;
   return 0;
  }
 }
 if(s->inactive&&event->type==SDL_MOUSEMOTION&&event->motion.windowID==s->inactive){++s->counts.motion;return 0;}
 ++s->counts.retained;return 1;
}
struct ssx3_native_input_notifications ssx3_native_sdl_input_collect(uint32_t inactive)
{
 struct notification_scan s={.inactive=inactive};
 SDL_FilterEvents(collect_notification,&s);
 return s.counts;
}
int ssx3_native_sdl_input_notify(uint32_t type,int *error)
{
 if(!error)return 0;
 if(type<SDL_USEREVENT||type>SDL_LASTEVENT){*error=EINVAL;return 0;}
 SDL_Event event={0};event.type=type;
 int n=SDL_PushEvent(&event);
 if(n<0){
  SDL_Event removed[32];
  for(unsigned i=0;i<sizeof reports/sizeof *reports;i++){
   int count=SDL_PeepEvents(removed,32,SDL_GETEVENT,reports[i][0],reports[i][1]);
   if(count<0)break;
   if(!count)continue;
   n=SDL_PushEvent(&event);
   ssx3_frame_profile_log("NATIVE_INPUT_RETRY reclaimed=%d result=%d\n",count,n);
   break;
  }
 }
 if(n!=1){
  fprintf(stderr,"native input wake failed: result=%d type=%u SDL=%s\n",n,(unsigned)type,n<0?SDL_GetError():"event filtered");
  *error=EIO;return 0;
 }
 *error=0;return 1;
}
static int wake_main(void *context,int *error)
{
 struct ssx3_native_sdl_input_bridge *b=context;
 if(!ssx3_native_sdl_input_notify(b->event_type,error))return 0;
 b->signal.notify(b->signal.context);
 return 1;
}
static ssx3_host_input_code describe_open(void *context,const ssx3_host_input_selection *selection,ssx3_host_input_sdl_profile *profile)
{return ssx3_host_input_sdl_describe(((struct ssx3_native_sdl_input_bridge *)context)->sdl,selection,profile);}
static int same_selection(ssx3_host_input_selection a,ssx3_host_input_selection b){return a.id&&a.id==b.id&&a.kind==b.kind;}
/* The existing native SDL backend assigns real controller instances to the
 * first available port and never treats GUIDs as persistent identities. */
static ssx3_host_input_code resolve_port(void *context,unsigned port,ssx3_host_input_selection *selection,int *present)
{
 struct ssx3_native_sdl_input_bridge *b=context;ssx3_host_input_sdl_device_info devices[SSX3_HOST_INPUT_MAX_DEVICES];uint32_t count=0;
 ssx3_host_input_code code=ssx3_host_input_sdl_list(b->sdl,devices,SSX3_HOST_INPUT_MAX_DEVICES,&count);if(code)return code;
 int available[4]={0};for(unsigned i=0;i<4;i++)if(b->ports[i].id){
  for(uint32_t j=0;j<count;j++)if(devices[j].is_game_controller&&same_selection(b->ports[i],devices[j].selection)){available[i]=1;break;}
  if(!available[i]&&!b->tokens[i])b->ports[i]=(ssx3_host_input_selection){0};}
 for(uint32_t j=0;j<count;j++){if(!devices[j].is_game_controller)continue;unsigned i;
  for(i=0;i<4;i++)if(same_selection(b->ports[i],devices[j].selection))break;if(i<4)continue;
  for(i=0;i<4;i++)if(!b->ports[i].id){b->ports[i]=devices[j].selection;available[i]=1;break;}}
 *selection=available[port]?b->ports[port]:(ssx3_host_input_selection){0};*present=available[port];return SSX3_HOST_INPUT_OK;
}
static void device_transition(void *context,const ssx3_host_input_selection *selection,uint64_t token,int opened)
{struct ssx3_native_sdl_input_bridge *b=context;for(unsigned i=0;i<4;i++)if(opened?same_selection(b->ports[i],*selection):b->tokens[i]==token){b->tokens[i]=opened?token:0;break;}}
static int background_allowed(void *context)
{(void)context;return SDL_GetHintBoolean(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,SDL_FALSE)==SDL_TRUE;}
int ssx3_native_sdl_input_bridge_open(struct ssx3_native_sdl_input_bridge **out,ssx3_host_input *host,ssx3_host_input_sdl *sdl,struct ssx3_native_input_signal signal,int *error)
{
 if(!out||*out||!host||!sdl||!signal.notify||!error)return 0;*error=0;
 struct ssx3_native_sdl_input_bridge *b=calloc(1,sizeof *b);if(!b){*error=ENOMEM;return 0;}
 b->actor=pthread_self();b->sdl=sdl;b->signal=signal;b->event_type=SDL_RegisterEvents(1);if(b->event_type==(Uint32)-1){free(b);*error=EIO;return 0;}
 if(!ssx3_native_input_owner_open(&b->owner,host,wake_main,background_allowed,describe_open,resolve_port,device_transition,b,error)){free(b);return 0;}*out=b;return 1;
}
struct ssx3_native_input_owner *ssx3_native_sdl_input_bridge_owner(struct ssx3_native_sdl_input_bridge *b){return b?b->owner:NULL;}
ssx3_host_input_code ssx3_native_sdl_input_bridge_list(struct ssx3_native_sdl_input_bridge *b,ssx3_host_input_sdl_device_info *records,uint32_t capacity,uint32_t *count,int *error)
{if(!b||!error)return SSX3_HOST_INPUT_INVALID;*error=0;if(!pthread_equal(b->actor,pthread_self())){*error=EPERM;return SSX3_HOST_INPUT_INVALID;}return ssx3_host_input_sdl_list(b->sdl,records,capacity,count);}
ssx3_host_input_code ssx3_native_sdl_input_bridge_profile(struct ssx3_native_sdl_input_bridge *b,const ssx3_host_input_selection *selection,ssx3_host_input_sdl_profile *profile,int *error)
{if(!b||!error)return SSX3_HOST_INPUT_INVALID;*error=0;if(!pthread_equal(b->actor,pthread_self())){*error=EPERM;return SSX3_HOST_INPUT_INVALID;}return ssx3_host_input_sdl_describe(b->sdl,selection,profile);}
int ssx3_native_sdl_input_bridge_port_snapshot(const struct ssx3_native_sdl_input_bridge *b,unsigned port,ssx3_host_input_selection *selection,uint64_t *token)
{
 if(!b||!selection||!token||port>=4||!pthread_equal(b->actor,pthread_self()))return 0;
 *selection=b->ports[port];*token=b->tokens[port];return 1;
}
uint32_t ssx3_native_sdl_input_bridge_event_type(const struct ssx3_native_sdl_input_bridge *b){return b?b->event_type:0;}
int ssx3_native_sdl_input_bridge_pump(struct ssx3_native_sdl_input_bridge *b,struct ssx3_native_controller *const *controllers,size_t count,struct ssx3_native_controller_result *result)
{
 if(!b||!result||(count&&!controllers))return 0;*result=(struct ssx3_native_controller_result){0};
 if(!pthread_equal(b->actor,pthread_self())){result->native_error=EPERM;return 0;}
 SDL_Event events[16];int n;do n=SDL_PeepEvents(events,16,SDL_GETEVENT,b->event_type,b->event_type);while(n==16);
 int event_error=n<0?EIO:0,dispatch_error=0;int okay=ssx3_native_input_owner_dispatch(b->owner,&dispatch_error);
 if(!okay||event_error)result->native_error=dispatch_error?dispatch_error:event_error;
 for(size_t i=0;i<count;i++){
  if(!controllers[i]){if(!result->native_error)result->native_error=EINVAL;continue;}
  struct ssx3_native_controller_result current={0};
  if(!ssx3_native_controller_pump_rumble(controllers[i],&current)&&!result->native_error&&result->host==SSX3_HOST_INPUT_OK&&result->cleanup==SSX3_HOST_INPUT_OK)*result=current;
 }
 return result->host==SSX3_HOST_INPUT_OK&&!result->native_error&&result->cleanup==SSX3_HOST_INPUT_OK;
}
int ssx3_native_sdl_input_bridge_close(struct ssx3_native_sdl_input_bridge **owner,int *error)
{
 if(!owner||!*owner||!error)return 0;struct ssx3_native_sdl_input_bridge *b=*owner;if(!pthread_equal(b->actor,pthread_self())){*error=EPERM;return 0;}
 if(b->owner&&!ssx3_native_input_owner_close(&b->owner,error))return 0;
 SDL_Event events[16];int n;do n=SDL_PeepEvents(events,16,SDL_GETEVENT,b->event_type,b->event_type);while(n==16);
 if(n<0){*error=EIO;return 0;}free(b);*owner=NULL;*error=0;return 1;
}
