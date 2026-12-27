#include "services/errors/diagnostics.h"
#include "platform/common/frame_profile.h"
#include "player/state/lifecycle.h"
#include "services/process/actor.h"
#include "services/process/process_callbacks.h"
#include <stdio.h>
#include "player/state/transition.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/controller.h"
#include "gameplay/states/transition_manager.h"
#include "grid/class4/owner.h"
#include "grid/objects/object.h"
#include "frontend/scenes/particles.h"
#include "physics/control/human.h"
#include "player/physics/computer.h"
#include "player/state/mission.h"
#include "gameplay/course/course_input.h"
#include "player/loading/resources.h"
#include "player/physics/physics.h"
#include "player/loading/load.h"
#include "physics/world/world_owner.h"
#include "scripts/player/player_script.h"
#include "scripts/player/motion.h"
#include "player/animation/events.h"
#include "player/animation/sound.h"
#include "audio/speech/player_entity.h"
#include "audio/gameplay/sound_player_stop.h"
#include "audio/process/sound_process.h"
#include "audio/music/voice.h"
#include "gameplay/session/owner.h"
#include "player/manager/manager.h"
#include "replay/replay_owner.h"
#include "physics/air/launch.h"
#include "physics/air/recovery.h"
#include "player/speech/metric_speech.h"
#include "gameplay/metrics/number.h"
#include "scripts/world/process.h"
#include "gameplay/world/world.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include "services/game/game_action_owner.h"
#include "player/manager/selection.h"
#include "physics/control/control.h"
#include "player/state/service_scale.h"
#include "gameplay/metrics/scores.h"
#include "gameplay/metrics/finish.h"
#include "gameplay/metrics/chain.h"
#include "gameplay/metrics/frame.h"
#include "gameplay/metrics/assets.h"
#include "gameplay/awards/apply.h"
#include "gameplay/awards/special.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/runtime/script_scope.h"
#include "scripts/runtime/script_program_asset.h"
#include "physics/routes/track_data.h"
#include "physics/triggers/placement_shape.h"
#include "physics/triggers/placement_query.h"
#include "physics/world/world_contact.h"
#include "gameplay/course/course.h"
#include "scripts/runtime/script_runtime.h"
#include "frontend/mountain/map.h"
#include "services/modes/game_mode_selection.h"
#include <xmmintrin.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* The common Player and every asynchronous attachment share one actual native
 * allocation. No Xbox pointer, represented register or numeric dispatch is
 * needed to recover the enclosing owner. */
struct ssx3_player_lifetime {
 union { struct ssx3_player_human human; struct ssx3_player_computer computer; struct ssx3_mission_rider mission; } derived;
 unsigned is_computer;
 struct ssx3_player_lifecycle_inputs parents;
 struct ssx3_player_script script;
 struct ssx3_native_speech_entity speech;
 struct ssx3_player_animation_sound_operation rider;
 struct ssx3_sound_player_stop sound_stop;
 struct ssx3_player_script_lifecycle_inputs script_inputs;
 struct ssx3_player_script_motion_inputs motion_inputs;
 struct ssx3_player_reset_services reset_services;
 struct ssx3_native_file_channel *load_files;
 unsigned load_inputs_bound,automatic_script_binding;
 struct ssx3_native_game_action_owner *input_owner;
 unsigned module_loan,world_loan,replay_loan,sound_loan,speech_started,sound_attached;
 unsigned constructed,close_phase,closing,retire_diagnostic_phase,retire_diagnostic_guard;
 unsigned retire_speech_aborted,retire_speech_monitor;
 struct ssx3_runtime_cancel scope_retirement,retirement;
 unsigned scope_retired,quiesced;
 int retirement_operation_error,retirement_cleanup_error;
 int first_error,special_update_error,score_update_error,wipeout_score_error,computer_tuning_error;
};
_Static_assert(offsetof(struct ssx3_player_lifetime,derived)==0,"native Human allocation begins with Human");
/* Only the real Sound, input and observer publications run on Source. Their
 * ownership markers are committed in the callback, including when the
 * waiting worker subsequently receives a rendezvous error. */
struct player_publication {
 struct ssx3_player_lifetime *life;
 struct ssx3_native_game_action_owner *actions;
 struct ssx3_native_ui_controller **input;
 unsigned port,scheme;int operation,error;
};
static void player_publication_on_source(void *argument)
{
 struct player_publication *c=argument;struct ssx3_player_lifetime *l=c->life;
 if(c->operation==0){c->error=ssx3_native_sound_context_acquire_player(l->parents.sound);
  if(!c->error)l->sound_loan=1;
 }else if(c->operation==1){
  c->error=ssx3_player_script_register(&l->script,l->parents.scripts);
 }else{
  c->error=ssx3_native_game_actions_acquire_player(c->actions,c->port,c->scheme,c->input);
  if(!c->error)l->input_owner=c->actions;
 }
}
static int player_publish(struct ssx3_player_lifetime *l,struct player_publication *c)
{
 struct ssx3_native_gameplay_state *g=l->parents.gameplay;
 if(!g||!g->world||!g->world->render||!g->world->render->renderer)return ENODATA;
 int native=0;
 if(!ssx3_renderer_source_call(g->world->render->renderer,player_publication_on_source,c,&native))return native?native:EIO;
 return c->error;
}


/* CC742 retires WScript before Player; a native scope can still issue a
 * reset during its real leave. Do not free WScript until that scope joins. */
int ssx3_player_retiring_script_leave(const struct ssx3_player *p)
{
 if(!p||!p->lifecycle)return 0;
 const struct ssx3_player_lifetime *life=p->lifecycle;
 return life->scope_retirement.active&&life->script.retiring&&life->script.leave_active&&
  life->script.handler.scope&&life->script.handler.join_busy&&life->script.entry_stage>=2;
}
int ssx3_player_wscript_retirement_ready(const struct ssx3_player *p)
{
 if(!p)return EINVAL;
 const struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life)return 0;
 if(p->reset.running||life->script.handler.scope||life->script.handler.join_busy||
    life->script.module.active_groups||life->script.scope_entity||life->script.entry_stage||life->script.leave_active)return EBUSY;
 return 0;
}
/* The manager joins the actual worker and observer scopes first. Prevent new
 * Player entries, but retain module/World/Replay/Sound loans for destruction. */
int ssx3_player_gameplay_loan(const struct ssx3_player *p)
{return p&&p->lifecycle&&p->lifecycle->module_loan?1:0;}
static int record_error(struct ssx3_player_lifetime *life,int error);
static void player_retirement_join(struct ssx3_player_lifetime *life,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!life->retirement_operation_error)life->retirement_operation_error=child->operation_error;
 if(child->cleanup_error&&!life->retirement_cleanup_error)life->retirement_cleanup_error=child->cleanup_error;
}
static void player_retirement_status(struct ssx3_player_lifetime *life,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){.operation_error=life->first_error?life->first_error:life->retirement_operation_error,.cleanup_error=life->retirement_cleanup_error};
 if(!out->operation_error)out->operation_error=life->retirement.outcome.operation_error;
 if(!out->cleanup_error)out->cleanup_error=life->retirement.outcome.cleanup_error;
}
static int player_retire_script_scope_continue(struct ssx3_player_lifetime *life,struct ssx3_player *p,struct ssx3_sound_cancel_outcome *out)
{
 player_retirement_status(life,out);if(p->reset.running)return EBUSY;
 if(life->scope_retired){out->completed=1;return out->cleanup_error;}
 struct ssx3_runtime_cancel *c=&life->scope_retirement;ssx3_runtime_cancel_begin(c,p->reset.failure);
 ssx3_runtime_cancel_cleanup(c,p->reset.cleanup_error);
 if(c->cursor==0){int e=ssx3_player_script_retire_admit(&life->script);if(e)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=1;}
 if(c->cursor==1){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_animation_sound_abort_continue(&life->rider,&child);
  ssx3_runtime_cancel_join(c,&child);player_retirement_join(life,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);c->cursor=2;
 }
 if(c->cursor==2){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_script_retire_scope_continue(&life->script,&child);
  ssx3_runtime_cancel_join(c,&child);player_retirement_join(life,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);c->cursor=3;
 }
 int e=ssx3_player_wscript_retirement_ready(p);if(e)return ssx3_runtime_cancel_pending(c,out,e);
 life->scope_retired=1;e=ssx3_runtime_cancel_complete(c,out);player_retirement_join(life,out);return e;
}
int ssx3_player_quiesce_gameplay_continue(struct ssx3_player *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;if(!life){out->completed=1;return 0;}
 player_retirement_status(life,out);if(life->parents.gameplay&&life->parents.gameplay->players&&life->parents.gameplay->players->domain_timing.owner)return EBUSY;
 if(p->impact_publication.dispatching||(p->manager_owner&&p->manager_owner->contact_dispatching))return EBUSY;if(life->quiesced){out->completed=1;return out->cleanup_error;}
 struct ssx3_sound_cancel_outcome child={0};int e=player_retire_script_scope_continue(life,p,&child);player_retirement_join(life,&child);
 player_retirement_status(life,out);if(!child.completed)return e?e:EBUSY;
 e=ssx3_player_impact_clear(&p->impact_publication);if(e)return e;life->closing=1;
 memset(p->load_prefix.lights,0,sizeof p->load_prefix.lights);ssx3_player_nearby_close(&p->nearby);
 life->reset_services.world=NULL;life->reset_services.surfaces=NULL;life->reset_services.scripts=NULL;life->reset_services.track=NULL;
 life->quiesced=1;out->completed=1;return out->cleanup_error;
}
int ssx3_player_quiesce_gameplay(struct ssx3_player *p)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_quiesce_gameplay_continue(p,&out);return out.operation_error?out.operation_error:e;
}
static int record_error(struct ssx3_player_lifetime *life,int error)
{if(error&&!life->first_error)life->first_error=error;return error;}

