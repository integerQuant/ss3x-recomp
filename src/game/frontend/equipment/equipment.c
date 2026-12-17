#include "frontend/animation/owner.h"
#include "frontend/equipment/equipment.h"
#include "frontend/equipment/catalog.h"
#include "frontend/equipment/profile.h"
#include "frontend/equipment/service.h"
#include "frontend/equipment/view.h"
#include "frontend/equipment/rows.h"
#include "frontend/equipment/icons.h"
#include "frontend/equipment/pose.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/riders/character_select.h"
#include "frontend/equipment/buy.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/game/game_music.h"
#include "services/process/process_callbacks.h"
#include "services/process/game_process_context.h"
#include "player/animation/runtime.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/input.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
struct ssx3_fe_equipment {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner owner;
 struct ssx3_fe_equipment **slot;
 struct ssx3_native_first_state *frontend;
 struct ssx3_bolt_equipment *equipment;
 struct ssx3_equipment_view view;
 struct ssx3_equipment_icons icons;
 struct ssx3_equipment_pose pose;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_menu *menu;
 struct ssx3_ui_object *rows[6],*checks[6],*help,*heading,*title,*big,*bolt,*loading;
 struct ssx3_fe_buy *buy;
 struct ssx3_ui_context *next;
 int32_t character,credit,points,deltas[6],pending_id;
 uint8_t player,switch_enabled;
 unsigned phase,buy_phase;
};
static const struct ssx3_ui_context_ops equipment_ops;
struct ssx3_ui_context *ssx3_fe_equipment_ui(struct ssx3_fe_equipment *o)
{return o?&o->context.base:NULL;}
int ssx3_fe_equipment_close(struct ssx3_fe_equipment **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_fe_equipment *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}
 if(!ssx3_fe_buy_close(&o->buy,error))return 0;
 if(!ssx3_equipment_icons_close(&o->icons,error)){
  if(o->icons.manager)return 0;
  if(!o->context.base.engine->native_error)o->context.base.engine->native_error=*error?*error:EIO;
 }
 ssx3_equipment_view_close(&o->view);
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;
 free(o);*slot=NULL;return 1;
}
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_equipment *o=(void *)base;if(!o||owner!=&o->owner)return 0;
 struct ssx3_fe_equipment *local=o;int error=0;return ssx3_fe_equipment_close(&local,&error);}
