#include "frontend/riders/rider_bio.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/process/process_callbacks.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/selector.h"
#include "frontend/ui/text.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text_list.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_fe_rider_bio {
 struct ssx3_fe_ui_context context;
 struct ssx3_fe_rider_bio **slot;
 struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_context *return_context;
 struct ssx3_character_process *characters;
 int32_t character;
 uint8_t player,tab;
 unsigned activate_phase,heading_count,return_phase;
 int activation_error;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_rider_bio *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;int e=0;struct ssx3_fe_rider_bio *v=o;return ssx3_fe_rider_bio_close(&v,&e);}
int ssx3_fe_rider_bio_construct(struct ssx3_fe_rider_bio **slot,struct ssx3_native_first_state *f,uint8_t player,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor||!f->process->process_context||player>=2){*error=EINVAL;return 0;}
 if(!ssx3_process_callbacks_is_actor(f->process->process_context->callbacks)){*error=EPERM;return 0;}
 struct ssx3_fe_rider_bio *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->frontend=f;o->slot=slot;o->player=player;
 o->context.base.identity=15;o->context.base.equipment_category=(int8_t)player;o->context.base.ops=&ops;
 o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;*slot=o;*f->process->selected_cursor=-1;
 if(!ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&o->context.base.controller_mask,error))return 0;
 return 1;
}
struct ssx3_ui_context *ssx3_fe_rider_bio_ui(struct ssx3_fe_rider_bio *o){return o?&o->context.base:NULL;}
int ssx3_fe_rider_bio_close(struct ssx3_fe_rider_bio **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_rider_bio *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}ssx3_ui_context_close(&o->context.base);
 if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static struct ssx3_ui_object *find(struct ssx3_fe_rider_bio *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static void visible(struct ssx3_fe_rider_bio *o,const char *name,int enabled)
{struct ssx3_ui_object *v=find(o,name);if(v)ssx3_ui_object_set_visible(v,enabled);}
static int portraits(struct ssx3_fe_rider_bio *o,int *error)
{
 static const char *const names[]={"moby","kaori","aeriel","mac","zoe","grommet","elise","roco","psymon","deiter"};
 if(o->character<0||o->character>=10){*error=EINVAL;return 0;}
 for(unsigned i=0;i<10;i++){char small[24];snprintf(small,sizeof small,"%s_s",names[i]);visible(o,names[i],(int)i==o->character);visible(o,small,(int)i==o->character);}
 return 1;
}
static int refresh(struct ssx3_fe_rider_bio *,int *);
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_rider_bio *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(o->activation_error){*error=o->activation_error;return 0;}
 if(!o->activate_phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("14rid_prof"),p->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;o->activation_error=*error;return 0;}o->activate_phase=1;}
 if(o->activate_phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->activate_phase=2;}
 if(o->activate_phase==2){struct ssx3_ui_object *v=find(o,"ListBox0000");
  if(v){if(!v->definition||v->definition->node_kind!=2){*error=EINVAL;return 0;}struct ssx3_ui_selector *selector=(void *)v;
   static const char *const keys[]={"kT_14Heading1","kT_14Heading2","kT_14Heading3","kT_14Heading4"};
   while(o->heading_count<4){if(!ssx3_ui_selector_add_locale(selector,ssx3_ui_name_id(keys[o->heading_count]),0,error))return 0;++o->heading_count;}}
  o->activate_phase=3;}
 if(o->activate_phase==3){if(!ssx3_game_services_characters(p->services,&o->characters,error)||!ssx3_game_services_current_character(p->services,o->player,&o->character,error)||!ssx3_game_services_capture_current_selection(p->services,error))return 0;
  o->tab=0;o->activate_phase=4;}
 if(o->activate_phase==4){if(!refresh(o,error)||!portraits(o,error))return 0;o->activate_phase=5;}
 return 1;
}
/* 99030/993E0/99950 use these authored key arrays; every original entry is
 * kT_<family><one-based row><character>. No profile values are synthesized. */
