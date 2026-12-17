#include "gameplay/ui/finishov.h"
#include "gameplay/ui/screen9.h"
#include "services/process/process_callbacks.h"
#include "gameplay/ui/replay_ui.h"
#include "gameplay/ui/replay_save.h"
#include "replay/replay_timeline.h"
#include "replay/replay_timed_state.h"
#include "gameplay/states/state_transition.h"
#include "gameplay/hud/notice.h"
#include "services/game/game_configuration.h"
#include "frontend/mountain/map.h"
#include "gameplay/ui/challenge_ui.h"
#include "gameplay/hud/message_center.h"
#include "gameplay/ui/choice.h"
#include "frontend/options/audio_menus.h"
#include "gameplay/ui/pause_options.h"
#include "gameplay/ui/profile.h"
#include "gameplay/ui/session_map.h"
#include "gameplay/world/world_map.h"
#include "gameplay/ui/award_list.h"
#include "frontend/ui/sprite.h"
#include "frontend/riders/character_settings.h"
#include "frontend/riders/character_process.h"
#include "gameplay/awards/results.h"
#include "services/game/game_score_defaults.h"
#include "scripts/world/process.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "frontend/ui/update.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/first_state_context.h"
#include "gameplay/views/viewport_effect.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/locale.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "services/modes/game_mode.h"
#include "replay/replay_owner.h"
#include "gameplay/session/ordering.h"
#include "services/game/game_music.h"
#include "services/numeric/renderer_numeric.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_gameplay_events.h"
#include "audio/gameplay/sound_mode_start.h"
#include "rendering/frames/source.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "scripts/runtime/script_runtime.h"
#include "audio/movie/owner.h"
#include <stdatomic.h>
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* The actual C4E42 allocation is a UI context; its two screens belong to
 * that context, not to the selector or to the GameModule state object. */
struct screen9 {
 struct ssx3_ui_context base;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_ui_screen *main_screen;
 unsigned char viewport_resume,hud_inhibited;
 unsigned kind,records_browse,records_committed,continue_stage,result10_activation_stage,result10_command,result10_stop_done,result10_replay_stage,result10_stop_pending,result10_stop_retained,result10_begin_retained,result10_begin_pending;int result10_activation_error,result10_stop_error;
 struct ssx3_gameplay_award_row *award_rows;size_t award_count;uint32_t award_money;int32_t award_medal;
 struct ssx3_ui_menu *pending_menu;
 struct ssx3_ui_object *pending_item,*pending_selected;
 struct ssx3_ui_context *result_child;
 unsigned pending_action,pending_index,pending_window;
 struct ssx3_sound_mode_start mode_start;
 struct ssx3_native_sound_context *mode_sound;
 struct ssx3_sound_cancel_outcome retirement;unsigned retiring;
};
struct mode_start20 {struct screen9 *screen;int abort,complete,error;struct ssx3_sound_cancel_outcome outcome;};
static void mode_start_source20(void *v)
{
 struct mode_start20 *c=v;struct screen9 *s=c->screen;
 if(!s->mode_sound){c->error=ENODATA;return;}
 if(c->abort){c->error=ssx3_sound_mode_start_abort_continue(s->mode_sound,&s->mode_start,&c->outcome);c->complete=c->outcome.completed;}
 else c->error=ssx3_sound_mode_start(s->mode_sound,&s->mode_start,&c->complete);
}
static int mode_start20(struct screen9 *s,int abort,int *error)
{
 struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;
 if(!audio||!audio->source_renderer||!audio->owner){*error=ENODATA;return 0;}
 if(s->mode_sound&&s->mode_sound!=audio->owner){*error=EBUSY;return 0;}
 s->mode_sound=audio->owner;struct mode_start20 call={.screen=s,.abort=abort};
 if(!ssx3_renderer_source_call(audio->source_renderer,mode_start_source20,&call,error))return 0;
 if(call.complete)s->mode_sound=NULL;
 if(call.error||!call.complete){*error=call.error?call.error:EBUSY;return 0;}return 1;
}
static int close_screens9(struct ssx3_ui_context *base,int *error);
static int destroy_screen9(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct screen9 *s=(struct screen9 *)((char *)owner - offsetof(struct screen9,allocation));
 if(&s->base!=base)return 0;
 if(s->mode_sound){int error=0;if(!mode_start20(s,1,&error))return 0;}
 if(s->viewport_resume||s->hud_inhibited||s->result_child||s->award_rows||base->first_screen){int error=0;if(!close_screens9(base,&error))return 0;}
 ssx3_ui_context_close(base);
 int error=ssx3_native_gameplay_viewport_release_child(s->game);if(error){if(!s->retirement.cleanup_error)s->retirement.cleanup_error=error;return 0;}
 if(s->game->state_two.hud_child==base)s->game->state_two.hud_child=NULL;
 free(s->award_rows);free(s);return 1;
}
/* C49B0 and C65C0: viewport reset and HUD event precede the actual
 * overlay menu setup. Values/objects come from the active screen graph. */
