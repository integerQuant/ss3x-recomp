#include "player/state/mission.h"
#include "player/state/lifecycle.h"
#include "player/state/reset.h"
#include "player/state/service_scale.h"
#include "gameplay/course/course_input.h"
#include "services/game/game_services_data.h"
#include "frontend/scenes/scene_lifetime.h"

struct mission39_cleanup {
 struct shared_fixture *scope;
 struct ssx3_game_services_data *data;
 uint8_t values[3][10][7];
 int32_t order[6],inverse_order[6];
 int input_owned,first_error;
};
static int mission39_retire(void *payload)
{
 struct mission39_cleanup *c=payload;struct player_speech_fixture *f=c->scope->f;
 struct ssx3_player_manager *m=f->game.players;int e;
 if(m->course_reset_stage){e=ssx3_player_manager_cancel_course_reset(m);if(e&&e!=EBUSY&&e!=EAGAIN&&!c->first_error)c->first_error=e;if(m->course_reset_stage)return e?e:EBUSY;}
 if(m->mission_construct.stage){e=ssx3_player_manager_construct_mission_abort(m);if(e&&e!=EBUSY&&e!=EAGAIN&&!c->first_error)c->first_error=e;if(m->mission_construct.stage)return e?e:EBUSY;}
 if(m->mission_count){e=ssx3_player_manager_retire_mission(m);if(e&&e!=EBUSY&&e!=EAGAIN&&!c->first_error)c->first_error=e;if(m->mission_count)return e?e:EBUSY;}
 if(c->input_owned&&f->game.course_input){e=ssx3_native_gameplay_close_course_input(&f->game);if(e)return e;}
 memcpy(c->data->current_values,c->values,sizeof c->values);
 memcpy(c->data->mode_selection->order,c->order,sizeof c->order);
 memcpy(c->data->mode_selection->inverse_order,c->inverse_order,sizeof c->inverse_order);
 if(c->first_error&&!c->scope->first_error)shared_fixture_fail(c->scope,c->first_error);
 free(c);return 0;
}
static int player_mission39_probe(struct shared_fixture *scope)
{
 if(!scope||!scope->f||!scope->banks||scope->body_payload||scope->body_retire)return EINVAL;
 struct player_speech_fixture *f=scope->f;struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
 if(!m||m->human_count!=1||m->player_count!=1||m->mission_count||!m->owned_humans[0]||!data||!data->mode_selection)return EBUSY;
 struct mission39_cleanup *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->scope=scope;c->data=data;memcpy(c->values,data->current_values,sizeof c->values);
 memcpy(c->order,data->mode_selection->order,sizeof c->order);memcpy(c->inverse_order,data->mode_selection->inverse_order,sizeof c->inverse_order);
 scope->body_payload=c;scope->body_retire=mission39_retire;
 unsigned module=f->game.player_borrowers,world=f->world.player_borrowers,sound=f->sound->process->player_borrowers;
 size_t spatial=f->world.spatial.query_owners,focus=m->focus->count;
 struct ssx3_replay_input_channel *replay0=f->game.replay->input.channels[0],*replay1=f->game.replay->input.channels[1];
 uint32_t tick=m->tick;int done=0;double deadline=active_draw_time()+60.0;
 #define M39(x) do{if(!(x)){e=EIO;fprintf(stderr,"MISSION39_STOP line=%d stage=%u load=%d error=%d\n",__LINE__,m->mission_construct.stage,m->mission_construct.owner?ssx3_player_mission_player(m->mission_construct.owner)->load_state:-1,e);goto out;}}while(0)
 if(!f->game.course_input){
  e=ssx3_player_manager_construct_mission(m,services,&done);
  M39(e==ENODATA&&!done&&m->mission_construct.stage==1&&!m->mission_construct.owner);
  e=ssx3_player_manager_construct_mission_abort(m);M39(e==ENODATA&&!m->mission_construct.stage);
  e=ssx3_native_gameplay_open_course_input(&f->game);c->input_owned=f->game.course_input!=NULL;if(e)goto out;
 }

 M39(ssx3_native_gameplay_course_input_ready(&f->game));
 for(;;){
  e=ssx3_player_manager_construct_mission(m,services,&done);if(e)goto out;
  M39(!done&&m->mission_construct.stage&&m->tick==tick&&m->mission_count==0);
  struct ssx3_player *p=ssx3_player_mission_player(m->mission_construct.owner);
  M39(p&&ssx3_player_manager_frame(m,&done)==EBUSY&&!done&&!m->frame.active);
  int pending=0;for(size_t i=0;i<40;i++)if(p->scene_load.assets.records[i].operation)pending=1;
  if(pending)break;
  e=shared_fixture_pump(f,scope->banks);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }
 do{e=ssx3_player_manager_construct_mission_abort(m);if(!m->mission_construct.stage)break;
  if(e!=EBUSY&&e!=EAGAIN)goto out;e=shared_fixture_pump(f,scope->banks);if(e)goto out;
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }while(1);
 if(e)goto out;
 M39(!m->mission_count&&m->player_count==1&&m->tick==tick&&f->game.player_borrowers==module&&f->world.player_borrowers==world&&f->sound->process->player_borrowers==sound&&f->world.spatial.query_owners==spatial&&m->focus->count==focus&&f->game.replay->input.channels[0]==replay0&&f->game.replay->input.channels[1]==replay1);
 fprintf(stderr,"MISSION39_ABORT_REUSE_PASS real_pending_operation joined_abort\n");
 for(;;){
  done=0;e=ssx3_player_manager_construct_mission(m,services,&done);if(e)goto out;
  if(done)break;
  M39(m->mission_construct.stage&&m->mission_count==0&&m->tick==tick);
  int frame_done=0;M39(ssx3_player_manager_frame(m,&frame_done)==EBUSY&&!frame_done);
  e=shared_fixture_pump(f,scope->banks);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }
 M39(m->mission_count==1&&m->player_count==2&&m->mission_riders[0]&&m->tick==tick);
 fprintf(stderr,"MISSION39_FACTORY_PASS loaded_published_no_premature_tick\n");
 struct ssx3_player *p=ssx3_player_mission_player(m->mission_riders[0]);
 struct ssx3_menu_mesh_scene *scene=p&&p->scene_lifetime?ssx3_menu_scene_lifetime_scene(p->scene_lifetime):NULL;
 float scale=0;e=ssx3_player_service_scale(characters,data->mode_selection,1,&scale);if(e)goto out;
 M39(p&&m->players[1]==p&&p->manager_owner==m&&p->load_state==7&&scene&&scene->ready&&scene->groups&&scene->group_count&&p->motion.rider&&p->motion.rider->configured&&p->load_prefix.service_scale==scale&&scene->scale[0]==scale&&scene->scale[1]==scale&&scene->scale[2]==scale&&scene->scale[3]==1.0f);
 fprintf(stderr,"MISSION39_SCALE_PASS real_scene_service_scale_rider_collision\n");
 do{e=ssx3_player_manager_reset_for_course(m,services,0);if(e!=EBUSY||m->course_reset_error)break;
  e=shared_fixture_pump(f,scope->banks);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }while(1);
 if(e)goto out;M39(!m->course_reset_stage&&!p->reset.failure&&p->load_state==7);
 fprintf(stderr,"MISSION39_RESET_PASS manager_course_reset\n");
 do{e=ssx3_player_manager_retire_mission(m);if(!m->mission_count)break;
  if(e!=EBUSY&&e!=EAGAIN)goto out;e=shared_fixture_pump(f,scope->banks);if(e)goto out;
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }while(1);
 if(e)goto out;
 M39(m->player_count==1&&!m->mission_riders[0]&&!m->players[1]&&f->game.player_borrowers==module&&f->world.player_borrowers==world&&f->sound->process->player_borrowers==sound&&f->world.spatial.query_owners==spatial&&m->focus->count==focus&&f->game.replay->input.channels[0]==replay0&&f->game.replay->input.channels[1]==replay1);
 fprintf(stderr,"MISSION39_PASS real_pending_abort reuse loaded_scene service_scale rider_collision course_reset retire no_selected_frame\n");
 e=0;
 out:
 if(e)shared_fixture_fail(scope,e);
 {int cleanup=scope->body_retire(scope->body_payload);if(!cleanup){scope->body_retire=NULL;scope->body_payload=NULL;}if(!e)e=cleanup;}
 #undef M39
 return e;
}