int ssx3_fe_equipment_construct(struct ssx3_fe_equipment **slot,struct ssx3_native_first_state *frontend,
 uint8_t player,int buy_mode,int switch_enabled,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||!frontend||!frontend->process||!frontend->process->process_context||!frontend->ui_engine||
    !frontend->fe_delegate||!frontend->process->selected_cursor||!frontend->process->renderer||
    !frontend->process->files||!frontend->process->file_priority||player>=2){*error=EINVAL;return 0;}
 if(*slot&&!(*slot)->context.base.registered){*error=EBUSY;return 0;}
 if(!ssx3_process_callbacks_is_actor(frontend->process->process_context->callbacks)){*error=EPERM;return 0;}
 struct ssx3_fe_equipment *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,frontend->ui_engine);ssx3_equipment_icons_init(&o->icons);
 ssx3_equipment_pose_construct(&o->pose);o->slot=slot;o->frontend=frontend;o->player=player;o->switch_enabled=!!switch_enabled;
 o->context.base.identity=14;o->context.base.equipment_category=(int8_t)player;
 o->context.base.ops=&equipment_ops;o->context.base.allocation_owner=&o->owner;o->context.base.destroy_allocation=destroy;
 *slot=o;*frontend->process->selected_cursor=-1;
 if(!ssx3_fe_ui_delegate_player_controller(frontend->fe_delegate,player,&o->context.base.controller_mask,error))return 0;
 if(!ssx3_equipment_service_current(frontend->process->services,player,&o->character,&o->equipment,&o->credit,error))return 0;
 ssx3_menu_actor_request_model(&frontend->actors[player],o->character,1,frontend->process->renderer->source_frame_number);
 *error=ssx3_native_equipment_profile_commit(o->equipment);if(*error)return 0;
 *error=ssx3_native_equipment_profile_points(o->equipment,&o->points);if(*error)return 0;
 int32_t filter=-1;
 if(buy_mode||switch_enabled){uint32_t value;
  if(!ssx3_game_services_equipment_filter_value(frontend->process->services,player,&value,error))return 0;
  filter=(value==19||value==20)?2:value==21?3:1;}
 *error=ssx3_equipment_view_open(&o->view,o->equipment,buy_mode,filter);if(*error)return 0;
 const char *path=ssx3_equipment_icon_base((unsigned)o->character);if(!path){*error=EINVAL;return 0;}
 return ssx3_equipment_icons_open(&o->icons,&frontend->scene_assets,frontend->process->files,
  frontend->process->renderer,(unsigned)o->character,path,frontend->process->file_priority,error);
}
static struct ssx3_ui_object *find(struct ssx3_fe_equipment *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static int key(struct ssx3_ui_object *v,const char *name,int *error)
{if(!v)return 1;if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}
 ((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(name);v->flags&=~UINT32_C(4);return 1;}
static void show(struct ssx3_fe_equipment *o,const char *name,int visible)
{struct ssx3_ui_object *v=find(o,name);if(v)ssx3_ui_object_set_visible(v,visible);}
static int money(struct ssx3_fe_equipment *o,struct ssx3_ui_object *node,int32_t value,int *error)
{
 if(!node)return 1;if(!node->definition||node->definition->node_kind!=7||!o->frontend->process->text_globals){*error=EINVAL;return 0;}
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
 unsigned language=(config->current.flags>>22)&7u;char separator=language==0?',':language==2?'.':' ';int prefix=language!=1&&language!=3;
 uint32_t magnitude=value<0?0u-(uint32_t)value:(uint32_t)value;int32_t signed_magnitude;memcpy(&signed_magnitude,&magnitude,4);
 char raw[16],out[32];snprintf(raw,sizeof raw,"%d",signed_magnitude);size_t n=0,length=strlen(raw);
 if(prefix){out[n++]='$';out[n++]=' ';}if(value<0)out[n++]='-';
 for(size_t i=0;i<length;i++){if(i&&(length-i)%3==0)out[n++]=separator;out[n++]=raw[i];}
 if(!prefix){out[n++]=' ';out[n++]='$';}out[n]=0;
 uint16_t wide[32];for(size_t i=0;i<=n;i++)wide[i]=(unsigned char)out[i];((struct ssx3_ui_text *)node)->text_key=0;
 return ssx3_ui_text_set_wide((void *)node,wide,n,&o->frontend->process->text_globals->separator,error);
}
static int heading_for(struct ssx3_fe_equipment *o,int32_t group,int *error)
{
 if(!o->heading)return 1;
 if(group<0)return key(o->heading,"kT_FECategories",error);
 const struct ssx3_bolt_catalog *catalog=o->equipment->catalog;struct ssx3_bolt_span span=catalog->primary[(unsigned)o->equipment->mode];
 for(size_t i=span.first;i<span.first+span.count;i++)if(catalog->records[i].equipment_id==group){
  const char *name=catalog->details[i].names[0];if(!name){*error=EINVAL;return 0;}return key(o->heading,name,error);}
 *error=EINVAL;return 0;
}
static int heading(struct ssx3_fe_equipment *o,int *error)
{return heading_for(o,o->view.categories[o->view.depth],error);}
static void set_limit(struct ssx3_ui_menu *m,unsigned char limit)
{
 unsigned count=0;for(struct ssx3_ui_object *v=m->group.first;v;v=v->next)++count;
 m->menu_flags|=4u;m->selected_index=0;m->selection_limit=limit;m->item_count=(unsigned char)count;m->window_start=0;
}
static int rows(struct ssx3_fe_equipment *o,int reset,int select,int *error)
{
 if(!o->menu)return 1;
 for(unsigned i=0;i<6;i++){if(o->rows[i])ssx3_ui_object_set_visible(o->rows[i],0);if(o->checks[i])ssx3_ui_object_set_visible(o->checks[i],0);o->deltas[i]=-99999;}
 if(reset)set_limit(o->menu,(unsigned char)(o->view.count?o->view.count:1));
 unsigned shown=0;for(unsigned i=0;i<6;i++){
  size_t selected=(size_t)o->menu->window_start+i;if(selected>=o->view.count)break;
  if(!ssx3_equipment_row_update(o->equipment,o->view.entries[selected],o->view.buy_mode,o->credit,
     o->rows[i],o->checks[i],o->context.base.engine->textures,o->frontend->process->text_globals,&o->deltas[i],error))return 0;
  ++shown;
 }
 if(!shown&&o->rows[0]){if(!key(o->rows[0],"kT_FEEmpty",error))return 0;
  ssx3_ui_object_set_visible(o->rows[0],1);o->menu->selection_limit=1;o->menu->window_start=0;}
 if(select){int relative=(int)o->menu->selected_index-(int)o->menu->window_start;
  if(shown&&relative>=(int)shown)relative=(int)shown-1;if(relative<0||reset)relative=0;
  if(!ssx3_ui_menu_select_index(o->menu,(uint8_t)(o->menu->window_start+relative),error))return 0;}
 return 1;
}
static int selected_details(struct ssx3_fe_equipment *o,int *error)
{
 if(!o->help||!o->menu)return 1;ssx3_ui_object_set_visible(o->help,0);const char *message;
 if(o->menu->selected_index>=o->view.count)message=o->view.buy_mode?"kT_HELPBoughtMaxItems":
  o->switch_enabled?"kT_HELPNoItemsCTM":"kT_HELPBuyItemInCTM";
 else {size_t n=o->view.entries[o->menu->selected_index];const struct ssx3_bolt_detail *d=&o->equipment->catalog->details[n];
  if(d->flags&0x20u)message="kT_FEHELPChooseCatContinue";
  else if(o->view.buy_mode)message=o->credit<ssx3_native_equipment_record_price(d)?"kT_129HELPSaveCashItem":"kT_FEHELPItemAvailBuy";
  else {unsigned relative=(unsigned)o->menu->selected_index-o->menu->window_start;
   if(relative>=6){*error=EINVAL;return 0;}uint32_t sum=(uint32_t)o->points+(uint32_t)o->deltas[relative];int32_t value;memcpy(&value,&sum,4);
   message=value>3392?"kT_FEHELPRemoveItems":"kT_FEYourCurrentOutfit";}}
 if(!key(o->help,message,error))return 0;ssx3_ui_object_set_visible(o->help,1);return 1;
}
static void bar(struct ssx3_fe_equipment *,const char *,int32_t,int);
static int icon_display(struct ssx3_fe_equipment *o,int *error)
{
 struct ssx3_ui_object *node=o->view.buy_mode?o->big:o->bolt;
 struct ssx3_ui_object *cost=find(o,"2right");if(cost)ssx3_ui_object_set_visible(cost,0);
 if(o->view.buy_mode&&o->menu&&o->menu->selected_index<o->view.count){
  size_t n=o->view.entries[o->menu->selected_index];const struct ssx3_bolt_detail *d=&o->equipment->catalog->details[n];
  ssx3_menu_actor_request_active(&o->frontend->actors[o->player],(d->flags&0x20u)!=0);
  if(cost&&!(d->flags&0x20u)){if(!money(o,cost,ssx3_native_equipment_record_price(d),error))return 0;ssx3_ui_object_set_visible(cost,1);}}
 if(!o->view.buy_mode){show(o,"barandpoints",0);show(o,"points",0);}
 if(o->big&&!o->view.buy_mode)ssx3_ui_object_set_visible(o->big,0);
 if(o->bolt&&o->view.buy_mode)ssx3_ui_object_set_visible(o->bolt,0);
 if(!node)return 1;if(!node->definition||node->definition->node_kind!=1){*error=EINVAL;return 0;}
 int32_t selector=-1;
 if(o->menu&&o->menu->selected_index<o->view.count){
  if(o->view.buy_mode)selector=o->icons.current;
  else {size_t n=o->view.entries[o->menu->selected_index];const struct ssx3_bolt_detail *d=&o->equipment->catalog->details[n];
   if((d->flags&4u)&&!(d->flags&0x20u)){show(o,"barandpoints",1);
    if(d->names[7]&&!ssx3_equipment_icons_base_image(&o->icons,d->names[7],&selector,error))return 0;}}
 }
 struct ssx3_ui_sprite *sprite=(void *)node;sprite->texture=NULL;sprite->fallback_texture_selector=selector;
 ssx3_ui_object_set_visible(node,selector>=0);return 1;
}

static int selected_update(struct ssx3_fe_equipment *o,int *error)
{
 if(!icon_display(o,error)||!selected_details(o,error))return 0;
 if(!o->view.buy_mode){int32_t delta=0;
  if(o->menu&&o->menu->selected_index<o->view.count){size_t n=o->view.entries[o->menu->selected_index];
   unsigned relative=(unsigned)o->menu->selected_index-o->menu->window_start;
   if((o->equipment->catalog->details[n].flags&0x24u)==4u&&relative<6)delta=o->deltas[relative];}
  bar(o,"overbar2",delta,1);
 }
 return 1;
}
static int refresh(struct ssx3_fe_equipment *o,int reset,int *error)
{return rows(o,reset,1,error);}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *node,int *error)
{
 struct ssx3_fe_equipment *o=(void *)base;uint32_t id=node->identifier;
 if(id==ssx3_ui_name_id("title equip character")){o->title=node;return key(node,o->view.buy_mode?"kT_CMNBuyGear":"kT_CMNEquipGear",error);}
 if(id==ssx3_ui_name_id("helptext")){o->help=node;ssx3_ui_object_set_visible(node,0);return 1;}
 if(id==ssx3_ui_name_id("btext5")){
  if(!o->switch_enabled){ssx3_ui_object_set_visible(node,0);return 1;}
  return key(node,o->view.buy_mode?"kT_CMNEquipGear":"kT_CMNBuyGear",error);
 }
 if(id==ssx3_ui_name_id("ps2sq")||id==ssx3_ui_name_id("xby")||id==ssx3_ui_name_id("ngcy")){
  if(!o->switch_enabled)ssx3_ui_object_set_visible(node,0);return 1;}
 if(id==ssx3_ui_name_id("heading")){o->heading=node;return heading(o,error);}
 if(id==ssx3_ui_name_id("MnuGroups")){if(!node->definition||node->definition->node_kind!=3){*error=EINVAL;return 0;}o->menu=(void *)node;set_limit(o->menu,(unsigned char)o->view.count);return 1;}
 if(id==ssx3_ui_name_id("largeshape")){o->big=node;ssx3_ui_object_set_visible(node,0);return 1;}
 if(id==ssx3_ui_name_id("bolt01")){o->bolt=node;return 1;}
 if(id==ssx3_ui_name_id("loading text")){o->loading=node;return 1;}
 for(unsigned i=0;i<6;i++){char name[8];snprintf(name,sizeof name,"%u",i+1);
  if(id==ssx3_ui_name_id(name)){o->rows[i]=node;node->command=i;if(i>=o->view.count){ssx3_ui_object_set_visible(node,0);return 1;}
   return ssx3_equipment_row_update(o->equipment,o->view.entries[i],o->view.buy_mode,o->credit,node,o->checks[i],base->engine->textures,o->frontend->process->text_globals,&o->deltas[i],error);}
  snprintf(name,sizeof name,"check%u",i+1);if(id==ssx3_ui_name_id(name)){o->checks[i]=node;if(i>=o->view.count){ssx3_ui_object_set_visible(node,0);return 1;}
   return ssx3_equipment_row_update(o->equipment,o->view.entries[i],o->view.buy_mode,o->credit,o->rows[i],node,base->engine->textures,o->frontend->process->text_globals,&o->deltas[i],error);}}
 if(id==ssx3_ui_name_id("helptext")||id==ssx3_ui_name_id("barandpoints")||
    id==ssx3_ui_name_id("overbar")||id==ssx3_ui_name_id("overbar2")||id==ssx3_ui_name_id("equip btm left"))ssx3_ui_object_set_visible(node,0);
 if(id==ssx3_ui_name_id("2right")||id==ssx3_ui_name_id("points")){
  if(!node->definition||node->definition->node_kind!=7||!o->frontend->process->text_globals){*error=EINVAL;return 0;}
  static const uint16_t empty[1]={0};((struct ssx3_ui_text *)node)->text_key=0;
  return ssx3_ui_text_set_wide((void *)node,empty,0,&o->frontend->process->text_globals->separator,error);}
 if(id==ssx3_ui_name_id("1right"))return money(o,node,o->credit,error);
 if(id==ssx3_ui_name_id("buytotals"))ssx3_ui_object_set_visible(node,o->view.buy_mode);
 return 1;
}
static void bar(struct ssx3_fe_equipment *o,const char *name,int32_t delta,int predicted)
{
 struct ssx3_ui_object *v=find(o,name);if(!v)return;
 uint32_t bits=(uint32_t)o->points+(uint32_t)delta;int32_t total;memcpy(&total,&bits,4);
 uint32_t difference=(uint32_t)total-UINT32_C(1500);int32_t signed_difference;memcpy(&signed_difference,&difference,4);
 float fraction=ssx3_native_original_div_f32((float)signed_difference,1892.0f);
 enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(fraction,0);
 if(cmp==SSX3_NUM_LESS||cmp==SSX3_NUM_EQUAL)fraction=0;
 if(predicted&&ssx3_native_original_compare_f32(fraction,1)==SSX3_NUM_GREATER)fraction=1;
 if(predicted){static const uint32_t red[4]={0x3f800000u,0x3f66e6e7u,0x3df0f0f1u,0x3df0f0f1u};
  static const uint32_t yellow[4]={0x3f800000u,0x3f5cdcddu,0x3eaeaeafu,0};
  float color[4];memcpy(color,total>3392?red:yellow,sizeof color);
  ssx3_ui_node_set_color(v,color);}
 ssx3_ui_object_set_visible(v,1);v->scale[0]=1;v->scale[1]=ssx3_native_original_negate_f32(fraction);v->scale[2]=1;
}
static int set_mode(struct ssx3_fe_equipment *o,int *error)
{
 if(!money(o,find(o,"1right"),o->credit,error))return 0;
 if(!key(o->title,o->view.buy_mode?"kT_CMNBuyGear":"kT_CMNEquipGear",error))return 0;
 if(o->switch_enabled&&!key(find(o,"btext5"),o->view.buy_mode?"kT_CMNEquipGear":"kT_CMNBuyGear",error))return 0;
 show(o,"buytotals",o->view.buy_mode);show(o,"largeshape",0);show(o,"equip btm left",!o->view.buy_mode);
 if(o->view.buy_mode)show(o,"barandpoints",0);
 ssx3_menu_actor_request_active(&o->frontend->actors[o->player],1);
 if(!o->view.buy_mode)o->pose.state=1;return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_equipment *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(!o->phase){enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,
    ssx3_ui_name_id("12equ_char"),p->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}o->phase=1;}
 if(o->phase==1){if(!o->menu){*error=ENODATA;return 0;}
  for(unsigned i=0;i<6;i++)if(!o->rows[i]||!o->checks[i]){*error=ENODATA;return 0;}
  if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->phase=2;}
 if(o->phase==2){struct ssx3_menu_actor *actor=&o->frontend->actors[o->player];actor->transform_override=0;actor->draw_sort_priority=18;
  if(actor->asset_group>=0&&actor->asset_group<10&&actor->state_flags[1]&&actor->state_flags[0]&&actor->animation){
   struct ssx3_renderer *r=p->renderer;struct ssx3_animation_runtime *runtime=p->animation;
   if(!r||!r->owner||!r->owner->world||!runtime||!runtime->selection||!runtime->mapping){*error=EINVAL;return 0;}
   ssx3_menu_animation_owner_reset(actor->animation,r->owner->world->identity_transform);
   if(ssx3_menu_animation_select(&runtime->selection->catalog,0x1b2,actor->animation_mask,&r->owner->world->random,&actor->selected_animation)!=SSX3_MENU_ANIMATION_SELECTED){*error=EIO;return 0;}
   if(actor->selected_animation!=0x207){uint32_t result;if(!ssx3_animation_process_apply(runtime->mapping,actor->animation,0x1b2,
      actor->selected_animation,0,-1.0f,r->owner->world->identity_transform,&result)){*error=EIO;return 0;}}
  }
  o->pose.zoom=0;o->pose.side=-1;o->pose.rotation=0;o->phase=3;}
 if(o->phase==3){struct ssx3_equipment_pose_inputs inputs;memcpy(&inputs,p->equipment_camera_inputs,sizeof inputs);
  if(!ssx3_equipment_pose_update(&o->pose,&inputs,&o->frontend->actors[o->player],p->renderer,&o->frontend->camera,error))return 0;o->phase=4;}
 if(o->phase==4){if(!ssx3_native_game_audio_set_mode(p->audio,2,error))return 0;o->phase=5;}
 return 1;
}
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)requested;if(!complete||!error)return 0;*error=0;*complete=0;
 struct ssx3_fe_equipment *o=(void *)base;o->frontend->actors[o->player].draw_sort_priority=-1;return 1;}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;struct ssx3_fe_equipment *o=(void *)base;
 if(!set_mode(o,error))return 0;bar(o,"overbar",0,0);bar(o,"overbar2",0,1);
 if(!refresh(o,1,error))return 0;
 struct ssx3_ui_object *menu=find(o,"Menu");
 if(menu){uint8_t *preference=NULL;
  if(!menu->definition||menu->definition->node_kind!=3||
     !ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,14,&preference)){*error=EINVAL;return 0;}
  if(!ssx3_ui_menu_select_index((void *)menu,*preference,error))return 0;}
 return !o->screen||ssx3_ui_screen_set_active(o->screen,1,error);
}
static void deactivate(struct ssx3_ui_context *base,int arg)
{(void)arg;struct ssx3_fe_equipment *o=(void *)base;ssx3_menu_actor_request_active(&o->frontend->actors[o->player],0);}
static int close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_equipment *o=(void *)base;
 if(!ssx3_fe_buy_close(&o->buy,error))return 0;ssx3_ui_context_close_screens(base);o->screen=NULL;o->menu=NULL;
 memset(o->rows,0,sizeof o->rows);memset(o->checks,0,sizeof o->checks);o->help=o->heading=o->title=o->big=o->bolt=o->loading=NULL;o->phase=0;return 1;}
