#include "frontend/lodge/rewards_room.h"
#include "frontend/lodge/rewards_data.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "services/game/game_music.h"
#include "frontend/riders/character_process.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
struct ssx3_fe_rewards_room {struct ssx3_fe_ui_context context;struct ssx3_fe_rewards_room **slot;
 struct ssx3_native_first_state *frontend;struct ssx3_ui_screen *screen;struct ssx3_ui_context *successor;
 struct ssx3_character_process *characters;int32_t character;uint8_t player;unsigned phase,return_phase;int error;};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_rewards_room *o=(void *)base;if(!o||!o->frontend||owner!=&o->frontend->context_owner)return 0;int error=0;struct ssx3_fe_rewards_room *v=o;return ssx3_fe_rewards_room_close(&v,&error);}
int ssx3_fe_rewards_room_construct(struct ssx3_fe_rewards_room **slot,struct ssx3_native_first_state *f,uint8_t player,int *error)
{
 if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor||player>=2){*error=EINVAL;return 0;}
 struct ssx3_fe_rewards_room *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->slot=slot;o->frontend=f;o->player=player;
 o->context.base.identity=46;o->context.base.equipment_category=(int8_t)player;o->context.base.ops=&ops;
 o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;*f->process->selected_cursor=-1;*slot=o;
 if(!ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&o->context.base.controller_mask,error)||
    !ssx3_game_services_characters(f->process->services,&o->characters,error)||
    !ssx3_game_services_current_character(f->process->services,player,&o->character,error))return 0;
 if(o->character<0||o->character>=10){*error=EINVAL;return 0;}return 1;
}
struct ssx3_ui_context *ssx3_fe_rewards_room_ui(struct ssx3_fe_rewards_room *o){return o?&o->context.base:NULL;}
int ssx3_fe_rewards_room_close(struct ssx3_fe_rewards_room **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_rewards_room *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}
 if(o->successor&&o->return_phase<2){if(o->successor->registered||!ssx3_ui_context_retire(o->successor)){*error=EBUSY;return 0;}o->successor=NULL;}
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 if(!error)return 0;*error=0;if(!v){*error=EINVAL;return 0;}struct ssx3_fe_rewards_room *o=(void *)base;
 static const struct {const char *name;unsigned kind;} actions[]={{"art",5},{"video",6},{"poster",3},{"toys",7},{"trading cards",4},{"cheat character",8}};
 for(unsigned i=0;i<6;i++)if(v->identifier==ssx3_ui_name_id(actions[i].name)){v->command=actions[i].kind;return 1;}
 static const unsigned order[]={5,3,7,4,8,6};
 for(unsigned i=0;i<6;i++){char name[16];snprintf(name,sizeof name,"txtmdl_%u",i);if(v->identifier!=ssx3_ui_name_id(name))continue;
  if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}uint32_t count=0,total=0;
  if(!ssx3_fe_rewards_counts(o->characters,o->player,(unsigned)o->character,order[i],&count,&total,error))return 0;
  char text[32];int n=snprintf(text,sizeof text,"%u / %u",count,total);if(n<0||(size_t)n>=sizeof text){*error=EOVERFLOW;return 0;}
  uint16_t wide[32];for(int j=0;j<=n;j++)wide[j]=(uint8_t)text[j];struct ssx3_ui_text *t=(void *)v;t->text_key=0;
  return ssx3_ui_text_set_wide(t,wide,(size_t)n,&ssx3_native_process_ui_text.separator,error);
 }return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_rewards_room *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(o->error){*error=o->error;return 0;}if(!o->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("128rewardsroom"),p->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto fail;}o->phase=2;}
 if(o->phase==2){if(!p->audio||!ssx3_native_game_audio_set_mode(p->audio,6,error))goto fail;o->phase=3;}return 1;
fail:o->error=*error?*error:EIO;return 0;
}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error){(void)b;(void)request;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int poll(struct ssx3_ui_context *b,int *complete,int *error){(void)b;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *b,int value,int *error)
{(void)value;struct ssx3_fe_rewards_room *o=(void *)b;
 struct ssx3_ui_object *v=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(v){uint8_t *preference=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,46,&preference)){*error=EINVAL;return 0;}
  if(!ssx3_ui_menu_select_index((void *)v,*preference,error))return 0;}
 return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static void deactivate(struct ssx3_ui_context *b,int value)
{(void)value;struct ssx3_fe_rewards_room *o=(void *)b;if(!o->screen)return;
 struct ssx3_ui_object *v=ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu"));if(!v)return;
 uint8_t *preference=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,46,&preference)){
  if(!b->engine->native_error)b->engine->native_error=EINVAL;return;}
 *preference=((struct ssx3_ui_menu *)v)->selected_index;}

static int close_screens(struct ssx3_ui_context *b,int *error){if(!error)return 0;*error=0;struct ssx3_fe_rewards_room *o=(void *)b;ssx3_ui_context_close_screens(b);o->screen=NULL;o->phase=0;return 1;}
static int parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t code,int *error){(void)b;(void)child;(void)code;*error=0;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t command){(void)b;(void)s;(void)command;return 0;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code==8||code==9?0x100u:0x101u;return 1;}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!v||!(code==5||code==6))return 1;struct ssx3_fe_rewards_room *o=(void *)base;
 if(o->error){*error=o->error;return 0;}
 if(!o->return_phase){int ok=code==5?ssx3_fe_delegate_create_next(o->frontend,base,v->command,&o->successor,error):ssx3_fe_delegate_create_back(o->frontend,base,v->command,&o->successor,error);
  if(!ok){o->error=*error?*error:EIO;return 0;}o->return_phase=1;}
 if(o->return_phase==1&&o->successor){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(base->engine,o->successor);if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;o->error=*error;return 0;}o->return_phase=2;}
 return 1;
}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_rewards_room *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{struct ssx3_fe_rewards_room *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);int32_t c=*o->frontend->process->selected_cursor;
 if(c!=-1){int error=0;if(c<0||c>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,renderer,banks,1u<<(unsigned)c,&error))if(!renderer->native_error)renderer->native_error=error?error:EIO;}}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,.update_input=input,.draw=draw,.handle_command=command,.configure_node=configure,.menu_query=query,.menu_notify=notice};