static int player_mission39_two_probe(struct shared_fixture *scope)
{
 if(!scope||!scope->f||!scope->banks||scope->body_payload||scope->body_retire)return EINVAL;
 struct player_speech_fixture *f=scope->f;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(f->sound->process->services,&characters,&data);if(e)return e;
 if(!data||!data->mode_selection||!f->game.players||f->game.players->human_count!=2)return EINVAL;
 struct mission39_cleanup *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->scope=scope;c->data=data;
 memcpy(c->values,data->current_values,sizeof c->values);
 memcpy(c->order,data->mode_selection->order,sizeof c->order);
 memcpy(c->inverse_order,data->mode_selection->inverse_order,sizeof c->inverse_order);
 scope->body_payload=c;scope->body_retire=mission39_retire;
 if(!f->game.course_input){e=ssx3_native_gameplay_open_course_input(&f->game);c->input_owned=f->game.course_input!=NULL;if(e)goto out;}
 e=player_mission28_probe(f,scope->banks,0);
 if(!e)fprintf(stderr,"MISSION39_TWO_PASS real_two_Human_Replay_full_decline_partial_load_abort_reuse_controller_retirement\n");
out:
 if(e)shared_fixture_fail(scope,e);
 {int cleanup=scope->body_retire(scope->body_payload);if(!cleanup){scope->body_retire=NULL;scope->body_payload=NULL;}if(!e)e=cleanup;}
 return e;
}