static int initialize_overlay(struct screen9 *s,int *error)
{
 struct ssx3_ui_context *base=&s->base;int32_t state=0;
 s->viewport_resume=0;
 int e=ssx3_native_gameplay_viewport_state(s->game,&state);if(e){*error=e;return 0;}
 if(state){e=ssx3_native_gameplay_viewport_reset(s->game);if(e){*error=e;return 0;}
  if(state==1||state==3)s->viewport_resume=1;}
 struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(base->engine,(int32_t)ssx3_ui_name_id("hud"));
 if(hud){int32_t result=0;if(!hud->ops||!hud->ops->context_event){*error=ENOTSUP;return 0;}
  if(!hud->ops->context_event(hud,3,0,&result,error))return 0;s->hud_inhibited=1;}
 if(s->kind==10||s->kind==11||s->kind==15||s->kind==16||s->kind==20||s->kind==21||s->kind==22)return 1;
 struct ssx3_ui_object *menu=ssx3_ui_graph_find(&s->main_screen->graph,ssx3_ui_name_id("overlayMenu"));
 if(!menu||!menu->definition||menu->definition->node_kind!=3){*error=ENODATA;return 0;}
 ((struct ssx3_ui_menu *)menu)->menu_flags|=8;
 for(unsigned i=0;i<5;i++){char name[32];snprintf(name,sizeof name,"overlayOpt%u",i);
  struct ssx3_ui_object *o=ssx3_ui_graph_find(&s->main_screen->graph,ssx3_ui_name_id(name));
  if(!o)continue;
  if(i==0){if(!o->definition||o->definition->node_kind!=7){*error=EINVAL;return 0;}
   ((struct ssx3_ui_text *)o)->text_key=ssx3_ui_name_id("kT_CMNContinue");o->flags&=~UINT32_C(4);o->command=0;
  }else {ssx3_ui_object_set_visible(o,0);o->flags|=UINT32_C(0x20);}
 }
 return 1;
}
static struct ssx3_ui_object *node9(struct screen9 *s,const char *name)
{return ssx3_ui_graph_find(&s->main_screen->graph,ssx3_ui_name_id(name));}
static int text9(struct screen9 *s,const char *name,struct ssx3_ui_text **out,int *error)
{
 struct ssx3_ui_object *o=node9(s,name);
 if(!o||!o->definition||o->definition->node_kind!=7){*error=ENODATA;return 0;}
 *out=(struct ssx3_ui_text *)o;return 1;
}
static int key9(struct screen9 *s,const char *name,const char *key,int *error)
{
 struct ssx3_ui_text *t;if(!text9(s,name,&t,error))return 0;
 t->text_key=ssx3_ui_name_id(key);t->object.flags&=~UINT32_C(4);return 1;
}
static void show9(struct screen9 *s,const char *name,int visible)
{struct ssx3_ui_object *o=node9(s,name);if(o)ssx3_ui_object_set_visible(o,visible);}
static int populate_header(struct screen9 *s,int *error)
{
 struct ssx3_native_game_process_context *p=s->game->process;
 struct ssx3_game_services_owner *services=p->frontend->services;
 int present=0,e;const unsigned kinds[]={0,1,2,8};
 for(unsigned i=0;i<4;i++){e=ssx3_game_services_kind_access(services,kinds[i],&present);
  if(e||!present){*error=e?e:ENODATA;return 0;}}
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);
 if(e||!characters||!data){*error=e?e:ENODATA;return 0;}
 struct ssx3_game_mode_process *mode=&p->game_mode;
 int32_t current,round_value,elapsed;uint8_t fa,fb;
 e=ssx3_game_mode_hud_state(mode,&current,&round_value,&fb,&elapsed,&fa);
 if(e){*error=e;return 0;}
 int32_t course=mode->selection.course;if(course<0||course>=23){*error=ERANGE;return 0;}
 const char *course_name=mode->map_catalog.course_name[course];
 const uint16_t *event_name=NULL;
 if(!s->base.engine->locale||!ssx3_ui_locale_lookup(s->base.engine->locale,ssx3_ui_name_id(mode->selection.category==1?"kT_cmnSlopeCaps":mode->selection.category==2?"kT_cmnBigAirCaps":"kT_cmnPipeCaps"),&event_name,error)||!event_name)return 0;
 uint16_t value[100];size_t n=0;
 while(*course_name){if(n>=98){*error=EOVERFLOW;return 0;}value[n++]=(uint16_t)(int16_t)(int8_t)*course_name++;}
 if(n>96){*error=EOVERFLOW;return 0;}value[n++]=' ';value[n++]='-';value[n++]=' ';
 while(*event_name){if(n>=99){*error=EOVERFLOW;return 0;}value[n++]=*event_name++;}value[n]=0;
 struct ssx3_ui_text *t;if(!text9(s,"track_event",&t,error))return 0;
 if(!s->base.engine->text_globals){*error=ENODATA;return 0;}
 t->text_key=0;if(!ssx3_ui_text_set_wide(t,value,n,&s->base.engine->text_globals->separator,error))return 0;
 if(!key9(s,"objText1","kT_OVRCMNPlaceTop3Medal",error)||
    !key9(s,"objText2",mode->selection.category==1?"kT_OVRCMNCollPointAndMulti":"kT_OVRCMNCollPointIcons",error))return 0;
 show9(s,"heat1_tab",0);show9(s,"heat2_tab",0);show9(s,"finalheat_tab",0);
 if(mode->selection.session==0){
  if(current==0||current==1)show9(s,"heat1_tab",1);
  else if(current==2)show9(s,"heat2_tab",1);
  else if(current==3)show9(s,"finalheat_tab",1);
  show9(s,"title",0);
  if(!key9(s,"heat1",current<3?"kT_OVRCMNHeat1":"kT_OVRCMNScoreColon",error))return 0;
 }else if(!key9(s,"title",mode->selection.session==2?"kT_CMNStateMultiPlay":"kT_CMNStateQuickPlay",error)||!key9(s,"heat1","kT_OVRCMNScoreColon",error))return 0;
 if(mode->selection.session!=0||current==1||current==3){show9(s,"column_secondrun",0);show9(s,"column_total",0);}
 return 1;
}
/* 1A9480: sign-extend the original one-byte text into UTF-16. */
static int ascii9(struct screen9 *s,const char *name,const char *text,int optional,int *error)
{
 struct ssx3_ui_object *o=node9(s,name);if(!o&&optional)return 1;
 if(!o||!o->definition||o->definition->node_kind!=7||!text||!s->base.engine->text_globals){*error=ENODATA;return 0;}
 struct ssx3_ui_text *t=(struct ssx3_ui_text *)o;t->text_key=0;
 size_t length=strlen(text);if(length>=511){o->flags|=4u;t->text_flags&=(uint8_t)~8u;return 1;}
 uint16_t w[511];size_t n=0;while(text[n]){w[n]=(uint16_t)(int16_t)(int8_t)text[n];++n;}w[n]=0;
 return ssx3_ui_text_set_wide((struct ssx3_ui_text *)o,w,n,&s->base.engine->text_globals->separator,error);
}
static int score9(struct screen9 *s,const char *name,uint32_t bits,int *error)
{char value[16];int32_t signed_value;memcpy(&signed_value,&bits,4);snprintf(value,sizeof value,"%d",signed_value);return ascii9(s,name,value,1,error);}
static int race_selected(struct screen9 *s,unsigned ordinal,int32_t *selected,int *error);
static int score10(struct screen9 *s,const char *name,uint32_t bits,int *error);
/* C0140..C048C, session1: actual sorted GameMode assignments and scores. */
static int populate_rows(struct screen9 *s,int *error)
{
 struct ssx3_native_game_process_context *p=s->game->process;struct ssx3_game_mode_process *m=&p->game_mode;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(p->frontend->services,&characters,&data);if(e){*error=e;return 0;}
 int32_t selected; e=ssx3_gameplay_ordering_first_selected(characters,data,&selected);
 if(e||selected<0||selected>=19||characters->active_selections[selected]>=6){*error=e?e:ERANGE;return 0;}
 int32_t current,round,elapsed;uint8_t a,b;e=ssx3_game_mode_hud_state(m,&current,&round,&a,&elapsed,&b);
 if(e){*error=e;return 0;}
 unsigned cursor=0;
 for(unsigned row=1;row<=3;row++){
  if(cursor>=10){*error=ERANGE;return 0;}int32_t player=m->slots[cursor];
  if(player==selected){if(++cursor>=10){*error=ERANGE;return 0;}player=m->slots[cursor];}
  if(player<0||player>=10){*error=ERANGE;return 0;}
  int32_t character,variant;e=ssx3_game_mode_transition_assignment(m,(unsigned)player,&character,&variant);
  if(e){*error=e;return 0;}const char *rider=ssx3_character_name(characters,character,variant);
  char name[24];snprintf(name,sizeof name,"rider_%u",row);
  if(node9(s,name)&&!ascii9(s,name,rider,0,error))return 0;
  uint32_t score0=0;
  snprintf(name,sizeof name,"run_1.%u",row);
  if(node9(s,name)){e=ssx3_game_mode_round_score(m,player,current==3?2:0,&score0);
   if(e){*error=e;return 0;}if(!score9(s,name,score0,error))return 0;}
  snprintf(name,sizeof name,"run_2.%u",row);
  if(m->selection.session==0&&current==2){
   uint32_t score1=0;e=ssx3_game_mode_round_score(m,player,1,&score1);if(e){*error=e;return 0;}
   if(!score9(s,name,score1,error))return 0;
   e=ssx3_game_mode_round_score(m,player,0,&score0);if(e){*error=e;return 0;}
   snprintf(name,sizeof name,"total_%u",row);
   if(!score9(s,name,score0+score1,error))return 0;
  }else if(!ascii9(s,name,"- - -",1,error))return 0;
  ++cursor;
 }
 const struct ssx3_character_selection *active=&data->current_selections[characters->active_selections[selected]];
 if(!ascii9(s,"p0rider",ssx3_character_name(characters,active->character,active->variant),0,error))return 0;
 if(m->selection.session==0&&current==2){
  uint32_t p0score=0;e=ssx3_game_mode_round_score(m,selected,0,&p0score);if(e){*error=e;return 0;}
  if(!score10(s,"p0run1",p0score,error))return 0;
 }else if(!ascii9(s,"p0run1","- - -",0,error))return 0;
 if(m->selection.session==2){
  int32_t second=-1;if(!race_selected(s,1,&second,error))return 0;
  if(second<0||second>=19||characters->active_selections[second]>=6){*error=ERANGE;return 0;}
  const struct ssx3_character_selection *second_active=&data->current_selections[characters->active_selections[second]];
  if(!ascii9(s,"p1rider",ssx3_character_name(characters,second_active->character,second_active->variant),0,error))return 0;
 }else{show9(s,"p1rider",0);show9(s,"p1dashes",0);}
 int32_t top;e=ssx3_game_services_hud_top_score(p->frontend->services,&top);if(e){*error=e;return 0;}
 if(!node9(s,"topScore")){*error=ENODATA;return 0;}
 uint32_t top_bits;memcpy(&top_bits,&top,4);return score9(s,"topScore",top_bits,error);
}
struct career_speech9 {struct ssx3_native_game_audio *audio;int consumed,error;};
static void career_speech_source9(void *v)
{
 struct career_speech9 *c=v;if(!c->audio->owner){c->error=ENODATA;return;}
 c->error=ssx3_sound_gameplay_career_speech(c->audio->owner,&c->consumed);
}
static int career_speech9(struct ssx3_native_game_audio *audio,int *error)
{
 if(!audio||!audio->source_renderer){*error=ENODATA;return 0;}
 struct career_speech9 call={.audio=audio};
 if(!ssx3_renderer_source_call(audio->source_renderer,career_speech_source9,&call,error))return 0;
 if(call.error||!call.consumed){*error=call.error?call.error:EBUSY;return 0;}return 1;
}
static int race_selected(struct screen9 *s,unsigned ordinal,int32_t *selected,int *error)
{
 struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *d=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(s->game->process->frontend->services,&c,&d);
 if(e){*error=e;return 0;}
 unsigned found=0;*selected=-1;
 for(unsigned i=0;i<6;i++){
  uint32_t slot=c->active_selections[i];if(slot>=6){*error=ERANGE;return 0;}
  if(d->current_selections[slot].identity>=0){if(found==ordinal){*selected=(int32_t)i;break;}++found;}
 }
 return 1;
}
static int score10(struct screen9 *s,const char *name,uint32_t bits,int *error)
{char value[16];int32_t v;memcpy(&v,&bits,4);snprintf(value,sizeof value,"%d",v);return ascii9(s,name,value,0,error);}
static int result10_status(const struct ssx3_game_mode_process *m,int32_t selected,int *value)
{
 if(selected<0||selected>=6)return ERANGE;uint8_t bytes[6];
 memcpy(bytes,&m->counter_a,4);memcpy(bytes+4,&m->small_a,2);*value=bytes[selected]!=0;return 0;
}
static int populate_result10_rows(struct screen9 *s,int32_t current,int32_t limit,int32_t first_phase,int *had_dnf,int *error)
{
 struct ssx3_native_game_process_context *p=s->game->process;struct ssx3_game_mode_process *m=&p->game_mode;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(p->frontend->services,&characters,&data);if(e){*error=e;return 0;}(void)data;
 int32_t selected[2];if(!race_selected(s,0,&selected[0],error)||!race_selected(s,1,&selected[1],error))return 0;
 if(selected[0]<0||selected[0]>=6||(m->selection.session==2&&(selected[1]<0||selected[1]>=6))||limit<0||limit>5){*error=ERANGE;return 0;}
 int status[2]={0,0};e=result10_status(m,selected[0],&status[0]);if(e){*error=e;return 0;}
 if(m->selection.session==2){e=result10_status(m,selected[1],&status[1]);if(e){*error=e;return 0;}}
 int bonus=current==1&&first_phase==3,any_dnf=0;
 for(int32_t row=1;row<limit+2;row++){
  int32_t player=m->slots[row-1];if(player<0||player>=10){*error=ERANGE;return 0;}
  int dnf=0;if(row-1==m->ranks[selected[0]])dnf=status[0];
  else if(m->selection.session==2&&row-1==m->ranks[selected[1]])dnf=status[1];
  int32_t character,variant;e=ssx3_game_mode_transition_assignment(m,(unsigned)player,&character,&variant);if(e){*error=e;return 0;}
  const char *name=ssx3_character_name(characters,character,variant);if(!name){*error=ENODATA;return 0;}
  char key[24];snprintf(key,sizeof key,"rider_%d",row);if(!ascii9(s,key,name,0,error))return 0;
  snprintf(key,sizeof key,"run_1.%d",row);
  if(dnf&&current==1){if(!ascii9(s,key,"DNF",0,error))return 0;any_dnf=1;}
  else {uint32_t score;e=ssx3_game_mode_round_score(m,player,0,&score);if(e){*error=e;return 0;}if(!score10(s,key,score,error))return 0;}
  char run2[24],total[24];snprintf(run2,sizeof run2,"run_2.%d",row);snprintf(total,sizeof total,"total_%d",row);
  if(current!=2&&!bonus){if(!ascii9(s,run2,"- - -",0,error))return 0;show9(s,total,0);continue;}
  if(dnf){if(!ascii9(s,run2,"DNF",0,error))return 0;show9(s,total,0);any_dnf=1;continue;}
  uint32_t a,b;e=ssx3_game_mode_round_score(m,player,0,&a);if(e){*error=e;return 0;}
  e=ssx3_game_mode_round_score(m,player,1,&b);if(e){*error=e;return 0;}
  if(!score10(s,run2,b,error)||!score10(s,total,a+b,error))return 0;
  if(row-1==m->ranks[selected[0]]&&bonus&&!ascii9(s,run2,"- - -",0,error))return 0;
 }
 int help=-1,rank=m->ranks[selected[0]];if(rank>=6)rank=5;
 for(int row=1;row<=6;row++){char key[24];snprintf(key,sizeof key,"help_current0%d",row);
  int on=current==1&&rank+1==row&&!any_dnf;show9(s,key,on);if(on)help=row;}
 *had_dnf=any_dnf;
 if(bonus&&help>0){char key[24];snprintf(key,sizeof key,"help_current0%d",help);
  if(!key9(s,key,"kT_CMNHELPEarnedEnoughPoints",error))return 0;}
 return 1;
}
static int populate_result10(struct screen9 *s,int *error)
{
 struct ssx3_native_game_process_context *p=s->game->process;struct ssx3_game_mode_process *m=&p->game_mode;
 int present=0;const unsigned kinds[]={0,1,2};for(unsigned i=0;i<3;i++){int e=ssx3_game_services_kind_access(p->frontend->services,kinds[i],&present);if(e||!present){*error=e?e:ENODATA;return 0;}}
 int32_t current,round,elapsed,limit,first_phase;uint8_t a,b;
 int e=ssx3_game_mode_hud_state(m,&current,&round,&a,&elapsed,&b);if(e){*error=e;return 0;}
 e=ssx3_game_mode_results10_state(m,&limit,&first_phase);if(e){*error=e;return 0;}
 if(m->selection.category<1||m->selection.category>3||m->selection.course<0||m->selection.course>=23){*error=ENOTSUP;return 0;}
 const char *course=m->map_catalog.course_name[m->selection.course];const uint16_t *event=NULL;
 const char *event_key=m->selection.category==1?"kT_cmnSlopeCaps":m->selection.category==2?"kT_cmnBigAirCaps":"kT_cmnPipeCaps";
 if(!course||!ssx3_ui_locale_lookup(s->base.engine->locale,ssx3_ui_name_id(event_key),&event,error)||!event)return 0;
 uint16_t header[100];size_t n=0;while(*course){if(n>=96){*error=EOVERFLOW;return 0;}header[n++]=(uint16_t)(int16_t)(int8_t)*course++;}
 header[n++]=' ';header[n++]='-';header[n++]=' ';while(*event){if(n>=99){*error=EOVERFLOW;return 0;}header[n++]=*event++;}header[n]=0;
 struct ssx3_ui_text *track;if(!text9(s,"track_event",&track,error))return 0;
 if(!s->base.engine->text_globals){*error=ENODATA;return 0;}track->text_key=0;
 if(!ssx3_ui_text_set_wide(track,header,n,&s->base.engine->text_globals->separator,error))return 0;
 if(current==1){if(!key9(s,"title","kT_OVRCMNQFHeat1Stand",error))return 0;show9(s,"total",0);}
 else if(current==2){if(!key9(s,"title","kT_OVRCMNQFHeat2Stand",error))return 0;}
 if(m->selection.session&&!key9(s,"heat1","kT_OVRCMNScoreColon",error))return 0;
 int dnf=0;if(!populate_result10_rows(s,current,limit,first_phase,&dnf,error))return 0;
 int32_t selected;if(!race_selected(s,0,&selected,error)||selected<0||selected>=6){if(!*error)*error=ERANGE;return 0;}
 int first=1;show9(s,"help_advance",0);show9(s,"help_sorry",0);
 if(dnf)first=2;else if(current==2){if(m->ranks[selected]<3)show9(s,"help_advance",1);else {show9(s,"help_sorry",1);first=2;}}
 static const uint32_t commands[5]={1,5,6,7,8};
 static const char *const locale[9]={NULL,"kT_OVRCMNextHeat","kT_OVRCMNGoToMap",NULL,NULL,"kT_BTNRestart","kT_BTNReplay","kT_BTNRecords","kT_BTNQuit"};
 for(unsigned i=0;i<5;i++){char key[24];snprintf(key,sizeof key,"overlayOpt%u",i);struct ssx3_ui_object *node=node9(s,key);if(!node)continue;
  uint32_t command=i?commands[i]:(uint32_t)first;node->command=command;
  const char *name=(i==0&&current==1&&first_phase==3)?"kT_OVRCMNFinalRound":locale[command];if(!key9(s,key,name,error))return 0;}
 return 1;
}
static int race_name(struct screen9 *s,int32_t selected,const char **out,int *error)
{
 if(selected<0||selected>=19){*error=ERANGE;return 0;}
 struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *d=NULL;
 struct ssx3_game_services_owner *services=s->game->process->frontend->services;
 int e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&d);if(e){*error=e;return 0;}
 uint32_t index=c->active_selections[selected];if(index>=6){*error=ERANGE;return 0;}
 char *name=d->current_selections[index].name;
 if(!name[0]){
  struct ssx3_game_configuration *configuration=NULL;
  if(!ssx3_game_services_configuration(services,&configuration,error))return 0;
  unsigned language=(configuration->current.flags>>22)&7u;
  static const char *const format[4]={"PLAYER %d","JOUEUR %d","SPIELER %d","JUGADOR %d"};
  if(language<4){int n=snprintf(name,sizeof d->current_selections[index].name,format[language],selected+1);
   if(n<0||(size_t)n>=sizeof d->current_selections[index].name){*error=EOVERFLOW;return 0;}}
 }
 if(!memchr(name,0,sizeof d->current_selections[index].name)){*error=ENODATA;return 0;}
 *out=name;return 1;
}
static int populate_race(struct screen9 *s,int *error)
{
 struct ssx3_native_game_process_context *p=s->game->process;
 struct ssx3_game_services_owner *services=p->frontend->services;
 const unsigned kinds[4]={1,2,0,8};int present=0,e;
 for(unsigned i=0;i<4;i++){e=ssx3_game_services_kind_access(services,kinds[i],&present);if(e||!present){*error=e?e:ENODATA;return 0;}}
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e){*error=e;return 0;}
 struct ssx3_game_mode_process *mode=&p->game_mode;
 int32_t current,round,elapsed;uint8_t a,b;e=ssx3_game_mode_hud_state(mode,&current,&round,&a,&elapsed,&b);
 if(e){*error=e;return 0;}
 int32_t selected[2];if(!race_selected(s,0,&selected[0],error)||!race_selected(s,1,&selected[1],error))return 0;
 int32_t course=mode->selection.course;if(course<0||course>=23||!mode->map_catalog.course_name[course]){*error=ERANGE;return 0;}
 struct ssx3_ui_text *track;if(!text9(s,"track_event",&track,error))return 0;
 const uint16_t *race=NULL;
 if(!s->base.engine->locale||!ssx3_ui_locale_lookup(s->base.engine->locale,ssx3_ui_name_id("kT_cmnRaceCaps"),&race,error)||!race)return 0;
 uint16_t header[100];size_t n=0;const char *course_name=mode->map_catalog.course_name[course];
 while(*course_name){if(n>=96){*error=EOVERFLOW;return 0;}header[n++]=(uint16_t)(int16_t)(int8_t)*course_name++;}
 header[n++]=' ';header[n++]='-';header[n++]=' ';
 while(*race){if(n>=99){*error=EOVERFLOW;return 0;}header[n++]=*race++;}header[n]=0;
 if(!s->base.engine->text_globals){*error=ENODATA;return 0;}
 track->text_key=0;if(!ssx3_ui_text_set_wide(track,header,n,&s->base.engine->text_globals->separator,error))return 0;
 show9(s,"tab_qualifier",0);show9(s,"tab_semifinal",0);show9(s,"tab_final",0);
 if(mode->selection.session){
  if(!key9(s,"title",mode->selection.session==2?"kT_CMNStateMultiPlay":"kT_CMNStateQuickPlay",error))return 0;
 }else{
  const char *tab=current==0||current==1?"tab_qualifier":current==2?"tab_semifinal":current==3?"tab_final":NULL;
  if(tab)show9(s,tab,1);show9(s,"title",0);
 }
 if(!key9(s,"objTextLine1",current==1?"kT_CMNRaceTop3SemiFinal":current==2?"kT_OVRRaceObjectives20":"kT_OVRRaceObjectives15",error))return 0;
 if(!s->game->players){*error=ENODATA;return 0;}
 for(unsigned i=0;i<6;i++){
  int32_t character,variant;e=ssx3_game_mode_transition_assignment(mode,i,&character,&variant);if(e){*error=e;return 0;}
  char node[24];snprintf(node,sizeof node,"rider%u",i+1);
  struct ssx3_ui_object *object=node9(s,node);if(!object){*error=ENODATA;return 0;}
  if((int32_t)i>=s->game->players->player_count){ssx3_ui_object_set_visible(object,0);continue;}
  const char *rider=ssx3_character_name(characters,character,variant);if(!rider){*error=ENODATA;return 0;}
  const char *value=rider;char combined[200];
  if(mode->selection.session==2&&((int32_t)i==selected[0]||(int32_t)i==selected[1])){
   const char *name=NULL;if(!race_name(s,(int32_t)i,&name,error))return 0;
   int count=snprintf(combined,sizeof combined,"%s (%s)",rider,name);
   if(count<0||(size_t)count>=sizeof combined){*error=EOVERFLOW;return 0;}value=combined;
  }
  if(!ascii9(s,node,value,0,error))return 0;
 }
 int32_t top;e=ssx3_game_services_hud_top_score(services,&top);if(e){fprintf(stderr,"UI_MULTI_TOP_SCORE_FAILURE error=%d category=%d event=%d course=%d\n",e,s->game->process->game_mode.selection.category,s->game->process->game_mode.selection.event,course);*error=e;return 0;}
 struct ssx3_ui_context *hud_context=ssx3_ui_context_find_identity(s->base.engine,(int32_t)ssx3_ui_name_id("hud"));
 struct ssx3_hud_notice *hud=(void *)hud_context;
 if(!hud||!hud->configuration){*error=ENODATA;return 0;}
 const struct ssx3_game_configuration *configuration=hud->configuration;
 const char *time=NULL;e=ssx3_frontend_map_format_time(mode,configuration,top,&time);if(e){*error=e;return 0;}
 if(!ascii9(s,"topTime",time,0,error))return 0;
 struct ssx3_native_game_audio *audio=p->frontend->audio;if(!audio){*error=ENODATA;return 0;}
 if(!ssx3_native_game_audio_submit_ui_event(audio,14,error))return 0;
 return career_speech9(audio,error);
}
static int wide20(struct screen9 *s,const char *name,const uint16_t *value,size_t n,int wrapped,int *error)
{
 struct ssx3_ui_text *t;if(!text9(s,name,&t,error))return 0;
 if(!s->base.engine->text_globals){*error=ENODATA;return 0;}
 t->text_key=0;
 return wrapped?ssx3_ui_text_set_wrapped(t,value,n,&s->base.engine->text_globals->separator,error):
  ssx3_ui_text_set_wide(t,value,n,&s->base.engine->text_globals->separator,error);
}
static int locale20(struct screen9 *s,const char *key,const uint16_t **text,int *error)
{
 if(!s->base.engine->locale){*error=ENODATA;return 0;}
 if(!ssx3_ui_locale_lookup(s->base.engine->locale,ssx3_ui_name_id(key),text,error))return 0;
 if(!*text){*error=ENODATA;return 0;}return 1;
}
static int append20(uint16_t out[800],size_t *used,const uint16_t *wide,const char *narrow,int *error)
{
 for(size_t i=0;wide?wide[i]:(unsigned char)narrow[i];++i){
  if(*used>=799){*error=EOVERFLOW;return 0;}
  out[(*used)++]=wide?wide[i]:(uint16_t)(int16_t)(int8_t)narrow[i];
 }
 out[*used]=0;return 1;
}
static int challenge_name20(struct screen9 *s,const char *key,const char *name,int *error)
{
 const uint16_t *format=NULL;if(!locale20(s,key,&format,error))return 0;
 uint16_t out[800];size_t used=0;
 for(size_t i=0;format[i];++i){
  uint16_t ch=format[i];
  if(ch=='%'){
   ch=format[++i];if(ch=='l'&&format[i+1]=='s')ch=format[++i];
   if(ch=='s'){if(!append20(out,&used,NULL,name,error))return 0;continue;}
   if(ch!='%'){*error=ENOTSUP;return 0;}
  }
  if(used>=799){*error=EOVERFLOW;return 0;}out[used++]=ch;
 }
 out[used]=0;return wide20(s,"name",out,used,1,error);
}
static int settings20(struct ssx3_character_process *c,unsigned selection,struct ssx3_character_settings **out,int *error)
{
 if(selection>=19||c->active_selections[selection]>=6||c->profiles_initialized!=30){*error=ENODATA;return 0;}
 const struct ssx3_character_selection *v=&c->selections[c->active_selections[selection]];
 int profile=v->identity==-1?2:(int)(v->flags&1u);
 if(v->character<0||v->character>=10){*error=ERANGE;return 0;}
 *out=&c->profiles[profile][(unsigned)v->character];return 1;
}
static int populate_rival(struct screen9 *s,int *error)
{
 struct ssx3_native_game_process_context *p=s->game->process;
 struct ssx3_game_services_owner *services=p->frontend->services;
 const unsigned kinds[4]={1,0,2,13};int present=0,e;
 for(unsigned i=0;i<4;i++){e=ssx3_game_services_kind_access(services,kinds[i],&present);if(e){*error=e;return 0;}}
 struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *d=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&d);if(e||!c||!d){*error=e?e:ENODATA;return 0;}
 struct ssx3_game_mode_process *m=&p->game_mode;int event=m->selection.event;
 int32_t selected=-1;e=ssx3_gameplay_ordering_first_selected(c,d,&selected);
 if(e||selected<0||selected>=19||c->active_selections[selected]>=6){*error=e?e:ERANGE;return 0;}
 unsigned mapped=c->active_selections[selected];const struct ssx3_character_selection *active=&c->selections[mapped];
 const char *primary=NULL;
 if(active->variant>=10&&active->variant<30)primary=c->variant_names[(unsigned)active->variant-10];
 else if(active->character>=0&&active->character<10)primary=c->characters[(unsigned)active->character].primary;
 if(!primary){*error=ENODATA;return 0;}
 if(!ascii9(s,"name",primary,0,error))return 0;
 uint16_t out[800];size_t used=0;const uint16_t *value=NULL;
 if(event==4||event==5){
  int32_t course=m->selection.course;if(course<0||course>=23){*error=ERANGE;return 0;}
  if(!append20(out,&used,NULL,m->map_catalog.course_name[course],error)||
     !append20(out,&used,NULL,event==4?" - ":" - Jam",error))return 0;
  if(event==4){if(!locale20(s,"kT_cmnRaceCaps",&value,error)||!append20(out,&used,value,NULL,error))return 0;}
  if(!wide20(s,"title2",out,used,0,error))return 0;
 }else if(event>=6&&event<=11){
  static const char *const key[6]={"kT_EventPk1Race","kT_EventPk2Race","kT_EventAllPeakRace","kT_EventPk1Jam","kT_EventPk2Jam","kT_EventAllPeakJam"};
  if(!locale20(s,key[event-6],&value,error))return 0;
  used=0;if(!append20(out,&used,value,NULL,error)||!wide20(s,"title2",out,used,0,error))return 0;
 }
 struct ssx3_ui_text *obj1,*obj2;if(!text9(s,"obj1",&obj1,error)||!text9(s,"obj2",&obj2,error))return 0;
 if(!key9(s,"title1","kT_TITLERivalChallenge",error))return 0;
 uint32_t course=m->selection.reserved_word;if(course>=23){*error=ERANGE;return 0;}
 int32_t peak=m->map_catalog.course_peak[course],character=d->current_selections[mapped].character;
 int32_t rival=peak==0?(character==3?5:3):peak==1?(character==7?4:7):peak==2?(character==8?6:8):3;
 const char *rival_name=c->characters[rival].primary;
 if(!challenge_name20(s,event==4||event==5?"kT_OVRCMNChallengeBy":event>=6&&event<=8?"kT_HELPChalPeakRace":"kT_HELPChalPeakJam",rival_name,error))return 0;
 if(event==4||event==5){
  if(!key9(s,"obj1",event==4?"kT_HELPFirstToBottom":"kT_HELPGetToBottomPoints",error)||
     !key9(s,"obj2",event==4?"kT_HELPBeatChallengePeakRace":"kT_HELPBeatChallPeakJam",error))return 0;
  int hide=m->selection.session==1;
  if(!hide&&m->selection.course>=14&&m->selection.course<=16){
   struct ssx3_character_settings *settings;if(!settings20(c,0,&settings,error))return 0;
   unsigned bit=(unsigned)(m->selection.course-14)+(event==4?14u:17u);
   hide=(settings->progress[2]&(UINT32_C(1)<<bit))==0;
  }
  if(hide){show9(s,"obj2",0);show9(s,"bullet2",0);}show9(s,"timescoretobeat",0);
 }else if(event>=6&&event<=11){
  used=0;char number[64];
  if(event<=8){
   int32_t current,round,elapsed;uint8_t a,b;e=ssx3_game_mode_hud_state(m,&current,&round,&a,&elapsed,&b);
   if(e){*error=e;return 0;}
   uint32_t bits;memcpy(&bits,&elapsed,4);
   uint32_t seconds_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ssx3_native_original_u32_f32(bits),0x1.111112p-6f));
   int32_t seconds;memcpy(&seconds,&seconds_bits,4);
   struct ssx3_game_configuration *configuration=NULL;
   if(!ssx3_game_services_configuration(services,&configuration,error))return 0;
   const char *time=NULL;e=ssx3_frontend_map_format_time(m,configuration,seconds,&time);if(e){*error=e;return 0;}
   int n=snprintf(number,sizeof number,"%s",time);if(n<0||(size_t)n>=sizeof number){*error=EOVERFLOW;return 0;}
  }else{
   int32_t current,round,elapsed;uint8_t a,b;e=ssx3_game_mode_hud_state(m,&current,&round,&a,&elapsed,&b);if(e){*error=e;return 0;}
   snprintf(number,sizeof number,"%d",round);
  }
  if(!locale20(s,event<=8?"kT_OVRCMNTimeToBeatColon":"kT_OVRCMNScoreToBeatColon",&value,error)||
     !append20(out,&used,value,NULL,error)||!append20(out,&used,NULL," ",error)||
     !append20(out,&used,NULL,number,error)||!wide20(s,"timescoretobeat",out,used,1,error))return 0;
  if(!key9(s,"obj1",event<=8?"kT_HELPRaceToBottom":event==9?"kT_HELPMakeWayDnSlope":"kT_HELPMakeWayDnMtn",error))return 0;
  int passed=0;
  if(event!=8&&event!=11){struct ssx3_character_settings *settings;if(!settings20(c,0,&settings,error))return 0;
   unsigned bit=event==6||event==9?12u:13u;passed=(settings->progress[2]&(UINT32_C(1)<<bit))!=0;}
  if(!key9(s,"obj2",event<=8?(passed?"kT_HELPBeatPostedTimePass":"kT_HELPBeatPostedTime"):
       (passed?"kT_HELPBeatPostedScorePass":"kT_HELPBeatPostedScore"),error))return 0;
 }
 return 1;
}

