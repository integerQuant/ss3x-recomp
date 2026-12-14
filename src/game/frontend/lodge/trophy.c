#include "frontend/lodge/trophy.h"
#include "frontend/mountain/mountain_data.h"
#include "frontend/mountain/mountain_peak_ui.h"
#include "frontend/mountain/mountain_trophy_ui.h"
#include "frontend/mountain/mountain_trophy_images.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include "frontend/mountain/map.h"
struct ssx3_fe_trophy {
 struct ssx3_fe_ui_context context;struct ssx3_fe_trophy **slot;struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;struct ssx3_ui_context *successor;struct ssx3_ui_object *bitmap,*stats;
 struct ssx3_mountain_trophy_images images;unsigned player,peak,kind,activation,return_phase;int selected,activation_error;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_trophy *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;int e=0;struct ssx3_fe_trophy *v=o;return ssx3_fe_trophy_close(&v,&e);}
int ssx3_fe_trophy_construct(struct ssx3_fe_trophy **slot,struct ssx3_native_first_state *f,uint8_t player,unsigned peak,unsigned kind,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->process->process_context||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor||!f->process->files||!f->process->renderer||!f->process->file_priority||player>=2||peak>=3||kind>=4){*error=EINVAL;return 0;}
 if(!ssx3_process_callbacks_is_actor(f->process->process_context->callbacks)){*error=EPERM;return 0;}
 if(kind==2&&f->process->process_context->gameplay){*error=ENOTSUP;return 0;}
 struct ssx3_fe_trophy *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);ssx3_mountain_trophy_images_init(&o->images);o->slot=slot;o->frontend=f;o->player=player;o->peak=peak;o->kind=kind;o->selected=-1;
 o->context.base.identity=45;o->context.base.equipment_category=(int8_t)player;o->context.base.ops=&ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;
 *slot=o;*f->process->selected_cursor=-1;
 if(!ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&o->context.base.controller_mask,error))return 0;
 struct ssx3_character_process *characters=NULL;int32_t character=-1;
 if(!ssx3_game_services_characters(f->process->services,&characters,error)||!ssx3_game_services_current_character(f->process->services,player,&character,error)||!ssx3_game_services_capture_current_selection(f->process->services,error))return 0;
 if(character<0||character>=10){*error=EINVAL;return 0;}
 return ssx3_mountain_trophy_images_start(&o->images,&f->scene_assets,f->process->files,f->process->renderer,characters,(unsigned)character,peak,kind,f->process->file_priority,error);
}
int ssx3_fe_trophy_ready(const struct ssx3_fe_trophy *o){return o&&o->images.manager&&!o->images.pending&&!o->images.first_error;}
struct ssx3_ui_context *ssx3_fe_trophy_ui(struct ssx3_fe_trophy *o){return o?&o->context.base:NULL;}
int ssx3_fe_trophy_close(struct ssx3_fe_trophy **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_trophy *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}if(o->successor&&(o->successor->registered||!ssx3_ui_context_retire(o->successor))){*error=EBUSY;return 0;}o->successor=NULL;
 if(o->images.manager&&!ssx3_mountain_trophy_images_close(&o->images,error)){if(o->images.manager)return 0;if(!o->context.base.engine->native_error)o->context.base.engine->native_error=*error?*error:EIO;}
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static const struct ssx3_frontend_map_catalog *catalog(struct ssx3_fe_trophy *o)
{return &o->frontend->process->process_context->game_mode.map_catalog;}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 if(!error)return 0;*error=0;if(!v){*error=EINVAL;return 0;}struct ssx3_fe_trophy *o=(void *)base;uint32_t id=v->identifier;
 if(id==ssx3_ui_name_id("bitmap")){o->bitmap=v;return ssx3_mountain_trophy_image(v,&o->images,o->frontend->process->services,catalog(o),o->player,o->peak,o->kind,o->selected,error);}
 if(id==ssx3_ui_name_id("stats")){o->stats=v;ssx3_ui_object_set_visible(v,0);return 1;}
 if(id==ssx3_ui_name_id("screentitle")){
  static const char *const names[]={"kT_TITLERaceTrophy","kT_TITLEFSTrophy","kT_TITLEExploreTrophy","kT_TITLEEarningsTrophy"};
  if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(names[o->kind]);v->flags&=~UINT32_C(4);return 1;
 }
 unsigned count=0;while(count<5&&catalog(o)->score_requirements[o->peak][o->kind][count][0]>=0)++count;
 for(unsigned i=0;i<6;i++){
  char name[24];if(!i)snprintf(name,sizeof name,"trophy");else snprintf(name,sizeof name,"event_%u",i-1);
  if(id==ssx3_ui_name_id(name)){v->command=i;if(i>count){ssx3_ui_object_set_visible(v,0);v->flags|=UINT32_C(0x20);return 1;}
   if(!i){const struct ssx3_character_reward *reward=NULL;int complete=0;if(!ssx3_mountain_peak_reward(o->frontend->process->services,catalog(o),o->player,o->peak,o->kind,&reward,&complete,error))return 0;
    if(!reward->text[0]||!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(reward->text[0]);v->flags&=~UINT32_C(4);return 1;}
   return ssx3_mountain_peak_goal_label(base->engine,v,catalog(o),o->peak,o->kind,i-1,error);
  }
  snprintf(name,sizeof name,"%utext blocks",i);if(id==ssx3_ui_name_id(name)&&i>count){ssx3_ui_object_set_visible(v,0);v->flags|=UINT32_C(0x20);return 1;}
 }
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{struct ssx3_fe_trophy *o=(void *)base;if(o->activation_error){*error=o->activation_error;return 0;}
 if(!o->activation){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("127trophyroom"),o->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;o->activation_error=*error;return 0;}o->activation=1;}
 if(o->activation==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->activation=2;}return 1;}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error)
{(void)b;(void)request;*complete=0;*error=0;return 1;}
static int poll(struct ssx3_ui_context *b,int *complete,int *error)
{(void)b;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *b,int value,int *error)
{(void)value;return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static void deactivate(struct ssx3_ui_context *base,int value)
{(void)value;struct ssx3_fe_trophy *o=(void *)base;struct ssx3_ui_object *v=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(v){uint8_t *p=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,45,&p)){if(!base->engine->native_error)base->engine->native_error=EINVAL;return;}*p=((struct ssx3_ui_menu *)v)->selected_index;}}
static int close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_trophy *o=(void *)base;ssx3_ui_context_close_screens(base);o->screen=NULL;o->bitmap=o->stats=NULL;o->activation=0;o->activation_error=0;return 1;}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)base;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=(code==6||code==8||code==9)?0x100:0x101;return 1;}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!v)return 1;struct ssx3_fe_trophy *o=(void *)base;
 if(code==1){o->selected=(int)v->command;
  if(o->bitmap&&!ssx3_mountain_trophy_image(o->bitmap,&o->images,o->frontend->process->services,catalog(o),o->player,o->peak,o->kind,o->selected,error))return 0;
  return !o->stats||ssx3_mountain_trophy_stats(o->stats,base->engine,o->frontend->process->text_globals,o->frontend->process->services,catalog(o),o->player,o->peak,o->kind,o->selected,error);
 }
 if(code!=6)return 1;if(o->bitmap)ssx3_ui_object_set_visible(o->bitmap,0);
 if(!o->return_phase){if(!ssx3_fe_delegate_create_back(o->frontend,base,o->peak,&o->successor,error))return 0;o->return_phase=1;}
 if(o->return_phase==1&&o->successor){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(base->engine,o->successor);if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}o->successor=NULL;o->return_phase=2;}return 1;
}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_trophy *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0,changed=0;int32_t controller=-1;
 if(o->images.pending){if(!ssx3_mountain_trophy_images_poll(&o->images,&changed,&error))goto fail;
  if(changed&&o->bitmap&&!ssx3_mountain_trophy_image(o->bitmap,&o->images,p->services,catalog(o),o->player,o->peak,o->kind,o->selected,&error))goto fail;}
 *p->selected_cursor=-1;if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{struct ssx3_fe_trophy *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,r,banks);int32_t controller=*o->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,r,banks,1u<<(unsigned)controller,&error)){if(!base->engine->native_error)base->engine->native_error=error?error:EIO;ssx3_renderer_native_fail(r);}}}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t v){(void)b;(void)s;(void)v;return 0;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.configure_node=configure,.update_input=input,.draw=draw,.handle_command=command,.menu_query=query,.menu_notify=notice};
