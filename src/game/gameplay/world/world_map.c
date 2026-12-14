#include "gameplay/world/world_map.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/states/state_transition.h"
#include "gameplay/ui/screen9.h"
#include "gameplay/hud/message_center.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "services/modes/game_mode.h"
#include "frontend/loading/pre_game.h"
#include "services/startup/startup_states.h"
#include "services/process/game_loop.h"
#include "replay/replay_owner.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_music.h"
#include "gameplay/views/view.h"
#include "frontend/mountain/map.h"
#include "frontend/mountain/map_ui.h"
#include "rendering/textures/map_textures.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_gameplay_events.h"
#include "audio/music/script_music.h"
#include "services/process/process_callbacks.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct world_map {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_ui_menu *pending_menu;
 struct ssx3_ui_object *pending_item,*pending_selected;
 unsigned pending_action,pending_index,pending_window;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_frontend_map_ui_state map;
 struct ssx3_frontend_map_image image;
 struct ssx3_frontend_map_event selected;
 struct ssx3_ui_context **owned_slot;
 int32_t kind;
 unsigned stage,apply_stage,close_stage,action_stage;
 unsigned replay_stop_pending,replay_stop_retained;
 uint8_t viewport_resume,hud_inhibited,special,audio_started,action_mode_changed,action_event_set,pda_opened,stop_owned,prepare_owned,abort_closed,abort_active,stop_waiting,mode_start_owned;
 int failure,close_error;
 struct ssx3_sound_cancel_outcome cancel;
};
static const struct ssx3_ui_context_ops ops;
static struct ssx3_ui_object *node(struct world_map *s,const char *name)
{return s->map.map?ssx3_ui_graph_find(&s->map.map->graph,ssx3_ui_name_id(name)):NULL;}
static void visible(struct world_map *s,const char *name,int yes)
{struct ssx3_ui_object *v=node(s,name);if(v)ssx3_ui_object_set_visible(v,yes);}
static int hud(struct world_map *s,uint32_t action,int *error)
{struct ssx3_ui_context *h=ssx3_ui_context_find_identity(s->context.base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(!h)return 1;if(!h->ops||!h->ops->context_event){*error=ENOTSUP;return 0;}int32_t result=0;return h->ops->context_event(h,action,0,&result,error);}
static int play(struct world_map *s,uint32_t sound,int *error)
{struct ssx3_ui_sound *o=s->context.base.engine->sound;if(!o)return 1;if(!o->play){*error=ENOTSUP;return 0;}return o->play(o,sound,error);}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{
 struct world_map *s=(void *)base;*error=0;if(!v){*error=EINVAL;return 0;}
 if(!ssx3_game_services_map_image_access(s->game->process->frontend->services,error))return 0;
 if(v->identifier!=ssx3_ui_name_id("SP_PeakList"))return 1;
 if(!v->definition||v->definition->node_kind!=3){*error=EINVAL;return 0;}int32_t course=s->game->process->game_mode.selection.course;
 if(s->kind==1)return ssx3_ui_menu_select_index((void *)v,2,error);
 if(course<0||course>=23||!s->game->process->game_mode.prepared){*error=ERANGE;return 0;}
 int32_t peak=s->game->process->game_mode.map_catalog.course_peak[course];if(peak<0||peak>2){*error=ERANGE;return 0;}
 return ssx3_ui_menu_select_index((void *)v,(unsigned char)(2-peak),error);
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct world_map *s=(void *)base;struct ssx3_native_gameplay_state *g=s->game;struct ssx3_game_mode_process *mode=&g->process->game_mode;*error=0;
 if(s->abort_active){*error=EBUSY;return 0;}
 if(s->failure){*error=s->failure;return 0;}const float *initial=g->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;return 0;}
 if(!s->stage){mode->map_context_kind=s->kind;enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&s->map.map,base,ssx3_ui_name_id("Map"),initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}s->map.background=s->map.map;s->stage=1;}
 if(s->stage==1&&(s->kind==1||s->kind>=3)&&!s->pda_opened){int e=ssx3_gameplay_pda_open(g);if(g->process->message_center.pda)s->pda_opened=1;if(e){*error=e;return 0;}}
 if(s->stage==1){if(ssx3_ui_event_enqueue(&s->map.map->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}s->stage=2;}
 if(s->stage==2){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(g,&state);if(e){*error=e;return 0;}if(state){e=ssx3_native_gameplay_viewport_reset(g);if(e){*error=e;return 0;}s->viewport_resume=state==1||state==3;}s->stage=3;}
 if(s->stage==3){if(!hud(s,3,error))return 0;s->hud_inhibited=1;s->stage=4;}
 if(s->stage==4){if(!mode->prepared||!g->process->map_textures||!g->process->frontend->services||!base->engine->locale){*error=ENODEV;return 0;}
  s->map.mode=mode;s->map.catalog=&mode->map_catalog;s->map.services=g->process->frontend->services;s->map.locale=base->engine->locale;
  s->map.textures=g->process->map_textures;s->map.image=&s->image;mode->map_stage=0;s->map.confirmation_kind=-1;
  if(!ssx3_frontend_map_set_tab(s->map.map,&s->map.tab,0,error))return 0;if(!s->image.owned){int e=ssx3_frontend_map_image_open(&s->image,s->map.textures);if(e){*error=e;return 0;}}
  struct ssx3_ui_object *v=node(s,"MapPic");if(!v||!v->definition||v->definition->node_kind!=1){*error=ENODATA;return 0;}s->map.sprite=(void *)v;ssx3_ui_object_set_visible(v,0);s->stage=5;}
 if(s->stage==5){struct ssx3_frontend_map_peaks peaks;if(!ssx3_frontend_map_refresh_peaks(&peaks,s->map.services,mode->selection.session,error))return 0;
  memcpy(s->map.unavailable_peaks,peaks.unavailable,sizeof peaks.unavailable);s->map.unavailable_goals[0]=s->map.unavailable_goals[1]=1;s->map.unavailable_goals[2]=s->kind!=1;s->map.unavailable_goals[3]=0;s->stage=6;}
 if(s->stage==6){if(!(s->kind==1?ssx3_frontend_map_refresh_stage(&s->map,error):ssx3_frontend_map_refresh_world_stage(&s->map,error)))return 0;s->stage=7;}
 if(s->stage==7){int e=ssx3_frontend_map_image_select(&s->image,s->map.textures,mode->map_stage,mode->map_peak);if(e){*error=e;return 0;}s->stage=8;}
 if(s->stage==8){if(!(s->kind==1?ssx3_frontend_map_refresh_confirmation(&s->map,error):ssx3_frontend_map_refresh_world_confirmation(&s->map,error)))return 0;s->stage=9;}
 if(s->stage==9){if(s->kind!=1&&!ssx3_frontend_map_refresh_world_peak(s->map.map,s->map.background,s->map.catalog,s->map.services,s->map.locale,s->map.unavailable_peaks,mode->map_stage,s->map.confirming,error))return 0;s->stage=10;}
 if(s->stage==10){if(s->kind==1){static const char *const names[]={"femaptab back","maptab","pdatitle","pdabuttons","locktab1","locktab2","PEAKno","pdaPEAKno back","fePEAKno back","SP_GameInfo","HelpText","peak1outline","peak2outline","peak3outline   ","P1you are here","P2you are here","P3you are here","SP_InfoDataTitle"};for(unsigned i=0;i<sizeof names/sizeof *names;i++)visible(s,names[i],0);}else{visible(s,"feart",0);visible(s,"title_title",1);visible(s,"PEAKno",0);visible(s,"pdaPEAKno back",0);visible(s,"fePEAKno back",0);visible(s,"SP_GameInfo",0);visible(s,"HelpText",0);}s->stage=11;}
 return 1;
}
static int transition(struct ssx3_ui_context *base,int requested,int *done,int *error)
{struct world_map *s=(void *)base;*done=0;*error=0;if(s->abort_active){*error=EBUSY;return 0;}return !requested||(s->kind==1?ssx3_frontend_map_change_stage(&s->map,s->map.mode->map_stage,error):ssx3_frontend_map_change_world_stage(&s->map,s->map.mode->map_stage,error));}
static int apply(struct ssx3_ui_context *base,int value,int *error)
{
 (void)value;struct world_map *s=(void *)base;*error=0;
 if(s->abort_active){*error=EBUSY;return 0;}
 if(!s->apply_stage){if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;s->apply_stage=1;}
 if(s->apply_stage==1){if(!(s->kind==1?ssx3_frontend_map_set_stage(&s->map,s->map.mode->map_stage,error):ssx3_frontend_map_set_world_stage(&s->map,s->map.mode->map_stage,error)))return 0;s->apply_stage=2;}
 if(s->apply_stage==2){struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;if(!audio){*error=ENODEV;return 0;}
  int ok=ssx3_native_game_audio_map_enter_gameplay(audio,s,error);if(audio->map_owner==s)s->audio_started=1;if(!ok)return 0;s->apply_stage=0;}return 1;
}
static int poll(struct ssx3_ui_context *base,int *done,int *error)
{(void)base;*done=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *base,int value){(void)base;(void)value;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{
 struct world_map *s=(void *)base;*error=0;struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;
 if(s->replay_stop_retained){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_replay_stop_abort_continue(s->game->replay,s->game,s,&child);
  if(child.operation_error&&!s->failure)s->failure=child.operation_error;if(child.cleanup_error&&!s->close_error)s->close_error=child.cleanup_error;
  if(!child.completed){*error=e?e:EBUSY;return 0;}s->replay_stop_pending=s->replay_stop_retained=0;}
 if(s->mode_start_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_game_mode_start_selected_owned_abort_continue(&s->game->process->game_mode,s,&child);
  if(child.operation_error&&!s->failure)s->failure=child.operation_error;if(child.cleanup_error&&!s->close_error)s->close_error=child.cleanup_error;
  if(!child.completed){*error=e?e:EBUSY;return 0;}s->mode_start_owned=0;}
 if(!s->close_stage){if(s->image.owned){int e=ssx3_frontend_map_image_close(&s->image,s->map.textures);if(e){*error=e;return 0;}}if(s->pda_opened){int e=ssx3_gameplay_pda_close(s->game);if(e){*error=e;return 0;}s->pda_opened=0;}s->close_stage=1;}
 if(s->close_stage==1){s->stop_waiting=0;if(s->stop_owned||s->prepare_owned){if(!audio||!audio->owner){*error=ENODATA;return 0;}struct ssx3_native_sound_context *sound=audio->owner;
  if(s->prepare_owned){struct ssx3_sound_cancel_outcome outcome={0};int e=ssx3_sound_gameplay_prepare_course_abort_continue(sound,&outcome);
   if(outcome.operation_error&&!s->failure)s->failure=outcome.operation_error;
   if(outcome.cleanup_error&&!s->close_error)s->close_error=outcome.cleanup_error;
   if(!outcome.completed){*error=e?e:EBUSY;return 0;}if(e&&!s->close_error)s->close_error=e;s->prepare_owned=0;
  }
  if(s->stop_owned){struct ssx3_sound_cancel_outcome outcome={0};int e=ssx3_native_game_audio_stop_music_owned_abort_continue(audio,s,&outcome);
   if(outcome.operation_error&&!s->failure)s->failure=outcome.operation_error;
   if(outcome.cleanup_error&&!s->close_error)s->close_error=outcome.cleanup_error;
   if(!outcome.completed){*error=e?e:EBUSY;return 0;}if(e&&!s->close_error)s->close_error=e;s->stop_owned=0;
  }s->prepare_owned=0;}s->close_stage=2;}
 if(s->close_stage==2){if(s->audio_started){if(!audio){*error=ENODEV;return 0;}struct ssx3_sound_cancel_outcome outcome={0};int e=ssx3_native_game_audio_map_retire_gameplay_continue(audio,s,&outcome);
   if(outcome.operation_error&&!s->failure)s->failure=outcome.operation_error;
   if(outcome.cleanup_error&&!s->close_error)s->close_error=outcome.cleanup_error;
   if(!outcome.completed){*error=e?e:EBUSY;return 0;}if(e&&!s->close_error)s->close_error=e;s->audio_started=0;}s->close_stage=3;}
 if(s->close_stage==3){if(s->viewport_resume){int e=ssx3_native_gameplay_viewport_enable(s->game);if(e){*error=e;return 0;}s->viewport_resume=0;}s->close_stage=4;}
 if(s->close_stage==4){if(s->hud_inhibited&&!hud(s,4,error))return 0;s->hud_inhibited=0;s->close_stage=5;}
 ssx3_ui_context_close_screens(base);s->map.map=s->map.background=NULL;s->map.sprite=NULL;s->stage=s->close_stage=0;
 if(s->close_error&&!base->engine->native_error)base->engine->native_error=s->close_error;*error=s->close_error;return 1;
}
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct world_map *s=(void *)((char *)owner - offsetof(struct world_map,allocation));if(&s->context.base!=base)return 0;
 ssx3_ui_context_close(base);if(ssx3_native_gameplay_viewport_release_child(s->game))return 0;if(s->owned_slot&&*s->owned_slot==base)*s->owned_slot=NULL;free(s);return 1;}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct world_map *s=(void *)base;
 if(s->abort_active){base->engine->native_error=EBUSY;return 0;}
 int request=0,e=ssx3_gameplay_controller_request(s->game,1,&request);
 if(e){base->engine->native_error=e;return 0;}if(!s->game->state_service.state_block_214&&!ssx3_native_ui_input_fe_update(input,base))return 0;if(!ssx3_game_services_map_image_access(s->map.services,&e)){base->engine->native_error=e?e:EIO;return 0;}
 e=ssx3_frontend_map_image_update(&s->image,s->map.textures,s->map.background,s->map.sprite,s->map.mode->map_stage,s->kind,s->map.mode->map_peak,s->map.tab,s->map.closing);
 if(e){base->engine->native_error=e;return 0;}return 1;
}
static int post_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *error)
{
 struct world_map *s=(void *)base;int pressed=0;*error=0;
 if(s->abort_active){*error=EBUSY;return 0;}
 if(!ssx3_native_ui_input_action(input,0x72,&pressed)){*error=EIO;return 0;}
 if(!pressed&&!ssx3_native_ui_input_action(input,0x73,&pressed)){*error=EIO;return 0;}if(!pressed)return 1;
 struct ssx3_frontend_map_ui_state *m=&s->map;int stage=m->mode->map_stage;
 if(s->kind==1){if(stage==0){if(!ssx3_frontend_map_refresh_peak(m->map,m->background,m->catalog,m->services,m->unavailable_peaks,stage,1,m->hidden,error))return 0;return ssx3_frontend_map_refresh_stage(m,error);}
  if(stage==1){if(!ssx3_frontend_map_refresh_group(m->map,m->background,m->catalog,m->services,m->mode->map_peak,stage,1,error))return 0;return ssx3_frontend_map_refresh_stage(m,error);}
  if(stage==2)return ssx3_frontend_map_refresh_location(m->map,m->background,m->catalog,m->services,m->mode,m->locale,m->mode->map_peak,m->mode->map_group,stage,1,m->hidden,m->unavailable,error);return 1;}
 if(stage==0){if(!ssx3_frontend_map_refresh_world_peak(m->map,m->background,m->catalog,m->services,m->locale,m->unavailable_peaks,stage,m->confirming,error))return 0;}
 else if(stage==1){if(!ssx3_frontend_map_refresh_world_group(m->map,m->background,m->catalog,m->services,m->locale,m->mode->map_peak,stage,error))return 0;}
 else if(stage==2)return ssx3_frontend_map_refresh_world_location(m->map,m->background,m->catalog,m->services,m->mode,m->locale,m->mode->map_peak,m->mode->map_group,stage,m->confirming,m->unavailable,m->completed,error);
 return ssx3_frontend_map_refresh_world_stage(m,error);
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{struct world_map *s=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 if(s->game->state_service.state_block_214){int e=0;if(!ssx3_native_ui_controller_overlay_draw_engine(s->game->process,base->engine,renderer,banks,(uint32_t)s->game->state_service.state_block_214,&e)&&!base->engine->native_error)base->engine->native_error=e?e:EIO;}}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)base;(void)v;(void)index;*error=0;*answer=(code==6||code==8||code==9)?0:0x101;return 1;}
static int choose(struct world_map *s,int stage,int image,int *error)
{if(!ssx3_frontend_map_set_world_stage(&s->map,stage,error)||!ssx3_frontend_map_refresh_world_stage(&s->map,error))return 0;
 if(image){int e=ssx3_frontend_map_image_select(&s->image,s->map.textures,stage,s->map.mode->map_peak);if(e){*error=e;return 0;}}return 1;}
