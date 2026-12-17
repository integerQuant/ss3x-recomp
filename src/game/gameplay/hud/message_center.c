#include "platform/common/frame_profile.h"
#include "gameplay/hud/message_center.h"
#include "audio/process/sound_cancel_outcome.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/process/process_callbacks.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include "services/process/game_loop.h"
#include "services/process/game_process_input.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/screen.h"
#include "frontend/menus/menu_layout.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/text.h"
#include "frontend/ui/textures.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/input.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/context_lookup.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/ui/screen9.h"
#include "gameplay/ui/ui_runtime.h"
#include "gameplay/views/process.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

static int profile_access(struct ssx3_native_gameplay_state *g,struct ssx3_character_settings **out)
{
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->services||!out)return EINVAL;
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 int present=0,e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
 unsigned selection=characters->active_selections[0];int32_t profile=-1;
 if(selection>=6||!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=3)return ERANGE;
 int32_t character=data->current_selections[selection].character;if(character<0||character>=10)return ERANGE;
 *out=&characters->profiles[profile][character];return 0;
}
int ssx3_gameplay_message_center_user_count(struct ssx3_native_gameplay_state *g,uint8_t *count)
{
 if(!count)return EINVAL;struct ssx3_character_settings *profile=NULL;
 int e=profile_access(g,&profile);if(e)return e;*count=profile->result_enabled;return 0;
}
int ssx3_gameplay_message_center_family_count(struct ssx3_native_gameplay_state *g,uint32_t kind,int expanded,int32_t *out)
{
 if(!g||!g->process||!out)return EINVAL;uint32_t count=0;
 for(unsigned i=0;i<61;i++){
  const struct ssx3_message_center_family *f=&g->process->message_center.families[i];if(f->kind!=kind)continue;
  if(!expanded&&f->expandable){struct ssx3_character_settings *profile=NULL;int e=profile_access(g,&profile);if(e)return e;
   if(!(profile->result_flags[i/32]&(UINT32_C(1)<<(i%32)))){++count;continue;}}
  count+=f->count;
 }
 memcpy(out,&count,sizeof count);return 0;
}
int ssx3_gameplay_message_center_family_item(struct ssx3_native_gameplay_state *g,uint32_t kind,int32_t position,int collapsed,int32_t *out)
{
 if(!g||!g->process||!out)return EINVAL;int32_t accumulated=0;
 for(unsigned i=0;i<61;i++){
  const struct ssx3_message_center_family *f=&g->process->message_center.families[i];if(f->kind!=kind)continue;
  int32_t count=(int32_t)f->count;
  if(collapsed&&f->expandable){struct ssx3_character_settings *profile=NULL;int e=profile_access(g,&profile);if(e)return e;
   if(!(profile->result_flags[i/32]&(UINT32_C(1)<<(i%32))))count=1;}
  if(accumulated+count>position){*out=(int32_t)f->first-accumulated+position;return 0;}
  accumulated+=count;
 }
 *out=-1;return 0;
}
static void initialize_families(struct ssx3_message_center_data *m)
{
 static const uint8_t counts[61]={0,6,6,6,6,6,6,11,17,7,6,8,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,16,16,16,16,16,16,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1};
 m->initialized=1;
 for(unsigned i=0;i<61;i++)m->families[i].count=counts[i];
 m->families[0].first=0;
 for(unsigned i=1;i<61;i++)m->families[i].first=m->families[i-1].first+m->families[i-1].count;
}
int ssx3_gameplay_message_center_maintenance(struct ssx3_native_gameplay_state *g,uint32_t tick)
{
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->services||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_message_center_data *m=&g->process->message_center;
 if(m->visible)return 0;
 if(!m->initialized)initialize_families(m);
 uint32_t elapsed=tick-m->last_tick;int32_t signed_elapsed;memcpy(&signed_elapsed,&elapsed,sizeof signed_elapsed);
 if(signed_elapsed<=600)return 0;
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 for(unsigned i=0;i<61;i++){
  int present=0,e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
  struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
  unsigned selection=characters->active_selections[0];int32_t profile=-1;
  if(selection>=6||!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=3)return ERANGE;
  int32_t character=data->current_selections[selection].character;if(character<0||character>=10)return ERANGE;
  volatile uint32_t bit=characters->profiles[profile][character].result_flags[i/32]&(UINT32_C(1)<<(i%32));(void)bit;
 }
 m->last_tick=tick;return 0;
}
struct message_pda {
 struct ssx3_ui_context base;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_ui_screen *screen,*background;
 unsigned stage;int failure;
};
static int pda_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct message_pda *p=(void *)((char *)owner - offsetof(struct message_pda,allocation));
 if(&p->base!=base||!p->game||!p->game->process||p->game->process->message_center.pda!=base)return 0;
 ssx3_ui_context_close(base);p->game->process->message_center.pda=NULL;free(p);return 1;
}
static int pda_close_screens(struct ssx3_ui_context *base,int *error)
{if(!base||!error)return 0;*error=0;ssx3_ui_context_close_screens(base);return 1;}
static const struct ssx3_ui_context_ops pda_ops={.close_screens=pda_close_screens,.update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_fe_ui_context_draw_screens};
static int pda_format_temperature(const uint16_t *format,int32_t temperature,uint16_t *out,size_t cap)
{
 size_t pos=0;unsigned argument=0;
 for(size_t i=0;format[i];i++){
  if(format[i]!='%'){if(pos+1>=cap)return EOVERFLOW;out[pos++]=format[i];continue;}
  uint16_t code=format[++i];if(!code)return EINVAL;
  if(code=='%'){if(pos+1>=cap)return EOVERFLOW;out[pos++]='%';continue;}
  if(argument==0&&(code=='d'||code=='i')){
   char text[24];int n=snprintf(text,sizeof text,"%d",temperature);if(n<0||(size_t)n>=sizeof text||pos+(size_t)n>=cap)return EOVERFLOW;
   for(int j=0;j<n;j++)out[pos++]=(uint8_t)text[j];++argument;continue;
  }
  if(argument==1&&(code=='c'||code=='C')){if(pos+1>=cap)return EOVERFLOW;out[pos++]='C';++argument;continue;}
  return ENOTSUP;
 }
 out[pos]=0;return 0;
}
static int pda_open_screen(struct message_pda *p,struct ssx3_ui_screen **screen,const char *name,unsigned event)
{
 const float *initial=p->game->process->frontend->ui_object_initial;if(!initial)return ENODATA;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(p->base.engine,screen,&p->base,ssx3_ui_name_id(name),initial);
 if(status==SSX3_UI_ENGINE_NOT_FOUND)return 0;
 if(status!=SSX3_UI_ENGINE_OK)return status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;
 return ssx3_ui_event_enqueue(&(*screen)->events,(uint16_t)event,0)==SSX3_UI_ACTION_OK?0:ENOMEM;
}
int ssx3_gameplay_pda_open(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->process->frontend||!g->process->callbacks||!g->ui)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct message_pda *p=(void *)g->process->message_center.pda;int e=0;
 if(!p){p=calloc(1,sizeof *p);if(!p)return ENOMEM;
  ssx3_fe_ui_context_construct((struct ssx3_fe_ui_context *)&p->base,g->ui);p->base.identity=39;
  p->base.ops=&pda_ops;p->base.allocation_owner=&p->allocation;p->base.destroy_allocation=pda_destroy;p->base.state_flags|=0x60u;p->game=g;
  g->process->message_center.pda=&p->base;
 }
 if(p->game!=g||p->base.engine!=g->ui)return EBUSY;if(p->failure)return p->failure;
 if(p->stage==0){e=pda_open_screen(p,&p->screen,"PDATemplate",0);if(e){p->failure=e;return e;}p->stage=1;}
 if(p->stage==1&&!p->screen){p->failure=ENODATA;return p->failure;}
 if(p->stage==1){e=pda_open_screen(p,&p->background,"bganim1",1);if(e){p->failure=e;return e;}p->stage=2;}
 if(p->stage==2){
  struct ssx3_ui_object *object=p->screen?ssx3_ui_graph_find(&p->screen->graph,ssx3_ui_name_id("temperature")):NULL;
  if(object){
   if(!object->definition||object->definition->node_kind!=7||!g->ui->locale||!g->ui->text_globals||!g->process->engine){p->failure=ENODATA;return p->failure;}
   struct ssx3_ui_text *text=(void *)object;const uint16_t *format=NULL;int native=0;
   if(!ssx3_ui_locale_lookup(g->ui->locale,text->text_key,&format,&native)){p->failure=native?native:EIO;return p->failure;}
   if(format){uint32_t raw=atomic_load(&g->process->engine->loop.game_updates);int32_t now;memcpy(&now,&raw,sizeof now);
    int32_t temperature=-10-(now/3600)%15;uint16_t value[256];e=pda_format_temperature(format,temperature,value,256);if(e){p->failure=e;return e;}
    size_t n=0;while(value[n])++n;if(!ssx3_ui_text_set_wide(text,value,n,&g->ui->text_globals->separator,&native)){p->failure=native?native:EIO;return p->failure;}
   }
  }
  p->stage=3;
 }
 if(p->stage==3){
  p->base.previous=g->ui->last_context;
  if(g->ui->last_context)g->ui->last_context->next=&p->base;else g->ui->first_context=&p->base;
  g->ui->last_context=&p->base;p->base.registered=1;p->stage=4;
 }
 return 0;
}
int ssx3_gameplay_pda_close(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_ui_context *context=g->process->message_center.pda;if(!context)return 0;
 int error=0;if(!pda_close_screens(context,&error))return error?error:EIO;
 return ssx3_ui_context_retire(context)?0:EBUSY;
}
struct message_popup;
struct message_context {
 struct ssx3_ui_context base;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_ui_screen *screen;
 struct message_popup *popup;
 const struct ssx3_ui_texture_element *textures[3];
 struct ssx3_ui_object *unread[8],*folder[8],*from[8],*subject[8],*number[8];
 struct ssx3_ui_object *total,*unread_total,*menu,*none,*xby,*btext3,*xba,*btext1,*up,*down;
 float wrap_margin;
 int32_t mode,scroll;uint8_t delete_available,delete_known;
 unsigned activate_stage,close_stage,viewport_resume,hud_inhibited;
};
static int message_open_popup(struct message_context *,uint32_t,uint32_t);
static int message_configure(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 if(!base||!object||!error)return 0;*error=0;struct message_context *m=(void *)base;
 struct {const char *name;struct ssx3_ui_object **out;} fixed[]={
  {"xby",&m->xby},{"btext3",&m->btext3},{"xba",&m->xba},{"btext1",&m->btext1},
  {"TotalMessagesLabel",&m->total},{"UnreadMessagesLabel",&m->unread_total},{"MenuFroms",&m->menu},
  {"NoMessage",&m->none},{"arr_up",&m->up},{"arr_down",&m->down}};
 for(unsigned i=0;i<sizeof fixed/sizeof fixed[0];i++)if(object->identifier==ssx3_ui_name_id(fixed[i].name)){
  *fixed[i].out=object;if(fixed[i].out==&m->none)ssx3_ui_object_set_visible(object,0);return 1;
 }
 if(object->identifier==ssx3_ui_name_id("MessageView")){ssx3_ui_object_set_visible(object,0);return 1;}
 const char *names[5]={"UnreadMail%d","FAQIcon%d","From%d","Subject%d","Number%d"};
 struct ssx3_ui_object **arrays[5]={m->unread,m->folder,m->from,m->subject,m->number};char name[32];
 for(unsigned n=0;n<8;n++)for(unsigned a=0;a<5;a++){
  int length=snprintf(name,sizeof name,names[a],n);if(length<0||(size_t)length>=sizeof name){*error=EOVERFLOW;return 0;}
  if(object->identifier==ssx3_ui_name_id(name)){arrays[a][n]=object;
   if(a==3){if(!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)object)->text_flags|=0x40u;}
   return 1;
  }
 }
 return 1;
}
static int message_hud(struct message_context *m,uint32_t event,int *error)
{
 struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(m->base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(!hud)return 1;if(!hud->ops||!hud->ops->context_event){*error=ENOTSUP;return 0;}
 int32_t result=0;return hud->ops->context_event(hud,event,0,&result,error);
}
static void message_visible(struct ssx3_ui_object *object,int visible)
{if(object)ssx3_ui_object_set_visible(object,visible);}
static void message_named_visible(struct message_context *m,const char *name,int visible)
{if(m->screen)message_visible(ssx3_ui_graph_find(&m->screen->graph,ssx3_ui_name_id(name)),visible);}
static int message_text_key(struct ssx3_ui_object *object,uint32_t key)
{
 if(!object)return 0;if(!object->definition||object->definition->node_kind!=7)return EINVAL;
 struct ssx3_ui_text *text=(void *)object;text->text_key=key;object->flags&=~4u;return 0;
}
static int message_text_ascii(struct message_context *m,struct ssx3_ui_object *object,const char *value)
{
 if(!object)return 0;if(!object->definition||object->definition->node_kind!=7||!m->base.engine->text_globals)return EINVAL;
 size_t n=strlen(value);if(n>=64)return EOVERFLOW;uint16_t wide[64];
 for(size_t i=0;i<n;i++)wide[i]=(uint8_t)value[i];wide[n]=0;int error=0;
 return ssx3_ui_text_set_wide((void *)object,wide,n,&m->base.engine->text_globals->separator,&error)?0:error?error:EIO;
}
static int message_text_count(struct message_context *m,struct ssx3_ui_object *object,const char *key,unsigned value)
{
 if(!object)return 0;if(!object->definition||object->definition->node_kind!=7||!m->base.engine->locale||!m->base.engine->text_globals)return ENODATA;
 struct ssx3_ui_locale_loan loan={0};int error=0;
 if(!ssx3_ui_locale_lookup_loan(m->base.engine->locale,ssx3_ui_name_id(key),&loan,&error))return error?error:EIO;
 if(!loan.text){ssx3_ui_locale_release_loan(&loan);return 0;}
 char digits[16];int n=snprintf(digits,sizeof digits,"%u",value);if(n<0||(size_t)n>=sizeof digits){ssx3_ui_locale_release_loan(&loan);return EOVERFLOW;}
 uint16_t wide[256];size_t pos=0;int used=0;
 for(size_t i=0;loan.text[i];i++){
  uint16_t ch=loan.text[i];if(ch=='%'){
   ch=loan.text[++i];if(ch=='%'){}else if((ch=='d'||ch=='i'||ch=='u')&&!used){
    if(pos+(size_t)n>=256){error=EOVERFLOW;break;}for(int j=0;j<n;j++)wide[pos++]=(uint8_t)digits[j];used=1;continue;
   }else {error=ENOTSUP;break;}
  }
  if(pos+1>=256){error=EOVERFLOW;break;}wide[pos++]=ch;
 }
 if(!error){wide[pos]=0;if(!ssx3_ui_text_set_wide((void *)object,wide,pos,&m->base.engine->text_globals->separator,&error)&&!error)error=EIO;}
 ssx3_ui_locale_release_loan(&loan);return error;
}
static uint32_t message_sender_key(uint32_t author)
{
 static const char *names[13]={"kT_CHARMoby","kT_CHARKaori","kT_CHARAllegra","kT_CHARMac","kT_CHARZoe","kT_CHARGriff","kT_CHARElise","kT_CHARNate","kT_CHARPsymon","kT_CHARViggo","kT_CMNGameTitle","kT_CMNDJAtomica","kT_FAQFolder"};
 return author<13?ssx3_ui_name_id(names[author]):0;
}
static int message_item_ordinal(const struct ssx3_message_center_data *state,uint32_t item,int32_t *out)
{
 if(!state||!out||item>=256)return EINVAL;uint32_t target=state->items[item].family;if(target>=61)return ERANGE;
 int32_t ordinal=0;uint32_t index=0;
 while(index<=item){uint32_t family=state->items[index].family;if(family>=61)return ERANGE;
  const struct ssx3_message_center_family *record=&state->families[family];
  if(!record->count||record->first>index||record->count>256-index)return ERANGE;
  if(item<record->first+record->count){*out=record->style==state->families[target].style?ordinal+(int32_t)(item-record->first):ordinal-1;return 0;}
  if(record->style==state->families[target].style)ordinal+=(int32_t)record->count;index+=record->count;
 }
 *out=ordinal-1;return 0;
}
static int message_item_parameter(const struct ssx3_message_center_data *state,uint32_t item,int expanded,int require_dynamic,uint8_t *out)
{
 if(!state||!out||item>=256)return EINVAL;*out=0xff;if(!expanded||(require_dynamic&&state->items[item].kind!=1))return 0;
 uint32_t family=state->items[item].family;if(family>=61)return ERANGE;int32_t ordinal=0;int e=message_item_ordinal(state,item,&ordinal);if(e)return e;
 switch(state->families[family].style){case 3:ordinal/=2;ordinal%=10;break;case 4:ordinal%=10;break;case 5:ordinal%=11;break;case 8:ordinal%=4;break;default:ordinal%=1;break;}
 *out=(uint8_t)ordinal;return 0;
}
static int message_subject_key(struct message_context *m,uint32_t item,uint8_t number,uint32_t *out)
{
 if(item>=256||!out)return ERANGE;struct ssx3_message_center_data *state=&m->game->process->message_center;
 const struct ssx3_message_center_item *record=&state->items[item];if(record->family>=61)return ERANGE;
 if(record->kind!=1){*out=record->field_10;return 0;}
 uint32_t style=state->families[record->family].style;const char *format=NULL;
 if(style==3){if(item<115||item>138)return ENOTSUP;format=(item&1)?"kT_MSGSubjectBCFinishLoss%u":"kT_MSGSubjectBCFinishWin%u";}
 else if(style==5)format="kT_MSGSubjectAggression%u";
 else if(style==4)format="kT_MSGSubjectForeshadow%u";
 else if(style==8)format="kT_MSGSubjectBeatThePeak%u";
 else return ENOTSUP;
 char name[64];int n=snprintf(name,sizeof name,format,(unsigned)number);if(n<0||(size_t)n>=sizeof name)return EOVERFLOW;
 *out=ssx3_ui_name_id(name);return 0;
}
static int message_set_menu_count(struct message_context *m,unsigned count,int preserve)
{
 if(!m->menu||!m->menu->definition||m->menu->definition->node_kind!=3)return ENODATA;
 struct ssx3_ui_menu *menu=(void *)m->menu;uint8_t selected=menu->selected_index;unsigned children=0;
 for(struct ssx3_ui_object *p=menu->group.first;p;p=p->next)++children;
 menu->menu_flags|=4u;menu->selected_index=0;menu->selection_limit=(uint8_t)count;menu->item_count=(uint8_t)children;menu->window_start=0;
 if(preserve){menu->selected_index=selected;menu->window_start=(uint8_t)m->scroll;}return 0;
}
static int message_row(struct message_context *m,unsigned row,int32_t user,uint32_t item,uint8_t parameter,struct ssx3_character_settings *profile)
{
 struct ssx3_message_center_data *state=&m->game->process->message_center;if(item>=256||row>=8)return ERANGE;
 const struct ssx3_message_center_item *record=&state->items[item];if(record->family>=61)return ERANGE;
 const struct ssx3_message_center_family *family=&state->families[record->family];
 uint32_t bit=UINT32_C(1)<<(record->family%32);int open=(profile->result_flags[record->family/32]&bit)!=0;
 if(user<0){
  if(family->expandable&&m->folder[row]){struct ssx3_ui_object *object=m->folder[row];
   if(!object->definition||object->definition->node_kind!=1)return ENOTSUP;
   struct ssx3_ui_sprite *sprite=(void *)object;sprite->fallback_texture_selector=-1;
   sprite->texture=item==family->first?m->textures[open?1:0]:m->textures[2];
  }
  message_visible(m->unread[row],0);message_visible(m->folder[row],1);
 }else {message_visible(m->unread[row],!(profile->challenge_flags&(UINT32_C(1)<<((unsigned)user&31u))));message_visible(m->folder[row],0);}
 if(m->number[row]){char number[32];
  if(!family->expandable){int n=snprintf(number,sizeof number,"%d.",(int)(m->scroll+(int32_t)row+1));if(n<0||(size_t)n>=sizeof number)return EOVERFLOW;}
  else if(item==family->first)memcpy(number,open?"-":"+",2);
  else memcpy(number," >",3);
  int e=message_text_ascii(m,m->number[row],number);if(e)return e;message_visible(m->number[row],1);
 }
 int e=message_text_key(m->from[row],message_sender_key(record->field_c));if(e)return e;
 if(m->from[row]){message_visible(m->from[row],1);m->from[row]->command=item;}
 uint32_t key=0;e=message_subject_key(m,item,parameter,&key);if(e)return e;
 e=message_text_key(m->subject[row],key);if(e)return e;message_visible(m->subject[row],1);return 0;
}
static int message_populate(struct message_context *m)
{
 struct ssx3_native_gameplay_state *g=m->game;struct ssx3_message_center_data *state=&g->process->message_center;
 int32_t families=0;int e=ssx3_gameplay_message_center_family_count(g,4,state->expanded,&families);if(e)return e;
 struct ssx3_character_settings *profile=NULL;e=profile_access(g,&profile);if(e)return e;unsigned users=profile->result_enabled;
 if(users>25)return ERANGE;
 const char *groups[]={"MessageNumbers","MessageFroms","MessageSubjects","UnreadMailBitmaps","MessageHighlights"};
 if((int32_t)users+families==0){for(unsigned i=0;i<5;i++)message_named_visible(m,groups[i],0);
  message_named_visible(m,"NoMessages",1);message_visible(m->xba,0);message_visible(m->btext1,0);message_visible(m->xby,0);message_visible(m->btext3,0);
 }else {
  for(unsigned i=0;i<4;i++)message_named_visible(m,groups[i],1);message_named_visible(m,"NoMessages",0);message_visible(m->xba,1);message_visible(m->btext1,1);
  for(unsigned row=0;row<8;row++){
   int32_t user=(int32_t)users-(int32_t)row-m->scroll-1;uint32_t item=0;uint8_t parameter=0xff;
   if(user>=0){item=profile->challenges[user].value;parameter=(uint8_t)profile->challenges[user].retained;}
   else if(user+families>=0){int32_t selected=-1;e=ssx3_gameplay_message_center_family_item(g,4,-1-user,!state->expanded,&selected);if(e)return e;if(selected<0)return ERANGE;item=(uint32_t)selected;}
   else {message_visible(m->unread[row],0);message_visible(m->folder[row],0);message_visible(m->from[row],0);message_visible(m->subject[row],0);message_visible(m->number[row],0);continue;}
   if(item>=256)return ERANGE;
   if(user<0){e=message_item_parameter(state,item,state->expanded,1,&parameter);if(e)return e;}
   e=profile_access(g,&profile);if(e)return e;
   e=message_row(m,row,user,item,parameter,profile);if(e)return e;
  }
 }
 return message_set_menu_count(m,users+(unsigned)families,1);
}
static int message_labels(struct message_context *m)
{
 struct ssx3_character_settings *profile=NULL;int e=profile_access(m->game,&profile);if(e)return e;
 unsigned count=profile->result_enabled;if(count>25)return ERANGE;unsigned unread=0;
 for(unsigned i=0;i<count;i++)if(!(profile->challenge_flags&(UINT32_C(1)<<i)))++unread;
 e=message_text_count(m,m->total,"kT_OVRCMNTotalMsg",count);if(e)return e;
 return message_text_count(m,m->unread_total,"kT_OVRCMNUnread",unread);
}
static int message_buttons(struct message_context *m)
{
 if(!m->menu||!m->menu->definition||m->menu->definition->node_kind!=3)return ENODATA;
 struct ssx3_ui_menu *menu=(void *)m->menu;struct ssx3_character_settings *profile=NULL;int e=profile_access(m->game,&profile);if(e)return e;
 int32_t user=(int32_t)profile->result_enabled-(int32_t)menu->selected_index-1;const char *key="kT_BTNView";
 if(user<0){message_visible(m->xby,0);message_visible(m->btext3,0);
  if(m->btext1){int32_t item=-1;e=ssx3_gameplay_message_center_family_item(m->game,4,-1-user,1,&item);if(e)return e;
   if(item>=0&&item<256){struct ssx3_message_center_data *state=&m->game->process->message_center;
    uint32_t family=state->items[item].family;if(family>=61)return ERANGE;
    if((uint32_t)item==state->families[family].first){e=profile_access(m->game,&profile);if(e)return e;
     key=(profile->result_flags[family/32]&(UINT32_C(1)<<(family%32)))?"kT_BTNCollapse":"kT_BTNExpand";}
   }
  }
 }else {message_visible(m->xby,1);message_visible(m->btext3,1);}
 return message_text_key(m->btext1,ssx3_ui_name_id(key));
}
static int message_arrows(struct message_context *m)
{
 message_visible(m->up,m->scroll!=0);int32_t families=0;
 int e=ssx3_gameplay_message_center_family_count(m->game,4,m->game->process->message_center.expanded,&families);if(e)return e;
 uint8_t users=0;e=ssx3_gameplay_message_center_user_count(m->game,&users);if(e)return e;
 message_visible(m->down,(int32_t)users+families>m->scroll+8);return 0;
}
static int message_activate(struct ssx3_ui_context *base,int *error)
{
 if(!base||!error)return 0;*error=0;struct message_context *m=(void *)base;struct ssx3_native_gameplay_state *g=m->game;
 if(!m->activate_stage){const float *initial=g->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;return 0;}
  if(!m->screen){enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&m->screen,base,ssx3_ui_name_id("112messagecenter"),initial);
   if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOT_FOUND?ENODATA:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}}
  if(ssx3_ui_event_enqueue(&m->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}m->activate_stage=1;
 }
 if(m->activate_stage==1){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(g,&state);if(e){*error=e;return 0;}
  if(state){e=ssx3_native_gameplay_viewport_reset(g);if(e){*error=e;return 0;}m->viewport_resume=state==1||state==3;}
  if(!message_hud(m,3,error))return 0;m->hud_inhibited=1;m->activate_stage=2;
 }
 if(m->activate_stage==2){if(m->mode==0||m->mode==1){int e=ssx3_gameplay_pda_open(g);if(e){*error=e;return 0;}}m->activate_stage=3;}
 if(m->activate_stage==3){int32_t count=0;uint8_t users=0;int e=ssx3_gameplay_message_center_family_count(g,4,1,&count);if(!e)e=ssx3_gameplay_message_center_user_count(g,&users);if(!e)e=message_set_menu_count(m,(unsigned)count+users,0);if(e){*error=e;return 0;}m->scroll=0;m->activate_stage=4;}
 if(m->activate_stage==4){int e=message_populate(m);if(e){*error=e;return 0;}m->activate_stage=5;}
 if(m->activate_stage==5){int e=message_labels(m);if(e){*error=e;return 0;}m->activate_stage=6;}
 if(m->activate_stage==6){int e=message_buttons(m);if(e){*error=e;return 0;}m->activate_stage=7;}
 if(m->activate_stage==7){int e=message_arrows(m);if(e){*error=e;return 0;}g->process->message_center.visible=1;m->activate_stage=8;}
 return 1;
}
static int message_apply(struct ssx3_ui_context *base,int requested,int *error)
{
 (void)requested;struct message_context *m=(void *)base;*error=0;
 if(!m->menu){*error=ENODATA;return 0;}struct ssx3_ui_menu *menu=(void *)m->menu;
 if(m->mode==0||m->mode==1){
  struct ssx3_character_settings *profile=NULL;int e=profile_access(m->game,&profile);if(e){*error=e;return 0;}
  int32_t families=0;e=ssx3_gameplay_message_center_family_count(m->game,4,0,&families);if(e){*error=e;return 0;}
  unsigned users=profile->result_enabled;int32_t position=-1;
  for(unsigned i=0;i<users+(unsigned)families;i++){int32_t user=(int32_t)users-(int32_t)i-1;uint32_t id;
   if(user>=0)id=profile->challenges[user].value;else{int32_t found=-1;e=ssx3_gameplay_message_center_family_item(m->game,4,-1-user,1,&found);if(e){*error=e;return 0;}if(found<0)continue;id=(uint32_t)found;}
   if(id==37){position=(int32_t)i;break;}}
  if(!ssx3_ui_menu_select_index(menu,position<0?255:(uint8_t)position,error))return 0;
  if(!ssx3_ui_node_set_active(m->menu,1,error))return 0;
  e=message_open_popup(m,37,UINT32_MAX);
  if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_MESSAGE_POPUP mode=%d item=37 error=%d\n",m->mode,e);
  if(e){*error=e;return 0;}return 1;
 }
 return ssx3_ui_node_set_active(m->menu,1,error);
}
static int message_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;*complete=0;*error=0;return 1;}
static int message_poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;*complete=0;*error=0;return 1;}
static void message_deactivate(struct ssx3_ui_context *base,int requested){(void)base;(void)requested;}
static int message_parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{
 (void)child;struct message_context *m=(void *)base;*error=0;if(event==20){int e=message_populate(m);if(!e)e=message_labels(m);if(e){*error=e;return 0;}
  if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}}
 return 1;
}
static int message_close_screens(struct ssx3_ui_context *base,int *error)
{
 if(!base||!error)return 0;*error=0;struct message_context *m=(void *)base;struct ssx3_native_gameplay_state *g=m->game;
 struct ssx3_message_center_data *state=&g->process->message_center;
 if(!m->close_stage){if(m->mode==0||m->mode==1){int e=ssx3_game_services_message_center_set_open(g->process->frontend->services,m->mode==0);if(e){*error=e;return 0;}}m->close_stage=1;}
 if(m->close_stage==1){if(m->mode==0||m->mode==1){int e=ssx3_gameplay_pda_close(g);if(e){*error=e;return 0;}}m->close_stage=2;}
 if(m->close_stage==2){if(state->stack_owned){struct ssx3_game_view_process *camera=&g->process->camera;
   if(camera->frame_stack_index<=0||camera->frame_stack_index>=8||camera->frame_stack[camera->frame_stack_index]!=12){*error=EBUSY;return 0;}
   int32_t prior=camera->frame_stack[camera->frame_stack_index-1];if(prior<0||prior>=13){*error=ERANGE;return 0;}
   --camera->frame_stack_index;camera->frame_flags=camera->frame_flag_table[prior];state->stack_owned=0;
  }m->close_stage=3;}
 if(m->close_stage==3){if(m->viewport_resume){int e=ssx3_native_gameplay_viewport_enable(g);if(e){*error=e;return 0;}m->viewport_resume=0;}m->close_stage=4;}
 if(m->close_stage==4){if(m->hud_inhibited&&!message_hud(m,4,error))return 0;m->hud_inhibited=0;m->close_stage=5;}
 ssx3_ui_context_close_screens(base);m->screen=NULL;state->visible=0;return 1;
}
static int message_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct message_context *m=(void *)((char *)owner - offsetof(struct message_context,allocation));
 if(&m->base!=base||!m->game||m->game->process->message_center.context!=base)return 0;
 ssx3_ui_context_close(base);int e=ssx3_native_gameplay_viewport_release_child(m->game);if(e){if(!m->game->process->message_center.retirement.cleanup_error)m->game->process->message_center.retirement.cleanup_error=e;return 0;}
 m->game->process->message_center.context=NULL;free(m);return 1;
}
struct message_popup {
 struct ssx3_ui_context base;
 struct ssx3_ui_context_owner allocation;
 struct message_context *parent;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_object *from,*subject,*number,*number_label,*body,*remove,*keep,*keep_text;
 float wrap_margin;
 uint32_t item,display_number;
};
static void message_wrap(struct ssx3_ui_object *o,float width,int changed)
{
 if(!o||!ssx3_ui_text_is(o))return;
 o->parameters[0]=width;
 if(changed&&((struct ssx3_ui_text *)o)->text_key)o->flags&=~4u;
}
static void message_draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 struct message_context *m=(void *)base;
 float margin=ssx3_fe_menu_margin(r);
 if(m->screen&&(margin>0.0f||m->wrap_margin!=margin)){
  float width=380.0f+ssx3_fe_message_edge(margin)-ssx3_fe_message_subject(margin);
  for(unsigned i=0;i<8;i++)message_wrap(m->subject[i],width,m->wrap_margin!=margin);
  m->wrap_margin=margin;
 }
 struct ssx3_ui_object *hidden[3];unsigned count=0;
 if(margin>0.0f&&m->screen&&m->popup&&m->popup->screen&&(m->popup->screen->root.flags&0x40u)){
  for(struct ssx3_ui_object *o=m->screen->first;o;o=o->next){
   if((o->flags&0x40u)&&(o->identifier==0x0781a584||o->identifier==0x03253174||o->identifier==0x09cbb693)&&count<3){
    hidden[count++]=o;message_visible(o,0);
   }
  }
 }
 ssx3_fe_ui_context_draw_screens(base,r,banks);
 for(unsigned i=0;i<count;i++)message_visible(hidden[i],1);
}
static void popup_draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 struct message_popup *p=(void *)base;
 float margin=ssx3_fe_menu_margin(r);
 if(p->screen&&(margin>0.0f||p->wrap_margin!=margin)){
  float extra=2.0f*ssx3_fe_message_edge(margin);
  message_wrap(p->body,522.0f+extra,p->wrap_margin!=margin);
  message_wrap(p->subject,400.0f+extra-ssx3_fe_message_gap(margin),p->wrap_margin!=margin);
  p->wrap_margin=margin;
 }
 ssx3_fe_ui_context_draw_screens(base,r,banks);
}
static int popup_configure(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 if(!base||!object||!error)return 0;*error=0;struct message_popup *p=(void *)base;
 ssx3_ui_object_set_visible(object,1);
 struct {const char *name;struct ssx3_ui_object **out;} nodes[]={
  {"From",&p->from},{"Subject",&p->subject},{"Number",&p->number},{"NumberLabel",&p->number_label},
  {"MessageLine0",&p->body},{"MV_DeleteMessage",&p->remove},{"MV_KeepMessage",&p->keep_text},{"xby",&p->keep}};
 for(unsigned i=0;i<sizeof nodes/sizeof nodes[0];i++)if(object->identifier==ssx3_ui_name_id(nodes[i].name)){*nodes[i].out=object;break;}
 if(object->identifier==ssx3_ui_name_id("MenuDummy")){if(!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}((struct ssx3_ui_menu *)object)->menu_flags|=8u;}return 1;
}
static int popup_activate(struct ssx3_ui_context *base,int *error)
{
 if(!base||!error)return 0;*error=0;struct message_popup *p=(void *)base;
 const float *initial=p->parent->game->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;return 0;}
 if(!p->screen){enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&p->screen,base,ssx3_ui_name_id("113ViewMessage"),initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENODATA;return 0;}}
 if(ssx3_ui_event_enqueue(&p->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;
}
static int popup_content(struct ssx3_ui_context *base,int active,int *error)
{
 if(!base||!error)return 0;*error=0;if(!active)return 1;struct message_popup *p=(void *)base;
 struct message_context *m=p->parent;struct ssx3_message_center_data *state=&m->game->process->message_center;
 if(p->item>=256||state->items[p->item].family>=61){*error=ERANGE;return 0;}
 const struct ssx3_message_center_item *item=&state->items[p->item];const struct ssx3_message_center_family *family=&state->families[item->family];
 if(family->kind==4){message_visible(p->remove,0);message_visible(p->keep,0);int e=message_text_key(p->keep_text,ssx3_ui_name_id("kT_BTNKeepMsg"));if(e){*error=e;return 0;}}
 if(p->number){int e;if(family->kind==4){int32_t ordinal=0;e=message_item_ordinal(state,p->item,&ordinal);if(e){*error=e;return 0;}
   e=message_text_count(m,p->number,"kT_MSGFAQNumber",(unsigned)ordinal);
  }else{char text[32];int n=snprintf(text,sizeof text,"%u",p->display_number);e=n<0||(size_t)n>=sizeof text?EOVERFLOW:message_text_ascii(m,p->number,text);}if(e){*error=e;return 0;}}
 int e=message_text_key(p->from,message_sender_key(item->field_c));if(e){*error=e;return 0;}
 uint8_t parameter=0xff;if(item->kind==1){if(state->expanded){e=message_item_parameter(state,p->item,1,0,&parameter);if(e){*error=e;return 0;}}
  else{struct ssx3_character_settings *profile=NULL;e=profile_access(m->game,&profile);if(e){*error=e;return 0;}
   int found=0;for(unsigned i=0;i<profile->result_enabled&&i<25;i++)if(profile->challenges[i].value==p->item){parameter=(uint8_t)profile->challenges[i].retained;found=1;break;}if(!found){*error=ENODATA;return 0;}}}
 uint32_t key=0;e=message_subject_key(m,p->item,parameter,&key);if(!e)e=message_text_key(p->subject,key);if(!e&&item->kind<=1)e=message_text_key(p->body,item->field_14);
 if(e){*error=e;return 0;}if(item->kind<=1&&p->body){p->body->flags|=0x80u;message_visible(p->body,1);}return 1;
}
static int popup_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t event,uint32_t value,uint32_t *result,int *error)
{
 (void)object;(void)value;if(!base||!result||!error)return 0;struct message_popup *p=(void *)base;*error=0;*result=0x101;
 if(event==6||event==7)*result=1;else if(event==9)*result=0;else if(event==8){struct ssx3_message_center_data *s=&p->parent->game->process->message_center;
  if(p->item>=256||s->items[p->item].family>=61){*error=ERANGE;return 0;}*result=s->families[s->items[p->item].family].kind!=4;}
 return 1;
}
static int popup_notify(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t event,int *error)
{
 (void)object;if(!base||!error)return 0;*error=0;struct message_popup *p=(void *)base;struct message_context *m=p->parent;
 if(event==7){struct ssx3_message_center_data *s=&m->game->process->message_center;if(p->item>=256||s->items[p->item].family>=61){*error=ERANGE;return 0;}
  if(s->families[s->items[p->item].family].kind==4)return 1;struct ssx3_character_settings *profile=NULL;int e=profile_access(m->game,&profile);if(e){*error=e;return 0;}
  unsigned count=profile->result_enabled;if(count>25){*error=ERANGE;return 0;}for(unsigned i=0;i<count;i++)if(profile->challenges[i].value==p->item){for(unsigned j=i;j+1<count;j++){profile->challenges[j]=profile->challenges[j+1];uint32_t bit=UINT32_C(1)<<j;if(profile->challenge_flags&(bit<<1))profile->challenge_flags|=bit;else profile->challenge_flags&=~bit;}--profile->result_enabled;break;}}
 if(event==5||event==6||event==7)return message_parent(&m->base,base,20,error);
 return 1;
}
static int popup_close(struct ssx3_ui_context *base,int *error)
{if(!base||!error)return 0;*error=0;ssx3_ui_context_close_screens(base);((struct message_popup *)base)->screen=NULL;return 1;}
static int popup_destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct message_popup *p=(void *)((char *)owner - offsetof(struct message_popup,allocation));if(&p->base!=base||!p->parent||p->parent->popup!=p)return 0;
 ssx3_ui_context_close(base);p->parent->popup=NULL;free(p);return 1;}
