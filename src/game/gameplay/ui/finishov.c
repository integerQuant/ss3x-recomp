#include "gameplay/ui/finishov.h"
#include "gameplay/session/owner.h"
#include "gameplay/states/state_transition.h"
#include "gameplay/ui/screen9.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/session/ordering.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_configuration.h"
#include "frontend/mountain/map.h"
#include "services/game/game_music.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/internal.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/controller_overlay.h"
#include "frontend/ui/input.h"
#include "frontend/ui/update.h"
#include "frontend/ui/actions.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/first_state_context.h"
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct finishov {
 struct ssx3_ui_context base;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_ui_screen *screen;
 unsigned kind,enabled,viewport_resume,hud_inhibited,request_stage,activation_stage;
 int activation_error;
 float elapsed;
};
static struct ssx3_ui_object *node(struct finishov *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static void visible(struct finishov *o,const char *name,int on)
{struct ssx3_ui_object *v=node(o,name);if(v)ssx3_ui_object_set_visible(v,on);}
static int text_ascii(struct finishov *o,const char *name,const char *value,int *error)
{
 struct ssx3_ui_object *v=node(o,name);if(!v||!v->definition||v->definition->node_kind!=7||!o->base.engine->text_globals){*error=ENODATA;return 0;}
 size_t n=strlen(value);if(n>=511){*error=EOVERFLOW;return 0;}uint16_t text[511];
 for(size_t i=0;i<n;i++)text[i]=(uint16_t)(int16_t)(int8_t)value[i];text[n]=0;
 ((struct ssx3_ui_text *)v)->text_key=0;
 return ssx3_ui_text_set_wide((struct ssx3_ui_text *)v,text,n,&o->base.engine->text_globals->separator,error);
}
static int text_score(struct finishov *o,int32_t bits,int *error)
{
 struct ssx3_ui_object *v=node(o,"pointstotal");if(!v||!v->definition||v->definition->node_kind!=7||!o->base.engine->text_globals){*error=ENODATA;return 0;}
 const uint16_t *format=NULL;if(!ssx3_ui_locale_lookup(o->base.engine->locale,ssx3_ui_name_id("kT_OVRCMNPointstotal"),&format,error)||!format)return 0;
 char signed_number[16],unsigned_number[16];uint32_t value;memcpy(&value,&bits,4);
 snprintf(signed_number,sizeof signed_number,"%d",bits);snprintf(unsigned_number,sizeof unsigned_number,"%u",value);
 uint16_t text[512];size_t n=0;
 for(size_t i=0;format[i];i++){
  if(format[i]=='%'&&format[i+1]){uint16_t ch=format[++i];const char *number=ch=='d'||ch=='i'?signed_number:ch=='u'?unsigned_number:NULL;
   if(number){for(size_t j=0;number[j];j++){if(n>=511){*error=EOVERFLOW;return 0;}text[n++]=(uint8_t)number[j];}continue;}
   if(ch!='%'){*error=ENOTSUP;return 0;}if(n>=511){*error=EOVERFLOW;return 0;}text[n++]=ch;continue;}
  if(n>=511){*error=EOVERFLOW;return 0;}text[n++]=format[i];
 }
 text[n]=0;((struct ssx3_ui_text *)v)->text_key=0;return ssx3_ui_text_set_wide((struct ssx3_ui_text *)v,text,n,&o->base.engine->text_globals->separator,error);
}
static int selected(struct finishov *o,int32_t *slot,struct ssx3_game_services_data **data,int *error)
{
 struct ssx3_character_process *c=NULL;int e=ssx3_game_services_player_state_borrow_marshaled(o->game->process->frontend->services,&c,data);
 if(!e)e=ssx3_gameplay_ordering_first_selected(c,*data,slot);
 if(!e&&(*slot<0||*slot>=10||*slot>=o->game->players->player_count||!o->game->players->players[*slot]))e=ENODATA;
 if(e){*error=e;return 0;}return 1;
}
static int hud_event(struct finishov *o,unsigned event,int *error)
{
 struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(o->base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(!hud)return 1;if(!hud->ops||!hud->ops->context_event){*error=ENOTSUP;return 0;}
 int32_t result=0;return hud->ops->context_event(hud,event,0,&result,error);
}
static int overlay_open(struct finishov *o,int *error)
{
 int32_t state=0;int e=ssx3_native_gameplay_viewport_state(o->game,&state);if(e){*error=e;return 0;}
 if(state){e=ssx3_native_gameplay_viewport_reset(o->game);if(e){*error=e;return 0;}o->viewport_resume=state==1||state==3;}
 struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(o->base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(hud){if(!hud_event(o,3,error))return 0;o->hud_inhibited=1;}return 1;
}
static int overlay_close(struct ssx3_ui_context *base,int *error)
{
 struct finishov *o=(void *)base;*error=0;if(base->input_pending){*error=EBUSY;return 0;}
 if(o->viewport_resume){int e=ssx3_native_gameplay_viewport_enable(o->game);if(e){*error=e;return 0;}o->viewport_resume=0;}
 if(o->hud_inhibited){if(!hud_event(o,4,error))return 0;o->hud_inhibited=0;}
 ssx3_ui_context_close_screens(base);o->screen=NULL;return 1;
}
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct finishov *o=(void *)((char *)owner - offsetof(struct finishov,allocation));if(&o->base!=base)return 0;
 int error=0;if((o->viewport_resume||o->hud_inhibited)&&!overlay_close(base,&error))return 0;
 ssx3_ui_context_close(base);if(ssx3_native_gameplay_viewport_release_child(o->game))return 0;free(o);return 1;
}
static int score_time(struct finishov *o,int32_t slot,int *error)
{
 struct ssx3_native_game_process_context *p=o->game->process;struct ssx3_game_mode_process *m=&p->game_mode;
 struct ssx3_game_configuration *config=NULL;int native=0;
 if(!ssx3_game_services_configuration(p->frontend->services,&config,&native)){*error=native?native:EIO;return 0;}
 uint32_t bits;memcpy(&bits,&m->results[slot],4);float value=ssx3_native_original_u32_f32(bits);
 uint32_t seconds_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(value,0x1.111112p-6f));int32_t seconds;memcpy(&seconds,&seconds_bits,4);
 const char *formatted=NULL;int e=ssx3_frontend_map_format_time(m,config,seconds,&formatted);if(e){*error=e;return 0;}
 return text_ascii(o,"pointstotal",formatted,error);
}
static int places(struct finishov *o,int32_t rank,int *error)
{
 for(int i=1;i<=6;i++){char name[16];snprintf(name,sizeof name,"place%d",i);struct ssx3_ui_object *v=node(o,name);
  if(!v){*error=ENODATA;return 0;}ssx3_ui_object_set_visible(v,(int64_t)rank+1==i);}
 if(o->kind==13&&(rank<0||rank>=6))visible(o,"place6",1);return 1;
}
static void medals(struct finishov *o,const struct ssx3_mode_award_words *award,int32_t current)
{
 struct ssx3_native_game_process_context *p=o->game->process;struct ssx3_game_mode_process *m=&p->game_mode;
 const char *names[]={"platinum","gold","silver","bronze"};
 int allowed=o->kind==12?(current==3||m->selection.event==4):(current==3||m->selection.event==5);
 p->finishov_platinum=award->medal==0&&(allowed||(o->kind==13&&m->selection.event==4));
 for(int i=0;i<4;i++)visible(o,names[i],award->medal==i&&(allowed||(o->kind==13&&i==0&&m->selection.event==4)));
}
static int populate(struct finishov *o,int *error)
{
 struct ssx3_native_game_process_context *p=o->game->process;struct ssx3_game_mode_process *m=&p->game_mode;
 int32_t slot,current,round,elapsed,first_phase=0;uint8_t a,b;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_mode_hud_state(m,&current,&round,&a,&elapsed,&b);if(e){*error=e;return 0;}
 if(o->kind==13){e=ssx3_game_mode_result_first_phase(m,&first_phase);if(e){*error=e;return 0;}}
 if(!selected(o,&slot,&data,error))return 0;
 struct ssx3_mode_award_words *award=NULL;e=ssx3_game_services_award_words_borrow_marshaled(p->frontend->services,&award);if(e){*error=e;return 0;}
 if(!award||!award->initialized){*error=ENODATA;return 0;}
 const char *run[]={"firstrun","secondrun","thirdrun","finalrun"};for(unsigned i=0;i<4;i++)visible(o,run[i],0);
 if(o->kind==13&&m->selection.category!=6&&current>=0&&current<=3)visible(o,run[current<2?0:current==2?1:3],1);
 int32_t rank=m->ranks[slot];
 if(o->kind==12){if(!score_time(o,slot,error)||!places(o,rank,error))return 0;medals(o,award,current);}
 else {medals(o,award,current);if(!places(o,rank,error)||!text_score(o,m->results[slot],error))return 0;}
 struct ssx3_ui_object *record=node(o,"new_record");if(!record){*error=ENODATA;return 0;}
 ssx3_ui_object_set_visible(record,data->results.leaderboard_rank[0]>=0||data->results.leaderboard_rank[1]>=0);
 struct ssx3_player *player=o->game->players->players[slot];
 int hide=o->kind==12?(m->selection.session==2||player->score_disqualified_4e0||(m->selection.event>=6&&m->selection.event<=8)):
  (m->selection.session==2||player->score_disqualified_4e0||(m->selection.event>=9&&m->selection.event<=11)||(m->selection.category==1&&first_phase==3));
 if(hide){visible(o,"screendata",0);visible(o,"3D Ov",0);}
 if(o->kind==13||!hide){if(!p->frontend->audio){*error=ENODATA;return 0;}if(!ssx3_native_game_audio_submit_ui_event(p->frontend->audio,14,error))return 0;}
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct finishov *o=(void *)base;if(o->activation_error){*error=o->activation_error;return 0;}
 if(!o->activation_stage){const float *initial=o->game->process->frontend->ui_object_initial;
  if(!initial){*error=ENODATA;goto fail;}
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("finishov"),initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENODATA;goto fail;}
  o->activation_stage=1;}
 if(o->activation_stage==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto fail;}o->activation_stage=2;}
 if(o->activation_stage==2){if(!overlay_open(o,error))goto fail;o->elapsed=0.0f;o->activation_stage=3;}
 if(o->activation_stage==3){struct ssx3_ui_object *menu=node(o,"Menu0000");
  if(menu){if(!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;goto fail;}((struct ssx3_ui_menu *)menu)->menu_flags|=8u;}o->activation_stage=4;}
 if(o->activation_stage>=4&&o->activation_stage<8){const unsigned kinds[]={0,1,8,13};
  while(o->activation_stage<8){int present=0,e=ssx3_game_services_kind_access(o->game->process->frontend->services,kinds[o->activation_stage-4],&present);
   if(e){*error=e;goto fail;}++o->activation_stage;}}
 if(o->activation_stage==8){if(!populate(o,error))goto fail;o->activation_stage=9;}return 1;
