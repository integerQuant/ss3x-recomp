#include "gameplay/ui/lodge_prompt.h"
#include "gameplay/session/owner.h"
#include "gameplay/hud/message_center.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/states/state_transition.h"
#include "gameplay/ui/screen9.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/process/process_callbacks.h"
#include "frontend/loading/pre_frontend.h"
#include "services/startup/startup_states.h"
#include "services/process/game_loop.h"
#include "replay/replay_owner.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/input.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include <stddef.h>
#include <stdlib.h>
#include <errno.h>

struct lodge_prompt {
 struct ssx3_ui_context base;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_ui_screen *screen;
 unsigned stage,viewport_resume,hud_inhibited,pda_created,pda_close,aborting,action_stage;
 int action_error,failure,abort_error;struct ssx3_sound_cancel_outcome retirement;
 struct ssx3_ui_menu *pending_menu;struct ssx3_ui_object *pending_item,*pending_selected;
 unsigned pending_action,pending_index,pending_window,replay_pending,replay_retained;
};
static const struct ssx3_ui_context_ops ops;
static int hud(struct lodge_prompt *s,uint32_t event,int *error)
{
 struct ssx3_ui_context *h=ssx3_ui_context_find_identity(s->base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(!h)return 1;if(!h->ops||!h->ops->context_event){*error=ENOTSUP;return 0;}int32_t result=0;
 return h->ops->context_event(h,event,0,&result,error);
}
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct lodge_prompt *s=(void *)((char *)owner - offsetof(struct lodge_prompt,allocation));
 if(&s->base!=base||!s->game)return 0;ssx3_ui_context_close(base);
 int error=ssx3_native_gameplay_viewport_release_child(s->game);if(error){if(!s->retirement.cleanup_error)s->retirement.cleanup_error=error;return 0;}
 if(s->game->state_fourteen.menu==base)s->game->state_fourteen.menu=NULL;free(s);return 1;
}
static int activate_body(struct ssx3_ui_context *base,int *error)
{
 struct lodge_prompt *s=(void *)base;struct ssx3_native_gameplay_state *g=s->game;*error=0;
 if(!s->stage){const float *initial=g->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;return 0;}
  enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&s->screen,base,ssx3_ui_name_id("98enterlodge"),initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=st==SSX3_UI_ENGINE_NOT_FOUND?ENODATA:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}s->stage=1;}
 if(s->stage==1){if(ssx3_ui_event_enqueue(&s->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}s->stage=2;}
 if(s->stage==2){int absent=!g->process->message_center.pda;int e=ssx3_gameplay_pda_open(g);if(absent&&g->process->message_center.pda)s->pda_created=1;if(e){*error=e;return 0;}s->stage=3;}
 if(s->stage==3){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(g,&state);if(e){*error=e;return 0;}
  if(state){e=ssx3_native_gameplay_viewport_reset(g);if(e){*error=e;return 0;}s->viewport_resume=state==1||state==3;}s->stage=4;}
 if(s->stage==4){if(!hud(s,3,error))return 0;s->hud_inhibited=1;s->stage=5;}
 return 1;
}
static int apply_body(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;struct lodge_prompt *s=(void *)base;*error=0;
 struct ssx3_ui_object *yes=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("yes"));
 struct ssx3_ui_object *no=ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id("no"));
 if(yes)yes->command=0;if(no)no->command=1;
 return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);
}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *base,int value){(void)base;(void)value;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{
 struct lodge_prompt *s=(void *)base;*error=0;
 if(s->viewport_resume){int e=ssx3_native_gameplay_viewport_enable(s->game);if(e){*error=e;return 0;}s->viewport_resume=0;}
 if(s->hud_inhibited){if(!hud(s,4,error))return 0;s->hud_inhibited=0;}
 if(s->pda_close||(s->aborting&&s->pda_created)){int e=ssx3_gameplay_pda_close(s->game);if(e){*error=e;return 0;}s->pda_close=s->pda_created=0;}
 ssx3_ui_context_close_screens(base);s->screen=NULL;return 1;
}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)base;(void)item;(void)index;*error=0;*answer=code==8||code==9?0x100:0x101;return 1;}
static int notify_body(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t event,int *error)
{
 struct lodge_prompt *s=(void *)base;struct ssx3_native_gameplay_state *g=s->game;*error=0;if(!item||(event!=5&&event!=6))return 1;
 if(!g->state_service.current_present||g->state_service.current!=14||!g->state_fourteen.active){*error=EINVAL;return 0;}
 if(s->action_error){*error=s->action_error;return 0;}
 if(event==6||(event==5&&item->command==1)){
  int e=ssx3_gameplay_state_signal_current_ready(g);if(e){*error=e;return 0;}
  if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}
  s->pda_close=1;s->viewport_resume=0;return 1;
 }
 if(item->command!=0)return 1;
 if(!s->action_stage){int e=ssx3_gameplay_state_signal_current_ready(g);if(e){*error=e;return 0;}g->process->frontend->frontend_selection=39;s->action_stage=1;}
 if(s->action_stage==1){struct ssx3_native_replay_stop_outcome result={0};int e=ssx3_native_replay_stop_continue(g->replay,g,s,&result);
  s->replay_pending=result.pending;s->replay_retained=result.retained;if(result.consumed)s->action_stage=2;
  if(e){s->action_error=e;*error=e;return 0;}if(!result.consumed){*error=result.pending?EBUSY:EIO;return 0;}}
 if(s->action_stage==2){int e=ssx3_gameplay_state_request_deferred(g,6,0);if(e){*error=e;return 0;}s->action_stage=3;}
 if(s->action_stage==3){struct ssx3_native_first_state_process *f=g->process->frontend;if(!f->game_loop||!g->process->startup){*error=ENODATA;return 0;}
  if(f->game_loop->next){*error=EBUSY;return 0;}struct ssx3_native_game_state *next=NULL;int native=0;
  struct ssx3_native_startup_state_context context={g->process->startup,f,f->start_services};
  if(!ssx3_native_loading_pre_frontend_construct(&next,&context,&native)){*error=native?native:EIO;return 0;}f->game_loop->next=next;s->action_stage=4;}
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{struct lodge_prompt *s=(void *)base;int ok=activate_body(base,error);if(!ok&&*error&&!s->failure)s->failure=*error;return ok;}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{struct lodge_prompt *s=(void *)base;int ok=apply_body(base,active,error);if(!ok&&*error&&!s->failure)s->failure=*error;return ok;}
static int notify(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t event,int *error)
{struct lodge_prompt *s=(void *)base;int ok=notify_body(base,item,event,error);if(!ok&&*error&&!s->replay_pending&&!s->failure)s->failure=*error;return ok;}
static int transition(struct ssx3_ui_context *base,int requested,int *done,int *error)
{(void)base;(void)requested;*done=0;*error=0;return 1;}
static int defer_menu(struct ssx3_ui_context *base,struct ssx3_ui_menu *menu,struct ssx3_ui_object *item,unsigned action,int *error)
{
 struct lodge_prompt *s=(void *)base;
 if(action!=0||!s->replay_pending||base->input_pending||s->pending_menu||!menu||!menu->selected||!item)return 0;
 s->pending_menu=menu;s->pending_item=item;s->pending_selected=menu->selected;s->pending_action=action;
 s->pending_index=menu->selected_index;s->pending_window=menu->window_start;base->input_pending=1;*error=0;return 1;
}
static int resume_menu(struct ssx3_ui_context *base,int *completed,int *error)
{
 struct lodge_prompt *s=(void *)base;*completed=0;*error=0;
 if(s->aborting){*error=EBUSY;return 0;}
 if(!s->pending_menu||s->pending_menu->selected!=s->pending_selected||
    s->pending_menu->selected_index!=s->pending_index||s->pending_menu->window_start!=s->pending_window||s->pending_index<s->pending_window){*error=EINVAL;return 0;}
 struct ssx3_ui_object *item=s->pending_menu->group.first;
 for(unsigned i=s->pending_index-s->pending_window;i&&item;i--)item=item->next;
 if(item!=s->pending_item){*error=EINVAL;return 0;}
 if(!ssx3_ui_menu_action(s->pending_menu,s->pending_action,error)){
  if((*error==EBUSY||*error==EAGAIN)&&s->replay_pending){*error=0;return 1;}return 0;
 }
 s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;*completed=1;return 1;
}
int ssx3_gameplay_lodge_prompt_is_context(const struct ssx3_ui_context *base){return base&&base->ops==&ops;}
static const struct ssx3_ui_context_ops ops={.pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.update_input=ssx3_native_ui_input_fe_update,
 .defer_menu_action=defer_menu,.resume_menu_action=resume_menu,.menu_query=query,.menu_notify=notify,.draw=ssx3_fe_ui_context_draw_screens};
