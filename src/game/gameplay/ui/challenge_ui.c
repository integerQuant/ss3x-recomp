#include "services/errors/diagnostics.h"
#include <stdio.h>
#include "gameplay/ui/challenge_ui.h"
#include "audio/process/sound_cancel_outcome.h"
#include "gameplay/ui/screen9.h"
#include "gameplay/session/owner.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/course/course_input.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_music.h"
#include "player/manager/manager.h"
#include "player/speech/metric_speech.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_player_special.h"
#include "replay/replay_owner.h"
#include "scripts/world/process.h"
#include "scripts/world/missions.h"
#include "gameplay/hud/notice.h"
#include "gameplay/views/process.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/input.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/update.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/text.h"
#include "frontend/ui/locale.h"
#include "services/game/game_services.h"
#include "frontend/mountain/map.h"
#include "rendering/renderer/renderer.h"
#include "services/process/process_callbacks.h"
#include "physics/air/recovery.h"
#include "player/state/reset.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>

struct challenge_screen {
 struct ssx3_ui_context base;struct ssx3_ui_context_owner allocation;
 struct ssx3_native_gameplay_state *game;struct ssx3_ui_screen *screen;
 int32_t id;unsigned viewport_resume,hud_inhibited,screen_stage,stack_owned,stack_kind,kind,action_stage;int action_error;uint32_t action;
 struct ssx3_ui_menu *pending_menu;struct ssx3_ui_object *pending_item,*pending_selected;
 unsigned pending_action;unsigned char pending_index,pending_window;
};
static const struct ssx3_ui_context_ops challenge_ops;
static const struct ssx3_ui_context_ops failure_ops;
/* The registry retains the actual published World Script. wscript_queue
 * owns the GameModule allocation; component callers may bind another real
 * Script through the same registry loan used by course entry and exit. */
