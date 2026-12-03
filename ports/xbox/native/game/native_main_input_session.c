#include "native_main_input_session.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_native_main_input_session {
 pthread_t actor;ssx3_host_input *host;SDL_Window *window;Uint32 window_id;
 struct ssx3_native_sdl_input_bridge *bridge;struct ssx3_native_controller *controller[4];int focus_known,focused;
};
static int on_main(struct ssx3_native_main_input_session *s)
{return s&&pthread_equal(s->actor,pthread_self());}
int ssx3_native_main_input_open(struct ssx3_native_main_input_session **out,ssx3_host_input *host,ssx3_host_input_sdl *sdl,SDL_Window *window,uint32_t refresh,uint32_t duration,struct ssx3_native_controller_result *result)
{
 if(!out||*out||!host||!sdl||!window||!result)return 0;memset(result,0,sizeof *result);
 struct ssx3_native_main_input_session *s=calloc(1,sizeof *s);if(!s){result->native_error=ENOMEM;return 0;}
 s->actor=pthread_self();s->host=host;s->window=window;s->window_id=SDL_GetWindowID(window);*out=s;
 if(!s->window_id||SDL_GetWindowFromID(s->window_id)!=window){result->native_error=EINVAL;return 0;}
 if(!ssx3_native_sdl_input_bridge_open(&s->bridge,host,sdl,&result->native_error))return 0;
 for(unsigned i=0;i<4;i++){if(!ssx3_native_controller_open(&s->controller[i],ssx3_native_sdl_input_bridge_owner(s->bridge),NULL,NULL,NULL,0,0,0,refresh,duration,result))return 0;
  if(!ssx3_native_controller_use_default(s->controller[i],i)){result->native_error=EINVAL;return 0;}}
 return 1;
}
struct ssx3_native_controller *ssx3_native_main_input_controller(struct ssx3_native_main_input_session *s,unsigned i)
{return s&&i<4?s->controller[i]:NULL;}
ssx3_host_input_code ssx3_native_main_input_roster(struct ssx3_native_main_input_session *s,ssx3_host_input_sdl_device_info *items,uint32_t cap,uint32_t *count,int *error)
{if(!on_main(s)||!s->bridge){if(error)*error=EPERM;return SSX3_HOST_INPUT_INVALID;}return ssx3_native_sdl_input_bridge_list(s->bridge,items,cap,count,error);}
int ssx3_native_main_input_bind(struct ssx3_native_main_input_session *s,unsigned i,const ssx3_host_input_selection *selection,const ssx3_host_input_map_config *config,const struct ssx3_native_control_binding *bindings,size_t count,int shared,int clamp,struct ssx3_native_controller_result *result)
{
 if(!result)return 0;memset(result,0,sizeof *result);if(!on_main(s)||i>=4||!s->controller[i]||!selection||!config){result->native_error=EINVAL;return 0;}
 if(!ssx3_native_controller_bind(s->controller[i],selection,config,bindings,count,shared,clamp,result))return 0;
 return ssx3_native_controller_set_present(s->controller[i],1);
}
int ssx3_native_main_input_unbind(struct ssx3_native_main_input_session *s,unsigned i,struct ssx3_native_controller_result *result)
{if(!result)return 0;if(!on_main(s)||i>=4||!s->controller[i]){*result=(struct ssx3_native_controller_result){.native_error=EINVAL};return 0;}return ssx3_native_controller_unbind(s->controller[i],result);}
int ssx3_native_main_input_set_window(struct ssx3_native_main_input_session *s,SDL_Window *window)
{if(!on_main(s)||!window)return 0;Uint32 id=SDL_GetWindowID(window);if(!id||SDL_GetWindowFromID(id)!=window)return 0;s->window=window;s->window_id=id;return 1;}
int ssx3_native_main_input_port_snapshot(struct ssx3_native_main_input_session *s,unsigned port,ssx3_host_input_selection *selection,uint64_t *token)
{return on_main(s)&&ssx3_native_sdl_input_bridge_port_snapshot(s->bridge,port,selection,token);}
int ssx3_native_main_input_dispatch(struct ssx3_native_main_input_session *s,struct ssx3_native_controller_result *result)
{
 if(!result)return 0;memset(result,0,sizeof *result);
 if(!on_main(s)){result->native_error=EPERM;return 0;}
 SDL_PumpEvents();int window_valid=SDL_GetWindowFromID(s->window_id)==s->window;
 Uint32 flags=window_valid?SDL_GetWindowFlags(s->window):0;
 unsigned focused=window_valid&&(SDL_GetKeyboardFocus()==s->window)&&(flags&SDL_WINDOW_SHOWN)&&!(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED));
 ssx3_host_input_code focus_error=ssx3_host_input_set_focus(s->host,focused);
 if(focus_error==SSX3_HOST_INPUT_OK){if(!focused&&(!s->focus_known||s->focused))for(unsigned i=0;i<4;i++)ssx3_native_controller_focus_withdrawn(s->controller[i]);s->focused=focused;s->focus_known=1;}
 struct ssx3_native_controller_result input_result={0};
 int input_ok=ssx3_native_sdl_input_bridge_pump(s->bridge,s->controller,4,&input_result);
 *result=input_result;if(focus_error!=SSX3_HOST_INPUT_OK)result->host=focus_error;
 if(!window_valid&&!result->native_error)result->native_error=EINVAL;
 return window_valid&&focus_error==SSX3_HOST_INPUT_OK&&input_ok;
}
int ssx3_native_main_input_close(struct ssx3_native_main_input_session **owner,struct ssx3_native_controller_result *result)
{
 if(!owner||!*owner||!result)return 0;struct ssx3_native_main_input_session *s=*owner;memset(result,0,sizeof *result);if(!on_main(s)){result->native_error=EPERM;return 0;}
 if(s->bridge&&!ssx3_native_input_owner_idle(ssx3_native_sdl_input_bridge_owner(s->bridge))){result->native_error=EBUSY;return 0;}

 for(unsigned i=0;i<4;i++)if(s->controller[i]&&!ssx3_native_controller_close(&s->controller[i],result))return 0;
 if(s->bridge&&!ssx3_native_sdl_input_bridge_close(&s->bridge,&result->native_error))return 0;
 free(s);*owner=NULL;return 1;
}
