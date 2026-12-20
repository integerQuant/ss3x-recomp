#include "player/animation/sound.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "gameplay/world/world.h"
#include "gameplay/course/course.h"
#include "physics/routes/ai_paths.h"
#include "player/manager/manager.h"
#include "player/physics/step.h"
#include "player/manager/frame.h"
#include "services/process/actor.h"
#include "physics/control/manager_empty.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "player/state/lifecycle.h"
#include "player/manager/selection.h"
#include "player/manager/rules.h"
#include "frontend/riders/character_process.h"
#include "gameplay/metrics/metrics.h"
#include "services/modes/mode_result_records.h"
#include "player/state/reset.h"
#include "audio/process/sound_process.h"
#include "frontend/startup/owner.h"
#include "physics/control/human.h"
#include "player/state/owner.h"
#include "gameplay/session/ordering.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "services/process/process_callbacks.h"
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <stdatomic.h>
static atomic_uint_fast64_t next_physics_generation=1;
static void danger_construct(struct ssx3_danger_manager *danger,struct ssx3_player_manager *manager)
{
 danger->frame_cancel=(struct ssx3_runtime_cancel){0};
 for(unsigned i=0;i<64;i++){
  danger->identifiers[i]=-1;danger->states[i]=2;
  danger->secondary[i].identifier=-1;
  danger->secondary[i].next=i+1<64?&danger->secondary[i+1]:NULL;
 }
 danger->free_list=&danger->secondary[0];danger->active=NULL;danger->count=0;
 for(unsigned i=0;i<6;i++)danger->group_count[i]=danger->group_state[i]=0;
 danger->registration_error=0;danger->frame_stage=0;danger->frame_world=NULL;danger->frame_actors=NULL;danger->frame_grid=NULL;danger->frame_dynamic=NULL;danger->flags=0;danger->avalanche_count=0;danger->avalanche_borrowers=0;danger->context=manager; /* 1AA70 stores the parent at +0. */
}
int ssx3_player_manager_construct(struct ssx3_player_manager *manager,struct ssx3_native_gameplay_state *gameplay)
{
 if(!manager||!gameplay||!gameplay->constructed)return EINVAL;
 if(manager->constructed)return EBUSY;
 if(manager->domain_timing.owner)return EBUSY;
 uint_fast64_t generation=atomic_load(&next_physics_generation);
 for(;;){if(generation==UINT64_MAX)return EOVERFLOW;
  if(atomic_compare_exchange_weak(&next_physics_generation,&generation,generation+1))break;}
 manager->physics_generation=generation;
 const char *trace=getenv("SSX3_RACE_TRACE");
 manager->trace_race=trace&&trace[0]=='1'&&!trace[1];
 manager->trace_finish=manager->trace_race||getenv("SSX3_NATIVE_TEST_HUD47_FINISH_TRACE")!=NULL;
 manager->physics_epoch=1;manager->physics_steps=0;manager->physics_since_legacy=0;manager->literal_inputs_cancelled=manager->deferred_controls_cancelled=0;
 memset(&manager->domain_timing,0,sizeof manager->domain_timing);
 ssx3_player_computer_receipts_clear(manager);ssx3_player_ground_receipts_clear(manager);
 memset(&manager->cancellations,0,sizeof manager->cancellations);
 manager->contact_dispatching=manager->physics_tick_present=0;manager->last_physics_tick=0;manager->contact_sequence=manager->contact_completed=0;
 manager->constructed=1;manager->construction_error=0;manager->gameplay=gameplay;manager->vibration_error=0;manager->frame_executing=0;manager->frame_operation=NULL;
 manager->focus=malloc(sizeof *manager->focus);
 if(manager->focus)ssx3_player_focus_list_construct(manager->focus);
 else manager->construction_error=ENOMEM;
 /*13780 still performs the second allocation when the first declined. */
 manager->danger=malloc(sizeof *manager->danger);
 if(manager->danger)danger_construct(manager->danger,manager);
 else if(!manager->construction_error)manager->construction_error=ENOMEM;
 manager->ranking_kind=0;manager->state=0;manager->state_flag_15=0;return manager->construction_error;
}
/* 11E30 stores ranking mode and the actual Player +164 fields. */
int ssx3_player_manager_set_ranking(struct ssx3_player_manager *m,int32_t kind)
{
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||!m->constructed)return EINVAL;
 if(m->populated_init.stage)return EBUSY;
 if(m->state3_preframe.stage||m->state3_input.stage||m->state3_control.stage||m->state3_animation.stage||(m->state3_pose_frame.stage||m->cancellations.pose.active)||m->state3_course_progress.stage||m->state3_effect_frame.stage||m->state3_post_effects.stage||m->state3_wake_frame.stage||m->state3_spark_frame.stage||m->mission_construct.stage||m->frame.active||m->state3_physics_effects.active||m->state3_through_physics_effects.stage)return EBUSY;
 if(m->player_count<0||m->player_count>6)return ERANGE;
 m->ranking_kind=kind;
 for(int32_t i=0;i<m->player_count;i++){if(!m->players[i])return ENODATA;m->players[i]->course_rank_164=kind?i:0;}
 return 0;
}

void ssx3_player_manager_bind_state(struct ssx3_player_manager *manager,int32_t requested)
{
 if((uint32_t)requested-1u<7u){
  static const char *const names[7]={"GameInit","Freeride","PreRace","Countdown","Race","EndRace","Shutdown"};
  manager->state=requested;manager->current_phase=requested;manager->state_name=names[(unsigned)requested-1u];
 }
}
void ssx3_player_manager_set_state(struct ssx3_player_manager *manager,int32_t requested)
{
 if(manager->state==requested)return;
 manager->previous_state=manager->state;manager->previous_phase=manager->current_phase;
 if((uint32_t)requested-1u<7u)ssx3_player_manager_bind_state(manager,requested);
 else{manager->state=0;manager->current_phase=0;manager->state_name=NULL;}
}
uint32_t ssx3_player_manager_tick(const struct ssx3_player_manager *manager){return manager->tick;}
int ssx3_player_manager_adopt_human(struct ssx3_player_manager *m,struct ssx3_player_human **slot)
{
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||!slot||!*slot||!m->constructed||m->construction_error)return EINVAL;
 if(m->populated_init.stage||m->contact_dispatching||m->sound_start_borrowers||m->state3_preframe.stage||m->state3_input.stage||m->state3_control.stage||m->state3_animation.stage||(m->state3_pose_frame.stage||m->cancellations.pose.active)||m->state3_course_progress.stage||m->state3_effect_frame.stage||m->state3_post_effects.stage||m->state3_wake_frame.stage||m->state3_spark_frame.stage||m->mission_construct.stage||m->frame.active||m->state3_physics_effects.active||m->state3_through_physics_effects.stage)return EBUSY;
 struct ssx3_player_human *h=*slot;struct ssx3_player *p=&h->player;
 if(ssx3_player_human_gameplay(h)!=m->gameplay)return EINVAL;
 if(p->manager_owner||p->load_state!=7||p->load_reset_pending||p->load_error||p->reset.failure||!p->input)return EBUSY;
 int32_t i=m->human_count,n=m->player_count;
 if(i<0||i>=2||n<0||n>=6||p->selection_index!=n||p->local_human_index!=i)return ERANGE;
 if(m->owned_humans[i]||m->humans[i]||m->players[n])return EBUSY;
 m->owned_humans[i]=h;m->humans[i]=p;m->players[n]=p;p->manager_owner=m;
 m->human_count=i+1;m->player_count=n+1;*slot=NULL;return 0;
}
int ssx3_player_manager_retire_human_continue(struct ssx3_player_manager *m,unsigned i,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(m&&m->constructed&&m->cancellations.retire_human.active&&m->cancellations.retire_human.index==i)*out=m->cancellations.retire_human.outcome;
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m&&m->gameplay&&m->gameplay->simulation_frame.stage)return EBUSY;
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||i>=2||!m->owned_humans[i])return EINVAL;
 if(m->populated_init.stage)return EBUSY;
 if(m->contact_dispatching||m->sound_start_borrowers||m->state3_prefix_stage||m->state3_preframe.stage||m->state3_input.stage||m->state3_control.stage||m->state3_animation.stage||(m->state3_pose_frame.stage||m->cancellations.pose.active)||m->state3_course_progress.stage||m->state3_effect_frame.stage||m->state3_post_effects.stage||m->state3_wake_frame.stage||m->state3_spark_frame.stage||m->mission_construct.stage||m->frame.active||m->state3_physics_effects.active||m->state3_through_physics_effects.stage||m->transition_reset_stage||m->course_reset_stage||(m->gameplay&&(m->gameplay->state_two.active||m->gameplay->state_three.stage||m->gameplay->state_three_update.stage||m->gameplay->state_service.state_four_stage))||(m->gameplay&&(m->gameplay->state_service.state_one_stage||m->gameplay->state_service.state_one_update_stage))||(i==0&&m->gameplay&&m->gameplay->course_input))return EBUSY;
 struct ssx3_player *p=&m->owned_humans[i]->player;int32_t n=p->selection_index;
 if(m->human_count!=(int32_t)i+1||m->player_count!=n+1||n<0||n>=6||
    m->humans[i]!=p||m->players[n]!=p)return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.retire_human;
 if(c->active&&c->index!=i)return EBUSY;ssx3_runtime_cancel_begin(c,0);c->index=i;
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_human_close_continue(&m->owned_humans[i],&child);ssx3_runtime_cancel_join(c,&child);
 if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
 m->humans[i]=NULL;m->players[n]=NULL;--m->human_count;--m->player_count;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_retire_human(struct ssx3_player_manager *m,unsigned i)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_manager_retire_human_continue(m,i,&out);return out.operation_error?out.operation_error:e;
}
/* 556B0: caller has already acquired kind8. 4AB40 selects the profile
 * before the process byte is tested, even when records are suppressed. */