static int pop_stack(struct world_map *s)
{struct ssx3_game_view_process *camera=&s->game->process->camera;if(camera->frame_stack_index<=0||camera->frame_stack_index>=8)return ERANGE;
 if(s->game->pause_frame.stack_owned&&camera->frame_stack[camera->frame_stack_index]!=2)return EBUSY;int32_t prior=camera->frame_stack[camera->frame_stack_index-1];
 if(prior<0||prior>=13)return ERANGE;--camera->frame_stack_index;camera->frame_flags=camera->frame_flag_table[prior];s->game->pause_frame.stack_owned=0;return 0;}
static int perform(struct world_map *s)
{
 if(s->abort_active)return EBUSY;
 struct ssx3_native_gameplay_state *g=s->game;struct ssx3_game_mode_process *mode=&g->process->game_mode;
 struct ssx3_game_services_owner *services=g->process->frontend->services;struct ssx3_native_game_audio *audio=g->process->frontend->audio;
 if(!services||!audio||!audio->owner)return ENODATA;struct ssx3_native_sound_context *sound=audio->owner;int e=0,native=0,matched=0;
 if(!s->action_stage)s->action_stage=1;
 if(s->action_stage==1){if(s->special)mode->selected_event=s->selected.id;if(s->special||s->selected.argument==5||s->selected.argument==6||mode->selection.category!=4){
   if(!ssx3_game_services_select_provider(services,0,&native))return native?native:EIO;s->action_mode_changed=1;}s->action_stage=2;}
 if(s->action_stage==2){if(s->action_mode_changed){int category=s->special?4:(s->selected.argument==5||s->selected.argument==6)?s->selected.mode:4;
   if(!ssx3_game_services_mode_category(services,category,&matched,&native))return native?native:EIO;}s->action_stage=3;}
 if(s->action_stage==3){if(s->action_mode_changed){if(!s->action_event_set){int event=s->special?12:(s->selected.argument==5||s->selected.argument==6)?s->selected.argument:12;
    if(!ssx3_game_services_mode_event(services,event,&matched,&native))return native?native:EIO;s->action_event_set=1;}
   if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;}s->action_stage=4;}
 if(s->action_stage==4){mode->selected_event=s->selected.id;
  if(s->special){struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)return e;
   if(mode->selection.event!=12||mode->selection.session<0||mode->selection.session>2)return ENOTSUP;
   int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_game_mode_select_event_owned_continue(mode,12,g->players,services,c,data,s,&retained,&child);s->mode_start_owned=retained;
   if(child.operation_error&&!s->failure)s->failure=child.operation_error;if(child.cleanup_error&&!s->close_error)s->close_error=child.cleanup_error;
   if(e||!child.completed||s->failure||s->close_error)return e?e:s->failure?s->failure:s->close_error?s->close_error:EBUSY;}s->action_stage=5;}
 if(s->action_stage==5){if((s->special||s->kind>=3)&&g->state_service.current_present&&g->state_service.current==14){g->state_fourteen.ready=1;g->state_fourteen.target=s->selected.id;}
  else {e=ssx3_gameplay_state_request_deferred(g,14,1);if(e)return e;if(s->special)g->state_fourteen.ready=1;}g->process->hud.screen_selection=3;s->action_stage=6;}
 if(s->action_stage==6){if(s->kind==2){e=pop_stack(s);if(e)return e;if(!s->special)g->state_fourteen.ready=1;}s->action_stage=7;}
 if(s->action_stage==7){if(!s->special&&(s->selected.argument==5||s->selected.argument==6)){struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
   e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)return e;
   int event=mode->selection.event,session=mode->selection.session;if(session<0||session>2||event<0||event>=13)return ENOTSUP;
   int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_game_mode_select_event_owned_continue(mode,event,g->players,services,c,data,s,&retained,&child);s->mode_start_owned=retained;
   if(child.operation_error&&!s->failure)s->failure=child.operation_error;if(child.cleanup_error&&!s->close_error)s->close_error=child.cleanup_error;
   if(e||!child.completed||s->failure||s->close_error)return e?e:s->failure?s->failure:s->close_error?s->close_error:EBUSY;}s->action_stage=8;}
 if(s->action_stage==8){s->map.closing=1;s->image.ready=0;if(s->map.sprite)ssx3_ui_object_set_visible(&s->map.sprite->object,0);s->action_stage=9;}
 if(s->action_stage==9){if(sound->settings.output_mode==0||sound->settings.output_mode==1||sound->settings.output_mode==3){
   int admitted=0;struct ssx3_sound_cancel_outcome out={0};native=ssx3_native_game_audio_stop_music_owned_outcome_continue(audio,s,&admitted,&out);int done=(int)out.completed;
   s->stop_waiting=!admitted&&native==EBUSY;
   if(out.operation_error&&!s->failure)s->failure=out.operation_error;
   if(out.cleanup_error&&!s->close_error)s->close_error=out.cleanup_error;
   if(done){s->stop_owned=0;s->action_stage=10;if(native&&!s->close_error)s->close_error=native;}
   else if(admitted)s->stop_owned=1;
   if(s->failure)return s->failure;if(s->close_error){s->failure=s->close_error;return s->failure;}
   if(!done)return native?native:EBUSY;
  }s->action_stage=10;}
 if(s->action_stage==10){if(!s->prepare_owned&&sound->gameplay_events.prepare_stage)return EBUSY;int done=0;e=ssx3_sound_gameplay_prepare_course(sound,s->selected.id,&done);if(sound->gameplay_events.prepare_stage)s->prepare_owned=1;if(done)s->prepare_owned=0;if(e)return e;if(!done)return EBUSY;s->action_stage=11;}
 return 0;
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 struct world_map *s=(void *)base;struct ssx3_frontend_map_ui_state *m=&s->map;*error=0;if(s->failure){*error=s->failure;return 0;}
 if(s->abort_active){*error=EBUSY;return 0;}
 if(s->kind==1){
  if(!s->action_stage){int next=0;int old=m->mode->selection.category;
   if(!ssx3_frontend_map_notice(m,v,code,&next,error))return 0;if(!next)return 1;
   if(code==5){if(old!=m->mode->selection.category)ssx3_frontend_rules_clear(&s->game->process->frontend->frontend_rules);s->action_stage=101;}
   else {if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}base->state_flags=(uint16_t)((base->state_flags&0xc7ffu)|0x780u);return 1;}}
  if(s->action_stage==101){if(!s->game->replay){*error=ENODATA;return 0;}struct ssx3_native_replay_stop_outcome out={0};int e=ssx3_native_replay_stop_continue(s->game->replay,s->game,s,&out);
   s->replay_stop_pending=out.pending;s->replay_stop_retained=out.retained;if(out.consumed)s->action_stage=102;if(e){if(!out.pending)s->failure=e;*error=e;return 0;}if(!out.consumed){*error=EBUSY;return 0;}}
  if(s->action_stage==102){int e=ssx3_gameplay_state_request_deferred(s->game,6,0);if(e){*error=e;return 0;}s->action_stage=103;}
  if(s->action_stage==103){struct ssx3_native_first_state_process *f=s->game->process->frontend;
   if(!f->game_loop||!s->game->process->startup){*error=ENODATA;return 0;}if(f->game_loop->next){*error=EBUSY;return 0;}
   struct ssx3_native_game_state *next=NULL;struct ssx3_native_startup_state_context context={s->game->process->startup,f,f->start_services};
   if(!ssx3_native_loading_pre_game_construct(&next,&context,error)){s->failure=*error?*error:EIO;return 0;}f->game_loop->next=next;s->action_stage=104;}
  if(s->action_stage==104){if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}base->state_flags=(uint16_t)((base->state_flags&0xc7ffu)|0x780u);s->action_stage=105;}return 1;
 }
 if(!ssx3_game_services_map_notice_access(m->services,error))return 0;if(!v)return 1;int stage=m->mode->map_stage;uint32_t choice=v->command;
 if(code==5){if(s->action_stage){int e=perform(s);if(e){if(!((e==EBUSY||e==EAGAIN)&&ssx3_gameplay_world_map_pending(base)))s->failure=e;*error=e==EAGAIN?EBUSY:e;return 0;}return 1;}
  if(m->confirming){if(!play(s,6,error))return 0;if(choice){m->confirming=0;return choose(s,stage,0,error)&&ssx3_frontend_map_refresh_world_confirmation(m,error);}
   int e=perform(s);if(e){if(!((e==EBUSY||e==EAGAIN)&&ssx3_gameplay_world_map_pending(base)))s->failure=e;*error=e==EAGAIN?EBUSY:e;return 0;}return 1;}
  if(stage==0){if(choice>=3||!m->unavailable_peaks[choice])return play(s,4,error);if(!play(s,6,error))return 0;
   if(choice==1||choice==2){struct ssx3_character_settings *mapped=NULL,*raw=NULL;if(!ssx3_game_services_map_profile(m->services,&mapped,&raw,error))return 0;
    unsigned bit=choice==1?15u:16u;if(!(mapped->selection_flags&(UINT32_C(1)<<bit))){s->selected=m->catalog->third[choice==1?12:16];s->special=1;m->confirming=1;
     if(!ssx3_frontend_map_set_tab(m->map,&m->tab,0,error)||!ssx3_frontend_map_refresh_world_peak(m->map,m->background,m->catalog,m->services,m->locale,m->unavailable_peaks,stage,m->confirming,error))return 0;
     return choose(s,stage,0,error)&&ssx3_frontend_map_refresh_world_confirmation(m,error);}}
   m->mode->map_peak=(int32_t)choice;return choose(s,1,1,error);}
  if(stage==1){if(choice>=4){*error=ERANGE;return 0;}if(!m->unavailable_goals[choice])return play(s,4,error);
   if(!play(s,6,error))return 0;m->mode->map_group=(int32_t)choice;return choose(s,2,1,error);}
  if(stage==2){int peak=m->mode->map_peak,group=m->mode->map_group;if(peak<0||peak>=3||group<0||group>=3||choice>=8){*error=ERANGE;return 0;}
   if(!m->unavailable[peak][group][choice])return play(s,4,error);if(!play(s,6,error))return 0;
   const struct ssx3_frontend_map_event *event=group==0?(choice<4?&m->catalog->first[peak*4+choice]:NULL):group==1?(choice<5?&m->catalog->second[peak*5+choice]:NULL):&m->catalog->third[peak*8+choice];
   if(!event){*error=ERANGE;return 0;}s->selected=*event;s->special=0;m->confirming=1;
   if(!ssx3_frontend_map_set_tab(m->map,&m->tab,0,error))return 0;return choose(s,stage,0,error)&&ssx3_frontend_map_refresh_world_confirmation(m,error);}
  *error=EINVAL;return 0;}
 if(code==6){if(m->confirming){m->confirming=0;return choose(s,stage,0,error)&&ssx3_frontend_map_refresh_world_confirmation(m,error);}
  if(stage==2)return choose(s,1,0,error);if(stage==1)return choose(s,0,1,error);if(s->kind>=3){int course=m->mode->selection.course;if(course<0||course>=23||!s->game->state_service.current_present||s->game->state_service.current!=14){*error=EINVAL;return 0;}s->game->state_fourteen.ready=1;s->game->state_fourteen.target=m->catalog->course_id[course];}m->closing=1;s->image.ready=0;if(m->sprite)ssx3_ui_object_set_visible(&m->sprite->object,0);
  if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}
  base->state_flags=(uint16_t)((base->state_flags&0xc7ffu)|0x780u);return 1;}
 if(code==7&&!m->confirming){if(stage<2){const char *name=stage==0?"SP_PeakList":NULL;char group[32];if(stage==1){snprintf(group,sizeof group,"SPG_Peak%dGoals",m->mode->map_peak+1);name=group;}
   struct ssx3_ui_object *menu=node(s,name);if(menu&&menu->definition&&menu->definition->node_kind==3&&((struct ssx3_ui_menu *)menu)->selected_index==3)return ssx3_frontend_map_refresh_world_stage(m,error);}
  if(!ssx3_frontend_map_set_tab(m->map,&m->tab,!m->tab,error)||!play(s,6,error))return 0;return ssx3_frontend_map_refresh_world_stage(m,error);}
 if(code==1||code==2){if(m->confirming){static const float selected[4]={1,1,1,1};if(code==1){memcpy(v->color,selected,sizeof selected);int yes=choice==0;
    visible(s,"ConfirmMenu_Yes_x",yes);visible(s,"ConfirmMenu_No_x",!yes);visible(s,"ConfirmMenu_Yes_a",yes);visible(s,"ConfirmMenu_No_a",!yes);visible(s,"ConfirmMenu_Yes_na",yes);visible(s,"ConfirmMenu_No_na",!yes);
   }else ssx3_frontend_map_goal_style(v,1);return 1;}
  unsigned unavailable=0;if(stage==0){if(choice>3){*error=ERANGE;return 0;}unavailable=choice==3?m->unavailable_goals[0]:m->unavailable_peaks[choice];}
  else if(stage==1){if(choice>=4){*error=ERANGE;return 0;}unavailable=m->unavailable_goals[choice];}
  else if(stage==2){int peak=m->mode->map_peak,group=m->mode->map_group;if(peak<0||peak>=3||group<0||group>=3||choice>=8){*error=ERANGE;return 0;}unavailable=m->unavailable[peak][group][choice];}
  if(code==2)ssx3_frontend_map_goal_style(v,(int)unavailable);else {static const float selected[4]={1,1,1,1};memcpy(v->color,selected,sizeof selected);
   if(stage==1||stage==2){struct ssx3_ui_object *indicator=node(s,stage==1?"pghl":"ehl");if(indicator)indicator->position[1]=ssx3_native_original_add_f32(v->position[1],100.0f);}}
  return 1;}
 return 1;
}
static int defer_menu(struct ssx3_ui_context *base,struct ssx3_ui_menu *menu,struct ssx3_ui_object *item,unsigned action,int *error)
{
 struct world_map *s=(void *)base;if(action>1||base->input_pending||s->pending_menu||!menu||!menu->selected||!item||!ssx3_gameplay_world_map_pending(base))return 0;
 s->pending_menu=menu;s->pending_item=item;s->pending_selected=menu->selected;s->pending_action=action;s->pending_index=menu->selected_index;s->pending_window=menu->window_start;base->input_pending=1;*error=0;return 1;
}
static int resume_menu(struct ssx3_ui_context *base,int *done,int *error)
{
 struct world_map *s=(void *)base;*done=0;*error=0;if(s->abort_active){*error=EBUSY;return 0;}if(!s->pending_menu||s->pending_menu->selected!=s->pending_selected||s->pending_menu->selected_index!=s->pending_index||s->pending_menu->window_start!=s->pending_window||s->pending_index<s->pending_window){*error=EINVAL;return 0;}
 struct ssx3_ui_object *item=s->pending_menu->group.first;for(unsigned i=s->pending_index-s->pending_window;i&&item;i--)item=item->next;if(item!=s->pending_item){*error=EINVAL;return 0;}
 if(!ssx3_ui_menu_action(s->pending_menu,s->pending_action,error)){if((*error==EBUSY||*error==EAGAIN)&&ssx3_gameplay_world_map_pending(base)){*error=0;return 1;}return 0;}
 s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;*done=1;return 1;
}
static const struct ssx3_ui_context_ops ops={.pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.update_input=input,.defer_menu_action=defer_menu,.resume_menu_action=resume_menu,.post_screen_input=post_input,.configure_node=configure,.draw=draw,.menu_query=query,.menu_notify=notice};
int ssx3_gameplay_world_map_is_context(const struct ssx3_ui_context *base){return base&&base->ops==&ops;}
int ssx3_gameplay_world_map_pending(const struct ssx3_ui_context *base)
{
 if(!ssx3_gameplay_world_map_is_context(base))return 0;const struct world_map *s=(const void *)base;
 if(s->kind==1)return s->action_stage==101&&s->replay_stop_pending&&!s->failure;
 struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;if(s->abort_active||s->failure||!audio||!audio->owner)return 0;
 if(s->action_stage==9)return s->stop_waiting||(s->stop_owned&&(audio->stop_phase||audio->music_loop_stop_phase)&&!audio->stop_resume_error&&!audio->stop_abort_error);
 if(s->action_stage==10)return s->prepare_owned&&audio->owner->gameplay_events.prepare_stage&&!audio->owner->gameplay_events.prepare_error;
 return 0;
}
static int world_map_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out,int32_t kind)
{
 if(!g||!g->constructed||!g->process||!g->process->callbacks||!g->ui||!out)return EINVAL;if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;*out=NULL;
 int e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;struct world_map *s=calloc(1,sizeof *s);if(!s){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
 ssx3_fe_ui_context_construct(&s->context,g->ui);s->game=g;s->kind=kind;s->image.slot=-1;s->context.base.ops=&ops;s->context.base.allocation_owner=&s->allocation;
 s->context.base.destroy_allocation=destroy;s->context.base.state_flags=(uint16_t)((s->context.base.state_flags&0xc1ffu)|0x100u);
 if(ssx3_ui_engine_register_ordinary(g->ui,&s->context.base,0,0)!=SSX3_UI_ENGINE_OK){ssx3_native_gameplay_viewport_release_child(g);free(s);return EIO;}
 *out=&s->context.base;if(kind>=3)s->owned_slot=out;return 0;
}
int ssx3_gameplay_world_map_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out)
{return world_map_open(g,out,2);}
int ssx3_gameplay_world_map_open_results(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out)
{return world_map_open(g,out,1);}
int ssx3_gameplay_world_map_open_state14(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **slot)
{if(!g||!g->process||!slot||*slot||!g->state_service.current_present||g->state_service.current!=14)return EINVAL;struct ssx3_game_mode_process *m=&g->process->game_mode;int course=m->selection.course;if(!m->prepared||course<0||course>=23)return EINVAL;int kind=m->map_catalog.course_id[course]>=17&&m->selection.category==4?3:4;return world_map_open(g,slot,kind);}
int ssx3_gameplay_world_map_retire(struct ssx3_ui_context *base)
{if(!ssx3_gameplay_world_map_is_context(base))return EINVAL;if(base->input_pending||base->activation_pending)return EBUSY;
 int error=0;if(!close_screens(base,&error))return error?error:EIO;if(!ssx3_ui_context_retire(base))return EBUSY;return 0;}

