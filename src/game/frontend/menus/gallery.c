#include "frontend/menus/gallery.h"
#include "frontend/lodge/rewards_data.h"
#include "frontend/menus/gallery_images.h"
#include "frontend/lodge/reward_preview.h"
#include "frontend/equipment/buy.h"
#include "frontend/menus/bonus.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/text.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_fe_gallery {
 struct ssx3_fe_ui_context context;struct ssx3_fe_gallery **slot;struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;struct ssx3_character_process *characters;struct ssx3_fe_gallery_images images;
 struct ssx3_ui_object *icons[32],*backgrounds[32],*selected,*left,*right,*help,*name,*cost,*credit,*count,*page,*page_text,*cursor;
 struct ssx3_fe_buy *buy;struct ssx3_fe_reward_preview *preview;struct ssx3_ui_context *successor;
 float cursor_delta[2];int cursor_delta_ready;
 int32_t character,allowed_peak,credit_value;unsigned player,kind,offset,local_index,phase,return_phase,modal_phase,pending_index,records_ready;int sticky_error;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_gallery *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;struct ssx3_fe_gallery *v=o;int e=0;return ssx3_fe_gallery_close(&v,&e);}
struct ssx3_ui_context *ssx3_fe_gallery_ui(struct ssx3_fe_gallery *o){return o?&o->context.base:NULL;}
int ssx3_fe_gallery_ready(const struct ssx3_fe_gallery *o){return o&&o->images.ready;}
struct ssx3_fe_reward_preview *ssx3_fe_gallery_preview(struct ssx3_fe_gallery *o){return o?o->preview:NULL;}
int ssx3_fe_gallery_construct(struct ssx3_fe_gallery **slot,struct ssx3_native_first_state *f,uint8_t player,unsigned kind,int purchase,int *error)
{
 if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor||player>=2||kind<3||kind>8){*error=EINVAL;return 0;}
 struct ssx3_character_process *c=NULL;int32_t character=-1;
 if(!ssx3_game_services_characters(f->process->services,&c,error)||!ssx3_game_services_current_character(f->process->services,player,&character,error))return 0;
 if(character<0||character>=10){*error=EINVAL;return 0;}if(c->rewards.categories[kind].count>180){*error=EOVERFLOW;return 0;}
 struct ssx3_fe_gallery *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}ssx3_fe_ui_context_construct(&o->context,f->ui_engine);ssx3_fe_gallery_images_init(&o->images);
 o->slot=slot;o->frontend=f;o->characters=c;o->character=character;o->player=player;o->kind=kind;o->allowed_peak=-1;
 o->context.base.identity=47;o->context.base.equipment_category=(int8_t)player;o->context.base.ops=&ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;
 *f->process->selected_cursor=-1;*slot=o;if(!ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&o->context.base.controller_mask,error))return 0;
 if(purchase){uint32_t value=0;if(!ssx3_game_services_equipment_filter_value(f->process->services,player,&value,error))return 0;o->allowed_peak=(value==19||value==20)?2:value==21?3:1;}
 memcpy(&o->credit_value,&c->profiles[player][character].progress[0],sizeof o->credit_value);return 1;
}
int ssx3_fe_gallery_close(struct ssx3_fe_gallery **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_gallery *o=*slot;if(!o)return 1;if(o->context.base.registered){*error=EBUSY;return 0;}
 if(o->frontend->video_context){struct ssx3_ui_context *video=ssx3_fe_video_ui(o->frontend->video_context);
  if(video&&video->parent==&o->context.base){if(video->registered||!ssx3_ui_context_retire(video)){*error=EBUSY;return 0;}}}
 if(!ssx3_fe_buy_close(&o->buy,error)||!ssx3_fe_reward_preview_close(&o->preview,error))return 0;
 if(o->successor&&o->return_phase<3){if(o->successor->registered||!ssx3_ui_context_retire(o->successor)){*error=EBUSY;return 0;}o->successor=NULL;}
 if(o->images.manager&&!ssx3_fe_gallery_images_close(&o->images,error)){if(o->images.manager)return 0;if(!o->context.base.engine->native_error)o->context.base.engine->native_error=*error?*error:EIO;}
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static int text_literal(struct ssx3_ui_object *v,const char *text,int *error)
{if(!v)return 1;if(!v->definition||v->definition->node_kind!=7||!text){*error=EINVAL;return 0;}size_t n=strlen(text);if(n>511){*error=EOVERFLOW;return 0;}uint16_t wide[512];for(size_t i=0;i<=n;i++)wide[i]=(uint8_t)text[i];struct ssx3_ui_text *t=(void *)v;t->text_key=0;return ssx3_ui_text_set_wide(t,wide,n,&ssx3_native_process_ui_text.separator,error);}
static int text_key(struct ssx3_ui_object *v,const char *key,int *error)
{if(!v)return 1;if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(key);v->flags&=~UINT32_C(4);return 1;}
/* 85390's currency formatting, with the live configuration language. */
static int money(struct ssx3_fe_gallery *o,struct ssx3_ui_object *v,int32_t value,int *error)
{
 if(!v)return 1;struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
 unsigned language=(config->current.flags>>22)&7u;char separator=language==0?',':language==2?'.':' ';int prefix=language!=1&&language!=3;
 uint32_t magnitude=value<0?0u-(uint32_t)value:(uint32_t)value;int32_t signed_magnitude;memcpy(&signed_magnitude,&magnitude,4);
 char raw[16],out[32];snprintf(raw,sizeof raw,"%d",signed_magnitude);size_t n=0,length=strlen(raw);
 if(prefix){out[n++]='$';out[n++]=' ';}if(value<0)out[n++]='-';
 for(size_t i=0;i<length;i++){if(i&&(length-i)%3==0)out[n++]=separator;out[n++]=raw[i];}
 if(!prefix){out[n++]=' ';out[n++]='$';}out[n]=0;return text_literal(v,out,error);
}
static struct ssx3_ui_object *node(struct ssx3_fe_gallery *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 if(!error)return 0;*error=0;if(!v){*error=EINVAL;return 0;}struct ssx3_fe_gallery *o=(void *)base;
 static const char *const names[]={"helptext","arrow_up","arrow_down","orange select bar","max_rewards","num_rewards","slash","reward name","reward cost","you have amount"};
 struct ssx3_ui_object **const fields[]={&o->help,&o->left,&o->right,&o->cursor,&o->count,&o->page,NULL,&o->name,&o->cost,&o->credit};
 for(unsigned i=0;i<10;i++)if(v->identifier==ssx3_ui_name_id(names[i])){if(fields[i])*fields[i]=v;if(i==0||i==3)ssx3_ui_object_set_visible(v,0);if(i==9)return money(o,v,o->credit_value,error);return 1;}
 for(unsigned row=0;row<4;row++)for(unsigned col=0;col<8;col++){char text[16];snprintf(text,sizeof text,"ic_%u_%u",row,col);
  if(v->identifier==ssx3_ui_name_id(text)){if(!v->definition||v->definition->node_kind!=1){*error=EINVAL;return 0;}o->icons[row*8+col]=v;v->command=row*8+col;ssx3_ui_object_set_visible(v,0);return 1;}
  snprintf(text,sizeof text,"bg_%u_%u",row,col);if(v->identifier==ssx3_ui_name_id(text)){o->backgrounds[row*8+col]=v;ssx3_ui_object_set_visible(v,0);return 1;}}
 if(v->identifier==ssx3_ui_name_id("Page of text")){o->page_text=v;return text_literal(v,"",error);}
 if(v->identifier==ssx3_ui_name_id("Poster icon")){static const char *const icons[]={"poster icon","trading card icon","art icon","video icon","toys icon",NULL};const char *name=icons[o->kind-3];
  if(name){if(!v->definition||v->definition->node_kind!=1||!base->engine->textures){*error=EINVAL;return 0;}ssx3_ui_sprite_set_texture((void *)v,base->engine->textures,ssx3_ui_name_id(name));}return 1;}
 if(v->identifier==ssx3_ui_name_id("reward name colon")){static const char *const labels[]={"kT_OVRCMNPosterColon","kT_OVRCMNCardColon","kT_OVRCMNArtColon","kT_OVRCMNVideoColon","kT_OVRCMNToyColon","kT_OVRCMNCheatCharColon"};return text_key(v,labels[o->kind-3],error);}
 if(v->identifier==ssx3_ui_name_id("screentitle")){static const char *const title[]={"kT_OVRCMNPosters","kT_OVRCMNTradeCard","kT_OVRCMNArt","kT_OVRCMNVideos","kT_OVRCMNToys","kT_TITLECheatCharacter"};return text_key(v,title[o->kind-3],error);}
 return 1;
}
/* 1AC450 accumulates the real native parent chain in its authored order. */
static void absolute_position(const struct ssx3_ui_object *v,float out[3])
{memcpy(out,v->position,3*sizeof(float));for(v=v->parent;v;v=v->parent)for(unsigned i=0;i<3;i++)out[i]=ssx3_native_original_add_f32(out[i],v->position[i]);}
static size_t total_items(const struct ssx3_fe_gallery *o){return o->records_ready?o->characters->rewards.categories[o->kind].count:0;}
static int action(struct ssx3_fe_gallery *o,const char *name,int *error)
{const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&o->screen->actions,ssx3_ui_name_id(name));if(a&&a->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&o->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;}
static int page_text(struct ssx3_fe_gallery *o,unsigned current,unsigned total,int *present,int *error)
{
 *present=0;if(!o->page_text)return 1;struct ssx3_ui_engine *engine=o->context.base.engine;
 if(!engine||!engine->locale||!o->frontend->process->text_globals||!o->page_text->definition||o->page_text->definition->node_kind!=7){*error=EINVAL;return 0;}
 const uint16_t *format=NULL;if(!ssx3_ui_locale_lookup(engine->locale,ssx3_ui_name_id("kT_OVRCMNPageOf"),&format,error))return 0;
 if(!format)return text_literal(o->page_text,"",error);*present=1;
 char values[2][24];snprintf(values[0],sizeof values[0],"%u",current);snprintf(values[1],sizeof values[1],"%u",total);
 uint16_t out[512];size_t n=0;unsigned arg=0;
 for(size_t i=0;format[i];i++){
  if(format[i]!='%'){if(n==511){*error=EOVERFLOW;return 0;}out[n++]=format[i];continue;}
  uint16_t c=format[++i];if(c=='%'){if(n==511){*error=EOVERFLOW;return 0;}out[n++]='%';continue;}
  if((c!='d'&&c!='i'&&c!='u')||arg>=2){*error=ENOTSUP;return 0;}
  for(const char *v=values[arg++];*v;v++){if(n==511){*error=EOVERFLOW;return 0;}out[n++]=(uint8_t)*v;}
 }
 out[n]=0;((struct ssx3_ui_text *)o->page_text)->text_key=0;
 return ssx3_ui_text_set_wide((void *)o->page_text,out,n,&o->frontend->process->text_globals->separator,error);
}
static int refresh(struct ssx3_fe_gallery *o,int *error)
{
 size_t total=total_items(o);if(o->offset>total){*error=EINVAL;return 0;}
 for(unsigned i=0;i<32;i++){
  size_t index=(size_t)o->offset*8u+i;struct ssx3_ui_object *v=o->icons[i];
  if(!v||!o->backgrounds[i]){*error=ENODATA;return 0;}int shown=index<total&&o->images.ready;
  ssx3_ui_object_set_visible(v,shown);ssx3_ui_object_set_visible(o->backgrounds[i],shown);if(!shown)continue;
  int unlocked=0;int32_t price=0,peak=0;if(!ssx3_fe_rewards_item(o->characters,o->player,(unsigned)o->character,o->kind,index,&unlocked,&price,&peak,error))return 0;
  static const float dim[4]={0.6f,1,1,1};ssx3_ui_node_set_color(v,dim);
  if(!o->context.base.engine->textures){*error=ENODEV;return 0;}
  struct ssx3_ui_sprite *sprite=(void *)v;const struct ssx3_character_reward *r=&o->characters->rewards.categories[o->kind].items[index];
  if(unlocked){char key[5]={0};if(r->text[2]){size_t n=strlen(r->text[2]);if(n>4)n=4;memcpy(key,r->text[2],n);}
   int32_t selector=ssx3_fe_gallery_images_find(&o->images,key);
   if(selector>=0){sprite->texture=NULL;sprite->fallback_texture_selector=selector;}
   else {if(!r->text[1]){*error=ENODATA;return 0;}sprite->fallback_texture_selector=-1;ssx3_ui_sprite_set_texture(sprite,o->context.base.engine->textures,ssx3_ui_name_id(r->text[1]));}
  }else {sprite->fallback_texture_selector=-1;ssx3_ui_sprite_set_texture(sprite,o->context.base.engine->textures,ssx3_ui_name_id(o->allowed_peak>=0&&peak==o->allowed_peak?"dollar sign":"questmark"));}
 }
 unsigned pages=(unsigned)((total+7u)/8u), page_count=(pages+3u)/4u;
 /* 93C20: arrows, cursor, count labels, page text, then item detail. */
 if(o->left)ssx3_ui_object_set_visible(o->left,o->offset>0);
 if(o->right)ssx3_ui_object_set_visible(o->right,o->offset+4u<pages);
 size_t index=(size_t)o->offset*8u+o->local_index;o->selected=index<total?o->icons[o->local_index]:NULL;
 /* 95A00 publishes the actual selected color and cursor position. */
 if(o->cursor){if(o->selected&&o->cursor_delta_ready){float pos[3];absolute_position(o->selected,pos);
  o->cursor->position[0]=ssx3_native_original_add_f32(pos[0],o->cursor_delta[0]);
  o->cursor->position[1]=ssx3_native_original_add_f32(pos[1],o->cursor_delta[1]);o->cursor->position[2]=pos[2];}
  ssx3_ui_object_set_visible(o->cursor,o->selected!=NULL&&o->images.ready);}
 if(o->selected){static const float white[4]={1,1,1,1};ssx3_ui_node_set_color(o->selected,white);}
 char text[64];snprintf(text,sizeof text,"%u",pages);if(!text_literal(o->count,text,error))return 0;
 snprintf(text,sizeof text,"%zu",total);if(!text_literal(o->page,text,error))return 0;
 int has_page=0;if(!page_text(o,o->offset/4u+1u,page_count,&has_page,error))return 0;
 if(has_page){struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
  unsigned language=(config->current.flags>>22)&7u;const char *l=NULL,*r=NULL;
  if(language==0||language==2){l="L_xbox";r="R_xbox";}else if(language==1){l="LxboxFR";r="RxboxFR";}else if(language==3){l="LxboxSP";r="RxboxSP";}
  if(l){struct ssx3_ui_object *v=node(o,l);if(v)ssx3_ui_object_set_visible(v,page_count>1);v=node(o,r);if(v)ssx3_ui_object_set_visible(v,page_count>1);}}
 if(!o->selected){if(o->help)ssx3_ui_object_set_visible(o->help,0);return text_literal(o->name,"",error)&&text_literal(o->cost,"",error);}
 const struct ssx3_character_reward *r=&o->characters->rewards.categories[o->kind].items[index];int unlocked=0;int32_t price=0,peak=0;
 if(!ssx3_fe_rewards_item(o->characters,o->player,(unsigned)o->character,o->kind,index,&unlocked,&price,&peak,error))return 0;
 if(!r->text[0]){*error=ENODATA;return 0;}if(!text_literal(o->name,r->text[0],error))return 0;
 if(price>0&&!unlocked){if(!money(o,o->cost,price,error))return 0;}
 else if(!text_literal(o->cost,"",error))return 0;
 if(o->help){ssx3_ui_object_set_visible(o->help,1);const char *key=unlocked?(o->kind==8?"kT_129HELPSelectCheatChar":"kT_129HELPViewItem"):
   o->allowed_peak<0?"kT_129HELPBuyInCTM":peak==o->allowed_peak?(o->credit_value<price?"kT_129HELPSaveCashItem":"kT_129HELPBuyItem"):
   peak==1?"kT_129HELPBuyInPeak1":peak==2?"kT_129HELPBuyInPeak2":"kT_129HELPBuyInPeak3";
  /* 95530 uses the authored cheat-unlock hint for negative-peak items. */
  if(o->kind==8&&!unlocked&&peak<0){if(!r->text[2]){*error=ENODATA;return 0;}key=r->text[2];}
  if(!text_key(o->help,key,error))return 0;}
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_gallery *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(o->sticky_error){*error=o->sticky_error;return 0;}
 if(!o->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("129 rewardgallery"),p->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto fail;}o->phase=2;}
 if(o->phase==2){if(!ssx3_fe_gallery_images_start(&o->images,&o->frontend->scene_assets,p->files,p->renderer,(unsigned)o->character,o->kind,p->file_priority,error))goto fail;o->phase=3;}
 return 1;
fail:o->sticky_error=*error?*error:EIO;return 0;
}
static int transition(struct ssx3_ui_context *base,int request,int *complete,int *error)
{(void)base;(void)request;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *base,int value,int *error)
{(void)value;struct ssx3_fe_gallery *o=(void *)base;
 if(o->cursor&&o->icons[0]){float icon[3],cursor[3];absolute_position(o->icons[0],icon);absolute_position(o->cursor,cursor);
  o->cursor_delta[0]=ssx3_native_original_sub_f32(cursor[0],icon[0]);o->cursor_delta[1]=ssx3_native_original_sub_f32(cursor[1],icon[1]);o->cursor_delta_ready=1;}
 o->offset=0;return o->records_ready&&o->images.ready?refresh(o,error):1;}
