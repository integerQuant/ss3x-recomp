#include "gameplay/ui/profile.h"
#include "audio/process/sound_cancel_outcome.h"
#include "services/process/process_callbacks.h"
#include "gameplay/ui/profile_screen.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/hud/message_center.h"
#include "gameplay/ui/screen9.h"
#include "gameplay/states/state_transition.h"
#include "replay/replay_owner.h"
#include "services/process/game_loop.h"
#include "frontend/loading/pre_frontend.h"
#include "services/startup/startup_states.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/saves/save_context_base.h"
#include "services/saves/save_manager.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/object.h"
#include "frontend/ui/input.h"
#include <errno.h>
#include <stdlib.h>

struct ssx3_gameplay_profile {
 struct ssx3_save_context_base base;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_autoload_keyboard *keyboard;
 unsigned player,construction,activation,initial_done,visual_hidden,keyboard_configured,continuation,return_stage,return_pending,return_retained,resume_pending,aborting;
 struct ssx3_sound_cancel_outcome retirement;
 uint8_t source_controller;
};
static const struct ssx3_ui_context_ops ops;
static int visible(struct ssx3_save_context_base *b,const char *name,int on,int required,int *error)
{
 if(!b->screen){*error=EINVAL;return 0;}struct ssx3_ui_object *o=ssx3_ui_graph_find(&b->screen->graph,ssx3_ui_name_id(name));
 if(!o){if(required)*error=EINVAL;return !required;}o->flags=(o->flags&~UINT32_C(0x40))|(on?UINT32_C(0x40):0);return 1;
}
static int visual_busy(struct ssx3_save_context_base *b,uint8_t v,int *error)
{
 struct ssx3_gameplay_profile *p=(void *)b;if(!p->initial_done)v=1;if(p->visual_hidden==v)return 1;
 if(!visible(b,"xba",!v,0,error)||!visible(b,"x_save",!v,1,error)||!visible(b,"delete text",!v,1,error)||!visible(b,"xby",!v,0,error))return 0;
 p->visual_hidden=v;return 1;
}
static int visual_actions(struct ssx3_save_context_base *b,uint8_t v,int *error)
{if(!visible(b,"delete text",!v,1,error)||!visible(b,"xby",!v,1,error))return 0;b->flag_4ac=!v;return 1;}
static int visual_selection(struct ssx3_save_context_base *b,uint8_t first,uint8_t second,int *error)
{(void)first;if(!visible(b,"x_save",!second,1,error)||!visible(b,"xba",!second,1,error))return 0;b->flag_4ad=!second;return 1;}
static int status(struct ssx3_save_context_base *b,int *error)
{struct ssx3_gameplay_profile *p=(void *)b;if(b->dialog_phase)p->initial_done=1;return b->status_page==3?ssx3_gameplay_profile_screen_status(b,error):ssx3_gameplay_profile_screen_not_ready(b,error);}
static int return_back(struct ssx3_save_context_base *b,int *error)
{
 if(b->flag_46d)return 1;struct ssx3_gameplay_profile *p=(void *)b;
 if(p->continuation==24){struct ssx3_native_gameplay_state *g=p->game;struct ssx3_native_first_state_process *f=b->process;int e=0;
  if(!g->replay||!f->game_loop||!g->process->startup){*error=ENODATA;return 0;}
  if(!p->return_stage){struct ssx3_native_replay_stop_outcome result={0};e=ssx3_native_replay_stop_continue(g->replay,g,p,&result);p->return_pending=result.pending&&!e;p->return_retained=result.retained;
   if(result.consumed)p->return_stage=1;if(e){*error=e;return 0;}
   if(result.pending){*error=EBUSY;return 0;}if(!result.consumed){*error=EIO;return 0;}}
  if(p->return_stage==1){e=ssx3_gameplay_state_request_deferred(g,6,0);if(e){*error=e;return 0;}p->return_stage=2;}
  if(p->return_stage==2){if(f->game_loop->next){*error=EBUSY;return 0;}struct ssx3_native_game_state *next=NULL;
   struct ssx3_native_startup_state_context context={g->process->startup,f,f->start_services};
   if(!ssx3_native_loading_pre_frontend_construct(&next,&context,error))return 0;f->game_loop->next=next;p->return_stage=3;}
  b->flag_46d=1;return 1;
 }
 struct ssx3_ui_context *c=b->fe.base.engine->first_primary_context;
 while(c){if(((c->state_flags>>8)&63u)<=5u)c->state_flags=(uint16_t)((c->state_flags&0xc7ffu)|0x780u);
  if(!(c->state_flags&1u))break;c=c->next;}b->flag_46d=1;return 1;
}
static const struct ssx3_save_context_derived_ops derived={
 .scan_complete=ssx3_save_context_common_scan_complete,.restart_scan=ssx3_save_context_common_restart_scan,
 .reset_scan=ssx3_save_context_common_reset_scan,.check_capacity=ssx3_save_context_common_check_capacity,
 .capacity_dialog=ssx3_save_context_common_capacity_dialog,.close_dialog=ssx3_save_context_common_close_dialog,
 .read_complete=ssx3_save_context_common_read_complete,.status_64=status,.return_80=return_back,
 .visual_90=visual_busy,.visual_94=visual_actions,.visual_98=visual_selection,.context_ac=ssx3_save_context_create_edit_popup
};
static int activate(struct ssx3_ui_context *u,int *error)
{
 struct ssx3_gameplay_profile *p=(void *)u;struct ssx3_save_context_base *b=&p->base;struct ssx3_native_gameplay_state *g=p->game;*error=0;if(p->aborting){*error=EBUSY;return 0;}
 if(!p->activation){enum ssx3_ui_engine_status s=ssx3_ui_engine_open_screen(u->engine,&b->screen,u,ssx3_ui_name_id("121Profilesave_pda"),b->process->ui_object_initial);
  if(s!=SSX3_UI_ENGINE_OK){*error=u->engine->native_error?u->engine->native_error:s==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}p->activation=1;}
 if(p->activation==1){if(ssx3_ui_event_enqueue(&b->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}p->activation=2;}
 if(p->activation==2){int e=ssx3_gameplay_pda_open(g);if(e){*error=e;return 0;}p->activation=3;}
 if(p->activation==3){if(!ssx3_gameplay_profile_screen_setup(b,error))return 0;p->activation=4;}
 if(p->activation==4){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(g,&state);if(e){*error=e;return 0;}
  if(state){e=ssx3_native_gameplay_viewport_reset(g);if(e){*error=e;return 0;}b->game_viewport_resume=state==1||state==3;}p->activation=5;}
 if(p->activation==5){struct ssx3_ui_context *h=ssx3_ui_context_find_identity(u->engine,(int32_t)ssx3_ui_name_id("hud"));
  if(h){int32_t result=0;if(!h->ops||!h->ops->context_event){*error=ENOTSUP;return 0;}if(!h->ops->context_event(h,3,0,&result,error))return 0;}
  b->game_hud_inhibited=1;p->activation=6;}return 1;
}
static int parent(struct ssx3_ui_context *u,struct ssx3_ui_context *c,uint32_t event,int *error)
{return ssx3_save_context_parent_notify((void *)u,c,event,error);}
static int query(struct ssx3_ui_context *u,struct ssx3_ui_object *o,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{
 (void)o;(void)index;struct ssx3_save_context_base *b=(void *)u;*error=0;if(!ssx3_save_context_ensure_manager(b,error))return 0;
 if(code==9){*answer=0x100;return 1;}if(code==6||code==8){struct ssx3_native_save_manager *m=b->manager;
  if(!m->device||m->selected_device>=9){*error=EINVAL;return 0;}unsigned s=m->device_status[m->selected_device];*answer=s==1||s==4||s==7?0x100:0x101;return 1;}
 *answer=0x101;return 1;
}
static int open_name(struct ssx3_gameplay_profile *p,int *error)
{
 struct ssx3_save_context_base *b=&p->base;if(!p->keyboard){p->keyboard_configured=0;if(!ssx3_ui_keyboard_construct_gameplay(&p->keyboard,p->game,&b->fe.base,error))return 0;}
 if(!p->keyboard_configured){if(!ssx3_ui_keyboard_configure_profile_name(p->keyboard,b->fe.base.controller_mask,error))return 0;p->keyboard_configured=1;}
 const uint16_t *caption=NULL;if(!b->fe.base.engine->locale||!ssx3_ui_locale_lookup(b->fe.base.engine->locale,ssx3_ui_name_id("kT_KEYUserName"),&caption,error)||!caption){if(!*error)*error=EINVAL;return 0;}
 const char *name=NULL;if(!ssx3_ui_keyboard_set_caption_wide(p->keyboard,caption,error)||
  !ssx3_game_services_profile_name(b->process->services,b->fe.base.engine->locale,p->player,&name,error)||
  !ssx3_ui_keyboard_set_text(p->keyboard,name,error)||!ssx3_ui_keyboard_register(p->keyboard,error))return 0;
 b->dialog_result=0;b->nested_input_active=1;return 1;
}
static int notice(struct ssx3_ui_context *u,struct ssx3_ui_object *o,uint32_t code,int *error)
{
 struct ssx3_gameplay_profile *p=(void *)u;struct ssx3_save_context_base *b=&p->base;*error=0;if(!ssx3_save_context_ensure_manager(b,error))return 0;
 struct ssx3_native_save_manager *m=b->manager;
 if(code==13){if(!p->keyboard){*error=EINVAL;return 0;}const char *name=ssx3_ui_keyboard_text(p->keyboard);if(!name){*error=EINVAL;return 0;}
  int e=ssx3_native_save_manager_set_input_name(m,name);if(e){*error=e;return 0;}char generated[100];
  if(!*name){if(!ssx3_game_services_default_profile_name(b->process->services,u->engine->locale,p->player,generated,sizeof generated,error))return 0;name=generated;}
  if(!ssx3_game_services_rider_name(b->process->services,p->player,name,error))return 0;
  e=ssx3_native_save_manager_set_save_kind(m,SSX3_SAVE_MANAGER_PROFILE,(int32_t)p->player);if(e){*error=e;return 0;}
  b->flag_46c=b->flag_491=1;b->dialog_phase=3;return 1;}
 if(code==6){if(b->flag_46c==1||b->dialog_phase==6)return 1;b->flag_493=1;
  if(b->dialog_phase<=2){int e=ssx3_native_save_manager_dispatch(m,0);if(e){*error=e;return 0;}}b->dialog_phase=6;return 1;}
 if(code!=5&&code!=7)return 1;if(!o||b->flag_46c||b->dialog_phase==6)return 1;
 if(!m->device||m->selected_device>=9||m->applied_device>=9){*error=EINVAL;return 0;}
 unsigned s=m->device_status[m->selected_device];if(s==1||s==4||s==7)return 1;if(o->command>=6){*error=ERANGE;return 0;}
 b->selected_index=o->command;m->selected=ssx3_profile_slot(b,o->command);
  if(m->selected>=SSX3_MANUAL_SLOTS)return 1;
 if(code==5){if(b->dialog_phase==1&&m->device_status[m->applied_device]!=7)return open_name(p,error);return 1;}
 if(b->dialog_phase==1&&m->entries[m->selected].name[0]){b->dialog_phase=4;b->flag_46c=1;int e=ssx3_native_save_manager_set_mode(m,0);
  if(!e)e=ssx3_native_save_manager_dispatch(m,0x18);if(e){*error=e;return 0;}}return 1;
}
static int pair(struct ssx3_ui_context *u,struct ssx3_ui_object *o,uint32_t code,uint32_t *answer,int *error)
{(void)u;(void)o;(void)code;*error=0;*answer=0x101;return 1;}
static int pre_screen_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *u,int *consumed,int *error)
{
 struct ssx3_save_context_base *b=(void *)u;*error=0;*consumed=0;if(b->flag_46c==1)return 1;
 if(b->manager&&ssx3_native_save_device_local(b->manager->device))return ssx3_profile_page_input(b,input,consumed,error);
 int pressed=0;const char *name;if(!ssx3_native_ui_input_action(input,0x74,&pressed)){*error=EIO;return 0;}
 if(pressed){b->flag_499=1;name="left arr";}else{if(!ssx3_native_ui_input_action(input,0x75,&pressed)){*error=EIO;return 0;}
  if(!pressed)return 1;b->flag_498=1;name="right arr";}*consumed=1;
 if(b->screen){const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&b->screen->actions,ssx3_ui_name_id(name));
  if(a&&a->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&b->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}}
 return 1;
}
static int profile_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_gameplay_profile *p=(void *)base;if(p->aborting){base->engine->native_error=EBUSY;return 0;}
 int error=0;if(ssx3_save_context_base_update(&p->base,input,&error))return 1;
 if(p->return_pending){p->resume_pending=1;base->input_pending=1;base->input_controller=0xff;return 1;}
 if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static int profile_resume(struct ssx3_ui_context *base,int *complete,int *error)
{
 struct ssx3_gameplay_profile *p=(void *)base;*complete=0;*error=0;if(p->aborting){*error=EBUSY;return 0;}
 if(!ssx3_save_context_base_resume_update(&p->base,error)){if(p->return_pending){*error=0;return 1;}return 0;}
 p->resume_pending=0;*complete=1;return 1;
}
static const struct ssx3_ui_context_ops ops={.pre_screen_input=pre_screen_input,.pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=activate,.transition=ssx3_save_context_ui_transition,
 .apply_activation=ssx3_save_context_ui_apply,.poll_deactivation=ssx3_save_context_ui_poll,.deactivate=ssx3_save_context_ui_deactivate,
 .close_screens=ssx3_save_context_ui_close,.parent_notify=parent,.update_input=profile_input,.resume_menu_action=profile_resume,
 .handle_command=ssx3_save_context_ui_command,.draw=ssx3_save_context_ui_draw,.menu_query=query,.menu_notify=notice,.pair_query=pair};
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *u)
{
 struct ssx3_gameplay_profile *p=(void *)u;struct ssx3_save_context_base *b=&p->base;if(owner!=&b->allocation_owner||u->registered)return 0;int error=0;
 if(!ssx3_ui_keyboard_close(&p->keyboard,&error))return 0;
 if(b->process&&(b->manager||b->process->save_context==b)&&!ssx3_save_context_base_close_screens(b,&error))return 0;
 if(b->process&&b->process->save_context==b)b->process->save_context=NULL;int e=ssx3_native_gameplay_viewport_release_child(p->game);if(e){if(!p->retirement.cleanup_error)p->retirement.cleanup_error=e;return 0;}ssx3_ui_context_close(u);free(b->prepared_write);p->game->pause_profile=NULL;free(p);return 1;
}
int ssx3_gameplay_profile_owns_context(const struct ssx3_native_gameplay_state *g,const struct ssx3_ui_context *u)
{if(!g||!g->pause_profile)return 0;for(;u;u=u->parent)if(u==&g->pause_profile->base.fe.base)return 1;return 0;}
int ssx3_gameplay_profile_is_context(const struct ssx3_ui_context *u){return u&&u->ops==&ops;}
static int profile_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *parent,struct ssx3_ui_context **out,unsigned continuation,unsigned controller)
{
 if(!g||!g->process||!g->process->frontend||!g->ui||!parent||!out)return EINVAL;*out=NULL;struct ssx3_gameplay_profile *p=g->pause_profile;int e=0;
 if(!p){if(controller>=4)return EINVAL;e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;p=calloc(1,sizeof *p);if(!p){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
  p->game=g;p->continuation=continuation;g->pause_profile=p;ssx3_fe_ui_context_construct(&p->base.fe,g->ui);p->base.fe.base.allocation_owner=&p->base.allocation_owner;
  p->base.fe.base.destroy_allocation=destroy;p->source_controller=(uint8_t)controller;}
 if(p->aborting)return EBUSY;
 if(p->continuation!=continuation)return EBUSY;
 if(!p->construction){if(!ssx3_save_context_base_construct_gameplay(&p->base,g,0,0,&derived,&e))return e?e:EIO;p->construction=1;}
 if(p->construction==1){unsigned port=p->source_controller;
  unsigned count=g->process->game_mode.selection.session==2?2:1;for(unsigned i=0;i<count;i++){int32_t id;if(!ssx3_game_services_selection_controller(p->base.process->services,i,&id,&e))return e?e:EIO;if(id==(int32_t)port){p->player=i;break;}}
  p->base.manager->profile=p->player;p->base.fe.base.identity=36;p->base.fe.base.ops=&ops;p->construction=2;}
 if(!p->base.fe.base.registered){p->base.fe.base.state_flags=(uint16_t)((p->base.fe.base.state_flags&0xc1ffu)|0x100u);
  enum ssx3_ui_engine_status s=ssx3_ui_engine_register_ordinary(g->ui,&p->base.fe.base,0,0);if(s!=SSX3_UI_ENGINE_OK)return EIO;}
 *out=&p->base.fe.base;return 0;
}
int ssx3_gameplay_profile_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *parent,struct ssx3_ui_context **out)
{return profile_open(g,parent,out,40,parent?parent->current_controller:0xff);}
int ssx3_gameplay_profile_open_quit(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *parent,unsigned controller,struct ssx3_ui_context **out)
{return profile_open(g,parent,out,24,controller);}
static int profile_abort_wait(struct ssx3_gameplay_profile *p,struct ssx3_sound_cancel_outcome *out,int error)
{
 if(error!=EBUSY&&error!=EAGAIN&&error&&!p->retirement.cleanup_error)p->retirement.cleanup_error=error;
 *out=p->retirement;return error?error:EBUSY;
}
int ssx3_gameplay_profile_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_gameplay_profile *p=g->pause_profile;if(!p){out->completed=1;return 0;}p->aborting=1;int e=0;
 if(p->base.screen_error&&!p->retirement.operation_error)p->retirement.operation_error=(int)p->base.screen_error;
 if(p->return_retained){struct ssx3_sound_cancel_outcome child={0};e=ssx3_native_replay_stop_abort_continue(g->replay,g,p,&child);
  if(child.operation_error&&!p->retirement.operation_error)p->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!p->retirement.cleanup_error)p->retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=p->retirement;return e?e:EBUSY;}p->return_pending=0;p->return_retained=0;
 }
 if(p->resume_pending){p->base.fe.base.input_pending=0;p->base.fe.base.input_controller=0xff;
  if(p->base.fe.base.engine->pending_primary==&p->base.fe.base)p->base.fe.base.engine->pending_primary=NULL;p->resume_pending=0;}
 if(p->base.popup&&!ssx3_autoload_popup_abort_gameplay(&p->base.popup,&e))return profile_abort_wait(p,out,e);
 if(p->keyboard){struct ssx3_ui_context *u=ssx3_ui_keyboard_context(p->keyboard);
  if(u->activation_pending||u->input_pending||u->retirement_deactivate_pending||u->retirement_notify_pending)return profile_abort_wait(p,out,EBUSY);
  if(u->ops&&u->ops->close_screens&&!u->ops->close_screens(u,&e))return profile_abort_wait(p,out,e);
  if(e&&!p->retirement.cleanup_error)p->retirement.cleanup_error=e;
  if(!ssx3_ui_context_retire(u))return profile_abort_wait(p,out,EBUSY);
 }
 struct ssx3_ui_context *u=&p->base.fe.base;
 if(u->activation_pending||u->input_pending||u->retirement_deactivate_pending||u->retirement_notify_pending)return profile_abort_wait(p,out,EBUSY);
 if(p->base.process&&(p->base.manager||p->base.process->save_context==&p->base)){
  struct ssx3_native_save_retirement child={0};e=ssx3_save_context_base_close_screens_continue(&p->base,&child);
  if(child.operation_error&&!p->retirement.operation_error)p->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!p->retirement.cleanup_error)p->retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=p->retirement;return e?e:EBUSY;}
 }
 struct ssx3_sound_cancel_outcome result=p->retirement;
 if(!ssx3_ui_context_retire(u)){*out=p->retirement;return out->cleanup_error?out->cleanup_error:EBUSY;}
 *out=result;out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_profile_abort(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome result={0};int e=ssx3_gameplay_profile_abort_continue(g,&result);
 return result.completed?(result.operation_error?result.operation_error:result.cleanup_error):e;
}
