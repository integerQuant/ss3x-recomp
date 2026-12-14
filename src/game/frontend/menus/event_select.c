#include "frontend/menus/event_select.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "services/modes/game_mode.h"
#include "services/game/game_music.h"
#include "frontend/mountain/map.h"
#include "frontend/mountain/map_ui.h"
#include "rendering/textures/map_textures.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/input.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/controller_overlay.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdlib.h>

struct ssx3_fe_event_select {
 struct ssx3_fe_ui_context context;
 struct ssx3_fe_event_select **slot;
 struct ssx3_native_first_state *frontend;
 struct ssx3_frontend_map_ui_state map;
 struct ssx3_frontend_map_image image;
 struct ssx3_ui_context *successor;
 unsigned phase,apply_phase,close_phase,return_phase,transition_phase,map_started;
 int8_t player;
};
static const struct ssx3_ui_context_ops ops;
static int close_screens(struct ssx3_ui_context *,int *);
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_event_select *o=(void *)base;if(!o||!o->frontend||owner!=&o->frontend->context_owner)return 0;
 int error=0;struct ssx3_fe_event_select *v=o;return ssx3_fe_event_select_close(&v,&error);}
int ssx3_fe_event_select_construct(struct ssx3_fe_event_select **slot,struct ssx3_native_first_state *f,struct ssx3_map_textures *textures,int8_t player,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->ui_engine||!f->process||!f->process->process_context||
    !f->process->services||!f->process->selected_cursor||!f->fe_delegate||!textures){*error=EINVAL;return 0;}
 struct ssx3_fe_event_select *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->slot=slot;o->frontend=f;o->player=player;o->image.slot=-1;
 o->map.textures=textures;o->context.base.identity=19;o->context.base.equipment_category=player;o->context.base.ops=&ops;
 o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;
 *f->process->selected_cursor=-1;*slot=o;return 1;
}
struct ssx3_ui_context *ssx3_fe_event_select_context(struct ssx3_fe_event_select *o){return o?&o->context.base:NULL;}
int ssx3_fe_event_select_close(struct ssx3_fe_event_select **slot,int *error)
{
 if(!slot||!error)return 0;*error=0;struct ssx3_fe_event_select *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}
 /* Before registration, the caller retains the real successor allocation.
  * Retire that child directly; the outer engine may already be retiring us. */
 if(o->return_phase<5&&o->successor){
  if(o->successor->registered||!ssx3_ui_context_retire(o->successor)){*error=EBUSY;return 0;}
  o->successor=NULL;
 }
 if(!close_screens(&o->context.base,error))return 0;
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_event_select *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 struct ssx3_game_mode_process *mode=&p->process_context->game_mode;
 if(!o->phase){if(!mode->prepared||!o->map.textures||!p->locale){*error=ENODEV;return 0;}
  o->map.catalog=&mode->map_catalog;o->map.mode=mode;o->map.services=p->services;o->map.locale=p->locale;
  o->map.image=&o->image;
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&o->map.map,base,ssx3_ui_name_id("Map"),p->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->map.map->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->phase=2;}
 if(o->phase==2){enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&o->map.background,base,ssx3_ui_name_id("femap_template"),p->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}o->phase=3;}
 if(o->phase==3){if(ssx3_ui_event_enqueue(&o->map.background->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->phase=4;}
 if(o->phase==4){mode->map_context_kind=0;if(!mode->map_retained)mode->map_stage=0;
  if(!ssx3_frontend_map_set_tab(o->map.map,&o->map.tab,0,error))return 0;
  int e=ssx3_frontend_map_image_open(&o->image,o->map.textures);if(e){*error=e;return 0;}o->map_started=1;
  struct ssx3_ui_object *v=ssx3_ui_graph_find(&o->map.map->graph,ssx3_ui_name_id("MapPic"));
  if(!v||!v->definition||v->definition->node_kind!=1){*error=EINVAL;return 0;}
  o->map.sprite=(void *)v;ssx3_ui_object_set_visible(v,0);o->phase=5;}
 if(o->phase==5){struct ssx3_frontend_map_peaks peaks;
  if(!ssx3_frontend_map_refresh_peaks(&peaks,p->services,mode->selection.session,error))return 0;
  for(unsigned i=0;i<3;i++)o->map.unavailable_peaks[i]=peaks.unavailable[i];
  o->map.unavailable_goals[0]=o->map.unavailable_goals[1]=1;o->map.unavailable_goals[2]=o->map.unavailable_goals[3]=0;
  if(!ssx3_frontend_map_refresh_stage(&o->map,error))return 0;o->phase=6;}
 if(o->phase==6){int e=ssx3_frontend_map_image_select(&o->image,o->map.textures,mode->map_stage,mode->map_peak);if(e){*error=e;return 0;}o->phase=7;}
 if(o->phase==7){if(!ssx3_frontend_map_refresh_confirmation(&o->map,error))return 0;o->phase=8;}
 if(o->phase==8){static const char *const names[]={"femaptab back","maptab","pdaart","PEAKno","pdaPEAKno back","fePEAKno back","SP_GameInfo","HelpText","peak1outline","peak2outline","peak3outline   ","P1you are here","P2you are here","P3you are here","SP_InfoDataTitle"};
  for(unsigned i=0;i<sizeof names/sizeof *names;i++){struct ssx3_ui_object *v=ssx3_ui_context_find(base,ssx3_ui_name_id(names[i]));if(v)ssx3_ui_object_set_visible(v,0);}o->phase=9;}
 if(o->phase==9){uint8_t mask=0,other=0;
  if(o->player>=0){if(!ssx3_fe_ui_delegate_player_controller(o->frontend->fe_delegate,(unsigned)o->player,&mask,error))return 0;}
  else {if(!ssx3_fe_ui_delegate_player_controller(o->frontend->fe_delegate,0,&mask,error)||
           !ssx3_fe_ui_delegate_player_controller(o->frontend->fe_delegate,1,&other,error))return 0;mask|=other;}
  base->controller_mask=mask;o->phase=10;}
 return 1;
}
static int transition(struct ssx3_ui_context *base,int request,int *complete,int *error)
{
 if(!complete||!error)return 0;*complete=0;*error=0;
 struct ssx3_fe_event_select *o=(void *)base;
 /* 8D540 tail-calls BCB20. Its AL is always zero; request controls
  * the effectful stage, locations, detail, and tab updates. */
 if(request&&!ssx3_frontend_map_change_stage(&o->map,o->map.mode->map_stage,error))return 0;
 return 1;
}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *base,int value){(void)base;(void)value;}
static int apply(struct ssx3_ui_context *base,int value,int *error)
{
 (void)value;struct ssx3_fe_event_select *o=(void *)base;
 if(!o->apply_phase){if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;o->apply_phase=1;}
 if(o->apply_phase==1){if(!ssx3_frontend_map_set_stage(&o->map,o->map.mode->map_stage,error))return 0;o->apply_phase=2;}
 if(o->apply_phase==2){if(!o->frontend->process->audio){*error=ENODEV;return 0;}
  if(!ssx3_native_game_audio_map_enter(o->frontend->process->audio,error))return 0;o->apply_phase=0;}
 return 1;
}
static int close_screens(struct ssx3_ui_context *base,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_event_select *o=(void *)base;
 if(!o->close_phase){ssx3_ui_context_close_screens(base);o->map.map=o->map.background=NULL;o->map.sprite=NULL;o->close_phase=1;}
 if(o->close_phase==1&&o->image.owned){int e=ssx3_frontend_map_image_close(&o->image,o->map.textures);if(e){*error=e;return 0;}}
 if(o->close_phase==1)o->close_phase=2;
 if(o->close_phase==2){if(o->map_started){if(!o->frontend->process->audio){*error=ENODEV;return 0;}
   if(!ssx3_native_game_audio_map_leave(o->frontend->process->audio,error))return 0;}o->close_phase=3;}
 return 1;
}
/* 8D530/B6570: initialize the real peak menu selection during node admission. */
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 if(!error)return 0;*error=0;if(!object){*error=EINVAL;return 0;}
 struct ssx3_fe_event_select *o=(void *)base;
 /* B6570 obtains the real kind-0 service even for other nodes. */
 if(!o->frontend||!o->frontend->process||!ssx3_game_services_map_image_access(o->frontend->process->services,error))return 0;
 if(object->identifier!=ssx3_ui_name_id("SP_PeakList"))return 1;
 if(!object->definition||object->definition->node_kind!=3||!o->frontend||!o->frontend->process||!o->frontend->process->process_context){*error=EINVAL;return 0;}
 int kind=o->frontend->process->process_context->game_mode.map_context_kind;
 if(kind!=0&&kind!=1){*error=ENOTSUP;return 0;}
 return ssx3_ui_menu_select_index((void *)object,2,error);
}
static int parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;if(!error)return 0;*error=0;return 1;}
static int command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t value)
{(void)base;(void)screen;(void)value;return 0;}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)base;(void)object;(void)index;if(!answer||!error)return 0;*error=0;*answer=(code==6||code==8||code==9)?0:0x101;return 1;}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_event_select *o=(void *)base;
 if(!o->return_phase){int next=0;if(!ssx3_frontend_map_notice(&o->map,object,code,&next,error))return 0;
  if(!next)return 1;o->return_phase=1;}
 if(o->return_phase==1){if(!object){*error=EINVAL;return 0;}
  int okay=code==5?ssx3_fe_delegate_create_next(o->frontend,base,object->command,&o->successor,error):
   ssx3_fe_delegate_create_back(o->frontend,base,object->command,&o->successor,error);
  if(!okay)return 0;if(!o->successor){o->return_phase=0;return 1;}o->return_phase=2;}
 if(o->return_phase==2){struct ssx3_fe_transition_context *t=o->frontend->fe_delegate->transition_context;
  if(t&&!ssx3_fe_transition_show_whitefade(t,&o->transition_phase,error))return 0;o->return_phase=3;}
 if(o->return_phase==3){const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&o->map.map->actions,ssx3_ui_name_id("TransitionOut"));
  if(a&&a->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&o->map.map->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->return_phase=4;}
 if(o->return_phase==4){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(base->engine,o->successor);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}o->return_phase=5;}
 return 1;
}
static int update(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_event_select *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 int error=0;*p->selected_cursor=-1;
 if(!ssx3_game_services_ensure(p->services,&error))goto failed;
 unsigned first=o->player>=0?(unsigned)o->player:0,count=o->player>=0?1:(p->process_context->game_mode.selection.session==2?2:0);
 for(unsigned n=0;n<count;n++){int32_t controller=-1;
  if(!ssx3_game_services_active_controller(p->services,first+n,&controller,&error))goto failed;
  if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto failed;}
   if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device)){*p->selected_cursor=controller;break;}}}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto failed;}
 if(!ssx3_game_services_map_image_access(p->services,&error))goto failed;
 if(!o->map.sprite){error=EINVAL;goto failed;}
 error=ssx3_frontend_map_image_update(&o->image,o->map.textures,o->map.background,o->map.sprite,
  o->map.mode->map_stage,o->map.mode->map_context_kind,o->map.mode->map_peak,o->map.tab,o->map.closing);
 if(error)goto failed;return 1;