static struct ssx3_wscript_process *challenge_script(struct ssx3_native_gameplay_state *g)
{return g&&g->actor_registry?g->actor_registry->script_loan:NULL;}
static int challenge_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct challenge_screen *s=(void *)((char *)owner - offsetof(struct challenge_screen,allocation));
 if(&s->base!=base)return 0;ssx3_ui_context_close(base);
 int e=ssx3_native_gameplay_viewport_release_child(s->game);if(e){struct ssx3_wscript_process *p=challenge_script(s->game);if(p&&!p->challenge_ui_abort_cleanup_error)p->challenge_ui_abort_cleanup_error=e;return 0;}free(s);return 1;
}
static int challenge_hud(struct challenge_screen *s,uint32_t action,int *error)
{
 struct ssx3_ui_context *h=ssx3_ui_context_find_identity(s->base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(!h)return 1;int32_t result=0;if(!h->ops||!h->ops->context_event){*error=ENOTSUP;return 0;}
 return h->ops->context_event(h,action,0,&result,error);
}
static int challenge_activate(struct ssx3_ui_context *base,int *error)
{
 struct challenge_screen *s=(void *)base;*error=0;
 if(!s->screen_stage){const float *initial=s->game->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;return 0;}
  enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&s->screen,base,ssx3_ui_name_id("63bc_start"),initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=st==SSX3_UI_ENGINE_NOT_FOUND?ENODATA:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
  s->screen_stage=1;}
 if(s->screen_stage==1){if(ssx3_ui_event_enqueue(&s->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}s->screen_stage=2;}
 if(s->screen_stage==2){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(s->game,&state);if(e){*error=e;return 0;}
  if(state){e=ssx3_native_gameplay_viewport_reset(s->game);if(e){*error=e;return 0;}s->viewport_resume=state==1||state==3;}s->screen_stage=3;}
 if(s->screen_stage==3){if(!challenge_hud(s,3,error))return 0;s->hud_inhibited=1;s->screen_stage=4;}
 /* BD840 assigns only these two actual named widget commands. */
 if(s->screen_stage==4){struct ssx3_ui_object *yes=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("yes"));
  struct ssx3_ui_object *no=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("no"));
  if(!yes||!no){*error=ENODATA;return 0;}yes->command=0;no->command=1;s->screen_stage=5;}
 return 1;
}
static int challenge_transition(struct ssx3_ui_context *b,int r,int *complete,int *error)
{
 /* BD720 returns false: the authored LUI CONTEXT_MODE3 action advances
  * the context. Its requested edge fills these two original text widgets. */
 struct challenge_screen *s=(void *)b;*complete=0;*error=0;if(!r)return 1;
 int present=0,e=ssx3_game_services_kind_access(s->game->process->frontend->services,10,&present);
 if(e||!present){*error=e?e:ENODATA;return 0;}
 const struct ssx3_frontend_map_catalog *catalog=&s->game->process->game_mode.map_catalog;
 int row=-1;for(int i=0;i<88;i++)if(catalog->descriptor_ids[i]==s->id){row=i;break;}
 if(row<0||!b->engine->locale||!b->engine->text_globals){*error=ENODATA;return 0;}
 const char *names[2]={"chalname","ObjText"};
 uint32_t keys[2]={catalog->descriptor_name[row],catalog->descriptor_detail[row]};
 for(unsigned i=0;i<2;i++){
  struct ssx3_ui_object *o=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id(names[i]));if(!o)continue;
  if(!o->definition||o->definition->node_kind!=7){*error=EINVAL;return 0;}
  struct ssx3_ui_locale_loan loan={0};if(!ssx3_ui_locale_lookup_loan(b->engine->locale,keys[i],&loan,error))return 0;
  int ok=1;if(loan.text){size_t n=0;while(loan.text[n])++n;
   ok=i?ssx3_ui_text_set_wrapped((void *)o,loan.text,n,&b->engine->text_globals->separator,error):
    ssx3_ui_text_set_wide((void *)o,loan.text,n,&b->engine->text_globals->separator,error);}
  ssx3_ui_locale_release_loan(&loan);if(!ok)return 0;
 }
 return 1;
}
static int challenge_apply(struct ssx3_ui_context *b,int active,int *error)
{(void)active;return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static int challenge_poll(struct ssx3_ui_context *b,int *complete,int *error)
{(void)b;*complete=0;*error=0;return 1;}
static void challenge_deactivate(struct ssx3_ui_context *b,int value){(void)b;(void)value;}
/* Failure retirement follows A0450 on this context's actual stack entry. */
static int challenge_release_stack(struct challenge_screen *s)
{
 if(!s->stack_owned)return 0;struct ssx3_game_view_process *camera=&s->game->process->camera;
 if(camera->frame_stack_index<=0||camera->frame_stack_index>=8||camera->frame_stack[camera->frame_stack_index]!=(int32_t)s->stack_kind)return EBUSY;
 int32_t prior=camera->frame_stack[camera->frame_stack_index-1];if(prior<0||prior>=13)return ERANGE;
 --camera->frame_stack_index;camera->frame_flags=camera->frame_flag_table[prior];s->stack_owned=0;
 struct ssx3_wscript_process *p=challenge_script(s->game);if(!p)return ENODATA;
 if(s->stack_kind==3)p->challenge_ui_stack_pending=0;else if(s->stack_kind==2)s->game->pause_frame.stack_owned=0;return 0;
}
static int challenge_close_screens(struct ssx3_ui_context *base,int *error)
{
 struct challenge_screen *s=(void *)base;*error=0;
 if(s->viewport_resume){int e=ssx3_native_gameplay_viewport_enable(s->game);if(e){*error=e;return 0;}s->viewport_resume=0;}
 if(s->hud_inhibited){if(!challenge_hud(s,4,error))return 0;s->hud_inhibited=0;}
 int e=challenge_release_stack(s);if(e){*error=e;return 0;}
 if(s->pending_menu){
  if(ssx3_native_gameplay_course_input_operation_active(s->game)){*error=EBUSY;return 0;}
  s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;base->input_pending=0;
  if(base->engine->pending_primary==base)base->engine->pending_primary=NULL;
 }
 ssx3_ui_context_close_screens(base);s->screen=NULL;s->screen_stage=0;return 1;
}
static int challenge_query(struct ssx3_ui_context *b,struct ssx3_ui_object *item,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)item;(void)index;*error=0;*answer=code==6?0x101:0;return 1;}
static int challenge_notify(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t event,int *error)
{
 struct challenge_screen *s=(void *)base;struct ssx3_native_gameplay_state *g=s->game;*error=0;
 if(!item||(event!=5&&event!=6))return 1;
 struct ssx3_wscript_process *p=challenge_script(g);
 if(!p||!g->players||!g->replay||!g->process||!g->process->frontend){*error=ENODATA;return 0;}
 if(s->action_error){*error=s->action_error;return 0;}
 if(!s->action_stage){
  if(p->challenge_ui_error){*error=p->challenge_ui_error;return 0;}
  int active=ssx3_wscript_mission_has_active_challenge(p);
  s->action=event==6?3u:item->command?2u:active?1u:0u;
  if(s->action==0||s->action>=2)p->mission_selector=s->id;
  s->action_stage=1;
  ssx3_diagnostic("challenge id=%d action=%u active=%d replay=%d physics=%u",s->id,s->action,active,g->replay->state,g->schedule.active?90u:60u);
  if(g->players->trace_race)fprintf(stderr,"RACE_CHALLENGE id=%d action=%u active=%d replay=%d tick=%u\n",s->id,s->action,active,g->replay->state,g->players->tick);
 }
 int e=0;
 if(s->action_stage==1){e=ssx3_native_gameplay_course_input_stop_mode(g);if(e)goto failed;s->action_stage=2;}
 if(s->action_stage==2){if(s->action>=2){e=ssx3_native_gameplay_course_input_stop_recording(g);if(e)goto failed;}s->action_stage=3;}
 if(s->action_stage==3){e=ssx3_native_replay_reset_challenge_recording(g);if(e)goto failed;s->action_stage=4;}
 if(s->action_stage==4){if(s->action){e=ssx3_native_replay_start_recording(g->replay);if(e)goto failed;}s->action_stage=5;}
 if(s->action_stage==5){if(s->action>=2){int32_t index=p->selected_player;
   if(index<0||index>=g->players->player_count||index>=6||!g->players->players[index]){e=ERANGE;goto failed;}
   struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)goto failed;
   e=ssx3_player_challenge_recovery(g->players->players[index],&reset);if(e)goto failed;
  }s->action_stage=6;}
 if(s->action_stage==6){p->frame_transition=s->action==0?1:s->action==1?2:3;p->frame_transition_subject=p->mission_selector;
  if(s->action>=2)p->mission_selector=-1;s->action_stage=7;}
 if(s->action_stage==7){if(s->action!=3)g->process->hud.screen_selection=3;
  e=challenge_release_stack(s);if(e)goto failed;if(s->action==3)g->process->hud.screen_selection=3;s->action_stage=8;}
 if(s->action_stage==8){if(s->action<2){
   if(!g->process->frontend->audio||!g->process->frontend->audio->owner){e=ENODATA;goto failed;}
   g->process->frontend->audio->owner->challenge_music_flag=1;
  }s->action_stage=0;}
 return 1;
