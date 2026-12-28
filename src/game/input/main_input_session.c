#include "input/main_input_session.h"
#include "input/poll.h"
#include "platform/common/menu_input.h"
#include "input/sdl_input_queue.h"
#include "platform/common/frame_profile.h"
#include "platform/common/time.h"
#include <SDL_vulkan.h>
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_native_main_input_session {
 pthread_t actor;ssx3_host_input *host;SDL_Window *window;Uint32 window_id;
 struct ssx3_native_sdl_input_bridge *bridge;struct ssx3_native_controller *controller[4];int focus_known,focused;
 struct ssx3_host_menu_input *menu;uint32_t source_width,source_height;unsigned blocked,pressed,filter_blocked,neutral;
 uint64_t poll_ns,input_generation,joystick,controller_events,motion,last_report_ns;
 unsigned peak_retained,service_failed;
 struct ssx3_native_controller_result service_error;
 int32_t press_x,press_y,mouse_x,mouse_y;struct ssx3_host_menu_input_geometry geometry;
};
static int on_main(struct ssx3_native_main_input_session *s)
{return s&&pthread_equal(s->actor,pthread_self());}
int ssx3_native_main_input_open(struct ssx3_native_main_input_session **out,ssx3_host_input *host,ssx3_host_input_sdl *sdl,SDL_Window *window,struct ssx3_host_menu_input *menu,struct ssx3_native_input_signal signal,uint32_t refresh,uint32_t duration,struct ssx3_native_controller_result *result)
{
 if(!out||*out||!host||!sdl||!window||!signal.notify||!result)return 0;memset(result,0,sizeof *result);
 struct ssx3_native_main_input_session *s=calloc(1,sizeof *s);if(!s){result->native_error=ENOMEM;return 0;}
 s->actor=pthread_self();s->host=host;s->window=window;s->menu=menu;s->window_id=SDL_GetWindowID(window);*out=s;
 if(!s->window_id||SDL_GetWindowFromID(s->window_id)!=window){result->native_error=EINVAL;return 0;}
 if(!ssx3_native_sdl_input_bridge_open(&s->bridge,host,sdl,signal,&result->native_error))return 0;
 for(unsigned i=0;i<4;i++){if(!ssx3_native_controller_open(&s->controller[i],ssx3_native_sdl_input_bridge_owner(s->bridge),NULL,NULL,NULL,0,0,0,refresh,duration,result))return 0;
  ssx3_native_controller_start_polling(s->controller[i]);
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
{if(!on_main(s)||!window)return 0;Uint32 id=SDL_GetWindowID(window);if(!id||SDL_GetWindowFromID(id)!=window)return 0;if(id!=s->window_id)s->pressed=0;s->window=window;s->window_id=id;return 1;}
int ssx3_native_main_input_set_geometry(struct ssx3_native_main_input_session *s,uint32_t width,uint32_t height,unsigned blocked)
{if(!on_main(s))return 0;s->source_width=width;s->source_height=height;s->blocked=!!blocked;return 1;}
static enum ssx3_host_menu_input_kind key_kind(SDL_Keycode key,SDL_Keymod mod)
{
 if(mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI))return 0;
 if((mod&KMOD_SHIFT)&&key!=SDLK_TAB)return 0;
 switch(key){case SDLK_UP:case SDLK_w:return SSX3_MENU_UP;case SDLK_DOWN:case SDLK_s:return SSX3_MENU_DOWN;
 case SDLK_LEFT:case SDLK_a:return SSX3_MENU_LEFT;case SDLK_RIGHT:case SDLK_d:return SSX3_MENU_RIGHT;
 case SDLK_TAB:return (mod&KMOD_SHIFT)?SSX3_MENU_UP:SSX3_MENU_DOWN;
 case SDLK_RETURN:case SDLK_KP_ENTER:case SDLK_SPACE:return SSX3_MENU_ACCEPT;
 case SDLK_ESCAPE:case SDLK_BACKSPACE:return SSX3_MENU_BACK;case SDLK_F10:return SSX3_MENU_SETTINGS;default:return 0;}
}
static int SDLCALL collect_menu_event(void *context,SDL_Event *event)
{
 struct ssx3_native_main_input_session *s=context;if(s->filter_blocked)return 1;
 unsigned active=0;uint64_t generation=0;if(ssx3_host_menu_input_active(s->menu,&active,&generation)||!active||generation!=s->input_generation){s->filter_blocked=1;return 1;}
 struct ssx3_host_menu_input_event e={0};
 if(event->type==SDL_KEYDOWN||event->type==SDL_KEYUP){
  if(event->key.windowID!=s->window_id)return 1;e.kind=key_kind(event->key.keysym.sym,event->key.keysym.mod);if(!e.kind)return 1;
  if(event->type==SDL_KEYUP||s->neutral)return 0;
  if(event->key.repeat&&(e.kind==SSX3_MENU_ACCEPT||e.kind==SSX3_MENU_BACK||e.kind==SSX3_MENU_SETTINGS))return 0;
 }else if(event->type==SDL_MOUSEMOTION){if(event->motion.windowID!=s->window_id)return 1;e.kind=SSX3_MENU_POINTER;e.x=event->motion.x;e.y=event->motion.y;
 }else if(event->type==SDL_MOUSEBUTTONDOWN||event->type==SDL_MOUSEBUTTONUP){
  if(event->button.windowID!=s->window_id||(event->button.button!=SDL_BUTTON_LEFT&&event->button.button!=SDL_BUTTON_RIGHT))return 1;
  if(s->neutral)return 0;
  if(event->type==SDL_MOUSEBUTTONDOWN){if(event->button.button==SDL_BUTTON_LEFT){s->pressed|=1;s->press_x=event->button.x;s->press_y=event->button.y;}else s->pressed|=2;return 0;}
  if(event->button.button==SDL_BUTTON_RIGHT){if(!(s->pressed&2))return 0;e.kind=SSX3_MENU_POINTER_BACK;}
  else {if(!(s->pressed&1))return 0;e.kind=SSX3_MENU_CLICK;e.press_x=s->press_x;e.press_y=s->press_y;}
  e.x=event->button.x;e.y=event->button.y;
 }else if(event->type==SDL_MOUSEWHEEL){if(event->wheel.windowID!=s->window_id)return 1;e.kind=SSX3_MENU_SCROLL;
  int amount=event->wheel.y;if(event->wheel.direction==SDL_MOUSEWHEEL_FLIPPED)amount=amount==INT32_MIN?INT32_MAX:-amount;
  if(amount>8)amount=8;if(amount< -8)amount=-8;if(!amount)return 0;e.amount=amount;
#if SDL_VERSION_ATLEAST(2,26,0)
  e.x=event->wheel.mouseX;e.y=event->wheel.mouseY;
#else
  e.x=s->mouse_x;e.y=s->mouse_y;
#endif
 }else return 1;
 if(s->neutral)return 0;e.generation=generation;
 int error=ssx3_host_menu_input_push(s->menu,&e);if(error){s->filter_blocked=1;return 1;}
 if(e.kind==SSX3_MENU_CLICK)s->pressed&=~1u;else if(e.kind==SSX3_MENU_POINTER_BACK)s->pressed&=~2u;return 0;
}
int ssx3_native_main_input_port_snapshot(struct ssx3_native_main_input_session *s,unsigned port,ssx3_host_input_selection *selection,uint64_t *token)
{return on_main(s)&&ssx3_native_sdl_input_bridge_port_snapshot(s->bridge,port,selection,token);}
uint64_t ssx3_native_main_input_poll_deadline(const struct ssx3_native_main_input_session *s)
{return s?s->poll_ns:0;}
static int poll_controllers(struct ssx3_native_main_input_session *s,struct ssx3_native_controller_result *result)
{
 if(!s->focused){s->poll_ns=0;return 1;}
 struct timespec now;int e=ssx3_host_monotonic(&now);
 if(e){result->native_error=e;return 0;}
 uint64_t at=(uint64_t)now.tv_sec*1000000000u+now.tv_nsec;
 if(at<s->poll_ns)return 1;
 uint64_t next=s->poll_ns?s->poll_ns:at;
 s->poll_ns=0;
 for(unsigned i=0;i<4;i++)if(ssx3_native_controller_has_handle(s->controller[i])){
  struct ssx3_native_controller_result sample={0};
  if(!ssx3_native_controller_poll(s->controller[i],&sample)){*result=sample;return 0;}
  s->poll_ns=at+SSX3_INPUT_POLL_NS-(at-next)%SSX3_INPUT_POLL_NS;
 }
 return 1;
}
int ssx3_native_main_input_dispatch(struct ssx3_native_main_input_session *s,struct ssx3_native_controller_result *result)
{
 if(!result)return 0;memset(result,0,sizeof *result);
 if(!on_main(s)){result->native_error=EPERM;return 0;}
 if(s->service_failed){*result=s->service_error;s->service_failed=0;return 0;}
 SDL_PumpEvents();int mx=0,my=0;SDL_GetMouseState(&mx,&my);s->mouse_x=mx;s->mouse_y=my;int window_valid=SDL_GetWindowFromID(s->window_id)==s->window;
 Uint32 flags=window_valid?SDL_GetWindowFlags(s->window):0;
 unsigned focused=window_valid&&(SDL_GetKeyboardFocus()==s->window)&&(flags&SDL_WINDOW_SHOWN)&&!(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED));
 unsigned collecting=0;
 if(s->menu){int w=0,h=0,dw=0,dh=0;if(window_valid){SDL_GetWindowSize(s->window,&w,&h);SDL_Vulkan_GetDrawableSize(s->window,&dw,&dh);}
  struct ssx3_host_menu_input_geometry g={.window_id=s->window_id,.window_width=w>0?(uint32_t)w:0,.window_height=h>0?(uint32_t)h:0,
   .drawable_width=dw>0?(uint32_t)dw:0,.drawable_height=dh>0?(uint32_t)dh:0,.source_width=s->source_width,.source_height=s->source_height,
   .focused=focused,.blocked=s->blocked||!s->source_width||!s->source_height||w<=0||h<=0||dw<=0||dh<=0};
  const struct ssx3_host_menu_input_geometry *a=&s->geometry;
  if(a->window_id!=g.window_id||a->window_width!=g.window_width||a->window_height!=g.window_height||a->drawable_width!=g.drawable_width||a->drawable_height!=g.drawable_height||a->source_width!=g.source_width||a->source_height!=g.source_height||a->focused!=g.focused||a->blocked!=g.blocked){s->pressed=0;s->geometry=g;}
  int error=ssx3_host_menu_input_configure(s->menu,&g);if(error){result->native_error=error;return 0;}
  unsigned active=0;uint64_t generation=0;error=ssx3_host_menu_input_active(s->menu,&active,&generation);if(error){result->native_error=error;return 0;}
  if(active&&g.focused&&!g.blocked){collecting=1;s->neutral=generation!=s->input_generation;if(s->neutral)s->pressed=0;s->input_generation=generation;s->filter_blocked=0;SDL_FilterEvents(collect_menu_event,s);s->neutral=0;}
 }
 struct ssx3_native_input_notifications events=ssx3_native_sdl_input_collect(collecting?0:s->window_id);
 if(ssx3_frame_profile_enabled()){
  s->joystick+=events.joystick;s->controller_events+=events.controller;s->motion+=events.motion;
  if(s->peak_retained<events.retained)s->peak_retained=events.retained;
  uint64_t now=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
  if(now-s->last_report_ns>=1000000000u){
   ssx3_frame_profile_log("NATIVE_INPUT_QUEUE joystick=%llu controller=%llu motion=%llu retained=%u peak=%u\n",
    (unsigned long long)s->joystick,(unsigned long long)s->controller_events,(unsigned long long)s->motion,events.retained,s->peak_retained);
   s->last_report_ns=now;
  }
 }
 ssx3_host_input_code focus_error=ssx3_host_input_set_focus(s->host,focused);
 if(focus_error==SSX3_HOST_INPUT_OK){if(!focused&&(!s->focus_known||s->focused))for(unsigned i=0;i<4;i++)ssx3_native_controller_focus_withdrawn(s->controller[i]);s->focused=focused;s->focus_known=1;}
 struct ssx3_native_controller_result input_result={0};
 int input_ok=ssx3_native_sdl_input_bridge_pump(s->bridge,s->controller,4,&input_result);
 *result=input_result;if(focus_error!=SSX3_HOST_INPUT_OK)result->host=focus_error;
 if(!window_valid&&!result->native_error)result->native_error=EINVAL;
 return window_valid&&focus_error==SSX3_HOST_INPUT_OK&&input_ok&&poll_controllers(s,result);
}
int ssx3_native_main_input_capture_fd(struct ssx3_native_main_input_session *s)
{return on_main(s)&&s->bridge?ssx3_native_input_owner_capture_fd(ssx3_native_sdl_input_bridge_owner(s->bridge)):-1;}
int ssx3_native_main_input_service_pending(struct ssx3_native_main_input_session *s)
{
 if(!on_main(s)||!s->bridge||s->service_failed)return 0;
 int ready=0;
 int e=ssx3_native_input_owner_wait_capture(ssx3_native_sdl_input_bridge_owner(s->bridge),0,&ready);
 if(e){s->service_error=(struct ssx3_native_controller_result){.native_error=e};s->service_failed=1;return 0;}
 if(!ready){
  if(!s->poll_ns)return 0;
  struct ssx3_native_controller_result result={0};
  if(!poll_controllers(s,&result)){s->service_error=result;s->service_failed=1;}
  return 0;
 }
 if(!ssx3_native_main_input_dispatch(s,&s->service_error)){s->service_failed=1;return 0;}
 return 1;
}
int ssx3_native_main_input_service_until(struct ssx3_native_main_input_session *s,uint64_t until)
{
 if(!on_main(s)||!s->bridge)return EINVAL;
 struct ssx3_native_input_owner *owner=ssx3_native_sdl_input_bridge_owner(s->bridge);
 for(;;){
  struct timespec now;int e=ssx3_host_monotonic(&now);if(e)return e;
  if((uint64_t)now.tv_sec*1000000000u+now.tv_nsec>=until)return 0;
  uint64_t wake=s->poll_ns&&s->poll_ns<until?s->poll_ns:until;
  int ready=0;e=ssx3_native_input_owner_wait_capture(owner,wake,&ready);
  if(e||(!ready&&wake==until))return e;
  struct ssx3_native_controller_result result={0};
  if(!ssx3_native_main_input_dispatch(s,&result))return result.native_error?result.native_error:EIO;
 }
}
int ssx3_native_main_input_close(struct ssx3_native_main_input_session **owner,struct ssx3_native_controller_result *result)
{
 if(!owner||!*owner||!result)return 0;struct ssx3_native_main_input_session *s=*owner;memset(result,0,sizeof *result);if(!on_main(s)){result->native_error=EPERM;return 0;}
 if(s->service_failed){*result=s->service_error;s->service_failed=0;return 0;}
 if(s->bridge&&!ssx3_native_input_owner_idle(ssx3_native_sdl_input_bridge_owner(s->bridge))){result->native_error=EBUSY;return 0;}
 if(s->menu){int error=ssx3_host_menu_input_reset(s->menu);if(error){result->native_error=error;return 0;}s->pressed=0;}

 for(unsigned i=0;i<4;i++)if(s->controller[i]&&!ssx3_native_controller_close(&s->controller[i],result))return 0;
 if(s->bridge&&!ssx3_native_sdl_input_bridge_close(&s->bridge,&result->native_error))return 0;
 free(s);*owner=NULL;return 1;
}
