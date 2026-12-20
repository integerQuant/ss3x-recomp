#include "services/saves/autosave.h"
#include "platform/common/install.h"
#include "gameplay/ui/choice.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "scripts/world/missions.h"
#include "scripts/world/process.h"
#include "frontend/options/audio_menus.h"
#include "gameplay/ui/pause_options.h"
#include "gameplay/ui/session_map.h"
#include "gameplay/world/world_map.h"
#include "gameplay/ui/profile.h"
#include "gameplay/session/owner.h"
#include "gameplay/ui/screen9.h"
#include "gameplay/hud/message_center.h"
#include "gameplay/ui/challenge_ui.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/states/state_transition.h"
#include "gameplay/course/course_input.h"
#include "physics/air/recovery.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "services/modes/game_mode.h"
#include "frontend/loading/pre_game.h"
#include "frontend/loading/pre_frontend.h"
#include "services/startup/startup_states.h"
#include "services/process/game_loop.h"
#include "replay/replay_owner.h"
#include "replay/replay_timed_state.h"
#include "scripts/runtime/script_runtime.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "audio/music/voice.h"
#include <limits.h>
#include <stdatomic.h>
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/sprite.h"
#include "frontend/menus/menu_layout.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "rendering/renderer/renderer.h"
#include "rendering/frames/source.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/process_callbacks.h"
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct choice_context {
 struct ssx3_ui_context base;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_ui_screen *screen;
 unsigned kind,stage,close_stage,viewport_resume,hud_inhibited,pda_owned,positive,action_stage,pause_variant,pause_count;
 unsigned retiring;struct ssx3_sound_cancel_outcome retire_out;
 unsigned pause_commands[8];uint32_t pause_group_ids[8];
 int32_t action_event,action_course;int action_error,pause_cue_error;float mail_alpha,mail_delta;uint8_t allowed[14],icon_dirty,pause_committed;
 struct ssx3_ui_event *icon_event;
 struct ssx3_replay_timed_state *stop_boundary;
 struct ssx3_ui_menu *pending_menu;struct ssx3_ui_object *pending_item,*pending_selected;
 unsigned pending_action,pending_index,pending_window,profile_controller,replay_stop_pending,replay_stop_retained,reset_pending,reset_retained,restart_pending,restart_retained,request_pending,request_retained,mode_start_retained;
};
static int pause_sound_release_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};struct ssx3_native_sound_context *sound=g->pause_frame.sound;
 if(!sound){out->completed=1;return 0;}if(g->pause_frame.sound_owned)return EBUSY;
 int e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e){out->cleanup_error=e;return e;}
 if(!sound->process||!sound->process->module_borrowers)e=EINVAL;
 else {--sound->process->module_borrowers;g->pause_frame.sound=NULL;g->pause_frame.sound_pending=g->pause_frame.sound_paused=0;out->completed=1;}
 int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);out->cleanup_error=e?e:unlock;return e?e:unlock;
}
static int pause_sound(struct ssx3_native_gameplay_state *g,int pause,int *completed)
{
 *completed=0;if(g->pause_frame.abort_stage||g->pause_frame.sound_abort_stage)return EBUSY;
 if(g->pause_frame.sound_error)return g->pause_frame.sound_error;
 struct ssx3_native_game_audio *audio=g->process->frontend?g->process->frontend->audio:NULL;
 struct ssx3_native_sound_context *sound=audio?audio->owner:NULL;if(!sound||!sound->process||!sound->inherited.clock.actor)return ENODATA;
 if(!g->pause_frame.sound){
  int e=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(e)return e;
  if(sound->process->published!=sound||sound->process->retiring||sound->process->closing||sound->source_stopped||sound->sound_pause.stage)e=EBUSY;
  else if(sound->process->module_borrowers==UINT_MAX)e=EOVERFLOW;
  else {++sound->process->module_borrowers;g->pause_frame.sound=sound;}
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);
  if(unlock&&!g->pause_frame.sound_cancel.cleanup_error)g->pause_frame.sound_cancel.cleanup_error=unlock;
  if(unlock&&g->pause_frame.sound&&!g->pause_frame.sound_error)g->pause_frame.sound_error=unlock;
  if(e||unlock)return e?e:unlock;
 }
 if(g->pause_frame.sound!=sound)return EBUSY;
 int retained=0;struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_gameplay_pause_owned_continue(sound,&g->pause_frame,pause,&retained,&child);
 g->pause_frame.sound_owned=retained!=0;
 if(child.operation_error&&!g->pause_frame.sound_cancel.operation_error)g->pause_frame.sound_cancel.operation_error=child.operation_error;
 if(child.cleanup_error&&!g->pause_frame.sound_cancel.cleanup_error)g->pause_frame.sound_cancel.cleanup_error=child.cleanup_error;
 g->pause_frame.sound_pending=!child.completed&&child.pending&&retained&&!child.operation_error&&!child.cleanup_error;
 if(!g->pause_frame.sound_error)g->pause_frame.sound_error=child.operation_error?child.operation_error:child.cleanup_error;
 if(e&&!g->pause_frame.sound_pending&&!g->pause_frame.sound_error)g->pause_frame.sound_error=e;
 if(child.completed){g->pause_frame.sound_paused=pause!=0;
  if(!pause){struct ssx3_sound_cancel_outcome released={0};int release=pause_sound_release_continue(g,&released);
   if(released.cleanup_error&&!g->pause_frame.sound_error)g->pause_frame.sound_error=released.cleanup_error;
   if(released.cleanup_error&&!g->pause_frame.sound_cancel.cleanup_error)g->pause_frame.sound_cancel.cleanup_error=released.cleanup_error;
   if(released.completed)*completed=1;return g->pause_frame.sound_error?g->pause_frame.sound_error:e?e:release;}
  *completed=1;
 }
 return g->pause_frame.sound_error?g->pause_frame.sound_error:e;
}
static void pause_child(struct ssx3_sound_cancel_outcome *parent,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!parent->operation_error)parent->operation_error=child->operation_error;
 if(child->cleanup_error&&!parent->cleanup_error)parent->cleanup_error=child->cleanup_error;
}
int ssx3_gameplay_pause_sound_resume_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->constructed||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->pause_frame.sound){if(g->pause_frame.sound_owned)return ENODATA;out->completed=1;return 0;}
 int done=0,e=pause_sound(g,0,&done);*out=g->pause_frame.sound_cancel;out->completed=done;
 if(e&&!g->pause_frame.sound_pending&&!out->operation_error&&!out->cleanup_error)out->operation_error=e;
 out->pending=!done&&g->pause_frame.sound_pending&&!out->operation_error&&!out->cleanup_error;return e;
}
static int choice_action_result(struct choice_context *s,int error,const struct ssx3_sound_cancel_outcome *child)
{
 pause_child(&s->retire_out,child);
 if(child->operation_error||child->cleanup_error){if(!s->action_error)s->action_error=child->operation_error?child->operation_error:child->cleanup_error;return s->action_error;}
 if(error&&!child->pending&&!s->action_error)s->action_error=error;
 return error;
}
static int choice_restart_continue(struct choice_context *s,int finish,int *done)
{
 int retained=0;struct ssx3_sound_cancel_outcome child={0};
 int e=finish?ssx3_gameplay_course_restart_finish_sound_owned_continue(s->game,s,&retained,&child):
  ssx3_gameplay_course_restart_owned_continue(s->game,s,&retained,&child);
 *done=child.completed;s->restart_retained=retained!=0;s->restart_pending=child.pending&&!child.operation_error&&!child.cleanup_error;
 e=choice_action_result(s,e,&child);return e?e:!child.completed?(s->restart_pending?EBUSY:(s->action_error=EIO)):0;
}
static int choice_request_continue(struct choice_context *s,unsigned kind,int32_t argument,int *done)
{
 int retained=0;struct ssx3_sound_cancel_outcome child={0};
 int e=ssx3_gameplay_state_restart_request_owned_continue(s->game,s,kind,argument,&retained,&child);
 *done=child.completed;s->request_retained=retained!=0;s->request_pending=child.pending&&retained&&!child.operation_error&&!child.cleanup_error;
 e=choice_action_result(s,e,&child);return e?e:!child.completed?(s->request_pending?EBUSY:(s->action_error=EIO)):0;
}
static int pause_sound_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){0};
 if(!g->pause_frame.sound_abort_stage){g->pause_frame.sound_abort_stage=1;
  if(!g->pause_frame.sound_cancel.operation_error&&!g->pause_frame.sound_cancel.cleanup_error)g->pause_frame.sound_cancel.operation_error=g->pause_frame.sound_error;}
 int e=0,waiting=0;
 if(g->pause_frame.sound_abort_stage==1){
  if(g->pause_frame.sound_owned){if(!g->pause_frame.sound){e=ENODATA;goto pending;}
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_gameplay_pause_owned_abort_continue(g->pause_frame.sound,&g->pause_frame,&child);
   pause_child(&g->pause_frame.sound_cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}g->pause_frame.sound_owned=0;}
  g->pause_frame.sound_abort_stage=2;
 }
 if(g->pause_frame.sound_abort_stage==2){struct ssx3_sound_cancel_outcome child={0};e=pause_sound_release_continue(g,&child);
  pause_child(&g->pause_frame.sound_cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}
  *out=g->pause_frame.sound_cancel;out->completed=1;g->pause_frame.sound_cancel=(struct ssx3_sound_cancel_outcome){0};
  g->pause_frame.sound_abort_stage=0;g->pause_frame.sound_error=0;g->pause_frame.sound_pending=g->pause_frame.sound_paused=0;return out->cleanup_error;
 }
 e=EINVAL;