failed:
 if(e!=EBUSY||!ssx3_native_gameplay_course_input_operation_pending(g)){
  s->action_error=e;
  ssx3_diagnostic("challenge id=%d action=%u stage=%u error=%d",s->id,s->action,s->action_stage,e);
 }
 *error=e;return 0;
}
static int challenge_command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t c)
{(void)b;(void)s;(void)c;return 0;}
static int challenge_register(struct ssx3_native_gameplay_state *g,unsigned kind,struct challenge_screen **out)
{
 struct ssx3_wscript_process *p=challenge_script(g);if(!p||!out||!g->ui)return ENODATA;
 if(p->challenge_messages.read<0||p->challenge_messages.read>=16||p->challenge_messages.write<0||p->challenge_messages.write>=16)return ERANGE;
 if(kind==30&&p->challenge_messages.read==p->challenge_messages.write)return ENODATA;
 int e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;
 struct challenge_screen *s=calloc(1,sizeof *s);if(!s){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
 ssx3_fe_ui_context_construct((struct ssx3_fe_ui_context *)&s->base,g->ui);s->game=g;s->kind=kind;s->base.ops=kind==29?&challenge_ops:&failure_ops;
 s->base.allocation_owner=&s->allocation;s->base.destroy_allocation=challenge_destroy;
 int queued=p->challenge_messages.read!=p->challenge_messages.write;unsigned slot=(unsigned)p->challenge_messages.read;
 s->id=queued?p->challenge_messages.entries[slot].id:p->mission_selector;
 s->base.state_flags=(uint16_t)((s->base.state_flags&0xc1ffu)|0x100u);
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_ordinary(g->ui,&s->base,0,0);
 if(status!=SSX3_UI_ENGINE_OK){ssx3_native_gameplay_viewport_release_child(g);free(s);return EIO;}
 if(queued)p->challenge_messages.read=(int32_t)((slot+1)&15);
 ssx3_diagnostic("challenge screen=%u id=%d player=%d",kind,s->id,p->selected_player);
 if(g->players&&g->players->trace_race)fprintf(stderr,"RACE_PROMPT screen=%u id=%d tick=%u\n",kind,s->id,g->players->tick);
 *out=s;return 0;
}
int ssx3_gameplay_challenge_ui_open_pause(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out)
{
 if(!g||!g->process||!out||!g->pause_frame.stack_owned)return EINVAL;
 struct ssx3_game_view_process *camera=&g->process->camera;
 if(camera->frame_stack_index<=0||camera->frame_stack_index>=8||camera->frame_stack[camera->frame_stack_index]!=2)return EBUSY;
 struct challenge_screen *s=NULL;int e=challenge_register(g,29,&s);if(e)return e;
 s->stack_owned=1;s->stack_kind=2;*out=&s->base;return 0;
}
static int failure_configure(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 (void)base;if(!object||!error)return 0;*error=0;
 if(object->identifier==ssx3_ui_name_id("yes"))object->command=0;
 else if(object->identifier==ssx3_ui_name_id("no"))object->command=1;
 else if(object->identifier==ssx3_ui_name_id("info"))object->command=2;
 return 1;
}
static int failure_activate(struct ssx3_ui_context *base,int *error)
{
 struct challenge_screen *s=(void *)base;*error=0;base->identity=(int32_t)ssx3_ui_name_id("90bc_fail");
 if(!s->screen_stage){const float *initial=s->game->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;return 0;}
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&s->screen,base,(uint32_t)base->identity,initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOT_FOUND?ENODATA:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}s->screen_stage=1;}
 if(s->screen_stage==1){if(ssx3_ui_event_enqueue(&s->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}s->screen_stage=2;}
 if(s->screen_stage==2){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(s->game,&state);if(e){*error=e;return 0;}
  if(state){e=ssx3_native_gameplay_viewport_reset(s->game);if(e){*error=e;return 0;}s->viewport_resume=state==1||state==3;}s->screen_stage=3;}
 if(s->screen_stage==3){if(!challenge_hud(s,3,error))return 0;s->hud_inhibited=1;s->screen_stage=4;}
 return 1;
}
static int failure_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;*complete=0;*error=0;return 1;}
static int failure_action(struct challenge_screen *s,int retry)
{
 struct ssx3_native_gameplay_state *g=s->game;struct ssx3_wscript_process *p=challenge_script(g);
 if(!p||!g->players||!g->replay)return ENODATA;
 int e=0;
 if(s->action_stage==1){e=ssx3_native_gameplay_course_input_stop_mode(g);if(e)return e;s->action_stage=2;}
 if(s->action_stage==2){if(!retry){e=ssx3_native_gameplay_course_input_stop_recording(g);if(e)return e;}s->action_stage=3;}
 if(s->action_stage==3){e=ssx3_native_replay_reset_challenge_recording(g);if(e)return e;s->action_stage=4;}
 if(s->action_stage==4){e=ssx3_native_replay_start_recording(g->replay);if(e)return e;s->action_stage=5;}
 if(s->action_stage==5){if(!retry){
   int32_t index=p->selected_player;if(index<0||index>=g->players->player_count||index>=6||!g->players->players[index])return ERANGE;
   struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(g->players,&reset);if(e)return e;
   e=ssx3_player_challenge_recovery(g->players->players[index],&reset);if(e)return e;
  }s->action_stage=6;}
 if(s->action_stage==6){p->frame_transition=retry?2:3;p->frame_transition_subject=p->mission_selector;if(!retry)p->mission_selector=-1;s->action_stage=7;}
 if(s->action_stage==7){if(ssx3_ui_engine_request_close_primary(g->ui,1)!=SSX3_UI_ENGINE_OK)return EINVAL;s->action_stage=8;}
 if(s->action_stage==8){e=challenge_release_stack(s);if(e)return e;s->action_stage=9;}
 if(s->action_stage==9){if(retry){if(!g->process->frontend->audio||!g->process->frontend->audio->owner)return ENODATA;
   g->process->frontend->audio->owner->challenge_music_flag=1;}s->action_stage=10;}
 return 0;
}
static int failure_notify(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t event,int *error)
{
 struct challenge_screen *s=(void *)base;*error=0;if(!item||(event!=5&&event!=6))return 1;
 if(s->action_error){*error=s->action_error;return 0;}
 struct ssx3_wscript_process *p=challenge_script(s->game);if(!p){*error=ENODATA;return 0;}
 if(event==5&&item->command==2){
  if(s->action_stage){*error=EBUSY;return 0;}
  struct challenge_screen *prompt=NULL;int e=challenge_register(s->game,29,&prompt);if(e){*error=e;return 0;}
  prompt->stack_owned=s->stack_owned;prompt->stack_kind=s->stack_kind;s->stack_owned=0;return 1;
 }
 int retry=event==5&&item->command==0;
 if(!s->action_stage){
  if(event==6){const struct ssx3_ui_action *action=s->screen?ssx3_ui_action_by_id(&s->screen->actions,ssx3_ui_name_id("TransitionOut")):NULL;
   if(action&&ssx3_ui_event_enqueue(&s->screen->events,action->number,1)!=SSX3_UI_ACTION_OK){s->action_error=ENOMEM;*error=ENOMEM;return 0;}}
  s->action=retry?0:1;if(retry)p->mission_selector=s->id;s->action_stage=1;}
 else if(s->action!=(retry?0u:1u)){*error=EBUSY;return 0;}
 int e=failure_action(s,retry);if(e){if(e!=EBUSY||!ssx3_native_gameplay_course_input_operation_pending(s->game))s->action_error=e;*error=e;return 0;}return 1;
}
static int challenge_defer_menu(struct ssx3_ui_context *base,struct ssx3_ui_menu *menu,struct ssx3_ui_object *item,unsigned action,int *error)
{
 struct challenge_screen *s=(void *)base;
 if(action>1||s->action_stage!=1||s->action_error||base->input_pending||s->pending_menu||!menu||!menu->selected||!item||
    !ssx3_native_gameplay_course_input_operation_pending(s->game))return 0;
 s->pending_menu=menu;s->pending_item=item;s->pending_selected=menu->selected;s->pending_action=action;
 s->pending_index=menu->selected_index;s->pending_window=menu->window_start;base->input_pending=1;*error=0;return 1;
}
static int challenge_resume_menu(struct ssx3_ui_context *base,int *complete,int *error)
{
 struct challenge_screen *s=(void *)base;*complete=0;*error=0;
 if(!s->pending_menu){*error=EINVAL;return 0;}
 struct ssx3_ui_menu *menu=s->pending_menu;
 if(menu->selected!=s->pending_selected||menu->selected_index!=s->pending_index||menu->window_start!=s->pending_window||s->pending_index<s->pending_window){*error=EBUSY;return 0;}
 struct ssx3_ui_object *item=menu->group.first;
 for(unsigned n=s->pending_index-s->pending_window;n&&item;n--)item=item->next;
 if(item!=s->pending_item){*error=EBUSY;return 0;}
 if(!ssx3_ui_menu_action(menu,s->pending_action,error)){
  if(*error==EBUSY&&s->action_stage==1&&!s->action_error&&ssx3_native_gameplay_course_input_operation_pending(s->game)){*error=0;return 1;}
  return 0;
 }
 s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;*complete=1;return 1;
}
static const struct ssx3_ui_context_ops failure_ops={.pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=failure_activate,.transition=failure_transition,
 .apply_activation=challenge_apply,.poll_deactivation=challenge_poll,.deactivate=challenge_deactivate,
 .close_screens=challenge_close_screens,.update_input=ssx3_native_ui_input_fe_update,
 .defer_menu_action=challenge_defer_menu,.resume_menu_action=challenge_resume_menu,
 .menu_query=challenge_query,.menu_notify=failure_notify,.configure_node=failure_configure,.handle_command=challenge_command,.draw=ssx3_fe_ui_context_draw_screens};