int ssx3_gameplay_lodge_prompt_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **slot)
{
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->process->callbacks||!g->ui||!slot||*slot)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;int e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;
 struct lodge_prompt *s=calloc(1,sizeof *s);if(!s){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
 ssx3_fe_ui_context_construct((struct ssx3_fe_ui_context *)&s->base,g->ui);s->game=g;s->base.ops=&ops;s->base.allocation_owner=&s->allocation;s->base.destroy_allocation=destroy;
 s->base.state_flags=(uint16_t)((s->base.state_flags&0xc1ffu)|0x100u);
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_ordinary(g->ui,&s->base,0,0);
 if(status!=SSX3_UI_ENGINE_OK){ssx3_native_gameplay_viewport_release_child(g);free(s);return EIO;}*slot=&s->base;return 0;
}
int ssx3_gameplay_lodge_prompt_retire(struct ssx3_ui_context *base)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_lodge_prompt_abort_continue(base,&out);return out.completed&&out.operation_error?out.operation_error:e;}

int ssx3_gameplay_lodge_prompt_abort_continue(struct ssx3_ui_context *base,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!base||base->ops!=&ops||!base->engine)return EINVAL;
 struct lodge_prompt *s=(void *)base;if(!s->game||!s->game->process||!s->game->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->game->process->callbacks))return EPERM;
 if(!s->aborting){s->aborting=1;s->retirement.operation_error=s->failure?s->failure:s->action_error;}
 if(s->replay_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_stop_abort_continue(s->game->replay,s->game,s,&child);
  if(child.operation_error&&!s->retirement.operation_error)s->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=s->retirement;return e?e:EBUSY;}s->replay_pending=s->replay_retained=0;}
 if(s->pending_menu){if(!base->input_pending||base->engine->pending_primary!=base){*out=s->retirement;return EINVAL;}
  s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;base->input_pending=0;base->engine->pending_primary=NULL;}
 *out=s->retirement;
 if(base->retirement_deactivate_pending||base->retirement_notify_pending||base->input_pending||base->activation_pending||base->engine->pending_primary==base)return EBUSY;
 int error=0;if(!close_screens(base,&error)){if(error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=error;*out=s->retirement;return error?error:EBUSY;}
 struct ssx3_sound_cancel_outcome result=s->retirement;
 if(!ssx3_ui_context_retire(base)){*out=s->retirement;return out->cleanup_error?out->cleanup_error:EBUSY;}
 *out=result;out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_lodge_prompt_abort(struct ssx3_ui_context *base,int *consumed)
{if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_lodge_prompt_abort_continue(base,&out);*consumed=out.completed;return out.operation_error?out.operation_error:e;}
