#define _GNU_SOURCE
#include "native_process_input.h"
#include "native_input_engine.h"
#include "native_fixed_clock.h"
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>
struct ssx3_native_process_input {
 pthread_t main_actor,source_actor;pthread_mutex_t lock,replay_lock;int close_error,replay_lock_live,main_actor_live,replay_ready,controls_prepared,controls_ready,session_owned,source_active,opening,closing,retired,observations_retiring;
 ssx3_startup_native_graphics *graphics;ssx3_host_input_sdl *backend;ssx3_host_input *host;
 struct ssx3_native_controller *controllers[4];struct ssx3_native_input_calibration calibration[24];
 struct ssx3_native_replay_cell cells[30][4];struct ssx3_native_replay_input replay,*current;
 struct ssx3_native_game_controls controls[4];struct ssx3_native_input_consumer consumer;
 struct ssx3_native_control_snapshot_owner *control_snapshots;_Atomic int consume_error;
 struct ssx3_native_input_engine engine;struct ssx3_native_execution_manager *execution;
 _Atomic unsigned player_borrowers;
};
struct ssx3_host_menu_input *ssx3_native_process_input_menu_input(struct ssx3_native_process_input *p)
{return p?ssx3_startup_native_graphics_menu_input(p->graphics):NULL;}
static int on_main(const struct ssx3_native_process_input *p){return p&&p->main_actor_live&&pthread_equal(p->main_actor,pthread_self());}
static int on_source(const struct ssx3_native_process_input *p){return p&&pthread_equal(p->source_actor,pthread_self());}
int ssx3_native_process_input_source_create(struct ssx3_native_process_input **out,ssx3_startup_native_graphics *graphics,int *error)
{
 if(!out||*out||!graphics||!error)return 0;*error=0;if(syscall(SYS_gettid)==getpid()){*error=EPERM;return 0;}struct ssx3_native_process_input *p=calloc(1,sizeof *p);if(!p){*error=ENOMEM;return 0;}
 int e=pthread_mutex_init(&p->lock,NULL);if(e){free(p);*error=e;return 0;}
 e=pthread_mutex_init(&p->replay_lock,NULL);if(e){pthread_mutex_destroy(&p->lock);free(p);*error=e;return 0;}
 p->replay_lock_live=1;p->source_actor=pthread_self();p->graphics=graphics;p->consumer.current_replay=&p->current;
 atomic_init(&p->consume_error,0);
 ssx3_native_input_engine_init(&p->engine,&p->current,&p->replay_lock);*out=p;return 1;
}
int ssx3_native_process_input_open(struct ssx3_native_process_input **out,ssx3_startup_native_graphics *graphics,uint32_t focused,uint32_t refresh,uint32_t duration,struct ssx3_native_process_input_outcome *result)
{
 if(!out||!*out||!graphics||!result||focused>1||!refresh||duration<=refresh)return 0;memset(result,0,sizeof *result);
 if(syscall(SYS_gettid)!=getpid()){result->native_error=EPERM;return 0;}
 struct ssx3_native_process_input *p=*out;if(p->graphics!=graphics||p->main_actor_live||ssx3_startup_native_graphics_input_attached(graphics)){result->native_error=EBUSY;return 0;}
 p->main_actor=pthread_self();p->main_actor_live=1;
 ssx3_host_input_sdl_config config={SSX3_HOST_INPUT_SDL_CONTROLLER,duration};ssx3_host_input_callbacks callbacks;
 result->host=ssx3_host_input_sdl_create(&p->backend,&config);if(result->host)return 0;
 result->host=ssx3_host_input_sdl_callbacks(p->backend,&callbacks);if(result->host)return 0;
 ssx3_host_input_config host_config={4,focused};result->host=ssx3_host_input_init(&p->host,&host_config,&callbacks);if(result->host)return 0;
 result->window=ssx3_startup_native_graphics_input_open(graphics,p->host,p->backend,refresh,duration);
 p->session_owned=ssx3_startup_native_graphics_input_attached(graphics);if(result->window.code)return 0;
 for(unsigned i=0;i<4;i++){result->window=ssx3_startup_native_graphics_input_controller(graphics,i,&p->controllers[i]);if(result->window.code)return 0;}
 ssx3_native_input_calibration_default(p->calibration);
 result->native_error=ssx3_native_replay_input_init_checked(&p->replay,p->cells,p->controllers,4,p->calibration);if(result->native_error)return 0;
 p->replay_ready=1;result->success=1;return 1;
}
int ssx3_native_process_input_source_start(struct ssx3_native_process_input *p,struct ssx3_native_timer_service *timers,int32_t frequency,int *error)
{
 if(!p||!error)return 0;*error=0;if(!on_source(p)){*error=EPERM;return 0;}if(!timers||frequency<=0){*error=EINVAL;return 0;}pthread_mutex_lock(&p->lock);
 if(p->source_active||p->opening||p->closing||p->retired){pthread_mutex_unlock(&p->lock);*error=EBUSY;return 0;}p->opening=1;pthread_mutex_unlock(&p->lock);
 int okay=ssx3_native_execution_manager_open(&p->execution,timers,&p->engine.engine,frequency,error);
 pthread_mutex_lock(&p->lock);p->opening=0;p->source_active=p->execution!=NULL;pthread_mutex_unlock(&p->lock);return okay;
}
/* E1C30: construct the four owner-held states after early replay publication. */
int ssx3_native_process_input_source_controls_prepare_continue(struct ssx3_native_process_input *p,struct ssx3_native_input_lifecycle_outcome *out)
{
 if(!out)return 0;*out=(struct ssx3_native_input_lifecycle_outcome){0};int *error=&out->error;if(!p){*error=EINVAL;return 0;}if(!on_source(p)){*error=EPERM;return 0;}
 int e=pthread_mutex_lock(&p->lock);if(e){*error=e;return 0;}
 if(!p->current||p->controls_prepared||p->observations_retiring||p->closing||p->retired)e=EINVAL;
 else if(!(e=ssx3_native_control_snapshot_owner_open(&p->control_snapshots))){
  p->consume_error=0;for(unsigned i=0;i<4;i++){ssx3_native_game_controls_init(&p->controls[i]);p->consumer.channels[i]=&p->controls[i];}p->controls_prepared=1;out->completed=1;
 }
 int u=pthread_mutex_unlock(&p->lock);*error=e?e:u;return !*error;
}
int ssx3_native_process_input_source_controls_prepare(struct ssx3_native_process_input *p,int *error)
{if(!error)return 0;struct ssx3_native_input_lifecycle_outcome out={0};int ok=ssx3_native_process_input_source_controls_prepare_continue(p,&out);*error=out.error;return ok;}
/* Consumer attachment remains after the real replay is published. */
int ssx3_native_process_input_source_controls_init_continue(struct ssx3_native_process_input *p,struct ssx3_native_input_lifecycle_outcome *out)
{
 if(!out)return 0;*out=(struct ssx3_native_input_lifecycle_outcome){0};int *error=&out->error;if(!p){*error=EINVAL;return 0;}if(!on_source(p)){*error=EPERM;return 0;}
 int e=pthread_mutex_lock(&p->lock);if(e){*error=e;return 0;}
 if(!p->current||!p->controls_prepared||p->controls_ready||p->observations_retiring||p->closing||p->retired)e=EINVAL;
 else {if(!p->control_snapshots){e=ssx3_native_control_snapshot_owner_open(&p->control_snapshots);if(!e)p->consume_error=0;}
  if(!e){for(unsigned i=0;i<4;i++)p->consumer.channels[i]=&p->controls[i];p->controls_ready=1;out->completed=1;}}
 int u=pthread_mutex_unlock(&p->lock);*error=e?e:u;return !*error;
}
int ssx3_native_process_input_source_controls_init(struct ssx3_native_process_input *p,int *error)
{if(!error)return 0;struct ssx3_native_input_lifecycle_outcome out={0};int ok=ssx3_native_process_input_source_controls_init_continue(p,&out);*error=out.error;return ok;}
/* E22E2 executes on the actual successor load task. Preparation happened on
 * Source; its existing consumer channels are already bound to these owners.
 * The manager's task completion publishes this flag and later map attachment
 * before Source starts the successor. */