static const struct ssx3_ui_context_ops challenge_ops={.pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=challenge_activate,.transition=challenge_transition,
 .apply_activation=challenge_apply,.poll_deactivation=challenge_poll,.deactivate=challenge_deactivate,
 .close_screens=challenge_close_screens,.update_input=ssx3_native_ui_input_fe_update,
 .defer_menu_action=challenge_defer_menu,.resume_menu_action=challenge_resume_menu,
 .menu_query=challenge_query,.menu_notify=challenge_notify,.handle_command=challenge_command,.draw=ssx3_fe_ui_context_draw_screens};
/* CBE60's actual queued request8 selects C4BE0(29), whose constructor
 * BD7B0 consumes the first message. The real UI actor later opens the LUI. */
int ssx3_gameplay_challenge_ui_tick(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->ui||!g->players)return EINVAL;
 if(!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_wscript_process *p=challenge_script(g);if(!p)return ENODATA;if(p->challenge_ui_abort_active)return EBUSY;if(p->challenge_ui_error)return p->challenge_ui_error;
 if(!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return ENODATA;
 struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;
 if(p->challenge_ui_stage==1){
  int e=ssx3_sound_challenge_prompt(sound,p);
  if(e){if(e!=EBUSY||sound->challenge_prompt.error)p->challenge_ui_error=e;return e;}
  p->challenge_ui_stage=0;return 0;
 }
 int e=0;
 if(!p->challenge_ui_stage){
  int modal=0;e=ssx3_native_gameplay_menu_modal_active(g,&modal);if(e)return e;if(modal)return 0;
  if(p->challenge_messages.read==p->challenge_messages.write)return 0;
  unsigned slot=(unsigned)p->challenge_messages.read;if(slot>=16)return ERANGE;
  int32_t request=p->challenge_messages.entries[slot].request;
  if(request==8){
   struct ssx3_game_view_process *camera=&g->process->camera;if(camera->frame_stack_index<0||camera->frame_stack_index>=7)return ERANGE;
   struct challenge_screen *s=NULL;e=challenge_register(g,29,&s);if(e){p->challenge_ui_error=e;return e;}
   ++camera->frame_stack_index;camera->frame_stack[camera->frame_stack_index]=3;camera->frame_flags=camera->frame_flag_table[3];s->stack_owned=1;s->stack_kind=3;p->challenge_ui_stack_pending=1;
   p->challenge_ui_stage=1;return ssx3_gameplay_challenge_ui_tick(g);
  }
  if(request!=9)return 0;
  p->challenge_ui_id=p->challenge_messages.entries[slot].id;p->challenge_ui_selection=p->challenge_messages.entries[slot].selection;p->challenge_ui_stage=2;
 }
 if(p->challenge_ui_stage==2){
  e=ssx3_wscript_challenge_failure_request(p,p->challenge_ui_id,p->challenge_ui_selection);
  if(e){if(e!=EBUSY||p->challenge_failure.error)p->challenge_ui_error=e;return e;}
  p->challenge_ui_stage=3;
 }
 if(p->challenge_ui_stage==3){
  if(ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("90bc_fail"))){
   if(p->challenge_messages.read<0||p->challenge_messages.read>=16||p->challenge_messages.read==p->challenge_messages.write){p->challenge_ui_error=ENODATA;return ENODATA;}
   p->challenge_messages.read=(p->challenge_messages.read+1)&15;p->challenge_ui_stage=0;return 0;
  }
  struct ssx3_game_view_process *camera=&g->process->camera;
  if(camera->frame_stack_index<0||camera->frame_stack_index>=7){p->challenge_ui_error=ERANGE;return ERANGE;}
  struct challenge_screen *s=NULL;e=challenge_register(g,30,&s);if(e){p->challenge_ui_error=e;return e;}
  ++camera->frame_stack_index;camera->frame_stack[camera->frame_stack_index]=3;camera->frame_flags=camera->frame_flag_table[3];s->stack_owned=1;s->stack_kind=3;p->challenge_ui_stack_pending=1;p->challenge_ui_stage=4;
 }
 if(p->challenge_ui_stage==4){
  if(!g->ui->input){p->challenge_ui_error=ENODATA;return ENODATA;}
  enum ssx3_native_ui_update_status status=ssx3_native_ui_engine_update(g->ui,g->ui->input,&e);
  if(status!=SSX3_NATIVE_UI_UPDATE_OK){p->challenge_ui_error=e?e:EIO;return p->challenge_ui_error;}
  p->challenge_ui_stage=0;return 0;
 }
 p->challenge_ui_error=EINVAL;return EINVAL;
}

