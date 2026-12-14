#include "host_install.h"
#include "native_title_data.h"
#include "native_production_game_module.h"
#include "native_title_entry.h"
#include "native_outer_process.h"
#include "native_first_state_owner.h"
#include "native_process_state_retirement.h"
#include "native_game_process_context.h"
#include "native_game_process_input.h"
#include "native_process_startup.h"
#include "native_movie_owner.h"
#include "native_process_services.h"
#include "native_system_timezone.h"
#include "native_game_score_defaults.h"
#include "native_game_services_data.h"
#include "native_game_configuration.h"
#include "native_graphics_owner.h"
#include "native_graphics_wait.h"
#include "native_renderer_process.h"
#include "native_renderer_numeric.h"
#include "native_process_exit_callbacks.h"
#include "native_sound_device.h"
#include "host_video_settings.h"
#include <errno.h>
#include <stdio.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct ssx3_native_title_entry {
 struct ssx3_native_title_inputs in;
 ssx3_startup_native_graphics *graphics_core;
 struct ssx3_host_video_settings *video_settings;
 ssx3_startup_native_graphics_producer *producer;
 struct ssx3_native_process_services *services;
 struct ssx3_native_game_process_context process;
 struct ssx3_native_first_state_process frontend;
 struct ssx3_native_game_process_input engine;
 struct ssx3_native_process_startup startup;
 struct ssx3_renderer_process renderer;
 struct ssx3_graphics graphics;
 struct ssx3_render_world world;
 struct ssx3_native_system_preferences_owner preferences;
 struct ssx3_game_configuration configuration;
 struct ssx3_game_services_data services_data;
 struct ssx3_game_score_defaults score_defaults;
 struct ssx3_process_exit_callbacks exits;
 struct ssx3_native_outer_process outer;
 float view_backing[12][16];
 uint8_t gamma[256];
 uint32_t focus;
 int32_t priority;
 pthread_t source;
 pthread_mutex_t lock;pthread_cond_t changed;
 atomic_int finished,source_error,cleanup_error,source_cleaning,host_close,host_cancelled;
 int consumed_cleanup_error,consumed_operation_error;
 unsigned retry,device_attempted,source_started,thread_joined,graphics_ready,graphics_stopped;
 unsigned lock_live,condition_live;
 struct ssx3_native_process_state_retirement state_retirement;
 ssx3_native_graphics_outcome graphics_error;
 ssx3_native_graphics_outcome graphics_retirement_error;
};

static uint32_t read_u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int graphics_pending(ssx3_native_graphics_outcome result)
{return result.code==SSX3_NATIVE_GRAPHICS_BUSY||result.code==SSX3_NATIVE_GRAPHICS_TIMEOUT;}

/* Decode initial executable data at the load boundary. Section addresses are
 * serialized file metadata, never runtime keys. */
static int load_initial_data(struct ssx3_native_title_entry *t,uint32_t address,
 void *out,size_t bytes)
{
 struct ssx3_title_data data;
 if(ssx3_title_data_open(&data,t->in.executable,t->in.executable_bytes))return 0;
 const unsigned char *p=ssx3_title_data_field(&data,address,bytes,NULL);
 if(!p)return 0;
 memcpy(out,p,bytes);return 1;
}

/* 2060B0 seeds the shared game generator from 17EC91's local calendar.
 * Bracket the existing timezone service so the calendar and millisecond
 * fields refer to the same real sampled second. */
static int seed_game_random(struct ssx3_native_title_entry *t)
{
 for(;;){
  struct timespec before,after;struct ssx3_system_calendar c;
  if(clock_gettime(CLOCK_REALTIME,&before))return errno;
  int error=ssx3_native_system_local_calendar(&t->preferences.timezone,&c);if(error)return error;
  if(clock_gettime(CLOCK_REALTIME,&after))return errno;
  if(before.tv_sec!=after.tv_sec)continue;
  uint32_t seed=(uint32_t)c.hour*256u+c.minute+c.day;
  seed=seed*256u+c.month;seed=seed*256u+(uint32_t)(before.tv_nsec/1000000)+c.year;
  ssx3_game_random_seed(&t->world.random,seed);return 0;
 }
}

/* A failed loop returns with its real state owners still published. Only
 * retire them after the execution manager has joined its worker. */