struct ssx3_player_animation_sound_operation *ssx3_player_rider_sound_operation(const struct ssx3_player *player)
{return player?player->rider_sound:NULL;}
int ssx3_player_sound_binding(const struct ssx3_player *player,struct ssx3_native_sound_context **sound)
{
 if(!player||!sound)return EINVAL;
 struct ssx3_player_lifetime *life=player->lifecycle;
 if(!life||!life->sound_loan||!life->parents.sound)return ENODATA;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 *sound=life->parents.sound;return 0;
}
int ssx3_player_update_special_effect(struct ssx3_player *p)
{
 if(!p||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 if(life->special_update_error)return life->special_update_error;
 struct ssx3_native_gameplay_state *game=life->parents.gameplay;
 struct ssx3_render_world *render=game->world->render;int native=0;
 int e=ssx3_player_special_update(&p->physics.effects.special,&render->player_effects_tuning.special,
  p,&game->process->game_mode,life->parents.services,render->normalization_refinement,
  render->normalization_half,render->homogeneous_origin,&native);
 if(e)life->special_update_error=e;return e;
}
int ssx3_player_recovery_height(struct ssx3_player *p,float *height)
{
 if(!p||!p->lifecycle||!height)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 struct ssx3_native_game_process_context *process=life->parents.gameplay->process;
 *height=process->player.recovery_lift[0];
 int present=0,e=ssx3_game_services_kind_access(life->parents.services,0,&present);if(e)return e;
 if(present&&process->game_mode.selection.category==2)*height=process->player.recovery_lift[1];
 return 0;
}
int ssx3_player_update_speed_limit(struct ssx3_player *p)
{
 if(!p||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 struct ssx3_native_gameplay_state *game=life->parents.gameplay;
 return ssx3_player_control_speed_limit(p,&game->process->player,life->parents.characters,
  life->parents.service_data,game->surfaces);
}
int ssx3_player_apply_score_gain(struct ssx3_player *p,float amount,unsigned mask)
{
 if(!p||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 if(life->score_update_error)return life->score_update_error;
 struct ssx3_native_gameplay_state *game=life->parents.gameplay;
 int e=ssx3_player_control_score_gain(p,&game->process->player,life->parents.characters,
  life->parents.service_data,game->players,life->parents.sound,amount,mask);
 if(e)life->score_update_error=e;return e;
}
int ssx3_player_wscript_command(struct ssx3_player *p,struct ssx3_wscript_process *script,int32_t command,float value)
{
 if(!p||!script)return EINVAL;
 if(command<1||command>6)return 0;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life||life->reset_services.scripts!=script)return ENODATA;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7||!life->parents.gameplay||
    life->reset_services.module!=life->parents.gameplay||
    life->reset_services.players!=life->parents.gameplay->players)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(command==4)return ssx3_player_apply_score_gain(p,value,8u);
 if(command==5){int taken=0;return ssx3_player_recovery_handoff(p,&life->reset_services,0,4,&taken);}
 if(command==3&&p->physics.mode!=1&&p->physics.mode!=4)return 0;
 struct ssx3_native_sound_context *sound=NULL;int e=0;
 if(command==6){
  if(!p->metrics)return ENODATA;
  int32_t input=(int32_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(value));
  float stored=ssx3_native_original_i32_f32(input);
  double scaled=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(stored,p->metrics->score_scale),0.5f);
  int32_t points=(int32_t)ssx3_native_pc24_integer_low_word(scaled);int present=0;
  e=ssx3_game_services_kind_access(life->parents.services,0,&present);
  if(!e){struct ssx3_game_mode_selection *selection=&life->parents.gameplay->process->game_mode.selection;
   if(selection->category==4&&selection->session==0){int32_t award=points/500;if(award>20)award=20;
    e=ssx3_player_award_special(p,1,award);
   }else{int32_t slot;e=ssx3_rider_metrics_hud_number(p->metrics,35,points,2.5f,0,&slot);
    if(!e)e=ssx3_rider_metrics_hud_number(p->metrics,24,points,0.7f,0,&slot);}}
  if(!e){uint32_t total;memcpy(&total,&p->metrics->statistics.total_score,4);total+=(uint32_t)points;
   memcpy(&p->metrics->statistics.total_score,&total,4);e=ssx3_player_apply_score_gain(p,0.0f,16u);}
  if(!e)e=ssx3_player_sound_binding(p,&sound);
  if(!e)e=ssx3_player_metric_trick_cue(sound,p,3,1.0f);
  if(e)p->physics.input_failure=e;return e;
 }
 if(command==1||command==2){
  struct ssx3_frame_profile_stamp start=ssx3_frame_profile_now();
  float *intensity=command==1?&p->effect_intensity_354:&p->air_stream_intensity;
  *intensity=ssx3_native_original_add_f32(value,*intensity);
  e=ssx3_player_sound_binding(p,&sound);if(!e)e=ssx3_player_metric_trick_cue(sound,p,command-1,1.0f);
  struct ssx3_frame_profile_stamp cue=ssx3_frame_profile_now();
  if(!e)e=ssx3_player_metric_trick_speech(sound,p,command);
  if(start.wall_ns&&life->reset_services.players){
   struct ssx3_frame_profile_stamp end=ssx3_frame_profile_now();
   uint32_t remaining;memcpy(&remaining,intensity,sizeof remaining);
   ssx3_frame_profile_log("NATIVE_BOOST_PICKUP monotonic_ns=%llu tick=%u rider=%d kind=%s remaining_bits=%08x cue_ns=%llu speech_ns=%llu cpu_ns=%llu error=%d\n",
    (unsigned long long)start.wall_ns,life->reset_services.players->tick,p->selection_index,
    command==1?"speed":"trick",remaining,
    (unsigned long long)ssx3_frame_profile_delta(start.wall_ns,cue.wall_ns),
    (unsigned long long)ssx3_frame_profile_delta(cue.wall_ns,end.wall_ns),
    (unsigned long long)ssx3_frame_profile_delta(start.cpu_ns,end.cpu_ns),e);
  }
  if(e)p->physics.input_failure=e;return e;
 }
 if(!p->metrics)return ENODATA;
 ++p->metrics->statistics.statistic_34;
 if(p->metrics->hud&&ssx3_native_original_compare_f32(value,p->metrics->trick.multiplier)==SSX3_NUM_GREATER){
  if(p->metrics->hud_count<=4){p->physics.input_failure=ENODATA;return ENODATA;}
  int32_t number=(int32_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(value));
  e=ssx3_rider_hud_effect_progress(&p->metrics->hud[4],4,number,0.0f,0);
  if(e){p->physics.input_failure=e;return e;}p->metrics->trick.multiplier=value;
 }
 e=ssx3_player_apply_score_gain(p,0.0f,4u);
 if(!e)e=ssx3_player_sound_binding(p,&sound);
 if(!e)e=ssx3_player_metric_trick_cue(sound,p,2,value);
 if(e)p->physics.input_failure=e;return e;
}
int ssx3_player_apply_wipeout_score(struct ssx3_player *p,float speed,int special,float *penalty)
{
 if(!p||!p->lifecycle||!penalty)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7||!p->metrics)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 if(life->wipeout_score_error)return life->wipeout_score_error;
 if(life->score_update_error)return life->score_update_error;
 if(!p->player_class||!p->player_class->observe_maximum)return ENOTSUP;
 p->player_class->observe_maximum(p,ssx3_native_original_mul_f32(speed,5.0f));
 float contribution;int e=ssx3_rider_metrics_wipeout(p->metrics,special,&contribution);
 if(!e)e=ssx3_player_apply_score_gain(p,contribution,1u);
 if(e){life->wipeout_score_error=e;return e;}
 *penalty=contribution;return 0;
}
static int finish_mode_zero(void *owner)
{
 struct ssx3_player_lifetime *life=owner;int present=0,error=0;
 return ssx3_game_services_kind0_present(life->parents.services,&present,&error)?0:error?error:EIO;
}
static int finish_special_award(void *owner,struct ssx3_rider_metrics *metrics,int32_t kind,int32_t amount)
{
 struct ssx3_player_lifetime *life=owner;struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!g||!g->process||!g->replay||!life->parents.sound||!life->parents.sound->process)return ENODATA;
 if(g->state_service.hud_closing)return EBUSY;
 struct ssx3_rider_award_services s={.services=life->parents.services,
  .catalog=&g->process->game_mode.map_catalog,.results=&g->process->rider_awards,
  .random=life->parents.sound->process->random,.ui=g->ui,.live_phase=&g->replay->state,
  .next_threshold=&g->process->rider_award_next_threshold};
 return ssx3_rider_award_special(&s,metrics,kind,amount);
}
int ssx3_player_award_special(struct ssx3_player *p,int32_t kind,int32_t amount)
{
 if(!p||!p->lifecycle||!p->metrics)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 return finish_special_award(life,p->metrics,kind,amount);
}
/* 2EFD0 -> 54970: the count is the selected Player's 4E7A0
 * mapped-character record bytes. Its caller has already performed 33E40. */
int ssx3_player_award_collectible_threshold(struct ssx3_player *p,int32_t peak)
{
 if(!p||!p->lifecycle||peak<0||peak>=3)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!g||!g->process||!g->replay||!life->parents.services||!life->parents.sound||!life->parents.sound->process)return ENODATA;
 struct ssx3_game_services_owner *services=life->parents.services;int present=0,e;
 e=ssx3_game_services_kind_access(services,13,&present);if(e)return e;if(!present)return ENODATA;
 e=ssx3_game_services_kind_access(services,10,&present);if(e)return e;if(!present)return ENODATA;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
 int32_t identity=p->selection_index,profile,character;
 struct ssx3_rider_award_services s={.services=services,.characters=characters,
  .catalog=&g->process->game_mode.map_catalog,.results=&g->process->rider_awards,
  .random=life->parents.sound->process->random,.ui=g->ui,.live_phase=&g->replay->state,
  .next_threshold=&g->process->rider_award_next_threshold};
 e=ssx3_rider_award_resolve_profile(&s,identity,&profile,&character);if(e)return e;
 int32_t count=0;struct ssx3_character_settings *settings=&characters->profiles[profile][character];
 for(unsigned i=0;i<22;i++)if(s.catalog->course_peak[i]==peak){int8_t n;memcpy(&n,&settings->records[i].enabled,1);count+=n;}
 int32_t *next=&g->process->rider_award_collectible_next[peak];
 if(*next<=0||count<*next)return 0;
 int complete=0;e=ssx3_game_services_finish_completion(services,s.catalog,characters,profile,character,(unsigned)peak,2,&complete);if(e)return e;
 /* With a live GameModule, 4EE80 maps profile back through 4AB70 and
  * queries 4E7A0 for that selected character. It can differ from the
  * triggering Player when multiple slots share a profile. */
 e=ssx3_game_services_kind_access(services,10,&present);if(e)return e;if(!present)return ENODATA;
 int32_t slot=-1,mapped_profile,mapped_character;
 if(!ssx3_character_find_selection(characters,profile,&slot)||slot<0||slot>=6)return ENODATA;
 e=ssx3_rider_award_resolve_profile(&s,slot,&mapped_profile,&mapped_character);if(e)return e;
 int32_t next_count=0;struct ssx3_character_settings *mapped=&characters->profiles[mapped_profile][mapped_character];
 for(unsigned i=0;i<22;i++)if(s.catalog->course_peak[i]==peak){int8_t n;memcpy(&n,&mapped->records[i].enabled,1);next_count+=n;}
 const int32_t *threshold=s.catalog->group_thresholds[peak];int index=-1;
 for(int i=0;i<4;i++)if(next_count>=threshold[i]){index=i;break;}
 int32_t following=0;for(int i=0;i<4;i++)if(index==-1||i<index)if(!following||following>threshold[i])following=threshold[i];
 *next=following;
 if(complete&&count==threshold[3]){e=ssx3_rider_award_grant_peak(&s,profile,character,(unsigned)peak,2);if(e)return e;}
 int perfect=0;e=ssx3_game_services_finish_all_perfect(services,s.catalog,characters,profile,character,&perfect);if(e)return e;
 if(perfect&&!(settings->summary&1u)){
  extern int ssx3_rider_award_grant_other(struct ssx3_rider_award_services *,int32_t,int32_t,unsigned);
  e=ssx3_rider_award_grant_other(&s,profile,character,0);if(e)return e;
 }
 return 0;
}
/* 2EF90 -> 33F90 -> 54A40. Descriptor completion was committed by
 * 168470 before this call; amount can genuinely be zero on a repeat. */