static int update_player_records_556b0(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,unsigned index,struct ssx3_player *p)
{
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
 int32_t profile;if(!ssx3_character_selected_category(characters,index,&profile))return EINVAL;
 if(profile<0)return ERANGE;
 if(((characters->active_selections[18]>>8)&255u)==0&&profile<2){
  if(!p||!p->metrics)return ENODATA;
  return ssx3_mode_result_update_records(characters,&m->gameplay->process->game_mode.map_catalog,index,&p->metrics->statistics,-1,-1);
 }
 return 0;
}
int ssx3_player_manager_commit_and_reset_metrics(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,unsigned *index,unsigned *phase)
{
 if(!m||!m->constructed||!services||!index||!phase)return EINVAL;
 if(m->shutdown_stage||m->populated_init.stage)return EBUSY;
 if((m->state3_pose_frame.stage||m->cancellations.pose.active)&&!m->frame.active)return EBUSY;
 if(m->frame.active){
  if(!m->frame_executing||m->frame.error||!m->frame_operation||!m->gameplay||!m->gameplay->process||
     !m->gameplay->process->callbacks||!ssx3_process_callbacks_is_actor(m->gameplay->process->callbacks)||
     !ssx3_native_actor_operation_current(m->gameplay->process->callbacks->actor,m->frame_operation))return EBUSY;
 }
 if(m->player_count<0||m->player_count>6||*index>(unsigned)m->player_count||*phase>2)return ERANGE;
 while(*index<(unsigned)m->player_count){
  int e=0;
  if(!*phase){int present=0;e=ssx3_game_services_kind_access(services,8,&present);if(e)return e;*phase=1;}
  if(*phase==1){struct ssx3_player *player=m->players[*index];if(!player||!player->metrics)return ENODATA;
   e=update_player_records_556b0(m,services,*index,player);if(e)return e;*phase=2;}
  struct ssx3_player *player=m->players[*index];if(!player||!player->metrics)return ENODATA;
  ssx3_rider_metrics_reset(player->metrics);++*index;*phase=0;
 }
 return 0;
}
/* 13DC0 manager destruction: commit each real Player's record first,
 * then Humans, Missions, Computers and ComputerActors in Source order.
 * Common slots are cleared as each child dies to avoid dangling native
 * pointers; counts remain stable until the Source count stores at 13E50. */