static int retire_failed_states(struct ssx3_native_title_entry *t)
{
 int done=0,error=ssx3_native_process_state_retirement_continue(&t->state_retirement,&t->engine,&t->frontend,&done);
 int expected_frame=t->state_retirement.module_frame_host_cancelled&&
  t->state_retirement.module_frame_operation_error==ECANCELED&&atomic_load(&t->host_cancelled)&&
  t->graphics.failed&&t->graphics.first_failure.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED;
 int operation=expected_frame?t->state_retirement.module_other_operation_error:t->state_retirement.operation_error;
 if(operation&&!t->consumed_operation_error)t->consumed_operation_error=operation;
 if(t->state_retirement.cleanup_error&&!t->consumed_cleanup_error)t->consumed_cleanup_error=t->state_retirement.cleanup_error;
 if(!done)return error?error:EBUSY;
 return 0;
}

static int graphics_cleanup_pending(struct ssx3_native_title_entry *t)
{
 return t->producer&&(ssx3_startup_native_graphics_operation_pending(t->producer)>0||
  t->graphics.cleanup_retryable);
}
static int source_cleanup(struct ssx3_native_title_entry *t)
{
 int error=0;struct ssx3_native_game_process_input_result input={0};
 struct ssx3_native_file_result file={0};
 if(atomic_load(&t->source_error)&&t->engine.input&&
    ssx3_native_process_input_execution(t->engine.input)){
  int joined=ssx3_native_game_process_abort_workers(&t->engine,&input);
  int operation=input.worker_retirement.operation_error;
  int expected_cancel=operation==ECANCELED&&
   (atomic_load(&t->host_cancelled)||t->engine.loop.host_cancelled||
    (t->frontend.published_frontend&&t->frontend.published_frontend->worker_host_cancelled));
  if(operation&&!expected_cancel&&!t->consumed_operation_error)t->consumed_operation_error=operation;
  if(input.worker_retirement.cleanup_error&&!t->consumed_cleanup_error)
   t->consumed_cleanup_error=input.worker_retirement.cleanup_error;
  if(!joined)return input.native_error?input.native_error:EBUSY;
 }
 /* The execution worker has joined before this Source-owned first failure
  * is read. A genuine unrelated graphics failure outranks window close. */
 if(atomic_load(&t->host_cancelled)&&t->graphics.failed&&
    t->graphics.first_failure.code!=SSX3_NATIVE_GRAPHICS_HOST_CLOSED&&!t->consumed_cleanup_error)
  t->consumed_cleanup_error=t->graphics.first_failure.native_error?t->graphics.first_failure.native_error:EIO;
 if(atomic_load(&t->source_error)){
  error=ssx3_renderer_process_quiesce_failure(&t->renderer);if(error)return error;
  error=retire_failed_states(t);if(error)return error;
 }
 if(t->outer.attempted&&!t->outer.closed) {
  error=ssx3_native_outer_process_close(&t->outer);
  if(error){
   /* A renderer failure can first become visible during ordinary outer
    * teardown. Move the already failed process onto the fatal join path. */
   if(!atomic_load(&t->source_error)&&t->renderer.renderer&&
      (ssx3_renderer_has_error(&t->renderer.renderer->renderer)||t->graphics.failed)){
    t->engine.native_failure=1;atomic_store(&t->source_error,error);return EAGAIN;
   }
   if(error==EBUSY&&graphics_cleanup_pending(t))return EAGAIN;
   return error;
  }
 }
 if(t->outer.retirement_operation_error&&!t->consumed_operation_error)t->consumed_operation_error=t->outer.retirement_operation_error;
 if(t->outer.retirement_error&&!t->consumed_cleanup_error)
  t->consumed_cleanup_error=t->outer.retirement_error;
 /* An input owner can exist even if engine or outer construction failed
  * before replay publication. Retire its actual partial state and MAIN-side
  * session before asking engine_close to release the actor. */
 if(t->engine.input&&(!t->engine.replay_retired||!t->engine.session_detached)&&
    !ssx3_native_game_process_input_release(&t->engine,&input))
  return input.native_error?input.native_error:
   input.input.native_error?input.input.native_error:
   input.lifecycle.native_error?input.lifecycle.native_error:EIO;
 if(t->engine.retirement_error&&!t->consumed_cleanup_error)t->consumed_cleanup_error=t->engine.retirement_error;
 if(t->engine.input){
  int closed=ssx3_native_game_process_engine_close(&t->engine,&input);
  int operation=input.worker_retirement.operation_error;
  int expected_cancel=operation==ECANCELED&&
   (atomic_load(&t->host_cancelled)||t->engine.loop.host_cancelled||
    (t->frontend.published_frontend&&t->frontend.published_frontend->worker_host_cancelled));
  if(operation&&!expected_cancel&&!t->consumed_operation_error)t->consumed_operation_error=operation;
  if(input.worker_retirement.cleanup_error&&!t->consumed_cleanup_error)t->consumed_cleanup_error=input.worker_retirement.cleanup_error;
  if(t->engine.retirement_error&&!t->consumed_cleanup_error)t->consumed_cleanup_error=t->engine.retirement_error;
  if(!closed){
   if(t->engine.input&&ssx3_native_process_input_execution(t->engine.input))return input.native_error?input.native_error:EBUSY;
   if(t->engine.input&&input.input.native_error)return input.input.native_error;
   if(t->engine.input&&input.lifecycle.native_error)return input.lifecycle.native_error;
   if(t->engine.input&&!input.worker_retirement.completed)return EIO;
   return EAGAIN;
  }
 }
 if(t->startup.constructed){error=ssx3_native_process_startup_close(&t->startup);if(error)return error;}
 if(t->process.bound){error=ssx3_native_game_process_context_release(&t->process);if(error)return error;}
 error=ssx3_process_exit_dispatch(&t->exits);if(error)return error;
 if(t->outer.sound.device.callbacks){error=ssx3_sound_device_dispose(&t->outer.sound.device);if(error)return error;}
 if(t->producer) {
  if(!ssx3_graphics_retry_cleanup(&t->graphics))return graphics_cleanup_pending(t)?EAGAIN:EIO;
  if(t->device_attempted) {
   ssx3_native_graphics_receipt receipt={0};
   ssx3_native_graphics_outcome outcome=ssx3_graphics_join_operation(t->producer,
    ssx3_startup_native_graphics_device_destroy(t->producer,&receipt),&receipt);
   if(outcome.code){
    if(graphics_pending(outcome)&&ssx3_startup_native_graphics_operation_pending(t->producer)>0)return EAGAIN;
    return outcome.native_error?outcome.native_error:EIO;
   }
   t->device_attempted=0;
  }
  ssx3_native_graphics_outcome outcome=ssx3_startup_native_graphics_producer_close(&t->producer);
  if(outcome.code)return outcome.native_error?outcome.native_error:EBUSY;
 }
 if(t->services&&ssx3_native_process_services_files(t->services)&&
    !ssx3_native_process_services_files_close(t->services,&file))return file.native_error?file.native_error:EIO;
 if(t->services){
  int retired=0;
  if(!ssx3_native_process_services_clock_close(t->services,&error,&retired)){
   if(!retired)return error?error:EBUSY;
   if(!t->consumed_cleanup_error)t->consumed_cleanup_error=error?error:EIO;
  }
  /* The stopped callback owner is still live here. A real concurrent
   * callback failure outranks a host-close cancellation. */
  if(atomic_load(&t->host_cancelled)){
   struct ssx3_process_callbacks *callbacks=ssx3_native_process_services_callbacks(t->services);
   int callback_error=callbacks?atomic_load_explicit(&callbacks->error,memory_order_relaxed):0;
   if(callback_error&&!t->consumed_cleanup_error)t->consumed_cleanup_error=callback_error;
  }
 }
 if(t->services&&!ssx3_native_process_services_actor_close(&t->services,&error))return error?error:EBUSY;
 return 0;
}