failed:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
/* 8D5A0/BC370 runs after the selected controller's screen dispatch. */
static int post_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *error)
{
 if(!error)return 0;*error=0;struct ssx3_fe_event_select *o=(void *)base;int pressed=0;
 if(!ssx3_native_ui_input_action(input,0x72,&pressed)){*error=EIO;return 0;}
 if(!pressed&&!ssx3_native_ui_input_action(input,0x73,&pressed)){*error=EIO;return 0;}
 if(!pressed)return 1;
 struct ssx3_frontend_map_ui_state *s=&o->map;struct ssx3_game_mode_process *m=s->mode;
 if(!m){*error=EINVAL;return 0;}
 if(m->map_stage==0){
  if(!ssx3_frontend_map_refresh_peak(s->map,s->background,s->catalog,s->services,s->unavailable_peaks,
       m->map_stage,m->map_context_kind,s->hidden,error))return 0;
  return ssx3_frontend_map_refresh_stage(s,error);
 }
 if(m->map_stage==1){
  if(!ssx3_frontend_map_refresh_group(s->map,s->background,s->catalog,s->services,m->map_peak,
       m->map_stage,m->map_context_kind,error))return 0;
  return ssx3_frontend_map_refresh_stage(s,error);
 }
 if(m->map_stage==2)return ssx3_frontend_map_refresh_location(s->map,s->background,s->catalog,s->services,m,
  s->locale,m->map_peak,m->map_group,m->map_stage,m->map_context_kind,s->hidden,s->unavailable,error);
 return 1;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_event_select *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 int32_t controller=*o->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,renderer,banks,1u<<(unsigned)controller,&error))
  if(!renderer->native_error){if(error)renderer->native_error=error;else ssx3_renderer_native_fail(renderer);}}
}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,
 .update_input=update,.post_screen_input=post_input,.configure_node=configure,.handle_command=command,.draw=draw,.menu_query=query,.menu_notify=notice};