int ssx3_gameplay_challenge_ui_is_context(const struct ssx3_ui_context *c)
{return c&&(c->ops==&challenge_ops||c->ops==&failure_ops);}

/* Retire a retained prompt after a failed CBE60 continuation, joining the
 * actual UI child before releasing its original viewport and stack owners. */
static int challenge_ui_abort_wait(struct ssx3_wscript_process *p,struct ssx3_sound_cancel_outcome *out,int error,int cleanup)
{
 if(cleanup&&error!=EBUSY&&error!=EAGAIN&&error&&!p->challenge_ui_abort_cleanup_error)p->challenge_ui_abort_cleanup_error=error;
 out->operation_error=p->challenge_ui_abort_operation_error;out->cleanup_error=p->challenge_ui_abort_cleanup_error;
 return error?error:EBUSY;
}
int ssx3_gameplay_challenge_ui_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->ui||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_wscript_process *p=challenge_script(g);if(!p)return ENODATA;
 if(!p->challenge_ui_abort_active&&!p->challenge_ui_error&&!p->challenge_ui_stage){int found=0;
  for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)if(ssx3_gameplay_challenge_ui_is_context(c)){found=1;break;}
  if(!found){out->completed=1;return 0;}}
 if(ssx3_native_gameplay_course_input_operation_active(g)){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_gameplay_course_input_abort_continue(g,&child);
  if(!p->challenge_ui_abort_operation_error)p->challenge_ui_abort_operation_error=child.operation_error;
  if(!p->challenge_ui_abort_cleanup_error)p->challenge_ui_abort_cleanup_error=child.cleanup_error;
  if(!child.completed)return challenge_ui_abort_wait(p,out,e,0);}
 p->challenge_ui_abort_active=1;
 if(p->challenge_ui_error&&!p->challenge_ui_abort_operation_error)p->challenge_ui_abort_operation_error=p->challenge_ui_error;
 if(p->frame_transition_stage||p->mission_frame.active||p->vm_continuation)return challenge_ui_abort_wait(p,out,EBUSY,0);
 if(p->challenge_ui_stage==1){
  if(!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return challenge_ui_abort_wait(p,out,ENODATA,1);
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_challenge_prompt_abort_continue(g->process->frontend->audio->owner,p,&child);
  if(child.operation_error&&!p->challenge_ui_abort_operation_error)p->challenge_ui_abort_operation_error=child.operation_error;
  if(child.cleanup_error&&!p->challenge_ui_abort_cleanup_error)p->challenge_ui_abort_cleanup_error=child.cleanup_error;
  if(!child.completed)return challenge_ui_abort_wait(p,out,e,0);
 }
 if(p->challenge_failure.stage){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_wscript_challenge_failure_abort_continue(p,&child);
  if(child.operation_error&&!p->challenge_ui_abort_operation_error)p->challenge_ui_abort_operation_error=child.operation_error;
  if(child.cleanup_error&&!p->challenge_ui_abort_cleanup_error)p->challenge_ui_abort_cleanup_error=child.cleanup_error;
  if(!child.completed)return challenge_ui_abort_wait(p,out,e,0);
 }
 p->challenge_ui_stage=0;
 for(;;){struct ssx3_ui_context *c=p->challenge_ui_abort_context;
  if(!c){c=g->ui->first_primary_context;while(c&&!ssx3_gameplay_challenge_ui_is_context(c))c=c->next;if(!c)break;p->challenge_ui_abort_context=c;}
  int native=0;if(c->ops&&c->ops->close_screens&&!c->ops->close_screens(c,&native))return challenge_ui_abort_wait(p,out,native,1);
  if(native&&!p->challenge_ui_abort_cleanup_error)p->challenge_ui_abort_cleanup_error=native;
  if(!ssx3_ui_context_retire(c))return challenge_ui_abort_wait(p,out,p->challenge_ui_abort_cleanup_error?p->challenge_ui_abort_cleanup_error:EBUSY,0);p->challenge_ui_abort_context=NULL;
 }
 if(p->challenge_ui_stack_pending)return challenge_ui_abort_wait(p,out,EBUSY,0);
 out->completed=1;out->operation_error=p->challenge_ui_abort_operation_error;out->cleanup_error=p->challenge_ui_abort_cleanup_error;
 p->frame_transition=0;p->frame_transition_subject=-1;p->challenge_ui_error=0;
 p->challenge_ui_abort_active=0;p->challenge_ui_abort_operation_error=p->challenge_ui_abort_cleanup_error=0;return out->cleanup_error;
}
int ssx3_gameplay_challenge_ui_abort(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome result={0};int e=ssx3_gameplay_challenge_ui_abort_continue(g,&result);
 return result.completed?(result.operation_error?result.operation_error:result.cleanup_error):e;
}