int ssx3_player_manager_shutdown_roster_continue(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,struct ssx3_native_file_channel *files,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(m&&m->constructed&&m->cancellations.roster.active)*out=m->cancellations.roster.outcome;
 if(m&&m->gameplay&&m->gameplay->simulation_frame.stage)return EBUSY;
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->process||!services||!files)return EINVAL;
 if(ssx3_player_manager_roster_cancellation_conflict(m))return EBUSY;
 if(m->populated_init.stage||m->mission_construct.stage||m->phase_construct.kind||m->phase_retire_kind||m->phase_rebuild_owner||m->mission_retire_owner||m->mission_construct_owner||m->course_reset_stage||m->contact_dispatching||m->sound_start_borrowers||m->gameplay->course_input)return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.roster;ssx3_runtime_cancel_begin(c,0);
 *out=c->outcome;
 if(m->domain_timing.owner){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_player_manager_domain_end90(m,m->domain_timing.owner,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
 }
 if(m->player_count<0||m->player_count>6||m->human_count<0||m->human_count>2||
    m->computer_count<0||m->computer_count>5||m->computer_actor_count<0||m->computer_actor_count>5||m->mission_count<0||m->mission_count>1)return ssx3_runtime_cancel_pending(c,out,ERANGE);
 if(!m->shutdown_stage)m->shutdown_stage=1;
 if(m->shutdown_stage==1){
  while(m->shutdown_index<(unsigned)m->player_count){
   unsigned i=m->shutdown_index;struct ssx3_player *p=m->players[i];if(!p)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   int present=0,e=ssx3_game_services_kind_access(services,8,&present);
   if(!e)e=update_player_records_556b0(m,services,i,p);
   if(e&&!c->outcome.operation_error)c->outcome.operation_error=e;
   ++m->shutdown_index;
  }
  m->shutdown_index=0;m->shutdown_stage=2;
 }
 if(m->shutdown_stage==2){
  if(c->cursor==0){while(c->index<(unsigned)m->player_count){
    struct ssx3_player *p=m->players[c->index];if(!p)return ssx3_runtime_cancel_pending(c,out,ENODATA);
    if(p->load_finalizing)return ssx3_runtime_cancel_pending(c,out,EBUSY);
    struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_quiesce_gameplay_continue(p,&child);
    ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
    ++c->index;
   }c->index=0;c->cursor=1;
  }
  while(m->shutdown_index<(unsigned)m->human_count){
   unsigned i=m->shutdown_index;struct ssx3_player *p=m->humans[i];
   if(!p||!m->owned_humans[i])return ssx3_runtime_cancel_pending(c,out,ENODATA);
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_human_close_continue(&m->owned_humans[i],&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
   m->humans[i]=NULL;for(unsigned j=0;j<6;j++)if(m->players[j]==p)m->players[j]=NULL;
   ++m->shutdown_index;
  }
  m->shutdown_index=0;m->shutdown_stage=3;
 }
 if(m->shutdown_stage==3){
  if(m->mission_count){
   struct ssx3_player *p=ssx3_player_mission_player(m->mission_riders[0]);if(!p)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_mission_close_continue(&m->mission_riders[0],&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
   for(unsigned j=0;j<6;j++)if(m->players[j]==p)m->players[j]=NULL;
   --m->player_count;m->mission_count=0;
  }
  m->state_flag_8d=0;m->shutdown_stage=4;
 }
 if(m->shutdown_stage==4||m->shutdown_stage==5){
  for(;m->shutdown_stage<=5;m->shutdown_stage++,m->shutdown_index=0){
   int actor=m->shutdown_stage==5;int32_t count=actor?m->computer_actor_count:m->computer_count;
   struct ssx3_player **players=actor?m->computer_actors:m->computers;
   struct ssx3_player_computer **owners=actor?m->owned_computer_actors:m->owned_computers;
   while(m->shutdown_index<(unsigned)count){
    unsigned i=m->shutdown_index;struct ssx3_player *p=players[i];if(!p||!owners[i]||ssx3_player_computer_player(owners[i])!=p)return ssx3_runtime_cancel_pending(c,out,ENODATA);
    struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_computer_close_continue(&owners[i],&child);ssx3_runtime_cancel_join(c,&child);
    if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
    players[i]=NULL;for(unsigned j=0;j<6;j++)if(m->players[j]==p)m->players[j]=NULL;
    ++m->shutdown_index;
   }
   /* 11500/11560 each subtract their category and clear its own flag. */
   m->player_count-=count;
   if(actor){m->computer_actor_count=0;m->state_flag_8c=0;}
   else {m->computer_count=0;m->state_flag_15=0;}
  }
 }
 if(m->shutdown_stage==6){
  /* 13E50 clears +7C and +78, then 132C0 retires the live animation
   * source and its bank registration; +74 is stored only after success. */
  m->human_count=m->player_count=0;
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_shutdown_initialization_continue(m,files,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
  m->ranking_kind=0;
 }
 m->shutdown_stage=m->shutdown_index=0;m->shutdown_error=0;return ssx3_runtime_cancel_complete(c,out);
}

int ssx3_player_manager_shutdown_roster(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,struct ssx3_native_file_channel *files)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_manager_shutdown_roster_continue(m,services,files,&out);return out.operation_error?out.operation_error:e;
}

int ssx3_player_manager_close(struct ssx3_player_manager *manager)
{
 if(manager&&manager->gameplay&&manager->gameplay->simulation_frame.stage)return EBUSY;
 if(!manager)return EINVAL;
 if(!manager->constructed)return 0;
 if(manager->domain_timing.owner)return EBUSY;
 if(ssx3_player_manager_cancellation_busy(manager))return EBUSY;
 if(manager->shutdown_stage)return EBUSY;
 if(manager->populated_init.stage)return EBUSY;
 if((manager->gameplay&&(manager->gameplay->course_input||manager->gameplay->state_service.state_one_stage||manager->gameplay->state_service.state_one_update_stage))||manager->course_reset_stage||manager->mission_construct.stage||manager->phase_construct.kind||manager->phase_retire_kind||manager->phase_rebuild_owner||manager->mission_retire_owner||manager->mission_construct_owner||manager->phase_rebuild_stage||manager->phase_append_stage||
    manager->contact_dispatching||manager->sound_start_borrowers||manager->state3_prefix_stage||manager->state3_preframe.stage||manager->state3_input.stage||manager->state3_control.stage||manager->state3_animation.stage||(manager->state3_pose_frame.stage||manager->cancellations.pose.active)||manager->state3_course_progress.stage||manager->state3_effect_frame.stage||manager->state3_post_effects.stage||manager->state3_wake_frame.stage||manager->state3_spark_frame.stage||manager->mission_construct.stage||manager->frame.active||manager->state3_physics_effects.active||manager->state3_through_physics_effects.stage||manager->transition_reset_stage||(manager->gameplay&&(manager->gameplay->state_two.active||manager->gameplay->state_three.stage||manager->gameplay->state_three_update.stage||manager->gameplay->state_service.state_four_stage))||manager->actor_registry_borrowers||(manager->gameplay&&manager->gameplay->player_borrowers)||
    manager->player_count||manager->human_count||manager->computer_count||
    manager->computer_actor_count||manager->mission_count)return EBUSY;
 for(unsigned i=0;i<6;i++)if(manager->players[i])return EBUSY;
 for(unsigned i=0;i<5;i++)if(manager->owned_computers[i]||manager->owned_computer_actors[i])return EBUSY;
  for(unsigned i=0;i<2;i++)if(manager->humans[i]||manager->owned_humans[i])return EBUSY;
 if(manager->focus&&(manager->focus->snapshot_active||manager->focus->count||manager->focus->frame.stage||manager->focus->state))return EBUSY;
 if(manager->danger&&(manager->danger->avalanche_borrowers||manager->danger->frame_stage))return EBUSY;
 if(manager->animation.owner.registry||manager->ai_paths_world_borrowers)return EBUSY;
 if(manager->ai_paths){int e=ssx3_ai_paths_detach_manager(manager->ai_paths,manager);if(e)return e;}
 free(manager->danger);free(manager->focus);manager->danger=NULL;manager->focus=NULL;
 manager->gameplay=NULL;manager->constructed=0;return 0;
}

int ssx3_player_manager_initialize_proximity(struct ssx3_player_manager *m)
{
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||!m->constructed)return EINVAL;
 if((m->state3_pose_frame.stage||m->cancellations.pose.active))return EBUSY;
 if(m->player_count<0||m->player_count>6)return ERANGE;
 for(int32_t i=0;i<m->player_count;i++)if(!m->players[i])return ENODATA;
 for(int32_t i=0;i<m->player_count;i++){
  struct ssx3_player *p=m->players[i];
  for(int32_t j=0;j<6;j++){
   struct ssx3_player_proximity *n=&p->proximity[j];
   /*Original1EF40 tests the owning Player i, not the target j. */
   n->active=i!=j&&j<m->player_count&&p->load_state==7;
   if(j<m->player_count)n->other_human=ssx3_player_view_icon_class(m->players[j]);
   uint32_t distance=UINT32_C(0x501502f9);memcpy(&n->distance,&distance,4);
   n->heading=0.0f;n->value_9c=n->collision_tick=n->value_a4=n->reaction_tick=0;n->contact=0;
  }
  ssx3_gameplay_ordering_capture_course_baseline(p);p->reset.value_150=-1;
 }
 return 0;
}

/*13110/13190. Human/derived virtual-base offsets are decoded by their
 * native owner; +874/+878 in those calls are common Player +84C/+850. */
int ssx3_player_manager_clear_frame_gate(struct ssx3_player_manager *m,int actors)
{
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||!m->constructed||(actors!=0&&actors!=1)||!m->gameplay||!m->gameplay->world||
    !m->gameplay->world->render||!m->gameplay->world->render->renderer)return EINVAL;
 if(m->populated_init.stage||(m->frame.active&&m->frame.domain))return EBUSY;
 if((m->state3_pose_frame.stage||m->cancellations.pose.active))return EBUSY;
 int32_t count=actors?m->computer_actor_count:m->computer_count;
 struct ssx3_player **players=actors?m->computer_actors:m->computers;
 if(count<0||count>5)return ERANGE;
 if(actors)m->state_flag_8c=0;else m->state_flag_15=0;
 for(int32_t i=0;i<count;i++){
  struct ssx3_player *p=players[i];if(!p)return ENODATA;
  if(p->source_flag_84c){
   p->source_flag_84c=0;p->source_frame_850=-1;
   /*33A670 is the renderer published at E1BE9; virtual+1C8/1C32B0
    * returns its +771C frame number, not a timer-delivery counter. */
   uint32_t bits=(uint32_t)m->gameplay->world->render->renderer->source_frame_number+4u;
   memcpy(&p->source_frame_850,&bits,sizeof bits);
  }
 }
 return 0;
}

int ssx3_player_manager_frame_gate_ready(const struct ssx3_player_manager *m,int actor,int *ready)
{
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||!ready||!m->constructed||(actor!=0&&actor!=1))return EINVAL;
 if(m->populated_init.stage)return EBUSY;
 int32_t count=actor?m->computer_actor_count:m->computer_count;
 struct ssx3_player *const *players=actor?m->computer_actors:m->computers;
 if(count<0||count>5)return ERANGE;
 if(!count){*ready=1;return 0;}
 if(!m->gameplay||!m->gameplay->world||!m->gameplay->world->render||
    !m->gameplay->world->render->renderer)return ENODATA;
 int32_t frame=m->gameplay->world->render->renderer->source_frame_number;int result=1;
 for(int32_t i=0;i<count;i++){
  const struct ssx3_player *p=players[i];if(!p)return ENODATA;
  if(p->source_frame_850==-1||frame<=p->source_frame_850)result=0;
 }
 *ready=result;return 0;
}