static int source_close_admission(struct ssx3_native_title_entry *t,int *error,int *cancelled)
{
 if(!atomic_load_explicit(&t->host_close,memory_order_acquire))return 0;
 int e=t->engine.loop.execution?ssx3_native_execution_manager_status(t->engine.loop.execution):0;
 struct ssx3_process_callbacks *callbacks=t->services?ssx3_native_process_services_callbacks(t->services):NULL;
 if(!e&&callbacks)e=atomic_load_explicit(&callbacks->error,memory_order_relaxed);
 if(e)*error=e;else {*error=ECANCELED;*cancelled=1;}
 return 1;
}
static void *source_entry(void *opaque)
{
 struct ssx3_native_title_entry *t=opaque;int error=0,cancelled=0;unsigned running=0;const char *stage="thread initialization";
 struct ssx3_native_game_process_input_result input={0};
 struct ssx3_native_file_result file={0};
 if(!ssx3_native_numeric_thread_init()){error=EIO;goto done;}
 stage="actor creation";
 if(!ssx3_native_process_services_actor_open(&t->services,&error)){if(!error)error=EIO;goto done;}
 stage="clock creation";
 if(!ssx3_native_process_services_clock_open(t->services,&error)){if(!error)error=EIO;goto done;}
 stage="file service creation";
 if(!ssx3_native_process_services_files_open(t->services,t->in.filesystem,&file)){
  error=file.native_error?file.native_error:EIO;goto done;
 }
 stage="engine startup";
 if(!ssx3_native_game_process_engine_start(&t->engine,t->graphics_core,t->services,&input)){
  error=input.native_error?input.native_error:EIO;goto done;
 }
 t->engine.loop.host_close=&t->host_close;
 if(source_close_admission(t,&error,&cancelled))goto done;
 ssx3_native_graphics_outcome graphics=ssx3_startup_native_graphics_producer_open(t->graphics_core,&t->producer);
 if(graphics.code){cancelled=graphics.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED;error=graphics.native_error?graphics.native_error:EIO;goto done;}
 t->graphics.producer=t->producer;t->device_attempted=1;
 ssx3_native_graphics_receipt receipt={0};
 graphics=ssx3_graphics_join_operation(t->producer,
  ssx3_startup_native_graphics_device_create(t->producer,&t->in.initial_display,&receipt),&receipt);
 if(graphics.code||!receipt.complete){cancelled=graphics.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED;error=graphics.native_error?graphics.native_error:EIO;goto done;}
 if(!ssx3_game_score_defaults_decode_executable(&t->score_defaults,t->in.executable,t->in.executable_bytes)){
  error=EINVAL;goto done;
 }
 unsigned char priority_bytes[4];
 if(!load_initial_data(t,0x2e7758u,t->gamma,sizeof t->gamma)||
    !load_initial_data(t,0x307a40u,priority_bytes,sizeof priority_bytes)){error=EINVAL;goto done;}
 uint32_t priority_bits=read_u32(priority_bytes);memcpy(&t->priority,&priority_bits,sizeof t->priority);
 const struct ssx3_host_install *install=ssx3_host_install_current();
 if(install){
  t->preferences.timezone.host_local=1;
  static const int32_t system_language[4]={1,2,4,3};
  t->preferences.preferences.language=system_language[install->language];
  t->preferences.preferences.video_mode=SSX3_SYSTEM_VIDEO_STANDARD;
  t->preferences.preferences.audio_mode=install->mono?SSX3_SYSTEM_AUDIO_MONO:SSX3_SYSTEM_AUDIO_DEFAULT;
 }else error=ssx3_native_system_preferences_decode(&t->preferences,t->in.settings,t->in.settings_bytes,1,NULL,NULL);
 if(error)goto done;
 ssx3_render_world_initialize(&t->world);
 error=seed_game_random(t);if(error)goto done;
 t->world.files=ssx3_native_process_services_files(t->services);
 ssx3_native_process_startup_construct(&t->startup);
 struct ssx3_native_outer_inputs args={
  .process=&t->process,.frontend=&t->frontend,.engine=&t->engine,.startup=&t->startup,
  .renderer=&t->renderer,.preferences=&t->preferences,.files=t->world.files,.priority=&t->priority,
  .configuration=&t->configuration,.services_data=&t->services_data,.score_defaults=&t->score_defaults,
  .save_dir_fd=t->in.save_dir_fd,.save_signature_key=t->in.save_signature_key,
  .save_signature_key_bytes=t->in.save_signature_key_bytes,
  .save_platform_key=t->in.save_platform_key,.save_platform_key_bytes=t->in.save_platform_key_bytes,
  .world=&t->world,.graphics=&t->graphics,.graphics_producer=t->producer,.sound_exit_callbacks=&t->exits,
  .sound_random=&t->world.random,.sound_output=t->in.audio,.executable=t->in.executable,
  .executable_bytes=t->in.executable_bytes,.view_backing=t->view_backing,.view_capacity=12,
  .gamma=t->gamma,.geometry_slots=t->in.geometry_slots,.focus=t->focus,.refresh=t->in.refresh,
  .duration=t->in.duration,.argc=t->in.argc,.argv=t->in.argv
 };
 stage="outer construction";
 if(source_close_admission(t,&error,&cancelled))goto done;
 error=ssx3_native_outer_process_construct(&t->outer,&args);if(error)goto done;
 stage="game loop";
 running=1;
 if(!ssx3_native_game_process_run(&t->engine,t->outer.prestart,&input))
  error=input.native_error?input.native_error:EIO;
done:
 if(error==ECANCELED&&t->engine.loop.host_cancelled)cancelled=1;
 /* Only the typed renderer cancellation and its retained first graphics
  * outcome qualify; no unrelated EIO is converted to a close result. */
 int worker_pending=t->engine.loop.execution&&ssx3_native_execution_manager_pending(t->engine.loop.execution);
 if(!worker_pending&&error==ECANCELED&&t->graphics.failed&&t->graphics.first_failure.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED){
  int worker_error=t->engine.loop.execution?ssx3_native_execution_manager_status(t->engine.loop.execution):0;
  if(worker_error){
   if(worker_error==ECANCELED&&t->frontend.published_frontend&&t->frontend.published_frontend->worker_host_cancelled)cancelled=1;
  }else if(t->renderer.error==ECANCELED||
           (t->startup.native_error==ECANCELED&&t->startup.images.failure.service.code==SSX3_NATIVE_GRAPHICS_HOST_CLOSED)||
           (running&&t->renderer.renderer&&t->renderer.renderer->renderer.native_error==ECANCELED))cancelled=1;
 }
 if(cancelled){
  struct ssx3_process_callbacks *callbacks=t->services?ssx3_native_process_services_callbacks(t->services):NULL;
  int prior=callbacks?atomic_load_explicit(&callbacks->error,memory_order_relaxed):0;
  if(!prior&&t->engine.loop.execution){
   prior=ssx3_native_execution_manager_status(t->engine.loop.execution);
   if(prior==ECANCELED&&t->frontend.published_frontend&&t->frontend.published_frontend->worker_host_cancelled)prior=0;
  }
  if(prior){error=prior;cancelled=0;}
 }
 if(cancelled&&error==ECANCELED)atomic_store(&t->host_cancelled,1);
 if(error&&!cancelled){
  const struct ssx3_native_first_state *state=t->frontend.published_frontend?
   t->frontend.published_frontend:t->frontend.constructing_frontend;
  fprintf(stderr,"native source stopped: stage=%s error=%d outer_complete=%u worker=%u start=%u movie_error=%d renderer_frame=%u startup_complete=%u images=%u image_error=%d mode_prepared=%u\n",
   stage,error,t->outer.complete,state?state->worker_phase:0,state?state->start_phase:0,
   state?state->movie_error:0,t->renderer.renderer?t->renderer.renderer->renderer.frame_number:0,
   t->startup.complete,t->startup.images.published_mask,t->startup.images.failure.service.native_error,
   t->process.game_mode.prepared);
  if(state&&state->movie){
   const struct ssx3_native_movie *m=state->movie;
   fprintf(stderr,"native movie stopped: open=%u phase=%u error=%d path=%s decoder=%d/%d frame=%u stream=%u/%u/%d image=%d audio=%u\n",
    state->movie_open_phase,m->phase,m->failure,state->movie_path?state->movie_path:"(none)",
    m->decoder.fault,m->decoder.codec_error,m->decoder.frame_counter,
    m->video_stream?m->video_stream->failure.status:0,
    m->video_stream?m->video_stream->failure.source.code:0,
    m->video_stream?m->video_stream->native_error:0,m->image.operation_error,m->audio!=NULL);
  }
 }
 atomic_store(&t->source_error,error?error:0);
 atomic_store_explicit(&t->source_cleaning,1,memory_order_release);
 for(;;) {
  int cleanup=source_cleanup(t);atomic_store(&t->cleanup_error,cleanup);
  if(!cleanup)break;
  if(cleanup!=EAGAIN)fprintf(stderr,"native cleanup blocked: error=%d renderer=%u quiesced=%u outer_retirement=%u outer_close=%u sound_retiring=%u frontend=%u\n",
   cleanup,t->renderer.renderer!=NULL,t->renderer.renderer?t->renderer.renderer->fatal_quiesced:0,
   t->outer.renderer_retirement_step,t->outer.close_step,t->outer.sound.retiring,t->frontend.published_frontend!=NULL);
  pthread_mutex_lock(&t->lock);
  while(!t->retry)pthread_cond_wait(&t->changed,&t->lock);
  t->retry=0;pthread_mutex_unlock(&t->lock);
 }
 /* Report a consumed save-operation failure after every real owner has
  * retired; it is not a request to retry already completed cleanup. */
 if(t->consumed_operation_error&&(!atomic_load(&t->source_error)||atomic_load(&t->host_cancelled))){
  atomic_store(&t->source_error,t->consumed_operation_error);atomic_store(&t->host_cancelled,0);}
 if(t->frontend.save_close_error&&(!atomic_load(&t->source_error)||atomic_load(&t->host_cancelled))){
  atomic_store(&t->source_error,t->frontend.save_close_error);atomic_store(&t->host_cancelled,0);
 }
 if(t->consumed_operation_error||t->consumed_cleanup_error)
  fprintf(stderr,"native retirement outcomes: operation_error=%d cleanup_error=%d\n",t->consumed_operation_error,t->consumed_cleanup_error);
 if(t->consumed_cleanup_error){
  fprintf(stderr,"native retirement completed with error=%d\n",t->consumed_cleanup_error);
  if(!atomic_load(&t->source_error)||atomic_load(&t->host_cancelled)){atomic_store(&t->source_error,t->consumed_cleanup_error);atomic_store(&t->host_cancelled,0);}
 }
 atomic_store_explicit(&t->finished,1,memory_order_release);return NULL;
}

