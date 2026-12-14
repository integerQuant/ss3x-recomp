#include "gameplay/gameplay_replay_ui.h"
#include "audio/sound_cancel_outcome.h"
#include "gameplay/gameplay_replay_save.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_screen9.h"
#include "gameplay/gameplay_viewport_effect.h"
#include "services/game_process_context.h"
#include "frontend/first_state_owner.h"
#include "gameplay/game_view_process.h"
#include "services/game_services.h"
#include "gameplay/gameplay_state_transition.h"
#include "services/game_loop.h"
#include "frontend/loading_pre_frontend.h"
#include "services/startup_states.h"
#include "services/game_configuration.h"
#include "replay/replay_owner.h"
#include "replay/replay_timed_state.h"
#include "replay/player_domain_timing.h"
#include "services/process_callbacks.h"
#include "replay/replay_timeline.h"
#include "frontend/fe_ui_context.h"
#include "frontend/ui_context_registration.h"
#include "frontend/ui_context_lookup.h"
#include "frontend/ui_input.h"
#include "frontend/ui_engine.h"
#include "frontend/ui_graph.h"
#include "frontend/ui_menu.h"
#include "frontend/ui_text.h"
#include "frontend/ui_controller_overlay.h"
#include "rendering/renderer.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

struct replay_context {
 struct ssx3_ui_context base;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_context *save_child;
 int32_t panel,slide,lower,upper,stack_depth;
 unsigned popup,timeline,from_file,viewport_resume,hud_inhibited,stack_owned;
 unsigned activation_stage,input_stage,pending_kind,tick_stage,exit_stage,close_stage,waiting,stop_pending,stop_retained;
 int error,retire_error;struct ssx3_sound_cancel_outcome cancellation;
};
static const struct ssx3_ui_context_ops replay_ops;
static struct ssx3_ui_object *replay_node(struct replay_context *s,const char *name)
{return s->screen?ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id(name)):NULL;}
static void replay_visible(struct replay_context *s,const char *name,int visible)
{struct ssx3_ui_object *o=replay_node(s,name);if(o)ssx3_ui_object_set_visible(o,visible);}
static int replay_sound(struct replay_context *s,unsigned id,int *error)
{
 if(!s->base.engine->sound)return 1;if(!s->base.engine->sound->play){*error=ENOTSUP;return 0;}
 return s->base.engine->sound->play(s->base.engine->sound,id,error);
}
static int replay_action(struct ssx3_native_ui_input *input,unsigned action,int *active,int *error)
{if(ssx3_native_ui_input_action(input,(uint8_t)action,active))return 1;*error=EIO;return 0;}
static int replay_stack_pop(struct replay_context *s)
{
 if(!s->stack_owned)return 0;
 struct ssx3_game_view_process *p=&s->game->process->camera;
 if(p->frame_stack_index<=0||p->frame_stack_index>=8)return EINVAL;
 if(p->frame_stack_index!=s->stack_depth||p->frame_stack[p->frame_stack_index]!=2)return EBUSY;
 int32_t next=p->frame_stack[p->frame_stack_index-1];if(next<0||next>=13)return ERANGE;
 --p->frame_stack_index;p->frame_flags=p->frame_flag_table[next];s->stack_owned=0;s->stack_depth=0;return 0;
}
static int replay_stack_push(struct replay_context *s)
{
 struct ssx3_game_view_process *p=&s->game->process->camera;
 if(s->stack_owned||p->frame_stack_index<0||p->frame_stack_index>=7)return EBUSY;
 ++p->frame_stack_index;p->frame_stack[p->frame_stack_index]=2;p->frame_flags=p->frame_flag_table[2];s->stack_depth=p->frame_stack_index;s->stack_owned=1;return 0;
}
static int replay_hud(struct replay_context *s,unsigned event,int *error)
{
 struct ssx3_ui_context *h=ssx3_ui_context_find_identity(s->base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(!h)return 1;if(!h->ops||!h->ops->context_event){*error=ENOTSUP;return 0;}
 int32_t result=0;return h->ops->context_event(h,event,0,&result,error);
}
static int replay_camera_label(struct replay_context *s,int *error)
{
 static const char *const names[]={"-  Web-cam","-  Manual-cam","-  Near-cam","-  Mid-cam","-  Far-cam","-  2:00","-  10:00","-  4:00","-  8:00"};
 struct ssx3_ui_object *node=replay_node(s,"camera");if(!node)return 1;
 if(!node->definition||node->definition->node_kind!=7||!s->base.engine->text_globals){*error=EINVAL;return 0;}
 uint32_t index=s->game->replay->reset_614;char extra[32];const char *text;
 if(index<sizeof names/sizeof *names)text=names[index];else{snprintf(extra,sizeof extra,"%d",(int32_t)(index+1u));text=extra;}
 uint16_t wide[64];size_t length=strlen(text);if(length>=sizeof wide/sizeof *wide){*error=EOVERFLOW;return 0;}
 for(size_t i=0;i<=length;i++)wide[i]=(unsigned char)text[i];
 return ssx3_ui_text_set_wide((struct ssx3_ui_text *)node,wide,length,&s->base.engine->text_globals->separator,error);
}
static int replay_progress(struct replay_context *s)
{
 struct ssx3_ui_object *node=replay_node(s,"percentcomplete");if(!node)return 0;
 struct ssx3_native_replay *r=s->game->replay;int32_t cursor,end;memcpy(&cursor,&r->reset_480,4);memcpy(&end,&r->reset_3c8,4);
 float fraction=end>0?ssx3_native_original_div_f32(ssx3_native_original_i32_f32(cursor),ssx3_native_original_i32_f32(end)):0.0f;
 node->position[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(fraction,315.0f),170.0f));return 0;
}
static int replay_configure(struct ssx3_ui_context *base,struct ssx3_ui_object *node,int *error)
{
 struct replay_context *s=(void *)base;*error=0;
 if(node->identifier==ssx3_ui_name_id("option_savereplay")){
  node->command=0;
  if(s->game->replay->input_gate_601){if(!ssx3_ui_node_set_active(node,0,error))return 0;ssx3_ui_object_set_visible(node,0);}
 }else if(node->identifier==ssx3_ui_name_id("option_exitreplay"))node->command=1;
 else if(node->identifier==ssx3_ui_name_id("option_continue"))node->command=2;
 return 1;
}
static int replay_activate(struct ssx3_ui_context *base,int *error)
{
 struct replay_context *s=(void *)base;struct ssx3_native_gameplay_state *g=s->game;*error=0;
 if(s->error){*error=s->error;return 0;}
 if(s->close_stage&&s->close_stage!=7){*error=EBUSY;return 0;}
 if(s->close_stage==7){int prior=s->cancellation.operation_error?s->cancellation.operation_error:s->cancellation.cleanup_error;if(prior){*error=prior;return 0;}s->close_stage=0;s->cancellation=(struct ssx3_sound_cancel_outcome){0};}
 if(!s->activation_stage)s->activation_stage=1;
 if(s->activation_stage==1){
  if(!g->process->frontend||!g->process->frontend->ui_object_initial){*error=ENODATA;goto fail;}
  base->identity=(int32_t)ssx3_ui_name_id("64replay");
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&s->screen,base,(uint32_t)base->identity,g->process->frontend->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENODATA;goto fail;}
  if(ssx3_ui_event_enqueue(&s->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto fail;}
  s->activation_stage=2;
 }
 if(s->activation_stage==2){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(g,&state);if(e){*error=e;goto fail;}
  if(state){e=ssx3_native_gameplay_viewport_reset(g);if(e){*error=e;goto fail;}s->viewport_resume=state==1||state==3;}s->activation_stage=3;}
 if(s->activation_stage==3){if(!replay_hud(s,3,error))goto fail;s->hud_inhibited=1;s->activation_stage=4;}
 if(s->activation_stage==4){
  s->popup=s->timeline=0;replay_visible(s,"ReplayMenuPopup",0);replay_visible(s,"showhelp",0);
  replay_visible(s,"hidetimeline",1);replay_visible(s,"showtimeline",0);s->panel=s->lower=245;s->upper=480;s->slide=0;
  if(!replay_camera_label(s,error))goto fail;s->from_file=g->replay->input_gate_601!=0;
  struct ssx3_ui_object *menu=replay_node(s,"ReplayMenu");
  if(!menu||!menu->definition||menu->definition->node_kind!=3){*error=ENODATA;goto fail;}
  ((struct ssx3_ui_menu *)menu)->menu_flags|=8u;
  if(s->from_file){if(!ssx3_ui_menu_select_index((void *)menu,2,error))goto fail;struct ssx3_ui_object *save=replay_node(s,"option_savereplay");
   if(save){ssx3_ui_object_set_visible(save,0);if(!ssx3_ui_node_set_active(save,0,error))goto fail;}}
  struct ssx3_game_configuration *config=NULL;
  if(!ssx3_game_services_configuration(g->process->frontend->services,&config,error))goto fail;
  static const char *const icons[3][4]={{"xboxr","xboxl","xboxrtst","xboxltst"},{"xboxrFR","xboxlFR","xboxrtstFR","xboxltstFR"},{"xboxrSP","xboxlSP","xboxrtstSP","xboxltstSP"}};
  unsigned language=(config->current.flags>>22)&7u;unsigned row=language==1?1u:language==3?2u:0u;
  if(language<4)for(unsigned i=0;i<4;i++)replay_visible(s,icons[row][i],1);
  s->activation_stage=5;
 }
 if(s->activation_stage==5)s->activation_stage=6;
 return 1;
fail:s->error=*error?*error:EIO;return 0;
}
static int replay_tick(struct replay_context *s,int *error)
{
 if(!s->tick_stage){uint32_t bits=(uint32_t)s->panel+(uint32_t)s->slide;memcpy(&s->panel,&bits,4);
  if(s->panel<=s->lower){s->panel=s->lower;s->slide=0;}else if(s->panel>=s->upper){s->panel=s->upper;s->slide=0;}
  replay_visible(s,"hidehelp",s->panel==s->lower);replay_visible(s,"showhelp",s->panel==s->upper);
  struct ssx3_ui_object *bottom=replay_node(s,"bottom");if(!bottom){*error=ENODATA;return 0;}bottom->position[1]=ssx3_native_original_i32_f32(s->panel);
  replay_visible(s,"ReplayMenuPopup",s->popup!=0);s->tick_stage=1;
 }
 if(s->tick_stage==1){if(!s->popup){int e=ssx3_native_replay_paused_views(s->game->replay,s->game);if(e){*error=e;return 0;}}s->tick_stage=2;}
 if(s->tick_stage==2){if(!replay_camera_label(s,error))return 0;int e=replay_progress(s);if(e){*error=e;return 0;}s->tick_stage=0;}
 return 1;
}
static int replay_stop_continue(struct replay_context *s,int timeline,int *done)
{
 struct ssx3_native_replay *r=s->game->replay;int e=0,pending=0;*done=0;
 if(timeline){e=ssx3_native_replay_timeline_stop_continue(r,s->game,s,done,&pending);
  s->stop_retained=ssx3_native_replay_timeline_stop_retained(r,s->game,s);s->stop_pending=pending;}
 else {struct ssx3_native_replay_stop_outcome out={0};e=ssx3_native_replay_stop_continue(r,s->game,s,&out);
  *done=out.consumed;s->stop_pending=out.pending;s->stop_retained=out.retained;}
 return e?e:(!*done?(s->stop_pending?EBUSY:EIO):0);
}
static int replay_input_continue(struct replay_context *s,int *consumed,int *error)
{
 struct ssx3_native_replay *r=s->game->replay;*consumed=1;
 if(s->input_stage==1){int ready=0,exit_requested=0;int e=ssx3_native_replay_poll_controls(r,s->game,0,&ready,&exit_requested);
  if(e){*error=e;return 0;}if(exit_requested){*error=EINVAL;return 0;}s->input_stage=0;*consumed=ready;return 1;}
 if((s->input_stage==2||s->input_stage==4)&&!s->exit_stage&&r->timed_position&&r->timed_position->domain){
   struct ssx3_replay_timed_state *o=r->timed_position;
   struct ssx3_gameplay_schedule *schedule=&s->game->schedule;
   if(!!r->input_gate_601!=!!s->from_file||(!s->from_file&&!r->timed_return)||
      !schedule->active||!schedule->row_active||schedule->aborting||
      schedule->releasing||schedule->error||r->timeline||r->seek||r->timed_request||
      o->domain->owner!=schedule||!o->domain->clock.paused||o->domain->playback!=o){
    *error=ESTALE;return 0;
   }
   if(!o->stop_requested){
    int e=replay_stack_pop(s);if(e){*error=e;return 0;}
    o->stop_requested=1;
   }
   return 1;
 }
 if(s->input_stage==2){
  if(!s->exit_stage){if(ssx3_ui_engine_request_close_primary(s->base.engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}s->exit_stage=1;}
  if(s->exit_stage==1){const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&s->screen->actions,ssx3_ui_name_id("Map"));
   if(action&&action->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&s->screen->events,action->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}s->exit_stage=2;}
  int done=0;int e=replay_stop_continue(s,1,&done);if(!done){*error=e?e:EBUSY;return 0;}if(e){*error=e;return 0;}s->input_stage=3;
 }
 if(s->input_stage==3){
  if(!s->from_file){if(s->exit_stage==2){int e=ssx3_native_replay_request_loop(r);if(e){*error=e;return 0;}s->exit_stage=3;}}
  else {
   struct ssx3_native_first_state_process *f=s->game->process->frontend;
   if(!f||!f->game_loop||!s->game->process->startup){*error=ENODATA;return 0;}
   if(s->exit_stage==2){int done=0;int e=replay_stop_continue(s,0,&done);if(e){*error=e;return 0;}if(!done){*error=EBUSY;return 0;}s->exit_stage=3;}
   if(s->exit_stage==3){int e=ssx3_gameplay_state_request_deferred(s->game,6,0);if(e){*error=e;return 0;}s->exit_stage=4;}
   if(s->exit_stage==4){if(f->game_loop->next){*error=EBUSY;return 0;}
    struct ssx3_native_game_state *next=NULL;struct ssx3_native_startup_state_context context={s->game->process->startup,f,f->start_services};
    if(!ssx3_native_loading_pre_frontend_construct(&next,&context,error))return 0;f->game_loop->next=next;s->exit_stage=5;
   }
  }
  int e=replay_stack_pop(s);if(e){*error=e;return 0;}s->popup=0;s->input_stage=0;return 1;
 }
 if(s->input_stage==4){int done=0;int e=replay_stop_continue(s,1,&done);if(!done){if(e&&!s->stop_pending){struct ssx3_native_replay_timeline *t=r->timeline;
   fprintf(stderr,"REPLAY_SAVE_FAILURE phase=stop error=%d state=%d timeline=%u saved=%u restore=%u camera=%u view=%u retained=%u\n",e,r->state,t?t->stage:0,t?t->saved.stage:0,t?t->saved.restore.stage:0,t?t->camera.stage:0,t?t->view:0,s->stop_retained);}
   *error=e?e:EBUSY;return 0;}if(e){*error=e;return 0;}s->input_stage=5;}
 if(s->input_stage==5){int e=ssx3_gameplay_replay_save_open(s->game,&s->save_child);if(e){fprintf(stderr,"REPLAY_SAVE_FAILURE phase=open error=%d child=%u\n",e,s->save_child!=NULL);*error=e;return 0;}
  if(!s->save_child||!s->save_child->registered){*error=EIO;return 0;}s->save_child=NULL;s->input_stage=6;}
 if(s->input_stage==6){int e=replay_stack_pop(s);if(e){*error=e;return 0;}s->input_stage=0;return 1;}
 *error=EINVAL;return 0;
}
static int replay_waiting_owner(struct replay_context *s)
{
 if(s->save_child&&ssx3_gameplay_replay_save_pending(s->save_child))return 1;
 if(s->input_stage==2||s->input_stage==4||(s->input_stage==3&&s->from_file&&s->exit_stage==2))return s->stop_pending;
 struct ssx3_native_replay_timeline *o=s->game->replay->timeline;if(!o||o->error||o->abort_stage)return 0;
 return (s->input_stage==1&&o->kind==5)||(s->tick_stage&&o->kind==6);
}
static int replay_pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *consumed,int *error)
{
 struct replay_context *s=(void *)base;*consumed=1;*error=0;s->waiting=0;
 if(s->error){*error=s->error;return 0;}
 if(!input||!input->selected){*error=EINVAL;return 0;}
 if(input->selected_index!=s->game->replay->reset_24)return 1;
 if(s->input_stage){int ok=replay_input_continue(s,consumed,error);if(!ok&&(*error==EBUSY||*error==EAGAIN)&&replay_waiting_owner(s)){s->waiting=1;base->input_pending=1;s->pending_kind=1;*error=0;return 1;}return ok;}
 int active=0;
 if(!s->popup){
  if(!replay_action(input,0xca,&active,error))return 0;
  if(active){if((s->panel==s->upper||s->slide==4)&&!replay_sound(s,2,error))return 0;s->slide=-4;return 1;}
  if(!replay_action(input,0xcb,&active,error))return 0;
  if(active){if((s->panel==s->lower||s->slide==-4)&&!replay_sound(s,2,error))return 0;s->slide=4;return 1;}
 }
 if(!replay_action(input,0x70,&active,error))return 0;
 if(active&&!s->popup){
  if(!replay_sound(s,6,error))return 0;int e=replay_stack_push(s);if(e){*error=e;return 0;}s->popup=1;
  struct ssx3_ui_object *menu=replay_node(s,"ReplayMenu");if(!menu||!menu->definition||menu->definition->node_kind!=3){*error=ENODATA;return 0;}
  ((struct ssx3_ui_menu *)menu)->menu_flags&=(uint8_t)~8u;return 1;
 }
 if(s->popup){
  if(!replay_action(input,0x7a,&active,error))return 0;
  if(active){if(!replay_sound(s,6,error))return 0;struct ssx3_ui_object *node=replay_node(s,"ReplayMenu");
   if(!node||!node->definition||node->definition->node_kind!=3||!((struct ssx3_ui_menu *)node)->selected){*error=ENODATA;return 0;}
   uint32_t command=((struct ssx3_ui_menu *)node)->selected->command;
   if(command==1){s->input_stage=2;int ok=replay_input_continue(s,consumed,error);if(!ok&&(*error==EBUSY||*error==EAGAIN)&&replay_waiting_owner(s)){s->waiting=1;base->input_pending=1;s->pending_kind=1;*error=0;return 1;}return ok;}
   if(command==0){s->input_stage=4;int ok=replay_input_continue(s,consumed,error);if(!ok&&(*error==EBUSY||*error==EAGAIN)&&replay_waiting_owner(s)){s->waiting=1;base->input_pending=1;s->pending_kind=1;*error=0;return 1;}return ok;}
   if(command==2){int e=replay_stack_pop(s);if(e){*error=e;return 0;}s->popup=0;return 1;}
   return 1;
  }
  if(!replay_action(input,0x7b,&active,error))return 0;
  if(active){if(!replay_sound(s,3,error))return 0;int e=replay_stack_pop(s);if(e){*error=e;return 0;}s->popup=0;
   struct ssx3_ui_object *menu=replay_node(s,"ReplayMenu");if(!menu||!menu->definition||menu->definition->node_kind!=3){*error=ENODATA;return 0;}((struct ssx3_ui_menu *)menu)->menu_flags|=8u;return 1;}
 }else{
  if(!replay_action(input,0xcc,&active,error))return 0;
  if(active){if(!replay_sound(s,6,error))return 0;s->timeline=!s->timeline;replay_visible(s,"top",!s->timeline);replay_visible(s,"hidetimeline",!s->timeline);replay_visible(s,"showtimeline",s->timeline);return 1;}
 }
 if(!replay_action(input,0x72,&active,error))return 0;
 if(active){struct ssx3_ui_object *menu=replay_node(s,"ReplayMenu");if(menu&&s->from_file&&((struct ssx3_ui_menu *)menu)->selected_index==1)return 1;}
 else {if(!replay_action(input,0x73,&active,error))return 0;
  if(active){struct ssx3_ui_object *menu=replay_node(s,"ReplayMenu");if(menu&&s->from_file&&((struct ssx3_ui_menu *)menu)->selected_index==2)return 1;}}
 if(s->popup){*consumed=0;return 1;}
 s->input_stage=1;int ok=replay_input_continue(s,consumed,error);
 if(!ok&&(*error==EBUSY||*error==EAGAIN)&&replay_waiting_owner(s)){s->waiting=1;base->input_pending=1;s->pending_kind=1;*error=0;return 1;}return ok;
}
static int replay_resume(struct ssx3_ui_context *base,int *complete,int *error)
{
 struct replay_context *s=(void *)base;*complete=0;*error=0;s->waiting=0;if(s->close_stage){*error=EBUSY;return 0;}
 if(s->error){*error=s->error;return 0;}
 if(s->pending_kind==1){int consumed=0;if(!replay_input_continue(s,&consumed,error))goto pending;
  if(!consumed){struct ssx3_native_ui_input *input=base->engine->input;
   if(!input||!input->controllers||base->input_controller>=4){*error=ENODATA;return 0;}
   input->selected_index=base->input_controller;input->selected=input->controllers[base->input_controller];base->current_controller=base->input_controller;
   for(struct ssx3_ui_screen *screen=base->first_screen;screen&&!consumed;screen=screen->next_screen)
    if(screen->input_enabled&&!ssx3_ui_screen_handle_input(screen,input,&consumed,error)){base->current_controller=0xff;return 0;}
   base->current_controller=0xff;
  }
  s->pending_kind=0;
 }
 if(!replay_tick(s,error)){s->pending_kind=2;goto pending;}s->pending_kind=0;*complete=1;return 1;
pending:if((*error==EBUSY||*error==EAGAIN)&&replay_waiting_owner(s)){s->waiting=1;*error=0;return 1;}if(!s->error)s->error=*error?*error:EIO;return 0;
}
static int replay_update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct replay_context *s=(void *)base;s->waiting=0;if(s->close_stage){base->engine->native_error=EBUSY;return 0;}if(s->error){base->engine->native_error=s->error;return 0;}int requested=0,error=ssx3_gameplay_controller_request(s->game,1,&requested);
 if(error){s->error=error;base->engine->native_error=error;return 0;}
 if((s->input_stage==2||s->input_stage==4)&&!s->exit_stage&&s->game->replay->timed_position&&
    s->game->replay->timed_position->stop_requested){
  int consumed=1;
  if(!replay_input_continue(s,&consumed,&error)){
   if((error==EBUSY||error==EAGAIN)&&replay_waiting_owner(s)){
    s->waiting=1;s->pending_kind=1;base->input_pending=1;base->input_controller=0xff;return 1;
   }
   s->error=error?error:EIO;base->engine->native_error=s->error;return 0;
  }
 }else if(!s->game->state_service.state_block_214&&!ssx3_native_ui_input_fe_update(input,base)){s->error=base->engine->native_error?base->engine->native_error:EIO;return 0;}
 if(base->input_pending)return 1;
 if(!replay_tick(s,&error)){
  if((error==EBUSY||error==EAGAIN)&&replay_waiting_owner(s)){s->waiting=1;base->input_pending=1;base->input_controller=0xff;s->pending_kind=2;return 1;}
  s->error=error?error:EIO;base->engine->native_error=s->error;return 0;
 }
 return 1;
}
static int replay_query(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{struct replay_context *s=(void *)base;(void)item;(void)index;*error=0;*answer=s->popup&&code>=2&&code<=5?0x101u:0;return 1;}
static int replay_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;*complete=0;*error=0;return 1;}
static int replay_apply(struct ssx3_ui_context *base,int active,int *error)
{(void)base;(void)active;*error=0;return 1;}
static int replay_poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;*complete=0;*error=0;return 1;}
static void replay_close_child(struct replay_context *s,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!s->cancellation.operation_error)s->cancellation.operation_error=child->operation_error;
 if(child->cleanup_error&&!s->cancellation.cleanup_error)s->cancellation.cleanup_error=child->cleanup_error;
 if(child->cleanup_error&&!s->retire_error)s->retire_error=child->cleanup_error;
}
static int replay_close_wait(struct replay_context *s,int *error,int native,int cleanup)
{
 if(cleanup&&native!=EBUSY&&native!=EAGAIN&&native){struct ssx3_sound_cancel_outcome child={.cleanup_error=native};replay_close_child(s,&child);}
 *error=native?native:EBUSY;return 0;
}
static int replay_close_step(struct replay_context *s,int *done,int *error)
{
 struct ssx3_ui_context *base=&s->base;*done=0;*error=0;s->waiting=0;
 if(s->error&&!s->cancellation.operation_error)s->cancellation.operation_error=s->error;
 if(!s->close_stage)s->close_stage=1;
 if(s->close_stage==1){
  if(s->save_child){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_replay_save_retire_continue(s->game,s->save_child,&child);
   replay_close_child(s,&child);
   if(child.completed)s->save_child=NULL;
   else {s->waiting=ssx3_gameplay_replay_save_pending(s->save_child);return replay_close_wait(s,error,e,0);}}
  s->close_stage=2;
 }
 if(s->close_stage==2){
  if((s->input_stage==2||s->input_stage==4)&&!s->exit_stage&&s->game->replay->timed_position)
   s->game->replay->timed_position->stop_requested=0;
  if(s->stop_retained){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_native_replay_stop_abort_continue(s->game->replay,s->game,s,&child);replay_close_child(s,&child);
   if(!child.completed)return replay_close_wait(s,error,e,0);s->stop_pending=s->stop_retained=0;
  }
  if(s->input_stage==1||s->tick_stage){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_native_replay_controls_abort_continue(s->game->replay,s->game,&child);replay_close_child(s,&child);
   if(!child.completed){s->waiting=(e==EBUSY||e==EAGAIN)&&s->game->replay->timeline&&!s->game->replay->timeline->error;return replay_close_wait(s,error,e,0);}
  }
  if(s->pending_kind||s->input_stage||s->tick_stage){s->input_stage=s->pending_kind=s->tick_stage=0;
   if(base->engine->pending_primary==base)base->engine->pending_primary=NULL;base->input_pending=0;
  }
  s->close_stage=3;
 }
 if(s->close_stage==3){int e=replay_stack_pop(s);if(e)return replay_close_wait(s,error,e,1);s->close_stage=4;}
 if(s->close_stage==4){if(s->viewport_resume){int e=ssx3_native_gameplay_viewport_enable(s->game);if(e)return replay_close_wait(s,error,e,1);s->viewport_resume=0;}s->close_stage=5;}
 if(s->close_stage==5){if(s->hud_inhibited){if(!replay_hud(s,4,error))return replay_close_wait(s,error,*error,1);s->hud_inhibited=0;}s->close_stage=6;}
 if(s->close_stage==6){ssx3_ui_context_close_screens(base);s->screen=NULL;s->activation_stage=s->input_stage=s->tick_stage=s->pending_kind=s->exit_stage=0;s->popup=s->timeline=0;s->close_stage=7;}
 *done=1;*error=s->cancellation.operation_error?s->cancellation.operation_error:s->cancellation.cleanup_error;return !*error;
}
static int replay_deactivate_operation(struct ssx3_ui_context *base,int argument,int *done,int *error)
{
 (void)argument;struct replay_context *s=(void *)base;int ok=replay_close_step(s,done,error);
 if(!*done&&s->waiting){*error=0;return 1;}return ok;
}
static int replay_close(struct ssx3_ui_context *base,int *error)
{
 int done=0;int ok=replay_close_step((void *)base,&done,error);
 if(done){*error=0;return 1;}return ok;
}
static void replay_deactivate(struct ssx3_ui_context *base,int requested)
{(void)base;(void)requested;}
static void replay_draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct replay_context *s=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 if(!ssx3_renderer_has_error(renderer)&&s->game->state_service.state_block_214){int error=0;
  if(!ssx3_native_ui_controller_overlay_draw_engine(s->game->process,base->engine,renderer,banks,(uint32_t)s->game->state_service.state_block_214,&error)){
   if(!base->engine->native_error)base->engine->native_error=error?error:EIO;if(!renderer->native_error)renderer->native_error=error?error:EIO;}}
}
static int replay_command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t command)
{(void)base;(void)screen;(void)command;return 0;}
static int replay_destroy(struct ssx3_ui_context_owner *allocation,struct ssx3_ui_context *base)
{
 struct replay_context *s=(void *)((char *)allocation - offsetof(struct replay_context,allocation));if(&s->base!=base)return 0;
 int error=0;if(!replay_close(base,&error))return 0;ssx3_ui_context_close(base);
 int e=ssx3_native_gameplay_viewport_release_child(s->game);if(e){if(!s->cancellation.cleanup_error)s->cancellation.cleanup_error=e;if(!s->retire_error)s->retire_error=e;return 0;}
 if(s->game->state_two.hud_child==base)s->game->state_two.hud_child=NULL;free(s);return 1;
}
static const struct ssx3_ui_context_ops replay_ops={
 .pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=replay_activate,.transition=replay_transition,.apply_activation=replay_apply,
 .poll_deactivation=replay_poll,.deactivate=replay_deactivate,.deactivate_operation=replay_deactivate_operation,.close_screens=replay_close,.update_input=replay_update_input,
 .pre_screen_input=replay_pre_input,.resume_menu_action=replay_resume,.menu_query=replay_query,.configure_node=replay_configure,.draw=replay_draw,.handle_command=replay_command
};
int ssx3_gameplay_replay_ui_is_context(const struct ssx3_ui_context *base)
{return base&&base->ops==&replay_ops;}
int ssx3_gameplay_replay_ui_register(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out)
{
 if(!g||!g->constructed||!g->ui||!g->replay||!g->process||!out||*out)return EINVAL;
 if(!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->replay_restore_scope&&!ssx3_replay_restore_scope_current(g))return EBUSY;
 int e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;struct replay_context *s=calloc(1,sizeof *s);
 if(!s){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
 ssx3_fe_ui_context_construct((void *)&s->base,g->ui);s->game=g;s->base.ops=&replay_ops;s->base.allocation_owner=&s->allocation;s->base.destroy_allocation=replay_destroy;
 s->base.state_flags=(uint16_t)((s->base.state_flags&0xc1ffu)|0x100u);
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_ordinary(g->ui,&s->base,0,0);
 if(status!=SSX3_UI_ENGINE_OK){ssx3_native_gameplay_viewport_release_child(g);free(s);return EINVAL;}*out=&s->base;return 0;
}
int ssx3_gameplay_replay_ui_pending(const struct ssx3_ui_context *base)
{
 if(!ssx3_gameplay_replay_ui_is_context(base))return 0;const struct replay_context *s=(const void *)base;
 return !s->error&&!s->retire_error&&s->waiting&&(base->input_pending||base->retirement_deactivate_pending||s->close_stage);
}
int ssx3_gameplay_replay_ui_retire_continue(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *base,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!base||!ssx3_gameplay_replay_ui_is_context(base)||((struct replay_context *)base)->game!=g)return EINVAL;
 if(!g->process||!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->replay_restore_scope&&!ssx3_replay_restore_scope_current(g))return EBUSY;
 struct replay_context *s=(void *)base;int ready=0,error=0;
 (void)replay_close_step(s,&ready,&error);
 *out=s->cancellation;if(!ready)return error?error:EBUSY;
 if(base->engine->pending_primary==base)base->engine->pending_primary=NULL;base->retirement_deactivate_pending=0;
 if(!ssx3_ui_context_retire(base)){*out=s->cancellation;return out->cleanup_error?out->cleanup_error:EBUSY;}out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_replay_ui_retire(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *base,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_replay_ui_retire_continue(g,base,&out);*done=out.completed;
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}
int ssx3_gameplay_replay_ui_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->ui)return EINVAL;
 if(!g->process||!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 for(;;){struct ssx3_ui_context *c=g->ui_frame.retire_context;
  if(!c){for(c=g->ui->first_primary_context;c;c=c->next)if(ssx3_gameplay_replay_save_owns_context(g,c)||ssx3_gameplay_replay_ui_is_context(c))break;
   if(!c)break;
   if(ssx3_gameplay_replay_save_owns_context(g,c)){while(c&&!ssx3_gameplay_replay_save_is_context(c))c=c->parent;if(!c)return EINVAL;}
   g->ui_frame.retire_context=c;
  }
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_replay_save_is_context(c)?ssx3_gameplay_replay_save_retire_continue(g,c,&child):ssx3_gameplay_replay_ui_retire_continue(g,c,&child);
  if(child.operation_error&&!g->ui_frame.retirement.operation_error)g->ui_frame.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->ui_frame.retirement.cleanup_error)g->ui_frame.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=g->ui_frame.retirement;return e?e:EBUSY;}g->ui_frame.retire_context=NULL;
 }
 *out=g->ui_frame.retirement;out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_replay_ui_abort(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_replay_ui_abort_continue(g,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}
