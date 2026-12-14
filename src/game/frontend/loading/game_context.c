#include "frontend/loading/game_context.h"
#include "frontend/loading/ui.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/modes/game_mode.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include "frontend/ui/first_state_context.h"
#include "services/process/game_loop.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/text.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/progress.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/input.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct game_context {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_loading_ui *owner;
 const int32_t *image;
 struct ssx3_character_process *characters;struct ssx3_game_services_data *data;
 struct ssx3_ui_screen *screen;
 unsigned phase;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct game_context *c=(void *)base;if(!c||owner!=&c->allocation||base->registered)return 0;ssx3_ui_context_close(base);free(c);return 1;}
static int set_wide(struct game_context *c,struct ssx3_ui_object *v,const uint16_t *text,int *error)
{
 if(!v->definition||v->definition->node_kind!=7||!c->owner->process->text_globals){*error=EINVAL;return 0;}
 size_t n=0;while(text[n])n++;((struct ssx3_ui_text *)v)->text_key=0;
 return ssx3_ui_text_set_wide((void *)v,text,n,&c->owner->process->text_globals->separator,error);
}
static int set_narrow(struct game_context *c,struct ssx3_ui_object *v,const char *source,int *error)
{
 if(!v->definition||v->definition->node_kind!=7||!c->owner->process->text_globals||!source){*error=EINVAL;return 0;}
 struct ssx3_ui_text *text=(void *)v;text->text_key=0;
 v->flags|=4u;text->text_flags&=(uint8_t)~8u;
 size_t length=strlen(source);if(length>=511)return 1;
 uint16_t wide[512];for(size_t i=0;i<=length;i++){
  int8_t byte;memcpy(&byte,source+i,1);wide[i]=(uint16_t)(int16_t)byte;
 }
 return ssx3_ui_text_set_wide(text,wide,length,&c->owner->process->text_globals->separator,error);
}
static int base_character(struct game_context *c,unsigned logical,int *enabled,int *error)
{
 const struct ssx3_frontend_rules *rules=&c->owner->process->frontend_rules;uint32_t flags;
 if(logical<2)flags=rules->player[logical].flags;
 else if(logical==2)flags=rules->flags;
 else {*error=ENOTSUP;return 0;}
 *enabled=(flags&2u)!=0;return 1;
}
static int decimal(struct game_context *c,struct ssx3_ui_object *v,const char *key,int32_t value,int *error)
{
 const uint16_t *fmt=NULL;if(!c->owner->process->locale||!ssx3_ui_locale_lookup(c->owner->process->locale,ssx3_ui_name_id(key),&fmt,error))return 0;
 char num[32];snprintf(num,sizeof num,"%d",value);uint16_t out[256];size_t n=0;
 for(size_t i=0;fmt[i];i++){
  if(fmt[i]=='%'&&fmt[i+1]){uint16_t ch=fmt[++i];if(ch=='d'||ch=='i'){
    for(size_t j=0;num[j];j++){if(n>=255){*error=EOVERFLOW;return 0;}out[n++]=(uint8_t)num[j];}continue;}
   if(ch!='%'){*error=ENOTSUP;return 0;}if(n>=255){*error=EOVERFLOW;return 0;}out[n++]='%';continue;}
  if(n>=255){*error=EOVERFLOW;return 0;}out[n++]=fmt[i];
 }
 out[n]=0;return set_wide(c,v,out,error);
}
static int player_zero(struct game_context *c,struct ssx3_character_process **characters,
 struct ssx3_game_services_data **data,unsigned *logical,unsigned *mapped,int *error)
{
 *characters=c->characters;*data=c->data;if(!*characters||!*data){*error=EINVAL;return 0;}
 for(unsigned i=0;i<6;i++){unsigned index=(*characters)->active_selections[i];
  if(index>=6){*error=EINVAL;return 0;}if((*data)->current_selections[index].identity>-1){*logical=i;*mapped=index;return 1;}}
 *error=ENODATA;return 0;
}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 struct game_context *c=(void *)base;struct ssx3_native_first_state_process *p=c->owner->process;
 struct ssx3_game_mode_process *m=&p->process_context->game_mode;
 int32_t course=m->selection.course,category=m->selection.category;
 if(course<0||course>=17){*error=ENOTSUP;return 0;}
 struct ssx3_frontend_map_catalog *cat=&m->map_catalog;uint32_t id=v->identifier;
 if(id==ssx3_ui_name_id(m->selection.session==2?"Location Text":"Location")){
  int peak=cat->course_peak[course];if(peak<0||peak>2){*error=ENOTSUP;return 0;}
  static const char *const keys[]={"kT_Peak1name","kT_Peak2name","kT_Peak3name"};const uint16_t *name=NULL;
  if(!p->locale||!ssx3_ui_locale_lookup(p->locale,ssx3_ui_name_id(keys[peak]),&name,error))return 0;
  uint16_t out[256];size_t n=0;while(name[n]&&n<254){out[n]=name[n];n++;}if(name[n]){*error=EOVERFLOW;return 0;}
  out[n++]='-';const unsigned char *s=(const unsigned char *)cat->course_name[course];
  while(*s&&n<255)out[n++]=*s++;if(*s){*error=EOVERFLOW;return 0;}out[n]=0;return set_wide(c,v,out,error);
 }
 if(m->selection.session==2){
  static const char *const multi_title[]={"Title Multi Race","Title Multi SS","Title Multi BA","Title Multi SP","Title Multi Race","Title Multi BC","Title Multi BC"};
  if(category>=0&&category<7&&id==ssx3_ui_name_id(multi_title[category]))ssx3_ui_object_set_visible(v,1);
  return 1;
 }
 static const char *const title[]={"Title Quick Race","Title Quick SS","Title Quick BA","Title Quick SP","Title Quick Race","Title Quick BC","Title Quick BC"};
 static const char *const event[]={"et_race","et_SS","et_BA","et_SP",NULL,"et_TChal","et_PChal"};
 if(category>=0&&category<7&&((title[category]&&id==ssx3_ui_name_id(title[category]))||(event[category]&&id==ssx3_ui_name_id(event[category])))){
  ssx3_ui_object_set_visible(v,1);return 1;
 }
 int difficulty=cat->course_difficulty[course];static const char *const difficult[]={"ec_beg","ec_inter","ec_expert"};
 if(difficulty>=0&&difficulty<3&&id==ssx3_ui_name_id(difficult[difficulty])){ssx3_ui_object_set_visible(v,1);return 1;}
 static const int32_t vertical[]={0x1b22,0x1e4b,0x207c,0x22ce,0x24de,0x13fb,0x15ea,0x17d9,0xaf5,0xd89,0x1080,0x252,0x339,0x3ff,0x22ce,0x24bd,0x26ee};
 static const int32_t length[]={0x2b93,0x2cba,0x2b10,0x3178,0x2d7f,0x1f87,0x1fd6,0x1a08,0x5db,0x5a7,0x691,0x375,0x4f0,0x419,0x27d6,0x2e39,0x26b2};
 if(id==ssx3_ui_name_id("vert drop percent"))return decimal(c,v,"kT_OVRCMNNumberOfFeet",vertical[course],error);
 if(id==ssx3_ui_name_id("cou leng percent"))return decimal(c,v,"kT_OVRCMNNumberOfFeet",length[course],error);
 if(id==ssx3_ui_name_id("map box")){
  if(*c->image>=0){if(!v->definition||v->definition->node_kind!=1){*error=EINVAL;return 0;}
   struct ssx3_ui_sprite *sprite=(void *)v;sprite->texture=NULL;sprite->fallback_texture_selector=*c->image;}return 1;
 }
 if(id==ssx3_ui_name_id("rider name")||id==ssx3_ui_name_id("player rank num")){
  struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;unsigned logical=0,mapped=0;
  if(!player_zero(c,&characters,&data,&logical,&mapped,error))return 0;
  if(id==ssx3_ui_name_id("rider name")){
   const char *name=ssx3_character_selected_name(characters,logical);if(!name){*error=ENODATA;return 0;}
   return set_narrow(c,v,name,error);
  }
  struct ssx3_character_selection *active=&characters->selections[mapped];
  int character=active->character,profile=active->identity==-1?2:(int)(active->flags&1u);
  if(character<0||character>=10||profile<0||profile>=3){*error=EINVAL;return 0;}
  int total=0;for(unsigned i=0;i<7;i++)total+=(int8_t)data->current_values[profile][character][i]/5;
  int use_base=0;if(!base_character(c,logical,&use_base,error))return 0;
  int rank=total/7;if(rank<1)rank=1;if(use_base)rank=1;
  return decimal(c,v,"kT_OVRCMNLevelNum",rank,error);
 }
 return 1;
}
static int configure_player(struct game_context *c,unsigned player,int *error)
{
 struct ssx3_character_process *characters=c->characters;struct ssx3_game_services_data *data=c->data;
 unsigned logical=0,found=0;
 for(;logical<6;logical++){
  unsigned mapped=characters->active_selections[logical];if(mapped>=6){*error=EINVAL;return 0;}
  if(data->current_selections[mapped].identity>-1&&found++==player)break;
 }
 if(logical==6){*error=ENODATA;return 0;}
 unsigned mapped=characters->active_selections[logical];
 struct ssx3_character_selection *selection=&characters->selections[mapped];
 int character=selection->character,profile=selection->identity==-1?2:(int)(selection->flags&1u);
 if(character<0||character>=10||profile<0||profile>=3){*error=EINVAL;return 0;}
 int32_t values[7];int rank=0,use_base=0;
 if(!ssx3_game_services_current_values(c->owner->process->services,(unsigned)profile,(unsigned)character,values,error)||
    !base_character(c,logical,&use_base,error))return 0;
 for(unsigned i=0;i<7;i++){rank+=values[i]/5;if(use_base)values[i]=5;}
 rank/=7;if(rank<1)rank=1;if(use_base)rank=1;
 char name[16];snprintf(name,sizeof name,"ranking0%u",player);
 struct ssx3_ui_object *v=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(name));
 if(v){char number[32];snprintf(number,sizeof number,"%d",rank);if(!set_narrow(c,v,number,error))return 0;}
 for(unsigned i=0;i<7;i++){
  snprintf(name,sizeof name,"%u0%u",player+1,i);
  struct ssx3_ui_object *label=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(name));
  snprintf(name,sizeof name,"%u%upb",player,i);
  struct ssx3_ui_object *bar=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(name));
  if(label&&bar){if(!bar->definition||bar->definition->node_kind!=9){*error=EINVAL;return 0;}
   if(!decimal(c,label,"kT_CMNLvNum",values[i]/5,error))return 0;ssx3_ui_object_set_visible(label,1);
   struct ssx3_ui_progress *progress=(void *)bar;progress->extent_divisor=55;ssx3_ui_progress_set_value(progress,values[i]);}
 }
 snprintf(name,sizeof name,"%u",player);
 v=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(name));
 if(v&&c->image[player]>=0){if(!v->definition||v->definition->node_kind!=1){*error=EINVAL;return 0;}
  struct ssx3_ui_sprite *sprite=(void *)v;sprite->texture=NULL;sprite->fallback_texture_selector=c->image[player];}
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct game_context *c=(void *)base;*error=0;
 if(!c->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&c->screen,base,ssx3_ui_name_id(c->owner->process->process_context->game_mode.selection.session==2?"102MPMatch":"99QPEvent"),c->owner->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}c->phase=1;}
 if(c->phase==1){if(c->screen&&ssx3_ui_event_enqueue(&c->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}c->phase=2;}
 if(c->screen&&c->owner->process->process_context->game_mode.selection.session==2){
  while(c->phase<4){if(!configure_player(c,c->phase-2,error))return 0;c->phase++;}
 }
 return 1;
}
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{
 struct game_context *c=(void *)base;*error=0;*complete=0;
 struct ssx3_ui_object *v=c->screen?ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id("%")):NULL;
 if(v){
  float progress=atomic_load_explicit(&c->owner->process->game_loop->transition.value,memory_order_relaxed);
  char str[32];int n=snprintf(str,sizeof str,"%3d%%",ssx3_float_to_game_int(progress));
  if(n<0||(size_t)n>=sizeof str){*error=EOVERFLOW;return 0;}
  uint16_t wide[32];for(int i=0;i<=n;i++)wide[i]=(uint8_t)str[i];if(!set_wide(c,v,wide,error))return 0;
 }
 if(requested&&c->owner->process->process_context->game_mode.selection.session==2){
  if(!configure_player(c,0,error)||!configure_player(c,1,error))return 0;
 }
 return 1;
}
static int apply(struct ssx3_ui_context *b,int active,int *error){(void)active;*error=0;return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static int poll(struct ssx3_ui_context *b,int *complete,int *error){(void)b;*error=0;*complete=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int arg){(void)b;(void)arg;}
static int close_screens(struct ssx3_ui_context *b,int *error){*error=0;ssx3_ui_context_close_screens(b);((struct game_context *)b)->screen=NULL;return 1;}
static int parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t event,int *error){(void)b;(void)child;(void)event;*error=0;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t value){(void)b;(void)s;(void)value;return 0;}
static int notice(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,int *error){(void)b;(void)v;(void)code;*error=0;return 1;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error){(void)b;(void)v;(void)code;(void)index;*answer=0x101;*error=0;return 1;}
static int pair(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error){return query(b,v,code,0,answer,error);}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,.update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_native_loading_draw_screens,.handle_command=command,.configure_node=configure,.menu_notify=notice,.menu_query=query,.pair_query=pair,.selector_query=pair};
int ssx3_native_loading_game_context_construct(struct ssx3_native_loading_ui *ui,const int32_t *image,struct ssx3_character_process *characters,struct ssx3_game_services_data *data,struct ssx3_ui_context **out,int *error)
{
 if(!error)return 0;*error=0;if(!ui||!ui->process||ui->kind!=SSX3_NATIVE_LOADING_GAME||!ui->engine.lui_bytes||!ui->process->ui_object_initial||!ui->process->game_loop||!image||!characters||!data||!out||*out){*error=EINVAL;return 0;}
 struct game_context *c=calloc(1,sizeof *c);if(!c){*error=ENOMEM;return 0;}ssx3_fe_ui_context_construct(&c->context,&ui->engine);
 c->owner=ui;c->image=image;c->characters=characters;c->data=data;c->context.base.ops=&ops;c->context.base.allocation_owner=&c->allocation;c->context.base.destroy_allocation=destroy;*out=&c->context.base;return 1;
}