int ssx3_native_title_entry_open(struct ssx3_native_title_entry **out,
 const struct ssx3_native_title_inputs *in,int *error)
{
 if(!error)return 0;*error=0;
 if(!out||*out||!in||!in->filesystem||!in->executable||!in->executable_bytes||
    (!ssx3_host_install_current()&&(!in->settings||!in->settings_bytes))||!in->audio||
    !ssx3_host_directory_valid(in->save_dir_fd)||(in->save_signature_key?in->save_signature_key_bytes!=16:in->save_signature_key_bytes!=0)||
    (in->save_platform_key?in->save_platform_key_bytes!=16:in->save_platform_key_bytes!=0)||
    !in->geometry_slots){*error=EINVAL;return 0;}
 if(!ssx3_native_numeric_thread_init()){*error=EIO;return 0;}
 struct ssx3_native_title_entry *t=calloc(1,sizeof *t);if(!t){*error=ENOMEM;return 0;}
 t->in=*in;int e=pthread_mutex_init(&t->lock,NULL);if(e){free(t);*error=e;return 0;}
 t->lock_live=1;
 e=pthread_cond_init(&t->changed,NULL);if(e){pthread_mutex_destroy(&t->lock);free(t);*error=e;return 0;}
 t->condition_live=1;
 atomic_init(&t->finished,0);atomic_init(&t->source_error,0);atomic_init(&t->cleanup_error,0);atomic_init(&t->source_cleaning,0);atomic_init(&t->host_close,0);atomic_init(&t->host_cancelled,0);
 *out=t;
 ssx3_native_graphics_outcome graphics=ssx3_startup_native_graphics_create_runtime(&t->graphics_core,&in->graphics);
 if(graphics.code){t->graphics_error=graphics;*error=graphics.native_error?graphics.native_error:EIO;return 0;}
 t->graphics_ready=1;
 graphics=ssx3_startup_native_graphics_cooperative_close(t->graphics_core);
 if(graphics.code){t->graphics_error=graphics;*error=graphics.native_error?graphics.native_error:EIO;return 0;}
 ssx3_native_graphics_state state={0};
 graphics=ssx3_startup_native_graphics_get_state(t->graphics_core,&state);
 if(graphics.code){t->graphics_error=graphics;*error=graphics.native_error?graphics.native_error:EIO;return 0;}
 struct ssx3_host_video_backend video={.observe=ssx3_startup_native_graphics_video_observe,
  .apply=ssx3_startup_native_graphics_video_apply,.cancel=ssx3_startup_native_graphics_video_cancel_wait,
  .capabilities=ssx3_startup_native_graphics_video_capabilities,.context=t->graphics_core};
 e=ssx3_host_video_settings_create(&t->video_settings,&video);if(e){*error=e;return 0;}
 t->frontend.video_settings=t->video_settings;
 if(in->video_preferences_loaded){
  e=ssx3_host_video_settings_restore(t->video_settings,&in->video_preferences);
  if(!e)e=ssx3_host_video_settings_pump(t->video_settings);
  if(e){*error=e;return 0;}
 }
 SDL_PumpEvents();SDL_Window *window=SDL_GetWindowFromID(state.native.window.frame.window_id);
 if(!window){*error=EIO;return 0;}
 Uint32 flags=SDL_GetWindowFlags(window);
 t->focus=SDL_GetKeyboardFocus()==window&&(flags&SDL_WINDOW_SHOWN)&&!(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED));
 e=pthread_create(&t->source,NULL,source_entry,t);if(e){*error=e;return 0;}
 t->source_started=1;return 1;
}