int ssx3_player_manager_players_loaded(const struct ssx3_player_manager *m,int *ready)
{
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||!ready||!m->constructed)return EINVAL;
 if(m->populated_init.stage)return EBUSY;
 if(m->player_count<0||m->player_count>6)return ERANGE;
 int result=1;
 for(int32_t i=0;i<m->player_count;i++){
  const struct ssx3_player *p=m->players[i];if(!p)return ENODATA;
  if(p->load_error)return p->load_error;
  if(p->load_state!=7||p->load_reset_pending)result=0;
 }
 *ready=result;return 0;
}

/* A failed native construction is not replayed. The pending allocation and
 * any earlier riders from this Source loop stay owned until cancel consumes
 * their real resumable destructors. Service/selection writes already made are
 * not rolled back. */
static int cancel_phase_construction_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m||!m->constructed)return EINVAL;
 if(m->shutdown_stage)return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.construction;
 int first=m->phase_rebuild_out.operation_error?m->phase_rebuild_out.operation_error:(!m->phase_rebuild_out.cleanup_error&&m->phase_rebuild_error?m->phase_rebuild_error:m->phase_construct.failure);
 ssx3_runtime_cancel_begin(c,first);ssx3_runtime_cancel_cleanup(c,m->phase_rebuild_out.cleanup_error);
 ssx3_runtime_cancel_cleanup(c,m->phase_construct.cleanup_error);
 if(c->cursor==0){
  if(m->mission_construct.stage||m->cancellations.mission_construct.active){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_player_manager_construct_mission_abort_continue(m,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
  }
  if(m->mission_retire_owner==&m->phase_rebuild_stage){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_player_manager_retire_mission_join_owned_continue(m,&m->phase_rebuild_stage,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
  }c->cursor=1;
 }
 if(!m->phase_construct.kind){m->phase_rebuild_stage=0;m->phase_append_stage=0;return ssx3_runtime_cancel_complete(c,out);}
 int actor=m->phase_construct.kind==2;
 struct ssx3_player_computer **owners=actor?m->owned_computer_actors:m->owned_computers;
 struct ssx3_player **category=actor?m->computer_actors:m->computers;
 int32_t *count=actor?&m->computer_actor_count:&m->computer_count;
 if(*count<m->phase_construct.first_count||*count>5)return ssx3_runtime_cancel_pending(c,out,EINVAL);
 if(*count<5&&owners[*count]){
  struct ssx3_player *player=ssx3_player_computer_player(owners[*count]);
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_computer_close_continue(&owners[*count],&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
  if(owners[*count])return ssx3_runtime_cancel_pending(c,out,EINVAL);
  if(m->phase_construct.next>=0&&m->phase_construct.next<6&&m->players[m->phase_construct.next]==player)m->players[m->phase_construct.next]=NULL;
 }
 while(*count>m->phase_construct.first_count){
  int32_t i=*count-1,n=m->phase_construct.first_total+i-m->phase_construct.first_count;
  if(n<0||n>=6||!owners[i]||category[i]!=ssx3_player_computer_player(owners[i])||m->players[n]!=category[i])return ssx3_runtime_cancel_pending(c,out,EINVAL);
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_computer_close_continue(&owners[i],&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
  if(owners[i])return ssx3_runtime_cancel_pending(c,out,EINVAL);
  category[i]=NULL;m->players[n]=NULL;--*count;
 }
 memset(&m->phase_construct,0,sizeof m->phase_construct);m->phase_rebuild_stage=0;m->phase_append_stage=0;
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_cancel_phase_construction_owned_continue(struct ssx3_player_manager *m,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m||!caller)return EINVAL;
 if(m->domain_timing.owner)return EBUSY;
 if(m->phase_rebuild_owner&&m->phase_rebuild_owner!=caller){out->completed=1;return 0;}
 if(!m->phase_rebuild_owner&&caller!=m){out->completed=1;return 0;}
 if(m->phase_rebuild_running||m->phase_construction_cancel_running){if(m->cancellations.construction.active)*out=m->cancellations.construction.outcome;out->pending=0;return EBUSY;}
 struct ssx3_sound_cancel_outcome saved=m->phase_rebuild_out;int error=m->phase_rebuild_error;m->phase_construction_cancel_running=1;int e=cancel_phase_construction_continue(m,out);m->phase_construction_cancel_running=0;
 if(saved.operation_error&&!out->operation_error)out->operation_error=saved.operation_error;if(saved.cleanup_error&&!out->cleanup_error)out->cleanup_error=saved.cleanup_error;
 if(error&&!out->operation_error&&!out->cleanup_error)out->operation_error=error;
 if(out->operation_error||out->cleanup_error)out->pending=0;
 if(out->completed){m->phase_rebuild_owner=NULL;m->phase_rebuild_services=NULL;m->phase_rebuild_error=0;m->phase_rebuild_pending=0;m->phase_rebuild_out=(struct ssx3_sound_cancel_outcome){0};}return e;
}
int ssx3_player_manager_cancel_phase_construction_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{return ssx3_player_manager_cancel_phase_construction_owned_continue(m,m,out);}
int ssx3_player_manager_cancel_phase_construction(struct ssx3_player_manager *m)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_manager_cancel_phase_construction_continue(m,&out);
 return out.operation_error?out.operation_error:e;
}
static int construct_failed(struct ssx3_player_manager *m,int error)
{if(!m->phase_construct.failure)m->phase_construct.failure=error?error:EIO;return m->phase_construct.failure;}

/* 13C60/12910 shared allocation loop. `remaining` is the signed Source
 * subtraction captured at entry, not a fixture-selected number of riders. */
static int construct_computers(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,int actor,int32_t remaining)
{
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m->cancellations.construction.active)return EBUSY;
 unsigned kind=(unsigned)actor+1;int32_t *count=actor?&m->computer_actor_count:&m->computer_count;
 struct ssx3_player_computer **owners=actor?m->owned_computer_actors:m->owned_computers;
 struct ssx3_player **category=actor?m->computer_actors:m->computers;
 if(!m->phase_construct.kind){
  if(remaining<=0)return 0;
  if(*count<0||*count>5||m->player_count<0||m->player_count>6||
     remaining>5-*count||remaining>6-m->player_count)return ERANGE;
  m->phase_construct.kind=kind;m->phase_construct.first_count=*count;
  m->phase_construct.first_total=m->phase_construct.next=m->player_count;
  m->phase_construct.remaining=remaining;m->phase_construct.stage=1;
 }else if(m->phase_construct.kind!=kind)return EBUSY;
 if(m->phase_construct.failure)return m->phase_construct.failure;
 struct ssx3_player_lifecycle_inputs parents;
 if(!m->owned_humans[0])return construct_failed(m,ENODATA);
 int e=ssx3_player_human_lifecycle_inputs_borrow(m->owned_humans[0],&parents);
 if(e)return construct_failed(m,e);
 if(parents.gameplay!=m->gameplay||parents.services!=services)return construct_failed(m,EINVAL);
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return construct_failed(m,e);
 if(characters!=parents.characters||data!=parents.service_data)return construct_failed(m,EINVAL);
 while(m->phase_construct.remaining>0){
  int32_t index=*count,n=m->phase_construct.next;
  if(index<0||index>=5||n<0||n>=6)return construct_failed(m,ERANGE);
  struct ssx3_player *player=NULL;
  if(m->phase_construct.stage==1){
   if(owners[index]||category[index]||m->players[n])return construct_failed(m,EBUSY);
   if(actor){
    /* 12950 reads the two real manager participant words at +20/+24. */
    if(index>1)return construct_failed(m,ENOTSUP);
    m->phase_construct.character=index?m->source_24:m->source_20;
   }else{
    e=ssx3_player_manager_character(characters,data,(unsigned)n,&m->phase_construct.character);
    if(e)return construct_failed(m,e);
   }
   m->phase_construct.stage=2;
  }
  if(m->phase_construct.stage==2){
   e=ssx3_player_computer_create(&owners[index],&parents,actor,1);
   if(e)return construct_failed(m,e);
   if(!owners[index])return construct_failed(m,ENOMEM);
   player=ssx3_player_computer_player(owners[index]);if(!player)return construct_failed(m,ENODATA);
   m->players[n]=player;player->selection_index=n;m->phase_construct.stage=3;
  }
  player=ssx3_player_computer_player(owners[index]);if(!player)return construct_failed(m,ENODATA);
  if(m->phase_construct.stage==3){
   e=ssx3_player_manager_computer_selection(characters,data,(unsigned)n,m->phase_construct.character);
   if(e)return construct_failed(m,e);
   if(actor){e=ssx3_player_manager_set_variant(characters,data,(unsigned)n,0);if(e)return construct_failed(m,e);}
   m->phase_construct.stage=4;
  }
  if(m->phase_construct.stage==4){int native=0;
   if(!ssx3_game_services_commit_current_selection(services,&native))return construct_failed(m,native?native:EIO);
   player->local_human_index=-1;m->phase_construct.stage=5;
  }
  if(m->phase_construct.stage==5){e=ssx3_player_prepare_metrics(player);if(e)return construct_failed(m,e);m->phase_construct.stage=6;}
  if(m->phase_construct.stage==6){
   if(!actor){e=ssx3_player_manager_prepare_computer_values(m,player,services);if(e)return construct_failed(m,e);}
   m->phase_construct.stage=7;
  }
  if(m->phase_construct.stage==7){
   if(!actor){e=ssx3_player_computer_refresh_tuning(owners[index]);if(e)return construct_failed(m,e);}
   m->phase_construct.stage=8;
  }
  if(m->phase_construct.stage==8){
   if(!actor){struct ssx3_native_first_state_process *frontend=m->gameplay->process->frontend;
    if(!frontend)return construct_failed(m,ENODATA);
    e=ssx3_player_manager_apply_rules(player,&frontend->frontend_rules);if(e)return construct_failed(m,e);
    e=ssx3_player_manager_selection_order(&m->gameplay->process->game_mode.selection,(unsigned)n,(unsigned)n);
    if(e)return construct_failed(m,e);
   }
   m->phase_construct.stage=9;
  }
  category[index]=player;player->manager_owner=m;++*count;
  ++m->phase_construct.next;--m->phase_construct.remaining;m->phase_construct.stage=1;
 }
 m->player_count=m->phase_construct.next;memset(&m->phase_construct,0,sizeof m->phase_construct);return 0;
}

static int rebuild_computers(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services)
{
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m&&m->cancellations.construction.active)return EBUSY;
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->process||!services)return EINVAL;
 if(m->populated_init.stage)return EBUSY;
 if(m->contact_dispatching||m->sound_start_borrowers||m->state3_preframe.stage||m->state3_input.stage||m->state3_control.stage||m->state3_animation.stage||(m->state3_pose_frame.stage||m->cancellations.pose.active)||m->state3_course_progress.stage||m->state3_effect_frame.stage||m->state3_post_effects.stage||m->state3_wake_frame.stage||m->state3_spark_frame.stage||m->mission_construct.stage||m->frame.active||m->state3_physics_effects.active||m->state3_through_physics_effects.stage)return EBUSY;
 int e,present,native;
 if(!m->phase_rebuild_stage){m->source_90=0;m->phase_rebuild_stage=1;}
 if(m->phase_rebuild_stage==1){
  if(m->mission_count<0||m->mission_count>1)return ERANGE;
  if(m->mission_count){int retained=0;struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_manager_retire_mission_owned_continue(m,&m->phase_rebuild_stage,&retained,&child);
   if(child.operation_error&&!m->phase_rebuild_out.operation_error)m->phase_rebuild_out.operation_error=child.operation_error;
   if(child.cleanup_error&&!m->phase_rebuild_out.cleanup_error)m->phase_rebuild_out.cleanup_error=child.cleanup_error;
   m->phase_rebuild_pending=child.pending&&!m->phase_rebuild_out.operation_error&&!m->phase_rebuild_out.cleanup_error;
   if(e||!child.completed||child.operation_error||child.cleanup_error)return e?e:child.operation_error?child.operation_error:child.cleanup_error?child.cleanup_error:EBUSY;}
  m->phase_rebuild_stage=2;
 }
 if(m->phase_rebuild_stage==2){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;m->phase_rebuild_stage=3;}
 if(m->phase_rebuild_stage==3){e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;if(!present)return ENODATA;m->phase_rebuild_stage=4;}
 if(m->phase_rebuild_stage==4){
  uint32_t bits=(uint32_t)m->gameplay->process->game_mode.selection.variant-(uint32_t)m->computer_count;
  int32_t remaining;memcpy(&remaining,&bits,sizeof remaining);
  e=construct_computers(m,services,0,remaining);if(e)return e;
  m->phase_rebuild_stage=5;
 }
 if(m->phase_rebuild_stage==5){native=0;if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;m->phase_rebuild_stage=6;}
 if(m->phase_rebuild_stage==6){native=0;if(!ssx3_game_services_commit_current_selection(services,&native))return native?native:EIO;m->phase_rebuild_stage=7;}
 m->state_flag_14=1;m->phase_rebuild_stage=0;return 0;
}
int ssx3_player_manager_rebuild_computers_owned_continue(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!retained)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};*retained=0;if(!m||!caller)return EINVAL;
 if(m->phase_rebuild_owner==caller){*retained=1;*out=m->phase_rebuild_out;out->pending=0;if(m->phase_rebuild_error&&!out->operation_error&&!out->cleanup_error)out->operation_error=m->phase_rebuild_error;}
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m->phase_rebuild_owner&&(m->phase_rebuild_owner!=caller||m->phase_rebuild_services!=services))return EBUSY;
 if(!m->phase_rebuild_owner&&(m->phase_rebuild_stage||m->phase_append_stage||m->phase_construct.kind||m->cancellations.construction.active||
    m->mission_construct_owner||m->mission_retire_owner||m->course_reset_owner||m->transition_reset_owner||m->phase_retire_owner))return EBUSY;
 if(m->phase_rebuild_running)return EBUSY;
 if(m->phase_rebuild_error){*out=m->phase_rebuild_out;if(!out->operation_error&&!out->cleanup_error)out->operation_error=m->phase_rebuild_error;return m->phase_rebuild_error;}
 m->phase_rebuild_owner=caller;m->phase_rebuild_services=services;m->phase_rebuild_pending=0;m->phase_rebuild_running=1;int e=rebuild_computers(m,services);m->phase_rebuild_running=0;
 if(m->phase_rebuild_stage){*retained=1;if(e&&!m->phase_rebuild_pending)m->phase_rebuild_error=e;
  *out=m->phase_rebuild_out;if(m->phase_rebuild_error&&!out->operation_error&&!out->cleanup_error)out->operation_error=m->phase_rebuild_error;
  out->pending=m->phase_rebuild_pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
 m->phase_rebuild_owner=NULL;m->phase_rebuild_services=NULL;*retained=0;*out=m->phase_rebuild_out;m->phase_rebuild_out=(struct ssx3_sound_cancel_outcome){0};out->completed=!e;return e;
}
int ssx3_player_manager_rebuild_computers(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_player_manager_rebuild_computers_owned_continue(m,services,m,&retained,&out);}