int ssx3_gameplay_world_map_abort_continue(struct ssx3_ui_context *base,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!ssx3_gameplay_world_map_is_context(base)||!base->engine)return EINVAL;
 struct world_map *s=(void *)base;if(!s->game||!s->game->process||!s->game->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->game->process->callbacks))return EPERM;
 s->abort_active=1;
 if(s->failure&&!s->cancel.operation_error)s->cancel.operation_error=s->failure;
 if(s->close_error&&!s->cancel.cleanup_error)s->cancel.cleanup_error=s->close_error;*out=s->cancel;
 if(base->retirement_deactivate_pending||base->retirement_notify_pending)return EBUSY;
 if((base->input_pending||base->activation_pending)&&base->engine->pending_primary!=base)return EINVAL;
 if(base->engine->pending_primary==base&&!base->input_pending&&!base->activation_pending)return EBUSY;
 int error=0;if(!s->abort_closed){int closed=close_screens(base,&error);
  if(s->close_error&&!s->cancel.cleanup_error)s->cancel.cleanup_error=s->close_error;
  if(s->failure&&!s->cancel.operation_error)s->cancel.operation_error=s->failure;
  if(closed){s->abort_closed=1;if(error&&!s->cancel.cleanup_error)s->cancel.cleanup_error=error;}
  *out=s->cancel;if(!closed)return error?error:EBUSY;
 }
 s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;
 if(base->input_pending||base->activation_pending){base->input_pending=0;base->activation_pending=0;base->input_controller=0xff;base->current_controller=0xff;base->engine->pending_primary=NULL;}
 *out=s->cancel;if(!ssx3_ui_context_retire(base))return EBUSY;out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_world_map_abort(struct ssx3_ui_context *base,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome outcome={0};
 int error=ssx3_gameplay_world_map_abort_continue(base,&outcome);*consumed=(int)outcome.completed;
 return outcome.completed&&outcome.operation_error?outcome.operation_error:error;
}