int ssx3_native_title_entry_work_sequence(struct ssx3_native_title_entry *t,uint64_t *sequence,int *error)
{
 if(!t||!sequence||!error){if(error)*error=EINVAL;return 0;}
 *error=0;ssx3_native_graphics_outcome result=ssx3_startup_native_graphics_work_sequence(t->graphics_core,sequence);
 if(result.code){*error=result.native_error?result.native_error:EIO;return 0;}
 return 1;
}
int ssx3_native_title_entry_idle_wait(struct ssx3_native_title_entry *t,uint64_t sequence,int *error)
{
 if(!t||!error){if(error)*error=EINVAL;return 0;}
 *error=0;ssx3_native_graphics_outcome result=ssx3_startup_native_graphics_idle_wait(t->graphics_core,sequence);
 if(result.code&&result.code!=SSX3_NATIVE_GRAPHICS_TIMEOUT){*error=result.native_error?result.native_error:EIO;return 0;}
 return 1;
}

static void display_failure(struct ssx3_native_title_entry *t,ssx3_native_graphics_outcome failure){
 if(!failure.code||graphics_pending(failure))return;
 if(!t->graphics_error.code)t->graphics_error=failure;
 ssx3_native_graphics_outcome cleanup=ssx3_startup_native_graphics_display_stop(t->graphics_core);
 if(cleanup.code&&!graphics_pending(cleanup)&&!t->graphics_retirement_error.code)t->graphics_retirement_error=cleanup;
}

