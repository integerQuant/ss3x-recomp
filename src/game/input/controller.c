#define _POSIX_C_SOURCE 200809L
#include "platform/common/time.h"
#include "input/controller.h"
#include "input/poll.h"
#include "platform/common/frame_profile.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <pthread.h>
#include <time.h>
#include <SDL.h>
struct admitted_binding {uint32_t index,destination,threshold;int sign;};
struct ssx3_native_controller {
 struct ssx3_native_pad_history history;
 uint64_t history_token,row_ns,report_ns;unsigned polling,observations;
 struct ssx3_native_input_owner *host;ssx3_host_input_selection selection;atomic_uint_least64_t token;
 ssx3_host_input_map *mapper;ssx3_host_input_map_config config;ssx3_host_input_map_profile profile;
 ssx3_map_action actions[SSX3_HOST_INPUT_MAP_MAX_ACTIONS];ssx3_map_binding *bindings;
 struct admitted_binding output[20];size_t output_count;int clamp_range,bound,use_default;unsigned port;atomic_int present;
 ssx3_host_input_sdl_profile sdl_profile;
 atomic_uint_least16_t desired[2];atomic_int rumble_rearm;uint16_t sent[2],effect[2];
 pthread_mutex_t feedback_lock;pthread_cond_t feedback_changed;uint64_t effect_ms;uint32_t refresh_ms;int effect_active,effect_uncertain,feedback_busy;ssx3_host_input_code effect_failure;
};
struct ssx3_native_input_owner *ssx3_native_controller_input_owner(const struct ssx3_native_controller *c)
{return c?c->host:NULL;}
int ssx3_native_controller_has_handle(const struct ssx3_native_controller *controller)
{return controller&&atomic_load_explicit(&controller->token,memory_order_acquire)!=0;}
static int monotonic_ms(uint64_t *out)
{struct timespec t;int clock_error=ssx3_host_monotonic(&t);if(clock_error)return clock_error;*out=(uint64_t)t.tv_sec*1000u+(unsigned)t.tv_nsec/1000000u;return 0;}
static int detach(struct ssx3_native_controller *c,struct ssx3_native_controller_result *result)
{
 uint64_t token=atomic_load(&c->token);
 if(token){pthread_mutex_lock(&c->feedback_lock);while(c->feedback_busy){int e=pthread_cond_wait(&c->feedback_changed,&c->feedback_lock);if(e){pthread_mutex_unlock(&c->feedback_lock);result->native_error=e;return 0;}}c->feedback_busy=1;pthread_mutex_unlock(&c->feedback_lock);
  result->host=ssx3_native_input_owner_device_close(c->host,token,&result->native_error);
  pthread_mutex_lock(&c->feedback_lock);if(result->host==SSX3_HOST_INPUT_OK){atomic_store(&c->token,0);c->effect_active=c->effect_uncertain=0;c->effect_failure=SSX3_HOST_INPUT_OK;}c->feedback_busy=0;pthread_cond_broadcast(&c->feedback_changed);pthread_mutex_unlock(&c->feedback_lock);
  if(result->host!=SSX3_HOST_INPUT_OK)return 0;}
 if(c->mapper){result->map=ssx3_host_input_map_destroy(&c->mapper);if(result->map!=SSX3_MAP_OK)return 0;}
 return 1;
}
int ssx3_native_controller_bind(struct ssx3_native_controller *c,const ssx3_host_input_selection *selection,const ssx3_host_input_map_config *config,const struct ssx3_native_control_binding *bindings,size_t count,int allow_shared_actions,int clamp_range,struct ssx3_native_controller_result *result)
{
 if(!c||!selection||!config||!result)return 0;memset(result,0,sizeof *result);
 if(atomic_load(&c->present)||atomic_load(&c->token)||c->mapper){result->native_error=EBUSY;return 0;}
 if((allow_shared_actions!=0&&allow_shared_actions!=1)||(clamp_range!=0&&clamp_range!=1)||count>20||(count&&!bindings)||config->action_count>SSX3_HOST_INPUT_MAP_MAX_ACTIONS||config->binding_count>SSX3_HOST_INPUT_MAP_MAX_BINDINGS||(config->action_count&&!config->actions)||(config->binding_count&&!config->bindings)){result->native_error=EINVAL;return 0;}
 struct admitted_binding output[20];uint32_t seen=0;
 for(size_t i=0;i<count;i++){
  const struct ssx3_native_control_binding *b=&bindings[i];uint32_t j;
  if(!allow_shared_actions)for(size_t k=0;k<i;k++)if(bindings[k].action_id==b->action_id){result->native_error=EINVAL;return 0;}
  for(j=0;j<config->action_count&&config->actions[j].id!=b->action_id;j++);
  if(j==config->action_count||b->destination>=20||(seen&(1u<<b->destination))||
     ((b->destination<16&&b->sign!=1)||(b->destination>=16&&b->sign!=1&&b->sign!=-1))||
     (b->destination<8?(b->threshold_q16==0||b->threshold_q16>65536):(b->threshold_q16!=0))){result->native_error=EINVAL;return 0;}
  seen|=1u<<b->destination;output[i]=(struct admitted_binding){j,b->destination,b->threshold_q16,b->sign};
 }
 ssx3_map_binding *copy=NULL;if(config->binding_count){copy=malloc(config->binding_count*sizeof *copy);if(!copy){result->native_error=ENOMEM;return 0;}memcpy(copy,config->bindings,config->binding_count*sizeof *copy);}
 free(c->bindings);c->bindings=copy;c->selection=*selection;c->config=*config;
 if(config->action_count)memcpy(c->actions,config->actions,config->action_count*sizeof *c->actions);
 c->config.actions=c->actions;c->config.bindings=c->bindings;if(count)memcpy(c->output,output,count*sizeof *output);
 c->output_count=count;c->clamp_range=clamp_range;c->bound=1;c->use_default=0;return 1;
}
int ssx3_native_controller_use_default(struct ssx3_native_controller *c,unsigned port)
{if(!c||port>=4||atomic_load(&c->present)||atomic_load(&c->token)||c->mapper)return 0;c->port=port;c->bound=1;c->use_default=1;c->selection=(ssx3_host_input_selection){0};atomic_store(&c->present,1);return 1;}
int ssx3_native_controller_open(struct ssx3_native_controller **out,struct ssx3_native_input_owner *host,const ssx3_host_input_selection *selection,const ssx3_host_input_map_config *config,const struct ssx3_native_control_binding *bindings,size_t count,int allow_shared_actions,int clamp_range,uint32_t refresh_ms,uint32_t duration_ms,struct ssx3_native_controller_result *result)
{
 if(!out||*out||!host||!result||!refresh_ms||duration_ms<=refresh_ms)return 0;memset(result,0,sizeof *result);
 int empty=!selection&&!config&&!bindings&&!count;if(!empty&&(!selection||!config)){result->native_error=EINVAL;return 0;}
 struct ssx3_native_controller *c=calloc(1,sizeof *c);if(!c){result->native_error=ENOMEM;return 0;}c->host=host;c->refresh_ms=refresh_ms;
 atomic_init(&c->token,0);atomic_init(&c->present,0);atomic_init(&c->desired[0],0);atomic_init(&c->desired[1],0);atomic_init(&c->rumble_rearm,0);
 int error=pthread_mutex_init(&c->feedback_lock,NULL);if(error){free(c);result->native_error=error;return 0;}
 error=pthread_cond_init(&c->feedback_changed,NULL);if(error){pthread_mutex_destroy(&c->feedback_lock);free(c);result->native_error=error;return 0;}
 if(!empty&&!ssx3_native_controller_bind(c,selection,config,bindings,count,allow_shared_actions,clamp_range,result)){pthread_cond_destroy(&c->feedback_changed);pthread_mutex_destroy(&c->feedback_lock);free(c);return 0;}
 *out=c;return 1;
}
int ssx3_native_controller_set_present(struct ssx3_native_controller *c,int present)
{if(!c||(present&&!c->bound))return 0;atomic_store(&c->present,!!present);return 1;}
int ssx3_native_controller_unbind(struct ssx3_native_controller *c,struct ssx3_native_controller_result *result)
{
 if(!c||!result)return 0;memset(result,0,sizeof *result);atomic_store(&c->present,0);
 if(!detach(c,result))return 0;free(c->bindings);c->bindings=NULL;c->config.bindings=NULL;c->bound=0;return 1;
}
int ssx3_native_controller_set_motor_strength(struct ssx3_native_controller *c,unsigned motor,float strength)
{
 if(!c||motor>=2)return 0;
 int32_t value=ssx3_native_float_equal(strength,0.0f)?0:ssx3_native_original_rumble_int(strength);
 if(value<0)value=0;else if(value>65535)value=65535;
 atomic_store(&c->desired[motor],(uint16_t)value);return 1;
}
static void reset_history(struct ssx3_native_controller *c)
{
 c->history.count=c->history.next=0;c->history_token=c->row_ns=c->report_ns=0;c->observations=0;
}
void ssx3_native_controller_focus_withdrawn(struct ssx3_native_controller *c)
{
 if(!c)return;
 atomic_store(&c->rumble_rearm,1);
 pthread_mutex_lock(&c->feedback_lock);reset_history(c);pthread_mutex_unlock(&c->feedback_lock);
}
static int default_button(const ssx3_host_input_sdl_profile *p,const ssx3_host_input_report *r,int code)
{for(unsigned i=0;i<p->capabilities.buttons;i++)if(p->button_codes[i]==code)return (int)((r->state.buttons[i/64]>>(i%64))&1u);return 0;}
static int32_t default_axis(const ssx3_host_input_sdl_profile *p,const ssx3_host_input_report *r,int code)
{for(unsigned i=0;i<p->capabilities.axes;i++)if(p->axis_codes[i]==code)return r->state.axes[i];return 0;}
static void default_controls(const ssx3_host_input_sdl_profile *p,const ssx3_host_input_report *r,struct ssx3_native_controller_state *state)
{
 static const int digital[]={SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,SDL_CONTROLLER_BUTTON_START,SDL_CONTROLLER_BUTTON_BACK,SDL_CONTROLLER_BUTTON_LEFTSTICK,SDL_CONTROLLER_BUTTON_RIGHTSTICK};
 static const int pressure[]={SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_X,SDL_CONTROLLER_BUTTON_Y,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,SDL_CONTROLLER_BUTTON_LEFTSHOULDER};
 *state=(struct ssx3_native_controller_state){0};for(unsigned i=0;i<8;i++)state->digital[i]=(unsigned char)default_button(p,r,digital[i]);
 for(unsigned i=0;i<6;i++)state->pressure[i]=default_button(p,r,pressure[i])?255:0;
 for(unsigned i=0;i<2;i++){int32_t v=default_axis(p,r,i?SDL_CONTROLLER_AXIS_TRIGGERRIGHT:SDL_CONTROLLER_AXIS_TRIGGERLEFT);if(v<0)v=0;state->pressure[6+i]=(uint8_t)(((uint32_t)v*255u+16383u)/32767u);}
 for(unsigned i=0;i<4;i++){int32_t v=default_axis(p,r,(int)i);if(i&1)v=v==-32768?32767:-v;state->axis[i]=(int16_t)v;}
}
static int native_rumble_request(const ssx3_host_input_sdl_profile *profile,uint16_t low,uint16_t high,ssx3_host_input_rumble *out)
{
 int lo=-1,hi=-1;for(uint32_t i=0;i<profile->capabilities.motors;i++){
  if(profile->motor_codes[i]==SSX3_HOST_INPUT_SDL_LOW_FREQUENCY)lo=(int)i;
  if(profile->motor_codes[i]==SSX3_HOST_INPUT_SDL_HIGH_FREQUENCY)hi=(int)i;}
 if(lo<0||hi<0)return 0;*out=(ssx3_host_input_rumble){{0}};out->motors[lo]=low;out->motors[hi]=high;return 1;
}
static int sample_device(struct ssx3_native_controller *c,struct ssx3_native_controller_state *out,struct ssx3_native_controller_result *result,int supplemental)
{
 if(!c||!out||!result)return 0;memset(result,0,sizeof *result);int first_error=0,operation_error=0;
 if(!atomic_load(&c->present)){detach(c,result);return 1;}
 if(supplemental&&!atomic_load(&c->token))return 1;
 if(!supplemental&&c->use_default){ssx3_host_input_selection selection={0};int present=0;
  result->host=ssx3_native_input_owner_resolve_port(c->host,c->port,&selection,&present,&operation_error);if(operation_error)first_error=operation_error;
  if(result->host!=SSX3_HOST_INPUT_OK){result->native_error=first_error;return 1;}
  if(!present||selection.id!=c->selection.id||selection.kind!=c->selection.kind){struct ssx3_native_controller_result cleanup={0};
   if(!detach(c,&cleanup)){*result=cleanup;if(!result->native_error)result->native_error=first_error;return 1;}
   if(cleanup.native_error&&!first_error)first_error=cleanup.native_error;c->selection=selection;if(!present){result->native_error=first_error;return 1;}}
 }
 if(!c->token&&c->mapper){if(!detach(c,result))return 1;first_error=result->native_error;}
 if(c->token&&!c->mapper&&!c->use_default){if(!detach(c,result))return 1;first_error=result->native_error;}
 if(!c->token){
  uint64_t token=0;ssx3_host_input_sdl_profile actual;ssx3_host_input_retirement open_retirement={0};result->host=ssx3_native_input_owner_device_open(c->host,&c->selection,&token,&actual,&open_retirement,&operation_error);
  if(open_retirement.cleanup_attempted&&open_retirement.cleanup!=SSX3_HOST_INPUT_OK)result->cleanup=open_retirement.cleanup;
  if(operation_error&&!first_error)first_error=operation_error;
  if(token){atomic_store(&c->token,token);atomic_store(&c->desired[0],0);atomic_store(&c->desired[1],0);c->sent[0]=c->sent[1]=1;}
  if(result->host!=SSX3_HOST_INPUT_OK&&token){struct ssx3_native_controller_result cleanup={0};if(!detach(c,&cleanup)){if(!result->cleanup)result->cleanup=cleanup.host;result->map=cleanup.map;result->native_error=first_error?first_error:cleanup.native_error;return 0;}if(cleanup.native_error&&!first_error)first_error=cleanup.native_error;}
  if(result->cleanup){result->native_error=first_error;return 1;}
  if(result->host==SSX3_HOST_INPUT_DISCONNECTED||result->host==SSX3_HOST_INPUT_UNAVAILABLE){result->absent_reason=result->host;result->host=SSX3_HOST_INPUT_OK;result->native_error=first_error;return 1;}
  if(result->host!=SSX3_HOST_INPUT_OK){result->native_error=first_error;return 1;}
  c->sdl_profile=actual;
  if(!c->use_default){result->map=ssx3_host_input_map_profile_from_sdl(&actual,&c->profile);
  if(result->map!=SSX3_MAP_OK){struct ssx3_native_controller_result cleanup={0};detach(c,&cleanup);if(cleanup.host!=SSX3_HOST_INPUT_OK)result->host=cleanup.host;if(cleanup.native_error&&!first_error)first_error=cleanup.native_error;result->native_error=first_error;return 0;}
  result->map=ssx3_host_input_map_init(&c->mapper,&c->config,&c->profile,1);
  if(result->map!=SSX3_MAP_OK){operation_error=0;ssx3_host_input_code close=ssx3_native_input_owner_device_close(c->host,c->token,&operation_error);
   if(close==SSX3_HOST_INPUT_OK)c->token=0;else result->host=close;if(!first_error)first_error=operation_error;result->native_error=first_error;return 0;}}
 }
 ssx3_host_input_report report;ssx3_host_input_retirement retirement={0};
 pthread_mutex_lock(&c->feedback_lock);while(c->feedback_busy){int e=pthread_cond_wait(&c->feedback_changed,&c->feedback_lock);if(e){pthread_mutex_unlock(&c->feedback_lock);result->native_error=e;return 0;}}uint64_t poll_token=atomic_load(&c->token);if(!poll_token){pthread_mutex_unlock(&c->feedback_lock);result->native_error=first_error;return 1;}c->feedback_busy=1;pthread_mutex_unlock(&c->feedback_lock);
 operation_error=0;result->host=ssx3_native_input_owner_poll(c->host,poll_token,&report,&retirement,&operation_error);
 pthread_mutex_lock(&c->feedback_lock);if(retirement.consumed){atomic_store(&c->token,0);c->effect_active=c->effect_uncertain=0;c->effect_failure=SSX3_HOST_INPUT_OK;}c->feedback_busy=0;pthread_cond_broadcast(&c->feedback_changed);pthread_mutex_unlock(&c->feedback_lock);
 if(retirement.cleanup_attempted&&retirement.cleanup!=SSX3_HOST_INPUT_OK){result->cleanup=retirement.cleanup;result->native_error=first_error?first_error:operation_error;return 1;}
 if(operation_error&&!first_error)first_error=operation_error;
 if(result->host==SSX3_HOST_INPUT_UNFOCUSED){result->native_error=first_error;return 1;}
 if(result->host!=SSX3_HOST_INPUT_OK){ssx3_host_input_code poll_error=result->host;struct ssx3_native_controller_result cleanup={0};
  int cleaned=detach(c,&cleanup);if(cleanup.native_error&&!first_error)first_error=cleanup.native_error;
  result->native_error=first_error;if(!cleaned){result->host=cleanup.host;result->map=cleanup.map;return 1;}
  if(poll_error==SSX3_HOST_INPUT_DISCONNECTED||poll_error==SSX3_HOST_INPUT_UNAVAILABLE){result->absent_reason=poll_error;result->host=SSX3_HOST_INPUT_OK;return 1;}
  result->host=poll_error;return 1;
 }
 ssx3_host_input_code rumble_error=SSX3_HOST_INPUT_OK;
 uint16_t desired0=atomic_load(&c->desired[0]),desired1=atomic_load(&c->desired[1]);
 if(!supplemental&&(atomic_load(&c->rumble_rearm)||desired0!=c->sent[0]||desired1!=c->sent[1])){
  ssx3_host_input_rumble rumble={{0}};int rumble_available=native_rumble_request(&c->sdl_profile,desired0,desired1,&rumble);
  pthread_mutex_lock(&c->feedback_lock);while(c->feedback_busy){int e=pthread_cond_wait(&c->feedback_changed,&c->feedback_lock);if(e){pthread_mutex_unlock(&c->feedback_lock);result->native_error=e;return 0;}}uint64_t output_token=atomic_load(&c->token);if(!output_token){pthread_mutex_unlock(&c->feedback_lock);rumble_error=SSX3_HOST_INPUT_UNAVAILABLE;goto output_done;}atomic_exchange(&c->rumble_rearm,0);c->feedback_busy=1;pthread_mutex_unlock(&c->feedback_lock);
  c->sent[0]=desired0;c->sent[1]=desired1;
  ssx3_host_input_retirement output_retirement={0};operation_error=0;rumble_error=rumble_available?ssx3_native_input_owner_rumble(c->host,output_token,&rumble,&output_retirement,&operation_error):SSX3_HOST_INPUT_UNAVAILABLE;
  if(operation_error&&!first_error)first_error=operation_error;
  pthread_mutex_lock(&c->feedback_lock);
  if(output_retirement.consumed){atomic_store(&c->token,0);c->effect_active=c->effect_uncertain=0;c->effect_failure=SSX3_HOST_INPUT_OK;}
  else if(output_retirement.cleanup_attempted&&output_retirement.cleanup!=SSX3_HOST_INPUT_OK){result->cleanup=output_retirement.cleanup;if(!c->effect_uncertain)c->effect_failure=rumble_error;c->effect_uncertain=1;}
  else if(rumble_error==SSX3_HOST_INPUT_OK){c->effect[0]=desired0;c->effect[1]=desired1;c->effect_active=desired0||desired1;c->effect_uncertain=0;c->effect_failure=SSX3_HOST_INPUT_OK;c->effect_ms=0;
   int e=monotonic_ms(&c->effect_ms);if(e&&!first_error)first_error=e;
  }else if(rumble_error==SSX3_HOST_INPUT_UNFOCUSED&&!operation_error){atomic_store(&c->rumble_rearm,1);}
  else if((!rumble_available||(rumble_error==SSX3_HOST_INPUT_UNAVAILABLE&&!desired0&&!desired1&&!operation_error))&&!c->effect_active&&!c->effect_uncertain){c->effect_failure=SSX3_HOST_INPUT_OK;}
  else {if(!c->effect_uncertain)c->effect_failure=rumble_error;c->effect_uncertain=1;}
  c->feedback_busy=0;pthread_cond_broadcast(&c->feedback_changed);pthread_mutex_unlock(&c->feedback_lock);
 }
 output_done:
 result->rumble=rumble_error;result->native_error=first_error;
 if(c->use_default){default_controls(&c->sdl_profile,&report,out);result->sample_count=24;return 1;}
 ssx3_host_input_map_frame frame;result->map=ssx3_host_input_map_update(c->mapper,1,&report,&frame);
 if(result->map==SSX3_MAP_UNCHANGED)result->map=ssx3_host_input_map_read(c->mapper,&frame);
 if(result->map!=SSX3_MAP_OK)return 0;
 struct ssx3_native_controller_state state={0};
 for(size_t i=0;i<c->output_count;i++){
  struct admitted_binding binding=c->output[i];int32_t value=frame.values[binding.index].value_q16;
  int32_t minimum=binding.destination<16?0:-65536;
  if(value<minimum||value>65536){if(!c->clamp_range){if(!result->native_error)result->native_error=ERANGE;return 0;}value=value<minimum?minimum:65536;}
  if(binding.destination<8)state.digital[binding.destination]=(unsigned char)((uint32_t)value>=binding.threshold);
  else if(binding.destination<16)state.pressure[binding.destination-8]=(uint8_t)(((int64_t)value*255+32768)/65536);
  else {value*=binding.sign;int32_t axis=value>=0?(int32_t)(((int64_t)value*32767+32768)/65536):-(int32_t)((-(int64_t)value*32768+32768)/65536);state.axis[binding.destination-16]=(int16_t)axis;}
 }
 *out=state;result->sample_count=24;return 1;
}
void ssx3_native_controller_start_polling(struct ssx3_native_controller *c)
{c->polling=1;}
static int observe(struct ssx3_native_controller *c,struct ssx3_native_controller_state *out,
 struct ssx3_native_controller_result *result,int supplemental)
{
 int ok=sample_device(c,out,result,supplemental);
 if(!c||!c->polling||!out||!result)return ok;
 uint64_t token=atomic_load(&c->token),at=0;
 if(ok&&token&&result->sample_count==24&&!result->native_error){
  struct timespec now;int e=ssx3_host_monotonic(&now);
  if(e){result->native_error=e;ok=0;}
  else at=(uint64_t)now.tv_sec*1000000000u+now.tv_nsec;
 }
 pthread_mutex_lock(&c->feedback_lock);
 if(!at||token!=c->history_token)reset_history(c);
 if(at){
  c->history_token=token;
  ssx3_native_pad_publish(&c->history,out,at);
  if(!supplemental){
   struct ssx3_native_pad_window window;
   if(ssx3_native_pad_read(&c->history,c->row_ns,at,&window))*out=window.last.state;
   c->row_ns=at;
  }
 }
 pthread_mutex_unlock(&c->feedback_lock);
 if(at&&ssx3_frame_profile_enabled()){
  if(!c->report_ns)c->report_ns=at;
  else ++c->observations;
  if(at-c->report_ns>=1000000000u){
   ssx3_frame_profile_log("NATIVE_PAD_RATE monotonic_ns=%llu token=%llu polls=%u span_ns=%llu\n",
    (unsigned long long)at,(unsigned long long)token,c->observations,(unsigned long long)(at-c->report_ns));
   c->report_ns=at;c->observations=0;
  }
 }
 return ok;
}
int ssx3_native_controller_sample_raw(struct ssx3_native_controller *c,struct ssx3_native_controller_state *out,
 struct ssx3_native_controller_result *result)
{return observe(c,out,result,0);}
int ssx3_native_controller_poll(struct ssx3_native_controller *c,struct ssx3_native_controller_result *result)
{
 struct ssx3_native_controller_state state;
 return observe(c,&state,result,1)&&!result->native_error&&!result->cleanup&&!result->map&&
  (result->host==SSX3_HOST_INPUT_OK||result->host==SSX3_HOST_INPUT_UNFOCUSED);
}
int ssx3_native_controller_read(struct ssx3_native_controller *c,uint64_t after,uint64_t cutoff,struct ssx3_native_pad_window *out)
{
 if(!c||!out||!c->polling)return 0;
 pthread_mutex_lock(&c->feedback_lock);
 int valid=c->history_token&&c->history_token==atomic_load(&c->token)&&atomic_load(&c->present)&&
  ssx3_native_pad_read(&c->history,after,cutoff,out);
 if(valid)out->token=c->history_token;
 pthread_mutex_unlock(&c->feedback_lock);return valid;
}
int ssx3_native_controller_sample(struct ssx3_native_controller *c,const struct ssx3_native_input_calibration calibration[24],struct ssx3_native_input_controls *out,struct ssx3_native_controller_result *result)
{if(!calibration||!out)return 0;struct ssx3_native_controller_state state;int okay=ssx3_native_controller_sample_raw(c,&state,result);
 if(okay&&result->sample_count)ssx3_native_input_convert(&state,calibration,out);return okay&&result->cleanup==SSX3_HOST_INPUT_OK;}