static int return_parent(struct ssx3_fe_equipment *o,struct ssx3_ui_object *node,int *error)
{
 struct ssx3_menu_actor *actor=&o->frontend->actors[o->player];
 actor->pending_character_audio[1]=0;actor->pending_character_audio[0]=1;
 if(!o->next&&!ssx3_fe_delegate_create_back(o->frontend,&o->context.base,node?node->command:0,&o->next,error))return 0;
 if(o->next&&!o->next->registered){enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(o->context.base.engine,o->next);
  if(status!=SSX3_UI_ENGINE_OK){*error=o->context.base.engine->native_error?o->context.base.engine->native_error:EINVAL;return 0;}}
 return 1;
}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *node,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{
 (void)node;struct ssx3_fe_equipment *o=(void *)base;if(!answer||!error)return 0;*error=0;
 if(code==2||code==3){if(!rows(o,0,0,error))return 0;*answer=1;return 1;}
 if(code==6){if(!o->menu){*error=EINVAL;return 0;}*error=ssx3_equipment_view_query_select(&o->view,o->menu,o->deltas,o->points,answer);return *error==0;}
 if(code==8){if(!o->switch_enabled){*answer=0x100;return 1;}
  o->view.buy_mode=!o->view.buy_mode;if(!set_mode(o,error))return 0;
  o->view.depth=0;for(unsigned i=0;i<20;i++)o->view.categories[i]=-1;
  if(!heading_for(o,-1,error))return 0;*error=ssx3_equipment_view_refresh(&o->view,-1);if(*error)return 0;
  if(!refresh(o,1,error))return 0;*answer=0x101;return 1;}
 if(code==0||code==1||code==7||code==9){*error=ssx3_equipment_view_query(&o->view,code,index,answer);return *error==0;}
 *answer=0x101;return 1;
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *node,uint32_t code,int *error)
{
 struct ssx3_fe_equipment *o=(void *)base;if(!error)return 0;*error=0;if(!node)return 1;
 if(code==1){if(o->view.buy_mode&&o->menu&&o->menu->selected_index<o->view.count){
   size_t n=o->view.entries[o->menu->selected_index];const char *name=o->equipment->catalog->details[n].names[7];
   if(!ssx3_equipment_icons_select(&o->icons,name,1,error))return 0;}
  return selected_update(o,error);}
 if(code==6){int nested=o->view.depth>0;
  if(nested){if(o->view.categories[o->view.depth]==3)o->pose.state=4;
   if(!heading_for(o,o->view.categories[o->view.depth-1],error))return 0;
   *error=ssx3_equipment_view_prepare_back(&o->view,&nested);if(*error)return 0;return rows(o,1,1,error);}
  return return_parent(o,node,error);}
 if(code!=5)return 1;
 if(!o->menu)return 1;size_t selected=(size_t)o->menu->window_start+node->command;
 if(selected>=o->view.count)return 1;size_t n=o->view.entries[selected];const struct ssx3_bolt_catalog *catalog=o->equipment->catalog;
 const struct ssx3_bolt_detail *d=&catalog->details[n];int32_t id=catalog->records[n].equipment_id;
 if(d->flags&0x20u){if(o->view.depth<0||o->view.depth>=19){*error=EOVERFLOW;return 0;}
  ++o->view.depth;if(!heading_for(o,id,error))return 0;o->view.categories[o->view.depth]=id;
  *error=ssx3_equipment_view_refresh(&o->view,id);if(*error)return 0;
  if(!rows(o,1,1,error))return 0;if(id==3)o->pose.state=3;return 1;}
 if(!(d->flags&4u))return 1;
 if(o->view.buy_mode){int32_t cost=ssx3_native_equipment_record_price(d);if(cost>o->credit)return 1;
  if(!d->names[0]){*error=EINVAL;return 0;}const struct ssx3_fe_buy_content content={d->names[0],"kT_CMNItemColon","kT_OVRCMNBuyItem",cost,o->credit,0};
  o->pending_id=id;o->buy_phase=0;return ssx3_fe_buy_open(&o->buy,o->frontend,base,o->player,&content,error);}
 unsigned relative=node->command;if(relative>=6){*error=EINVAL;return 0;}
 uint32_t bits=(uint32_t)o->points+(uint32_t)o->deltas[relative];int32_t total;memcpy(&total,&bits,4);if(total>3392)return 1;
 int accepted=0;*error=ssx3_native_equipment_profile_toggle(o->equipment,id,&accepted);if(*error)return 0;if(!accepted)return 1;
 *error=ssx3_native_equipment_profile_points(o->equipment,&o->points);if(*error)return 0;
 if(!refresh(o,0,error))return 0;bar(o,"overbar",0,0);bar(o,"overbar2",o->deltas[relative],1);
 *error=ssx3_native_first_state_refresh_equipment(o->frontend,o->player,o->equipment);return *error==0;
}
static int parent_notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{if(!error)return 0;*error=0;
 if(event==21&&child&&child->identity!=7)base->state_flags&=(uint16_t)~8u;
 return 1;}