static int popup_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{*complete=0;return popup_content(base,requested,error);}
static int popup_apply(struct ssx3_ui_context *base,int requested,int *error)
{(void)requested;*error=0;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);}
static int popup_poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;*complete=1;*error=0;return 1;}
static const struct ssx3_ui_context_ops popup_ops={.activate=popup_activate,.transition=popup_transition,.apply_activation=popup_apply,.poll_deactivation=popup_poll,.deactivate=message_deactivate,.close_screens=popup_close,
 .update_input=ssx3_native_ui_input_fe_update,.draw=popup_draw,.configure_node=popup_configure,.menu_query=popup_query,.menu_notify=popup_notify};
static int message_open_popup(struct message_context *m,uint32_t item,uint32_t number)
{
 if(m->popup)return EBUSY;struct message_popup *p=calloc(1,sizeof *p);if(!p)return ENOMEM;
 ssx3_fe_ui_context_construct((struct ssx3_fe_ui_context *)&p->base,m->base.engine);p->base.ops=&popup_ops;p->base.parent=&m->base;
 p->base.allocation_owner=&p->allocation;p->base.destroy_allocation=popup_destroy;p->parent=m;p->item=item;p->display_number=number;m->popup=p;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_modal(m->base.engine,&p->base);if(status!=SSX3_UI_ENGINE_OK){m->popup=NULL;free(p);return EIO;}return 0;
}
static int message_query(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t event,uint32_t value,uint32_t *result,int *error)
{
 (void)item;if(!base||!result||!error)return 0;struct message_context *m=(void *)base;*error=0;*result=0x101;
 if(event==4){m->scroll=(int32_t)value;int e=message_arrows(m);if(!e)e=message_populate(m);if(e){*error=e;return 0;}}
 else if(event==5){int e=message_buttons(m);if(e){*error=e;return 0;}}
 else if(event==6||event==7)*result=1;
 else if(event==8){if(!m->delete_known){*error=ENOTSUP;return 0;}*result=m->delete_available!=0;}
 else if(event==9)*result=0;
 return 1;
}
static int message_notify(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t event,int *error)
{
 if(!base||!error)return 0;*error=0;if(!item)return 1;struct message_context *m=(void *)base;
 if(event==1){for(unsigned i=0;i<8;i++)if(m->subject[i])m->subject[i]->flags&=~4u;return 1;}
 if(event==6){const struct ssx3_ui_action *action=m->screen?ssx3_ui_action_by_id(&m->screen->actions,ssx3_ui_name_id("TransitionOut")):NULL;
  if(action&&ssx3_ui_event_enqueue(&m->screen->events,action->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}
  m->game->process->message_center.visible=0;return 1;}
 if(event==7){m->delete_available=0;m->delete_known=1;struct ssx3_character_settings *profile=NULL;int e=profile_access(m->game,&profile);if(e){*error=e;return 0;}
  if(profile->result_enabled){if(!m->menu||!m->menu->definition||m->menu->definition->node_kind!=3){*error=ENODATA;return 0;}
   struct ssx3_ui_menu *menu=(void *)m->menu;int32_t user=(int32_t)profile->result_enabled-menu->selected_index-1;
   if(user>=0){unsigned count=profile->result_enabled;if(count>25){*error=ERANGE;return 0;}
    for(unsigned i=(unsigned)user;i+1<count;i++){profile->challenges[i]=profile->challenges[i+1];uint32_t bit=UINT32_C(1)<<i;
     if(profile->challenge_flags&(bit<<1))profile->challenge_flags|=bit;else profile->challenge_flags&=~bit;}
    --profile->result_enabled;int32_t families=0;e=ssx3_gameplay_message_center_family_count(m->game,4,1,&families);if(e){*error=e;return 0;}
    if((int32_t)profile->result_enabled+families<=menu->selected_index)--menu->selected_index;
    e=message_populate(m);if(!e)e=message_labels(m);if(!e)e=message_arrows(m);if(e){*error=e;return 0;}m->delete_available=1;
   }
   e=message_buttons(m);if(e){*error=e;return 0;}
  }return 1;}
 if(event==5){struct ssx3_character_settings *profile=NULL;int e=profile_access(m->game,&profile);if(e){*error=e;return 0;}
  int32_t families=0;e=ssx3_gameplay_message_center_family_count(m->game,4,1,&families);if(e){*error=e;return 0;}
  if((int32_t)profile->result_enabled+families<=0)return 1;
  if(!m->menu||!m->menu->definition||m->menu->definition->node_kind!=3){*error=ENODATA;return 0;}
  struct ssx3_ui_menu *menu=(void *)m->menu;int32_t user=(int32_t)profile->result_enabled-menu->selected_index-1;
  if(user<0&&user+families>=0){uint32_t id=item->command;struct ssx3_message_center_data *state=&m->game->process->message_center;
   if(id>=256||state->items[id].family>=61){*error=ERANGE;return 0;}uint32_t family=state->items[id].family;
   if(state->families[family].expandable&&id==state->families[family].first){e=profile_access(m->game,&profile);if(e){*error=e;return 0;}
    profile->result_flags[family/32]^=UINT32_C(1)<<(family%32);e=message_populate(m);if(!e)e=message_arrows(m);if(!e)e=message_buttons(m);
    if(e){*error=e;return 0;}return 1;}
  }
  uint32_t id;if(user>=0){if(user>=25){*error=ERANGE;return 0;}id=profile->challenges[user].value;profile->challenge_flags|=UINT32_C(1)<<(unsigned)user;}
  else if(user+families>=0)id=item->command;else return 1;
  e=message_open_popup(m,id,(uint32_t)menu->selected_index+1);if(e){*error=e;return 0;}return 1;
 }return 1;
}
static const struct ssx3_ui_context_ops message_ops={.activate=message_activate,.transition=message_transition,.apply_activation=message_apply,.poll_deactivation=message_poll,.deactivate=message_deactivate,.parent_notify=message_parent,.close_screens=message_close_screens,
 .update_input=ssx3_native_ui_input_fe_update,.draw=message_draw,.configure_node=message_configure,
 .pause_allowed=ssx3_gameplay_context_pause_allowed,.menu_query=message_query,.menu_notify=message_notify};
int ssx3_gameplay_message_center_is_context(const struct ssx3_ui_context *base)
{return base&&base->ops==&message_ops;}
int ssx3_gameplay_message_center_retire(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_ui_context *base=g->process->message_center.context;if(!base)return 0;
 if(!ssx3_gameplay_message_center_is_context(base))return EINVAL;int error=0;
 struct message_context *m=(void *)base;if(m->popup){struct ssx3_ui_context *child=&m->popup->base;if(!popup_close(child,&error))return error?error:EIO;if(!ssx3_ui_context_retire(child))return EBUSY;}
 if(!message_close_screens(base,&error))return error?error:EIO;
 return ssx3_ui_context_retire(base)?0:EBUSY;
}
int ssx3_gameplay_message_center_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out)
{
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->services||!g->process->callbacks||!g->ui||!out)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;*out=NULL;
 struct ssx3_message_center_data *state=&g->process->message_center;if(state->context||state->abort_active)return EBUSY;
  int loan_error=ssx3_native_gameplay_viewport_retain_child(g);if(loan_error)return loan_error;
  struct message_context *m=calloc(1,sizeof *m);if(!m){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
  ssx3_fe_ui_context_construct((struct ssx3_fe_ui_context *)&m->base,g->ui);m->base.ops=&message_ops;m->game=g;
  m->base.allocation_owner=&m->allocation;m->base.destroy_allocation=message_destroy;
  if(!g->ui->textures){ssx3_native_gameplay_viewport_release_child(g);free(m);return ENODATA;}
  const char *texture_names[3]={"folder","minus folder","questmark"};
  for(unsigned i=0;i<3;i++){uint32_t id=ssx3_ui_name_id(texture_names[i]);
   for(size_t j=0;j<g->ui->textures->element_count;j++)if(g->ui->textures->elements[j].identifier==id){m->textures[i]=&g->ui->textures->elements[j];break;}}
  int e=ssx3_game_services_message_center_constructor(g->process->frontend->services,g->process,&m->mode);
  if(e){ssx3_native_gameplay_viewport_release_child(g);free(m);return e;}state->context=&m->base;
  m->base.state_flags=(uint16_t)((m->base.state_flags&0xc1ffu)|0x100u);
  enum ssx3_ui_engine_status status=ssx3_ui_engine_register_ordinary(g->ui,&m->base,0,0);
  if(status!=SSX3_UI_ENGINE_OK){state->operation_error=EIO;return EIO;}
 *out=state->context;return 0;
}
int ssx3_gameplay_message_center_tick(struct ssx3_native_gameplay_state *g,int *consumed)
{
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->services||!g->process->callbacks||!g->ui||!consumed)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 *consumed=0;struct ssx3_message_center_data *state=&g->process->message_center;
 if(state->abort_active)return EBUSY;
 if(state->operation_error)return state->operation_error;
 if(!state->operation_stage){
  if(g->process->message_center_request==-1)return 0;
  if(g->process->message_center_request!=0)return ENOTSUP;
  if(state->context)return EBUSY;
  struct ssx3_game_view_process *camera=&g->process->camera;if(camera->frame_stack_index<0||camera->frame_stack_index>=7)return ERANGE;
  struct ssx3_ui_context *opened=NULL;int e=ssx3_gameplay_message_center_open(g,&opened);if(e)return e;
  ++camera->frame_stack_index;camera->frame_stack[camera->frame_stack_index]=12;camera->frame_flags=camera->frame_flag_table[12];state->stack_owned=1;
  g->process->message_center_request=-1;state->operation_stage=1;
 }
 if(state->operation_stage==1){int complete=0,e=ssx3_gameplay_message_center_sound(g,&complete);
  if(complete){state->operation_stage=2;*consumed=1;}
  if(e){if((e!=EBUSY&&e!=EAGAIN)||complete)state->operation_error=e;return e;}
  if(!complete)return EBUSY;
 }
 state->operation_stage=0;*consumed=1;return 0;
}
int ssx3_gameplay_message_center_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_message_center_data *state=&g->process->message_center;state->abort_active=1;
 if(state->operation_error&&!state->retirement.operation_error)state->retirement.operation_error=state->operation_error;
 if(state->operation_stage==1||g->message_sound.stage){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_gameplay_message_center_sound_abort_continue(g,&child);
  if(child.operation_error&&!state->retirement.operation_error)state->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!state->retirement.cleanup_error)state->retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=state->retirement;return e?e:EBUSY;}state->operation_stage=2;
 }
 int e=ssx3_gameplay_message_center_retire(g);
 if(e){if(e!=EBUSY&&e!=EAGAIN&&!state->retirement.cleanup_error)state->retirement.cleanup_error=e;*out=state->retirement;return e;}
 *out=state->retirement;out->completed=1;state->operation_stage=0;state->operation_error=0;state->abort_active=0;
 state->retirement=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
}
int ssx3_gameplay_message_center_abort(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_sound_cancel_outcome result={0};int e=ssx3_gameplay_message_center_abort_continue(g,&result);
 return result.completed?(result.operation_error?result.operation_error:result.cleanup_error):e;
}