int ssx3_player_award_challenge(struct ssx3_player *p,int32_t peak,int32_t amount)
{
 if(!p||!p->lifecycle||!p->metrics||peak<0||peak>=3)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!g||!g->process||!g->replay||!life->parents.services||!life->parents.sound||!life->parents.sound->process)return ENODATA;
 int32_t slot=-1;int e=ssx3_rider_metrics_hud_number(p->metrics,27,amount,1.5f,0,&slot);if(e)return e;
 e=ssx3_player_award_special(p,4,amount);if(e)return e;
 struct ssx3_game_services_owner *services=life->parents.services;int present=0;
 e=ssx3_game_services_kind_access(services,13,&present);if(e)return e;if(!present)return ENODATA;
 e=ssx3_game_services_kind_access(services,10,&present);if(e)return e;if(!present)return ENODATA;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
 struct ssx3_rider_award_services awards={.services=services,.characters=characters,.catalog=&g->process->game_mode.map_catalog,
  .results=&g->process->rider_awards,.random=life->parents.sound->process->random,.ui=g->ui,
  .live_phase=&g->replay->state,.next_threshold=&g->process->rider_award_next_threshold};
 if(characters->active_selections[0]>=6)return ERANGE;
 int32_t raw_character=characters->selections[characters->active_selections[0]].character;
 if(raw_character<0||raw_character>=10)return ERANGE;
 struct ssx3_character_settings *raw=&characters->profiles[0][raw_character];int32_t count=0;
 for(unsigned i=0;i<88;i++)if(awards.catalog->descriptor_groups[i]==peak){
  /* 4F480 asks 4F140 for each authored ID; 4E9E0 returns the first
   * matching descriptor even if the title table contains duplicates. */
  unsigned first=0;while(first<88&&awards.catalog->descriptor_ids[first]!=awards.catalog->descriptor_ids[i])++first;
  if(first<88&&(raw->descriptors[first]&8u))++count;
 }
 int32_t *next=&g->process->rider_award_challenge_next[peak];if(*next<=0||count<*next)return 0;
 int32_t profile,character;e=ssx3_rider_award_resolve_profile(&awards,p->selection_index,&profile,&character);if(e)return e;
 int complete=0;e=ssx3_game_services_finish_completion(services,awards.catalog,characters,profile,character,(unsigned)peak,2,&complete);if(e)return e;
 /* 52CD0 -> 4F4E0 uses the same real 4F480 aggregate in a live module. */
 e=ssx3_game_services_kind_access(services,10,&present);if(e)return e;if(!present)return ENODATA;
 const int32_t *threshold=awards.catalog->marked_thresholds[peak];int index=-1;
 for(int i=0;i<4;i++)if(count>=threshold[i]){index=i;break;}
 int32_t following=0;for(int i=0;i<4;i++)if(index==-1||i<index)if(!following||following>threshold[i])following=threshold[i];
 *next=following;
 if(complete&&count==threshold[3]){e=ssx3_rider_award_grant_peak(&awards,profile,character,(unsigned)peak,2);if(e)return e;}
 int perfect=0;e=ssx3_game_services_finish_all_perfect(services,awards.catalog,characters,profile,character,&perfect);if(e)return e;
 if(perfect&&!(characters->profiles[profile][character].summary&1u)){
  extern int ssx3_rider_award_grant_other(struct ssx3_rider_award_services *,int32_t,int32_t,unsigned);
  e=ssx3_rider_award_grant_other(&awards,profile,character,0);if(e)return e;}
 return 0;
}
/* 34850's actual Player/service owners; no Player frame is admitted here. */
int ssx3_player_metrics_frame(struct ssx3_player *p)
{
 if(!p||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7||!p->metrics)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!g||!g->process||!g->players)return ENODATA;
 struct ssx3_rider_finish_services finish={.assets=ssx3_rider_metrics_authored_assets(),
  .sound=life->parents.sound,.scripts=life->reset_services.scripts,.manager=g->players,
  .mode_owner=life,.mode_get_zero=finish_mode_zero,.special_award=finish_special_award,
  .selection=&g->process->game_mode.selection};
 return ssx3_rider_metrics_update_frame(p->metrics,&finish,&life->reset_services,life->parents.services);
}
int ssx3_player_finish_submit_result(struct ssx3_player *p)
{
 if(!p||!p->lifecycle)return EINVAL;struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->metrics||!life->parents.services)return ENODATA;
 return ssx3_game_services_finish_result(life->parents.services,p);
}
/* 34C40 -> 34770, using the actual Rider and service owners. */
int ssx3_player_metrics_finish_chain(struct ssx3_player *p)
{
 if(!p||!p->lifecycle)return EINVAL;struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7||!p->metrics)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!g||!g->process||!g->players)return ENODATA;
 struct ssx3_rider_finish_services finish={.assets=ssx3_rider_metrics_authored_assets(),
  .sound=life->parents.sound,.scripts=life->reset_services.scripts,.manager=g->players,
  .mode_owner=life,.mode_get_zero=finish_mode_zero,.special_award=finish_special_award,
  .selection=&g->process->game_mode.selection};
 return ssx3_rider_metrics_finalize_chain(p->metrics,&finish);
}
static int finish_player_score(struct ssx3_player *p,int kind,int a,int b,int c,int d,float *out)
{
 if(!p||!out||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7||!p->metrics)return ENODATA;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!g||!g->process||!g->players||!life->reset_services.scripts)return ENODATA;
 struct ssx3_rider_finish_services s={.assets=ssx3_rider_metrics_authored_assets(),
  .sound=life->parents.sound,.scripts=life->reset_services.scripts,.manager=g->players,
  .mode_owner=life,.mode_get_zero=finish_mode_zero,.special_award=finish_special_award,
  .selection=&g->process->game_mode.selection};
 int e=kind==0?ssx3_rider_metrics_finish_lean(p->metrics,&s,out):
  kind==1?ssx3_rider_metrics_finish_jump(p->metrics,&s,(uint8_t)a,(uint8_t)b,out):
  kind==3?ssx3_rider_metrics_finish_wall(p->metrics,&s,out):
  kind==4?ssx3_rider_metrics_finish_special(p->metrics,&s,a,out):
  ssx3_rider_metrics_finish_landing(p->metrics,&s,a,b,c,d,out);
 if(e)p->physics.input_failure=e;return e;
}
int ssx3_player_finish_lean_score(struct ssx3_player *p,float *out)
{return finish_player_score(p,0,0,0,0,0,out);}
int ssx3_player_finish_wall_score(struct ssx3_player *p,float *out)
{return finish_player_score(p,3,0,0,0,0,out);}
int ssx3_player_finish_jump_score(struct ssx3_player *p,unsigned a,unsigned b,float *out)
{return finish_player_score(p,1,(int)a,(int)b,0,0,out);}
int ssx3_player_finish_special_score(struct ssx3_player *p,int32_t state,float *out)
{return finish_player_score(p,4,state,0,0,0,out);}
int ssx3_player_finish_landing_score(struct ssx3_player *p,int a,int b,int c,int d,float *out)
{return finish_player_score(p,2,a,b,c,d,out);}
/* Shared 4BD20/4BB70 operation, borrowing the Player's actual retained
 * service parent; callers decide whether Source dereferences its result. */