int ssx3_native_process_input_worker_controls_init_continue(struct ssx3_native_process_input *p,struct ssx3_native_execution_task *task,struct ssx3_native_input_lifecycle_outcome *out)
{
 if(!out)return 0;*out=(struct ssx3_native_input_lifecycle_outcome){0};int *error=&out->error;if(!p||!task){*error=EINVAL;return 0;}
 if(!ssx3_native_execution_manager_is_running_task(p->execution,task)){*error=EPERM;return 0;}
 int e=pthread_mutex_lock(&p->lock);if(e){*error=e;return 0;}
 if(!p->current||!p->controls_prepared||p->controls_ready||p->observations_retiring||p->closing||p->retired)e=EINVAL;
 else {if(!p->control_snapshots){e=ssx3_native_control_snapshot_owner_open(&p->control_snapshots);if(!e)p->consume_error=0;}if(!e){p->controls_ready=1;out->completed=1;}}
 int u=pthread_mutex_unlock(&p->lock);*error=e?e:u;return !*error;
}
int ssx3_native_process_input_worker_controls_init(struct ssx3_native_process_input *p,struct ssx3_native_execution_task *task,int *error)
{if(!error)return 0;struct ssx3_native_input_lifecycle_outcome out={0};int ok=ssx3_native_process_input_worker_controls_init_continue(p,task,&out);*error=out.error;return ok;}
int ssx3_native_process_input_source_controls_close_continue(struct ssx3_native_process_input *p,struct ssx3_native_input_lifecycle_outcome *out)
{
 if(!out)return 0;*out=(struct ssx3_native_input_lifecycle_outcome){0};int *error=&out->error;if(!p){*error=EINVAL;return 0;}if(!on_source(p)){*error=EPERM;return 0;}
 int e=pthread_mutex_lock(&p->lock);if(e){*error=e;return 0;}
 if(!p->controls_ready)e=EINVAL;else if(p->player_borrowers)e=EBUSY;
 else{if(p->control_snapshots)e=ssx3_native_control_snapshot_owner_close(&p->control_snapshots);if(!e){p->controls_ready=0;out->completed=1;}}
 int u=pthread_mutex_unlock(&p->lock);*error=e?e:u;return !*error;
}
int ssx3_native_process_input_source_controls_close(struct ssx3_native_process_input *p,int *error)
{if(!error)return 0;struct ssx3_native_input_lifecycle_outcome out={0};int ok=ssx3_native_process_input_source_controls_close_continue(p,&out);*error=out.error;return ok;}
int ssx3_native_process_input_acquire_player(struct ssx3_native_process_input *p)
{
 if(!on_source(p))return EPERM;
 int e=pthread_mutex_lock(&p->lock);if(e)return e;
 if(!p->controls_ready||!p->session_owned||p->closing||p->retired||p->player_borrowers==UINT32_MAX)e=EBUSY;
 else ++p->player_borrowers;
 int u=pthread_mutex_unlock(&p->lock);return e?e:u;
}
int ssx3_native_process_input_release_player(struct ssx3_native_process_input *p)
{
 if(!on_source(p))return EPERM;
 int e=pthread_mutex_lock(&p->lock);if(e)return e;
 if(!p->player_borrowers)e=EINVAL;else --p->player_borrowers;
 int u=pthread_mutex_unlock(&p->lock);return e?e:u;
}
int ssx3_native_process_input_source_publish_continue(struct ssx3_native_process_input *p,struct ssx3_native_input_lifecycle_outcome *out)
{
 if(!out)return 0;*out=(struct ssx3_native_input_lifecycle_outcome){0};int *error=&out->error;if(!p){*error=EINVAL;return 0;}if(!on_source(p)){*error=EPERM;return 0;}
 int e=pthread_mutex_lock(&p->replay_lock);if(e){*error=e;return 0;}
 e=pthread_mutex_lock(&p->lock);if(e){pthread_mutex_unlock(&p->replay_lock);*error=e;return 0;}
 if(!p->source_active||!p->replay_ready||p->retired||p->current||p->observations_retiring||p->closing)e=EINVAL;else {p->current=&p->replay;out->completed=1;}
 int u=pthread_mutex_unlock(&p->lock),v=pthread_mutex_unlock(&p->replay_lock);*error=e?e:u?u:v;return !*error;
}
int ssx3_native_process_input_source_publish(struct ssx3_native_process_input *p,int *error)
{if(!error)return 0;struct ssx3_native_input_lifecycle_outcome out={0};int ok=ssx3_native_process_input_source_publish_continue(p,&out);*error=out.error;return ok;}
int ssx3_native_process_input_source_retire_continue(struct ssx3_native_process_input *p,struct ssx3_native_input_lifecycle_outcome *out)
{
 if(!out)return 0;*out=(struct ssx3_native_input_lifecycle_outcome){0};int *error=&out->error;if(!p){*error=EINVAL;return 0;}if(!on_source(p)){*error=EPERM;return 0;}
 int e=pthread_mutex_lock(&p->lock);if(e){*error=e;return 0;}
 if(!p->replay_lock_live||p->controls_ready)e=EBUSY;else p->observations_retiring=1;
 int u=pthread_mutex_unlock(&p->lock);if(e||u){*error=e?e:u;return 0;}
 /* The timer can already be behind after synchronous MAIN input requests.
  * Refuse its next capture before waiting for the current one, rather than
  * allowing repeated lock reacquisition to starve real replay retirement. */
 ssx3_native_input_engine_retire_capture(&p->engine);
 e=pthread_mutex_lock(&p->replay_lock);if(e){*error=e;return 0;}
 e=pthread_mutex_lock(&p->lock);if(e){pthread_mutex_unlock(&p->replay_lock);*error=e;return 0;}
 if(p->replay.timeline)e=ssx3_native_replay_input_close(&p->replay);
 if(!e&&p->control_snapshots)e=ssx3_native_control_snapshot_owner_close(&p->control_snapshots);
 if(!e){p->current=NULL;p->retired=1;out->completed=1;for(unsigned i=0;i<4;i++)p->consumer.channels[i]=NULL;}
 u=pthread_mutex_unlock(&p->lock);int v=pthread_mutex_unlock(&p->replay_lock);*error=e?e:u?u:v;return !*error;
}
int ssx3_native_process_input_source_retire(struct ssx3_native_process_input *p,int *error)
{if(!error)return 0;struct ssx3_native_input_lifecycle_outcome out={0};int ok=ssx3_native_process_input_source_retire_continue(p,&out);*error=out.error;return ok;}
int ssx3_native_process_input_detach(struct ssx3_native_process_input *p,struct ssx3_native_process_input_outcome *result)
{
 if(!p||!result)return 0;memset(result,0,sizeof *result);
 if(!p->main_actor_live&&syscall(SYS_gettid)==getpid()){p->main_actor=pthread_self();p->main_actor_live=1;}
 if(!on_main(p)){result->native_error=EPERM;return 0;}
 if(!p->retired){result->native_error=EBUSY;return 0;}
 if(p->session_owned){result->window=ssx3_startup_native_graphics_input_close(p->graphics);if(result->window.code)return 0;p->session_owned=0;}
 if(p->host){result->host=ssx3_host_input_destroy(&p->host);if(result->host)return 0;}
 if(p->backend){result->host=ssx3_host_input_sdl_destroy(&p->backend);if(result->host)return 0;}
 result->success=1;return 1;
}
int ssx3_native_process_input_source_stop_continue(struct ssx3_native_process_input *p,int *error,struct ssx3_native_execution_retirement *out)
{
 if(!p||!error||!out)return 0;*out=(struct ssx3_native_execution_retirement){0};*error=0;if(!on_source(p)){*error=EPERM;return 0;}pthread_mutex_lock(&p->lock);
 if(!p->source_active||p->opening){pthread_mutex_unlock(&p->lock);*error=EBUSY;return 0;}p->opening=1;pthread_mutex_unlock(&p->lock);
 int okay=ssx3_native_execution_manager_close_continue(&p->execution,error,out);
 pthread_mutex_lock(&p->lock);p->source_active=p->execution!=NULL;p->opening=0;pthread_mutex_unlock(&p->lock);return okay;
}
int ssx3_native_process_input_source_stop(struct ssx3_native_process_input *p,int *error)
{struct ssx3_native_execution_retirement out={0};return ssx3_native_process_input_source_stop_continue(p,error,&out);}
struct ssx3_native_execution_manager *ssx3_native_process_input_execution(struct ssx3_native_process_input *p){return p?p->execution:NULL;}
uint32_t ssx3_native_process_input_latest(struct ssx3_native_process_input *p){return p&&p->current?ssx3_native_replay_input_select_latest(p->current):0;}
int ssx3_native_process_input_consume_checked(struct ssx3_native_process_input *p,int *consumed)
{
 if(!p||!consumed)return EINVAL;*consumed=0;if(!on_source(p))return EPERM;
 int e=pthread_mutex_lock(&p->lock);if(e)return e;
 if(p->consume_error)e=p->consume_error;
 else if(p->retired||p->closing||p->observations_retiring)e=ECANCELED;
 else if(p->current&&p->controls_prepared&&p->control_snapshots)e=ssx3_native_input_consume_checked(&p->consumer,consumed);
 if(!e&&*consumed){const struct ssx3_native_game_controls *channels[4]={p->consumer.channels[0],p->consumer.channels[1],p->consumer.channels[2],p->consumer.channels[3]};
  e=ssx3_native_control_snapshot_owner_publish(p->control_snapshots,channels);}
 if(e&&*consumed)p->consume_error=e;
 int u=pthread_mutex_unlock(&p->lock);if(u&&*consumed){int expected=0;atomic_compare_exchange_strong(&p->consume_error,&expected,u);}return e?e:u;
}
int ssx3_native_process_input_consume(struct ssx3_native_process_input *p)
{int consumed=0;return !ssx3_native_process_input_consume_checked(p,&consumed)&&consumed;}
int ssx3_native_process_input_snapshot_borrow(struct ssx3_native_process_input *p,struct ssx3_native_control_snapshot **out)
{
 if(!p||!out||*out)return EINVAL;if(!on_source(p))return EPERM;
 int e=pthread_mutex_lock(&p->lock);if(e)return e;
 if(p->consume_error)e=p->consume_error;else if(!p->control_snapshots||p->retired||p->closing||p->observations_retiring)e=EBUSY;
 else e=ssx3_native_control_snapshot_owner_borrow(p->control_snapshots,out);
 int u=pthread_mutex_unlock(&p->lock);return e?e:u;
}
int ssx3_native_process_input_snapshot_view(struct ssx3_native_process_input *p,const struct ssx3_native_control_snapshot *snapshot,unsigned port,const struct ssx3_native_game_controls **out)
{
 if(!p||!snapshot||!out||*out)return EINVAL;if(!on_source(p))return EPERM;
 int e=pthread_mutex_lock(&p->lock);if(e)return e;
 if(p->consume_error)e=p->consume_error;else if(!p->control_snapshots||p->retired||p->closing||p->observations_retiring)e=EBUSY;
 else e=ssx3_native_control_snapshot_owner_view(p->control_snapshots,snapshot,port,out);
 int u=pthread_mutex_unlock(&p->lock);return e?e:u;
}
int ssx3_native_process_input_reader_open(struct ssx3_native_process_input *p,struct ssx3_native_input_reader *reader,struct ssx3_native_input_timeline **out)
{
 if(!p||!reader||reader->token||reader->generation||!out||*out||!on_source(p)||!p->current||!p->current->timeline)return EINVAL;
 if(p->observations_retiring||p->closing||p->retired)return EBUSY;
 int e=ssx3_native_input_timeline_register(p->current->timeline,reader);
 if(reader->token)*out=p->current->timeline;return e;
}
static int decoded_register(void *context,struct ssx3_native_input_timeline **timeline,struct ssx3_native_input_reader *reader)
{return ssx3_native_process_input_reader_open(context,reader,timeline);}
int ssx3_native_process_input_decoded_open(struct ssx3_native_process_input *p,struct ssx3_native_decoded_input **out)
{
 if(!p||!out||*out)return EINVAL;if(!on_source(p))return EPERM;
 int e=pthread_mutex_lock(&p->lock);if(e)return e;
 if(!p->controls_ready||!p->replay_ready||p->observations_retiring||p->closing||p->retired)e=EBUSY;
 int u=pthread_mutex_unlock(&p->lock);if(e||u)return e?e:u;
 return ssx3_native_decoded_input_open(out,p->calibration,decoded_register,p);
}
int ssx3_native_process_input_capture_barrier(struct ssx3_native_process_input *p,uint64_t cutoff)
{
 if(!p)return EINVAL;if(!on_source(p))return EPERM;
 if(!p->replay_lock_live||!p->current||p->observations_retiring||p->closing||p->retired)return EBUSY;
 int e=pthread_mutex_trylock(&p->replay_lock);if(e==EBUSY)return EAGAIN;if(e)return e;
 uint64_t now=0;e=ssx3_native_fixed_clock_now(&now);if(!e&&now<=cutoff)e=EAGAIN;
 int u=pthread_mutex_unlock(&p->replay_lock);return e?e:u;
}
int ssx3_native_process_input_decoded_view(struct ssx3_native_process_input *p,const struct ssx3_native_decoded_input *reader,
 const struct ssx3_native_decoded_loan *loan,const struct ssx3_native_decoded_snapshot **out)
{
 if(!p||!reader||!loan||!out)return EINVAL;if(!on_source(p))return EPERM;
 if(!p->current||p->observations_retiring||p->closing||p->retired)return EBUSY;
 if(!ssx3_native_decoded_input_uses_timeline(reader,p->current->timeline))return EINVAL;
 return ssx3_native_decoded_input_view(reader,loan,out);
}
struct ssx3_native_controller *ssx3_native_process_input_motor_controller(struct ssx3_native_process_input *owner,const struct ssx3_native_controller *device,int *error)
{
 if(!error)return NULL;*error=0;if(!owner||!device){*error=EINVAL;return NULL;}
 if(!on_source(owner)){*error=EPERM;return NULL;}
 if(!owner->session_owned){*error=ENODEV;return NULL;}
 for(unsigned i=0;i<4;i++)if(owner->controllers[i]==device)return owner->controllers[i];
 *error=ENODEV;return NULL;
}
int ssx3_native_process_input_reset_motors(struct ssx3_native_process_input *owner,unsigned *cursor)
{
 if(!owner||!cursor||*cursor>8)return EINVAL;if(!on_source(owner))return EPERM;if(!owner->session_owned)return ENODEV;
 while(*cursor<8){unsigned port=*cursor/2,motor=*cursor%2;struct ssx3_native_controller *controller=owner->controllers[port];
  if(!controller)return ENODEV;if(!ssx3_native_controller_set_motor_strength(controller,motor,0.0f))return EIO;++*cursor;}
 return 0;
}
int ssx3_native_process_input_set_motors(struct ssx3_native_process_input *owner,unsigned port,float first,float second,int *error)
{
 if(!error)return 0;*error=0;if(!owner||port>=4){*error=EINVAL;return 0;}if(!on_source(owner)){*error=EPERM;return 0;}
 if(!owner->session_owned||!owner->controllers[port]){*error=ENODEV;return 0;}
 if(!ssx3_native_controller_set_motor_strength(owner->controllers[port],0,first)||!ssx3_native_controller_set_motor_strength(owner->controllers[port],1,second)){*error=EIO;return 0;}
 return 1;
}
const struct ssx3_native_controller *ssx3_native_process_input_controller(const struct ssx3_native_process_input *owner,unsigned port)
{return owner&&port<4&&owner->session_owned?owner->controllers[port]:NULL;}
const struct ssx3_native_game_controls *ssx3_native_process_input_controls(const struct ssx3_native_process_input *p,unsigned index){return p&&p->controls_prepared&&index<4?&p->controls[index]:NULL;}
struct ssx3_native_gpu_window_outcome ssx3_native_process_input_roster(struct ssx3_native_process_input *p,ssx3_host_input_sdl_device_info *items,uint32_t capacity,uint32_t *count)
{if(!on_main(p))return(struct ssx3_native_gpu_window_outcome){.code=SSX3_NATIVE_GPU_WINDOW_THREAD};return ssx3_startup_native_graphics_input_roster(p->graphics,items,capacity,count);}