static int parent_operation(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *complete,int *error)
{
 struct ssx3_fe_equipment *o=(void *)base;if(!complete||!error)return 0;*complete=0;*error=0;
 if(event==22)base->state_flags|=8u;
 if(event==22&&o->buy&&child==ssx3_fe_buy_ui(o->buy)&&ssx3_fe_buy_accepted(o->buy)){
  if(!o->buy_phase){if(!ssx3_equipment_service_purchase(o->frontend->process->services,o->player,(unsigned)o->character,
       o->pending_id,1,&o->credit,error))return 0;o->buy_phase=1;}
  if(o->buy_phase==1){if(!money(o,find(o,"1right"),o->credit,error))return 0;if(!o->menu){*error=EINVAL;return 0;}int removed=0;
   *error=ssx3_equipment_view_remove(&o->view,o->menu->selected_index,o->menu,&removed);if(*error)return 0;o->buy_phase=removed?2:3;}
  if(o->buy_phase==2){if(!refresh(o,0,error))return 0;o->buy_phase=3;}
 }
 *complete=1;return 1;
}
static int pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *consumed,int *error)
{struct ssx3_fe_equipment *o=(void *)base;return ssx3_equipment_pose_input(&o->pose,input,o->view.buy_mode,consumed,error);}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_equipment *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;int32_t controller=-1;
 *p->selected_cursor=-1;if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}
 int changed=0;if(!ssx3_equipment_icons_tick(&o->icons,o->view.buy_mode,&changed,&error))goto fail;
 if(changed&&!selected_update(o,&error))goto fail;
 if(o->loading){int loading=o->view.buy_mode?(o->icons.pending.requested||o->icons.countdown>0):!o->frontend->actors[o->player].draw_visible;
  ssx3_ui_object_set_visible(o->loading,loading);}
 struct ssx3_equipment_pose_inputs values;memcpy(&values,p->equipment_camera_inputs,sizeof values);
 if(!ssx3_equipment_pose_update(&o->pose,&values,&o->frontend->actors[o->player],p->renderer,&o->frontend->camera,&error))goto fail;return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{struct ssx3_fe_equipment *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);int32_t controller=*o->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,renderer,banks,1u<<(unsigned)controller,&error))
  if(!base->engine->native_error)base->engine->native_error=error?error:EIO;}}
static int command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t value)
{(void)base;(void)screen;(void)value;return 0;}
static int pair_query(struct ssx3_ui_context *base,struct ssx3_ui_object *node,uint32_t code,uint32_t *answer,int *error)
{(void)base;(void)node;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static const struct ssx3_ui_context_ops equipment_ops={.activate=activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent_notify,
 .parent_notify_operation=parent_operation,.update_input=input,.pre_screen_input=pre_input,.draw=draw,
 .handle_command=command,.configure_node=configure,.menu_query=query,.menu_notify=notice,.pair_query=pair_query};