fail:
 o->activation_error=*error?*error:EIO;*error=o->activation_error;return 0;
}
static int finish_request(struct finishov *o,int *error)
{
 if(!o->request_stage){int e=ssx3_native_ui_mark_primary_for_state(o->game->ui);if(e){*error=e;return 0;}o->request_stage=1;}
 if(!o->game->state_service.current_present){o->request_stage=0;return 1;}
 int32_t target=0,argument=0;
 switch(o->game->state_service.current){
 case 1:target=o->game->state_service.state_one_target;argument=o->game->state_service.state_one_argument;break;
 case 2:target=o->game->state_service.state_two_target;argument=o->game->state_service.state_two_argument;break;
 case 3:target=o->game->state_service.state_three_target;argument=o->game->state_service.state_three_argument;break;
 case 4:target=o->game->state_service.state_four_target;break;
 case 5:target=o->game->state_service.state_five_target;argument=o->game->state_service.state_five_argument;break;
 case 6:target=o->game->state_service.state_six_target;break;
 case 7:target=o->game->state_service.state_seven_target;break;
 case 8:target=o->game->state_service.state_eight_target;break;
 case 9:target=o->game->state_service.state_nine_target;break;
 case 10:target=o->game->course_phase.state10_mode;argument=o->game->course_phase.state10_argument;break;
 case 11:target=o->game->state_service.state_eleven_target;break;
 case 12:target=o->game->state_service.state_twelve_target;break;
 case 13:target=o->game->state_service.state_thirteen_target;break;
 case 14:target=o->game->state_service.state_fourteen_target;break;
 case 15:target=o->game->state_service.state_fifteen_target;break;
 case 16:target=o->game->state_service.state_sixteen_target;break;
 default:*error=ENOTSUP;return 0;
 }
 if(target){int e=ssx3_gameplay_state_request_deferred(o->game,target,argument);if(e){*error=e;return 0;}}
 o->request_stage=0;return 1;
}
static int update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct finishov *o=(void *)base;int present=0,error=ssx3_game_services_kind_access(o->game->process->frontend->services,1,&present);
 if(error){base->engine->native_error=error;return 0;}
 int32_t slot;struct ssx3_game_services_data *data=NULL;if(!selected(o,&slot,&data,&error)){base->engine->native_error=error;return 0;}
 float limit=o->game->players->players[slot]->score_disqualified_4e0?1.0f:3.0f;
 int requested=0;error=ssx3_gameplay_controller_request(o->game,1,&requested);
 if(error){base->engine->native_error=error;return 0;}
 if(!o->game->state_service.state_block_214&&!ssx3_native_ui_input_fe_update(input,base))return 0;
 o->elapsed=ssx3_native_pc24_add_store((double)o->elapsed,0x1.111112p-6f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(limit,o->elapsed);
 if(o->enabled&&(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)&&!finish_request(o,&error)){base->engine->native_error=error;return 0;}
 return 1;
}
static int notify(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t event,int *error)
{struct finishov *o=(void *)base;*error=0;if(item&&event==5&&o->enabled)return finish_request(o,error);return 1;}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)item;(void)index;struct finishov *o=(void *)base;*error=0;*answer=code==6&&o->enabled?0x101u:0;return 1;}
static int event(struct ssx3_ui_context *base,uint32_t event,uint32_t argument,int32_t *result,int *error)
{(void)argument;struct finishov *o=(void *)base;*error=0;*result=0;if(event==0)o->enabled=0;else if(event==1)o->enabled=1;return 1;}
static int transition(struct ssx3_ui_context *base,int requested,int *done,int *error)
{(void)base;(void)requested;*done=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *base,int requested,int *error)
{(void)requested;*error=0;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);}
static int poll(struct ssx3_ui_context *base,int *done,int *error)
{(void)base;*done=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *base,int requested)
{(void)base;(void)requested;}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct finishov *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 if(!ssx3_renderer_has_error(renderer)&&o->game->state_service.state_block_214){int error=0;
  if(!ssx3_native_ui_controller_overlay_draw_engine(o->game->process,base->engine,renderer,banks,(uint32_t)o->game->state_service.state_block_214,&error)){
   if(!base->engine->native_error)base->engine->native_error=error?error:EIO;if(!renderer->native_error)renderer->native_error=error?error:EIO;}}
}
static const struct ssx3_ui_context_ops ops={.pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=overlay_close,.update_input=update_input,.menu_notify=notify,.menu_query=query,.context_event=event,.draw=draw};
int ssx3_gameplay_finishov_register(struct ssx3_native_gameplay_state *g,unsigned kind)
{
 if(!g||!g->ui||(kind!=12&&kind!=13))return EINVAL;
 int e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;
 struct finishov *o=calloc(1,sizeof *o);if(!o){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
 ssx3_fe_ui_context_construct((struct ssx3_fe_ui_context *)&o->base,g->ui);o->game=g;o->kind=kind;o->enabled=1;
 o->base.identity=(int32_t)ssx3_ui_name_id("finishov");o->base.ops=&ops;o->base.allocation_owner=&o->allocation;o->base.destroy_allocation=destroy;
 o->base.state_flags=(uint16_t)((o->base.state_flags&0xc1ffu)|0x100u);
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_ordinary(g->ui,&o->base,0,0);
 if(status!=SSX3_UI_ENGINE_OK){ssx3_native_gameplay_viewport_release_child(g);free(o);return EINVAL;}return 0;
}
int ssx3_gameplay_finishov_is_context(const struct ssx3_ui_context *context)
{return context&&context->ops==&ops;}
int ssx3_gameplay_finishov_retire_context(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *context)
{
 if(!g||!g->ui||!context||context->ops!=&ops||((struct finishov *)context)->game!=g)return EINVAL;
 if(context->input_pending||context->retirement_deactivate_pending)return EBUSY;
 int error=0;if(!overlay_close(context,&error))return error?error:EBUSY;
 return ssx3_ui_context_retire(context)?0:EBUSY;
}