int ssx3_native_title_entry_pump(struct ssx3_native_title_entry *t,
 struct ssx3_native_title_status *status,int *error)
{
 if(!t||!status||!error){if(error)*error=EINVAL;return 0;}*error=0;
 if(t->video_settings){
  if(atomic_load_explicit(&t->source_cleaning,memory_order_acquire)||atomic_load_explicit(&t->host_close,memory_order_acquire)||t->graphics_error.code){
   int stopped=ssx3_host_video_settings_stop(t->video_settings);if(stopped){*error=stopped;return 0;}
  }
  int video=ssx3_host_video_settings_pump(t->video_settings);if(video){*error=video;return 0;}
 }
 if(atomic_load_explicit(&t->source_cleaning,memory_order_acquire)){
  ssx3_native_graphics_outcome q=ssx3_startup_native_graphics_display_stop(t->graphics_core);
  if(q.code&&!graphics_pending(q)&&!t->graphics_retirement_error.code)t->graphics_retirement_error=q;
 }else if(!t->graphics_error.code&&!atomic_load_explicit(&t->host_close,memory_order_acquire)){
  unsigned owned=0;ssx3_native_graphics_outcome q=ssx3_startup_native_graphics_display_command_owned(t->graphics_core,&owned);
  if(!q.code&&owned)q=ssx3_startup_native_graphics_display_pump(t->graphics_core);
  display_failure(t,q);
 }else{
  ssx3_native_graphics_outcome q=ssx3_startup_native_graphics_display_stop(t->graphics_core);
  if(q.code&&!graphics_pending(q)&&!t->graphics_retirement_error.code)t->graphics_retirement_error=q;
 }
 ssx3_native_graphics_progress progress={0};
 ssx3_native_graphics_outcome result=ssx3_startup_native_graphics_pump(t->graphics_core,&progress);
 if(result.code&&!graphics_pending(result)&&!t->graphics_error.code)t->graphics_error=result;
 if(progress.native.close_observed)atomic_store_explicit(&t->host_close,1,memory_order_release);
 /* A failed window pump need not return a progress receipt. Recover only the
  * actual retained ticket from the core; never infer a present completion. */
 ssx3_native_graphics_state state={0};
 if(t->graphics_error.code){
  result=ssx3_startup_native_graphics_get_state(t->graphics_core,&state);
  if(!result.code&&state.present_pending){progress.present_ready=1;progress.present_ticket=state.present_ticket;}
  else if(result.code&&!graphics_pending(result)&&!t->graphics_retirement_error.code)
   t->graphics_retirement_error=result;
 }
 if(progress.present_ready){
  if(!t->graphics_error.code){
   result=atomic_load_explicit(&t->host_close,memory_order_acquire)?
    ssx3_startup_native_graphics_cancel_present_on_close(t->graphics_core,&progress.present_ticket):
    ssx3_startup_native_graphics_present_completed_readback(t->graphics_core,&progress.present_ticket);
   if(result.code&&!graphics_pending(result))t->graphics_error=result;
  }
  if(t->graphics_error.code){
   result=ssx3_startup_native_graphics_abort_readback(t->graphics_core,&progress.present_ticket);
   /* A nonterminal already-presented frame cannot be discarded. Complete
    * its real pending acknowledgement rather than claiming abandonment. */
   if(graphics_pending(result)){
    ssx3_native_graphics_outcome q=ssx3_startup_native_graphics_get_state(t->graphics_core,&state);
    if(!q.code&&state.present_pending&&state.native.window.frame.pending_ack){
     q=ssx3_startup_native_graphics_present_completed_readback(t->graphics_core,&progress.present_ticket);
     if(q.code&&!graphics_pending(q)&&!t->graphics_retirement_error.code)t->graphics_retirement_error=q;
    }else if(q.code&&!graphics_pending(q)&&!t->graphics_retirement_error.code)t->graphics_retirement_error=q;
   }else if(result.code&&!graphics_pending(result)&&!t->graphics_retirement_error.code){
    t->graphics_retirement_error=result;
   }
  }
 }
 if(atomic_load_explicit(&t->source_cleaning,memory_order_acquire)){
  result=ssx3_startup_native_graphics_display_stop(t->graphics_core);
  if(result.code&&!graphics_pending(result)&&!t->graphics_retirement_error.code)t->graphics_retirement_error=result;
 }else if(!t->graphics_error.code&&!atomic_load_explicit(&t->host_close,memory_order_acquire)&&!atomic_load_explicit(&t->finished,memory_order_acquire)){
  result=ssx3_startup_native_graphics_display_pump(t->graphics_core);
  display_failure(t,result);
 }
 *status=(struct ssx3_native_title_status){atomic_load_explicit(&t->finished,memory_order_acquire),
  atomic_load(&t->source_error),atomic_load(&t->cleanup_error),t->graphics_error,t->graphics_retirement_error,atomic_load(&t->host_cancelled)};
 return 1;
}

