#include "frontend/lodge/reward_preview.h"
#include "frontend/equipment/icon.h"
#include "frontend/riders/character_rewards.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_fe_reward_preview {struct ssx3_fe_ui_context context;struct ssx3_fe_reward_preview **slot;
 struct ssx3_native_first_state *frontend;struct ssx3_ui_screen *screen;const struct ssx3_character_reward *record;
 struct ssx3_equipment_icon image;struct ssx3_ui_object *bitmap[3],*shape[3];
 unsigned kind,phase,orientation;int image_ready,close_requested,first_error;};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_reward_preview *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;struct ssx3_fe_reward_preview *v=o;int error=0;return ssx3_fe_reward_preview_close(&v,&error);}
struct ssx3_ui_context *ssx3_fe_reward_preview_ui(struct ssx3_fe_reward_preview *o){return o?&o->context.base:NULL;}
int ssx3_fe_reward_preview_ready(const struct ssx3_fe_reward_preview *o){return o&&o->image_ready;}
int ssx3_fe_reward_preview_open(struct ssx3_fe_reward_preview **slot,struct ssx3_native_first_state *f,struct ssx3_ui_context *parent,unsigned player,unsigned kind,const struct ssx3_character_reward *record,int *error)
{
 if(!error)return 0;*error=0;if(!slot||*slot||!f||!f->process||!f->ui_engine||!f->fe_delegate||!parent||parent->engine!=f->ui_engine||player>=2||!(kind==3||kind==4||kind==5||kind==7)||!record||!record->text[1]){*error=EINVAL;return 0;}
 int32_t character=-1;if(!ssx3_game_services_current_character(f->process->services,player,&character,error))return 0;
 if(character<0||character>=10){*error=EINVAL;return 0;}struct ssx3_fe_reward_preview *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);ssx3_equipment_icon_init(&o->image);o->slot=slot;o->frontend=f;o->kind=kind;o->record=record;*slot=o;
 o->context.base.identity=48;o->context.base.equipment_category=(int8_t)player;o->context.base.parent=parent;o->context.base.ops=&ops;
 o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;*f->process->selected_cursor=-1;
 if(!ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&o->context.base.controller_mask,error))return 0;
 if(!ssx3_equipment_icon_request(&o->image,&f->scene_assets,f->process->files,f->process->renderer,(unsigned)character,record->text[1],f->process->file_priority,error))return 0;
 enum ssx3_ui_engine_status st=ssx3_ui_engine_register_modal(f->ui_engine,&o->context.base);if(st!=SSX3_UI_ENGINE_OK){*error=f->ui_engine->native_error?f->ui_engine->native_error:EINVAL;return 0;}return 1;
}
int ssx3_fe_reward_preview_close(struct ssx3_fe_reward_preview **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_reward_preview *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}int e=0;if(!ssx3_equipment_icon_close(&o->image,&e)){if(o->image.manager){*error=e?e:EIO;return 0;}
  if(!o->context.base.engine->native_error)o->context.base.engine->native_error=e?e:EIO;}
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static void publish(struct ssx3_fe_reward_preview *o)
{if(o->image_ready&&o->orientation<3&&o->bitmap[o->orientation]&&o->shape[o->orientation]){
 struct ssx3_ui_sprite *sprite=(void *)o->bitmap[o->orientation];sprite->texture=NULL;sprite->fallback_texture_selector=o->image.texture;ssx3_ui_object_set_visible(o->shape[o->orientation],1);}}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 if(!error)return 0;*error=0;if(!v){*error=EINVAL;return 0;}struct ssx3_fe_reward_preview *o=(void *)base;
 static const char *const bitmap[]={"Square bitmap","Horizontal bitmap","Vertical bitmap"};
 static const char *const shape[]={"Square shape","Horizontal shape","Vertical shape"};
 for(unsigned i=0;i<3;i++){if(v->identifier==ssx3_ui_name_id(bitmap[i])){if(!v->definition||v->definition->node_kind!=1){*error=EINVAL;return 0;}o->bitmap[i]=v;publish(o);return 1;}
  if(v->identifier==ssx3_ui_name_id(shape[i])){o->shape[i]=v;ssx3_ui_object_set_visible(v,0);publish(o);return 1;}}
 if(v->identifier==ssx3_ui_name_id("Poster icon")){
  static const char *const icons[]={"poster icon","trading card icon","art icon",NULL,"toys icon"};
  const char *name=icons[o->kind-3];if(name){if(!v->definition||v->definition->node_kind!=1||!base->engine->textures){*error=EINVAL;return 0;}
   ssx3_ui_sprite_set_texture((void *)v,base->engine->textures,ssx3_ui_name_id(name));}return 1;}
 if(v->identifier==ssx3_ui_name_id("screentitle")){
  static const char *const titles[]={"kT_OVRCMNPosters","kT_OVRCMNTradeCard","kT_OVRCMNArt","kT_OVRCMNVideo","kT_OVRCMNToys"};
  if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(titles[o->kind-3]);v->flags&=~UINT32_C(4);return 1;}
 if(v->identifier==ssx3_ui_name_id("reward name")&&o->kind==4){ssx3_ui_object_set_visible(v,0);return 1;}
 if(v->identifier==ssx3_ui_name_id("reward name")&&(o->kind==3||o->kind==5||o->kind==7)){
  if(!v->definition||v->definition->node_kind!=7||!o->record->text[0]){*error=EINVAL;return 0;}size_t n=strlen(o->record->text[0]);if(n>511){*error=EOVERFLOW;return 0;}
  uint16_t wide[512];for(size_t i=0;i<=n;i++)wide[i]=(uint8_t)o->record->text[0][i];struct ssx3_ui_text *t=(void *)v;t->text_key=0;
  return ssx3_ui_text_set_wide(t,wide,n,&ssx3_native_process_ui_text.separator,error);}
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{struct ssx3_fe_reward_preview *o=(void *)base;if(!o->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("130rewardposter"),o->frontend->process->ui_object_initial);if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}
  o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->phase=2;}
 if(o->phase==2){struct ssx3_ui_object *menu=ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu"));
  if(menu){if(!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}((struct ssx3_ui_menu *)menu)->menu_flags|=8u;}o->phase=3;}return 1;}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error){(void)b;(void)request;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *b,int value,int *error)
{(void)value;struct ssx3_fe_reward_preview *o=(void *)b;
 struct ssx3_ui_object *v=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(v){uint8_t *preference=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,48,&preference)){*error=EINVAL;return 0;}
  if(!ssx3_ui_menu_select_index((void *)v,*preference,error))return 0;}
 return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static int poll(struct ssx3_ui_context *b,int *complete,int *error){(void)b;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int value)
{(void)value;struct ssx3_fe_reward_preview *o=(void *)b;struct ssx3_ui_object *v=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(v){uint8_t *preference=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,48,&preference)){
  if(!b->engine->native_error)b->engine->native_error=EINVAL;return;}*preference=((struct ssx3_ui_menu *)v)->selected_index;}}
