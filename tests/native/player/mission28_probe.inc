#include "player/state/mission.h"
#include "player/state/lifecycle.h"
#include "gameplay/course/course_input.h"
#include "services/game/game_services_data.h"
#include "physics/control/input.h"
static int player_mission28_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks,int enclosing_frame)
{
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
 if(!data||!data->mode_selection||!characters||m->human_count!=2||m->player_count!=2)return EINVAL;
 uint8_t values[3][10][7];int32_t order[6],inverse[6];
 memcpy(values,data->current_values,sizeof values);memcpy(order,data->mode_selection->order,sizeof order);
 memcpy(inverse,data->mode_selection->inverse_order,sizeof inverse);
 struct ssx3_native_game_action_owner *actions=f->game.process->frontend->actions;
 unsigned module=f->game.player_borrowers,world=f->world.player_borrowers;
 unsigned sound=f->sound->process->player_borrowers,bindings=actions->player_borrowers;
 size_t spatial=f->world.spatial.query_owners,focus=m->focus->count;
 uint32_t tick=m->tick;int32_t count=m->player_count;
 struct ssx3_replay_input_channel *channels[2]={f->game.replay->input.channels[0],f->game.replay->input.channels[1]};
 struct ssx3_course_input_controller *held=NULL;struct ssx3_native_ui_controller *view=NULL;
 int done=0;double deadline=active_draw_time()+60.0;
 #define M28_REQUIRE(x) do{if(!(x)){fprintf(stderr,"MISSION28_FAILURE line=%d error=%d stage=%u child=%d\n",__LINE__,e,m->mission_construct.stage,m->mission_construct.owner!=NULL);e=EIO;goto cleanup;}}while(0)
 M28_REQUIRE(channels[0]&&channels[1]&&ssx3_native_gameplay_course_input_ready(&f->game));
 f->stage="mission28 partial Mission load and real abort";
 for(unsigned attempt=0;attempt<2;attempt++){
  done=0;e=ssx3_player_manager_construct_mission(m,services,&done);
  if(e)goto cleanup;
  M28_REQUIRE(!done&&m->mission_construct.stage==9&&m->mission_construct.owner);
  struct ssx3_mission_rider *owner=m->mission_construct.owner;
  struct ssx3_player *p=ssx3_player_mission_player(owner);
  M28_REQUIRE(p&&p!=m->humans[0]&&p!=m->humans[1]&&p->physics.constructed&&p->load_state<7&&
   p->scene_load.scene&&p->focus_box&&p->metrics&&!p->manager_owner&&m->players[count]==p&&
   p->input&&p->input->controls->count==0&&p->input->actions==m->humans[0]->input->actions&&
   ssx3_native_gameplay_course_input_controller_live(owner->controller_loan)&&!owner->human.replay_input&&
   m->mission_count==0&&!m->mission_riders[0]&&m->player_count==count&&m->tick==tick&&
   m->focus->count==focus+1&&f->game.player_borrowers==module+1&&f->world.player_borrowers==world+1&&
   f->sound->process->player_borrowers==sound+1&&f->world.spatial.query_owners==spatial+1&&
   f->game.replay->input.channels[0]==channels[0]&&f->game.replay->input.channels[1]==channels[1]);
  struct ssx3_replay_input_record packet;
  e=ssx3_player_input_encode(p->input,6,&packet);M28_REQUIRE(!e);
  M28_REQUIRE(ssx3_player_manager_frame(m,&done)==EBUSY&&!done&&!m->frame.active&&m->tick==tick);
  M28_REQUIRE(ssx3_player_manager_retire_human(m,1)==EBUSY&&
   ssx3_native_gameplay_close_course_input(&f->game)==EBUSY&&
   ssx3_native_gameplay_close_views(&f->game)==EBUSY&&
   ssx3_native_gameplay_close_replay(&f->game)==EBUSY&&
   ssx3_player_reset(m->humans[0],&f->reset)==EBUSY);
  do{
   e=ssx3_player_manager_construct_mission_abort(m);if(!m->mission_construct.stage)break;
   if(e!=EBUSY&&e!=EAGAIN)goto cleanup;
   ssx3_native_renderer_frame(f->reset.renderer,banks);
   if(ssx3_renderer_has_error(f->reset.renderer)){e=EIO;goto cleanup;}
   e=active_draw_pump(f);if(e)goto cleanup;
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto cleanup;}
  }while(1);
  M28_REQUIRE(!e&&!m->mission_construct.owner&&m->tick==tick&&m->mission_count==0&&
   m->player_count==count&&!m->players[count]&&m->focus->count==focus&&
   f->game.player_borrowers==module&&f->world.player_borrowers==world&&
   f->sound->process->player_borrowers==sound&&f->world.spatial.query_owners==spatial&&
   actions->player_borrowers==bindings&&f->game.replay->input.channels[0]==channels[0]&&f->game.replay->input.channels[1]==channels[1]);
 }
 memcpy(data->current_values,values,sizeof values);memcpy(data->mode_selection->order,order,sizeof order);
 memcpy(data->mode_selection->inverse_order,inverse,sizeof inverse);
 if(enclosing_frame){
  f->stage="mission28 Human frame reuse after actual Mission abort";
  e=manager28_pump_frame(f,&done);M28_REQUIRE(!e&&done&&m->tick==tick+1u);
 }
 f->stage="mission28 stopped controller retained through last native loan";
 e=ssx3_native_gameplay_course_input_acquire_controller(&f->game,&held,&view);M28_REQUIRE(!e&&held&&view);
 e=ssx3_native_gameplay_close_course_input(&f->game);M28_REQUIRE(!e&&!f->game.course_input&&
  !ssx3_native_gameplay_course_input_controller_live(held)&&view->controls->count==0&&actions->player_borrowers==bindings);
 e=ssx3_native_gameplay_course_input_release_controller(&held);M28_REQUIRE(!e&&!held&&actions->player_borrowers+1u==bindings);
 e=ssx3_native_gameplay_open_course_input(&f->game);M28_REQUIRE(!e&&ssx3_native_gameplay_course_input_ready(&f->game)&&actions->player_borrowers==bindings);
 fprintf(stderr,"MISSION28_OWNER_PASS real11020_Human_base Replay_full_decline typed_EE1A0_controller partial_load frame_retirement_exclusion abort_reuse2 controller_stop_last_loan_release no_selected_frame_claim\n");
 e=0;
 cleanup:
 while(m->mission_construct.stage){
  int c=ssx3_player_manager_construct_mission_abort(m);if(!m->mission_construct.stage){if(!e)e=c;break;}
  if(c!=EBUSY&&c!=EAGAIN){if(!e)e=c?c:EBUSY;break;}
  ssx3_native_renderer_frame(f->reset.renderer,banks);
  c=active_draw_pump(f);if(c||ssx3_renderer_has_error(f->reset.renderer)){if(!e)e=c?c:EIO;break;}
  if(active_draw_time()>deadline){if(!e)e=ETIMEDOUT;break;}
 }
 if(held){int c=ssx3_native_gameplay_course_input_release_controller(&held);if(!e)e=c;}
 memcpy(data->current_values,values,sizeof values);memcpy(data->mode_selection->order,order,sizeof order);
 memcpy(data->mode_selection->inverse_order,inverse,sizeof inverse);
 #undef M28_REQUIRE
 return e;
}