int ssx3_native_title_entry_retry_cleanup(struct ssx3_native_title_entry *t,int *error)
{
 if(!t||!error){if(error)*error=EINVAL;return 0;}*error=0;
 if(!atomic_load(&t->cleanup_error)||atomic_load(&t->finished)){*error=EBUSY;return 0;}
 int e=pthread_mutex_lock(&t->lock);if(e){*error=e;return 0;}
 t->retry=1;e=pthread_cond_signal(&t->changed);int unlock=pthread_mutex_unlock(&t->lock);
 if(e||unlock){*error=e?e:unlock;return 0;}return 1;
}

int ssx3_native_title_entry_close(struct ssx3_native_title_entry **slot,int *error)
{
 if(!slot||!*slot||!error){if(error)*error=EINVAL;return 0;}*error=0;
 struct ssx3_native_title_entry *t=*slot;
 if(t->source_started&&!atomic_load_explicit(&t->finished,memory_order_acquire)){*error=EBUSY;return 0;}
 if(t->source_started&&!t->thread_joined){int e=pthread_join(t->source,NULL);if(e){*error=e;return 0;}t->thread_joined=1;}
 if(t->video_settings){
  int video=ssx3_host_video_settings_stop(t->video_settings);if(!video)video=ssx3_host_video_settings_pump(t->video_settings);
  if(!video)video=ssx3_host_video_settings_destroy(&t->video_settings);
  if(video){*error=video;return 0;}t->frontend.video_settings=NULL;
 }
 if(t->graphics_core){
  if(t->graphics_ready&&!t->graphics_stopped){ssx3_native_graphics_outcome o=ssx3_startup_native_graphics_stop(t->graphics_core,SSX3_GRAPHICS_STOP_DRAIN);
   if(o.code){*error=o.native_error?o.native_error:EBUSY;return 0;}t->graphics_stopped=1;}
  ssx3_native_graphics_outcome o=ssx3_startup_native_graphics_destroy(&t->graphics_core);
  if(o.code){*error=o.native_error?o.native_error:EBUSY;return 0;}
 }
 int e=0;if(t->condition_live){e=pthread_cond_destroy(&t->changed);if(e){*error=e;return 0;}t->condition_live=0;}
 if(t->lock_live){e=pthread_mutex_destroy(&t->lock);if(e){*error=e;return 0;}t->lock_live=0;}
 free(t);*slot=NULL;return 1;
}
