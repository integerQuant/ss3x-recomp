#include "services/game/game_start_services.h"
#include "audio/process/sound_cancel_outcome.h"
#include "audio/process/sound_process.h"
#include "audio/world/triggers.h"
#include "services/game/game_configuration.h"
#include "services/process/game_process_input.h"
#include "services/process/game_process_context.h"
#include "services/process/process_startup.h"
#include "input/process_input.h"
#include "services/process/execution_manager.h"
#include "services/startup/startup_archives.h"
#include "scripts/runtime/script_archive_slots.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_embedded.h"
#include "player/animation/assets.h"
#include "player/animation/runtime.h"
#include "scripts/sound/script_sound_resources.h"
#include "services/process/process_ui.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "rendering/frames/source.h"
#include "rendering/display/settings.h"
#include "rendering/scene/camera.h"
#include <errno.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_native_game_start_services {
 struct ssx3_native_game_process_input *input;
 struct ssx3_native_first_state_process *frontend;
 struct ssx3_native_file_channel *files;
 const int *priority;
 struct ssx3_animation_runtime *animation;
 struct ssx3_native_sound_start_bindings sound;
 struct ssx3_game_services_owner *game_services;
 struct ssx3_native_startup_archives archives;
 struct ssx3_native_script_runtime script;
 struct ssx3_native_script_archive_slots script_archives;
 struct ssx3_native_script_embedded embedded;
 struct ssx3_animation_assets animations;
 struct ssx3_script_sound_resources sounds;
 struct ssx3_native_game_process_input_result input_result;
 int32_t source_key;
 unsigned started,script_open_attempted,module_borrowers;
 unsigned retiring,script_retired,data_retired,audio_archives_retired,script_process_published;
 int script_close_error,script_operation_error;
 atomic_uint script_constructed,factory_published;
};
static int file_error(const struct ssx3_native_file_result *result)
{
 if(result->native_error)return result->native_error;
 return result->status==SSX3_NATIVE_FILE_NOT_FOUND?ENOENT:EIO;
}
struct viewport_settings_call {struct ssx3_renderer *renderer;struct ssx3_game_services_owner *services;int native_error;};
struct locale_settings_call {struct ssx3_game_services_owner *services;uint8_t language;int native_error;};
static int32_t signed_byte(uint32_t value)
{value&=255u;return value<128u?(int32_t)value:(int32_t)value-256;}
static void set_viewport_settings(void *context)
{
 struct viewport_settings_call *call=context;
 struct ssx3_game_configuration *configuration=NULL;
 if(!ssx3_game_services_configuration(call->services,&configuration,&call->native_error)){
  if(!call->native_error)call->native_error=EIO;return;
 }
 uint32_t selection=(configuration->current.flags>>20)&3u;
 ssx3_renderer_set_viewport_limit_mode(call->renderer,(int32_t)(selection==3?0:selection));
 uint32_t values=configuration->current.values;
 ssx3_native_renderer_set_viewport_offset(call->renderer->owner,signed_byte(values>>16),signed_byte(values>>8));
}
static void read_locale_settings(void *context)
{
 struct locale_settings_call *call=context;struct ssx3_game_configuration *configuration=NULL;
 if(!ssx3_game_services_configuration(call->services,&configuration,&call->native_error)){
  if(!call->native_error)call->native_error=EIO;return;
 }
 call->language=(uint8_t)((configuration->current.flags>>22)&7u);
}
static int animation_result(struct ssx3_animation_runtime *animation,enum ssx3_animation_runtime_result result,int *error)
{
 if(result==SSX3_ANIMATION_RUNTIME_OK)return 1;
 if(result==SSX3_ANIMATION_RUNTIME_NATIVE&&animation->native_error)*error=animation->native_error;
 else if(result==SSX3_ANIMATION_RUNTIME_NOMEM)*error=ENOMEM;
 else if(result==SSX3_ANIMATION_RUNTIME_BUSY)*error=EBUSY;
 else if(result==SSX3_ANIMATION_RUNTIME_INVALID)*error=EINVAL;
 else *error=EIO;
 return 0;
}
/* E1F10: renderer mode is applied before the live offset word is reloaded. */
int ssx3_native_process_renderer_settings(struct ssx3_native_first_state_process *p,int *error)
{
 if(!p||!error||!p->renderer||!p->services){if(error)*error=EINVAL;return 0;}*error=0;
 struct viewport_settings_call call={p->renderer,p->services,0};
 int called=ssx3_renderer_source_call(call.renderer,set_viewport_settings,&call,error);
 if(call.native_error){*error=call.native_error;return 0;}return called;
}
/* E1E70 allocates/prepares its real locale owner before reloading the live
 * language. Native failures retain the actual file/locale owner for cleanup. */