static int poll(struct ssx3_ui_context *base,int *complete,int *error){(void)base;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *base,int value)
{(void)value;struct ssx3_fe_gallery *o=(void *)base;struct ssx3_ui_object *v=node(o,"Menu");if(!v)return;
 uint8_t *preference=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,47,&preference)){
  if(!base->engine->native_error)base->engine->native_error=EINVAL;return;}*preference=((struct ssx3_ui_menu *)v)->selected_index;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{*error=0;struct ssx3_fe_gallery *o=(void *)base;ssx3_ui_context_close_screens(base);o->screen=NULL;return 1;}
static int sound(struct ssx3_fe_gallery *o,unsigned id,int *error)
{struct ssx3_ui_sound *s=o->context.base.engine->sound;if(!s)return 1;if(!s->play){*error=ENOTSUP;return 0;}return s->play(s,id,error);}
static int return_back(struct ssx3_fe_gallery *o,int *error)
{
 if(!o->return_phase){if(!action(o,"TransitionOut",error))return 0;o->return_phase=1;}
 if(o->return_phase==1){if(!ssx3_fe_delegate_create_back(o->frontend,&o->context.base,(uint32_t)(o->allowed_peak>=0),&o->successor,error))return 0;
  if(!o->successor){*error=ENOMEM;return 0;}o->return_phase=2;}
 if(o->return_phase==2){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(o->context.base.engine,o->successor);if(st!=SSX3_UI_ENGINE_OK){*error=o->context.base.engine->native_error?o->context.base.engine->native_error:EINVAL;return 0;}o->return_phase=3;}
 return 1;
}

