#include "gameplay/ui/pause_options.h"
#include "audio/process/sound_cancel_outcome.h"
#include "gameplay/ui/profile.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/ui/screen9.h"
#include "gameplay/views/layout.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "gameplay/views/view.h"
#include "gameplay/views/controller.h"
#include "services/process/game_loop.h"
#include "services/process/process_callbacks.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/slider.h"
#include "frontend/ui/pair.h"
#include "frontend/ui/text.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/selector.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include <stdatomic.h>
#include <stddef.h>
#include <stdlib.h>
#include <errno.h>

struct pause_options {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_ui_screen *screen;
 unsigned stage,setup,substage,viewport_resume,hud_inhibited,retiring;int sound_error;
 struct ssx3_sound_cancel_outcome retirement;
};
static const struct ssx3_ui_context_ops options_ops;
static struct ssx3_ui_object *find(struct pause_options *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static int hud(struct pause_options *o,uint32_t action,int *error)
{
 struct ssx3_ui_context *c=ssx3_ui_context_find_identity(o->context.base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(!c)return 1;if(!c->ops||!c->ops->context_event){*error=ENOTSUP;return 0;}int32_t result=0;
 return c->ops->context_event(c,action,0,&result,error);
}
static int settings(struct pause_options *o,unsigned index,uint32_t flags,int *error)
{
 struct ssx3_native_game_audio *a=o->game->process->frontend->audio;
 if(!a||!a->owner||o->game->pause_frame.sound!=a->owner||!o->game->pause_frame.sound_paused){*error=ENODATA;return 0;}
 if(o->sound_error){*error=o->sound_error;return 0;}
 struct ssx3_sound_master_settings *s=&a->owner->settings;int e=0;
 switch(index){case 0:e=ssx3_sound_settings_option_a(s,flags&15u);break;
 case 1:e=ssx3_sound_settings_option_b(s,(flags>>8)&15u);break;
 case 2:e=ssx3_sound_settings_option_c(s,(flags>>4)&15u);break;
 case 3:e=ssx3_sound_settings_secondary(s,(flags>>17)&1u);break;
 case 4:e=ssx3_sound_settings_extra(s,(flags>>16)&1u);break;
 default:e=EINVAL;break;}if(e){o->sound_error=e;*error=e;return 0;}return 1;
}
static int selector(struct pause_options *o,const char *name,const char *const *keys,const unsigned *values,unsigned count,unsigned selected,int *error)
{
 struct ssx3_ui_object *v=find(o,name);if(!v)return 1;
 if(!v->definition||v->definition->node_kind!=2){*error=EINVAL;return 0;}
 struct ssx3_ui_selector *s=(void *)v;ssx3_ui_selector_clear(s);
 for(unsigned i=0;i<count;i++)if(!ssx3_ui_selector_add_locale(s,ssx3_ui_name_id(keys[i]),values[i],error))return 0;
 for(unsigned i=0;i<count;i++)if(values[i]==selected){ssx3_ui_selector_select(s,(uint8_t)i);break;}
 return 1;
}
static int camera_row(struct pause_options *o,const char *name,unsigned player,int split,int *error)
{
 struct ssx3_ui_object *row=find(o,name);if(!row)return 1;
 if(!row->definition||row->definition->node_kind!=5){*error=EINVAL;return 0;}
 if(!split&&player==2){row->flags|=0x20u;ssx3_ui_object_set_visible(row,0);return 1;}
 struct ssx3_ui_object *label=((struct ssx3_ui_pair *)row)->first;
 if(!label||!ssx3_ui_text_is(label))return 1;
 struct ssx3_ui_text *text=(void *)label;struct ssx3_ui_engine *engine=o->context.base.engine;
 if(!text->text_key||!engine->locale)return 1;
 const uint16_t *format=NULL;
 if(!ssx3_ui_locale_lookup(engine->locale,text->text_key,&format,error))return 0;
 if(!format)return 1;
 uint16_t value[801];size_t n=0;
 for(size_t i=0;format[i];i++){
  uint16_t ch=format[i];
  if(ch=='%'&&format[i+1]=='d'){
   ++i;
   if(!split){
    if(n&&value[n-1]==' ')--n;
    else if(format[i+1]==' ')++i;
    continue;
   }
   ch=(uint16_t)('0'+player);
  }
  if(n==800){*error=EOVERFLOW;return 0;}
  value[n++]=ch;
 }
 value[n]=0;
 if(!ssx3_ui_text_set_wide(text,value,n,&engine->text_globals->separator,error))return 0;
 text->text_key=0;return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct pause_options *o=(void *)base;struct ssx3_native_gameplay_state *g=o->game;*error=0;if(o->retiring){*error=EBUSY;return 0;}
 if(!o->stage){const float *initial=g->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;return 0;}
  enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("37beoptions"),initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=st==SSX3_UI_ENGINE_NOMEM?ENOMEM:st==SSX3_UI_ENGINE_NOT_FOUND?ENODATA:EIO;return 0;}o->stage=1;}
 if(o->stage==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->stage=2;}
 if(o->stage==2){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(g,&state);if(e){*error=e;return 0;}
  if(state){e=ssx3_native_gameplay_viewport_reset(g);if(e){*error=e;return 0;}o->viewport_resume=state==1||state==3;}o->stage=3;}
 if(o->stage==3){if(!hud(o,3,error))return 0;o->hud_inhibited=1;o->stage=4;}
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(g->process->frontend->services,&config,error))return 0;
 if(o->stage==4){static const char *const keys[]={"kT_CMNHUDFull","kT_CMNHUDMinimal","kT_CMNHUDNone"};static const unsigned values[]={0,1,2};
  if(!selector(o,"0lb",keys,values,3,config->current.values&3u,error))return 0;o->stage=5;}
 if(o->stage==5){static const char *const keys[]={"kT_OVRCMNNear","kT_OVRCMNMid","kT_OVRCMNFar"};static const unsigned values[]={60,61,62};
  if(!g->views||!g->views->owned_views[0]||!g->views->owned_views[0]->controller){*error=ENODATA;return 0;}
  if(!selector(o,"1lb",keys,values,3,(unsigned)g->views->owned_views[0]->controller->selected,error))return 0;
  int split=g->process->game_mode.selection.session==2;
  if(split){if(g->views->camera_count<2||!g->views->owned_views[1]||!g->views->owned_views[1]->controller){*error=ENODATA;return 0;}
   if(!selector(o,"2lb",keys,values,3,(unsigned)g->views->owned_views[1]->controller->selected,error))return 0;}
  if(!camera_row(o,"1",1,split,error)||!camera_row(o,"2",2,split,error))return 0;
  o->stage=6;}
 if(o->stage==6){static const char *const names[]={"4sl","5sl","6sl","7lb","8lb"};static const unsigned shifts[]={0,8,4,17,16};
  static const char *const keys[]={"kT_CMNOff","kT_CMNOn"};static const unsigned values[]={0,1};
  while(o->setup<5){unsigned i=o->setup;struct ssx3_ui_object *v=find(o,names[i]);
   if(v&&!o->substage){if(!v->definition||v->definition->node_kind!=(i<3?6u:2u)){*error=EINVAL;return 0;}
    if(i<3){struct ssx3_ui_slider *s=(void *)v;s->count=12;s->value=(config->current.flags>>shifts[i])&15u;}
    else if(!selector(o,names[i],keys,values,2,(config->current.flags>>shifts[i])&1u,error))return 0;o->substage=1;}
   if(v&&!settings(o,i,config->current.flags,error))return 0;++o->setup;o->substage=0;}
  struct ssx3_ui_object *v=find(o,"EATalkPair");if(v){v->flags|=0x20u;ssx3_ui_object_set_visible(v,0);}o->stage=7;}
 return 1;
}
static int transition(struct ssx3_ui_context *b,int r,int *done,int *error)
{(void)b;(void)r;*done=0;*error=0;return 1;}
static void disable(struct ssx3_ui_object *v)
{if(v){v->flags|=0x20u;if(v->color[0]>0.5f)v->color[0]=0.5f;}}
static int apply(struct ssx3_ui_context *b,int active,int *error)
{
 (void)active;struct pause_options *o=(void *)b;
 if(o->game->process->game_mode.selection.session!=2){disable(find(o,"camera 2 select"));disable(find(o,"2lb"));}
 if(o->game->process->game_mode.selection.category!=4)disable(find(o,"save"));
 struct ssx3_ui_object *a=find(o,"EATalkPair"),*v=find(o,"EATalk"),*c=find(o,"EATalksl");
 if(a&&v&&c){disable(a);disable(v);disable(c);}
 return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);
}
static int poll(struct ssx3_ui_context *b,int *done,int *error)
{(void)b;*done=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int r){(void)b;(void)r;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{
 struct pause_options *o=(void *)base;*error=0;
 if(o->viewport_resume){int e=ssx3_native_gameplay_viewport_enable(o->game);if(e){*error=e;return 0;}o->viewport_resume=0;}
 if(o->hud_inhibited){if(!hud(o,4,error))return 0;o->hud_inhibited=0;}
 ssx3_ui_context_close_screens(base);o->screen=NULL;o->stage=o->setup=o->substage=0;return 1;
}
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct pause_options *o=(void *)((char *)owner - offsetof(struct pause_options,allocation));if(&o->context.base!=base)return 0;
 ssx3_ui_context_close(base);int e=ssx3_native_gameplay_viewport_release_child(o->game);if(e){if(!o->retirement.cleanup_error)o->retirement.cleanup_error=e;return 0;}free(o);return 1;
}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct pause_options *o=(void *)base;if(o->retiring){base->engine->native_error=EBUSY;return 0;}int requested=0;int e=ssx3_gameplay_controller_request(o->game,1,&requested);
 if(e){base->engine->native_error=e;return 0;}if(o->game->state_service.state_block_214)return 1;
 return ssx3_native_ui_input_fe_update(input,base);
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct pause_options *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 if(o->game->state_service.state_block_214){int e=0;if(!ssx3_native_ui_controller_overlay_draw_engine(o->game->process,base->engine,renderer,banks,(uint32_t)o->game->state_service.state_block_214,&e)&&!base->engine->native_error)base->engine->native_error=e?e:EIO;}
}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t event,uint32_t value,uint32_t *answer,int *error)
{
 (void)b;*error=0;*answer=0x101;
 if(event==6){if(!v||!v->definition||v->definition->node_kind!=3){*error=EINVAL;return 0;}
  struct ssx3_ui_object *item=((struct ssx3_ui_menu *)v)->group.first;for(uint32_t i=0;i<value&&item;i++)item=item->next;
  if(!item){*error=ERANGE;return 0;}if(item->identifier!=ssx3_ui_name_id("save"))*answer=0x100;
 }else if(event==8||event==9)*answer=0x100;return 1;
}
static int pair_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t event,uint32_t *answer,int *error)
{(void)b;(void)v;*error=0;*answer=event==4?0x100:0x101;return 1;}
static int selector_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t event,uint32_t *answer,int *error)
{(void)b;(void)v;*error=0;*answer=event?0x101:0x100;return 1;}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t event,int *error)
{
 struct pause_options *o=(void *)base;struct ssx3_native_gameplay_state *g=o->game;*error=0;if(o->retiring){*error=EBUSY;return 0;}if(!v)return 1;
 if(event==6){if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}return 1;}
 if(event==5&&v->identifier==ssx3_ui_name_id("save")){struct ssx3_ui_context *child=NULL;int e=ssx3_gameplay_profile_open(g,base,&child);if(e){*error=e;return 0;}return 1;}
 if(event!=9)return 1;
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(g->process->frontend->services,&config,error))return 0;
 if(v->identifier==ssx3_ui_name_id("0lb")){if(!v->definition||v->definition->node_kind!=2){*error=EINVAL;return 0;}
  struct ssx3_ui_selector *s=(void *)v;if(s->selected>=s->count){*error=ERANGE;return 0;}config->current.values=(config->current.values&~3u)|(s->entries[s->selected].value&3u);ssx3_game_configuration_store(config);return 1;}
 for(unsigned i=0;i<2;i++){const char *name=i?"2lb":"1lb";if(v->identifier!=ssx3_ui_name_id(name))continue;
  if(!v->definition||v->definition->node_kind!=2||!g->views||i>=g->views->camera_count||!g->views->owned_views[i]||!g->views->owned_views[i]->controller){*error=ENODATA;return 0;}
  struct ssx3_ui_selector *s=(void *)v;if(s->selected>=s->count){*error=ERANGE;return 0;}
  uint32_t tick=atomic_load_explicit(&g->process->frontend->game_loop->game_updates,memory_order_relaxed);
  int e=ssx3_game_view_controller_preferred(g->views->owned_views[i]->controller,(int32_t)s->entries[s->selected].value,tick);if(e){*error=e;return 0;}ssx3_game_configuration_store(config);return 1;}
 static const char *const names[]={"4sl","5sl","6sl","7lb","8lb"};static const unsigned shifts[]={0,8,4,17,16};
 for(unsigned i=0;i<5;i++)if(v->identifier==ssx3_ui_name_id(names[i])){
  if(!v->definition||v->definition->node_kind!=(i<3?6u:2u)){*error=EINVAL;return 0;}
  uint32_t value;if(i<3)value=(uint32_t)((struct ssx3_ui_slider *)v)->value;else {struct ssx3_ui_selector *s=(void *)v;if(s->selected>=s->count){*error=ERANGE;return 0;}value=s->entries[s->selected].value;}
  unsigned mask=i<3?15u:1u;config->current.flags=(config->current.flags&~(mask<<shifts[i]))|((value&mask)<<shifts[i]);
  if(!settings(o,i,config->current.flags,error))return 0;ssx3_game_configuration_store(config);return 1;}
 return 1;
}
static const struct ssx3_ui_context_ops options_ops={.pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.update_input=input,.draw=draw,.menu_query=query,.menu_notify=notice,.pair_query=pair_query,.selector_query=selector_query};
int ssx3_gameplay_pause_options_is_context(const struct ssx3_ui_context *base){return base&&base->ops==&options_ops;}
int ssx3_gameplay_pause_options_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out)
{
 if(!g||!g->constructed||!g->process||!g->process->callbacks||!g->ui||!out)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;*out=NULL;
 int e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;struct pause_options *o=calloc(1,sizeof *o);
 if(!o){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
 ssx3_fe_ui_context_construct(&o->context,g->ui);o->game=g;o->context.base.ops=&options_ops;o->context.base.allocation_owner=&o->allocation;
 o->context.base.destroy_allocation=destroy;o->context.base.state_flags=(uint16_t)((o->context.base.state_flags&0xc1ffu)|0x100u);
 if(ssx3_ui_engine_register_ordinary(g->ui,&o->context.base,0,0)!=SSX3_UI_ENGINE_OK){ssx3_native_gameplay_viewport_release_child(g);free(o);return EIO;}
 *out=&o->context.base;return 0;
}
int ssx3_gameplay_pause_options_retire_continue(struct ssx3_ui_context *base,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!ssx3_gameplay_pause_options_is_context(base))return EINVAL;
 struct pause_options *o=(void *)base;
 if(!o->game||!o->game->process||!o->game->process->callbacks||!ssx3_process_callbacks_is_actor(o->game->process->callbacks))return EPERM;
 if(base->input_pending||base->activation_pending)return EBUSY;
 o->retiring=1;
 if(o->sound_error&&!o->retirement.operation_error)o->retirement.operation_error=o->sound_error;
 int error=0;
 if(!close_screens(base,&error)){
  if(error!=EBUSY&&error!=EAGAIN&&error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=error;
  *out=o->retirement;return error?error:EBUSY;
 }
 if(error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=error;
 struct ssx3_sound_cancel_outcome result=o->retirement;
 if(!ssx3_ui_context_retire(base)){*out=o->retirement;return out->cleanup_error?out->cleanup_error:EBUSY;}
 *out=result;out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_pause_options_retire(struct ssx3_ui_context *base)
{
 struct ssx3_sound_cancel_outcome result={0};int e=ssx3_gameplay_pause_options_retire_continue(base,&result);
 return result.completed?(result.operation_error?result.operation_error:result.cleanup_error):e;
}