pending:
 *out=g->pause_frame.sound_cancel;out->pending=waiting&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}

static int choice_hud(struct choice_context *s,uint32_t event,int *error)
{
 struct ssx3_ui_context *h=ssx3_ui_context_find_identity(s->base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(!h)return 1;if(!h->ops||!h->ops->context_event){*error=ENOTSUP;return 0;}int32_t result=0;
 return h->ops->context_event(h,event,0,&result,error);
}
static int choice_enter_overlay(struct choice_context *s,int *error)
{
 if(s->stage==2){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(s->game,&state);if(e){*error=e;return 0;}
  if(state){e=ssx3_native_gameplay_viewport_reset(s->game);if(e){*error=e;return 0;}s->viewport_resume=state==1||state==3;}s->stage=3;}
 if(s->stage==3){if(!choice_hud(s,3,error))return 0;s->hud_inhibited=1;s->stage=4;}return 1;
}
static int choice_text_key(struct ssx3_ui_object *o,const char *name)
{
 if(!o||!o->definition||o->definition->node_kind!=7)return ENODATA;
 ((struct ssx3_ui_text *)o)->text_key=ssx3_ui_name_id(name);o->flags&=~4u;return 0;
}
static int choice_configure(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 struct choice_context *s=(void *)base;*error=0;
 if(s->kind>=23&&object->identifier==ssx3_ui_name_id("Menu0000")){
  if(!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
  return ssx3_ui_menu_select_index((void *)object,s->kind==38?0:1,error);
 }
 return 1;
}
static int pause_selection_ready(struct ssx3_native_gameplay_state *g,int *ready)
{
 if(!g||!g->script_channels||!ready)return ENODATA;int32_t pending=g->state_service.pending;
 if(pending==1||pending==5||pending==10||pending==14){*ready=0;return 0;}
 struct ssx3_native_script_runtime *r=g->script_channels;int32_t phase=atomic_load(&r->execution_phase);
 int script_ready=1;if(phase!=2){if(phase<0||phase>=2||!r->course.channels_constructed)return ENODATA;
  struct ssx3_script_channel *ch=&r->course.channels[phase];if(ch->owner!=r||ch->queue_read>=5)return ERANGE;
  script_ready=ch->state!=3||(((uint32_t)ch->queue[ch->queue_read].control&4u)!=0);}
 int32_t current=g->state_service.current;*ready=script_ready&&current!=1&&current!=5&&current!=10&&current!=14;return 0;
}
static int choice_prepare(struct ssx3_ui_context *base,int *error)
{
 struct choice_context *s=(void *)base;struct ssx3_native_gameplay_state *g=s->game;*error=0;if(s->retiring||g->pause_frame.abort_stage){*error=EBUSY;return 0;}
 if(!s->stage){if(s->kind==5)base->identity=(int32_t)ssx3_ui_name_id("cOVTemplate_PauseMenu");const float *initial=g->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;return 0;}
  const char *screen=s->kind==5?"31paus_freeride":"87yndialog";
  enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&s->screen,base,ssx3_ui_name_id(screen),initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=st==SSX3_UI_ENGINE_NOT_FOUND?ENODATA:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}s->stage=1;}
 if(s->stage==1){if(ssx3_ui_event_enqueue(&s->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}s->stage=2;}
 if(s->kind==5&&s->stage==2&&!s->pda_owned){int e=ssx3_gameplay_pda_open(g);if(g->process->message_center.pda)s->pda_owned=1;if(e){*error=e;return 0;}}
 if(!choice_enter_overlay(s,error))return 0;
 if(s->stage==4){if(s->kind==5){static const char *const labels[14]={"Debug","kT_OVRCMNReturn","kT_OVRCMNRestartEvent","kT_BTNOptions","kT_TITLEAudio","kT_OVRCMNQuitToMain","kT_CMNGiveUp","kT_OVRCMNRestartChal","kT_OVRCMNQuitChal","kT_OVRCMNQuitComp","kT_MAPSession","kT_TITLETransport","kT_TITLEMessages","kT_OVRCMNQuitToMain"};
   for(unsigned i=0;i<8;i++){char name[3]={(char)('0'+i),0,0};struct ssx3_ui_object *o=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id(name));if(!o)continue;
    if(i<s->pause_count){unsigned command=s->pause_commands[i];int e=choice_text_key(o,labels[command]);if(e){*error=e;return 0;}o->command=command;}else {ssx3_ui_object_set_visible(o,0);o->flags|=0x20u;}}
   s->icon_dirty=1;s->mail_alpha=0.0f;s->mail_delta=0.05f;for(unsigned i=0;i<14;i++)s->allowed[i]=1;
   if(g->state_service.current==11)s->allowed[6]=0;
   int present=0,e=ssx3_game_services_kind_access(g->process->frontend->services,7,&present);if(e){*error=e;return 0;}
   if(!g->process->game_mode.replay_active){int ready=0;e=pause_selection_ready(g,&ready);if(e){*error=e;return 0;}
    if(!ready||g->state_service.state_block_214){for(unsigned i=0;i<14;i++)s->allowed[i]=i==1;}}
   struct ssx3_ui_object *menu=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("Menu"));
   if(menu){if(!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}
    if(!ssx3_ui_menu_select_index((void *)menu,g->process->hud.pause_menu_index,error))return 0;}
  }else{struct ssx3_ui_object *yes=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("yes"));struct ssx3_ui_object *no=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("no"));
   struct ssx3_ui_object *title=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("title_quit"));
   if(!yes||!no||!title){*error=ENODATA;return 0;}yes->command=0;no->command=1;
   static const char *labels[7]={"kT_OVRCMNRestartEvent","kT_OVRCMNQuitGame","kT_OVRCMNRestartChal","kT_OVRCMNQuitChal","kT_CMNQuitEventQues","kT_CMNGiveUp","kT_CMNSaveBeforeQuit"};
   unsigned index=s->kind==38?6:s->kind-23;int e=choice_text_key(title,labels[index]);if(e){*error=e;return 0;}
   const struct ssx3_host_install *host=ssx3_host_install_current();
   if(index==6&&host&&host->autosave&&!host->language&&base->engine->text_globals){
    static const uint16_t prompt[]={'C','r','e','a','t','e',' ','a',' ','m','a','n','u','a','l',' ','s','a','v','e','?',0};
    struct ssx3_ui_text *text=(void *)title;text->text_key=0;
    if(!ssx3_ui_text_set_wide(text,prompt,sizeof prompt/sizeof *prompt-1,&base->engine->text_globals->separator,error))return 0;
   }
   if(index==1||index==6){struct ssx3_ui_object *o=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("title_quitchallenge"));if(o)ssx3_ui_object_set_visible(o,0);}
  }s->stage=5;}
 return 1;
}
static int choice_activate_operation(struct ssx3_ui_context *base,int *completed,int *error)
{
 struct choice_context *s=(void *)base;*completed=0;*error=0;
 if(!choice_prepare(base,error))return 0;
 if(s->kind==5&&s->stage==5&&!s->game->pause_frame.sound_paused){int done=0;int e=pause_sound(s->game,1,&done);
  if(!done){if(s->game->pause_frame.sound_pending){*error=0;return 1;}*error=e?e:EBUSY;return 0;}
  if(e){*error=e;return 0;}s->stage=6;
 }
 if(s->kind==5&&s->stage==5)s->stage=6;
 if(s->kind==5&&s->stage==6){struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;
  s->stage=7;if(!ssx3_native_game_audio_pause_cue(audio,error)){s->pause_cue_error=*error?*error:EIO;
   if(!s->retire_out.operation_error)s->retire_out.operation_error=s->pause_cue_error;return 0;}}
 if(s->kind==5&&s->pause_cue_error){*error=s->pause_cue_error;return 0;}
 *completed=1;return 1;
}
static int choice_activate(struct ssx3_ui_context *base,int *error)
{int done=0;int ok=choice_activate_operation(base,&done,error);if(ok&&!done)*error=EBUSY;return ok&&done;}
static const char *const pause_icons[14]={"transporticon","conticon","rstarticon","opticon","radioicon","hexicon","hexicon","rstarticon","hexicon","hexicon","sessionicon","mapicon","messicon","hexicon"};
static int choice_transition(struct ssx3_ui_context *b,int requested,int *done,int *error)
{
 (void)requested;struct choice_context *s=(void *)b;*done=0;*error=0;if(s->kind!=5||!s->icon_dirty)return 1;
 s->icon_dirty=0;char name[64];for(unsigned i=0;i<14;i++){int n=snprintf(name,sizeof name,"%s group",pause_icons[i]);if(n<0||(size_t)n>=sizeof name){*error=EOVERFLOW;return 0;}
  struct ssx3_ui_object *o=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id(name));if(o)ssx3_ui_object_set_visible(o,0);}
 for(unsigned i=0;i<s->pause_count;i++){int n=snprintf(name,sizeof name,"%s group",pause_icons[s->pause_commands[i]]);if(n<0||(size_t)n>=sizeof name){*error=EOVERFLOW;return 0;}
  s->pause_group_ids[i]=ssx3_ui_name_id(name);
  struct ssx3_ui_object *o=ssx3_ui_graph_find(&s->screen->graph,s->pause_group_ids[i]);if(o){ssx3_ui_object_set_visible(o,1);o->position[0]=0;o->position[1]=(float)(i*40);o->position[2]=0;}}
 return 1;
}
static int choice_apply(struct ssx3_ui_context *b,int requested,int *error)
{
 struct choice_context *s=(void *)b;(void)requested;*error=0;if(s->kind==5){
  unsigned selected=s->game->process->hud.pause_menu_index;
  for(unsigned i=0;i<s->pause_count;i++){char name[3]={(char)('0'+i),0,0};struct ssx3_ui_object *o=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id(name));if(!o)continue;
   unsigned color=i==selected?(s->allowed[s->pause_commands[i]]?1:0):(s->allowed[s->pause_commands[i]]?3:2);
   memcpy(o->color,s->game->process->hud.pause_colors[color],sizeof o->color);}}
 return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);
}
static int choice_poll(struct ssx3_ui_context *b,int *done,int *error)
{(void)b;*done=0;*error=0;return 1;}
static void choice_deactivate(struct ssx3_ui_context *b,int r){(void)b;(void)r;}
static int choice_close(struct ssx3_ui_context *base,int *error)
{
 struct choice_context *s=(void *)base;*error=0;
 if(!s->close_stage){if(s->viewport_resume){int e=ssx3_native_gameplay_viewport_enable(s->game);if(e){*error=e;return 0;}s->viewport_resume=0;}s->close_stage=1;}
 if(s->close_stage==1){if(s->hud_inhibited&&!choice_hud(s,4,error))return 0;s->hud_inhibited=0;s->close_stage=2;}
 if(s->close_stage==2){if(s->positive){int e=ssx3_gameplay_pda_close(s->game);if(e){*error=e;return 0;}s->pda_owned=0;}s->close_stage=3;}
 s->icon_event=NULL;ssx3_ui_context_close_screens(base);s->screen=NULL;s->stage=0;s->close_stage=0;s->pause_committed=0;s->positive=0;s->action_stage=0;s->action_error=0;s->pause_cue_error=0;return 1;
}
static int choice_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct choice_context *s=(void *)((char *)owner - offsetof(struct choice_context,allocation));if(&s->base!=base)return 0;
 ssx3_ui_context_close(base);int release=ssx3_native_gameplay_viewport_release_child(s->game);if(release){if(!s->retire_out.cleanup_error)s->retire_out.cleanup_error=release;return 0;}
 if(s->game->pause_frame.context==base)s->game->pause_frame.context=NULL;free(s);return 1;
}
static int choice_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct choice_context *s=(void *)base;int requested=0,e=ssx3_gameplay_controller_request(s->game,1,&requested);
 if(e){base->engine->native_error=e;return 0;}if(s->game->state_service.state_block_214)return 1;
 return ssx3_native_ui_input_fe_update(input,base);
}
static int choice_query(struct ssx3_ui_context *b,struct ssx3_ui_object *item,uint32_t event,uint32_t value,uint32_t *result,int *error)
{struct choice_context *s=(void *)b;(void)item;(void)value;*error=0;
 *result=s->kind==5&&event==6?0:(event==8||event==9?0x100:0x101);return 1;}