static int choose(struct ssx3_fe_gallery *o,int *error)
{
 size_t index=(size_t)o->offset*8u+o->local_index,total=total_items(o);if(index>=total)return sound(o,4,error);
 int unlocked;int32_t price,peak;if(!ssx3_fe_rewards_item(o->characters,o->player,(unsigned)o->character,o->kind,index,&unlocked,&price,&peak,error))return 0;
 const struct ssx3_character_reward *record=&o->characters->rewards.categories[o->kind].items[index];
 if(unlocked&&o->kind!=8){if(!sound(o,6,error))return 0;
  if(o->kind==6){if(!record->text[1]){*error=ENODATA;return 0;}
   if(!ssx3_fe_video_construct(&o->frontend->video_context,o->frontend,&o->context.base,record->text[1],error))return 0;
   struct ssx3_ui_context *v=ssx3_fe_video_ui(o->frontend->video_context);enum ssx3_ui_engine_status st=ssx3_ui_engine_register_modal(o->context.base.engine,v);
   if(st!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;}
  return ssx3_fe_reward_preview_open(&o->preview,o->frontend,&o->context.base,o->player,o->kind,record,error);
 }
 if(!unlocked&&o->allowed_peak>=0&&peak==o->allowed_peak&&price<=o->credit_value){
  static const char *const labels[]={"kT_OVRCMNPosterColon","kT_OVRCMNCardColon","kT_OVRCMNArtColon","kT_OVRCMNVideoColon","kT_OVRCMNToyColon","kT_OVRCMNCheatCharColon"};
  if(!record->text[0]){*error=ENODATA;return 0;}struct ssx3_fe_buy_content content={record->text[0],labels[o->kind-3],"kT_OVRCMNBuyItem",price,o->credit_value,0};
  o->pending_index=(unsigned)index;o->modal_phase=0;if(!sound(o,6,error))return 0;return ssx3_fe_buy_open(&o->buy,o->frontend,&o->context.base,(uint8_t)o->player,&content,error);
 }
 return sound(o,4,error);
}
int ssx3_fe_gallery_choose_current(struct ssx3_fe_gallery *o,int *error)
{if(!error)return 0;*error=0;if(!o||!o->screen){*error=EBUSY;return 0;}
 if(o->sticky_error){*error=o->sticky_error;return 0;}if(!choose(o,error)){o->sticky_error=*error?*error:EIO;return 0;}return 1;}
int ssx3_fe_gallery_back(struct ssx3_fe_gallery *o,int *error)
{if(!error)return 0;*error=0;if(!o||!o->screen){*error=EINVAL;return 0;}
 if(o->sticky_error){*error=o->sticky_error;return 0;}
 if(!o->return_phase){if(!sound(o,3,error))return 0;for(unsigned i=0;i<32;i++)if(o->icons[i])ssx3_ui_object_set_visible(o->icons[i],0);}
 if(!return_back(o,error)){o->sticky_error=*error?*error:EIO;return 0;}return 1;}
static int parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{if(!error)return 0;*error=0;if(event==21&&child&&child->identity!=7)base->state_flags&=(uint16_t)~8u;return 1;}
static int parent_operation(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *complete,int *error)
{
 if(!complete||!error)return 0;*complete=0;*error=0;struct ssx3_fe_gallery *o=(void *)base;
 if(event==22){base->state_flags|=8u;if(o->buy&&child==ssx3_fe_buy_ui(o->buy)&&ssx3_fe_buy_accepted(o->buy)){
   if(!o->modal_phase){if(!ssx3_fe_rewards_purchase(o->characters,o->player,(unsigned)o->character,o->kind,o->pending_index,&o->credit_value,error))return 0;o->modal_phase=1;}
   if(o->modal_phase==1){if(!money(o,o->credit,o->credit_value,error)||!refresh(o,error))return 0;o->modal_phase=2;}
  }}*complete=1;return 1;
}
static int input_action(struct ssx3_native_ui_input *input,uint8_t id,int *pressed,int *error)
{if(!ssx3_native_ui_input_action(input,id,pressed)){*error=EIO;return 0;}return 1;}
static int pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *consumed,int *error)
{
 struct ssx3_fe_gallery *o=(void *)base;*consumed=0;*error=0;int pressed=0;
 if(!input_action(input,0x7b,&pressed,error))return 0;if(pressed){if(!ssx3_fe_gallery_back(o,error))return 0;*consumed=1;return 1;}
 if(!input_action(input,0x7a,&pressed,error))return 0;if(pressed){*consumed=1;return ssx3_fe_gallery_choose_current(o,error);}
 unsigned old=o->local_index,old_offset=o->offset,row=old/8,col=old%8;size_t total=total_items(o);if(!total)return 1;
 if(!input_action(input,0x74,&pressed,error))return 0;if(pressed)col=col?col-1:7;
 else {if(!input_action(input,0x75,&pressed,error))return 0;if(pressed){col++;if(col>=8||((size_t)o->offset+row)*8+col>=total)col=0;}
 else {if(!input_action(input,0x72,&pressed,error))return 0;if(pressed)row=row?row-1:3;
 else {if(!input_action(input,0x73,&pressed,error))return 0;if(pressed){row++;if(row>=4||(total+7u)/8u<(size_t)o->offset+row)row=0;}
 else {if(!input_action(input,0x80,&pressed,error))return 0;if(pressed){o->offset=o->offset>=4?o->offset-4:(unsigned)(((total+7)/8-1)/4)*4;}
 else {if(!input_action(input,0x7e,&pressed,error))return 0;if(pressed){o->offset+=4;if((size_t)o->offset*8>=total)o->offset=0;}}}}}}
 size_t index=((size_t)o->offset+row)*8+col;if(index>=total)index=total-1;
 o->local_index=(unsigned)(index-(size_t)o->offset*8);if(o->local_index!=old||o->offset!=old_offset){int vertical=0;if(!refresh(o,error)||!input_action(input,0x72,&vertical,error))return 0;if(!vertical&&!input_action(input,0x73,&vertical,error))return 0;if(!sound(o,vertical?2:1,error))return 0;*consumed=1;return 1;}
 if(pressed){*consumed=1;return sound(o,4,error);}return 1;
}
static int update(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_gallery *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;
 /* 93BA0 publishes the rows at this update point. The constructor's real
  * character getter has already joined and decoded that catalog; no I/O
  * completion is invented here. 952C0 separately admits the actual images. */
 if(!o->records_ready){o->records_ready=1;if(o->images.ready){o->local_index=0;if(!refresh(o,&error))goto fail;}}
 if(!o->images.ready){int ready=0;if(!ssx3_fe_gallery_images_poll(&o->images,&ready,&error))goto fail;
  if(ready){o->local_index=0;if(o->records_ready&&!refresh(o,&error))goto fail;}}
 *p->selected_cursor=-1;int32_t controller=-1;if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{struct ssx3_fe_gallery *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,r,banks);int32_t c=*o->frontend->process->selected_cursor;
 if(c!=-1){int error=0;if(c<0||c>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,r,banks,1u<<(unsigned)c,&error))if(!r->native_error)r->native_error=error?error:EIO;}}
static int command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t value){(void)base;(void)screen;(void)value;return 0;}
static int notice(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,int *error){(void)b;(void)v;(void)code;*error=0;return 1;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)code;(void)index;*error=0;*answer=0x101u;return 1;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,
 .parent_notify=parent,.parent_notify_operation=parent_operation,.update_input=update,.pre_screen_input=pre_input,.draw=draw,.handle_command=command,.configure_node=configure,.menu_query=query,.menu_notify=notice};