int ssx3_player_service_kind_access(struct ssx3_player *p,unsigned kind,int *present)
{
 if(!p||!present||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 return ssx3_game_services_kind_access(life->parents.services,kind,present);
}
/* 32510 uses the same retained character and kind-6 service owners. */
int ssx3_player_start_trick_score(struct ssx3_player *p,int32_t trick,float *out)
{
 if(!p||!p->lifecycle||!p->metrics||!out)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 return ssx3_rider_metrics_start_trick(p->metrics,life->parents.services,life->parents.characters,trick,out);
}
int ssx3_player_begin_air_score(struct ssx3_player *p,uint8_t stance,float *out)
{
 if(!p||!p->lifecycle||!p->metrics||!out)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 return ssx3_rider_metrics_begin_air(p->metrics,life->parents.sound,life->reset_services.scripts,stance,out);
}
int ssx3_player_score_achievement(struct ssx3_player *p,int32_t delta,int *out)
{
 if(!p||!out||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 int present=0;int e=ssx3_game_services_kind_access(life->parents.services,3,&present);
 if(!e)e=ssx3_player_service_score_achievement(life->parents.characters,life->parents.service_data,
  (unsigned)p->selection_index,delta,out);
 if(e)p->physics.input_failure=e;return e;
}
int ssx3_player_finish_replay_statistics(struct ssx3_player *p,unsigned successful)
{
 if(!p||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7||!p->metrics)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!g||!g->process||!g->players||!g->replay)return ENODATA;
 int e=ssx3_native_replay_finish_statistics(g->replay,g->players,p->selection_index,&p->metrics->statistics,
  (uint8_t)successful,&g->process->replay_grab_seconds);
 if(e)p->physics.input_failure=e;return e;
}
/*2CD00: keep the actual effects between its two motion stages. Replay's
 * snapshot precedes scoring; the Source stack literal1 is2F040's mask,
 * not a third argument to354F0 (which returns with RET8). */
int ssx3_player_launch(struct ssx3_player *p,float charge)
{
 if(!p||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!p->physics.constructed||p->load_state!=7||!p->metrics)return ENODATA;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 const struct ssx3_player_reset_services *s=&life->reset_services;
 if(!g||!g->process||!g->world||!g->world->render||!g->players||!g->replay||!s->scripts)return ENODATA;
 struct ssx3_player_launch_motion motion;
 int e=ssx3_player_launch_motion_begin(p,&g->process->player,g->world->render,charge,&motion);
 if(!e)e=ssx3_native_replay_record_statistics(g->replay,g->players,p->selection_index,&p->metrics->statistics);
 if(!e)e=ssx3_wscript_process_enqueue_jump(s->scripts);
 float contribution;
 if(!e)e=ssx3_player_finish_jump_score(p,p->current_stance!=p->spawn_stance,motion.redirected,&contribution);
 if(!e)e=ssx3_player_apply_score_gain(p,contribution,1u);
 if(!e)e=ssx3_player_launch_motion_finish(p,&g->process->player,g->world->render,g->players,p->surface_patch_flags,&motion);
 if(e)p->physics.input_failure=e;
 return e;
}
int ssx3_player_rider_sound_binding(const struct ssx3_player *player,
  struct ssx3_native_sound_context **sound,struct ssx3_native_speech_entity **entity,
  struct ssx3_player_animation_sound_operation **operation,const struct ssx3_player_script **existing_scope_loan)
{
 if(!player||!sound||!entity||!operation||!existing_scope_loan)return EINVAL;
 *existing_scope_loan=NULL;
 struct ssx3_player_lifetime *life=player->lifecycle;
 if(!life||!life->speech_started||!life->sound_loan||!life->parents.sound||!player->rider_sound)return ENODATA;
 /* A real scope leave may reset RiderAnim during close admission. It owns
  * this existing entity loan; do not admit an unrelated late launch. */
 if(life->script.leave_active&&life->script.scope_entity==&life->speech)*existing_scope_loan=&life->script;
 if((life->closing||life->close_phase)&&!*existing_scope_loan)return ECANCELED;
 *sound=life->parents.sound;*entity=&life->speech;*operation=&life->rider;return 0;
}
static int player_create_common(struct ssx3_player_lifetime **out,const struct ssx3_player_lifecycle_inputs *in,int computer,int mode)
{
 if(!out||*out||!in||!in->gameplay||!in->scripts||!in->sound||!in->sound_process)return EINVAL;
 struct ssx3_native_gameplay_state *game=in->gameplay;
 if(!game->constructed||!game->published||!game->process||!game->world||!game->world->render||
    !game->players||!game->players->constructed||game->players->construction_error||
    !game->replay||!game->replay->constructed)return ENODATA;
 if(in->sound->process!=in->sound_process||in->sound_process->published!=in->sound)return EINVAL;
 if(game->players->domain_timing.owner)return EBUSY;
 struct ssx3_player_lifetime *life=calloc(1,sizeof *life);if(!life)return ENOMEM;
 struct ssx3_player_human *human=computer==2?&life->derived.mission.human:&life->derived.human;
 struct ssx3_player *p=computer==1?&life->derived.computer.player:&human->player;
 life->is_computer=(unsigned)computer;
 life->parents=*in;p->lifecycle=life;p->speech_entity=&life->speech;p->rider_sound=&life->rider;
 *out=life;
 int error=ssx3_native_gameplay_owner_acquire_player(game);if(error)return record_error(life,error);
  life->module_loan=1;
  error=ssx3_gameplay_world_acquire_player(game->world);if(error)return record_error(life,error);
  life->world_loan=1;
 error=ssx3_native_replay_acquire_player(game->replay);if(error)return record_error(life,error);
 life->replay_loan=1;
 {struct player_publication call={.life=life,.operation=0};
  error=player_publish(life,&call);if(error)return record_error(life,error);}
 error=ssx3_speech_player_entity_construct(&life->speech,p);if(error)return record_error(life,error);
 life->speech_started=1;
 struct ssx3_render_world *render=game->world->render;
 /*20980, F6490, actual child allocations, then F4890: never combine the
  * Script-core constructor with an earlier-than-source registration. */
 ssx3_player_channels_construct(p->channels);
 error=ssx3_player_script_construct_core(&life->script,p,render);if(error)return record_error(life,error);
 ssx3_player_script_bind_process(&life->script,game->players,in->characters,in->service_data,
  in->animation_assets,in->script_sounds);
 ssx3_player_script_bind_speech(&life->script,in->services,in->sound_process,
  &game->process->player.script_listener_range);
 error=ssx3_player_resources_construct_after_script(p,render,&game->world->spatial);
 if(error)return record_error(life,error);
 {struct player_publication call={.life=life,.operation=1};
  error=player_publish(life,&call);if(error)return record_error(life,error);}
 /*2458B/24591 follow the real F4890 registration. */
 p->loop_sound[0]=p->loop_sound[1]=-1;
 /*109930 is authenticated RET4; it creates no synthetic Sound subject. */
 ssx3_sound_player_attach(in->sound,p);life->sound_attached=1;
 p->effect_value_370=1;p->effect_flag_374=1;p->effect_value_ac8=1;
 p->effect_value_ad0=31;p->effect_value_ad4=3;
 p->start_delay_ad8=0;
 p->speed_stat_override_adc=0;
 p->effect_scalar_378=0x1.f4p+11f;
 p->effect_scalar_37c=0x1.70a3d8p-3f;p->effect_scalar_380=0x1.eb851ep-7f;
 error=ssx3_player_physics_construct(p,render->renderer,&render->player_effects_tuning);
 if(error)return record_error(life,error);
 /*1CC30's real Human class, NULL input, measurement stores and EE390 loan.
  * A full Replay input table genuinely declines with NULL; no fake channel. */
 if(computer==1){
  /*19E80 installs ComputerRider, then invokes 196E0/183A0. */
  error=ssx3_player_computer_initialize(&life->derived.computer,mode,game->process,in->characters,in->services);
  if(error)return record_error(life,error);
  life->constructed=1;return 0;
 }
 error=ssx3_player_human_initialize_measurements(human);if(error)return record_error(life,error);
 error=ssx3_player_human_acquire_replay_input(human,&game->replay->input);
 if(error)return record_error(life,error);
  life->constructed=1;return 0;
}
int ssx3_player_human_create(struct ssx3_player_human **out,const struct ssx3_player_lifecycle_inputs *in)
{
 if(!out||*out)return EINVAL;
 struct ssx3_player_lifetime *life=NULL;int e=player_create_common(&life,in,0,0);
 if(life)*out=&life->derived.human;return e;
}
int ssx3_player_computer_create(struct ssx3_player_computer **out,const struct ssx3_player_lifecycle_inputs *in,int mode,int flag)
{
 if(!out||*out||flag!=1||(mode!=0&&mode!=1))return EINVAL;
 struct ssx3_player_lifetime *life=NULL;int e=player_create_common(&life,in,1,mode);
 if(life)*out=&life->derived.computer;return e;
}
/* 11020: the Mission's Human base has the real Replay channel and the
 * same input, measurement, reset and impulse virtual implementations. */
int ssx3_player_mission_create(struct ssx3_mission_rider **out,const struct ssx3_player_lifecycle_inputs *in)
{
 if(!out||*out)return EINVAL;
 struct ssx3_player_lifetime *life=NULL;int e=player_create_common(&life,in,2,0);
 if(life)*out=&life->derived.mission;return e;
}
struct ssx3_player *ssx3_player_mission_player(struct ssx3_mission_rider *m)
{return m?&m->human.player:NULL;}
struct ssx3_player *ssx3_player_computer_player(struct ssx3_player_computer *c)
{return c?&c->player:NULL;}
int ssx3_player_computer_refresh_tuning(struct ssx3_player_computer *c)
{
 if(!c||!c->player.lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=c->player.lifecycle;
 if(life->scope_retirement.active||life->retirement.active||life->script.retiring)return EBUSY;
 if(life->is_computer!=1||!life->constructed||life->closing||life->close_phase)return EBUSY;
 if(life->computer_tuning_error)return life->computer_tuning_error;
 int e=ssx3_player_computer_tune(c,life->parents.gameplay->process,life->parents.characters,life->parents.services);
 if(e)life->computer_tuning_error=e;return e;
}
static int player_load_common(struct ssx3_player *player,struct ssx3_native_file_channel *files,
 const struct ssx3_player_reset_services *s,int *ready,int *runnable,struct ssx3_sound_cancel_outcome *out)
{
 if(!ready)return EINVAL;*ready=0;
 if(!player||!player->lifecycle||!s||!s->world)return EINVAL;
 struct ssx3_player_lifetime *life=player->lifecycle;
 if(life->scope_retirement.active||life->retirement.active||life->script.retiring)return EBUSY;
 if(!life->constructed||life->closing||life->close_phase)return EBUSY;
 struct ssx3_native_gameplay_state *game=life->parents.gameplay;
 if(game&&game->players&&game->players->domain_timing.owner)return EBUSY;
 if(s->module!=game||s->players!=game->players||s->world->world!=game->world||
    s->render_world!=game->world->render||s->characters!=life->parents.characters)return EINVAL;
 if(life->script.handler.scope||life->script.handler.join_busy)return EBUSY;
 if(life->load_inputs_bound&&life->load_files!=files)return EBUSY;
 life->reset_services=*s;life->load_files=files;life->load_inputs_bound=1;
 int e=out?ssx3_player_load_progress(player,life->parents.characters,files,&life->reset_services,runnable,out):
  ssx3_player_load(player,life->parents.characters,files,&life->reset_services,ready);
 if(out&&out->operation_error)record_error(life,out->operation_error);
 if(out&&out->cleanup_error&&!life->retirement_cleanup_error)life->retirement_cleanup_error=out->cleanup_error;
 if(e&&player->load_error&&!player->load_error_is_cleanup)record_error(life,player->load_error);return e;
}
int ssx3_player_human_load(struct ssx3_player_human *h,struct ssx3_native_file_channel *f,const struct ssx3_player_reset_services *s,int *ready)
{return player_load_common(h?&h->player:NULL,f,s,ready,NULL,NULL);}
int ssx3_player_computer_load(struct ssx3_player_computer *c,struct ssx3_native_file_channel *f,const struct ssx3_player_reset_services *s,int *ready)
{return player_load_common(c?&c->player:NULL,f,s,ready,NULL,NULL);}
int ssx3_player_mission_load(struct ssx3_mission_rider *m,struct ssx3_native_file_channel *f,const struct ssx3_player_reset_services *s,int *ready)
{return player_load_common(m?&m->human.player:NULL,f,s,ready,NULL,NULL);}
int ssx3_player_mission_load_progress(struct ssx3_mission_rider *m,struct ssx3_native_file_channel *f,const struct ssx3_player_reset_services *s,int *runnable,struct ssx3_sound_cancel_outcome *out)
{
 if(!runnable||!out)return EINVAL;*runnable=0;*out=(struct ssx3_sound_cancel_outcome){0};int ready=0;
 struct ssx3_player *p=m?&m->human.player:NULL;int polled=p&&p->load_state!=7;
 int e=player_load_common(p,f,s,&ready,runnable,out);
 if(polled&&(!e||out->pending)&&!out->operation_error&&!out->cleanup_error){
  struct ssx3_native_gameplay_state *g=p->lifecycle->parents.gameplay;
  if(!g||!g->process||!g->process->frontend||!g->process->frontend->game_loop||!g->process->callbacks){
   *runnable=0;out->pending=out->completed=0;out->operation_error=ENODATA;return ENODATA;}
  int divisor=g->process->frontend->game_loop->frequency;if(!divisor)divisor=100;
  if(divisor<0){*runnable=0;out->pending=out->completed=0;out->operation_error=EINVAL;return EINVAL;}
  int native=0;if(!ssx3_native_actor_delay_ms(g->process->callbacks->actor,(unsigned)(1000/divisor),&native)){
   *runnable=0;out->pending=out->completed=0;out->operation_error=native?native:EIO;return out->operation_error;}
 }
 return e;
}
struct ssx3_native_gameplay_state *ssx3_player_human_gameplay(const struct ssx3_player_human *h)
{
 if(!h||!h->player.lifecycle)return NULL;
 struct ssx3_player_lifetime *l=h->player.lifecycle;
 return l->constructed&&!l->closing&&!l->close_phase?l->parents.gameplay:NULL;
}
int ssx3_player_causal_human(struct ssx3_player *p,struct ssx3_player_human **out)
{
 if(!p||!out||!p->lifecycle)return EINVAL;*out=NULL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(life->is_computer==1){if(&life->derived.computer.player!=p)return EINVAL;return 0;}
 if(life->is_computer>2)return EINVAL;
 struct ssx3_player_human *h=life->is_computer==2?&life->derived.mission.human:&life->derived.human;
 if(&h->player!=p)return EINVAL;*out=h;return 0;
}
int ssx3_player_causal_literal(struct ssx3_player *p,struct ssx3_course_input_controller **controller,
 struct ssx3_native_game_controls *controls,uint64_t *revision)
{
 if(!p||!p->lifecycle||!controller||!controls||!revision)return EINVAL;*controller=NULL;*revision=0;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(life->is_computer!=2)return ENOENT;
 struct ssx3_mission_rider *mission=&life->derived.mission;if(&mission->human.player!=p)return EINVAL;
 int e=ssx3_native_gameplay_course_input_snapshot(life->parents.gameplay,mission->controller_loan,p->input,controls,revision);
 if(!e)*controller=mission->controller_loan;return e;
}
int ssx3_player_literal_read_legacy(struct ssx3_player *p)
{
 if(!p||!p->lifecycle)return 0;struct ssx3_player_lifetime *life=p->lifecycle;
 if(life->is_computer!=2)return 0;
 return ssx3_native_gameplay_course_input_literal_read(life->derived.mission.controller_loan,NULL,0);
}
int ssx3_player_human_input_read_admit(const struct ssx3_player_human *h)
{
 if(!h||!h->player.lifecycle)return EINVAL;
 const struct ssx3_player_lifetime *life=h->player.lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(life->is_computer==2&&!ssx3_native_gameplay_course_input_controller_live(life->derived.mission.controller_loan))return ECANCELED;
 return 0;
}
int ssx3_player_human_lifecycle_inputs_borrow(const struct ssx3_player_human *h,struct ssx3_player_lifecycle_inputs *out)
{
 if(!h||!out||!h->player.lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=h->player.lifecycle;
 if(life->is_computer||&life->derived.human!=h)return EINVAL;
 if(!life->constructed||life->closing||life->close_phase)return EBUSY;
 *out=life->parents;return 0;
}
int ssx3_player_human_load_inputs_borrow(const struct ssx3_player_human *h,
 struct ssx3_native_file_channel **files,const struct ssx3_player_reset_services **reset)
{
 if(!h||!files||!reset||!h->player.lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=h->player.lifecycle;
 if(life->is_computer||&life->derived.human!=h)return EINVAL;
 if(!life->constructed||life->closing||life->close_phase)return EBUSY;
 if(!life->load_inputs_bound||!life->load_files)return ENODATA;
 *files=life->load_files;*reset=&life->reset_services;return 0;
}
int ssx3_player_human_bind_input_values(struct ssx3_player_human *h,struct ssx3_native_game_action_owner *actions,int32_t port,int32_t scheme)
{
 if(!h||!h->player.lifecycle||!actions)return EINVAL;
 struct ssx3_player_lifetime *l=h->player.lifecycle;
 if(l->scope_retirement.active||l->retirement.active||l->script.retiring)return EBUSY;
 if(!l->constructed||l->closing||l->input_owner||h->player.input||(l->parents.gameplay&&l->parents.gameplay->players&&l->parents.gameplay->players->domain_timing.owner))return EBUSY;
 if(l->parents.gameplay->process->game_mode.replay_active)return ENOTSUP;
 if(h->player.selection_index<0)return EINVAL;
 if(port<0||port>=4||scheme<0||scheme>=2)return ERANGE;
 /* Keep this cross-constructor capture tied to the same live kind-1
  * selection; changed settings refuse rather than bind an invented value. */
 int32_t actual_port,actual_scheme;unsigned selection=(unsigned)h->player.selection_index;
 int e=ssx3_player_manager_controller(l->parents.characters,l->parents.service_data,selection,&actual_port);if(e)return e;
 e=ssx3_player_manager_selection_value(l->parents.characters,l->parents.service_data,selection,&actual_scheme);if(e)return e;
 if(actual_port!=port||actual_scheme!=scheme)return EBUSY;
 {struct player_publication call={.life=l,.actions=actions,.input=&h->player.input,
  .port=(unsigned)port,.scheme=(unsigned)scheme,.operation=2};
  return player_publish(l,&call);}
}
int ssx3_player_human_bind_input(struct ssx3_player_human *h,struct ssx3_native_game_action_owner *actions)
{
 if(!h||!h->player.lifecycle||!actions||h->player.selection_index<0)return EINVAL;
 struct ssx3_player_lifetime *l=h->player.lifecycle;int32_t port,scheme;
 if(!l->constructed||l->closing||l->input_owner||h->player.input||(l->parents.gameplay&&l->parents.gameplay->players&&l->parents.gameplay->players->domain_timing.owner))return EBUSY;
 if(l->parents.gameplay->process->game_mode.replay_active)return ENOTSUP;
 unsigned selection=(unsigned)h->player.selection_index;
 int e=ssx3_player_manager_controller(l->parents.characters,l->parents.service_data,selection,&port);if(e)return e;
 e=ssx3_player_manager_selection_value(l->parents.characters,l->parents.service_data,selection,&scheme);if(e)return e;
 return ssx3_player_human_bind_input_values(h,actions,port,scheme);
}
static struct ssx3_native_script_handler *player_script_handler(struct ssx3_player *player)
{
 if(!player||!player->lifecycle)return NULL;
 struct ssx3_player_lifetime *life=player->lifecycle;
 if(!life->constructed||life->closing||life->close_phase||
    !life->script.constructed||!life->script.registry||life->script.retiring)return NULL;
 size_t slot=life->script.handler.registry_slot;
 if(slot>=30||life->script.registry->entries[slot].handler!=&life->script.handler)return NULL;
 return &life->script.handler;
}
struct ssx3_native_script_handler *ssx3_player_human_script_handler(struct ssx3_player_human *h)
{return player_script_handler(h?&h->player:NULL);}
struct ssx3_native_script_handler *ssx3_player_mission_script_handler(struct ssx3_mission_rider *m)
{return player_script_handler(m?&m->human.player:NULL);}
struct ssx3_native_script_handler *ssx3_player_computer_script_handler(struct ssx3_player_computer *c)
{return player_script_handler(c?&c->player:NULL);}
/* F4700 has already joined the scope when 22F70 is called. Reconstruct the
 * synchronous native borrows from this real Player's retained load/reset and
 * enclosing GameModule owners; the copied records live until Player teardown. */
int ssx3_player_script_owned(struct ssx3_player *p,struct ssx3_player_script **out)
{
 if(!p||!out||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!life->script.constructed||life->script.player!=p)return ENODATA;
 *out=&life->script;return 0;
}
int ssx3_player_script_bind_owned(struct ssx3_player_script *script)
{
 if(!script||!script->player||!script->player->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=script->player->lifecycle;
 if(life->scope_retirement.active||life->retirement.active)return EBUSY;
 if(&life->script!=script||!life->constructed||life->closing||life->close_phase)return EBUSY;
 if(!script->handler.scope)return EBUSY;
 if(!life->load_inputs_bound)return ENODATA;
 struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 const struct ssx3_player_reset_services *reset=&life->reset_services;
 if(!g||!g->world||!g->world->render||!g->script_channels||
    &g->script_channels->observers!=life->parents.scripts||!life->parents.sound)return ENODATA;
 if(reset->module!=g||reset->players!=g->players||!reset->world||
    reset->world->world!=g->world||reset->render_world!=g->world->render)return EINVAL;
 struct ssx3_render_world *w=g->world->render;
 const int32_t *course_id=NULL;
 if(reset->mode&&reset->courses&&reset->mode->course>=0&&reset->mode->course<23)
  course_id=&reset->courses->course_id[reset->mode->course];
 struct ssx3_native_sound_context *sound=life->parents.sound;
 int error=ssx3_sound_source_context_enter(sound);if(error)return error;
 if(sound->process->script_operations==UINT_MAX){
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);return unlock?unlock:EOVERFLOW;
 }
 /* Scope callbacks can enter inherited Sound contexts. Exclude the still
  * unbacked FF810 overlap for this entire newly admitted scope lifetime. */
 ++sound->process->script_operations;
 life->script_inputs=(struct ssx3_player_script_lifecycle_inputs){
  .paths=reset->track,.markers=&g->script_channels->markers,.grid=&g->world->parent.grid.world,
  .world=reset->world,.course_id=course_id,.animations=reset->animations,.catalog=reset->catalog,
  .random=reset->random,.identity=w->identity_transform,.refinement=w->normalization_refinement,
  .half=w->normalization_half,.zero=w->zero_vector,.renderer=reset->renderer,.effects=reset->effects,
  .settings=reset->settings,.splash=ssx3_gameplay_module_splash_views(g),
  .sound=life->parents.sound,.sound_special=&life->parents.sound->player_special,.reset=reset};
 life->motion_inputs=(struct ssx3_player_script_motion_inputs){
  .animations=reset->animations,.catalog=reset->catalog,.random=reset->random,.mode=reset->mode,.world=w,
  .identity=w->identity_transform,.origin=w->homogeneous_origin,.zero=w->zero_vector,.axis=w->unit_axes[2],
  .refinement=w->normalization_refinement,.half=w->normalization_half,.sound=life->parents.sound};
 script->lifecycle=&life->script_inputs;script->motion=&life->motion_inputs;
 life->automatic_script_binding=1;
 return ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);
}
void ssx3_player_script_unbind_owned(struct ssx3_player_script *script)
{
 if(!script||!script->player||!script->player->lifecycle)return;
 struct ssx3_player_lifetime *life=script->player->lifecycle;
 if(&life->script!=script||!life->automatic_script_binding)return;
 --life->parents.sound->process->script_operations;
 script->lifecycle=NULL;script->motion=NULL;life->automatic_script_binding=0;
}
static int player_bind_script(struct ssx3_player *player,
 const struct ssx3_player_script_lifecycle_inputs *inputs,const struct ssx3_player_script_motion_inputs *motion)
{
 if(!player||!inputs||!motion||!player->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=player->lifecycle;
 if(life->parents.gameplay&&life->parents.gameplay->players&&life->parents.gameplay->players->domain_timing.owner)return EBUSY;
 if(life->scope_retirement.active||life->retirement.active||life->script.retiring)return EBUSY;
 if(!life->constructed||life->closing)return EBUSY;
 if(life->script.handler.scope||life->script.handler.join_busy||life->script.module.active_groups)return EBUSY;
 if(inputs->reset){
  const struct ssx3_player_reset_services *s=inputs->reset;
  struct ssx3_native_gameplay_state *g=life->parents.gameplay;
  if(!s->world||s->module!=g||s->players!=g->players||s->world->world!=g->world||
     s->render_world!=g->world->render||s->characters!=life->parents.characters)return EINVAL;
 }
 life->automatic_script_binding=0;
 life->script_inputs=*inputs;life->motion_inputs=*motion;
 if(inputs->reset){life->reset_services=*inputs->reset;life->script_inputs.reset=&life->reset_services;}
 return ssx3_player_script_bind_lifecycle(&life->script,&life->script_inputs,&life->motion_inputs);
}
int ssx3_player_human_bind_script(struct ssx3_player_human *h,const struct ssx3_player_script_lifecycle_inputs *i,const struct ssx3_player_script_motion_inputs *m)
{return player_bind_script(h?&h->player:NULL,i,m);}
int ssx3_player_computer_bind_script(struct ssx3_player_computer *c,const struct ssx3_player_script_lifecycle_inputs *i,const struct ssx3_player_script_motion_inputs *m)
{return player_bind_script(c?&c->player:NULL,i,m);}
int ssx3_player_mission_bind_script(struct ssx3_mission_rider *m,const struct ssx3_player_script_lifecycle_inputs *i,const struct ssx3_player_script_motion_inputs *v)
{return player_bind_script(m?&m->human.player:NULL,i,v);}
static int player_module_final_stop(const struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->module_stop_active)return 0;
 if(g->loading_prefix&&g->loading_prefix->close_stage==11)return 1;
 return g->process&&g->process->frontend&&g->process->frontend->renderer_owner&&g->process->frontend->renderer_owner->fatal_quiesced;
}
static int player_retire_speech(struct ssx3_player_lifetime *life,unsigned *pending)
{
 struct ssx3_native_sound_context *sound=life->parents.sound;
 if(!sound||!sound->inherited.monitors)return ENODATA;
 if(!life->retire_speech_aborted){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_speech_abort_entity_continue(&sound->speech,&life->speech,&child);
  player_retirement_join(life,&child);if(!child.completed){*pending=child.pending;return e?e:EBUSY;}life->retire_speech_aborted=1;}
 while(life->retire_speech_monitor<64){
  struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[life->retire_speech_monitor];
  if(m->attachment_owner==&life->speech.owner){
   struct ssx3_sound_monitor_outcome outcome={0};int e=ssx3_sound_monitor_reset(&sound->inherited,m,&outcome);
   if(outcome.consumed_error&&!life->retirement_cleanup_error)life->retirement_cleanup_error=outcome.consumed_error;
   if(!outcome.backend_completed){*pending=outcome.pending_io||outcome.pending_audio;return e?e:EBUSY;}
   if(e&&!life->retirement_cleanup_error)life->retirement_cleanup_error=e;
  }
  ++life->retire_speech_monitor;
 }
 return 0;
}
static int player_close_common_continue(struct ssx3_player_lifetime *life,struct ssx3_player *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!life||!p)return EINVAL;player_retirement_status(life,out);
 struct ssx3_player_human *human=life->is_computer==1?NULL:(life->is_computer==2?&life->derived.mission.human:&life->derived.human);
 if(p->camera_borrowers||p->load_finalizing)return EBUSY;
 struct ssx3_native_gameplay_state *game=life->parents.gameplay;
 if(game&&game->players&&game->players->domain_timing.owner)return EBUSY;
 struct ssx3_runtime_cancel *c=&life->retirement;ssx3_runtime_cancel_begin(c,life->first_error);
 struct ssx3_sound_cancel_outcome previous={.operation_error=life->retirement_operation_error,.cleanup_error=life->retirement_cleanup_error};
 ssx3_runtime_cancel_join(c,&previous);int e=0;
 if(life->close_phase==0){struct ssx3_sound_cancel_outcome child={0};e=player_retire_script_scope_continue(life,p,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
  life->closing=1;
  if(life->speech_started){e=ssx3_speech_player_entity_begin_retire(&life->speech);if(e)return ssx3_runtime_cancel_pending(c,out,e);}
  life->close_phase=1;
 }
 if(life->close_phase==1){struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_animation_sound_abort_continue(&life->rider,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);life->close_phase=2;
 }
 if(life->close_phase==2){
  if(human&&human->input_delivery.backlog.first){
   if(!game||!game->players)return ssx3_runtime_cancel_pending(c,out,ESTALE);
   if(human->input_delivery.active||human->input_delivery.token)return ssx3_runtime_cancel_pending(c,out,EBUSY);
   e=ssx3_native_input_backlog_cancel(&human->input_delivery.backlog,&game->players->deferred_controls_cancelled);
   if(e)return ssx3_runtime_cancel_pending(c,out,e);
  }
  if(human){e=ssx3_native_input_delivery_retire(&human->input_delivery);if(e)return ssx3_runtime_cancel_pending(c,out,e);}
  if(life->input_owner){e=ssx3_native_game_actions_release_player(life->input_owner);if(e)return ssx3_runtime_cancel_pending(c,out,e);life->input_owner=NULL;p->input=NULL;}
  if(human){e=ssx3_player_human_release_replay_input(human);if(e)return ssx3_runtime_cancel_pending(c,out,e);}life->close_phase=3;
 }
 if(life->close_phase==3){e=ssx3_player_physics_close(p);if(e)return ssx3_runtime_cancel_pending(c,out,e);life->close_phase=4;}
 if(life->close_phase==4){if(life->sound_attached){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_sound_player_stop_continue(life->parents.sound,p,&life->sound_stop,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);life->sound_attached=0;
  }life->close_phase=5;
 }
 if(life->close_phase==5){struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_script_close_continue(&life->script,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);life->close_phase=6;
 }
 if(life->close_phase==6){struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_player_resources_close_continue(p,game&&game->players?game->players->focus:NULL,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);life->close_phase=7;
 }
 if(life->close_phase==7){
  if(life->speech_started){
   int retiring_field=life->is_computer==1&&game&&game->players&&game->players->phase_retire_kind;
   size_t loans=0;
   if(retiring_field){
    e=ssx3_speech_player_entity_outstanding(&life->speech,&loans);if(e)return ssx3_runtime_cancel_pending(c,out,e);
    if(loans&&game->players->trace_race)
     fprintf(stderr,"RACE_RETIRE rider=%d speech=%zu monitor=%u\n",p->selection_index,loans,life->retire_speech_monitor);
   }
   if(player_module_final_stop(game)||loans||life->retire_speech_aborted){
    unsigned pending=0;e=player_retire_speech(life,&pending);
    struct ssx3_sound_cancel_outcome speech={.operation_error=life->retirement_operation_error,
     .cleanup_error=life->retirement_cleanup_error,.pending=pending};
    ssx3_runtime_cancel_join(c,&speech);
    if(e)return ssx3_runtime_cancel_wait_child(c,out,e,&speech);
   }
   e=ssx3_speech_player_entity_close(&life->speech);if(e)return ssx3_runtime_cancel_pending(c,out,e);life->speech_started=0;
  }
  if(life->sound_loan){e=ssx3_native_sound_context_release_player(life->parents.sound);if(e)return ssx3_runtime_cancel_pending(c,out,e);life->sound_loan=0;}
  life->close_phase=8;
 }
 if(life->world_loan){e=ssx3_gameplay_world_release_player(game->world);if(e)return ssx3_runtime_cancel_pending(c,out,e);life->world_loan=0;}
 if(life->replay_loan){e=ssx3_native_replay_release_player(game->replay);if(e)return ssx3_runtime_cancel_pending(c,out,e);life->replay_loan=0;}
 if(life->is_computer==2){e=ssx3_native_gameplay_course_input_legacy_cancel(game,life->derived.mission.controller_loan);if(e)return ssx3_runtime_cancel_pending(c,out,e);}
 if(life->module_loan){e=ssx3_native_gameplay_owner_release_player(game);if(e)return ssx3_runtime_cancel_pending(c,out,e);life->module_loan=0;}
 if(life->is_computer==2){e=ssx3_native_gameplay_course_input_release_controller(&life->derived.mission.controller_loan);if(e)return ssx3_runtime_cancel_pending(c,out,e);}
 e=ssx3_runtime_cancel_complete(c,out);free(life);return e;
}

static int human_retire_guard(struct ssx3_player_lifetime *life,struct ssx3_player_human *h,struct ssx3_player_human **slot)
{
 struct ssx3_player_manager *m=h->player.manager_owner;
 struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!life->retire_diagnostic_guard&&player_module_final_stop(g)){
  life->retire_diagnostic_guard=1;
  fprintf(stderr,"MODULE_HUMAN_GUARD camera=%u input=%u input_borrowers=%u replay_input=%u scene=%u resources=%u populated=%u/%u sound=%u frame=%u physics=%u/%u mission=%u reset=%u preframe=%u input_frame=%u control=%u animation=%u pose=%u course=%u effect=%u post=%u wake=%u spark=%u state=%u/%u/%u/%u one=%u/%u course_input=%u index=%d slot_matches=%u\n",
   h->player.camera_borrowers,life->input_owner!=NULL,life->input_owner?life->input_owner->player_borrowers:0,h->replay_input_owner!=NULL,h->player.scene_lifetime!=NULL,h->player.resources_started,
   m?m->populated_init.stage:0,m?m->populated_init.cancelling:0,m?m->sound_start_borrowers:0,m?m->frame.active:0,m?m->state3_physics_effects.active:0,m?m->state3_through_physics_effects.stage:0,
   m?m->mission_construct.stage:0,m?m->course_reset_stage:0,m?m->state3_preframe.stage:0,m?m->state3_input.stage:0,m?m->state3_control.stage:0,m?m->state3_animation.stage:0,m?m->state3_pose_frame.stage:0,m?m->state3_course_progress.stage:0,m?m->state3_effect_frame.stage:0,m?m->state3_post_effects.stage:0,m?m->state3_wake_frame.stage:0,m?m->state3_spark_frame.stage:0,
   g->state_two.active,g->state_three.stage,g->state_three_update.stage,g->state_service.state_four_stage,g->state_service.state_one_stage,g->state_service.state_one_update_stage,g->course_input!=NULL,h->player.local_human_index,
   m&&h->player.local_human_index>=0&&h->player.local_human_index<2&&m->owned_humans[h->player.local_human_index]==h&&slot==&m->owned_humans[h->player.local_human_index]);
 }
 return EBUSY;
}
int ssx3_player_human_close_continue(struct ssx3_player_human **out,struct ssx3_sound_cancel_outcome *result)
{
 if(!result)return EINVAL;*result=(struct ssx3_sound_cancel_outcome){0};
 if(!out)return EINVAL;if(!*out){result->completed=1;return 0;}
 struct ssx3_player_human *h=*out;struct ssx3_player_lifetime *life=h->player.lifecycle;
 if(!life||life->is_computer||&life->derived.human!=h)return EINVAL;
 player_retirement_status(life,result);
 if(life->parents.gameplay&&life->parents.gameplay->players&&life->parents.gameplay->players->domain_timing.owner)return EBUSY;
 if(h->player.manager_owner&&h->player.manager_owner->populated_init.stage&&!h->player.manager_owner->populated_init.cancelling)return human_retire_guard(life,h,out);
 if(h->player.manager_owner){if(h->player.manager_owner->contact_dispatching||h->player.manager_owner->sound_start_borrowers||h->player.manager_owner->state3_preframe.stage||h->player.manager_owner->state3_input.stage||h->player.manager_owner->state3_control.stage||h->player.manager_owner->state3_animation.stage||h->player.manager_owner->state3_pose_frame.stage||h->player.manager_owner->state3_course_progress.stage||h->player.manager_owner->state3_effect_frame.stage||h->player.manager_owner->state3_post_effects.stage||h->player.manager_owner->state3_wake_frame.stage||h->player.manager_owner->state3_spark_frame.stage||h->player.manager_owner->mission_construct.stage||h->player.manager_owner->frame.active||h->player.manager_owner->state3_physics_effects.active||h->player.manager_owner->state3_through_physics_effects.stage||(h->player.manager_owner->gameplay->state_two.active||h->player.manager_owner->gameplay->state_three.stage||h->player.manager_owner->gameplay->state_three_update.stage||h->player.manager_owner->gameplay->state_service.state_four_stage)||h->player.manager_owner->gameplay->state_service.state_one_stage||h->player.manager_owner->gameplay->state_service.state_one_update_stage||h->player.manager_owner->course_reset_stage||(h->player.local_human_index==0&&h->player.manager_owner->gameplay->course_input))return human_retire_guard(life,h,out);int32_t i=h->player.local_human_index;
  if(i<0||i>=2||out!=&h->player.manager_owner->owned_humans[i])return human_retire_guard(life,h,out);}
 int e=player_close_common_continue(life,&h->player,result);if(result->completed)*out=NULL;return e;
}

int ssx3_player_computer_close_continue(struct ssx3_player_computer **out,struct ssx3_sound_cancel_outcome *result)
{
 if(!result)return EINVAL;*result=(struct ssx3_sound_cancel_outcome){0};
 if(!out)return EINVAL;if(!*out){result->completed=1;return 0;}
 struct ssx3_player_computer *c=*out;struct ssx3_player_lifetime *life=c->player.lifecycle;
 if(!life||life->is_computer!=1||&life->derived.computer!=c)return EINVAL;
 player_retirement_status(life,result);
 if(life->parents.gameplay&&life->parents.gameplay->players&&life->parents.gameplay->players->domain_timing.owner)return EBUSY;
 if(c->player.manager_owner){
  struct ssx3_player_manager *manager=c->player.manager_owner;int matched=0,construction_owned=0;
  if(manager->cancellations.construction.active&&(manager->phase_construct.kind==1||manager->phase_construct.kind==2)){
   int actor=manager->phase_construct.kind==2;int32_t count=actor?manager->computer_actor_count:manager->computer_count;
   struct ssx3_player_computer **owners=actor?manager->owned_computer_actors:manager->owned_computers;
   struct ssx3_player **category=actor?manager->computer_actors:manager->computers;
   if(count>=manager->phase_construct.first_count&&count<=5)
    for(int32_t i=manager->phase_construct.first_count;i<count;i++)
     if(out==&owners[i]&&owners[i]==c&&category[i]==&c->player)construction_owned=1;
  }
  if(manager->contact_dispatching||manager->sound_start_borrowers||manager->state3_preframe.stage||manager->state3_input.stage||manager->state3_control.stage||manager->state3_animation.stage||manager->state3_pose_frame.stage||manager->state3_course_progress.stage||manager->state3_effect_frame.stage||manager->state3_post_effects.stage||manager->state3_wake_frame.stage||manager->state3_spark_frame.stage||manager->mission_construct.stage||manager->frame.active||manager->state3_physics_effects.active||manager->state3_through_physics_effects.stage||((manager->gameplay->state_two.active||manager->gameplay->state_three.stage||manager->gameplay->state_three_update.stage||manager->gameplay->state_service.state_four_stage)&&!construction_owned)||(manager->gameplay->state_service.state_one_stage&&!construction_owned)||(manager->gameplay->state_service.state_one_update_stage&&!construction_owned&&!(manager->cancellations.retire_phase.active&&manager->phase_retire_kind&&manager->gameplay->state_service.state_one_retire_call))||manager->course_reset_stage)return EBUSY;
  for(unsigned i=0;i<5;i++){
   if(out==&manager->owned_computers[i]&&manager->computers[i]==&c->player)matched=1;
   if(out==&manager->owned_computer_actors[i]&&manager->computer_actors[i]==&c->player)matched=1;
  }
  if(!matched)return EBUSY;
 }
 int e=player_close_common_continue(life,&c->player,result);
 if(result->completed)*out=NULL;
 else if(e&&!result->pending){
  size_t loans=0;
  if(life->speech_started)ssx3_speech_player_entity_outstanding(&life->speech,&loans);
  ssx3_diagnostic("computer close rider=%d phase=%u camera=%u speech=%zu error=%d",
   c->player.selection_index,life->close_phase,c->player.camera_borrowers,loans,e);
 }
 return e;
}

int ssx3_player_mission_close_continue(struct ssx3_mission_rider **out,struct ssx3_sound_cancel_outcome *result)
{
 if(!result)return EINVAL;*result=(struct ssx3_sound_cancel_outcome){0};
 if(!out)return EINVAL;if(!*out){result->completed=1;return 0;}
 struct ssx3_mission_rider *m=*out;struct ssx3_player *p=&m->human.player;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life||life->is_computer!=2||&life->derived.mission!=m)return EINVAL;
 player_retirement_status(life,result);
 if(life->parents.gameplay&&life->parents.gameplay->players&&life->parents.gameplay->players->domain_timing.owner)return EBUSY;
 if(p->manager_owner){
  struct ssx3_player_manager *manager=p->manager_owner;
  if(out!=&manager->mission_riders[0])return EBUSY;
  struct ssx3_native_gameplay_state *game=manager->gameplay;
  int rebuild_owned=manager->mission_retire_owner==&manager->phase_rebuild_stage&&manager->cancellations.mission_retire.active&&manager->phase_rebuild_stage==1&&
   game&&game->simulation_frame.stage==2&&game->state_two.active&&game->state_two.stage==100&&
   game->state_service.current_present&&game->state_service.current==1&&game->state_service.pending==2;
  int state_one_rebuild=manager->mission_retire_owner==&manager->phase_rebuild_stage&&manager->cancellations.mission_retire.active&&manager->phase_rebuild_stage==1&&
   game&&game->simulation_frame.stage==2&&game->state_service.current_present&&game->state_service.current==1&&
   game->state_service.state_one_mode==1&&game->state_service.state_one_update_stage==5;
  if(manager->contact_dispatching||manager->sound_start_borrowers||manager->state3_preframe.stage||manager->state3_input.stage||manager->state3_control.stage||manager->state3_animation.stage||manager->state3_pose_frame.stage||manager->state3_course_progress.stage||manager->state3_effect_frame.stage||manager->state3_post_effects.stage||manager->state3_wake_frame.stage||manager->state3_spark_frame.stage||manager->mission_construct.stage||manager->frame.active||manager->state3_physics_effects.active||manager->state3_through_physics_effects.stage||((manager->gameplay->state_two.active&&!rebuild_owned)||manager->gameplay->state_three.stage||manager->gameplay->state_three_update.stage||manager->gameplay->state_service.state_four_stage)||manager->gameplay->state_service.state_one_stage||(manager->gameplay->state_service.state_one_update_stage&&!state_one_rebuild)||manager->course_reset_stage)return EBUSY;
 }
 int e=player_close_common_continue(life,p,result);if(result->completed)*out=NULL;return e;
}

int ssx3_player_human_close(struct ssx3_player_human **out)
{
 struct ssx3_sound_cancel_outcome result={0};int e=ssx3_player_human_close_continue(out,&result);return result.operation_error?result.operation_error:e;
}
int ssx3_player_computer_close(struct ssx3_player_computer **out)
{
 struct ssx3_sound_cancel_outcome result={0};int e=ssx3_player_computer_close_continue(out,&result);return result.operation_error?result.operation_error:e;
}
int ssx3_player_mission_close(struct ssx3_mission_rider **out)
{
 struct ssx3_sound_cancel_outcome result={0};int e=ssx3_player_mission_close_continue(out,&result);return result.operation_error?result.operation_error:e;
}

/* 23480: the handler scope and its command stay borrowed until observer
 * detachment. The enclosing game actor serializes this query with retirement. */
int ssx3_player_course_stream_position(const struct ssx3_player *p,float position[4])
{
 if(!p||!p->lifecycle||!position)return EINVAL;
 const struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase)return ECANCELED;
 if(!life->script.constructed)return ENODATA;
 if((int32_t)life->script.module.active_groups<=0){
  memcpy(position,p->motion.position,4*sizeof(float));return 0;
 }
 const struct ssx3_native_script_scope *scope=life->script.handler.scope;
 if(!scope||!scope->command||scope->command->observer_key!=5)return ENODATA;
 int8_t kind;memcpy(&kind,&scope->command->rider.flags[1],1);
 struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!g||!g->process||!g->world||!g->world->render||!g->player_world)return ENODATA;
 float source[4];memcpy(source,p->motion.position,sizeof source);
 float lift=0.0f;
 if(kind>=1&&kind<=4){
  const struct ssx3_player_script_lifecycle_inputs *in=life->script.lifecycle;
  if(!in||!in->paths)return ENODATA;
  int32_t type=kind==1?1:2,index=0;
  if(kind==1||kind==4)index=p->selection_index;
  else if(kind==3){
   if(!g->course)return ENODATA;
   int32_t transition=g->course->mapping.selection;
   index=(transition>=18&&transition<=20)?p->selection_index:
         (transition>=21&&transition<=25)?0:1;
  }
  const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(in->paths,type,index);
  if(!spawn)return ENODATA; /* EBBD0's NULL would be dereferenced. */
  memcpy(source,spawn->position,3*sizeof(float));source[3]=1.0f;
  if(kind==4)lift=g->process->player.special_lift;
 }
 const float *up=g->world->render->unit_axes[2];
 __m128 base=_mm_loadu_ps(source),axis=_mm_loadu_ps(up);
 float start[4],end[4];
 _mm_storeu_ps(start,_mm_add_ps(base,_mm_mul_ps(axis,_mm_set1_ps(-7000.0f))));
 _mm_storeu_ps(end,_mm_add_ps(base,_mm_mul_ps(axis,_mm_set1_ps(200.0f))));
 struct ssx3_player_placement_shape shape;
 int e=ssx3_player_placement_shape_init(&shape,start,end,g->process->player.placement_radius,2);if(e)return e;
 struct ssx3_world_contact contact;float result;
 e=ssx3_player_world_placement(g->player_world,&shape,&contact,&result);if(e)return e;
 enum ssx3_numeric_order hit=ssx3_native_original_compare_f32(result,0.0f);
 if(hit!=SSX3_NUM_LESS&&hit!=SSX3_NUM_UNORDERED)base=_mm_loadu_ps(contact.point);
 _mm_storeu_ps(position,_mm_add_ps(base,_mm_mul_ps(axis,_mm_set1_ps(lift))));
 return 0;
}