static int pause_pop_stack(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_game_view_process *camera=&g->process->camera;if(camera->frame_stack_index<=0||camera->frame_stack_index>=8)return ERANGE;
 if(g->pause_frame.stack_owned&&(camera->frame_stack_index!=g->pause_frame.stack_depth||camera->frame_stack[camera->frame_stack_index]!=2))return EBUSY;
 int32_t prior=camera->frame_stack[camera->frame_stack_index-1];if(prior<0||prior>=13)return ERANGE;
 --camera->frame_stack_index;camera->frame_flags=camera->frame_flag_table[prior];g->pause_frame.stack_owned=0;return 0;
}
static int choice_replay_stop(struct choice_context *s,int *consumed)
{
 struct ssx3_native_gameplay_state *g=s->game;if(!g||!g->replay)return ENODATA;
 *consumed=0;
 struct ssx3_replay_timed_state *position=g->replay->timed_position;
 if(s->stop_boundary||((s->kind==23||s->kind==24)&&position&&position->domain)){
  int e=ssx3_gameplay_results_request_exit(g,&s->stop_boundary);
  if(e)return s->action_error=e;
  if(s->stop_boundary)return EBUSY;
 }
 struct ssx3_native_replay_stop_outcome out={0};int e=ssx3_native_replay_stop_continue(g->replay,g,s,&out);
 *consumed=out.consumed;s->replay_stop_pending=out.pending;s->replay_stop_retained=out.retained;
 if(e&&!out.pending&&!s->action_error)s->action_error=e;return e;
}
static int choice_restart_challenge(struct choice_context *s)
{
 struct ssx3_native_gameplay_state *g=s->game;struct ssx3_native_game_process_context *p=g->process;
 struct ssx3_native_first_state_process *f=p->frontend;struct ssx3_game_services_owner *services=f?f->services:NULL;
 if(!services||!f->game_loop)return ENODATA;int e=0,native=0,matched=0;
 if(!s->action_stage){int32_t event=p->game_mode.selection.event;if(event<6||event>11||p->game_mode.selection.session<0||p->game_mode.selection.session>1)return ENOTSUP;
  s->action_event=event;s->action_course=(event==7||event==10)?15:(event==8||event==11)?16:14;s->action_stage=1;}
 if(s->action_stage==1){if(p->hud.choice_from_pause){e=pause_pop_stack(g);if(e)return e;
  }else {int done=0;e=choice_replay_stop(s,&done);if(done)s->action_stage=2;if(e)return e;if(!done)return EBUSY;}s->action_stage=2;}
 if(s->action_stage==2){p->hud.screen_selection=3;s->action_stage=3;}
 if(s->action_stage==3){int present=0;e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
  if(!ssx3_game_services_select_provider(services,0,&native))return native?native:EIO;s->action_stage=4;}
 if(s->action_stage==4){if(!ssx3_game_services_mode_category(services,p->game_mode.selection.category,&matched,&native))return native?native:EIO;s->action_stage=5;}
 if(s->action_stage==5){if(!ssx3_game_services_mode_event(services,s->action_event,&matched,&native))return native?native:EIO;s->action_stage=6;}
 if(s->action_stage==6){p->game_mode.selection.course=s->action_course;p->game_mode.event_selected=1;p->game_mode.selected_event=s->action_course;s->action_stage=7;}
 if(s->action_stage==7){if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;s->action_stage=8;}
 if(s->action_stage==8){struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
  int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_game_mode_select_event_owned_continue(&p->game_mode,s->action_event,g->players,services,characters,data,s,&retained,&child);
  s->mode_start_retained=retained;e=choice_action_result(s,e,&child);if(e)return e;if(!child.completed)return EBUSY;s->action_stage=9;}
 if(s->action_stage==9){int done=0;e=choice_replay_stop(s,&done);if(done)s->action_stage=10;if(e)return e;if(!done)return EBUSY;}
 if(s->action_stage==10){e=ssx3_gameplay_state_request_deferred(g,6,0);if(e)return e;s->action_stage=11;}
 if(s->action_stage==11){if(f->game_loop->next)return EBUSY;struct ssx3_native_game_state *next=NULL;
  struct ssx3_native_startup_state_context context={p->startup,f,f->start_services};
  if(!ssx3_native_loading_pre_game_construct(&next,&context,&native))return native?native:EIO;
  f->game_loop->next=next;s->action_stage=12;}
 return 0;
}
static int choice_restart_event(struct choice_context *s)
{
 struct ssx3_native_gameplay_state *g=s->game;int e=0;
 if(!s->action_stage){if(g->process->hud.choice_from_pause){if(!g->state_service.current_present||(g->state_service.current!=2&&g->state_service.current!=3&&g->state_service.current!=4))return ENOTSUP;int32_t handler=0;e=ssx3_game_mode_selected_handler(&g->process->game_mode,&handler);if(e)return e;if(handler!=0&&handler!=1&&handler!=2&&handler!=4&&handler!=5&&handler!=6&&handler!=7&&handler!=8&&handler!=9)return ENOTSUP;s->action_stage=601;}
  else s->action_stage=501;}
 if(s->action_stage==601){e=pause_pop_stack(g);if(e)return e;s->action_stage=602;}
 if(s->action_stage==602){g->process->hud.screen_selection=3;s->action_stage=603;}
 if(s->action_stage==603){int done=0;e=choice_restart_continue(s,0,&done);if(done)s->action_stage=604;if(e)return e;}
 if(s->action_stage==604){if(s->action_error)return s->action_error;if(g->course_restart.error)return s->action_error=g->course_restart.error;struct ssx3_game_services_owner *services=g->process->frontend->services;struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;int32_t handler=0;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)return s->action_error=e;e=ssx3_game_mode_selected_handler(&g->process->game_mode,&handler);if(e)return e;
  struct ssx3_sound_cancel_outcome child={0};int retained=0;
  e=ssx3_game_mode_start_selected_owned_continue(&g->process->game_mode,g->players,services,c,data,s,&retained,&child);s->mode_start_retained=retained;
  e=choice_action_result(s,e,&child);if(e){g->course_restart.error=e;return e;}if(!child.completed)return s->action_error=EIO;s->action_stage=605;}
 if(s->action_stage==605){if(g->players->player_count<0||g->players->player_count>6)return ERANGE;
  for(int32_t i=0;i<g->players->player_count;i++){if(!g->players->players[i])return ENODATA;g->players->players[i]->effect_scalar_364=0.0f;}s->action_stage=606;}
 if(s->action_stage==606){int done=0;e=choice_request_continue(s,1,2,&done);if(done)s->action_stage=607;if(e)return e;}
 if(s->action_stage==607){int done=0;e=choice_restart_continue(s,1,&done);if(done)s->action_stage=608;if(e)return e;}
 if(s->action_stage>=601)return 0;
 if(s->action_stage==501){int done=0;e=choice_replay_stop(s,&done);if(done)s->action_stage=502;if(e)return e;if(!done)return EBUSY;}
 if(s->action_stage==502){e=ssx3_game_mode_restore_round(&g->process->game_mode);if(e)return e;s->action_stage=503;}
 if(s->action_stage==503){int done=0;e=choice_request_continue(s,13,0,&done);if(done)s->action_stage=504;if(e)return e;}
 if(s->action_stage==504){g->process->hud.screen_selection=3;s->action_stage=505;}return 0;
}
static int choice_quit_challenge(struct choice_context *s)
{
 struct ssx3_native_gameplay_state *g=s->game;struct ssx3_wscript_process *p=g->actor_registry?g->actor_registry->script_loan:NULL;
 if(!p||!g->players||!g->replay)return ENODATA;if(s->action_error)return s->action_error;int e=0;
 if(!s->action_stage){if(p->frame_transition||p->frame_transition_stage||p->mission_frame.active||p->vm_continuation)return EBUSY;s->action_stage=1001;}
 if(s->action_stage==1001){e=pause_pop_stack(g);if(e)return e;s->action_stage=1002;}
 if(s->action_stage==1002){g->process->hud.screen_selection=3;s->action_stage=1003;}
 if(s->action_stage==1003){e=ssx3_native_gameplay_course_input_stop_mode(g);if(e)return e;s->action_stage=1004;}
 if(s->action_stage==1004){e=ssx3_native_gameplay_course_input_stop_recording(g);if(e)return e;s->action_stage=1005;}
 if(s->action_stage==1005){e=ssx3_native_replay_reset_recording(g->replay,g->players->human_count);if(e)return e;s->action_stage=1006;}
 if(s->action_stage==1006){e=ssx3_native_replay_start_recording(g->replay);if(e)return e;s->action_stage=1007;}
 if(s->action_stage==1007){int32_t index=p->selected_player;if(index<0||index>=g->players->player_count||index>=6||!g->players->players[index])return ERANGE;
  struct ssx3_player_reset_services reset;e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)return e;
  e=ssx3_player_challenge_recovery(g->players->players[index],&reset);if(e){s->action_error=e;return e;}s->action_stage=1008;}
 if(s->action_stage==1008){p->frame_transition=4;p->frame_transition_subject=p->mission_selector;p->mission_selector=-1;s->action_stage=1009;}
 return 0;
}
static int choice_restart_competition(struct choice_context *s)
{
 struct ssx3_native_gameplay_state *g=s->game;struct ssx3_native_game_process_context *p=g->process;
 struct ssx3_native_first_state_process *f=p->frontend;if(!f||!f->services||!g->players)return ENODATA;
 struct ssx3_game_services_owner *services=f->services;int e=0,native=0,present=0,matched=0;
 if(s->action_error)return s->action_error;if(!s->action_stage){if(!g->state_service.current_present||(g->state_service.current!=2&&g->state_service.current!=3&&g->state_service.current!=4))return ENOTSUP;s->action_stage=801;}
 if(s->action_stage==801){int done=0;e=choice_replay_stop(s,&done);if(done)s->action_stage=802;if(e)return e;if(!done)return EBUSY;}
 if(s->action_stage==802){p->hud.screen_selection=3;s->action_stage=803;}
 if(s->action_stage==803){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;s->action_stage=804;}
 if(s->action_stage==804){e=ssx3_game_services_kind_access(services,10,&present);if(e)return e;if(!present)return ENODATA;s->action_stage=805;}
 if(s->action_stage==805){if(!ssx3_game_services_select_provider(services,0,&native))return native?native:EIO;s->action_stage=806;}
 if(s->action_stage==806){if(!ssx3_game_services_mode_event(services,12,&matched,&native))return native?native:EIO;s->action_stage=807;}
 if(s->action_stage==807){if(!ssx3_game_services_mode_category(services,4,&matched,&native))return native?native:EIO;s->action_stage=816;}
 if(s->action_stage==816){if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;s->action_stage=808;}
 if(s->action_stage==808){struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)return e;
  if(p->game_mode.selection.event!=12||(p->game_mode.selection.session!=0&&p->game_mode.selection.session!=1))return ENOTSUP;
  int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_game_mode_select_event_owned_continue(&p->game_mode,12,g->players,services,c,data,s,&retained,&child);
  s->mode_start_retained=retained;e=choice_action_result(s,e,&child);if(e)return e;if(!child.completed)return EBUSY;s->action_stage=809;}
 if(s->action_stage==809){int retained=0;struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_player_manager_reset_for_course_owned_continue(g->players,services,1,s,&retained,&child);
  s->reset_retained=retained!=0;s->reset_pending=child.pending&&retained&&!child.operation_error&&!child.cleanup_error;
  if(child.completed)s->action_stage=810;e=choice_action_result(s,e,&child);if(e)return e;
  if(!child.completed)return s->reset_pending?EBUSY:(s->action_error=EIO);}
 if(s->action_stage==810){e=ssx3_game_services_kind10_set_flag8(services,1);if(e)return e;s->action_stage=811;}
 if(s->action_stage==811){e=ssx3_gameplay_state_request_deferred(g,1,1);if(e)return e;g->pause_restart_inflight=1;s->action_stage=812;}
 if(s->action_stage==812){int done=0;e=choice_restart_continue(s,0,&done);if(e)return e;
  e=ssx3_gameplay_course_restart_ack_owned(g,s);if(e)return s->action_error=e;s->restart_retained=s->restart_pending=0;s->action_stage=813;}
 if(s->action_stage==813){struct ssx3_player_reset_services reset;if(!g->players->humans[0])return ENODATA;
  e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)return e;
  e=ssx3_player_restart_event_spawn(g->players->humans[0],&reset);if(e){s->action_error=e;return e;}s->action_stage=814;}
 if(s->action_stage==814){struct ssx3_player_reset_services reset;if(!g->players->humans[0])return ENODATA;
  e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)return e;
  e=ssx3_player_resume_course(g->players->humans[0],&reset,1);if(e){s->action_error=e;return e;}g->pause_restart_inflight=0;s->action_stage=815;}
 return 0;
}
static int choice_give_up(struct choice_context *s)
{
 struct ssx3_native_gameplay_state *g=s->game;
 if(!g||!g->process||!g->players||g->players->human_count<1||!g->players->humans[0])return ENODATA;
 struct ssx3_player *player=g->players->humans[0];
 if(player->selection_index<0||player->selection_index>=6)return ERANGE;
 int e=0;
 if(!s->action_stage)s->action_stage=701;
 if(s->action_stage==701){e=pause_pop_stack(g);if(e)return e;s->action_stage=702;}
 if(s->action_stage==702){g->process->hud.screen_selection=3;s->action_stage=703;}
 if(s->action_stage==703){enum ssx3_numeric_order order=ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){unsigned index=(unsigned)player->selection_index;
   player->score_disqualified_4e0=1;
   if(index<4){uint8_t bytes[4];memcpy(bytes,&g->process->game_mode.counter_a,4);bytes[index]=1;memcpy(&g->process->game_mode.counter_a,bytes,4);}
   else {uint8_t bytes[2];memcpy(bytes,&g->process->game_mode.small_a,2);bytes[index-4]=1;memcpy(&g->process->game_mode.small_a,bytes,2);}}
  s->action_stage=704;}
 return 0;
}
static int choice_exit_to_frontend(struct choice_context *s)
{
 struct ssx3_native_gameplay_state *g=s->game;struct ssx3_native_game_process_context *p=g->process;
 struct ssx3_native_first_state_process *f=p->frontend;if(!f||!f->services||!f->game_loop||!p->startup)return ENODATA;
 int e=0,present=0,native=0;
 if(!s->action_stage)s->action_stage=s->kind==24?301:304;
 if(s->action_stage==301){int done=0;e=choice_replay_stop(s,&done);if(done){s->positive=0;s->action_stage=302;}if(e)return e;if(!done)return EBUSY;}
 if(s->action_stage==302){e=ssx3_game_services_kind_access(f->services,4,&present);if(e)return e;s->action_stage=303;}
 if(s->action_stage==303){e=ssx3_game_services_kind_access(f->services,0,&present);if(e)return e;
  if(!p->game_mode.selection.session)ssx3_autosave_request(f);
  s->action_stage=!p->game_mode.selection.session?308:304;}
 if(s->action_stage==308){struct ssx3_ui_context *child=NULL;e=ssx3_gameplay_choice_register(g,38,&child);if(e)return e;s->action_stage=309;}
 if(s->action_stage==309){e=ssx3_gameplay_pda_open(g);if(e)return e;s->action_stage=310;}
 if(s->action_stage==304){int done=0;e=choice_replay_stop(s,&done);if(done)s->action_stage=305;if(e)return e;if(!done)return EBUSY;}
 if(s->action_stage==305){e=ssx3_gameplay_state_request_deferred(g,6,0);if(e)return e;s->action_stage=306;}
 if(s->action_stage==306){if(f->game_loop->next)return EBUSY;struct ssx3_native_game_state *next=NULL;
  struct ssx3_native_startup_state_context context={p->startup,f,f->start_services};
  if(!ssx3_native_loading_pre_frontend_construct(&next,&context,&native))return native?native:EIO;
  f->game_loop->next=next;s->action_stage=307;}
 return 0;
}
static int pause_icon(struct choice_context *s,uint32_t command,int selected)
{
 if(command>=14)return ERANGE;char name[64];int n=snprintf(name,sizeof name,"%s_%c",pause_icons[command],selected?'S':'R');
 if(n<0||(size_t)n>=sizeof name)return EOVERFLOW;const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&s->screen->actions,ssx3_ui_name_id(name));if(!action)return 0;
 if(selected){if(s->icon_event)return 0;if(ssx3_ui_event_enqueue(&s->screen->events,action->number,1)!=SSX3_UI_ACTION_OK)return ENOMEM;s->icon_event=s->screen->events.last;return 0;}
 if(!s->icon_event)return ENODATA;struct ssx3_ui_event *p=s->screen->events.first;while(p&&p!=s->icon_event)p=p->next;
 if(!p)return ENODATA;p->current=action->number;p->previous=UINT16_MAX;s->icon_event=NULL;return 0;
}
static int pause_return(struct choice_context *s)
{
 struct ssx3_native_gameplay_state *g=s->game;
 if(s->action_stage==201){int e=ssx3_gameplay_pda_close(g);if(e)return e;s->pda_owned=0;s->action_stage=202;}
 if(s->action_stage==202){if(ssx3_ui_engine_request_close_primary(s->base.engine,1)!=SSX3_UI_ENGINE_OK)return EINVAL;s->action_stage=203;}
 if(s->action_stage==203){int e=pause_pop_stack(g);if(e)return e;s->action_stage=204;}
 if(s->action_stage==204){int done=0,e=pause_sound(g,0,&done);if(e||!done)return e?e:EBUSY;s->action_stage=205;}
 return 0;
}
static int pause_back(struct choice_context *s)
{
 struct ssx3_native_gameplay_state *g=s->game;
 if(s->action_stage==211){int e=ssx3_gameplay_pda_close(g);if(e)return e;s->pda_owned=0;s->action_stage=212;}
 if(s->action_stage==212){int e=pause_pop_stack(g);if(e)return e;s->action_stage=213;}
 if(s->action_stage==213){if(ssx3_ui_engine_request_close_primary(s->base.engine,1)!=SSX3_UI_ENGINE_OK)return EINVAL;s->action_stage=214;}
 if(s->action_stage==214){int done=0,e=pause_sound(g,0,&done);if(e||!done)return e?e:EBUSY;s->action_stage=215;}
 return 0;
}
static int choice_operation_pending(const struct choice_context *s);
static int choice_notify(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t event,int *error)
{
 struct choice_context *s=(void *)base;*error=0;
 if(s->retiring||s->action_error){*error=s->action_error?s->action_error:EBUSY;return 0;}
 if(s->kind!=5){if(!s->game->process->frontend||!s->game->process->frontend->services){*error=ENODATA;return 0;}
  int present=0,e=ssx3_game_services_kind_access(s->game->process->frontend->services,0,&present);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}}
 if(!item)return 1;
 if(s->kind==5){if(event==6&&s->action_stage>=211){int e=pause_back(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}
  if(event==6){s->action_stage=211;int e=pause_back(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}
  if(event==5&&(s->action_stage==102||s->action_stage==104||s->action_stage==106||s->action_stage==108||s->action_stage==150))return 1;
  if(event==5&&s->action_stage>=110&&s->action_stage<=115){struct ssx3_ui_context *child=NULL;unsigned kind=23+s->action_stage-110;int e=ssx3_gameplay_choice_register(s->game,kind,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=150;return 1;}
  if(event==5&&s->action_stage==103){struct ssx3_ui_context *child=ssx3_fe_audio_menu_ui(s->game->pause_audio_menu);if(!child){int e=0;if(!ssx3_gameplay_audio_menu_construct(s->game,0,&child,&e)){*error=e?e:EIO;return 0;}}
   if(!child->registered&&ssx3_ui_engine_register_ordinary(base->engine,child,0,0)!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}s->action_stage=104;return 1;}if(event==5&&s->action_stage>=201){int e=pause_return(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}
  if(event==5&&s->action_stage==121){struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_world_map_open(s->game,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=108;return 1;}
  if(event==5&&s->action_stage==120){struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_session_map_open(s->game,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=108;return 1;}
  if(event==5&&s->action_stage==109){struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_message_center_open(s->game,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=108;return 1;}
  if(event==5&&s->action_stage==107){struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_pause_options_open(s->game,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=108;return 1;}
  if(event==5&&s->action_stage==105){struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_choice_register(s->game,24,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=106;return 1;}
  if(event==5&&s->action_stage==101){struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_choice_register(s->game,23,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=102;return 1;}
  if(item->command>=14){*error=ERANGE;return 0;}
  if(event==1||event==2){if(!s->pause_committed){unsigned color=event==1?(s->allowed[item->command]?1:0):(s->allowed[item->command]?3:2);
    memcpy(item->color,s->game->process->hud.pause_colors[color],sizeof item->color);int e=pause_icon(s,item->command,event==1);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}}
   if(event==1){static const char *const help[14]={"Debug","kT_OVRHELPGetBoarding","kT_OVRHELPRestartComp","kT_OVRHELPOptions","kT_OVRHELPChangeMusic","kT_MAPHELPQuitGame","kT_CMNGiveUp","kT_OVRHELPRestartChal","kT_OVRHELPQuitChal","kT_OVRHELPQuitComp","kT_OVRHELPMAP","kT_MAPHELPTransport","kT_OVRHELPMessages","kT_CMNQuitToOnline"};
    struct ssx3_ui_object *text=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("help0"));if(text){int e=choice_text_key(text,help[item->command]);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}}}return 1;}
  if(event!=5)return 1;
  if(base->engine->sound){if(!base->engine->sound->play){*error=ENOTSUP;return 0;}
   if(!base->engine->sound->play(base->engine->sound,s->allowed[item->command]?6:4,error))return 0;}
  if(!s->allowed[item->command])return 1;
  if((item->command==10||item->command==11)&&(!s->game->state_service.current_present||
     (s->game->state_service.current!=1&&s->game->state_service.current!=2&&s->game->state_service.current!=3&&s->game->state_service.current!=4&&s->game->state_service.current!=14))){*error=ENOTSUP;return 0;}
  struct ssx3_ui_object *menu=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("Menu"));
  if(!menu||!menu->definition||menu->definition->node_kind!=3){*error=ENODATA;return 0;}
  s->game->process->hud.pause_menu_index=((struct ssx3_ui_menu *)menu)->selected_index;
  const struct ssx3_ui_action *out=ssx3_ui_action_by_id(&s->screen->actions,ssx3_ui_name_id("trans_out"));
  if(!out){*error=ENODATA;return 0;}if(ssx3_ui_event_enqueue(&s->screen->events,out->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}s->pause_committed=1;
  if(item->command==1){s->action_stage=201;int e=pause_return(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}
  if(item->command==11){s->action_stage=121;struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_world_map_open(s->game,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=108;return 1;}
  if(item->command==10){s->action_stage=120;struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_session_map_open(s->game,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=108;return 1;}
  if(item->command==12){s->action_stage=109;struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_message_center_open(s->game,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=108;return 1;}
  if(item->command==3){s->action_stage=107;struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_pause_options_open(s->game,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=108;return 1;}
  if(item->command>=6&&item->command<=9){static const unsigned kinds[4]={28,25,26,27};unsigned kind=kinds[item->command-6];s->action_stage=110+kind-23;struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_choice_register(s->game,kind,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=150;return 1;}
  if(item->command==5||item->command==13){s->action_stage=105;struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_choice_register(s->game,24,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=106;return 1;}
  if(item->command==4){s->action_stage=103;struct ssx3_ui_context *child=NULL;int e=0;
   if(!ssx3_gameplay_audio_menu_construct(s->game,0,&child,&e)){*error=e?e:EIO;return 0;}
   if(ssx3_ui_engine_register_ordinary(base->engine,child,0,0)!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}s->action_stage=104;return 1;}
  if(item->command==2){s->game->process->hud.choice_from_pause=1;s->action_stage=101;struct ssx3_ui_context *child=NULL;
   int e=ssx3_gameplay_choice_register(s->game,23,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=102;return 1;}
  *error=ENOTSUP;return 0;}
 if(event!=5&&event!=6)return 1;
 if(event==5&&s->kind==38&&s->action_stage==401){struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_profile_open_quit(s->game,base,s->profile_controller,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=402;return 1;}
 if(event==5&&s->kind==38&&s->action_stage==402)return 1;
 if(event==5&&(s->kind==24||s->kind==38)&&s->action_stage>=301){int e=choice_exit_to_frontend(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}
 if(event==5&&s->kind==26&&s->action_stage>=1001){int e=choice_quit_challenge(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}
 if(event==5&&s->kind==25&&s->action_stage==901){struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_challenge_ui_open_pause(s->game,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=902;return 1;}
 if(event==5&&s->kind==25&&s->action_stage==902)return 1;
 if(event==5&&s->kind==27&&s->action_stage>=801){int e=choice_restart_competition(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}
 if(event==5&&s->kind==28&&s->action_stage>=701){int e=choice_give_up(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}
 if(event==5&&s->kind==23&&s->action_stage>=501){int e=choice_restart_event(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}
 if(event==5&&s->kind==23&&s->action_stage){int e=choice_restart_challenge(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}
 if(event==6&&s->kind==38)return 1;
 const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&s->screen->actions,ssx3_ui_name_id("TransitionOut"));
 if(action&&ssx3_ui_event_enqueue(&s->screen->events,action->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 if(event==6){if(s->kind==38)return 1;return ssx3_ui_engine_request_close_primary(base->engine,1)==SSX3_UI_ENGINE_OK?1:(*error=EINVAL,0);}
 if(item->command==1&&s->kind!=38)return ssx3_ui_engine_request_close_primary(base->engine,1)==SSX3_UI_ENGINE_OK?1:(*error=EINVAL,0);
 if(item->command==0){s->positive=1;if(s->kind==38){if(base->current_controller>=4){*error=EINVAL;return 0;}s->profile_controller=base->current_controller;s->positive=0;s->action_stage=401;struct ssx3_ui_context *child=NULL;
  int e=ssx3_gameplay_profile_open_quit(s->game,base,s->profile_controller,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=402;return 1;}if(s->kind==26){int e=choice_quit_challenge(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}if(s->kind==25){s->action_stage=901;struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_challenge_ui_open_pause(s->game,&child);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}s->action_stage=902;return 1;}if(s->kind==27){int e=choice_restart_competition(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}if(s->kind==28){int e=choice_give_up(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}if(s->kind==24){int e=choice_exit_to_frontend(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}if(s->kind==23){int32_t event=s->game->process->game_mode.selection.event;int e=(event>=6&&event<=11)?choice_restart_challenge(s):choice_restart_event(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}*error=ENOTSUP;return 0;}if(item->command==1&&s->kind==38){s->positive=1;int e=choice_exit_to_frontend(s);if(e){*error=e==EAGAIN&&choice_operation_pending(s)?EBUSY:e;return 0;}return 1;}return 1;
}
static int choice_operation_pending(const struct choice_context *s)
{
 const struct ssx3_native_gameplay_state *g=s->game;
 if(s->retiring||s->action_error)return 0;
 if(s->reset_pending)return 1;
 if(s->restart_pending)return 1;
 if(s->stop_boundary||s->replay_stop_pending)return 1;
 if(s->kind==5&&g->pause_frame.sound_pending&&!g->pause_frame.sound_error)return 1;
 if(s->request_pending)return 1;
 return 0;
}
static int choice_defer_menu(struct ssx3_ui_context *base,struct ssx3_ui_menu *menu,struct ssx3_ui_object *item,unsigned action,int *error)
{
 struct choice_context *s=(void *)base;
 if(action>1||!choice_operation_pending(s)||base->input_pending||s->pending_menu||!menu||!menu->selected||!item)return 0;
 s->pending_menu=menu;s->pending_item=item;s->pending_selected=menu->selected;s->pending_action=action;
 s->pending_index=menu->selected_index;s->pending_window=menu->window_start;base->input_pending=1;*error=0;return 1;
}
static int choice_resume_menu(struct ssx3_ui_context *base,int *completed,int *error)
{
 struct choice_context *s=(void *)base;*completed=0;*error=0;
 if(!s->pending_menu||s->pending_menu->selected!=s->pending_selected||
    s->pending_menu->selected_index!=s->pending_index||s->pending_menu->window_start!=s->pending_window||s->pending_index<s->pending_window){*error=EINVAL;return 0;}
 struct ssx3_ui_object *item=s->pending_menu->group.first;
 for(unsigned i=s->pending_index-s->pending_window;i&&item;i--)item=item->next;
 if(item!=s->pending_item){*error=EINVAL;return 0;}
 if(!ssx3_ui_menu_action(s->pending_menu,s->pending_action,error)){
  if((*error==EBUSY||*error==EAGAIN)&&choice_operation_pending(s)){*error=0;return 1;}return 0;
 }
 s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;*completed=1;return 1;
}
struct choice_mail_call {struct choice_context *choice;unsigned unread;int error;};
static void choice_mail_source(void *context)
{
 struct choice_mail_call *call=context;struct choice_context *s=call->choice;
 struct ssx3_game_services_owner *services=s->game->process->frontend->services;
 int present=0,e=ssx3_game_services_kind_access(services,1,&present);if(e){call->error=e;return;}
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow(services,&characters,&data);if(e){call->error=e;return;}
 unsigned selection=characters->active_selections[0];int32_t profile=-1;
 if(selection>=6||!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=3){call->error=ERANGE;return;}
 int32_t character=data->current_selections[selection].character;if(character<0||character>=10){call->error=ERANGE;return;}
 struct ssx3_character_settings *settings=&characters->profiles[profile][character];
 unsigned count=settings->result_enabled;if(count>SSX3_INBOX_CAPACITY){call->error=ERANGE;return;}
 for(unsigned i=0;i<count;i++)if(!(settings->challenge_flags&(UINT32_C(1)<<i)))++call->unread;
}
static int choice_mail_draw(struct choice_context *s,struct ssx3_renderer *renderer)
{
 if(s->kind!=5||(s->pause_variant!=1&&s->pause_variant!=2&&s->pause_variant!=4))return 0;
 struct choice_mail_call call={.choice=s};int error=0;
 if(!ssx3_renderer_source_call(renderer,choice_mail_source,&call,&error))return error?error:EIO;
 if(call.error)return call.error;if(!call.unread)return 0;
 float alpha=ssx3_native_original_add_f32(s->mail_alpha,s->mail_delta);
 enum ssx3_numeric_order upper=ssx3_native_original_compare_f32(alpha,1.0f);
 enum ssx3_numeric_order lower=ssx3_native_original_compare_f32(alpha,0.0f);
 if(upper==SSX3_NUM_GREATER||upper==SSX3_NUM_EQUAL){alpha=1.0f;s->mail_delta=-s->mail_delta;}
 else if(lower==SSX3_NUM_LESS||lower==SSX3_NUM_EQUAL){alpha=0.0f;s->mail_delta=-s->mail_delta;}
 s->mail_alpha=alpha;struct ssx3_ui_object *object=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("NewMail"));
 if(object)object->color[0]=alpha;return 0;
}
static void pause_tile(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 int32_t selector,unsigned col,unsigned row,float x,float y,float size,float alpha)
{
 float u=col*0.125f,v=row*0.25f;
 struct ssx3_ui_texture_element texture={.texture_selector=selector,
  .coordinate={v,u,u+0.125f,v+0.25f}};
 struct ssx3_ui_sprite sprite={0};
 ssx3_ui_sprite_construct(&sprite,(const float[3]){0});
 sprite.texture=&texture;
 struct ssx3_ui_object *o=&sprite.object;
 o->flags=(o->flags&~0x1f00u)|(12u<<8);
 o->parameters[0]=o->parameters[1]=size;o->color[0]=alpha;
 o->node_ops->draw(o,r,banks,x-size*0.5f,y-size*0.5f);
}
static void pause_draw(struct choice_context *s,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 int32_t atlas=ssx3_ui_pause_atlas(s->base.engine->textures);
 struct ssx3_ui_screen *screen=s->screen;
 struct ssx3_ui_object *node=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("Menu"));
 struct ssx3_ui_object *rail=ssx3_ui_graph_find(&screen->graph,0x064e4980);
 if(atlas<0||!node||!node->definition||node->definition->node_kind!=3||!rail||s->icon_dirty||
    !(rail->flags&node->flags&screen->root.flags&0x40u)||!s->pause_count||s->pause_count>8){
  ssx3_fe_ui_context_draw_screens(&s->base,r,banks);return;
 }
 struct ssx3_ui_menu *menu=(struct ssx3_ui_menu *)node;
 struct ssx3_ui_object *items[8],*icons[8],*item=menu->group.first;
 for(unsigned i=0;i<s->pause_count;i++,item=item->next){
  icons[i]=ssx3_ui_graph_find(&screen->graph,s->pause_group_ids[i]);
  if(!icons[i]||icons[i]->parent!=rail||!ssx3_ui_text_is(item)||
     item->command!=s->pause_commands[i]||item->command>=14){
   ssx3_fe_ui_context_draw_screens(&s->base,r,banks);return;
  }
  items[i]=item;
 }
 static const unsigned tile[14]={6,0,1,3,2,4,4,1,4,4,5,6,7,4};
 float margin=ssx3_fe_menu_margin(r);
 float move=ssx3_fe_menu_offset(screen->asset_id,rail->identifier,margin);
 float x=screen->root.position[0]+rail->position[0]+move+(margin>0.0f?0.0f:6.0f);
 float y=screen->root.position[1]+rail->position[1];
 uint32_t flags[8];
 for(unsigned i=0;i<s->pause_count;i++){
  flags[i]=icons[i]->flags;
  ssx3_ui_object_set_visible(icons[i],0);
 }
 ssx3_fe_ui_context_draw_screens(&s->base,r,banks);
 for(unsigned i=0;i<s->pause_count;i++)icons[i]->flags=flags[i];
 for(unsigned i=0;i<s->pause_count&&!ssx3_renderer_has_error(r);i++){
  struct ssx3_ui_object *o=items[i];
  if(!(flags[i]&o->flags&0x40u))continue;
  float alpha=s->allowed[o->command]?1.0f:0.48f;
  if(o->command==12&&s->mail_alpha>0.0f)alpha*=0.65f+0.35f*s->mail_alpha;
  pause_tile(r,banks,atlas,tile[o->command],o==menu->selected,
   x+icons[i]->position[0],y+icons[i]->position[1],ssx3_fe_pause_icon_size(margin),alpha);
 }
}
static void choice_draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct choice_context *s=(void *)base;int e=choice_mail_draw(s,renderer);if(e){if(!base->engine->native_error)base->engine->native_error=e;if(!renderer->native_error)renderer->native_error=e;return;}
 if(s->kind==5&&s->stage>=5&&s->screen)pause_draw(s,renderer,banks);
 else ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 if(!ssx3_renderer_has_error(renderer)&&s->game->state_service.state_block_214){int error=0;
  if(!ssx3_native_ui_controller_overlay_draw_engine(s->game->process,base->engine,renderer,banks,(uint32_t)s->game->state_service.state_block_214,&error)){
   if(!base->engine->native_error)base->engine->native_error=error?error:EIO;if(!renderer->native_error)renderer->native_error=error?error:EIO;}}
}
static const struct ssx3_ui_context_ops choice_ops={.activate=choice_activate,.activate_operation=choice_activate_operation,.transition=choice_transition,.apply_activation=choice_apply,
 .poll_deactivation=choice_poll,.deactivate=choice_deactivate,.close_screens=choice_close,.configure_node=choice_configure,
 .update_input=choice_input,.defer_menu_action=choice_defer_menu,.resume_menu_action=choice_resume_menu,.draw=choice_draw,.menu_query=choice_query,.menu_notify=choice_notify,
 .pause_allowed=ssx3_gameplay_context_pause_allowed};
int ssx3_gameplay_choice_is_context(const struct ssx3_ui_context *b){return b&&b->ops==&choice_ops;}
int ssx3_gameplay_choice_waits_for_frame(const struct ssx3_ui_context *base)
{
 if(!ssx3_gameplay_choice_is_context(base)||!base->input_pending)return 0;
 const struct choice_context *s=(const void *)base;
 return s->stop_boundary&&s->game->replay->timed_position==s->stop_boundary&&
  s->stop_boundary->domain&&s->stop_boundary->stop_requested&&!s->retiring&&!s->action_error;
}
static int register_choice(struct ssx3_native_gameplay_state *g,unsigned kind,struct ssx3_ui_context **out)
{
 if(!g||!g->constructed||!g->process||!g->process->callbacks||!g->ui||!out)return EINVAL;
 if(g->pause_frame.abort_stage)return EBUSY;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;*out=NULL;
 int e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;struct choice_context *s=calloc(1,sizeof *s);
 if(!s){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
 ssx3_fe_ui_context_construct((struct ssx3_fe_ui_context *)&s->base,g->ui);s->base.ops=&choice_ops;s->base.allocation_owner=&s->allocation;
 s->base.destroy_allocation=choice_destroy;s->game=g;s->kind=kind;s->base.state_flags=(uint16_t)((s->base.state_flags&0xc1ffu)|0x100u);
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_ordinary(g->ui,&s->base,0,0);
 if(status!=SSX3_UI_ENGINE_OK){ssx3_native_gameplay_viewport_release_child(g);free(s);return EIO;}*out=&s->base;return 0;
}
int ssx3_gameplay_choice_register(struct ssx3_native_gameplay_state *g,unsigned kind,struct ssx3_ui_context **out)
{if((kind<23||kind>28)&&kind!=38)return EINVAL;return register_choice(g,kind,out);}
int ssx3_gameplay_pause_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out)
{
 if(!g||!g->process)return EINVAL;struct ssx3_game_mode_selection *m=&g->process->game_mode.selection;
 if(!g->actor_registry||!g->actor_registry->script_loan)return ENODATA;
 if(g->process->game_mode.replay_active)return ENOTSUP;
 int active=ssx3_wscript_mission_has_active_challenge(g->actor_registry->script_loan);
 unsigned variant=active?2:!m->session&&m->category!=4?1:g->state_service.current==11?4:m->category==4?3:5;
 int e=register_choice(g,5,out);if(!e){struct choice_context *s=(void *)*out;
  static const unsigned one[6]={1,2,12,4,3,6},two[6]={1,7,12,4,3,8},three[7]={1,11,10,12,4,3,5},four[5]={1,12,4,3,5},five[5]={1,2,4,3,5};
  const unsigned *commands=variant==1?one:variant==2?two:variant==3?three:variant==4?four:five;s->pause_variant=variant;s->pause_count=variant>=4?5:variant==3?7:6;
  memcpy(s->pause_commands,commands,s->pause_count*sizeof *commands);g->process->hud.pause_menu_index=0;}return e;
}
int ssx3_gameplay_choice_retire_continue(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *base,
 struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->process||!g->process->callbacks||!base||!ssx3_gameplay_choice_is_context(base))return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;struct choice_context *s=(void *)base;if(s->game!=g)return EINVAL;
 if(!s->retiring){s->retiring=1;if(!s->retire_out.operation_error&&!s->retire_out.cleanup_error)s->retire_out.operation_error=s->action_error;}
 if(s->request_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_state_restart_request_abort_owned_continue(g,s,&child);
  pause_child(&s->retire_out,&child);if(!child.completed){*out=s->retire_out;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}s->request_pending=s->request_retained=0;}
 if(s->mode_start_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_game_mode_start_selected_owned_abort_continue(&g->process->game_mode,s,&child);
  pause_child(&s->retire_out,&child);if(!child.completed){*out=s->retire_out;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}s->mode_start_retained=0;}
 if(s->reset_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_cancel_course_reset_owned_continue(g->players,s,&child);
  pause_child(&s->retire_out,&child);if(!child.completed){*out=s->retire_out;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}s->reset_pending=s->reset_retained=0;}
 if(s->restart_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_course_restart_abort_owned_continue(g,s,&child);
  pause_child(&s->retire_out,&child);if(!child.completed){*out=s->retire_out;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}s->restart_pending=s->restart_retained=0;}
 ssx3_replay_timed_cancel_stop(g,&s->stop_boundary);
 if(s->replay_stop_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_stop_abort_continue(g->replay,g,s,&child);
  pause_child(&s->retire_out,&child);if(!child.completed){*out=s->retire_out;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}s->replay_stop_pending=s->replay_stop_retained=0;}
 *out=s->retire_out;struct ssx3_ui_engine *engine=base->engine;
 if(base->activation_pending||base->input_pending){
  if(g->pause_frame.sound)return EBUSY;if(!engine||engine->pending_primary!=base)return EINVAL;
  if(base->activation_pending)base->activation_pending=0;
  if(base->input_pending){s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;base->input_pending=0;}
  engine->pending_primary=NULL;
 }
 if(base->retirement_deactivate_pending)return EINVAL;
 int error=0;if(!choice_close(base,&error)){*out=s->retire_out;return error?error:EIO;}
 if(s->pda_owned){int e=ssx3_gameplay_pda_close(g);if(e)return e;s->pda_owned=0;}
 *out=s->retire_out;
 if(!ssx3_ui_context_retire(base)){*out=s->retire_out;return out->cleanup_error?out->cleanup_error:EBUSY;}
 if(engine&&engine->pending_primary==base)engine->pending_primary=NULL;out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_choice_retire(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *base)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_choice_retire_continue(g,base,&out);return out.completed&&out.operation_error?out.operation_error:e;}
static int pause_retire_child(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 struct ssx3_ui_context *target=g->pause_frame.retire_child;
 if(!target){*out=(struct ssx3_sound_cancel_outcome){.completed=1};return 0;}
 int e;
 if(ssx3_gameplay_world_map_is_context(target))e=ssx3_gameplay_world_map_abort_continue(target,out);
 else if(ssx3_gameplay_session_map_is_context(target))e=ssx3_gameplay_session_map_abort_continue(target,out);
 else if(ssx3_gameplay_pause_options_is_context(target))e=ssx3_gameplay_pause_options_retire_continue(target,out);
 else if(ssx3_gameplay_audio_menu_is_context(target))e=ssx3_gameplay_audio_menu_retire_continue(target,out);
 else if(ssx3_gameplay_choice_is_context(target))e=ssx3_gameplay_choice_retire_continue(g,target,out);
 else return EINVAL;
 if(out->completed)g->pause_frame.retire_child=NULL;return e;
}
int ssx3_gameplay_pause_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->process||!g->process->callbacks||!g->ui)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->pause_frame.abort_stage){g->pause_frame.abort_stage=1;
  g->pause_frame.cancel.operation_error=g->pause_frame.error?g->pause_frame.error:g->pause_frame.sound_cancel.operation_error?g->pause_frame.sound_cancel.operation_error:g->pause_frame.abort_error;
  if(!g->pause_frame.cancel.operation_error&&!g->pause_frame.sound_cancel.cleanup_error)g->pause_frame.cancel.operation_error=g->pause_frame.sound_error;}
 int e=0,waiting=0;struct ssx3_sound_cancel_outcome child={0};
 if(g->pause_frame.abort_stage==1){e=ssx3_gameplay_message_center_abort_continue(g,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}g->pause_frame.abort_stage=2;}
 if(g->pause_frame.abort_stage==2){child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_gameplay_profile_abort_continue(g,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}g->pause_frame.abort_stage=3;}
 if(g->pause_frame.abort_stage==3){child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_gameplay_challenge_ui_abort_continue(g,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}g->pause_frame.abort_stage=4;}
 if(g->pause_frame.abort_stage==4){
  for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)if(ssx3_gameplay_choice_is_context(c)){
   struct choice_context *s=(void *)c;if(s->game!=g)continue;
   if(s->request_retained){child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_gameplay_state_restart_request_abort_owned_continue(g,s,&child);
    pause_child(&s->retire_out,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}s->request_pending=s->request_retained=0;}
   if(s->mode_start_retained){child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_game_mode_start_selected_owned_abort_continue(&g->process->game_mode,s,&child);
    pause_child(&s->retire_out,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}s->mode_start_retained=0;}
   if(s->reset_retained){if(!g->players){e=ENODATA;goto pending;}
    child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_player_manager_cancel_course_reset_owned_continue(g->players,s,&child);
    pause_child(&s->retire_out,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}s->reset_pending=s->reset_retained=0;}
   if(s->restart_retained){child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_gameplay_course_restart_abort_owned_continue(g,s,&child);
    pause_child(&s->retire_out,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}s->restart_pending=s->restart_retained=0;}}
  g->pause_frame.abort_stage=5;
 }
 if(g->pause_frame.abort_stage==5){
  for(;;){
   if(!g->pause_frame.retire_child){struct ssx3_ui_context *c=g->ui->first_primary_context;
    if(!c||(!ssx3_gameplay_audio_menu_is_context(c)&&!ssx3_gameplay_pause_options_is_context(c)&&!ssx3_gameplay_session_map_is_context(c)&&!ssx3_gameplay_world_map_is_context(c)))break;
    g->pause_frame.retire_child=c;
   }
   child=(struct ssx3_sound_cancel_outcome){0};e=pause_retire_child(g,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}
  }
  g->pause_frame.abort_stage=6;
 }
 if(g->pause_frame.abort_stage==6){child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_gameplay_state_abort_pause_transition_continue(g,&child);
  pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}g->pause_frame.abort_stage=7;}
 if(g->pause_frame.abort_stage==7){child=(struct ssx3_sound_cancel_outcome){0};e=pause_sound_abort_continue(g,&child);
  pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}g->pause_frame.abort_stage=8;}
 if(g->pause_frame.abort_stage==8){
  for(;;){
   if(!g->pause_frame.retire_child){struct ssx3_ui_context *c=g->ui->first_primary_context;
    if(!c||(!ssx3_gameplay_choice_is_context(c)&&!ssx3_gameplay_audio_menu_is_context(c)))break;g->pause_frame.retire_child=c;}
   child=(struct ssx3_sound_cancel_outcome){0};e=pause_retire_child(g,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}
  }
  g->pause_frame.abort_stage=9;
 }
 if(g->pause_frame.abort_stage==9){
  if(g->pause_request_menu){struct ssx3_ui_context *c=ssx3_fe_audio_menu_ui(g->pause_request_menu);if(c->registered){e=EBUSY;goto pending;}
   child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_fe_audio_menu_close_continue(&g->pause_request_menu,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}}
  g->pause_frame.abort_stage=10;
 }
 if(g->pause_frame.abort_stage==10){
  if(g->pause_audio_menu){struct ssx3_ui_context *c=ssx3_fe_audio_menu_ui(g->pause_audio_menu);if(c->registered){e=EBUSY;goto pending;}
   child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_fe_audio_menu_close_continue(&g->pause_audio_menu,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}}
  g->pause_frame.abort_stage=11;
 }
 if(g->pause_frame.abort_stage==11){
  for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)if(ssx3_gameplay_choice_is_context(c)&&((struct choice_context *)c)->game==g){e=EBUSY;goto pending;}
  g->pause_frame.abort_stage=12;
 }
 if(g->pause_frame.abort_stage==12){
  if(!g->pause_frame.retire_child)g->pause_frame.retire_child=g->pause_frame.context;
  if(g->pause_frame.retire_child){child=(struct ssx3_sound_cancel_outcome){0};e=pause_retire_child(g,&child);pause_child(&g->pause_frame.cancel,&child);if(!child.completed){waiting=child.pending;goto pending;}}
  g->pause_frame.abort_stage=13;
 }
 if(g->pause_frame.abort_stage==13){if(g->pause_frame.stack_owned){e=pause_pop_stack(g);if(e)goto pending;}
  g->pause_restart_inflight=0;*out=g->pause_frame.cancel;out->completed=1;memset(&g->pause_frame,0,sizeof g->pause_frame);return out->cleanup_error;}
 e=EINVAL;
pending:
 *out=g->pause_frame.cancel;out->pending=waiting&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_gameplay_pause_abort(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_pause_abort_continue(g,&out);return out.completed&&out.operation_error?out.operation_error:e;}
