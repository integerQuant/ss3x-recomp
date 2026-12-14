#include "frontend/riders/cheat_character.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/process/game_process_context.h"
#include "frontend/riders/character_process.h"
#include "services/process/process_callbacks.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* 88CF0 owns the admitted, ordered reward choices; texts and UI texture
 * elements are borrowed from the actual character and UI process owners. */
struct ssx3_fe_cheat_character {
 struct ssx3_fe_ui_context context;struct ssx3_ui_context_owner allocation_owner;
 struct ssx3_fe_cheat_character **owner_slot;struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;struct ssx3_ui_menu *menu;
 struct ssx3_ui_object *pictures[6],*name,*left,*right;
 uint32_t face[30];const char *names[30];int32_t variants[30];
 unsigned count,player,activate_phase;int accepted;int32_t chosen;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_cheat_character *o=(void *)base;if(!o||owner!=&o->allocation_owner)return 0;int e=0;struct ssx3_fe_cheat_character *v=o;return ssx3_fe_cheat_character_close(&v,&e);}
struct ssx3_ui_context *ssx3_fe_cheat_character_context(struct ssx3_fe_cheat_character *o)
{return o?&o->context.base:NULL;}
int ssx3_fe_cheat_character_result(const struct ssx3_fe_cheat_character *o,int *accepted,int32_t *variant)
{if(!o||!accepted||!variant)return 0;*accepted=o->accepted;*variant=o->chosen;return 1;}
int ssx3_fe_cheat_character_close(struct ssx3_fe_cheat_character **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_cheat_character *o=*slot;if(!o)return 1;
 if(!o->frontend||!o->frontend->process||!o->frontend->process->process_context||!ssx3_process_callbacks_is_actor(o->frontend->process->process_context->callbacks)){*error=EPERM;return 0;}
 if(o->context.base.registered){*error=EBUSY;return 0;}ssx3_ui_context_close(&o->context.base);
 if(o->owner_slot&&*o->owner_slot==o)*o->owner_slot=NULL;free(o);*slot=NULL;return 1;
}
int ssx3_fe_cheat_character_construct(struct ssx3_fe_cheat_character **slot,struct ssx3_native_first_state *f,struct ssx3_ui_context *parent,uint8_t player,int32_t character,int *error)
{
 static const char *faces[10]={"mobyface","kaoriface","allegraface","macface","zoeface","griffface","eliseface","nateface","psymonface","viggoface"};
 if(!error)return 0;*error=0;if(!slot||*slot||!f||!f->process||!f->ui_engine||!f->fe_delegate||!parent||player>=2||character<0||character>=10||!f->process->selected_cursor){*error=EINVAL;return 0;}
 if(!f->process->process_context||!ssx3_process_callbacks_is_actor(f->process->process_context->callbacks)){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;if(!ssx3_game_services_characters(f->process->services,&characters,error))return 0;
 struct ssx3_fe_cheat_character *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->owner_slot=slot;o->frontend=f;o->player=player;
 o->context.base.parent=parent;o->context.base.identity=10;o->context.base.equipment_category=(int8_t)player;
 o->context.base.allocation_owner=&o->allocation_owner;o->context.base.destroy_allocation=destroy;o->context.base.ops=&ops;*slot=o;
 *f->process->selected_cursor=-1;o->face[0]=ssx3_ui_name_id(faces[character]);o->names[0]=ssx3_character_name(characters,character,0);o->count=1;
 const struct ssx3_character_reward_list *rows=&characters->rewards.categories[8];
 const struct ssx3_character_settings *settings=&characters->profiles[player][character];
 for(size_t i=0;i<rows->count;i++){
  int8_t variant=(int8_t)(rows->items[i].value>>24);int bit=(int)variant-10;
  if(bit<0||bit>=20){*error=ENOTSUP;return 0;}
  unsigned absolute=39u*8u+(unsigned)bit;
  if(!(settings->detail[absolute/32]&(UINT32_C(1)<<(absolute%32))))continue;
  if(o->count==30||!rows->items[i].text[0]||!rows->items[i].text[1]){*error=EINVAL;return 0;}
  unsigned n=o->count++;o->variants[n]=variant;o->face[n]=ssx3_ui_name_id(rows->items[i].text[1]);o->names[n]=rows->items[i].text[0];
 }
 if(!o->names[0]){*error=EINVAL;return 0;}
 return ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&o->context.base.controller_mask,error);
}
static int set_picture(struct ssx3_fe_cheat_character *o,unsigned visible,unsigned index,int *error)
{
 if(visible>=6||index>=o->count){*error=ERANGE;return 0;}struct ssx3_ui_object *v=o->pictures[visible];if(!v)return 1;
 if(!v->definition||v->definition->node_kind!=1||!o->context.base.engine->textures){*error=EINVAL;return 0;}
 struct ssx3_ui_sprite *sprite=(void *)v;
 sprite->fallback_texture_selector=-1;ssx3_ui_sprite_set_texture(sprite,o->context.base.engine->textures,o->face[index]);return 1;
}
static int refresh_pictures(struct ssx3_fe_cheat_character *o,int *error)
{unsigned start=o->menu?o->menu->window_start:0;for(unsigned i=0;i<6&&start+i<o->count;i++)if(!set_picture(o,i,start+i,error))return 0;return 1;}
static int set_name(struct ssx3_fe_cheat_character *o,unsigned index,int *error)
{
 if(!o->name)return 1;if(index>=o->count||!o->names[index]||!o->name->definition||o->name->definition->node_kind!=7||!o->frontend->process->text_globals){*error=EINVAL;return 0;}
 size_t n=strlen(o->names[index]);if(n>=511){*error=ERANGE;return 0;}uint16_t wide[512];for(size_t i=0;i<=n;i++)wide[i]=(uint8_t)o->names[index][i];
 struct ssx3_ui_text *text=(void *)o->name;text->text_key=0;return ssx3_ui_text_set_wide(text,wide,n,&o->frontend->process->text_globals->separator,error);
}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 struct ssx3_fe_cheat_character *o=(void *)base;uint32_t id=v->identifier;
 if(id==ssx3_ui_name_id("6pics")){
  if(!v->definition||v->definition->node_kind!=3){*error=EINVAL;return 0;}o->menu=(void *)v;v->command=0;v->flags&=~UINT32_C(1);
  if(o->count>=6){o->menu->menu_flags|=4;o->menu->selected_index=0;o->menu->selection_limit=(uint8_t)o->count;o->menu->window_start=0;}return 1;
 }
 if(id==ssx3_ui_name_id("arrowleft"))o->left=v;else if(id==ssx3_ui_name_id("arrowright"))o->right=v;else if(id==ssx3_ui_name_id("nametext")){
  o->name=v;if(!v->definition||v->definition->node_kind!=7||!o->frontend->process->text_globals){*error=EINVAL;return 0;}
  static const uint16_t empty[1]={0};struct ssx3_ui_text *text=(void *)v;text->text_key=0;
  return ssx3_ui_text_set_wide(text,empty,0,&o->frontend->process->text_globals->separator,error);
 }
 else {static const char *const names[6]={"pic1","pic2","pic3","pic4","pic5","pic6"};for(unsigned i=0;i<6;i++)if(id==ssx3_ui_name_id(names[i])){
  o->pictures[i]=v;v->command=i;if(i==0){static const float selected[3]={130,166,0};ssx3_ui_node_set_extent(v,selected);}if(i<o->count)return set_picture(o,i,i,error);v->flags|=UINT32_C(0x20);ssx3_ui_object_set_visible(v,0);return 1;}}
 if(v==o->left||v==o->right){ssx3_ui_object_set_visible(v,o->count>6);return 1;}return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_cheat_character *o=(void *)base;if(!o->activate_phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("131cheat_char"),o->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}base->identity=(int32_t)ssx3_ui_name_id("131cheat_char");o->activate_phase=1;}
 if(o->activate_phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->activate_phase=2;}return 1;
}
static int transition(struct ssx3_ui_context *b,int r,int *complete,int *error)
{(void)b;(void)r;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{
 struct ssx3_fe_cheat_character *o=(void *)base;struct ssx3_ui_object *menu=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(menu){uint8_t *preference=NULL;if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,(int8_t)base->identity,&preference)){*error=EINVAL;return 0;}
  if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)menu,*preference,error))return 0;}
 return !o->screen||ssx3_ui_screen_set_active(o->screen,1,error);
}
static int poll(struct ssx3_ui_context *b,int *complete,int *error)
{(void)b;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *base,int arg)
{(void)arg;struct ssx3_fe_cheat_character *o=(void *)base;struct ssx3_ui_object *v=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;uint8_t *pref=NULL;
 if(v&&v->definition&&v->definition->node_kind==3&&ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,(int8_t)base->identity,&pref))*pref=((struct ssx3_ui_menu *)v)->selected_index;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{struct ssx3_fe_cheat_character *o=(void *)base;*error=0;ssx3_ui_context_close_screens(base);o->screen=NULL;o->menu=NULL;o->name=o->left=o->right=NULL;memset(o->pictures,0,sizeof o->pictures);o->activate_phase=0;return 1;}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)v;struct ssx3_fe_cheat_character *o=(void *)base;*error=0;if(code==1)*answer=index<o->count;else if(code==5){if(!refresh_pictures(o,error))return 0;*answer=0x101;}else *answer=code>=7&&code<=9?0x100:0x101;return 1;}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 struct ssx3_fe_cheat_character *o=(void *)base;*error=0;if(!v)return 1;
 unsigned index=(o->menu?o->menu->window_start:0)+v->command;
 if(code==1){static const float extent[3]={130,166,0};ssx3_ui_node_set_extent(v,extent);return set_name(o,index,error);}
 if(code==2){static const float extent[3]={200,128,0};ssx3_ui_node_set_extent(v,extent);return 1;}
 if(code==5){if(index>=o->count){*error=ERANGE;return 0;}o->chosen=index?o->variants[index]:0;
  if(!ssx3_game_services_character_variant_commit(o->frontend->process->services,o->player,o->chosen,error))return 0;o->accepted=1;}
 else if(code==6)o->chosen=0;else return 1;
 enum ssx3_ui_engine_status st=ssx3_ui_engine_request_close_primary(base->engine,1);if(st!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;
}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_cheat_character *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto failed;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto failed;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto failed;}return 1;
failed:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{struct ssx3_fe_cheat_character *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);int32_t c=*o->frontend->process->selected_cursor;
 if(c!=-1){int error=0;if(c<0||c>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,renderer,banks,1u<<(unsigned)c,&error))if(!base->engine->native_error)base->engine->native_error=error?error:EINVAL;}}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t v){(void)b;(void)s;(void)v;return 0;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.update_input=input,.handle_command=command,.draw=draw,.menu_query=query,.menu_notify=notice,.configure_node=configure};