static void show21(struct screen9 *s,const char *name,int visible)
{
 uint32_t id=ssx3_ui_name_id(name);
 for(struct ssx3_ui_screen *screen=s->base.first_screen;screen;screen=screen->next_screen){
  struct ssx3_ui_object *o=ssx3_ui_graph_find(&screen->graph,id);
  if(o){ssx3_ui_object_set_visible(o,visible);return;}
 }
}
static int populate_multi21(struct screen9 *s,int *error)
{
 struct ssx3_native_game_process_context *p=s->game->process;
 struct ssx3_game_services_owner *services=p->frontend->services;
 const unsigned kinds[]={1,0,2,8};int present=0,e;
 for(unsigned i=0;i<4;i++){e=ssx3_game_services_kind_access(services,kinds[i],&present);if(e){*error=e;return 0;}}
 struct ssx3_game_mode_process *m=&p->game_mode;int category=m->selection.category,event=m->selection.event;
 if(!key9(s,"title1","kT_CMNStateMultiPlay",error))return 0;
 int32_t course=m->selection.course;if(course<0||course>=23||!m->map_catalog.course_name[course]){*error=ERANGE;return 0;}
 uint16_t title[800];size_t used=0;const uint16_t *localized=NULL;
 if(!append20(title,&used,NULL,m->map_catalog.course_name[course],error))return 0;
 if(category==6){if(!append20(title,&used,NULL," - Jam",error))return 0;}
 else {
  const char *key=category==1?"kT_cmnSlopeCaps":category==2?"kT_cmnBigAirCaps":category==3?"kT_cmnPipeCaps":category==5?"kT_cmnRaceCaps":NULL;
  if(!key){*error=ENOTSUP;return 0;}
  if(!locale20(s,key,&localized,error)||!append20(title,&used,NULL," - ",error)||!append20(title,&used,localized,NULL,error))return 0;
 }
 if(!wide20(s,"title2",title,used,0,error))return 0;
 const char *name=NULL;if(!race_name(s,0,&name,error)||!ascii9(s,"name",name,0,error))return 0;
 struct ssx3_ui_text *obj1;if(!text9(s,"obj1",&obj1,error))return 0;
 if(category>=1&&category<=3){show21(s,"obj2",1);show21(s,"bullet2",1);
  if(!key9(s,"obj2",category==1?"kT_OVRCMNCollPointAndMulti":"kT_OVRCMNCollPointIcons",error))return 0;
 }else{show21(s,"obj2",0);show21(s,"bullet2",0);}
 if(!key9(s,"title1","kT_CMNStateMultiPlay",error)||!race_name(s,1,&name,error))return 0;
 char opponent[12];size_t name_length=strnlen(name,sizeof opponent);if(name_length>=sizeof opponent){*error=EOVERFLOW;return 0;}
 memcpy(opponent,name,name_length+1);
 if(!locale20(s,"kT_OVRCMNVs",&localized,error))return 0;
 uint16_t text[800];used=0;unsigned argument_used=0;
 for(size_t i=0;localized[i];i++){
  uint16_t ch=localized[i];if(ch=='%'){ch=localized[++i];
   if(ch=='S'&&!argument_used){argument_used=1;if(!append20(text,&used,NULL,opponent,error))return 0;continue;}
   if(ch!='%'){fprintf(stderr,"UI_MULTI_FORMAT_FAILURE unit=%u index=%zu\n",(unsigned)ch,i);*error=ENOTSUP;return 0;}}
  if(used>=799){*error=EOVERFLOW;return 0;}text[used++]=ch;
 }
 text[used]=0;if(!wide20(s,"vs",text,used,0,error))return 0;
 if(category==5||category==6)show21(s,"screendata",0);
 if(category==2||category==3||category==5||category==6)show21(s,"screendata1",0);
 if(!key9(s,"obj1",event==4?"kT_HELPFirstToBottom":"kT_OVRCMNBeatOppMaxTrick",error))return 0;
 int time=event==4||event==0;
 if(!key9(s,"topScoreLabel",time?"kT_OVRCMNRecordTime":"kT_OVRCMNRecordScore",error))return 0;
 int32_t top;e=ssx3_game_services_hud_top_score(services,&top);if(e){fprintf(stderr,"UI_MULTI_TOP_SCORE_FAILURE error=%d category=%d event=%d course=%d\n",e,s->game->process->game_mode.selection.category,s->game->process->game_mode.selection.event,course);*error=e;return 0;}
 if(time){struct ssx3_game_configuration *configuration=NULL;
  if(!ssx3_game_services_configuration(services,&configuration,error))return 0;
  const char *value=NULL;e=ssx3_frontend_map_format_time(m,configuration,top,&value);if(e){*error=e;return 0;}
  return ascii9(s,"topScore",value,0,error);
 }
 char value[40];int n=snprintf(value,sizeof value,"%d",top);if(n<0||(size_t)n>=sizeof value){*error=EOVERFLOW;return 0;}
 return ascii9(s,"topScore",value,0,error);
}
static int transition21(struct screen9 *s,int requested,int *error)
{
 if(!(uint8_t)requested)return 1;
 int present=0,e=ssx3_game_services_kind_access(s->game->process->frontend->services,0,&present);
 if(e){*error=e;return 0;}
 int c=s->game->process->game_mode.selection.category;
 if(c==2||c==3){struct ssx3_ui_object *o=node9(s,"screendata");if(!o){*error=ENODATA;return 0;}
  o->position[0]=ssx3_native_original_add_f32(o->position[0],130.0f);
 }else if(c==5||c==6){const char *names[]={"vsGroup","objectives","topScoreGroup"};float delta[]={40.0f,67.0f,-48.0f};
  for(unsigned i=0;i<3;i++){struct ssx3_ui_object *o=node9(s,names[i]);if(!o){*error=ENODATA;return 0;}
   o->position[1]=ssx3_native_original_add_f32(o->position[1],delta[i]);}}
 return 1;
}