struct ssx3_native_gpu_window_outcome ssx3_native_process_input_bind(struct ssx3_native_process_input *p,unsigned index,const ssx3_host_input_selection *selection,const ssx3_host_input_map_config *config,const struct ssx3_native_control_binding *bindings,size_t count,int shared,int clamp)
{if(!on_main(p))return(struct ssx3_native_gpu_window_outcome){.code=SSX3_NATIVE_GPU_WINDOW_THREAD};pthread_mutex_lock(&p->lock);if(p->source_active||p->opening||p->closing){pthread_mutex_unlock(&p->lock);return(struct ssx3_native_gpu_window_outcome){.code=SSX3_NATIVE_GPU_WINDOW_BUSY};}struct ssx3_native_gpu_window_outcome r=ssx3_startup_native_graphics_input_bind(p->graphics,index,selection,config,bindings,count,shared,clamp);pthread_mutex_unlock(&p->lock);return r;}
struct ssx3_native_gpu_window_outcome ssx3_native_process_input_unbind(struct ssx3_native_process_input *p,unsigned index)
{if(!on_main(p))return(struct ssx3_native_gpu_window_outcome){.code=SSX3_NATIVE_GPU_WINDOW_THREAD};pthread_mutex_lock(&p->lock);if(p->source_active||p->opening||p->closing){pthread_mutex_unlock(&p->lock);return(struct ssx3_native_gpu_window_outcome){.code=SSX3_NATIVE_GPU_WINDOW_BUSY};}struct ssx3_native_gpu_window_outcome r=ssx3_startup_native_graphics_input_unbind(p->graphics,index);pthread_mutex_unlock(&p->lock);return r;}
int ssx3_native_process_input_close(struct ssx3_native_process_input **owner,struct ssx3_native_process_input_outcome *result)
{
 if(!owner||!*owner||!result)return 0;struct ssx3_native_process_input *p=*owner;memset(result,0,sizeof *result);
 if(!p->main_actor_live&&syscall(SYS_gettid)==getpid()){p->main_actor=pthread_self();p->main_actor_live=1;}
 if(!on_main(p)){result->native_error=EPERM;return 0;}pthread_mutex_lock(&p->lock);if(p->source_active||p->opening||p->controls_ready||(p->replay_ready&&!p->retired)){pthread_mutex_unlock(&p->lock);result->native_error=EBUSY;return 0;}p->closing=1;pthread_mutex_unlock(&p->lock);
 if(p->session_owned){result->window=ssx3_startup_native_graphics_input_close(p->graphics);if(result->window.code)return 0;p->session_owned=0;}
 if(p->host){result->host=ssx3_host_input_destroy(&p->host);if(result->host)return 0;}
 if(p->backend){result->host=ssx3_host_input_sdl_destroy(&p->backend);if(result->host)return 0;}
 int e=0;
 if(p->control_snapshots){e=ssx3_native_control_snapshot_owner_close(&p->control_snapshots);if(e)goto retained;}
 if(p->replay.timeline){e=ssx3_native_replay_input_close(&p->replay);if(e)goto retained;}
 if(p->replay_lock_live){e=pthread_mutex_destroy(&p->replay_lock);if(e)goto retained;p->replay_lock_live=0;}
 e=pthread_mutex_destroy(&p->lock);if(e)goto retained;
 result->cleanup_error=p->close_error;free(p);*owner=NULL;result->success=1;return 1;
retained:
 if(!p->close_error)p->close_error=e;result->cleanup_error=p->close_error;result->native_error=e;return 0;
}