int ssx3_native_process_locale_settings(struct ssx3_native_first_state_process *p,int *error)
{
 if(!p||!error||!p->renderer||!p->services){if(error)*error=EINVAL;return 0;}*error=0;
 if(!ssx3_native_process_locale_prepare(p,error))return 0;
 struct locale_settings_call locale={.services=p->services};
 int read=ssx3_renderer_source_call(p->renderer,read_locale_settings,&locale,error);
 if(locale.native_error){*error=locale.native_error;return 0;}if(!read)return 0;
 return ssx3_native_process_locale_start(p,locale.language,error);
}
int ssx3_native_game_start_services_create(struct ssx3_native_game_start_services **out,
 struct ssx3_native_game_process_input *input,struct ssx3_native_first_state_process *frontend,struct ssx3_native_file_channel *files,const int *priority,
 struct ssx3_animation_runtime *animation,const struct ssx3_native_sound_start_bindings *sound,struct ssx3_game_services_owner *game_services,int *error)
{
 if(!out||*out||!input||!input->input||!frontend||!files||!priority||!animation||!sound||!sound->process||!sound->world_audio||!game_services||!error)return 0;*error=0;
 if(frontend->files!=files||frontend->file_priority!=priority||!frontend->renderer||
    (frontend->actions&&frontend->actions!=&input->actions)){*error=EINVAL;return 0;}
 struct ssx3_native_game_start_services *owner=calloc(1,sizeof *owner);if(!owner){*error=ENOMEM;return 0;}
 atomic_init(&owner->script_constructed,0);
 atomic_init(&owner->factory_published,0);
 owner->input=input;owner->frontend=frontend;owner->files=files;owner->priority=priority;owner->animation=animation;owner->sound=*sound;owner->game_services=game_services;*out=owner;return 1;
}
int ssx3_native_game_start_services_open_world_audio(struct ssx3_native_game_start_services *owner,int *error)
{
 if(!owner||!error||!owner->sound.world_audio||!owner->sound.process||!owner->files||!owner->priority)return 0;
 *error=ssx3_world_audio_triggers_open(owner->sound.world_audio,owner->files,owner->priority);
 if(!*error)*error=ssx3_world_audio_bind_sound(owner->sound.world_audio,owner->sound.process);
 return !*error;
}
struct sound_start_call {struct ssx3_native_game_start_services *owner;int error;};
static void sound_start_on_source(void *opaque)
{
 struct sound_start_call *call=opaque;struct ssx3_native_game_start_services *owner=call->owner;
 if(owner->frontend->audio&&(!owner->sound.process->published||
    owner->frontend->audio!=&owner->sound.process->published->game_audio)){call->error=EBUSY;return;}
 struct ssx3_game_configuration *configuration=NULL;
 if(!ssx3_game_services_configuration(owner->game_services,&configuration,&call->error)){
  if(!call->error)call->error=EIO;return;
 }
 uint32_t choice=(configuration->current.flags>>12)&3u;
 int32_t mode=choice==1?2:choice==2?0:1;
 call->error=ssx3_native_sound_process_construct(owner->sound.process,owner->input->loop.callbacks,
  owner->sound.exit_callbacks,owner->files,owner->game_services,owner->sound.random,owner->priority,owner->sound.output,mode);
 /* Construction can publish the completed context before its final clock
  * registration reports an error. Preserve that actual committed borrow. */
 if(owner->sound.process->published)
  owner->frontend->audio=&owner->sound.process->published->game_audio;
}
enum sound_setting {SOUND_MUSIC,SOUND_EFFECTS,SOUND_SPEECH,SOUND_SECONDARY,SOUND_EXTRA};
struct sound_settings_call {struct ssx3_native_game_start_services *owner;enum sound_setting setting;int error;};
static void sound_settings_on_source(void *opaque)
{
 struct sound_settings_call *call=opaque;struct ssx3_native_game_start_services *owner=call->owner;
 struct ssx3_game_configuration *configuration=NULL;
 if(!ssx3_game_services_configuration(owner->game_services,&configuration,&call->error)){
  if(!call->error)call->error=EIO;return;
 }
 /* Each source operation reloads the actual current flags and FD390 owner.
  * Earlier native effects remain committed on a later operation's failure. */
 uint32_t flags=configuration->current.flags;
 if(owner->sound.process->retiring||(owner->sound.process->published&&owner->sound.process->published->source_stopped)){call->error=EBUSY;return;}
 struct ssx3_native_sound_context *sound=owner->sound.process->published;
 if(!sound){call->error=EFAULT;return;}
 switch(call->setting){
 case SOUND_MUSIC:call->error=ssx3_sound_settings_option_a(&sound->settings,(int32_t)(flags&15u));break;
 case SOUND_EFFECTS:call->error=ssx3_sound_settings_option_b(&sound->settings,(int32_t)((flags>>8)&15u));break;
 case SOUND_SPEECH:call->error=ssx3_sound_settings_option_c(&sound->settings,(int32_t)((flags>>4)&15u));break;
 case SOUND_SECONDARY:call->error=ssx3_sound_settings_secondary(&sound->settings,(uint8_t)((flags>>17)&1u));break;
 case SOUND_EXTRA:call->error=ssx3_sound_settings_extra(&sound->settings,(uint8_t)((flags>>16)&1u));break;
 }
}
static int open_script(struct ssx3_native_game_start_services *owner,int *error)
{
 if(!owner||!error)return 0;*error=0;
 if(owner->retiring){*error=EBUSY;return 0;}
 if(owner->script_open_attempted){*error=EALREADY;return 0;}owner->script_open_attempted=1;
 /* E2170 mounts the optional audio archives, then the actual script and
  * character archives before constructing F87E0. */
 if(!ssx3_native_startup_archives_open(&owner->archives,owner->files)){
  *error=owner->archives.native_error?owner->archives.native_error:file_error(&owner->archives.failure);return 0;
 }
 ssx3_native_script_runtime_construct(&owner->script);
 if(!ssx3_native_script_archive_slots_open(&owner->script_archives,owner->files,error))return 0;
 owner->script.archives=&owner->script_archives;
 ssx3_native_script_embedded_construct(&owner->embedded);
 owner->script.observers.embedded=&owner->embedded;
 for(unsigned i=0;i<2;i++)owner->embedded.composite[i].runtime=&owner->script;
 if(!ssx3_animation_assets_open(&owner->animations,NULL,240,10)){*error=ENOMEM;return 0;}
 /* F8879 calls F6AC0(allocator0,count10,first16). Effects0..15 include
  * music's loop slot12 and are not Script archive allocation slots. */
 if(!ssx3_script_sound_resources_open(&owner->sounds,owner->sound.process,16,10,error))return 0;
 owner->source_key=10;
 *error=ssx3_script_course_bind(&owner->script,&owner->animations,&owner->sounds,&owner->source_key);
 if(*error)return 0;
 /* E22A7 publishes the constructed owner before F75A0's real file waits. */
 if(!owner->frontend->process_context){*error=ENODATA;return 0;}
 *error=ssx3_native_game_process_script_publish(owner->frontend->process_context,&owner->script);
 if(*error)return 0;owner->script_process_published=1;
 atomic_store_explicit(&owner->script_constructed,1,memory_order_release);
 /* F75A0 reads both indexes before creating the 0x4000 task arena. */
 if(!ssx3_native_script_runtime_open(&owner->script,owner->files,owner->priority,error))return 0;
 return 1;
}
int ssx3_native_game_start_services_open_script(struct ssx3_native_game_start_services *owner,int *error)
{
 if(!owner||!error)return 0;*error=0;
 if(!ssx3_process_callbacks_is_actor(owner->input->loop.callbacks)){*error=EPERM;return 0;}
 struct ssx3_native_execution_manager *m=ssx3_native_process_input_execution(owner->input->input);
 if(owner->started||(m&&ssx3_native_execution_manager_pending(m))){*error=EBUSY;return 0;}
 return open_script(owner,error);
}
int ssx3_native_game_start_services_load(struct ssx3_native_game_start_services *owner,struct ssx3_native_execution_task *task,int *error)
{
 if(!owner||!task||!error)return 0;*error=0;
 if(owner->retiring){*error=EBUSY;return 0;}
 if(!ssx3_native_execution_manager_is_running_task(ssx3_native_process_input_execution(owner->input->input),task)){*error=EPERM;return 0;}
 if(owner->started){*error=EALREADY;return 0;}owner->started=1;
 if(!open_script(owner,error))return 0;
 if(!ssx3_native_game_process_controls_open(owner->input,task,owner->priority,&owner->input_result)){
  *error=owner->input_result.native_error?owner->input_result.native_error:file_error(&owner->input_result.action_file);return 0;
 }
 owner->frontend->actions=&owner->input->actions;
 if(!ssx3_native_process_fonts_start(owner->frontend,error))return 0;
 if(!ssx3_game_services_ensure(owner->game_services,error)){
  if(!*error)*error=EIO;return 0;
 }
 atomic_store_explicit(&owner->factory_published,1,memory_order_release);
 if(!ssx3_native_process_renderer_settings(owner->frontend,error))return 0;
 if(!ssx3_native_process_locale_settings(owner->frontend,error))return 0;
 if(!animation_result(owner->animation,ssx3_animation_runtime_open_selection(owner->animation),error))return 0;
 if(!animation_result(owner->animation,ssx3_animation_runtime_open_mapping(owner->animation),error))return 0;
 if(!animation_result(owner->animation,ssx3_animation_runtime_open_registry(owner->animation),error))return 0;
 if(!ssx3_animation_assets_bind_registry(&owner->animations,owner->animation->registry,error))return 0;
 /* E243A..E2447 reads the actual process configuration and performs the
  * lazy sound construction. The native audio device owns the Source actor,
  * so transfer this real operation to it while the loading task waits. */
 struct sound_start_call sound={.owner=owner};
 int sound_called=ssx3_renderer_source_call(owner->frontend->renderer,sound_start_on_source,&sound,error);
 if(sound.error){*error=sound.error;return 0;}if(!sound_called)return 0;
 /* E244C..E24FF performs five distinct calls, with live settings reloaded
  * between them. Never collapse them into a stale configuration snapshot. */
 for(unsigned i=0;i<5;i++){
  struct sound_settings_call setting={owner,(enum sound_setting)i,0};
  int called=ssx3_renderer_source_call(owner->frontend->renderer,sound_settings_on_source,&setting,error);
  if(setting.error){*error=setting.error;return 0;}if(!called)return 0;
 }
 /* E2504 owns a separate real singleton, after all five sound settings.
  * Its failed construction retains the actual partial file/record owners. */
 if(!ssx3_native_game_start_services_open_world_audio(owner,error))return 0;
 /* E2509 compares only the first byte against the original empty string.
  * NULL is the native representation of that empty process argument. */
 struct ssx3_native_game_process_context *process=owner->frontend->process_context;
 if(!process||process->frontend!=owner->frontend||!process->startup||!process->startup->complete){*error=EINVAL;return 0;}
 const char *track=process->startup->arguments.track;
 if(track&&track[0]&&!ssx3_game_services_override_track(owner->game_services,track,error))return 0;
 return 1;
}
struct ssx3_native_script_runtime *ssx3_native_game_start_script(struct ssx3_native_game_start_services *owner)
{return owner&&atomic_load_explicit(&owner->script_constructed,memory_order_acquire)?&owner->script:NULL;}
struct ssx3_native_script_archive_slots *ssx3_native_game_start_script_archives(struct ssx3_native_game_start_services *owner)
{return owner&&atomic_load_explicit(&owner->script_constructed,memory_order_acquire)?&owner->script_archives:NULL;}
struct ssx3_animation_assets *ssx3_native_game_start_animations(struct ssx3_native_game_start_services *owner)
{return owner&&atomic_load_explicit(&owner->script_constructed,memory_order_acquire)?&owner->animations:NULL;}
struct ssx3_script_sound_resources *ssx3_native_game_start_sounds(struct ssx3_native_game_start_services *owner)
{return owner&&atomic_load_explicit(&owner->script_constructed,memory_order_acquire)?&owner->sounds:NULL;}
int32_t *ssx3_native_game_start_source_key(struct ssx3_native_game_start_services *owner)
{return owner&&atomic_load_explicit(&owner->script_constructed,memory_order_acquire)?&owner->source_key:NULL;}
struct ssx3_game_services_owner *ssx3_native_game_start_factory(struct ssx3_native_game_start_services *owner)
{return owner&&atomic_load_explicit(&owner->factory_published,memory_order_acquire)?owner->game_services:NULL;}
const struct ssx3_native_game_process_input_result *ssx3_native_game_start_input_result(const struct ssx3_native_game_start_services *owner)
{return owner?&owner->input_result:NULL;}
int ssx3_native_game_start_module_acquire(struct ssx3_native_game_start_services *owner,
 struct ssx3_native_sound_process **process,struct ssx3_native_sound_context **sound)
{
 if(!owner||!process||!sound)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(owner->input->loop.callbacks))return EPERM;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
 if(!p||p->frontend!=owner->frontend||p->engine!=owner->input||
    p->script_runtime!=&owner->script||!owner->sound.process||
    owner->sound.process->callbacks!=p->callbacks)return EINVAL;
 if(owner->retiring||owner->script_retired||owner->module_borrowers)return EBUSY;
 if(owner->frontend->animation!=owner->animation||!owner->animation||!owner->animation->registry||
    owner->animations.registry!=owner->animation->registry)return ENODATA;
 if(!ssx3_native_game_start_script(owner)||!owner->game_services||
    owner->frontend->services!=owner->game_services||!owner->sound.process||
    !owner->sound.process->published)return ENODATA;
 if(owner->sound.process->closing||owner->sound.process->retiring||
    owner->sound.process->published->source_stopped||owner->sound.process->module_borrowers)return EBUSY;
 owner->sound.process->module_borrowers=1;owner->module_borrowers=1;*process=owner->sound.process;*sound=owner->sound.process->published;return 0;
}
int ssx3_native_game_start_module_release(struct ssx3_native_game_start_services *owner)
{
 if(!owner||!ssx3_process_callbacks_is_actor(owner->input->loop.callbacks))return EINVAL;
 if(!owner->module_borrowers||!owner->sound.process||!owner->sound.process->module_borrowers)return EINVAL;
 owner->sound.process->module_borrowers=0;owner->module_borrowers=0;return 0;
}
static int shutdown_actor(struct ssx3_native_game_start_services *owner,int *error)
{
 if(!owner||!error)return 0;*error=0;
 if(!ssx3_process_callbacks_is_actor(owner->input->loop.callbacks)){*error=EPERM;return 0;}
 if(owner->module_borrowers){*error=EBUSY;return 0;}
 struct ssx3_native_execution_manager *manager=ssx3_native_process_input_execution(owner->input->input);
 if(manager&&ssx3_native_execution_manager_pending(manager)){*error=EBUSY;return 0;}
 return 1;
}
static int close_script_services(struct ssx3_native_game_start_services *owner,int *error)
{
 if(!shutdown_actor(owner,error))return 0;
 if(owner->script_retired)return 1;
 if(owner->script_archives.retire_error&&!owner->script_close_error)owner->script_close_error=owner->script_archives.retire_error;
 if(owner->script.phase_borrowers){*error=EBUSY;return 0;}
 if(!owner->input->replay_retired||!owner->input->session_detached||owner->frontend->fonts){*error=EBUSY;return 0;}
 /* Archive readers and real game state users must already have retired. */
 if(owner->script_archives.records.used){*error=EBUSY;return 0;}
 for(unsigned i=0;i<10;i++){
  const struct ssx3_native_script_archive_slot *s=&owner->script_archives.slots[i];
  if(s->operation||s->archive||s->publication||s->unindexed||s->borrowed_backing){*error=EBUSY;return 0;}
 }
 /* No new worker or public borrower may enter a partially destroyed owner.
  * Storage remains owned here across genuine native cleanup errors. */
 owner->retiring=1;
 atomic_store_explicit(&owner->script_constructed,0,memory_order_release);
 if(owner->script_process_published){
  *error=ssx3_native_game_process_script_begin_retire(owner->frontend->process_context,&owner->script);
  if(*error)return 0;
 }
 if(owner->script.observers.embedded==&owner->embedded)
  for(unsigned i=0;i<2;i++)if(owner->embedded.composite[i].transition||owner->embedded.composite[i].channel_targets[0]||owner->embedded.composite[i].channel_targets[1]){*error=EBUSY;return 0;}
 if(owner->script.channel){struct ssx3_sound_cancel_outcome child={0};*error=ssx3_native_script_runtime_close_continue(&owner->script,&child);
  if(child.operation_error&&!owner->script_operation_error)owner->script_operation_error=child.operation_error;
  if(child.cleanup_error&&!owner->script_close_error)owner->script_close_error=child.cleanup_error;if(!child.completed)return 0;}
 if(owner->script.observers.embedded==&owner->embedded){struct ssx3_sound_cancel_outcome child={0};*error=ssx3_native_script_embedded_remove_continue(&owner->embedded,&owner->script,&child);
  if(child.operation_error&&!owner->script_operation_error)owner->script_operation_error=child.operation_error;
  if(child.cleanup_error&&!owner->script_close_error)owner->script_close_error=child.cleanup_error;if(!child.completed)return 0;}
 if(owner->sounds.sound){int done=0,e=ssx3_script_sound_resources_close_continue(&owner->sounds,&done);
  if(owner->sounds.close_error&&!owner->script_close_error)owner->script_close_error=owner->sounds.close_error;
  if(!done){*error=e?e:EBUSY;return 0;}if(e&&!owner->script_close_error)owner->script_close_error=e;
 }
 if(owner->animations.registry||owner->animations.entries){
  struct ssx3_animation_asset_shutdown shutdown;
  if(!ssx3_animation_assets_close(&owner->animations,&shutdown)){
   *error=shutdown.native_error?shutdown.native_error:EIO;return 0;
  }
 }
 /* F8950 retires the embedded modules after F7680 has stopped the runtime.
  * The type-6 module has a concrete native removal; other modules are not
  * admitted until their real destructor and active handlers are converted. */
 for(size_t i=0;i<20;i++)if(owner->script.observers.modules[i]){
  if(owner->script.observers.modules[i]!=&owner->embedded.six.module){*error=ENOTSUP;return 0;}
  struct ssx3_sound_cancel_outcome child={0};*error=ssx3_native_script_observer_module_remove_continue(&owner->script.observers,i,&child);
  if(child.operation_error&&!owner->script_operation_error)owner->script_operation_error=child.operation_error;
  if(child.cleanup_error&&!owner->script_close_error)owner->script_close_error=child.cleanup_error;if(!child.completed)return 0;
 }
 if(owner->script_archives.channel){int closed=ssx3_native_script_archive_slots_close(&owner->script_archives,error);
  if(owner->script_archives.retire_error&&!owner->script_close_error)owner->script_close_error=owner->script_archives.retire_error;
  if(!closed)return 0;}owner->script.archives=NULL;
 if(owner->script_process_published){
  *error=ssx3_native_game_process_script_unpublish(owner->frontend->process_context,&owner->script);
  if(*error)return 0;owner->script_process_published=0;
 }
 owner->script_retired=1;*error=owner->script_close_error;return !*error;
}
int ssx3_native_game_start_services_close_script_continue(struct ssx3_native_game_start_services *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);if(!owner)return EINVAL;int e=0;(void)close_script_services(owner,&e);
 out->operation_error=owner->script_operation_error;out->cleanup_error=owner->script_close_error;out->completed=owner->script_retired!=0;
 if(out->completed)return out->cleanup_error;return e?e:EBUSY;
}
int ssx3_native_game_start_services_close_script(struct ssx3_native_game_start_services *owner,int *error)
{return close_script_services(owner,error);}
int ssx3_native_game_start_services_close_data(struct ssx3_native_game_start_services *owner,int *error)
{
 if(!shutdown_actor(owner,error))return 0;
 if(owner->data_retired)return 1;
 if(!owner->script_retired||owner->frontend->renderer_owner||owner->frontend->renderer){*error=EBUSY;return 0;}
 if(owner->archives.channel&&!ssx3_native_startup_archives_close_data(&owner->archives)){
  *error=owner->archives.native_error?owner->archives.native_error:file_error(&owner->archives.failure);return 0;
 }
 owner->data_retired=1;return 1;
}
int ssx3_native_game_start_services_close_audio_archives(struct ssx3_native_game_start_services *owner,int *error)
{
 if(!shutdown_actor(owner,error))return 0;
 if(owner->audio_archives_retired)return 1;
 const struct ssx3_sound_device *device=&owner->sound.process->device;
 if(!owner->data_retired||owner->sound.process->published||owner->sound.process->constructing||
    owner->sound.world_audio->published||owner->sound.world_audio->constructing||
    owner->sound.process->script_operations||device->initialized||device->thread||device->output||
    device->engine||device->effect_graph.graph||device->buffers||device->stream_registry||device->banks.actor){*error=EBUSY;return 0;}
 if(owner->archives.channel&&!ssx3_native_startup_archives_close_audio(&owner->archives)){
  *error=owner->archives.native_error?owner->archives.native_error:file_error(&owner->archives.failure);return 0;
 }
 owner->audio_archives_retired=1;return 1;
}
int ssx3_native_game_start_services_retirement_error(const struct ssx3_native_game_start_services *owner)
{return owner?owner->script_close_error?owner->script_close_error:owner->archives.close_error:0;}
int ssx3_native_game_start_services_close(struct ssx3_native_game_start_services **slot,int *error)
{
 if(!slot||!*slot||!error)return 0;
 struct ssx3_native_game_start_services *owner=*slot;
 if(!shutdown_actor(owner,error))return 0;
 if(!owner->script_retired||!owner->data_retired||!owner->audio_archives_retired){*error=EBUSY;return 0;}
 free(owner);*slot=NULL;return 1;
}
