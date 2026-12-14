#include "frontend/loading/return_context.h"
#include "frontend/loading/ui.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/modes/game_mode.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include "frontend/mountain/map.h"
#include "frontend/ui/first_state_context.h"
#include "services/process/game_loop.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/text.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/input.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct return_context {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_loading_ui *owner;
 struct ssx3_ui_screen *screen;
 const int32_t *images;
 unsigned phase;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct return_context *c=(void *)base;if(!c||owner!=&c->allocation||base->registered)return 0;
 ssx3_ui_context_close(base);free(c);return 1;
}
static int wide(struct return_context *c,struct ssx3_ui_object *v,const uint16_t *value,int *error)
{
 if(!v||!v->definition||v->definition->node_kind!=7||!c->owner->process->text_globals){*error=EINVAL;return 0;}
 size_t n=0;while(value[n])n++;((struct ssx3_ui_text *)v)->text_key=0;
 return ssx3_ui_text_set_wide((void *)v,value,n,&c->owner->process->text_globals->separator,error);
}
static int narrow(struct return_context *c,struct ssx3_ui_object *v,const char *value,int *error)
{
 if(!v||!v->definition||v->definition->node_kind!=7||!c->owner->process->text_globals||!value){*error=EINVAL;return 0;}
 struct ssx3_ui_text *t=(void *)v;t->text_key=0;v->flags|=4u;t->text_flags&=(uint8_t)~8u;
 size_t n=strlen(value);if(n>=511)return 1;uint16_t out[512];
 for(size_t i=0;i<=n;i++){int8_t byte;memcpy(&byte,value+i,1);out[i]=(uint16_t)(int16_t)byte;}
 return ssx3_ui_text_set_wide(t,out,n,&c->owner->process->text_globals->separator,error);
}
static int converted(struct return_context *c,struct ssx3_ui_object *v,const char *value,int *error)
{
 if(!value){*error=EINVAL;return 0;}uint16_t out[512];size_t n=0;
 while(value[n]&&n<511){int8_t byte;memcpy(&byte,value+n,1);out[n++]=(uint16_t)(int16_t)byte;}
 if(value[n]){*error=EOVERFLOW;return 0;}out[n]=0;return wide(c,v,out,error);
}
static int decimal(struct return_context *c,struct ssx3_ui_object *v,const char *key,int32_t value,int *error)
{
 const uint16_t *fmt=NULL;struct ssx3_native_first_state_process *p=c->owner->process;
 if(!p->locale||!ssx3_ui_locale_lookup(p->locale,ssx3_ui_name_id(key),&fmt,error))return 0;
 char number[32];snprintf(number,sizeof number,"%d",value);uint16_t out[256];size_t n=0;
 for(size_t i=0;fmt[i];i++){
  if(fmt[i]=='%'&&fmt[i+1]){uint16_t ch=fmt[++i];if(ch=='d'||ch=='i'){
   for(size_t j=0;number[j];j++){if(n>=255){*error=EOVERFLOW;return 0;}out[n++]=(uint8_t)number[j];}continue;}
   if(ch!='%'){*error=ENOTSUP;return 0;}if(n>=255){*error=EOVERFLOW;return 0;}out[n++]='%';continue;}
  if(n>=255){*error=EOVERFLOW;return 0;}out[n++]=fmt[i];
 }
 out[n]=0;return wide(c,v,out,error);
}
static int state(struct return_context *c,unsigned player,struct ssx3_character_process **characters,
 struct ssx3_game_services_data **data,unsigned *logical,unsigned *mapped,int *error)
{
 struct ssx3_game_services_owner *s=c->owner->process->services;int present=0;
 unsigned kinds[]={1,c->owner->process->process_context->game_mode.selection.session==2?0:2,3,8};
 for(unsigned i=0;i<4;i++){
  if(i==3&&kinds[1]==0){struct ssx3_game_mode_manager *manager=NULL;int e=ssx3_game_mode_open(&c->owner->process->process_context->game_mode,&manager);if(e){*error=e;return 0;}if(!manager){*error=ENODATA;return 0;}}
  int e=ssx3_game_services_kind_access(s,kinds[i],&present);if(e){*error=e;return 0;}if(!present){*error=ENODATA;return 0;}}
 int e=ssx3_game_services_player_state_borrow_marshaled(s,characters,data);if(e){*error=e;return 0;}
 unsigned found=0;for(unsigned i=0;i<6;i++){
  unsigned index=(*characters)->active_selections[i];if(index>=6){*error=EINVAL;return 0;}
  if((*data)->current_selections[index].identity>-1&&found++==player){*logical=i;*mapped=index;return 1;}
 }
 *error=ENODATA;return 0;
}
static int level(struct return_context *c,struct ssx3_character_process *characters,unsigned mapped,int *result,int *error)
{
 struct ssx3_character_selection *s=&characters->selections[mapped];int profile=s->identity==-1?2:(int)(s->flags&1u);
 if(s->character<0||s->character>=10){*error=EINVAL;return 0;}
 int32_t values[7];if(!ssx3_game_services_current_values(c->owner->process->services,(unsigned)profile,(unsigned)s->character,values,error))return 0;
 int n=0;for(unsigned i=0;i<7;i++)n+=values[i]/5;n/=7;*result=n<1?1:n;return 1;
}
static int number(struct return_context *c,struct ssx3_ui_object *v,uint32_t bits,int *error)
{
 int32_t value;memcpy(&value,&bits,4);uint16_t out[32];char text[32];int n=snprintf(text,sizeof text,"%d",value);
 if(n<0||(size_t)n>=sizeof text){*error=EOVERFLOW;return 0;}for(int i=0;i<=n;i++)out[i]=(uint8_t)text[i];return wide(c,v,out,error);
}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 struct return_context *c=(void *)base;*error=0;
 if(c->owner->process->process_context->game_mode.selection.session==2)return 1;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;unsigned logical=0,mapped=0;
 if(!state(c,0,&characters,&data,&logical,&mapped,error))return 0;
 if(logical>=2){*error=ENOTSUP;return 0;}struct ssx3_game_result *r=&data->results.slots[logical].value;
 uint32_t id=v->identifier;
 if(id==ssx3_ui_name_id("results_rider")){const char *name=ssx3_character_selected_name(characters,logical);if(!name){*error=ENODATA;return 0;}return converted(c,v,name,error);}
 if(id==ssx3_ui_name_id("results_ranking")){int rank;if(!level(c,characters,mapped,&rank,error))return 0;return decimal(c,v,"kT_OVRCMNLevelNum",rank,error);}
 if(id==ssx3_ui_name_id("results_knockdown"))return number(c,v,r->knockdowns,error);
 if(id==ssx3_ui_name_id("results_wipeouts"))return number(c,v,r->wipeouts,error);
 if(id==ssx3_ui_name_id("results_ubertricks"))return number(c,v,r->source_10c,error);
 if(id==ssx3_ui_name_id("results_ubergrinds"))return number(c,v,r->source_114,error);
 if(id==ssx3_ui_name_id("results_handplants"))return number(c,v,r->source_100,error);
 if(id==ssx3_ui_name_id("results_best combo"))return number(c,v,r->longest_chain_count,error);
 if(id==ssx3_ui_name_id("results_grabtime")){
  int32_t seconds=ssx3_float_to_game_int(r->grab_time),m=seconds/60,s=seconds%60;
  float fm=ssx3_native_original_i32_f32(m),fs=ssx3_native_original_i32_f32(s);char text[80];
  int n=snprintf(text,sizeof text,"%02.0f:%02.0f",(double)fm,(double)fs);if(n<0||(size_t)n>=sizeof text){*error=EOVERFLOW;return 0;}return narrow(c,v,text,error);
 }
 return 1;
}
static int player(struct return_context *c,unsigned player,int *error)
{
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;unsigned logical=0,mapped=0;
 if(!state(c,player,&characters,&data,&logical,&mapped,error))return 0;if(logical>=2){*error=ENOTSUP;return 0;}
 struct ssx3_game_result *r=&data->results.slots[logical].value;struct ssx3_game_mode_process *m=&c->owner->process->process_context->game_mode;
 char key[40],text[80];struct ssx3_ui_object *v;
 snprintf(key,sizeof key,"%u Player rank numb",player+1);v=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(key));
 if(v){int32_t rank;uint32_t bits=(uint32_t)m->ranks[logical]+1u;memcpy(&rank,&bits,4);snprintf(text,sizeof text,"%d",rank);if(!narrow(c,v,text,error))return 0;}
 snprintf(key,sizeof key,"%u rank",player+1);v=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(key));
 if(v){int rank;if(!level(c,characters,mapped,&rank,error)||!decimal(c,v,"kT_OVRCMNLevelNum",rank,error))return 0;}
 snprintf(key,sizeof key,"%u time",player+1);v=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(key));
 if(v){const char *value=NULL;if(m->selection.category!=0&&m->selection.category!=5){
   struct ssx3_ui_object *label=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id("Score"));if(label)ssx3_ui_object_set_visible(label,1);
   snprintf(text,sizeof text,"%d",m->results[logical]);value=text;
  }else{
   uint32_t bits;memcpy(&bits,&m->results[logical],4);float f=ssx3_native_original_u32_f32(bits);
   int32_t seconds=(int32_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(f,0.01666666753590107f));
   struct ssx3_ui_object *label=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id("Time"));if(label)ssx3_ui_object_set_visible(label,1);
   struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(c->owner->process->services,&config,error))return 0;
   int e=ssx3_frontend_map_format_time(m,config,seconds,&value);if(e){*error=e;return 0;}
  }if(!narrow(c,v,value,error))return 0;}
 const char *const names[]={"knockdowns","wipeouts","tricks","handplants","ubertricks","ubergrinds"};
 const uint32_t values[]={r->knockdowns,r->wipeouts,r->source_108,r->source_100,r->source_10c,r->source_114};
 for(unsigned i=0;i<6;i++){snprintf(key,sizeof key,"%u%s",player+1,names[i]);v=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(key));
  if(v){int32_t value;memcpy(&value,&values[i],4);snprintf(text,sizeof text,"%d",value);if(!narrow(c,v,text,error))return 0;}}
 snprintf(key,sizeof key,"%u",player);v=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(key));
 if(v&&c->images[player]>=0){if(!v->definition||v->definition->node_kind!=1){*error=EINVAL;return 0;}struct ssx3_ui_sprite *sprite=(void *)v;sprite->texture=NULL;sprite->fallback_texture_selector=c->images[player];}
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct return_context *c=(void *)base;*error=0;int multi=c->owner->process->process_context->game_mode.selection.session==2;
 if(!c->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&c->screen,base,ssx3_ui_name_id(multi?"103MPStat":"100QPStat"),c->owner->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}c->phase=1;}
 if(c->phase==1){if(c->screen&&ssx3_ui_event_enqueue(&c->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}c->phase=2;}
 if(multi&&c->screen){while(c->phase<4){if(!player(c,c->phase-2,error))return 0;c->phase++;}}
 return 1;
}
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{
 (void)requested;struct return_context *c=(void *)base;*error=0;*complete=0;
 struct ssx3_ui_object *v=c->screen?ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id("%")):NULL;if(!v)return 1;
 float progress=atomic_load_explicit(&c->owner->process->game_loop->transition.value,memory_order_relaxed);
 char text[32];int n=snprintf(text,sizeof text,"%3d%%",ssx3_float_to_game_int(progress));if(n<0||(size_t)n>=sizeof text){*error=EOVERFLOW;return 0;}
 uint16_t out[32];for(int i=0;i<=n;i++)out[i]=(uint8_t)text[i];return wide(c,v,out,error);
}
static int apply(struct ssx3_ui_context *b,int active,int *error){(void)active;*error=0;return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static int poll(struct ssx3_ui_context *b,int *complete,int *error){(void)b;*error=0;*complete=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int arg){(void)b;(void)arg;}
static int close_screens(struct ssx3_ui_context *b,int *error){*error=0;ssx3_ui_context_close_screens(b);((struct return_context *)b)->screen=NULL;return 1;}
static int parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t event,int *error){(void)b;(void)child;(void)event;*error=0;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t value){(void)b;(void)s;(void)value;return 0;}
static int notice(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,int *error){(void)b;(void)v;(void)code;*error=0;return 1;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error){(void)b;(void)v;(void)code;(void)index;*answer=0x101;*error=0;return 1;}
static int pair(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error){return query(b,v,code,0,answer,error);}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,.update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_native_loading_draw_screens,.handle_command=command,.configure_node=configure,.menu_notify=notice,.menu_query=query,.pair_query=pair,.selector_query=pair};
int ssx3_native_loading_return_context_construct(struct ssx3_native_loading_ui *ui,const int32_t *images,struct ssx3_ui_context **out,int *error)
{
 if(!error)return 0;*error=0;if(!ui||!ui->process||ui->kind!=SSX3_NATIVE_LOADING_FRONTEND||!ui->engine.lui_bytes||!ui->process->ui_object_initial||!ui->process->game_loop||!ui->process->process_context||!images||!out||*out){*error=EINVAL;return 0;}
 struct return_context *c=calloc(1,sizeof *c);if(!c){*error=ENOMEM;return 0;}ssx3_fe_ui_context_construct(&c->context,&ui->engine);
 c->owner=ui;c->images=images;c->context.base.ops=&ops;c->context.base.allocation_owner=&c->allocation;c->context.base.destroy_allocation=destroy;*out=&c->context.base;return 1;
}