static int screen9_domain(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process)return 0;
 const struct ssx3_game_mode_selection *s=&g->process->game_mode.selection;
 return s->category>=1&&s->category<=3&&s->session>=0&&s->session<=2&&s->event>=1&&s->event<=3;
}
static int activate9_failure(struct screen9 *s,int *error,const char *leaf,int status)
{
 fprintf(stderr,"UI_PREEVENT_ACTIVATE_FAILURE kind=%u leaf=%s status=%d error=%d native=%d main=%d screens=%d viewport=%u hud=%u category=%d session=%d event=%d\n",s->kind,leaf,status,*error,s->base.engine?s->base.engine->native_error:0,s->main_screen!=NULL,s->base.first_screen!=NULL,s->viewport_resume,s->hud_inhibited,s->game->process->game_mode.selection.category,s->game->process->game_mode.selection.session,s->game->process->game_mode.selection.event);
 return 0;
}
static int result_header(struct screen9 *s,const char *node,int *error)
{
 struct ssx3_game_mode_process *m=&s->game->process->game_mode;
 int32_t course=m->selection.course,category=m->selection.category;
 if(course<0||course>=23||!m->map_catalog.course_name[course]){*error=ERANGE;return 0;}
 const char *key=category==0||category==5?"kT_cmnRaceCaps":category==1?"kT_cmnSlopeCaps":category==2?"kT_cmnBigAirCaps":category==3?"kT_cmnPipeCaps":NULL;
 const uint16_t *label=NULL;
 if(key&&(!ssx3_ui_locale_lookup(s->base.engine->locale,ssx3_ui_name_id(key),&label,error)||!label))return 0;
 uint16_t value[100];size_t n=0;const char *name=m->map_catalog.course_name[course];
 while(*name){if(n>=96){*error=EOVERFLOW;return 0;}value[n++]=(uint16_t)(int16_t)(int8_t)*name++;}
 value[n++]=' ';value[n++]='-';value[n++]=' ';
 if(category==6){if(n>96){*error=EOVERFLOW;return 0;}value[n++]='J';value[n++]='a';value[n++]='m';}
 else if(label)while(*label){if(n>=99){*error=EOVERFLOW;return 0;}value[n++]=*label++;}
 value[n]=0;struct ssx3_ui_text *text;if(!text9(s,node,&text,error))return 0;
 if(!s->base.engine->text_globals){*error=ENODATA;return 0;}
 text->text_key=0;return ssx3_ui_text_set_wide(text,value,n,&s->base.engine->text_globals->separator,error);
}
static int result_time(struct screen9 *s,const char *node,uint32_t ticks,int *error)
{
 struct ssx3_game_configuration *configuration=NULL;
 if(!ssx3_game_services_configuration(s->game->process->frontend->services,&configuration,error))return 0;
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ssx3_native_original_u32_f32(ticks),0x1.111112p-6f));
 int32_t seconds;memcpy(&seconds,&bits,4);const char *value=NULL;
 int e=ssx3_frontend_map_format_time(&s->game->process->game_mode,configuration,seconds,&value);
 if(e){*error=e;return 0;}return ascii9(s,node,value,0,error);
}
static int result_menu(struct screen9 *s,const uint32_t *commands,unsigned count,int final_round,int *error)
{
 static const char *const labels[9]={"kT_CMNContinue","kT_OVRCMNextHeat","kT_OVRCMNGoToMap","kT_OVRCMNNextevnt","kT_CMNContinue","kT_BTNRestart","kT_BTNReplay","kT_BTNRecords","kT_BTNQuit"};
 for(unsigned i=0;i<5;i++){char name[24];snprintf(name,sizeof name,"overlayOpt%u",i);
  struct ssx3_ui_object *node=node9(s,name);if(!node)continue;
  if(i>=count){ssx3_ui_object_set_visible(node,0);node->flags|=UINT32_C(0x20);continue;}
  uint32_t command=commands[i];if(command>=9||!labels[command]){*error=ERANGE;return 0;}
  node->command=command;
  if(!key9(s,name,i==0&&command==1&&final_round?"kT_OVRCMNFinalRound":labels[command],error))return 0;
 }
 return 1;
}
int ssx3_gameplay_final_standings_layout(const struct ssx3_game_mode_selection *selection,
 const struct ssx3_player_manager *players,struct ssx3_final_standings_layout *out)
{
 if(!selection||!out)return EINVAL;
 int category=selection->category,session=selection->session;
 if(category<0||category>6||session<0||session>2)return ERANGE;
 int count=players?players->player_count:0;
 if(category==0||session==2){
  if(!count)return ENODATA;
  if(count<0||count>6)return ERANGE;
 }
 if(category==0)out->rows=count;
 else if(category==5||category==6||session==2)out->rows=2;
 else out->rows=6;
 out->head_to_head=session==2&&count==2;
 return 0;
}
static int populate_result11(struct screen9 *s,int *error)
{
 struct ssx3_game_mode_process *m=&s->game->process->game_mode;
 struct ssx3_game_services_owner *services=s->game->process->frontend->services;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int present=0;for(unsigned kind=0;kind<3;kind++){int e=ssx3_game_services_kind_access(services,kind,&present);if(e||!present){*error=e?e:ENODATA;return 0;}}
 int e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e){*error=e;return 0;}
 int32_t current,round,elapsed;uint8_t a,b;e=ssx3_game_mode_hud_state(m,&current,&round,&a,&elapsed,&b);if(e){*error=e;return 0;}
 struct ssx3_final_standings_layout layout;
 e=ssx3_gameplay_final_standings_layout(&m->selection,s->game->players,&layout);if(e){*error=e;return 0;}
 int category=m->selection.category,session=m->selection.session;
 if((category!=0&&session==2)||category==5||category==6){struct ssx3_ui_object *node=node9(s,"screenData");
  if(node){ssx3_ui_object_set_visible(node,1);node->position[1]=200.0f;}}
 if(!result_header(s,"track_event",error))return 0;
 const char *title=session==2?"kT_OVRCMNMultiPlayResults":session==1?"kT_OVRCMNQuickPlayResults":category==5||category==6?"kT_TITLERivalChallenge":category!=0?"kT_OVRFinalResults":current==1?"kT_OVRQualifierResults":current==2?"kT_OVRSemiFinalResults":"kT_OVRFinalResults";
 if(!key9(s,"title",title,error)||!key9(s,"finalScoreTime",category==0||category==5?"kT_OVRCMNTime":"kT_OVRCMNScore",error))return 0;
 int32_t selected[2];if(!race_selected(s,0,&selected[0],error)||!race_selected(s,1,&selected[1],error))return 0;
 if(selected[0]<0||selected[0]>=6||(session==2&&(selected[1]<0||selected[1]>=6))){*error=ERANGE;return 0;}
 int dnf=0;
 for(int row=0;row<6;row++){char rider[24],value[24],rank[24];
  snprintf(rider,sizeof rider,"rider%d",row+1);snprintf(value,sizeof value,"timePoints%d",row+1);snprintf(rank,sizeof rank,"rank%d",row+1);
  if(row>=layout.rows){show9(s,rider,0);show9(s,value,0);show9(s,rank,0);continue;}
  int32_t slot=m->slots[row];if(slot<0||slot>=10){*error=ERANGE;return 0;}
  int selected_row=-1;for(unsigned i=0;i<(session==2?2u:1u);i++)if(row==m->ranks[selected[i]])selected_row=selected[i];
  int failed=selected_row>=0&&m->player_status[selected_row];
  const char *name=NULL;if(session==2&&selected_row>=0){if(!race_name(s,selected_row,&name,error))return 0;}
  else {int32_t character,variant;e=ssx3_game_mode_transition_assignment(m,(unsigned)slot,&character,&variant);if(e){*error=e;return 0;}name=ssx3_character_name(characters,character,variant);}
  if(!name){*error=ENODATA;return 0;}if(!ascii9(s,rider,name,0,error))return 0;
  if(failed){if(!ascii9(s,value,"DNF",0,error))return 0;dnf=1;}
  else if(category==0||category==5){if(!result_time(s,value,(uint32_t)m->results[slot],error))return 0;}
  else if(!score10(s,value,(uint32_t)m->results[slot],error))return 0;
 }
 uint32_t commands[5]={2,5,6,7,8};int place=m->ranks[selected[0]];
 const char *help=NULL;
 if(session==2){
  commands[0]=3;
  int tie=category!=0&&category!=5&&m->results[selected[0]]==m->results[selected[1]];
  if(layout.head_to_head&&!tie){
   const char *winner;if(!race_name(s,m->ranks[selected[0]]<m->ranks[selected[1]]?selected[0]:selected[1],&winner,error))return 0;
   const uint16_t *format=NULL;if(!ssx3_ui_locale_lookup(s->base.engine->locale,ssx3_ui_name_id("kT_OVRCMNCongratP1"),&format,error)||!format)return 0;
   uint16_t text[200];size_t n=0;
   for(size_t i=0;format[i];i++){if(format[i]=='%'&&(format[i+1]=='s'||format[i+1]=='S')){for(const char *q=winner;*q;q++){if(n>=199){*error=EOVERFLOW;return 0;}text[n++]=(uint16_t)(int16_t)(int8_t)*q;}++i;}
    else {if(n>=199){*error=EOVERFLOW;return 0;}text[n++]=format[i];}}
   text[n]=0;struct ssx3_ui_text *node;if(!text9(s,"helptext",&node,error))return 0;node->text_key=0;
   if(!ssx3_ui_text_set_wide(node,text,n,&s->base.engine->text_globals->separator,error))return 0;
  }else show9(s,"helptext",0);
 }else if(category==5||category==6)help=place==0?"kT_HELPCongratWonChal":"kT_OVRHELPSorryLose";
 else if(category==0&&current<3){
  if(place<3){commands[0]=1;help=current==1?"kT_OVRCongratGoToSemi":"kT_OVRRaceObjectives7";}
  else help=current==1?"kT_OVRCMNSorryGetThirdSemi":"kT_OVRCMNSorryGetThird";
 }else help=s->game->process->finishov_platinum?"kT_OVRCongratulationsPlatinum":place==0?"kT_OVRCongratulationsGold":place==1?"kT_OVRCongratulationsSilver":place==2?"kT_OVRCongratulationsBronze":"kT_OVRHELPSorryLose";
 if(help&&!key9(s,"helptext",help,error))return 0;
 if(session==1)commands[0]=3;
 if(dnf&&category!=1&&category!=2)commands[0]=2;
 show9(s,"gold",0);show9(s,"silver",0);show9(s,"bronze",0);
 int tie=session==2&&category!=0&&category!=5&&m->results[selected[0]]==m->results[selected[1]];
 int visible[2]={1,session==2};
 if(session!=2&&(category==5||category==6)&&place!=0)visible[0]=0;
 if(session==2&&(category==1||category==2||category==3||category==5||category==6)){
  if(place<m->ranks[selected[1]])visible[1]=0;else visible[0]=0;
 }
 if(tie)visible[0]=visible[1]=0;
 if(current==3||category==5||category==6){
  static const char *const medals[3]={"gold","silver","bronze"};
  for(unsigned i=0;i<2;i++)if(visible[i]){int displayed=m->ranks[selected[i]];
   if(displayed>=0&&displayed<3)show9(s,medals[displayed],1);
   if(i==0&&!session&&s->game->process->finishov_platinum){struct ssx3_ui_object *gold=node9(s,"gold");
    if(!gold||!gold->definition||gold->definition->node_kind!=1||!s->base.engine->textures){*error=ENODATA;return 0;}
    ssx3_ui_sprite_set_texture((struct ssx3_ui_sprite *)gold,s->base.engine->textures,ssx3_ui_name_id("platinum"));}
  }
 }
 int32_t first_phase=0,unused=0;e=ssx3_game_mode_results10_state(m,&unused,&first_phase);if(e){*error=e;return 0;}
 return result_menu(s,commands,5,first_phase==3,error);
}
static int populate_result22(struct screen9 *s,int *error)
{
 struct ssx3_native_game_process_context *p=s->game->process;
 struct ssx3_game_mode_process *m=&p->game_mode;int event=m->selection.event,present=0,e;
 if(event<6||event>11){*error=ENOTSUP;return 0;}
 for(unsigned i=0;i<2;i++){e=ssx3_game_services_kind_access(p->frontend->services,i,&present);if(e||!present){*error=e?e:ENODATA;return 0;}}
 int32_t selected;if(!race_selected(s,0,&selected,error)||selected<0||selected>=6){if(!*error)*error=ERANGE;return 0;}
 static const char *const names[]={"kT_EventPk1Race","kT_EventPk2Race","kT_EventAllPeakRace","kT_EventPk1Jam","kT_EventPk2Jam","kT_EventAllPeakJam"};
 if(!key9(s,"title1","kT_TITLERivalChallenge",error)||!key9(s,"title2",names[event-6],error))return 0;
 int32_t current,round,elapsed;uint8_t a,b;e=ssx3_game_mode_hud_state(m,&current,&round,&a,&elapsed,&b);
 if(e){*error=e;return 0;}
 if(!key9(s,"label_target_timescore",event<=8?"kT_OVRCMNTimeToBeatColon":"kT_OVRCMNScoreToBeatColon",error)||
    !key9(s,"label_timescore",event<=8?"kT_OVRCMNYourTimeColon":"kT_CMNYourScore",error))return 0;
 if(event<=8){
  struct ssx3_game_configuration *configuration=NULL;
  if(!ssx3_game_services_configuration(p->frontend->services,&configuration,error))return 0;
  uint32_t bits;memcpy(&bits,&elapsed,4);
  uint32_t seconds_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ssx3_native_original_u32_f32(bits),0x1.111112p-6f));
  int32_t seconds;memcpy(&seconds,&seconds_bits,4);const char *value=NULL;
  e=ssx3_frontend_map_format_time(m,configuration,seconds,&value);if(e){*error=e;return 0;}
  if(!ascii9(s,"target_timescore",value,0,error))return 0;
  if(m->player_status[0]){if(!ascii9(s,"timescore","DNF",0,error))return 0;}
  else {memcpy(&bits,&m->results[0],4);seconds_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ssx3_native_original_u32_f32(bits),0x1.111112p-6f));
   memcpy(&seconds,&seconds_bits,4);e=ssx3_frontend_map_format_time(m,configuration,seconds,&value);if(e){*error=e;return 0;}
   if(!ascii9(s,"timescore",value,0,error))return 0;}
 }else{
  if(!score10(s,"target_timescore",(uint32_t)round,error))return 0;
  if(m->player_status[0]){if(!ascii9(s,"timescore","DNF",0,error))return 0;}
  else if(!score10(s,"timescore",(uint32_t)m->results[0],error))return 0;
 }
 int rank=m->ranks[selected];const char *help=rank>=0&&rank<=3?"kT_HELPCongratWonChal":event<=8?"kT_HELPSorryBeatTime":"kT_HELPSorryBeatScore";
 if(!key9(s,"helptext",help,error))return 0;int failed=0;e=result10_status(m,selected,&failed);if(e){*error=e;return 0;}if(failed)show9(s,"helptext",0);
 static const uint32_t commands[3]={2,5,8};static const char *const labels[3]={"kT_OVRCMNGoToMap","kT_BTNRestart","kT_BTNQuit"};
 for(unsigned i=0;i<5;i++){char name[24];snprintf(name,sizeof name,"overlayOpt%u",i);struct ssx3_ui_object *node=node9(s,name);if(!node)continue;
  if(i<3){node->command=commands[i];if(!key9(s,name,labels[i],error))return 0;}
  else {ssx3_ui_object_set_visible(node,0);node->flags|=UINT32_C(0x20);}}
 return 1;
}
static int result_format(struct screen9 *s,const char *node,const char *key,const uint16_t *wide,const char *ascii,int indent,int *error)
{
 const uint16_t *format=NULL;if(!locale20(s,key,&format,error))return 0;
 uint16_t out[800];size_t n=0;if(indent&&!append20(out,&n,NULL,"      ",error))return 0;
 for(size_t i=0;format[i];i++){
  if(format[i]=='%'){
   uint16_t ch=format[++i];if(ch=='s'||ch=='S'){if(!append20(out,&n,wide,ascii,error))return 0;continue;}
   if(ch!='%'){*error=ENOTSUP;return 0;}
  }
  if(n>=799){*error=EOVERFLOW;return 0;}out[n++]=format[i];
 }
 out[n]=0;return wide20(s,node,out,n,0,error);
}
struct award_snapshot9 {struct screen9 *screen;struct ssx3_rider_award_results results;uint32_t amount;int32_t medal;int error;};
static void award_snapshot_source9(void *value)
{
 struct award_snapshot9 *call=value;struct ssx3_game_services_owner *services=call->screen->game->process->frontend->services;
 int present=0;call->error=ssx3_game_services_kind_access(services,13,&present);if(call->error)return;if(!present){call->error=ENODATA;return;}
 struct ssx3_mode_award_words *words=NULL;call->error=ssx3_game_services_award_words_borrow(services,&words);if(call->error)return;
 if(!words||!words->initialized){call->error=ENODATA;return;}
 call->amount=words->amount;call->medal=words->medal;call->results=call->screen->game->process->rider_awards;
}
static int award_money9(struct screen9 *s,char out[32],int *error)
{
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(s->game->process->frontend->services,&config,error))return 0;
 unsigned language=(config->current.flags>>22)&7u;char separator=language==0?',':language==2?'.':' ';int prefix=language!=1&&language!=3;
 int32_t value;memcpy(&value,&s->award_money,4);uint32_t magnitude=value<0?0u-(uint32_t)value:(uint32_t)value;int32_t signed_magnitude;memcpy(&signed_magnitude,&magnitude,4);
 char raw[16];snprintf(raw,sizeof raw,"%d",signed_magnitude);size_t n=0,length=strlen(raw);
 if(prefix){out[n++]='$';out[n++]=' ';}if(value<0)out[n++]='-';
 for(size_t i=0;i<length;i++){if(i&&(length-i)%3==0)out[n++]=separator;out[n++]=raw[i];}
 if(!prefix){out[n++]=' ';out[n++]='$';}out[n]=0;return 1;
}
static int award_row9(struct screen9 *s,const char *node,size_t index,int *error)
{
 if(index>=s->award_count)return ascii9(s,node,"",0,error);
 const struct ssx3_gameplay_award_row *row=&s->award_rows[index];
 if(row->reward<0){char money[32];if(!award_money9(s,money,error))return 0;return result_format(s,node,"kT_CMNCashEarnedNum",NULL,money,0,error);}
 if(row->kind<0){
  static const char *const headers[32]={"kT_REWMtnConquer","kT_REWAllEvents","kT_REWPeak1Comp","kT_REWPeak2Comp","kT_REWPeak3Comp","kT_REWRaceGoalPK1","kT_REWRaceGoalPK1","kT_REWRaceGoalPK1","kT_REWFSGoalPk3","kT_REWFSGoalPk3","kT_REWFSGoalPk3","kT_REWExploreGoalPk1","kT_REWExploreGoalPk1","kT_REWExploreGoalPk1","kT_REWEarningsGoalPk1","kT_REWEarningsGoalPk1","kT_REWEarningsGoalPk1","kT_REWGoldEarned","kT_REWGoldEarned","kT_REWGoldEarned","kT_REWHapinessRace","kT_REWRuthlessRace","kT_REWThroneRace","kT_REWHapinessFS","kT_REWRuthlessFS","kT_REWThroneFS","kT_REWPeak1Race","kT_REWPeak2Race","kT_REWPeak3Race","kT_REWPeak1FS","kT_REWPeak2FS","kT_REWPeak3FS"};
  if(row->reward>=32){*error=ERANGE;return 0;}
  const uint16_t *label=NULL;const char *key=row->reward>=17&&row->reward<=19&&s->award_medal==0?"kT_REWPlatEarned":headers[row->reward];
  if(!locale20(s,key,&label,error))return 0;size_t n=0;while(label[n])++n;return wide20(s,node,label,n,0,error);
 }
 const char *name=NULL;int board=0;
 if(row->kind==9){int e=ssx3_game_services_award_equipment(s->game->process->frontend->services,(uint16_t)row->item,&name,&board);if(e){*error=e;return 0;}
  return result_format(s,node,board?"kT_REWBoardGraphic":"kT_REWAccessory",NULL,name,1,error);}
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(s->game->process->frontend->services,&characters,&data);if(e){*error=e;return 0;}
 if(row->kind>=9||row->item<0||(size_t)row->item>=characters->rewards.categories[row->kind].count){*error=ERANGE;return 0;}
 name=characters->rewards.categories[row->kind].items[row->item].text[0];if(!name){*error=ENODATA;return 0;}
 if(row->kind==2){const uint16_t *label=NULL;if(!locale20(s,name,&label,error))return 0;uint16_t out[800];size_t n=0;
  if(!append20(out,&n,NULL,"      ",error)||!append20(out,&n,label,NULL,error))return 0;return wide20(s,node,out,n,0,error);}
 static const char *const wrappers[9]={"kT_REWTrophy","kT_REWMedal",NULL,"kT_REWPoster","kT_REWTradeCard","kT_REWArt","kT_REWVideo","kT_REWToy","kT_REWCheatChar"};
 return result_format(s,node,wrappers[row->kind],NULL,name,1,error);
}
static int award_window9(struct screen9 *s,unsigned start,int *error)
{
 for(unsigned i=0;i<9;i++){char node[2]={(char)('0'+i),0};struct ssx3_ui_object *o=node9(s,node);if(!o)continue;
  if(!award_row9(s,node,(size_t)start+i,error))return 0;
  if(s->award_count<=9){static const float color[4]={1.0f,0x1.959596p-2f,0x1.717172p-1f,0x1.939394p-1f};memcpy(o->color,color,sizeof color);
   ssx3_ui_object_set_visible(o,1);o->flags|=UINT32_C(0x20);}
 }
 show9(s,"up",start!=0);show9(s,"down",(size_t)start+9<s->award_count);return 1;
}
static int populate_awards16(struct screen9 *s,int *error)
{
 struct award_snapshot9 call={.screen=s};
 if(!ssx3_renderer_source_call(s->game->process->frontend->renderer,award_snapshot_source9,&call,error))return 0;
 if(call.error){*error=call.error;return 0;}
 size_t count=0;int e=ssx3_gameplay_award_list_collect(&call.results,call.amount,NULL,0,&count);if(e){*error=e;return 0;}
 if(count>SIZE_MAX/sizeof *s->award_rows){*error=EOVERFLOW;return 0;}
 s->award_rows=calloc(count?count:1,sizeof *s->award_rows);if(!s->award_rows){*error=ENOMEM;return 0;}
 s->award_count=count;s->award_money=call.amount;s->award_medal=call.medal;
 e=ssx3_gameplay_award_list_collect(&call.results,call.amount,s->award_rows,count,&count);if(e){*error=e;return 0;}
 struct ssx3_ui_object *node=node9(s,"Menu0000");if(node){if(!node->definition||node->definition->node_kind!=3){*error=EINVAL;return 0;}
  struct ssx3_ui_menu *menu=(void *)node;node->flags&=~UINT32_C(0x80);if(s->award_count>menu->item_count)menu->selection_limit=(uint8_t)s->award_count;else menu->menu_flags|=8;}
 int event=s->game->process->game_mode.selection.event;
 if(event>=6&&event<=11){static const char *const keys[]={"kT_EventPk1Race","kT_EventPk2Race","kT_EventAllPeakRace","kT_EventPk1Jam","kT_EventPk2Jam","kT_EventAllPeakJam"};
  if(!key9(s,"title_rewardlisting",keys[event-6],error))return 0;
 }else if(!result_header(s,"title_rewardlisting",error))return 0;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(s->game->process->frontend->services,&characters,&data);if(e){*error=e;return 0;}
 int32_t selected;if(!race_selected(s,0,&selected,error)||selected<0||selected>=6){if(!*error)*error=ERANGE;return 0;}
 uint32_t slot=characters->active_selections[selected];if(slot>=6){*error=ERANGE;return 0;}
 const char *name=ssx3_character_name(characters,data->current_selections[slot].character,data->current_selections[slot].variant);
 if(!name){*error=ENODATA;return 0;}
 if(!result_format(s,"1text","kT_OVRCMNCongratUser",NULL,name,0,error))return 0;
 return award_window9(s,0,error);
}
static int populate_records15(struct screen9 *s,int *error)
{
 struct ssx3_game_mode_process *m=&s->game->process->game_mode;
 struct ssx3_game_services_owner *services=s->game->process->frontend->services;
 int present=0,e=ssx3_game_services_kind_access(services,0,&present);if(e||!present){*error=e?e:ENODATA;return 0;}
 e=ssx3_game_services_kind_access(services,8,&present);if(e||!present){*error=e?e:ENODATA;return 0;}
 int event=m->selection.event;
 if(event>=6&&event<=11){static const char *const keys[]={"kT_EventPk1Race","kT_EventPk2Race","kT_EventAllPeakRace","kT_EventPk1Jam","kT_EventPk2Jam","kT_EventAllPeakJam"};
  if(!key9(s,"track_xxx",keys[event-6],error))return 0;
 }else if(!result_header(s,"track_xxx",error))return 0;
 int time=m->selection.category==0||m->selection.category==5;
 show9(s,"time",time);show9(s,"points",!time);show9(s,"top5record",time);show9(s,"top5scores",!time);
 show9(s,"helptext01",time&&!s->records_browse);show9(s,"helptext02",!time&&!s->records_browse);
 show9(s,"ngca",1);show9(s,"xba",1);show9(s,"ps2x",1);
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e){*error=e;return 0;}
 struct ssx3_game_score_entry (*scores)[5]=NULL;e=ssx3_game_services_scores_borrow_marshaled(services,&scores);if(e){*error=e;return 0;}
 int32_t group;memcpy(&group,&characters->active_selections[16],4);if(group<0){*error=ERANGE;return 0;}
 struct ssx3_character_settings *raw=&characters->profiles[0][0];
 struct ssx3_character_score *mapped=ssx3_character_score_for_event(raw,group,event);
 if(mapped&&(mapped<raw->scores||mapped>=raw->scores+26)){*error=ERANGE;return 0;}
 struct ssx3_game_configuration *configuration=NULL;if(time&&!ssx3_game_services_configuration(services,&configuration,error))return 0;
 for(unsigned row=0;row<5;row++){const struct ssx3_game_score_entry *entry=mapped?&scores[mapped-raw->scores][row]:NULL;
  char name[24];snprintf(name,sizeof name,"name0%u",row+1);
  if(entry&&!memchr(entry->name,0,sizeof entry->name)){*error=ENODATA;return 0;}
  if(!ascii9(s,name,entry?entry->name:"",0,error))return 0;
  snprintf(name,sizeof name,"with0%u",row+1);const char *character=entry?ssx3_character_name(characters,entry->character,0):"";
  if(!character){*error=ERANGE;return 0;}if(!ascii9(s,name,character,0,error))return 0;
  snprintf(name,sizeof name,"time0%u",row+1);
  if(time){const char *value=NULL;e=ssx3_frontend_map_format_time(m,configuration,entry?entry->score:0,&value);if(e){*error=e;return 0;}
   if(!ascii9(s,name,value,0,error))return 0;
  }else if(!score10(s,name,entry?(uint32_t)entry->score:0,error))return 0;
 }
 struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;if(!audio){*error=ENODATA;return 0;}
 return ssx3_native_game_audio_submit_ui_event(audio,14,error);
}
static int activate_result10(struct screen9 *s,int *error)
{
 if(s->result10_activation_error){*error=s->result10_activation_error;return 0;}
 const float *initial=s->game->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;goto fail;}
 if(!s->result10_activation_stage){enum ssx3_ui_engine_status r=ssx3_ui_engine_open_screen(s->base.engine,&s->main_screen,&s->base,ssx3_ui_name_id(s->kind==11?"43final_standings":s->kind==15?"61toptimes":s->kind==16?"62reward_list":s->kind==22?"70peakchal_results":"42freestyle_standings"),initial);
  if(r!=SSX3_UI_ENGINE_OK){*error=s->base.engine->native_error?s->base.engine->native_error:r==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENODATA;goto fail;}
  if(ssx3_ui_event_enqueue(&s->main_screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto fail;}s->result10_activation_stage=1;}
 if(s->result10_activation_stage==1){struct ssx3_ui_screen *dark=NULL;
  enum ssx3_ui_engine_status r=ssx3_ui_engine_open_screen(s->base.engine,&dark,&s->base,ssx3_ui_name_id("OV_darkblue"),initial);
  if(r!=SSX3_UI_ENGINE_OK){*error=s->base.engine->native_error?s->base.engine->native_error:r==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENODATA;goto fail;}
  if(ssx3_ui_event_enqueue(&dark->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto fail;}s->result10_activation_stage=2;}
 if(s->result10_activation_stage==2){if(!initialize_overlay(s,error))goto fail;s->result10_activation_stage=3;}
 if(s->result10_activation_stage==3){if(!(s->kind==11?populate_result11(s,error):s->kind==15?populate_records15(s,error):s->kind==16?populate_awards16(s,error):s->kind==22?populate_result22(s,error):populate_result10(s,error)))goto fail;s->result10_activation_stage=4;}return 1;
fail:
 s->result10_activation_error=*error?*error:EIO;*error=s->result10_activation_error;return 0;
}
static int activate9(struct ssx3_ui_context *base,int *error)
{
 struct screen9 *s=(struct screen9 *)base;
 if(!s->game||!s->game->process||!s->game->process->frontend){*error=ENODATA;return 0;}
 if(s->kind==10||s->kind==11||s->kind==15||s->kind==16||s->kind==22)return activate_result10(s,error);
 if(s->kind==9&&!screen9_domain(s->game)){*error=ENOTSUP;return 0;}
 const float *initial=s->game->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;return 0;}
 enum ssx3_ui_engine_status r=ssx3_ui_engine_open_screen(base->engine,&s->main_screen,base,
  ssx3_ui_name_id(s->kind==8?"40race_pre":s->kind==20?"68rival_pre":s->kind==21?"50multifs_pre":s->kind==10?"42freestyle_standings":"41freestyle_pre"),initial);
 if(r!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:r==SSX3_UI_ENGINE_NOMEM?ENOMEM:r==SSX3_UI_ENGINE_NOT_FOUND?ENODATA:ENOTSUP;return activate9_failure(s,error,"open_main",r);}
 if(ssx3_ui_event_enqueue(&s->main_screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 struct ssx3_ui_screen *dark=NULL;
 r=ssx3_ui_engine_open_screen(base->engine,&dark,base,ssx3_ui_name_id("OV_darkblue"),initial);
 if(r!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:r==SSX3_UI_ENGINE_NOMEM?ENOMEM:r==SSX3_UI_ENGINE_NOT_FOUND?ENODATA:ENOTSUP;return activate9_failure(s,error,"open_dark",r);}
 if(ssx3_ui_event_enqueue(&dark->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 if(!initialize_overlay(s,error))return activate9_failure(s,error,"overlay",0);
 if(s->kind==8)return populate_race(s,error);
 if(s->kind==21){if(!populate_multi21(s,error))return activate9_failure(s,error,"populate21",0);return 1;}
 if(s->kind==20){
  struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;
  if(!audio){*error=ENODATA;return 0;}
  return ssx3_native_game_audio_submit_ui_event(audio,14,error);
 }
 if(!populate_header(s,error))return 0;
 if(!populate_rows(s,error))return 0;
 *error=0;return 1;
}
/* C66A0 is notified by the real menu selection, never by construction. */
static int menu_notify9(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t event,int *error)
{
 struct screen9 *s=(struct screen9 *)base;*error=0;
 if(item&&s->kind==15&&(event==5||(event==6&&s->records_browse))){
  if(!s->records_committed){
   s->records_committed=1;s->result10_command=event==6?0:item->command;
   s->game->process->hud.screen_selection=1;
  }
  return 1;
 }
 if(item&&event==5){
  if(s->kind==16){if(!s->records_committed){int e=ssx3_game_services_award_initialize(s->game->process->frontend->services,s->game->process);if(e){*error=e;return 0;}s->records_committed=1;s->game->process->hud.screen_selection=1;}return 1;}
  if(s->kind==10||s->kind==11||s->kind==22){s->result10_command=item->command;s->game->process->hud.screen_selection=1;return 1;}
  if(s->kind==20){
   if(!s->continue_stage){s->game->process->hud.screen_selection=3;s->continue_stage=1;}
   if(s->continue_stage==1){int e=ssx3_gameplay_state_signal_current_ready(s->game);if(e){*error=e;return 0;}s->continue_stage=2;}
   if(s->continue_stage==2){if(!mode_start20(s,0,error))return 0;s->continue_stage=3;}
   if(s->continue_stage==3){if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}s->continue_stage=4;}
   return 1;
  }
  s->game->process->hud.screen_selection=1;
 }
 return 1;
}
static int defer_menu20(struct ssx3_ui_context *base,struct ssx3_ui_menu *menu,struct ssx3_ui_object *item,unsigned action,int *error)
{
 struct screen9 *s=(void *)base;
 if(s->kind!=20||action!=0||s->continue_stage!=2||!s->mode_sound||!s->mode_start.pending||s->mode_start.error||s->mode_start.cleanup_error||
    base->input_pending||s->pending_menu||!menu||!menu->selected||!item)return 0;
 s->pending_menu=menu;s->pending_item=item;s->pending_selected=menu->selected;s->pending_action=action;
 s->pending_index=menu->selected_index;s->pending_window=menu->window_start;base->input_pending=1;*error=0;return 1;
}
static int resume_menu20(struct ssx3_ui_context *base,int *complete,int *error)
{
 struct screen9 *s=(void *)base;*complete=0;*error=0;
 if(!s->pending_menu){if(s->continue_stage!=4){*error=EINVAL;return 0;}*complete=1;return 1;}
 if(s->kind!=20||s->pending_menu->selected!=s->pending_selected||s->pending_menu->selected_index!=s->pending_index||
    s->pending_menu->window_start!=s->pending_window||s->pending_index<s->pending_window){*error=EBUSY;return 0;}
 struct ssx3_ui_object *item=s->pending_menu->group.first;
 for(unsigned n=s->pending_index-s->pending_window;n&&item;n--)item=item->next;
 if(item!=s->pending_item){*error=EBUSY;return 0;}
 if(!ssx3_ui_menu_action(s->pending_menu,s->pending_action,error)){
  if(*error==EBUSY&&s->continue_stage==2&&s->mode_sound&&s->mode_start.pending&&!s->mode_start.error&&!s->mode_start.cleanup_error){*error=0;return 1;}
  return 0;
 }
 s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;*complete=1;return 1;
}
static int configure9(struct ssx3_ui_context *base,struct ssx3_ui_object *item,int *error)
{
 struct screen9 *s=(void *)base;*error=0;if(s->kind!=15||!item)return 1;
 if(item->identifier==ssx3_ui_name_id("continue")){
  item->command=0;if(!item->definition||item->definition->node_kind!=7){*error=EINVAL;return 0;}
  ((struct ssx3_ui_text *)item)->text_key=ssx3_ui_name_id(s->records_browse?"kT_OVRCMNReturn":"kT_CMNContinue");item->flags&=~UINT32_C(4);return 1;
 }
 if(item->identifier==ssx3_ui_name_id("saverecords"))item->command=1;
 return 1;
}
static int query9(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{
 (void)item;if(!answer||!error)return 0;*error=0;struct screen9 *s=(void *)base;
 if(s->kind==16){
  if(code==4){if(!award_window9(s,index,error))return 0;*answer=1;return 1;}
  *answer=(code==2||code==3)?(s->award_count<=9?0:0x101):(code==7||code==8||code==9)?0:0x101;return 1;
 }
 if(s->kind==15&&s->records_browse&&code==7){*answer=1;return 1;}
 *answer=code==6?0x101u:0u;return 1;
}
static int pulse9(struct screen9 *s,const char *name,int *error)
{
 if(!node9(s,name))return 1;
 enum ssx3_ui_bind_result r=ssx3_ui_graph_bind_animation(&s->main_screen->graph,ssx3_ui_name_id(name),ssx3_ui_name_id("@TextPulseWhiteOrange"),3,0);
 if(r==SSX3_UI_BIND_OK||r==SSX3_UI_BIND_NOT_FOUND)return 1;*error=r==SSX3_UI_BIND_NOMEM?ENOMEM:EINVAL;return 0;
}
static int apply_race(struct screen9 *s,int requested,int *error)
{
 (void)requested;*error=0;
 if(s->base.first_screen&&!ssx3_ui_screen_set_active(s->base.first_screen,1,error))return 0;
 struct ssx3_game_services_owner *services=s->game->process->frontend->services;
 int present=0,e=ssx3_game_services_kind_access(services,1,&present);if(e||!present){*error=e?e:ENODATA;return 0;}
 e=ssx3_game_services_kind_access(services,0,&present);if(e||!present){*error=e?e:ENODATA;return 0;}
 unsigned count=s->game->process->game_mode.selection.session==2?2u:1u;
 for(unsigned i=0;i<count;i++){
  int32_t selected;if(!race_selected(s,i,&selected,error))return 0;
  char node[32];snprintf(node,sizeof node,"rider%d",selected+1);
  if(!pulse9(s,node,error))return 0;
 }
 return 1;
}
static int apply9(struct ssx3_ui_context *base,int requested,int *error)
{
 (void)requested;struct screen9 *s=(struct screen9 *)base;*error=0;
 if(s->kind==10){if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;
  int32_t selected;if(!race_selected(s,0,&selected,error)||selected<0||selected>=6){if(!*error)*error=ERANGE;return 0;}
  int32_t rank=s->game->process->game_mode.ranks[selected]+1;if(rank>6)rank=6;if(rank<1){*error=ERANGE;return 0;}
  int32_t current,round,elapsed;uint8_t a,b;int e=ssx3_game_mode_hud_state(&s->game->process->game_mode,&current,&round,&a,&elapsed,&b);if(e){*error=e;return 0;}
  char name[24];snprintf(name,sizeof name,"rider_%d",rank);if(!pulse9(s,name,error))return 0;
  snprintf(name,sizeof name,"run_%d.%d",current,rank);if(!pulse9(s,name,error))return 0;
  struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;if(!audio){*error=ENODATA;return 0;}
  return ssx3_native_game_audio_submit_ui_event(audio,14,error);}
 if(s->kind==16){if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;return award_window9(s,0,error);}
 if(s->kind==11||s->kind==15||s->kind==22){
  if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;
  struct ssx3_game_mode_process *m=&s->game->process->game_mode;
  if(s->kind==11){unsigned count=m->selection.session==2?2u:1u;
   if(m->selection.session==2&&(m->selection.category==1||m->selection.category==2||m->selection.category==3||m->selection.category==5||m->selection.category==6))count=0;
   for(unsigned i=0;i<count;i++){int32_t selected;if(!race_selected(s,i,&selected,error)||selected<0||selected>=6){if(!*error)*error=ERANGE;return 0;}
    char name[24];snprintf(name,sizeof name,"rider%d",m->ranks[selected]+1);if(!pulse9(s,name,error))return 0;
    snprintf(name,sizeof name,"timePoints%d",m->ranks[selected]+1);if(!pulse9(s,name,error))return 0;}
  }else if(s->kind==15){
   struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
   int e=ssx3_game_services_player_state_borrow_marshaled(s->game->process->frontend->services,&characters,&data);if(e){*error=e;return 0;}
   for(unsigned i=0;i<(m->selection.session==2?2u:1u);i++){int rank=data->results.leaderboard_rank[i];if(rank<0)continue;if(rank>=5){*error=ERANGE;return 0;}
    static const char *const formats[]={"0%d","name0%d","with0%d","time0%d"};
    for(unsigned j=0;j<4;j++){char name[24];snprintf(name,sizeof name,formats[j],rank+1);if(!pulse9(s,name,error))return 0;}}
   return 1;
  }
  struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;if(!audio){*error=ENODATA;return 0;}
  return ssx3_native_game_audio_submit_ui_event(audio,14,error);
 }
 if(s->kind==8)return apply_race(s,requested,error);
 if(s->kind==20)return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);
 if(s->kind==21){if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;
  struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;if(!audio){*error=ENODATA;return 0;}
  return ssx3_native_game_audio_submit_ui_event(audio,14,error);}
 if(!screen9_domain(s->game)){*error=ENOTSUP;return 0;}
 if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;
 int32_t state,round,elapsed;uint8_t a,b;int e=ssx3_game_mode_hud_state(&s->game->process->game_mode,&state,&round,&a,&elapsed,&b);
 if(e){*error=e;return 0;}
 if(!pulse9(s,"p0rider",error)||!pulse9(s,state==2?"p0dashes":"p0run1",error))return 0;
 if(s->game->process->game_mode.selection.session==2&&
    (!pulse9(s,"p1rider",error)||!pulse9(s,"p1dashes",error)))return 0;
 struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;
 if(!audio){*error=ENODATA;return 0;}
 if(!ssx3_native_game_audio_submit_ui_event(audio,14,error))return 0;
 return career_speech9(audio,error);
}
static int transition9(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{struct screen9 *s=(void *)base;*complete=0;*error=0;
 if(s->kind==20&&(uint8_t)requested)return populate_rival(s,error);
 if(s->kind==21)return transition21(s,requested,error);return 1;}
static int poll9(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;*complete=0;*error=0;return 1;}
static void deactivate9(struct ssx3_ui_context *base,int requested){(void)base;(void)requested;}
static int deactivate_operation9(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{
 struct screen9 *s=(struct screen9 *)base;(void)requested;*error=0;*complete=0;
 if(s->kind!=21){deactivate9(base,requested);*complete=1;return 1;}
 struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;
 if(!audio||!audio->source_renderer||!audio->owner){*error=ENODATA;return 0;}
 if(s->mode_sound&&s->mode_sound!=audio->owner){*error=EBUSY;return 0;}
 s->mode_sound=audio->owner;struct mode_start20 call={.screen=s};
 if(!ssx3_renderer_source_call(audio->source_renderer,mode_start_source20,&call,error))return 0;
 if(call.complete)s->mode_sound=NULL;
 if(call.error){if(call.error==EBUSY&&s->mode_start.pending&&!s->mode_start.error&&!s->mode_start.cleanup_error)return 1;
  *error=call.error;return 0;}
 if(!call.complete){if(s->mode_start.pending&&!s->mode_start.error&&!s->mode_start.cleanup_error)return 1;*error=EIO;return 0;}
 *complete=1;return 1;
}
static int close_screens9(struct ssx3_ui_context *base,int *error)
{
 struct screen9 *s=(struct screen9 *)base;*error=0;
 if(base->input_pending){*error=EBUSY;return 0;}
 if(s->result_child){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_gameplay_replay_save_retire_continue(s->game,s->result_child,&child);
  if(child.operation_error&&!s->retirement.operation_error)s->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){*error=e?e:EBUSY;return 0;}s->result_child=NULL;}
 if(s->mode_sound&&!mode_start20(s,1,error))return 0;
 if(s->viewport_resume){int e=ssx3_native_gameplay_viewport_enable(s->game);if(e){*error=e;return 0;}s->viewport_resume=0;}
 struct ssx3_ui_context *hud=ssx3_ui_context_find_identity(base->engine,(int32_t)ssx3_ui_name_id("hud"));
 if(s->hud_inhibited){if(!hud||!hud->ops||!hud->ops->context_event){*error=ENODATA;return 0;}
  int32_t result=0;if(!hud->ops->context_event(hud,4,0,&result,error))return 0;s->hud_inhibited=0;}
 ssx3_ui_context_close_screens(base);s->main_screen=NULL;free(s->award_rows);s->award_rows=NULL;s->award_count=0;s->result10_activation_stage=0;s->records_committed=0;s->result10_command=0;s->result10_stop_done=0;return 1;
}
/* C78F0 -> CB5C0(1), then the actual 1A8250 controller dispatch. */
int ssx3_gameplay_controller_request(struct ssx3_native_gameplay_state *g,int force,int *requested)
{
 if(!g||!g->process||!g->script_channels||!requested)return EINVAL;
 *requested=0;int ready=0,e=ssx3_script_course_input_ready(g->script_channels,&ready);if(e)return e;
 if(!ready&&!force)return 0;
 if(!g->process->frontend||!g->process->frontend->services||!g->process->frontend->actions||!g->replay||!g->players)return ENODATA;
 struct ssx3_native_first_state_process *f=g->process->frontend;int present=0;
 e=ssx3_game_services_kind_access(f->services,1,&present);if(e)return e;if(!present)return ENODATA;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(f->services,&characters,&data);if(e)return e;
 int32_t count=g->players->human_count;if(count<0||count>2)return ERANGE;
 uint32_t mask=0;int32_t pressed=-1;
 if(g->replay->input_gate_601){
  int32_t id;memcpy(&id,&g->replay->reset_24,4);if(id<0||id>=4)return ERANGE;
  struct ssx3_native_ui_controller *c=f->actions->controller_slots[id];
  if(!c||!ssx3_native_controller_has_handle(c->device))mask=UINT32_C(1)<<(unsigned)id;
  else if(!ssx3_native_movie_active_count()){
   int active=0;if(!c->actions||!c->controls||!ssx3_native_action_test(c->actions,c->controls,0x3c,&active))return EIO;
   if(active)pressed=id;
  }
 }else for(int32_t i=0;i<count;i++){
  struct ssx3_player *p=g->players->humans[i];if(!p)return ENODATA;
  if(!p->animation_events_enabled)continue;
  uint32_t slot=characters->active_selections[i];if(slot>=6)return ERANGE;
  int32_t id=data->current_selections[slot].identity;if(id<0||id>=4)return ERANGE;
  struct ssx3_native_ui_controller *c=f->actions->controller_slots[id];
  if(!c||!ssx3_native_controller_has_handle(c->device)){mask|=UINT32_C(1)<<(unsigned)id;continue;}
  if(pressed<0&&!ssx3_native_movie_active_count()){
   int active=0;if(!c->actions||!c->controls||!ssx3_native_action_test(c->actions,c->controls,0x3c,&active))return EIO;
   if(active)pressed=id;
  }
 }
 memcpy(&g->state_service.state_block_214,&mask,4);
 if(mask){
  if(pressed<0){pressed=0;
   for(int32_t i=0;i<count;i++){
    struct ssx3_player *p=g->players->humans[i];if(!p)return ENODATA;
    if(!p->animation_events_enabled)continue;
    uint32_t slot=characters->active_selections[i];if(slot>=6)return ERANGE;
    int32_t id=data->current_selections[slot].identity;if(id<0||id>=4)return ERANGE;
    struct ssx3_native_ui_controller *c=f->actions->controller_slots[id];
    if(c&&ssx3_native_controller_has_handle(c->device)){pressed=id;break;}
   }
  }
  g->state_service.state_controller_218=pressed;*requested=1;return 0;
 }
 if(pressed<0)return 0;
 e=ssx3_game_services_kind_access(f->services,7,&present);if(e)return e;if(!present)return ENODATA;
 if(!g->process->game_mode.replay_active){
  int32_t pending=g->state_service.pending,current=g->state_service.current;
  if(pending==1||pending==5||pending==10||pending==14||current==1||current==5||current==10||current==14)return 0;
 }
 g->state_service.state_controller_218=pressed;*requested=1;return 0;
}
static int input9(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct screen9 *s=(struct screen9 *)base;int requested=0;
 if(!input){base->engine->native_error=EINVAL;return 0;}
 int e=ssx3_gameplay_controller_request(s->game,1,&requested);
 if(e){base->engine->native_error=e;return 0;}
 if(s->game->state_service.state_block_214)return 1;
 return ssx3_native_ui_input_fe_update(input,base);
}
/* C7890 draws the real screens, then C7470 using this context engine’s
 * fefont and the game process locale/renderer owners. */
static void draw9(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct screen9 *s=(struct screen9 *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 if(!ssx3_renderer_has_error(renderer)&&s->game->state_service.state_block_214){int error=0;
  if(!ssx3_native_ui_controller_overlay_draw_engine(s->game->process,base->engine,renderer,banks,
       (uint32_t)s->game->state_service.state_block_214,&error)){
   if(!base->engine->native_error)base->engine->native_error=error?error:EIO;
   if(!renderer->native_error)renderer->native_error=error?error:EIO;
  }
 }
}
static int command9(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t command)
{(void)base;(void)screen;(void)command;return 0;} /* 735B0 */
int ssx3_gameplay_context_pause_allowed(struct ssx3_ui_context *context,int *allowed,int *error)
{if(!context||!allowed||!error)return 0;*error=0;*allowed=context->pause_allowed_49!=0;return 1;}
static int input_result10(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *consumed,int *error)
{
 struct screen9 *s=(void *)base;*consumed=0;*error=0;if(s->kind!=10&&s->kind!=11)return 1;
 struct ssx3_ui_object *node=node9(s,"overlayMenu");if(!node)return 1;
 if(!node->definition||node->definition->node_kind!=3||!input||!s->game->replay){*error=EINVAL;return 0;}
 if(((struct ssx3_ui_menu *)node)->selected_index==2)s->game->replay->reset_24=input->selected_index;return 1;
}
static const struct ssx3_ui_context_ops screen9_ops={
 .pause_allowed=ssx3_gameplay_context_pause_allowed,.pre_screen_input=input_result10,
 .activate=activate9,.transition=transition9,.apply_activation=apply9,.poll_deactivation=poll9,
 .deactivate=deactivate9,.deactivate_operation=deactivate_operation9,.close_screens=close_screens9,.update_input=input9,
 .defer_menu_action=defer_menu20,.resume_menu_action=resume_menu20,
 .menu_query=query9,.configure_node=configure9,.menu_notify=menu_notify9,.handle_command=command9,.draw=draw9
};
static int register_preevent(struct ssx3_native_gameplay_state *g,unsigned kind,struct ssx3_ui_context **created)
{
 if(!g||!g->ui||!created)return EINVAL;
 *created=NULL;
 int e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;
 struct screen9 *s=calloc(1,sizeof *s);if(!s){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
 ssx3_fe_ui_context_construct((struct ssx3_fe_ui_context *)&s->base,g->ui);
 s->game=g;s->kind=kind;s->base.ops=&screen9_ops; /* Source +0C identity remains zero. */
 s->base.allocation_owner=&s->allocation;s->base.destroy_allocation=destroy_screen9;
 /* C55F7 clears bits 9..13 and sets bit8, then 1AB280 publishes. */
 s->base.state_flags=(uint16_t)((s->base.state_flags&0xc1ffu)|0x100u);
 enum ssx3_ui_engine_status r=ssx3_ui_engine_register_ordinary(g->ui,&s->base,0,0);
 if(r!=SSX3_UI_ENGINE_OK){ssx3_native_gameplay_viewport_release_child(g);free(s);return EINVAL;}
 *created=&s->base;return 0;
}
int ssx3_gameplay_screen10_is_context(const struct ssx3_native_gameplay_state *g,const struct ssx3_ui_context *context)
{return g&&context&&context->ops==&screen9_ops&&((const struct screen9 *)context)->game==g&&((const struct screen9 *)context)->kind==10;}
int ssx3_gameplay_screen10_register_context(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **created)
{return register_preevent(g,10,created);}
int ssx3_gameplay_results_kind(struct ssx3_native_gameplay_state *g,int records,int awards,unsigned *out)
{
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->services||!out)return EINVAL;
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 if(records){struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
  int e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
  if(data->results.leaderboard_rank[0]>=0||data->results.leaderboard_rank[1]>=0){*out=15;return 0;}}
 if(awards){struct ssx3_mode_award_words *award=NULL;int e=ssx3_game_services_award_words_borrow_marshaled(services,&award);if(e)return e;
  if(!award||!award->initialized)return ENODATA;
  int total=0;for(unsigned i=0;i<32;i++)for(unsigned j=0;j<10;j++)total+=(int8_t)g->process->rider_awards.counts[i][j];
  if(total>0||award->amount){*out=16;return 0;}}
 struct ssx3_game_mode_process *m=&g->process->game_mode;int32_t current,round,elapsed;uint8_t a,b;
 int e=ssx3_game_mode_hud_state(m,&current,&round,&a,&elapsed,&b);if(e)return e;
 int event=m->selection.event;
 *out=event>=6&&event<=11?22:event==0||event==4||event==5||current==3?11:10;return 0;
}
int ssx3_gameplay_results_register_context(struct ssx3_native_gameplay_state *g,unsigned kind,struct ssx3_ui_context **created)
{
 if(kind!=10&&kind!=11&&kind!=15&&kind!=16&&kind!=22)return EINVAL;
 return register_preevent(g,kind,created);
}
int ssx3_gameplay_screen8_register_context(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **created)
{return register_preevent(g,8,created);}
int ssx3_gameplay_screen21_register_context(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **created)
{return register_preevent(g,21,created);}
int ssx3_gameplay_screen20_register_context(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **created)
{return register_preevent(g,20,created);}
int ssx3_gameplay_screen9_register_context(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **created)
{return register_preevent(g,9,created);}
int ssx3_gameplay_screen9_register(struct ssx3_native_gameplay_state *g)
{struct ssx3_ui_context *created=NULL;return ssx3_gameplay_screen9_register_context(g,&created);}
static void screen9_retirement_join(struct screen9 *s,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!s->retirement.operation_error)s->retirement.operation_error=child->operation_error;
 if(child->cleanup_error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=child->cleanup_error;
}
int ssx3_gameplay_screen9_retire_context_continue(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *c,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->ui)return EINVAL;
 if(!c){out->completed=1;return 0;}if(c->ops!=&screen9_ops||((struct screen9 *)c)->game!=g)return EINVAL;
 struct screen9 *s=(void *)c;
 if(!s->retiring){s->retiring=1;s->retirement.operation_error=s->result10_stop_error?s->result10_stop_error:s->result10_activation_error;}
 *out=s->retirement;
 if(s->result10_stop_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_stop_abort_continue(g->replay,g,s,&child);
  screen9_retirement_join(s,&child);*out=s->retirement;if(!child.completed)return e?e:EBUSY;s->result10_stop_pending=s->result10_stop_retained=0;}
 if(s->result10_begin_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_timeline_begin_abort_continue(g->replay,g,s,&child);
  screen9_retirement_join(s,&child);*out=s->retirement;if(!child.completed)return e?e:EBUSY;s->result10_begin_retained=s->result10_begin_pending=0;}
 s->result10_replay_stage=0;
 if(s->mode_sound){struct ssx3_native_game_audio *audio=g->process->frontend->audio;if(!audio||!audio->source_renderer||audio->owner!=s->mode_sound)return ENODATA;
  struct mode_start20 call={.screen=s,.abort=1};int error=0;
  if(!ssx3_renderer_source_call(audio->source_renderer,mode_start_source20,&call,&error))return error?error:EIO;
  screen9_retirement_join(s,&call.outcome);*out=s->retirement;if(!call.complete){out->pending=call.outcome.pending&&!out->operation_error&&!out->cleanup_error;return call.error?call.error:EBUSY;}s->mode_sound=NULL;}
 if(c->input_pending){if(g->ui->pending_primary!=c)return EINVAL;s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;c->input_pending=0;g->ui->pending_primary=NULL;}
 if(c->retirement_deactivate_pending){if(g->ui->pending_primary!=c)return EINVAL;c->retirement_deactivate_pending=0;g->ui->pending_primary=NULL;}
 if(s->viewport_resume||s->hud_inhibited||s->result_child||s->award_rows||c->first_screen){int error=0;if(!close_screens9(c,&error)){if(error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=error;*out=s->retirement;return error?error:EBUSY;}}
 struct ssx3_sound_cancel_outcome result=s->retirement;
 if(!ssx3_ui_context_retire(c)){*out=s->retirement;return out->cleanup_error?out->cleanup_error:EBUSY;}
 *out=result;out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_screen9_retire_context(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *target)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_screen9_retire_context_continue(g,target,&out);return out.operation_error?out.operation_error:e;}
int ssx3_gameplay_screen9_close_all(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->ui)return EINVAL;
 /* Other primary contexts may have their own lifecycle and cannot be freed
  * by this owner. Admit the entire list before removing any of its members. */
 for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)
  if(c->ops!=&screen9_ops&&!ssx3_gameplay_finishov_is_context(c)&&!ssx3_gameplay_challenge_ui_is_context(c)&&!ssx3_gameplay_message_center_is_context(c)&&!ssx3_gameplay_choice_is_context(c)&&!ssx3_gameplay_audio_menu_is_context(c)&&!ssx3_gameplay_pause_options_is_context(c)&&!ssx3_gameplay_profile_owns_context(g,c)&&!ssx3_gameplay_replay_ui_is_context(c)&&!ssx3_gameplay_replay_save_owns_context(g,c)&&!ssx3_gameplay_records_save_owns_context(g,c)&&!ssx3_gameplay_session_map_is_context(c)&&!ssx3_gameplay_world_map_is_context(c)&&
     !(c->parent&&ssx3_gameplay_message_center_is_context(c->parent)))return EBUSY;
 if(g->pause_profile){int e=ssx3_gameplay_profile_abort(g);if(e)return e;}
 struct ssx3_sound_cancel_outcome records_out={0};int records_error=ssx3_gameplay_records_save_abort_continue(g,&records_out);if(!records_out.completed)return records_error?records_error:EBUSY;if(records_out.operation_error||records_out.cleanup_error)return records_out.operation_error?records_out.operation_error:records_out.cleanup_error;
 int replay_error=ssx3_gameplay_replay_ui_abort(g);if(replay_error)return replay_error;
 int message_error=ssx3_gameplay_message_center_retire(g);if(message_error)return message_error;
 while(g->ui->first_primary_context){
  struct ssx3_ui_context *c=g->ui->first_primary_context;
  if(c->ops==&screen9_ops){int e=ssx3_gameplay_screen9_retire_context(g,c);if(e)return e;}
  else if(ssx3_gameplay_world_map_is_context(c)){struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_world_map_abort_continue(c,&out);if(e||!out.completed)return e?e:EBUSY;}
  else if(ssx3_gameplay_session_map_is_context(c)){struct ssx3_sound_cancel_outcome out={0};int e=ssx3_gameplay_session_map_abort_continue(c,&out);if(e||!out.completed)return e?e:EBUSY;}
  else if(ssx3_gameplay_finishov_is_context(c)){int e=ssx3_gameplay_finishov_retire_context(g,c);if(e)return e;}
  else if(ssx3_gameplay_choice_is_context(c)||ssx3_gameplay_audio_menu_is_context(c)||ssx3_gameplay_pause_options_is_context(c)||ssx3_gameplay_profile_is_context(c)){int e=ssx3_gameplay_pause_abort(g);if(e)return e;}
  else {int error=0;if(!c->ops||!c->ops->close_screens||!c->ops->close_screens(c,&error))return error?error:EBUSY;
   if(!ssx3_ui_context_retire(c))return EBUSY;}
 }
 return 0;
}

/* CBE60 -> C6460/C6220; caller invokes exactly once per actual game frame,
 * after real UI operations. The state-1 path advances only to 2; state-2
 * executes EF870 and the real current state's +0C write on a later call. */
static struct screen9 *result_replay_pending(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->ui)return NULL;
 for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)
  if(c->ops==&screen9_ops&&(((struct screen9 *)c)->kind==10||((struct screen9 *)c)->kind==11)&&((struct screen9 *)c)->result10_replay_stage)return (void *)c;
 return NULL;
}
int ssx3_gameplay_hud_ready_pending(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->ui||!g->replay)return 0;
 if(g->hud_stop.pending&&!g->hud_stop.error)return 1;
 for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next){
  if(c->ops!=&screen9_ops)continue;struct screen9 *s=(void *)c;if((s->kind!=10&&s->kind!=11&&s->kind!=22)||s->result10_stop_error)continue;
  if(s->result10_stop_pending)return 1;
  if(s->result10_begin_pending)return 1;
 }
 return 0;
}
int ssx3_gameplay_results_request_exit(struct ssx3_native_gameplay_state *g,struct ssx3_replay_timed_state **boundary)
{
 if(!g||!g->process||!g->replay||!g->replay->timed_position)return EINVAL;
 struct ssx3_native_replay *r=g->replay;
 if(!r->statistics_gate_60c||r->input_gate_601||!r->timed_return||!r->saved_frame)return ESTALE;
 int pending=r->timed_position->stop_requested;
 int e=ssx3_replay_timed_request_stop(g,boundary);if(e)return e;
 if(!pending)fprintf(stderr,"REPLAY_RESULTS_EXIT tick=%u step=%llu state=%d selection=%d\n",
  g->players->tick,(unsigned long long)g->schedule.committed,r->state,g->process->hud.screen_selection);
 return 0;
}
static int screen9_replay_stop(struct screen9 *s,int *consumed)
{
 struct ssx3_native_replay_stop_outcome result={0};int e=ssx3_native_replay_stop_continue(s->game->replay,s->game,s,&result);
 *consumed=result.consumed;s->result10_stop_pending=result.pending;s->result10_stop_retained=result.retained;
 return e?e:(!result.consumed?(result.pending?EBUSY:EIO):0);
}
static int result_replay_start(struct screen9 *s)
{
 struct ssx3_native_gameplay_state *g=s->game;int e=0;
 if(s->result10_stop_error)return s->result10_stop_error;
 if(!s->result10_replay_stage){g->process->hud.screen_selection=0;s->result10_replay_stage=1;}
 if(s->result10_replay_stage==1){int consumed=0;e=screen9_replay_stop(s,&consumed);
  if(consumed)s->result10_replay_stage=2;if(e||!consumed)goto failed;}
 if(s->result10_replay_stage==2){struct ssx3_ui_context *created=NULL;
  e=ssx3_gameplay_replay_ui_register(g,&created);if(e){s->result10_stop_error=e;goto failed;}
  if(!created||!created->registered){e=EIO;goto failed;}s->result10_replay_stage=3;}
 if(s->result10_replay_stage==3){e=ssx3_native_replay_timeline_begin_owned(g->replay,g,s,NULL,0,0,7);
  s->result10_begin_retained=ssx3_native_replay_timeline_begin_retained(g->replay,g,s);
  s->result10_begin_pending=ssx3_native_replay_timeline_begin_pending(g->replay,g,s);if(e)goto failed;
  s->result10_replay_stage=0;s->result10_command=0;s->result10_stop_done=0;return 0;}
 return EINVAL;
failed:
 if(!e)e=EBUSY;
 if((s->result10_replay_stage==1&&!s->result10_stop_pending)||
    (s->result10_replay_stage==3&&!s->result10_begin_pending)||
    (s->result10_replay_stage!=1&&s->result10_replay_stage!=3))s->result10_stop_error=e;
 return e;
}
static int hud_final_stop(struct ssx3_native_gameplay_state *g)
{
 if(g->hud_stop.error)return g->hud_stop.error;
 if(g->hud_stop.stage==1){struct ssx3_native_replay_stop_outcome result={0};
  int e=ssx3_native_replay_stop_continue(g->replay,g,&g->hud_stop,&result);
  g->hud_stop.pending=result.pending;g->hud_stop.retained=result.retained;
  if(result.consumed)g->hud_stop.stage=2;
  if(e){g->hud_stop.error=e;return e;}if(!result.consumed){if(result.pending)return EBUSY;return g->hud_stop.error=EIO;}
 }
 if(g->hud_stop.stage==2){int e=ssx3_gameplay_state_signal_current_ready(g);if(e)return g->hud_stop.error=e;g->hud_stop.stage=0;}
 return 0;
}
int ssx3_gameplay_hud_ready_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->ui||!g->replay){
  int owned=g->hud_stop.stage||g->hud_stop.pending||g->hud_stop.retained||g->hud_stop.aborting;
  if(g->state_two.hud_child&&g->state_two.hud_child->ops==&screen9_ops){struct screen9 *s=(void *)g->state_two.hud_child;
   if(s->result10_stop_retained||s->result10_begin_retained)owned=1;}
  if(g->ui)for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)if(c->ops==&screen9_ops){
   struct screen9 *s=(void *)c;if(s->result10_stop_retained||s->result10_begin_retained){owned=1;break;}}
  if(owned)return ENODATA;out->completed=1;return 0;
 }
 if(!g->hud_stop.aborting){g->hud_stop.aborting=1;g->hud_stop.retirement.operation_error=g->hud_stop.error;}
 if(g->hud_stop.retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_stop_abort_continue(g->replay,g,&g->hud_stop,&child);
  if(child.operation_error&&!g->hud_stop.retirement.operation_error)g->hud_stop.retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->hud_stop.retirement.cleanup_error)g->hud_stop.retirement.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=g->hud_stop.retirement;return e?e:EBUSY;}g->hud_stop.retained=g->hud_stop.pending=0;}
 for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next){
  if(c->ops!=&screen9_ops)continue;struct screen9 *s=(void *)c;if(s->kind!=10)continue;
  if(s->result10_stop_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_stop_abort_continue(g->replay,g,s,&child);
   screen9_retirement_join(s,&child);if(child.operation_error&&!g->hud_stop.retirement.operation_error)g->hud_stop.retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->hud_stop.retirement.cleanup_error)g->hud_stop.retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){*out=g->hud_stop.retirement;return e?e:EBUSY;}s->result10_stop_pending=s->result10_stop_retained=0;}
  if(s->result10_begin_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_timeline_begin_abort_continue(g->replay,g,s,&child);
   screen9_retirement_join(s,&child);if(child.operation_error&&!g->hud_stop.retirement.operation_error)g->hud_stop.retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!g->hud_stop.retirement.cleanup_error)g->hud_stop.retirement.cleanup_error=child.cleanup_error;
   if(!child.completed){*out=g->hud_stop.retirement;return e?e:EBUSY;}s->result10_begin_retained=s->result10_begin_pending=0;s->result10_replay_stage=0;}
 }
 *out=g->hud_stop.retirement;out->completed=1;memset(&g->hud_stop,0,sizeof g->hud_stop);return out->cleanup_error;
}
int ssx3_gameplay_hud_ready_tick(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->process||!g->ui||!g->replay)return EINVAL;
 if(g->hud_stop.aborting)return EBUSY;if(g->hud_stop.stage)return hud_final_stop(g);
 struct ssx3_hud_notice_process *p=&g->process->hud;
 struct screen9 *replay_pending=result_replay_pending(g);if(replay_pending)return result_replay_start(replay_pending);
 if(g->ui->pending_primary&&g->ui->pending_primary->input_pending)return 0;
 if(p->screen_selection==4){int e=ssx3_gameplay_state_request_deferred(g,14,2);if(!e)p->screen_selection=0;return e;}
 if(p->screen_selection==3){
  p->screen_selection=0;int e=ssx3_gameplay_pda_close(g);if(e)return e;
  return ssx3_native_ui_mark_primary_for_state(g->ui);
 }
 if(p->screen_selection==0)return 0;
 if(p->screen_selection!=1&&p->screen_selection!=2)return ENOTSUP;
 struct ssx3_ui_context *head=g->ui->first_primary_context;
 while(head&&!(head->state_flags&0x20u))head=head->next;
 if((!head||head->ops!=&screen9_ops)&&!(p->screen_selection==2&&!head&&g->process->game_mode.selection.category==4))return ENOTSUP;
 if(p->screen_selection==1&&head&&((struct screen9 *)head)->kind==16){
  unsigned kind=0;int e=ssx3_gameplay_results_kind(g,0,0,&kind);if(e)return e;
  struct ssx3_ui_context *created=NULL;e=ssx3_gameplay_results_register_context(g,kind,&created);if(!e)p->screen_selection=0;return e;
 }
 if(p->screen_selection==1&&head&&((struct screen9 *)head)->kind==15){
  struct screen9 *s=(void *)head;int e=0;
  if(s->result10_command==1){
   e=ssx3_gameplay_records_save_register(g,&s->result_child);
   if(!e)s->result_child=NULL;
  }else {unsigned kind=0;e=ssx3_gameplay_results_kind(g,0,1,&kind);if(e)return e;
   struct ssx3_ui_context *created=NULL;e=ssx3_gameplay_results_register_context(g,kind,&created);}
  if(!e)p->screen_selection=0;return e;
 }
 if(p->screen_selection==1&&head&&(((struct screen9 *)head)->kind==10||((struct screen9 *)head)->kind==11||((struct screen9 *)head)->kind==22)){
  struct screen9 *s=(void *)head;unsigned command=s->result10_command;int e=0;
  if(g->replay->timed_position&&g->replay->timed_position->domain&&
     (command==2||(s->kind!=22&&(command==1||command==3||command==6))))return ssx3_gameplay_results_request_exit(g,NULL);
  if(command==6&&s->kind!=22)return result_replay_start(s);
  if(command==5||command==8){struct ssx3_ui_context *created=NULL;
   if(command==5)p->choice_from_pause=0;
   e=ssx3_gameplay_choice_register(g,command==5?23u:24u,&created);if(!e)p->screen_selection=0;return e;}
  if(command==7&&s->kind!=22){struct ssx3_ui_context *created=NULL;e=ssx3_gameplay_results_register_context(g,15,&created);
   if(!e){((struct screen9 *)created)->records_browse=1;p->screen_selection=0;}return e;}
  if((command!=1&&command!=2&&command!=3)||(s->kind==22&&command!=2))return ENOTSUP;
  if(s->result10_stop_error)return s->result10_stop_error;
  if(!s->result10_stop_done){int consumed=0;e=screen9_replay_stop(s,&consumed);
   if(consumed){
    s->result10_stop_done=1;
    fprintf(stderr,"REPLAY_RESULTS_STOP command=%u state=%d error=%d\n",command,g->replay->state,e);
   }
   if(e){if(!s->result10_stop_pending)s->result10_stop_error=e;return e;}
   if(!consumed){s->result10_stop_error=EIO;return EIO;}}
  if(command==2){p->screen_selection=4;return 0;}
  if(command==3){struct ssx3_ui_context *created=NULL;e=ssx3_gameplay_world_map_open_results(g,&created);if(!e)p->screen_selection=0;return e;}
  int done=0;e=ssx3_gameplay_state_request_thirteen_immediate(g,&done);
  if((e==EBUSY||e==EAGAIN)&&((g->state_thirteen.stage&&!g->state_thirteen.error)||(g->state_fourteen.select_stage&&!g->state_fourteen.error)))e=0;
  if(!e)p->screen_selection=0;return e;
 }
 if(p->screen_selection==1){p->screen_selection=0; /* C6220 */
  p->screen_selection=2; /* actual kind9 dispatch, C6282 */
  return 0;
 }
 if(g->replay->timed_position&&g->replay->timed_position->domain)return ssx3_gameplay_results_request_exit(g,NULL);
 p->screen_selection=0;
 g->hud_stop.stage=1;return hud_final_stop(g);
}

int ssx3_gameplay_hud_transition_tick(struct ssx3_native_gameplay_state *g)
{
 int e=ssx3_gameplay_hud_ready_tick(g);if(e||g->process->hud.screen_selection)return e;
 struct ssx3_wscript_process *w=g->actor_registry?g->actor_registry->script_loan:NULL;
 if(w&&(w->challenge_ui_error||w->challenge_ui_stage||w->challenge_messages.read!=w->challenge_messages.write))return ssx3_gameplay_challenge_ui_tick(g);
 return 0;
}