int ssx3_player_manager_append_actors(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,int32_t target)
{
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m&&m->phase_rebuild_owner)return EBUSY;
 if(m&&m->cancellations.construction.active)return EBUSY;
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->process||!services)return EINVAL;
 if(m->populated_init.stage)return EBUSY;
 if(m->contact_dispatching||m->sound_start_borrowers||m->state3_preframe.stage||m->state3_input.stage||m->state3_control.stage||m->state3_animation.stage||(m->state3_pose_frame.stage||m->cancellations.pose.active)||m->state3_course_progress.stage||m->state3_effect_frame.stage||m->state3_post_effects.stage||m->state3_wake_frame.stage||m->state3_spark_frame.stage||m->mission_construct.stage||m->frame.active||m->state3_physics_effects.active||m->state3_through_physics_effects.stage)return EBUSY;
 int e,present,native;
 if(!m->phase_append_stage){e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;if(!present)return ENODATA;
  if(m->gameplay->process->game_mode.selection.session!=0)return 0;
  m->source_90=target;m->phase_append_stage=1;
 }
 if(m->phase_append_stage==1){e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;if(!present)return ENODATA;m->phase_append_stage=2;}
 if(m->phase_append_stage==2){uint32_t bits=(uint32_t)m->source_90-(uint32_t)m->computer_actor_count;int32_t remaining;
  memcpy(&remaining,&bits,sizeof remaining);e=construct_computers(m,services,1,remaining);if(e)return e;m->phase_append_stage=3;}
 native=0;if(!ssx3_game_services_commit_current_selection(services,&native))return native?native:EIO;
 m->phase_append_stage=0;return 0;
}

