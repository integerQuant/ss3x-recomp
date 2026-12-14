#include "frontend/loading/game.h"
#include "frontend/loading/ui.h"
#include "frontend/loading/game_context.h"
#include "frontend/loading/context.h"
#include "frontend/loading/images.h"
#include "rendering/frames/source.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services_data.h"
#include "services/modes/game_mode.h"
#include <stdio.h>
#include "frontend/loading/sound.h"
#include "gameplay/session/production_game_module.h"
#include "services/startup/startup_states.h"
#include "services/process/process_startup.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "services/game/game_action_owner.h"
#include "services/modes/game_state_fade.h"
#include "services/modes/game_state_fade_draw.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/update.h"
#include "frontend/ui/render.h"
#include "rendering/renderer/owner.h"
#include "rendering/startup/process.h"
#include "rendering/frames/drain.h"
#include "services/process/process_callbacks.h"
#include "rendering/frames/frame.h"
#include "rendering/textures/texture_table.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
struct game_loading {
 struct ssx3_native_game_state base;
 struct ssx3_native_startup_state_context context;
 struct ssx3_native_loading_ui ui;
 struct ssx3_native_loading_sound sound;
 struct ssx3_native_loading_images images;
 char picture_path[2][64];
 struct ssx3_native_game_state_fade fade;
 struct ssx3_native_ui_input input;
 struct ssx3_ui_context *child;
 struct ssx3_character_process *characters;struct ssx3_game_services_data *data;
 unsigned start_phase,stop_phase;
 unsigned child_registered,marks_owned,start_attempted,draw_attempted,loading_branch;
 int start_error,stop_error;
};
static struct game_loading *loading(struct ssx3_native_game_state *b)
{return (void *)((char *)b-offsetof(struct game_loading,base));}
static struct ssx3_native_game_state_result admit(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result r={0};
 if(!base||!ssx3_native_actor_is_current(base->source_actor))r.native_error=EPERM;return r;
}
static void select_loading_branch(void *argument)
{
 struct game_loading *s=argument;struct ssx3_native_first_state_process *p=s->context.frontend;
 struct ssx3_game_mode_process *mode=&p->process_context->game_mode;
 if(mode->replay_active){s->start_error=ENOTSUP;return;}
 if(p->special_frontend){s->loading_branch=2;return;}
 if(mode->selection.session==0){if(mode->selection.category<0||mode->selection.category>6){s->start_error=ENOTSUP;return;}
  s->loading_branch=mode->selection.category>=5?2:1;return;}
 if(mode->selection.session!=1&&mode->selection.session!=2){s->start_error=ENOTSUP;return;}
 s->start_error=ssx3_game_services_player_state_borrow(p->services,&s->characters,&s->data);
}
static void clear_special_frontend(void *argument)
{
 struct game_loading *s=argument;s->context.frontend->special_frontend=0;
}
/* D8210 resolves 4FD40 from the live kind0 Source owner after mounting. */
static void select_course_picture(void *argument)
{
 struct game_loading *s=argument;struct ssx3_game_mode_selection *selection=&s->context.frontend->process_context->game_mode.selection;
 static const char *const names[]={"ARA1","BRA2","CRA3","DRA4","ERA5","ASS1","DSS2","ESS3","ABA1","CBA2","EBA3","BHP1","CHP2","EHP3","ABC1","DBC2","EBC3"};
 int course=selection->course;if(course>=17)course=0;
 if(course<0){s->start_error=EINVAL;return;}
 int n=snprintf(s->picture_path[0],sizeof s->picture_path[0],"|%s.xsh",names[course]);
 if(n<0||(size_t)n>=sizeof s->picture_path[0])s->start_error=EOVERFLOW;
}
static void select_character_pictures(void *argument)
{
 struct game_loading *s=argument;
 static const char *const names[]={"moby","kaori","allegra","mac","zoe","griff","elise","nate","psymon","viggo"};
 for(unsigned i=0;i<2;i++){
  int character=s->data->current_selections[i].character;
  if(character<0||character>=10){s->start_error=ENODATA;return;}
  int n=snprintf(s->picture_path[i],sizeof s->picture_path[i],"|%s_small_flat.xsh",names[character]);
  if(n<0||(size_t)n>=sizeof s->picture_path[i]){s->start_error=EOVERFLOW;return;}
 }
}
static void worker(struct ssx3_native_execution_task *task)
{
 struct ssx3_native_game_state *b=(void *)((char *)task- offsetof(struct ssx3_native_game_state,task));
 struct game_loading *s=loading(b);struct ssx3_native_first_state_process *p=s->context.frontend;int error=0;
 /* D995D/1D2600 starts a new mark generation before kind0 and gl. Old
  * freed slots must not enter D8390's snapshot and retire later World images. */
 error=ssx3_renderer_texture_marks_reset(p->renderer);
 if(error){task->native_error=error;return;}
 if(!ssx3_game_services_ensure(p->services,&error)){task->native_error=error?error:EIO;return;}
 if(!ssx3_native_loading_ui_construct(&s->ui,p,&error)||
    !ssx3_native_loading_ui_load(&s->ui,SSX3_NATIVE_LOADING_GAME,&error)){
  task->native_error=error?error:EIO;return;
 }
 if(!ssx3_renderer_source_call(p->renderer,select_loading_branch,s,&error)||s->start_error){
  task->native_error=error?error:s->start_error;return;
 }
 if(s->loading_branch){
  enum ssx3_native_loading_context_kind kind=s->loading_branch==1?SSX3_LOADING_GAME_CONTROLS:SSX3_LOADING_GAME_OUT_LODGE;
  int constructed=ssx3_native_loading_context_construct(&s->ui,kind,&s->child,&error);
  int first=constructed?0:error?error:EIO;
  if(s->loading_branch==2){
   error=0;
   if(!ssx3_renderer_source_call(p->renderer,clear_special_frontend,s,&error)&&!first)first=error?error:EIO;
  }
  if(first){task->native_error=first;return;}
 }else {
  int multi=p->process_context->game_mode.selection.session==2;
  if(!ssx3_native_loading_game_context_construct(&s->ui,&s->images.selector[0],s->characters,s->data,&s->child,&error)||
     !ssx3_native_loading_images_begin(&s->images,p,multi?SSX3_LOADING_CHARACTER_PICTURES:SSX3_LOADING_COURSE_PICTURES,&error)){
   task->native_error=error?error:EIO;return;
  }
  if(!ssx3_renderer_source_call(p->renderer,multi?select_character_pictures:select_course_picture,s,&error)||s->start_error){task->native_error=error?error:s->start_error;return;}
  const char *names[]={s->picture_path[0],s->picture_path[1]};
  if(!ssx3_native_loading_images_finish(&s->images,names,multi?2:1,&error)){task->native_error=error?error:EIO;return;}
 }
 enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(&s->ui.engine,s->child);
 if(st!=SSX3_UI_ENGINE_OK)task->native_error=s->ui.engine.native_error?s->ui.engine.native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;
 else s->child_registered=1;
}
static struct ssx3_native_game_state_result start(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result r=admit(base);if(r.native_error)return r;
 struct game_loading *s=loading(base);struct ssx3_native_first_state_process *p=s->context.frontend;
 s->start_attempted=1;
 if(s->start_error){r.native_error=s->start_error;return r;}
 int error=0;
 if(s->start_phase==0){error=ssx3_renderer_texture_marks_snapshot(p->renderer);if(error)goto fail;s->marks_owned=1;s->start_phase=1;}
 if(s->start_phase==1){
  error=ssx3_native_production_game_module_publish(&s->context);
  if(error)goto fail;
  s->start_phase=2;
 }
 if(s->start_phase==2){
  p->renderer->owner->world->globals.environment.fog_enabled=0;
  p->renderer->clear_color_rgb[0]=p->renderer->clear_color_rgb[1]=p->renderer->clear_color_rgb[2]=0.0f;
  s->start_phase=3;
 }
 if(s->start_phase==3){if(!ssx3_native_loading_sound_start(&s->sound,p->audio,&error))goto fail;s->start_phase=4;}
 return r;
fail:s->start_error=error?error:EIO;r.native_error=s->start_error;return r;
}
static struct ssx3_native_game_state_result ready(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result r=admit(base);if(r.native_error)return r;
 struct game_loading *s=loading(base);float v=atomic_load_explicit(&s->context.frontend->game_loop->transition.value,memory_order_relaxed);
 uint32_t bits;memcpy(&bits,&v,sizeof bits);if(bits==UINT32_C(0x42c80000))r.value=ssx3_native_game_state_fade_request_stop(&s->fade);return r;
}
static struct ssx3_native_game_state_result update(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result r=admit(base);if(r.native_error)return r;
 struct game_loading *s=loading(base);int error=0;
 if(ssx3_native_ui_engine_update(&s->ui.engine,&s->input,&error)!=SSX3_NATIVE_UI_UPDATE_OK){r.native_error=error?error:EIO;return r;}
 ssx3_native_game_state_fade_update(&s->fade);return r;
}
static struct ssx3_native_game_state_result draw(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result r=admit(base);if(r.native_error)return r;
 struct game_loading *s=loading(base);struct ssx3_renderer_process *rp=s->context.startup->renderer_process;
 struct ssx3_renderer_owner *owner=rp->renderer;struct ssx3_renderer *renderer=&owner->renderer;unsigned char frame_ready=0;
 if(!ssx3_renderer_frame_ready(owner,&frame_ready)){r.native_error=renderer->native_error?renderer->native_error:EIO;return r;}
 if(!frame_ready)return r;int error=0,opaque=0;
 s->draw_attempted=1;
 if(!ssx3_native_game_state_fade_draw(&s->fade,renderer,&owner->commands,&rp->view,&opaque,&error)){r.native_error=error?error:EIO;return r;}
 if(!opaque&&!ssx3_ui_engine_draw(&s->ui.engine,renderer,&owner->commands,&rp->view)){r.native_error=renderer->native_error?renderer->native_error:EIO;return r;}
 ssx3_native_renderer_frame(renderer,&owner->commands);
 if(ssx3_renderer_has_error(renderer)){r.native_error=renderer->native_error?renderer->native_error:EIO;return r;}r.value=1;return r;
}
static struct ssx3_native_game_state_result stop(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result r=admit(base);if(r.native_error)return r;
 struct game_loading *s=loading(base);struct ssx3_native_first_state_process *p=s->context.frontend;int error=0;
 /* A queued or running worker still owns these partial resources. Other
  * states' tasks may be running during the ordinary UI-to-module stop. */
 if(p->game_loop->execution&&ssx3_native_execution_manager_pending(p->game_loop->execution)==&base->task){r.native_error=EBUSY;return r;}
 /* A completed stop is idempotent. Its first diagnostic remains owned by
  * this allocation and is reported by destroy, including fatal-loop unwind. */
 if(s->stop_phase==4){r.stopped=1;return r;}
 if(s->stop_phase==0){
  /* An unstarted worker-only next state has submitted no draws. Its fatal
   * cleanup must not consume its predecessor's live command bank. */
  if((s->start_attempted||s->draw_attempted)&&!ssx3_renderer_drain(p->renderer_owner)){r.native_error=p->renderer->native_error?p->renderer->native_error:EIO;return r;}
  s->stop_phase=1;
 }
 if(s->stop_phase==1){
  /* Registration may fail after allocating a child. Such a child has not
   * transferred to the UI lists and must be retired by this owner. */
  if(s->child&&!s->child_registered){
   if(!ssx3_ui_context_retire(s->child)){r.native_error=EBUSY;return r;}s->child=NULL;
  }
  if(s->ui.process&&!ssx3_native_loading_ui_close(&s->ui,&error)){
   if(s->ui.process){r.native_error=error?error:EIO;return r;}
   if(!s->stop_error)s->stop_error=error?error:EIO;
  }
  s->child=NULL;s->child_registered=0;s->stop_phase=2;
 }
 if(s->stop_phase==2&&s->images.process){
  if(!ssx3_native_loading_images_close(&s->images,&error)){
   if(s->images.process){r.native_error=error?error:EIO;return r;}
   if(!s->stop_error)s->stop_error=error?error:EIO;
  }
 }
 if(s->stop_phase==2){
  if(s->marks_owned){if(!ssx3_renderer_texture_cleanup_snapshot(p->renderer)){r.native_error=p->renderer->native_error?p->renderer->native_error:EIO;return r;}s->marks_owned=0;}
  s->stop_phase=3;
 }
 if(s->stop_phase==3){
  if(s->sound.attempted&&!ssx3_native_loading_sound_stop(&s->sound,&error)){
   if(s->sound.attempted){r.native_error=error?error:EBUSY;return r;}
   if(!s->stop_error)s->stop_error=error?error:EIO;
  }
  s->stop_phase=4;
 }
 r.native_error=s->stop_error;r.stopped=1;return r;
}
static struct ssx3_native_game_state_result destroy(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result r=admit(base);if(r.native_error)return r;
 struct game_loading *s=loading(base);
 /* Fatal-loop cleanup reaches an unstarted next state only after the real
  * execution worker has joined. Unwind its partial load owners as well. */
 if(s->stop_phase!=4){r=stop(base);if(s->stop_phase!=4)return r;}
 r.native_error=s->stop_error;free(s);r.consumed=1;return r;
}
static const struct ssx3_native_game_state_ops ops={.destroy=destroy,.stop=stop,.ready=ready,.start=start,.update=update,.draw=draw};
int ssx3_native_loading_game_construct(struct ssx3_native_game_state **out,struct ssx3_native_startup_state_context *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!out||*out||!context||!context->startup||!context->startup->input||!context->startup->input->loop.callbacks||
    !ssx3_process_callbacks_is_actor(context->startup->input->loop.callbacks)||!context->frontend||
    context->frontend->game_loop!=&context->startup->input->loop||!context->startup->renderer_process||!context->startup->renderer_process->initialized||
    !context->startup->renderer_process->renderer||!context->frontend->renderer||!context->frontend->renderer_owner||
    !context->frontend->files||!context->frontend->file_priority||!context->frontend->audio||
    !context->frontend->actions||!context->frontend->actions->attached){*error=EINVAL;return 0;}
 if(!context->frontend->process_context){*error=EINVAL;return 0;}
 struct game_loading *s=calloc(1,sizeof *s);if(!s){*error=ENOMEM;return 0;}
 s->context=*context;s->base.ops=&ops;s->base.task.run=worker;s->base.source_actor=context->startup->input->loop.callbacks->actor;s->input.controllers=context->frontend->actions->controller_slots;
 ssx3_native_loading_images_init(&s->images);ssx3_native_game_state_fade_construct(&s->fade);*out=&s->base;return 1;
}