static int close_screens(struct ssx3_ui_context *b,int *error){*error=0;struct ssx3_fe_reward_preview *o=(void *)b;ssx3_ui_context_close_screens(b);o->screen=NULL;return 1;}
int ssx3_fe_reward_preview_back(struct ssx3_fe_reward_preview *o,int *error)
{
 if(!error)return 0;*error=0;if(!o||!o->screen){*error=EINVAL;return 0;}
 if(!o->close_requested){struct ssx3_ui_sound *sound=o->context.base.engine->sound;
  if(sound&&(!sound->play||!sound->play(sound,3,error))){if(!*error)*error=ENOTSUP;return 0;}o->close_requested=1;}
 if(o->close_requested==1){for(unsigned i=0;i<3;i++)if(o->bitmap[i])ssx3_ui_object_set_visible(o->bitmap[i],0);o->close_requested=2;}
 if(o->close_requested==2){const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&o->screen->actions,ssx3_ui_name_id("TransitionOut"));
  if(a&&a->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&o->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->close_requested=3;}
 if(o->close_requested==3){if(ssx3_ui_engine_request_close_primary(o->context.base.engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}o->close_requested=4;}return 1;
}

static int pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *consumed,int *error)
{
 struct ssx3_fe_reward_preview *o=(void *)base;*error=0;*consumed=0;int pressed=0;
 if(!ssx3_native_ui_input_action(input,0x7b,&pressed)){*error=EIO;return 0;}if(!pressed)return 1;
 if(!ssx3_fe_reward_preview_back(o,error))return 0;*consumed=1;return 1;
}

static int update(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_reward_preview *o=(void *)base;int error=0;
 if(!o->image_ready){struct ssx3_scene_asset_entry *e=&o->image.manager->groups[o->image.group][o->image.index];
  if(e->state==1){if(!e->bytes||e->allocation_size<24){error=EINVAL;goto fail;}const uint8_t *p=e->bytes;
   size_t offset=(size_t)p[20]|(size_t)p[21]<<8|(size_t)p[22]<<16|(size_t)p[23]<<24;
   if(offset>e->allocation_size||e->allocation_size-offset<8){error=EINVAL;goto fail;}
   uint16_t w=(uint16_t)(p[offset+4]|(uint16_t)p[offset+5]<<8),h=(uint16_t)(p[offset+6]|(uint16_t)p[offset+7]<<8);
   int16_t sw,sh;memcpy(&sw,&w,2);memcpy(&sh,&h,2);o->orientation=sh<sw?1:sw<sh?2:0;
   int done=0;if(!ssx3_equipment_icon_poll(&o->image,&done,&error))goto fail;if(done){o->image_ready=1;publish(o);}}
  else if(e->state!=2&&e->state!=3){error=EIO;goto fail;}
 }
 {struct ssx3_native_first_state_process *p=o->frontend->process;int32_t controller=-1;*p->selected_cursor=-1;
  if(!ssx3_game_services_active_controller(p->services,(unsigned)(uint8_t)base->equipment_category,&controller,&error))goto fail;
  if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
   if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
  if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}}
 return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{struct ssx3_fe_reward_preview *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,r,banks);int32_t c=*o->frontend->process->selected_cursor;if(c!=-1){int error=0;if(c<0||c>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,r,banks,1u<<(unsigned)c,&error))if(!r->native_error)r->native_error=error?error:EIO;}}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error){(void)b;(void)v;(void)index;*error=0;*answer=(code==6||code==8||code==9)?0x100u:0x101u;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t id){(void)b;(void)s;(void)id;return 0;}
static int notice(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,int *error){(void)b;(void)v;(void)code;*error=0;return 1;}
static int parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t code,int *error){(void)b;(void)child;(void)code;*error=0;return 1;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,.update_input=update,.pre_screen_input=pre_input,.draw=draw,.handle_command=command,.configure_node=configure,.menu_query=query,.menu_notify=notice};