/*11500/11560 destroy category owners in Source order. A native cursor retains
 * each real child on a blocked destructor. Original common slots are not
 * compacted; refuse a category that is not the live common-array tail. */
static int retire_computers_for_phase(struct ssx3_player_manager *m,int actor,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(m&&m->domain_timing.owner)return EBUSY;
 if(!m||!m->constructed||(actor!=0&&actor!=1))return EINVAL;
 if(m->shutdown_stage||m->populated_init.stage||m->phase_rebuild_owner)return EBUSY;
 if(m->contact_dispatching||m->sound_start_borrowers||m->mission_construct.stage||m->phase_construct.kind||m->transition_reset_stage||m->course_reset_stage||
    (m->gameplay&&(m->gameplay->state_two.active||m->gameplay->state_three.stage||m->gameplay->state_three_update.stage||m->gameplay->state_service.state_four_stage))||
    (m->gameplay&&(m->gameplay->state_service.state_one_stage||(m->gameplay->state_service.state_one_update_stage&&!m->gameplay->state_service.state_one_retire_call))))return EBUSY;
 int32_t *count=actor?&m->computer_actor_count:&m->computer_count;
 struct ssx3_player **players=actor?m->computer_actors:m->computers;
 struct ssx3_player_computer **owned=actor?m->owned_computer_actors:m->owned_computers;
 unsigned kind=(unsigned)actor+1;struct ssx3_runtime_cancel *c=&m->cancellations.retire_phase;
 if(m->phase_retire_kind&&m->phase_retire_kind!=kind)return EBUSY;
 if(!m->phase_retire_kind){
  if(c->active)return EBUSY;
  if(*count<0||*count>5||m->player_count<0||m->player_count>6||*count>m->player_count){out->operation_error=ERANGE;out->completed=1;return 0;}
  int32_t first=m->player_count-*count;
  for(int32_t i=0;i<*count;i++)if(!owned[i]||!players[i]||ssx3_player_computer_player(owned[i])!=players[i]||m->players[first+i]!=players[i]){
   out->operation_error=ENOTSUP;out->completed=1;return 0;}
  ssx3_runtime_cancel_begin(c,0);m->phase_retire_kind=kind;m->phase_retire_index=0;m->phase_retire_error=0;
 }else ssx3_runtime_cancel_begin(c,0);
 if(c->cursor==0){
  if(*count<0||*count>5||m->player_count<0||m->player_count>6||*count>m->player_count)return ssx3_runtime_cancel_pending(c,out,ERANGE);
  int32_t first=m->player_count-*count;
  while(m->phase_retire_index<(unsigned)*count){unsigned i=m->phase_retire_index;
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_computer_close_continue(&owned[i],&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
   if(owned[i])return ssx3_runtime_cancel_pending(c,out,EINVAL);
   players[i]=NULL;m->players[first+(int32_t)i]=NULL;++m->phase_retire_index;
  }
  m->player_count-=*count;*count=0;if(actor)m->state_flag_8c=0;else m->state_flag_15=0;c->cursor=1;
 }
 int e=ssx3_player_manager_initialize_proximity(m);ssx3_runtime_cancel_cleanup(c,e);
 if(e)return ssx3_runtime_cancel_pending(c,out,e);
 m->phase_retire_kind=m->phase_retire_index=0;m->phase_retire_error=0;if(!actor)m->state_flag_14=0;
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_retire_computers_for_phase_owned_continue(struct ssx3_player_manager *m,int actor,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!out||!retained)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!m||!caller)return EINVAL;
 if(m->phase_retire_owner&&m->phase_retire_owner!=caller)return EBUSY;
 if(!m->phase_retire_owner&&m->phase_retire_kind)return EBUSY;
 if(m->phase_retire_owner==caller){*retained=1;if(m->domain_timing.owner)*out=m->cancellations.retire_phase.outcome;}
 if(m->domain_timing.owner)return EBUSY;
 if(!m->phase_retire_owner)m->phase_retire_owner=caller;
 int e=retire_computers_for_phase(m,actor,out);
 if(m->phase_retire_kind){*retained=1;
  if(!out->operation_error)out->operation_error=m->cancellations.retire_phase.outcome.operation_error;
  if(!out->cleanup_error)out->cleanup_error=m->cancellations.retire_phase.outcome.cleanup_error;
  if(out->operation_error||out->cleanup_error)out->pending=0;
 }else{m->phase_retire_owner=NULL;*retained=0;}return e;
}
int ssx3_player_manager_retire_computers_for_phase_join_owned_continue(struct ssx3_player_manager *m,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m||!caller)return EINVAL;
 if(m->phase_retire_owner!=caller){out->completed=1;return 0;}int retained=0;
 return ssx3_player_manager_retire_computers_for_phase_owned_continue(m,(int)m->phase_retire_kind-1,caller,&retained,out);
}
int ssx3_player_manager_retire_computers_for_phase_continue(struct ssx3_player_manager *m,int actor,struct ssx3_sound_cancel_outcome *out)
{int retained=0;return ssx3_player_manager_retire_computers_for_phase_owned_continue(m,actor,m,&retained,out);}
int ssx3_player_manager_retire_computers_for_phase(struct ssx3_player_manager *m,int actor)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_manager_retire_computers_for_phase_continue(m,actor,&out);
 return out.operation_error?out.operation_error:e;
}

int ssx3_player_manager_load_first_pending(struct ssx3_player_manager *m)
{
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->process||!m->gameplay->world)return EINVAL;
 if(m->populated_init.stage)return EBUSY;
 if((m->state3_pose_frame.stage||m->cancellations.pose.active))return EBUSY;
 if(m->mission_construct.stage||m->phase_construct.kind||m->phase_retire_kind)return EBUSY;
 if(m->player_count<0||m->player_count>6)return ERANGE;
 struct ssx3_player *p=NULL;
 for(int32_t i=0;i<m->player_count;i++){
  if(!m->players[i])return ENODATA;
  if(m->players[i]->load_state!=7||m->players[i]->load_reset_pending){p=m->players[i];break;}
 }
 if(!p)return 0;
 struct ssx3_player_human *human=NULL;struct ssx3_player_computer *computer=NULL;
 for(unsigned i=0;i<2;i++)if(m->owned_humans[i] && &m->owned_humans[i]->player==p)human=m->owned_humans[i];
 for(unsigned i=0;i<5;i++){
  if(m->owned_computers[i]&&ssx3_player_computer_player(m->owned_computers[i])==p){computer=m->owned_computers[i];}
  if(m->owned_computer_actors[i]&&ssx3_player_computer_player(m->owned_computer_actors[i])==p){if(computer)return EINVAL;computer=m->owned_computer_actors[i];}
 }
 if((human!=NULL)==(computer!=NULL))return ENOTSUP;
 struct ssx3_player_reset_services reset;
 int e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)return e;
 struct ssx3_native_file_channel *files=NULL;
 if(m->gameplay->roster&&m->gameplay->roster->reset.module)files=m->gameplay->roster->files;
 else{const struct ssx3_player_reset_services *borrowed=NULL;
  e=ssx3_player_human_load_inputs_borrow(m->owned_humans[0],&files,&borrowed);if(e)return e;
 }
 int ready=0;
 return human?ssx3_player_human_load(human,files,&reset,&ready):ssx3_player_computer_load(computer,files,&reset,&ready);
}

