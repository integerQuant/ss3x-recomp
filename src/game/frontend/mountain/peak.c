#include "frontend/mountain/peak.h"
#include "frontend/mountain/mountain_peak_ui.h"
#include "frontend/mountain/mountain_data.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "services/game/game_services.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_fe_peak {
 struct ssx3_fe_ui_context context;struct ssx3_fe_peak **slot;struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;struct ssx3_ui_context *successor;struct ssx3_mountain_peak_ui ui;
 unsigned player,peak,activation,return_phase;int activation_error;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_peak *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;int e=0;struct ssx3_fe_peak *v=o;return ssx3_fe_peak_close(&v,&e);}
int ssx3_fe_peak_construct(struct ssx3_fe_peak **slot,struct ssx3_native_first_state *f,uint8_t player,unsigned peak,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->process->process_context||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor||player>=2||peak>=3){*error=EINVAL;return 0;}
 if(!ssx3_process_callbacks_is_actor(f->process->process_context->callbacks)){*error=EPERM;return 0;}
 /* 53620's active-gameplay collectibles branch needs its real world owner.
  * Peak configures all four trophies on open, so admission waits for it. */
 struct ssx3_character_process *characters=NULL;struct ssx3_native_gameplay_state *gameplay=NULL;unsigned character=0;
 if(!ssx3_game_services_peak_room_inputs(f->process->services,player,&characters,&character,&gameplay,error))return 0;
 if(gameplay){*error=ENOTSUP;return 0;}
 struct ssx3_fe_peak *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->slot=slot;o->frontend=f;o->player=player;o->peak=peak;
 o->context.base.identity=44;o->context.base.equipment_category=(int8_t)player;o->context.base.ops=&ops;
 o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;
 *slot=o;*f->process->selected_cursor=-1;
 if(!ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&o->context.base.controller_mask,error))return 0;
 return 1;
}
struct ssx3_ui_context *ssx3_fe_peak_ui(struct ssx3_fe_peak *o){return o?&o->context.base:NULL;}
int ssx3_fe_peak_close(struct ssx3_fe_peak **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_peak *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}
 if(o->successor&&(o->successor->registered||!ssx3_ui_context_retire(o->successor))){*error=EBUSY;return 0;}o->successor=NULL;
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static const struct ssx3_frontend_map_catalog *catalog(struct ssx3_fe_peak *o)
{return &o->frontend->process->process_context->game_mode.map_catalog;}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{struct ssx3_fe_peak *o=(void *)base;return ssx3_mountain_peak_configure(&o->ui,base->engine,v,o->frontend->process->services,catalog(o),o->player,o->peak,error);}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_peak *o=(void *)base;if(o->activation_error){*error=o->activation_error;return 0;}
 if(!o->activation){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("126peakroom"),o->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;o->activation_error=*error;return 0;}o->activation=1;}
 if(o->activation==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->activation=2;}return 1;
}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error)
{(void)b;(void)request;*complete=0;*error=0;return 1;}
static int poll(struct ssx3_ui_context *b,int *complete,int *error)
{(void)b;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *base,int value,int *error)
{(void)value;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);}
static void deactivate(struct ssx3_ui_context *base,int value)
{
 (void)value;struct ssx3_fe_peak *o=(void *)base;struct ssx3_ui_object *v=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(v){uint8_t *p=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,44,&p)){if(!base->engine->native_error)base->engine->native_error=EINVAL;return;}*p=((struct ssx3_ui_menu *)v)->selected_index;}
}
static int close_screens(struct ssx3_ui_context *base,int *error)
{struct ssx3_fe_peak *o=(void *)base;if(!error)return 0;*error=0;ssx3_ui_context_close_screens(base);o->screen=NULL;memset(&o->ui,0,sizeof o->ui);o->activation=0;o->activation_error=0;return 1;}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{
 (void)index;if(!answer||!error)return 0;*error=0;*answer=0x101;struct ssx3_fe_peak *o=(void *)base;
 if(code==6){if(!v||!v->definition||v->definition->node_kind!=3||!((struct ssx3_ui_menu *)v)->selected){*error=EINVAL;return 0;}
  unsigned kind=((struct ssx3_ui_menu *)v)->selected->command;const struct ssx3_character_reward *reward=NULL;int complete=0;
  if(!ssx3_mountain_peak_reward(o->frontend->process->services,catalog(o),o->player,o->peak,kind,&reward,&complete,error))return 0;if(!complete)*answer=0x10;
 }else if(code==8||code==9)*answer=0x100;return 1;
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!v)return 1;struct ssx3_fe_peak *o=(void *)base;unsigned kind=v->command;
 if(code==1)return ssx3_mountain_peak_help(&o->ui,o->frontend->process->services,catalog(o),o->player,o->peak,kind,error)&&
  ssx3_mountain_peak_refresh(&o->ui,base->engine,o->frontend->process->services,catalog(o),o->player,o->peak,kind,error);
 if(code!=5&&code!=6)return 1;
 if(!o->return_phase){if(code==5){const struct ssx3_character_reward *reward=NULL;int complete=0;
   if(!ssx3_mountain_peak_reward(o->frontend->process->services,catalog(o),o->player,o->peak,kind,&reward,&complete,error))return 0;if(!complete)return 1;}
  else for(unsigned i=0;i<4;i++)if(o->ui.trophies[i])ssx3_ui_object_set_visible(o->ui.trophies[i],0);
  uint32_t argument=(o->peak<<16)|kind;
  int ok=code==5?ssx3_fe_delegate_create_next(o->frontend,base,argument,&o->successor,error):ssx3_fe_delegate_create_back(o->frontend,base,argument,&o->successor,error);
  if(!ok)return 0;o->return_phase=1;}
 if(o->return_phase==1&&o->successor){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(base->engine,o->successor);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}o->successor=NULL;o->return_phase=2;}
 return 1;
}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_peak *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_peak *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,r,banks);int32_t controller=*o->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,r,banks,1u<<(unsigned)controller,&error)){if(!base->engine->native_error)base->engine->native_error=error?error:EIO;ssx3_renderer_native_fail(r);}}
}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t v)
{(void)b;(void)s;(void)v;return 0;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.configure_node=configure,.update_input=input,.draw=draw,.handle_command=command,.menu_query=query,.menu_notify=notice};