int ssx3_native_controller_pump_rumble(struct ssx3_native_controller *c,struct ssx3_native_controller_result *result)
{
 if(!c||!result)return 0;memset(result,0,sizeof *result);pthread_mutex_lock(&c->feedback_lock);
 if(atomic_load(&c->rumble_rearm)){pthread_mutex_unlock(&c->feedback_lock);return 1;}
 if(c->feedback_busy){pthread_mutex_unlock(&c->feedback_lock);return 1;}
 if(c->effect_uncertain){result->host=c->effect_failure;pthread_mutex_unlock(&c->feedback_lock);return 0;}
 if(!c->effect_active){pthread_mutex_unlock(&c->feedback_lock);return 1;}
 uint64_t now;int e=monotonic_ms(&now);if(e){result->native_error=e;pthread_mutex_unlock(&c->feedback_lock);return 0;}
 if(now-c->effect_ms<c->refresh_ms){pthread_mutex_unlock(&c->feedback_lock);return 1;}
 ssx3_host_input_rumble rumble={{0}};int rumble_available=native_rumble_request(&c->sdl_profile,c->effect[0],c->effect[1],&rumble);
 uint64_t token=atomic_load(&c->token);c->feedback_busy=1;pthread_mutex_unlock(&c->feedback_lock);
 ssx3_host_input_retirement retirement={0};result->host=rumble_available?ssx3_native_input_owner_rumble(c->host,token,&rumble,&retirement,&result->native_error):SSX3_HOST_INPUT_UNAVAILABLE;
 pthread_mutex_lock(&c->feedback_lock);if(retirement.consumed){atomic_store(&c->token,0);c->effect_active=c->effect_uncertain=0;c->effect_failure=SSX3_HOST_INPUT_OK;result->absent_reason=result->host;result->host=SSX3_HOST_INPUT_OK;}else if(retirement.cleanup_attempted&&retirement.cleanup!=SSX3_HOST_INPUT_OK){result->rumble=result->host;result->cleanup=retirement.cleanup;if(!c->effect_uncertain)c->effect_failure=result->host;c->effect_uncertain=1;}else if(result->host==SSX3_HOST_INPUT_OK)c->effect_ms=now;else if(result->host==SSX3_HOST_INPUT_UNFOCUSED&&!result->native_error){atomic_store(&c->rumble_rearm,1);result->host=SSX3_HOST_INPUT_OK;}else {c->effect_uncertain=1;c->effect_failure=result->host;}c->feedback_busy=0;pthread_cond_broadcast(&c->feedback_changed);
 pthread_mutex_unlock(&c->feedback_lock);return result->host==SSX3_HOST_INPUT_OK&&!result->native_error&&result->cleanup==SSX3_HOST_INPUT_OK;
}
int ssx3_native_controller_close(struct ssx3_native_controller **owner,struct ssx3_native_controller_result *result)
{
 if(!owner||!*owner||!result)return 0;memset(result,0,sizeof *result);struct ssx3_native_controller *c=*owner;
 if(!detach(c,result))return 0;pthread_cond_destroy(&c->feedback_changed);pthread_mutex_destroy(&c->feedback_lock);free(c->bindings);free(c);*owner=NULL;return 1;
}