int ssx3_player_manager_course_reset_inputs(struct ssx3_player_manager *m,struct ssx3_player_reset_services *out)
{
 if(m&&m->shutdown_stage)return EBUSY;
 if(!m||!out||!m->gameplay||!m->gameplay->process||!m->gameplay->world)return ENODATA;
 struct ssx3_native_gameplay_state *g=m->gameplay;struct ssx3_native_game_process_context *process=g->process;
 struct ssx3_render_world *render=g->world->render;
 const struct ssx3_player_reset_services *borrowed=NULL;
 struct ssx3_native_file_channel *files=NULL;struct ssx3_player_lifecycle_inputs parents;
 if(g->roster&&g->roster->reset.module){
  struct ssx3_gameplay_cc990_roster *roster=g->roster;
  if(roster->game!=g||!roster->parents||roster->parents->gameplay!=g||roster->reset.players!=m)return EINVAL;
  parents=*roster->parents;files=roster->files;borrowed=&roster->reset;
 }else{
  if(!m->owned_humans[0])return ENODATA;
  int e=ssx3_player_human_lifecycle_inputs_borrow(m->owned_humans[0],&parents);if(e)return e;
  e=ssx3_player_human_load_inputs_borrow(m->owned_humans[0],&files,&borrowed);if(e)return e;
 }
 if(parents.gameplay!=g||!parents.sound)return EINVAL;
 if(!render||!render->renderer||!g->player_world||!borrowed||files!=parents.sound->files||
    borrowed->module!=g||borrowed->players!=m||borrowed->world!=g->player_world||
    borrowed->characters!=parents.characters||borrowed->service_data!=parents.service_data||
    !borrowed->animations||!borrowed->catalog||!borrowed->scripts)return ENODATA;
 *out=*borrowed;out->renderer=render->renderer;out->render_world=render;out->effects=&render->player_effects_tuning;
 out->physics_step=NULL;out->physics_step_sequence=out->physics_step_generation=0;
 if(m->state3_pose_frame.executing&&m->state3_pose_frame.stage){
  out->physics_step=&m->state3_pose_frame;out->physics_step_sequence=m->state3_pose_frame.contact_sequence;
  out->physics_step_generation=m->physics_generation;
 }
 out->settings=g->world->light_settings;out->track=&process->ai_paths.data;
 out->mode=&process->game_mode.selection;out->courses=&process->game_mode.map_catalog;
 out->random=&process->gameplay_random;out->course_progress=&process->course_progress;out->surfaces=g->surfaces;
 out->placement_radius=&process->player.placement_radius;out->special_lift=&process->player.special_lift;
 out->contact_extent=&process->player.contact_extent;out->ground_min_factor=&process->player.ground_min_factor;
 return 0;
}

static int reset_for_course(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,int ranking,int full,const void *caller,int *pending)
{
 if(pending)*pending=0;
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m&&(m->mission_construct.stage||m->frame.active||(m->state3_pose_frame.stage||m->cancellations.pose.active)||m->state3_physics_effects.active||m->state3_through_physics_effects.stage))return EBUSY;
 if(m&&(m->shutdown_stage||m->phase_rebuild_owner))return EBUSY;
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->process||!services||!caller||(ranking!=0&&ranking!=1))return EINVAL;
 if(m->course_reset_owner&&m->course_reset_owner!=caller)return EBUSY;
 if(m->mission_construct.stage||m->phase_construct.kind||m->phase_retire_kind)return EBUSY;
 unsigned kind=full?3u:(unsigned)ranking+1;
 if(!m->course_reset_stage){
  int history_error=ssx3_player_manager_physics_epoch(m);if(history_error)return history_error;
  int e=ssx3_player_manager_initialize_proximity(m);if(e)return e; /*143F0 ->14030*/
  m->physics_tick_present=0;m->tick=0;if(full)m->state_ticks=0;m->source_1c=0;m->source_18=-1;
  m->course_reset_kind=kind;m->course_reset_index=0;m->course_reset_error=0;m->course_reset_out=(struct ssx3_sound_cancel_outcome){0};m->course_reset_owner=caller;m->course_reset_stage=1;
 }else if(m->course_reset_kind!=kind)return EBUSY;
 if(m->cancellations.course_reset.active)return EBUSY;
 if(m->course_reset_error&&m->course_reset_stage==5)return m->course_reset_error;
 while(m->course_reset_stage<=4){
  if(m->player_count<0||m->player_count>6)return ERANGE;
  if(m->course_reset_index>=(unsigned)m->player_count){m->course_reset_index=0;m->course_reset_stage=6;break;}
  struct ssx3_player *p=m->players[m->course_reset_index];if(!p)return ENODATA;
  if(m->course_reset_stage==1){
   if(!p->player_class||!p->player_class->track_class)return ENODATA;
   /*12710(0) skips Players whose actual virtual+20 returns false. */
   if(!p->player_class->track_class(p)&&!full){++m->course_reset_index;continue;}
   m->course_reset_stage=2;
  }
  if(m->course_reset_stage==2){int present=0;int e=ssx3_game_services_kind_access(services,8,&present);if(e)return e;
   /*556B0 does not dereference its receiver. */
   m->course_reset_stage=3;
  }
  if(m->course_reset_stage==3){
   int e=update_player_records_556b0(m,services,m->course_reset_index,p);if(e)return e;
   m->course_reset_stage=4;
  }
  if(m->course_reset_stage==4){
   struct ssx3_player_reset_services reset;int e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)return e;
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_reset_attempt_continue(p,&reset,&child);
   if(child.operation_error&&!m->course_reset_out.operation_error)m->course_reset_out.operation_error=child.operation_error;
   if(child.cleanup_error&&!m->course_reset_out.cleanup_error)m->course_reset_out.cleanup_error=child.cleanup_error;
   int failure=child.operation_error?child.operation_error:child.cleanup_error;
   if(!failure&&e&&e!=EBUSY&&e!=EAGAIN)failure=e;
   if(failure){if(!m->course_reset_error)m->course_reset_error=failure;if(child.completed)m->course_reset_stage=5;return m->course_reset_error;}
   if(!child.completed){if(pending)*pending=child.pending;return e?e:EBUSY;}
   if(e){if(!m->course_reset_error)m->course_reset_error=e;m->course_reset_stage=5;return m->course_reset_error;}
   ++m->course_reset_index;m->course_reset_stage=1;
  }
 }
 if(m->course_reset_stage==6){
  if(m->mission_count<0||m->mission_count>1)return ERANGE;
  while(m->course_reset_index<(unsigned)m->mission_count){
   struct ssx3_player *p=ssx3_player_mission_player(m->mission_riders[m->course_reset_index]);if(!p)return ENODATA;
   struct ssx3_player_reset_services reset;int e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)return e;
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_reset_attempt_continue(p,&reset,&child);
   if(child.operation_error&&!m->course_reset_out.operation_error)m->course_reset_out.operation_error=child.operation_error;
   if(child.cleanup_error&&!m->course_reset_out.cleanup_error)m->course_reset_out.cleanup_error=child.cleanup_error;
   int failure=child.operation_error?child.operation_error:child.cleanup_error;
   if(!failure&&e&&e!=EBUSY&&e!=EAGAIN)failure=e;
   if(failure){if(!m->course_reset_error)m->course_reset_error=failure;if(child.completed)m->course_reset_stage=5;return m->course_reset_error;}
   if(!child.completed){if(pending)*pending=child.pending;return e?e:EBUSY;}
   if(e){if(!m->course_reset_error)m->course_reset_error=e;m->course_reset_stage=5;return m->course_reset_error;}
   ++m->course_reset_index;
  }
  m->course_reset_index=0;m->course_reset_stage=7;
  if(ranking)m->ranking_kind=0; /*11E30 writes +74 before +164 stores. */
 }
 if(m->course_reset_stage==7&&ranking){
  while(m->course_reset_index<(unsigned)m->player_count){
   struct ssx3_player *p=m->players[m->course_reset_index];if(!p)return ENODATA;
   p->course_rank_164=0;++m->course_reset_index;
  }
 }
 m->course_reset_stage=m->course_reset_kind=m->course_reset_index=0;m->course_reset_error=0;m->course_reset_owner=NULL;return 0;
}