static int refresh(struct ssx3_fe_rider_bio *o,int *error)
{
 static const char *const character[]={"Moby","Kaori","Allegra","Mac","Zoe","Griff","Elise","Nate","Psymon","Viggo"};
 static const char *const groups[]={"DNALabels","DNAText","FavesLabels","FavesText","QNALabels","QNAText","BIOAutoScrollText","vertical dash","horizontal dash"};
 if(o->character<0||o->character>=10||o->tab>3){*error=EINVAL;return 0;}
 for(unsigned i=0;i<9;i++){int show=o->tab==0?(i<2||i>=7):o->tab==1?(i==2||i==3||i>=7):o->tab==2?(i==4||i==5):i==6;visible(o,groups[i],show);}
 if(o->tab==3){struct ssx3_ui_object *v=find(o,"BIOAutoScrollText");if(!v)return 1;
  if(!v->definition||v->definition->node_kind!=16){*error=EINVAL;return 0;}
  const char *name=ssx3_character_name(o->characters,o->character,0);if(!name){*error=ENODATA;return 0;}
  char key[64];int n=snprintf(key,sizeof key,"kT_FULLBIO1%s",name);if(n<0||(size_t)n>=sizeof key){*error=EOVERFLOW;return 0;}
  struct ssx3_ui_text_list *text=(void *)v;ssx3_ui_text_list_clear(text);return ssx3_ui_text_list_append_locale(text,ssx3_ui_name_id(key),error);
 }
 static const char *const family[]={"DNA","FAVES","QNA"};static const unsigned count[]={8,12,4};
 for(unsigned i=0;i<count[o->tab];i++){
  char node[24],key[48];snprintf(node,sizeof node,"%s%u",family[o->tab],i+1);
  struct ssx3_ui_object *v=find(o,node);if(!v)continue;
  if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}
  snprintf(key,sizeof key,"kT_%s%u%s",family[o->tab],i+1,character[o->character]);
  ((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(key);v->flags&=~UINT32_C(4);
 }
 return 1;
}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error)
{(void)b;(void)request;*complete=0;*error=0;return 1;}
static int poll(struct ssx3_ui_context *b,int *complete,int *error)
{(void)b;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;struct ssx3_fe_rider_bio *o=(void *)base;struct ssx3_ui_object *v=find(o,"Menu");
 if(v){uint8_t *preference=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,15,&preference)){*error=EINVAL;return 0;}
  if(!ssx3_ui_menu_select_index((void *)v,*preference,error))return 0;}
 return !o->screen||ssx3_ui_screen_set_active(o->screen,1,error);
}
static void deactivate(struct ssx3_ui_context *base,int arg)
{
 (void)arg;struct ssx3_fe_rider_bio *o=(void *)base;struct ssx3_ui_object *v=find(o,"Menu");
 if(v){uint8_t *preference=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,15,&preference)){if(!base->engine->native_error)base->engine->native_error=EINVAL;return;}*preference=((struct ssx3_ui_menu *)v)->selected_index;}
}
static int close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_rider_bio *o=(void *)base;ssx3_ui_context_close_screens(base);o->screen=NULL;o->activate_phase=0;o->heading_count=0;o->activation_error=0;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *screen,uint32_t value)
{(void)b;(void)screen;(void)value;return 0;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)code;(void)index;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static int selector_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)b;(void)v;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!v)return 1;struct ssx3_fe_rider_bio *o=(void *)base;
 if(code==9){if(!v->definition||v->definition->node_kind!=2){*error=EINVAL;return 0;}o->tab=((struct ssx3_ui_selector *)v)->selected;return refresh(o,error);}
 if(code==6){if(!o->return_phase){if(!ssx3_fe_delegate_create_back(o->frontend,base,v->command,&o->return_context,error))return 0;o->return_phase=1;}
  if(o->return_phase==1&&o->return_context){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(base->engine,o->return_context);
   if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}o->return_phase=2;}}
 return 1;
}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_rider_bio *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto failed;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto failed;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto failed;}return 1;
failed:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_rider_bio *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);int32_t controller=*o->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,renderer,banks,1u<<(unsigned)controller,&error))if(!base->engine->native_error)base->engine->native_error=error?error:EIO;}
}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,
 .update_input=input,.draw=draw,.handle_command=command,.menu_query=query,.menu_notify=notice,.pair_query=selector_query,.selector_query=selector_query};