/* 15FF80 -> Human 263A0, using its actual retained Player parents. */
int ssx3_player_reset_to_script_object(struct ssx3_player *p,struct ssx3_grid_object *object)
{
 if(!p||!object||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(life->is_computer||&life->derived.human.player!=p)return ENOTSUP;
 if(!life->constructed||life->closing||life->close_phase||p->reset.running)return EBUSY;
 if(p->reset.failure)return p->reset.failure;
 const struct ssx3_player_reset_services *s=&life->reset_services;
 struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!life->load_inputs_bound||!g||s->module!=g||!g->replay||!s->players||!s->render_world||
    !s->renderer||!s->effects||!p->metrics||!p->attached_effects.collection)return ENODATA;
 if(p->manager_owner!=s->players||p->load_state!=7)return EINVAL;
 int32_t local=p->local_human_index;
 if(local>=0&&(!g->views||g->views->closing||local>=2||!g->transition[local]))return ENODATA;
 if((local==0||local==1)&&(!g->views||!g->views->controllers[local]))return ENODATA;
 float matrix[16],direction[4],position[4];
 int e=0;if(object->actor)e=ssx3_grid_actor_object_part_transform(object,-1,matrix);
 else memcpy(matrix,object->draw.lighting_subject.transform,sizeof matrix);
 if(e)return e;
 memcpy(position,matrix+12,sizeof position);
 ssx3_native_project_vector(direction,s->render_world->unit_axes[0],matrix);
 p->reset.running=1;
 e=ssx3_native_replay_cancel_statistics(g->replay,s->players,p->selection_index);
 float penalty=0.0f;if(!e)e=ssx3_rider_metrics_course_reset(p->metrics,1,&penalty);
 if(!e)e=ssx3_player_physics_change_mode(p,s,3);
 if(!e)e=ssx3_player_physics_change_submode(p,s,13);
 if(!e)e=ssx3_player_reset_place(p,s,position,direction,0.0f,5);
 if(!e){p->physics.animation_state.selection_state=2;e=ssx3_player_physics_change_submode(p,s,6);}
 if(!e&&g->views&&local>=0){struct ssx3_transition_manager *t=ssx3_gameplay_module_transition(g,local);
  if(!t)e=ENODATA;else if(ssx3_transition_manager_mode(t)==1)e=ssx3_transition_manager_reset(t);}
 if(!e)e=ssx3_player_effects_reset(p,s->renderer,s->effects,s->settings,ssx3_gameplay_module_splash_views(g));
 if(!e)p->attached_effects.collection->special_attachment_active=0;
 if(!e&&(local==0||local==1))e=ssx3_game_view_controller_reset(g->views->controllers[local],ssx3_player_manager_tick(s->players));
 p->reset.running=0;if(e)p->reset.failure=e;return e;
}
int ssx3_player_reset_to_transform_object(struct ssx3_player *p,struct ssx3_grid_object *object)
{
 if(!p||!object||!p->lifecycle)return EINVAL;
 struct ssx3_player_lifetime *life=p->lifecycle;
 if(!life->constructed||life->closing||life->close_phase||p->reset.running)return EBUSY;
 if(p->reset.failure)return p->reset.failure;
 const struct ssx3_player_reset_services *s=&life->reset_services;
 struct ssx3_native_gameplay_state *g=life->parents.gameplay;
 if(!life->load_inputs_bound||!g||s->module!=g||!g->replay||!s->players||!s->render_world||
    !s->renderer||!s->effects||!p->metrics||!p->attached_effects.collection)return ENODATA;
 if(p->manager_owner!=s->players||p->load_state!=7)return EINVAL;
 float matrix[16],offset[4]={0},delta[4],direction[4],position[4];
 int e=0;if(object->actor)e=ssx3_grid_actor_object_part_transform(object,-1,matrix);
 else memcpy(matrix,object->draw.lighting_subject.transform,sizeof matrix);
 if(e)return e;
 static const float offsets[6][4]={{2.0f,0.0f,0.0f,0.0f},{1.0f,0.0f,0.0f,0.0f},{2.0f,-2.0f,0.0f,0.0f},{2.0f,2.0f,0.0f,0.0f},{1.0f,-2.0f,0.0f,0.0f},{2.0f,1.0f,0.0f,0.0f}};
 if(p->selection_index>=0&&p->selection_index<6)memcpy(offset,offsets[p->selection_index],sizeof offset);
 ssx3_native_project_vector(delta,offset,matrix);
 for(unsigned i=0;i<4;i++)position[i]=ssx3_native_original_add_f32(matrix[12+i],ssx3_native_original_mul_f32(delta[i],100.0f));
 ssx3_native_project_vector(direction,s->render_world->unit_axes[0],matrix);
 float speed=0.0f;{float vx=p->velocity[0],vy=p->velocity[1],vz=p->velocity[2];
  float sq=ssx3_native_original_add_f32(ssx3_native_original_add_f32(ssx3_native_original_mul_f32(vx,vx),ssx3_native_original_mul_f32(vy,vy)),ssx3_native_original_mul_f32(vz,vz));
  if(ssx3_native_original_compare_f32(sq,0.0f)==SSX3_NUM_GREATER)speed=ssx3_native_original_sqrt_f32(sq);}
 p->reset.running=1;
 e=ssx3_native_replay_cancel_statistics(g->replay,s->players,p->selection_index);
 float penalty=0.0f;if(!e)e=ssx3_rider_metrics_course_reset(p->metrics,1,&penalty);
 if(!e)e=ssx3_player_physics_change_mode(p,s,0);
 if(!e)e=ssx3_player_physics_change_submode(p,s,0);
 if(!e)e=ssx3_player_reset_place(p,s,position,direction,0.0f,5);
 if(!e){for(unsigned i=0;i<4;i++)p->velocity[i]=ssx3_native_original_mul_f32(p->transform[4+i],speed);}
 if(!e)e=ssx3_player_effects_reset(p,s->renderer,s->effects,s->settings,ssx3_gameplay_module_splash_views(g));
 p->reset.running=0;if(e)p->reset.failure=e;return e;
}