int ssx3_player_manager_reset_for_course(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,int ranking)
{if(m&&m->populated_init.stage)return EBUSY;return reset_for_course(m,services,ranking,0,m,NULL);}

int ssx3_player_manager_reset_for_course_owned_continue(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,int ranking,const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!retained||!out)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!m||!caller)return EINVAL;
 if(m->course_reset_owner&&m->course_reset_owner!=caller)return EBUSY;
 if(m->course_reset_owner==caller){*retained=1;*out=m->course_reset_out;}
 if(m->domain_timing.owner)return EBUSY;
 if(m->populated_init.stage)return EBUSY;
 int pending=0,e=reset_for_course(m,services,ranking,0,caller,&pending);
 if(m->course_reset_owner==caller){*retained=1;*out=m->course_reset_out;out->pending=pending&&!out->operation_error&&!out->cleanup_error;}
 else if(!e){*retained=0;*out=m->course_reset_out;out->completed=1;m->course_reset_out=(struct ssx3_sound_cancel_outcome){0};}
 return e;
}

/* 13980 calls 12710(1), after its distinct Focus/Danger and state changes.
 * This component does not perform those earlier effects. */
int ssx3_player_manager_reset_all_for_transition(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services)
{if(m&&m->populated_init.stage&&(m->populated_init.stage!=5||m->populated_init.cancelling))return EBUSY;return reset_for_course(m,services,0,1,m,NULL);}
int ssx3_player_manager_reset_all_for_transition_attempt(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,int *pending)
{
 if(!pending)return EINVAL;*pending=0;
 if(m&&m->populated_init.stage&&(m->populated_init.stage!=5||m->populated_init.cancelling))return EBUSY;
 return reset_for_course(m,services,0,1,m,pending);
}

int ssx3_player_manager_transition_reset_owned_attempt(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,const void *caller,int *pending)
{
 if(!pending||!caller)return EINVAL;*pending=0;
 if(m&&m->domain_timing.owner)return EBUSY;
 if(m&&m->transition_reset_owner&&m->transition_reset_owner!=caller)return EBUSY;
 if(m&&(m->shutdown_stage||m->phase_rebuild_owner))return EBUSY;
 if(!m||!m->constructed||!m->gameplay||!services||!m->focus||!m->danger)return EINVAL;
 if(m->populated_init.stage)return EBUSY;
 if(m->state3_preframe.stage||m->state3_input.stage||m->state3_control.stage||m->state3_animation.stage||(m->state3_pose_frame.stage||m->cancellations.pose.active)||m->state3_course_progress.stage||m->state3_effect_frame.stage||m->state3_post_effects.stage||m->state3_wake_frame.stage||m->state3_spark_frame.stage||m->mission_construct.stage||m->frame.active||m->state3_physics_effects.active||m->state3_through_physics_effects.stage)return EBUSY;
 if(!m->transition_reset_stage){
  struct ssx3_gameplay_actor_registry *a=m->gameplay->actor_registry;
  if(!a||a->manager!=m||a->changes.focus!=m->focus)return ENODATA;
  if(m->focus->snapshot_active)return EBUSY;
  if(m->course_reset_stage||m->mission_construct.stage||m->phase_construct.kind||m->phase_retire_kind||(m->danger->avalanche_borrowers||m->danger->frame_stage))return EBUSY;
  /* 1AF80 clears queued object flags and releases the native object loans. */
  ssx3_grid_actor_change_reset(&a->changes);
  /* 1A470 leaves the identifier cells and avalanche count intact. */
  struct ssx3_danger_manager *d=m->danger;d->registration_error=0;d->count=0;
  for(unsigned i=0;i<64;i++){d->states[i]=2;d->secondary[i].next=i+1<64?&d->secondary[i+1]:NULL;}
  for(unsigned i=0;i<6;i++)d->group_count[i]=d->group_state[i]=0;
  d->active=NULL;d->free_list=&d->secondary[0];d->flags=0;
  m->current_phase=0;m->state=0;ssx3_player_manager_set_state(m,3);
  m->transition_reset_stage=1;m->transition_reset_owner=caller;
 }
 int e=reset_for_course(m,services,0,1,caller,pending);if(e)return e;
 m->transition_reset_stage=0;m->transition_reset_owner=NULL;return 0;
}
int ssx3_player_manager_transition_reset_attempt(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services,int *pending)
{return ssx3_player_manager_transition_reset_owned_attempt(m,services,m,pending);}
int ssx3_player_manager_transition_reset(struct ssx3_player_manager *m,struct ssx3_game_services_owner *services)
{int pending=0;return ssx3_player_manager_transition_reset_attempt(m,services,&pending);}

static int cancel_course_reset_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m||!m->constructed)return EINVAL;
 if(m->shutdown_stage)return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.course_reset;ssx3_runtime_cancel_begin(c,m->course_reset_error);
 struct ssx3_player *player=NULL;
 if(m->course_reset_stage==4){
  if(m->course_reset_index>=(unsigned)m->player_count)return ssx3_runtime_cancel_pending(c,out,EINVAL);
  player=m->players[m->course_reset_index];if(!player)return ssx3_runtime_cancel_pending(c,out,ENODATA);
 }
 if(m->course_reset_stage==6&&m->course_reset_index<(unsigned)m->mission_count){
  player=ssx3_player_mission_player(m->mission_riders[m->course_reset_index]);if(!player)return ssx3_runtime_cancel_pending(c,out,ENODATA);
 }
 if(player){
  if(player->reset.running)return ssx3_runtime_cancel_pending(c,out,EBUSY);
  if(player->reset.failure){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_reset_abort_continue(player,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
  }
 }
 m->course_reset_stage=m->course_reset_kind=m->course_reset_index=0;m->course_reset_error=0;m->course_reset_owner=NULL;m->course_reset_out=(struct ssx3_sound_cancel_outcome){0};m->transition_reset_stage=0;m->transition_reset_owner=NULL;
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_cancel_course_reset_owned_continue(struct ssx3_player_manager *m,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m||!caller)return EINVAL;
 if(m->course_reset_owner!=caller&&m->transition_reset_owner!=caller){out->completed=1;return 0;}
 if(m->course_reset_owner&&m->course_reset_owner!=caller)return EBUSY;
 struct ssx3_sound_cancel_outcome saved=m->course_reset_out;int e=cancel_course_reset_continue(m,out);
 if(saved.operation_error&&!out->operation_error)out->operation_error=saved.operation_error;
 if(saved.cleanup_error&&!out->cleanup_error)out->cleanup_error=saved.cleanup_error;return e;
}
int ssx3_player_manager_cancel_course_reset_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{if(m&&!m->course_reset_owner&&m->transition_reset_stage)return cancel_course_reset_continue(m,out);return ssx3_player_manager_cancel_course_reset_owned_continue(m,m,out);}
int ssx3_player_manager_cancel_course_reset(struct ssx3_player_manager *m)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_manager_cancel_course_reset_continue(m,&out);
 return out.operation_error?out.operation_error:e;
}

int ssx3_player_manager_update_vibration(struct ssx3_player_manager *m)
{
 if(!m||!m->constructed||!m->gameplay)return EINVAL;
 if(m->construction_error)return m->construction_error;
 if(m->shutdown_stage||m->frame.active)return EBUSY;
 if(m->vibration_error)return m->vibration_error;
 if(m->player_count<0||m->player_count>6)return ERANGE;
 for(int32_t i=0;i<m->player_count;i++){
  int e=0;struct ssx3_player *p=m->players[i];
  if(!p||!p->player_class||!p->player_class->update_vibration)e=ENODATA;
  else e=p->player_class->update_vibration(p,m->gameplay);
  if(e){m->vibration_error=e;return e;}
 }
 return 0;
}
