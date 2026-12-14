#include "player/player_manager_frame.h"
#include "player/player_manager.h"
#include "player/player_step.h"
#include "player/player_manager_state3_pose_frame.h"
#include "player/player_owner.h"
#include "player/player_lifecycle.h"
#include "player/player_reset.h"
#include "replay/player_causal_input.h"
#include "player/player_manager_countdown.h"
#include "player/player_manager_state3_physics_effects.h"
#include "physics/player_proximity.h"
#include "player/player_post_frame.h"
#include "player/player_focus.h"
#include "player/player_danger.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include "services/actor.h"
#include "services/process_callbacks.h"
#include "gameplay/gameplay_course_input.h"
#include "rendering/renderer_owner.h"
#include "frontend/menu_scene_lifetime.h"
#include "frontend/menu_animation_update.h"
#include "frontend/menu_mesh_scene.h"
#include "frontend/menu_scene_pose.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
static int cancellation_busy(const struct ssx3_player_manager *m,int roster)
{
 if(!m)return 0;const struct ssx3_player_manager_cancellations *c=&m->cancellations;
 return c->frame.active||c->prefix.active||c->preframe.active||c->input.active||c->control.active||
  c->animation.active||c->pose.active||c->course.active||c->effects.active||c->wake.active||c->spark.active||
  c->physics.active||c->through_physics.active||c->proximity.active||c->course_reset.active||c->construction.active||c->retire_phase.active||
  c->mission_construct.active||c->mission_retire.active||c->populated.active||(c->roster.active&&!roster)||c->retire_human.active||
  m->state3_post_effects.aborting||(m->focus&&m->focus->frame.cancel.active)||(m->danger&&m->danger->frame_cancel.active);
}
int ssx3_player_manager_cancellation_busy(const struct ssx3_player_manager *m)
{return cancellation_busy(m,0);}
int ssx3_player_manager_roster_cancellation_conflict(const struct ssx3_player_manager *m)
{return cancellation_busy(m,1);}
unsigned ssx3_player_manager_frame_count(const struct ssx3_player_manager *m)
{return m->frame.active?m->frame.count:2;}
struct ssx3_player *ssx3_player_manager_frame_player(const struct ssx3_player_manager *m,unsigned i)
{return m->frame.active?(i<m->frame.count?m->frame.roster[i]:NULL):(i<2?m->players[i]:NULL);}
int ssx3_player_manager_frame_owns(const struct ssx3_player_manager *m,unsigned i,const struct ssx3_player *p)
{return p&&p->manager_owner==m&&p==ssx3_player_manager_frame_player(m,i)&&(m->frame.active||(i<2&&m->humans[i]==p));}
int ssx3_player_manager_select_update_roster(const struct ssx3_player_manager *m,struct ssx3_player *out[6],unsigned *count)
{
 if(!m||!out||!count||!m->constructed||!m->gameplay)return EINVAL;*count=0;
 if(m->human_count<0||m->human_count>2||m->computer_count<0||m->computer_count>5||
    m->computer_actor_count<0||m->computer_actor_count>5||m->mission_count<0||m->mission_count>1)return ERANGE;
 unsigned n=0;
 if(m->mission_count&&m->human_count){
  int32_t mode=1;if(m->gameplay->course_input){int e=ssx3_native_gameplay_course_input_mode(m->gameplay,&mode);if(e)return e;}
  out[n++]=m->humans[0];
  if(mode)out[n++]=ssx3_player_mission_player(m->mission_riders[0]);
 }else{
  for(int i=0;i<m->human_count;i++)out[n++]=m->humans[i];
  if(m->state_flag_15)for(int i=0;i<m->computer_count;i++){if(n==6)return ERANGE;out[n++]=m->computers[i];}
  if(m->state_flag_8c)for(int i=0;i<m->computer_actor_count;i++){if(n==6)return ERANGE;out[n++]=m->computer_actors[i];}
 }
 for(unsigned i=0;i<n;i++)if(!out[i])return ENODATA;
 *count=n;return 0;
}
static int snapshot(struct ssx3_player_manager *m,int publish_focus)
{
 unsigned n=0;int e=ssx3_player_manager_select_update_roster(m,m->frame.roster,&n);if(e)return e;
 for(unsigned i=0;i<n;i++)if(m->frame.roster[i]->manager_owner!=m||m->frame.roster[i]->load_state!=7||
    m->frame.roster[i]->load_reset_pending||m->frame.roster[i]->load_error)return ENODATA;
 if(m->mission_count&&m->human_count){struct ssx3_player *p=n==1?ssx3_player_mission_player(m->mission_riders[0]):m->humans[0];
  if(!p||p->manager_owner!=m||p->load_state!=7||p->load_reset_pending||p->load_error)return ENODATA;
  if(publish_focus)ssx3_player_publish_focus(p);
 }
 m->frame.count=n;return 0;
}
/*24B70 updates one Player completely before visiting the next. It performs
 * neither input/Physics/effect passes nor1F330; Focus/Danger still follow. */
static int paused_player(struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s)
{
 struct ssx3_player *p=m->frame.roster[m->frame.index];
 if(m->frame.phase==0){int e=ssx3_player_physics_discontinuity(p);if(e)return e;}
 if(m->frame.phase==0){int e=ssx3_player_update_transform(p,s->render_world->normalization_refinement,s->render_world->normalization_half);if(e)return e;m->frame.phase=1;}
 if(!p->effect_owner_active){
  if(m->frame.phase==1){int e=ssx3_player_animation_update(p->load_prefix.animation.animation,s->animations,s->catalog,s->random,
    p->load_prefix.character_mask,p->animation_filter,1.0f,s->render_world->identity_transform,p);if(e)return e;m->frame.phase=2;}
  if(m->frame.phase==2){struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
   if(!scene)return ENODATA;int e=ssx3_player_compose_pose(p,scene,s->render_world);if(e)return e;}
 }
 m->frame.phase=0;return 0;
}
static int fail(struct ssx3_player_manager *m,int e)
{
 if(!m->frame.error){
  m->frame.error=e?e:EIO;
  struct ssx3_player_causal_status status=ssx3_player_causal_inputs_status(m->domain_timing.inputs);
  m->frame.error_cleanup=m->domain_timing.input_terminal&&!status.operation_error&&status.cleanup_error==m->frame.error;

  fprintf(stderr,"native player frame failed: error=%d stage=%u index=%u count=%u phase=%u tick=%u state=%d through=%u preframe=%u/%u input=%u/%u control=%u/%u animation=%u/%u pose=%u/%u course=%u/%u effects=%u/%u post=%u/%u wake=%u/%u spark=%u/%u physics=%u/%u\n",
   m->frame.error,m->frame.stage,m->frame.index,m->frame.count,m->frame.phase,m->tick,m->state,
   m->state3_through_physics_effects.stage,m->state3_preframe.stage,m->state3_preframe.index,
   m->state3_input.stage,m->state3_input.index,m->state3_control.stage,m->state3_control.index,
   m->state3_animation.stage,m->state3_animation.index,m->state3_pose_frame.stage,m->state3_pose_frame.index,
   m->state3_course_progress.stage,m->state3_course_progress.index,m->state3_effect_frame.stage,m->state3_effect_frame.index,
   m->state3_post_effects.stage,m->state3_post_effects.index,m->state3_wake_frame.stage,m->state3_wake_frame.index,
   m->state3_spark_frame.stage,m->state3_spark_frame.index,m->state3_physics_effects.phase,m->state3_physics_effects.index);
 }
 return m->frame.error;
}
static int frame_legacy_prefix(struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s)
{
 int e;
 if(m->frame.stage==1){ /*15440 then14400, once only. */
  e=ssx3_player_manager_dispatch_state(m);if(e)return fail(m,e);
  m->frame.stage=2;
 }
 if(m->frame.stage==2){
  e=ssx3_player_manager_update_proximity(m,s);if(e)return fail(m,e);
  e=snapshot(m,1);if(e)return fail(m,e);
  m->frame.prefix_done=1;m->frame.paused=(m->gameplay->process->camera.frame_flags&1u)!=0;m->frame.stage=3;
 }
 return 0;
}
static int frame_player_update(struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s)
{
 int e;
 if(m->frame.stage==3){
  if(!m->frame.count)m->frame.stage=5;
  else if(m->frame.paused){
   while(m->frame.index<m->frame.count){e=paused_player(m,s);if(e)return fail(m,e);++m->frame.index;}
   m->frame.index=0;m->frame.stage=5;
  }else{int done=0;e=ssx3_player_manager_state3_through_physics_effects(m,&done);
   if(e){if(e==EBUSY&&!m->state3_post_effects.error&&(m->state3_post_effects.query_active||
      (m->state3_course_progress.finish_stage==5&&!m->state3_course_progress.error&&!m->state3_effect_frame.error)))return e;return fail(m,e);}
   if(!done)return EBUSY;m->frame.stage=4;
  }
 }
 return 0;
}
static int frame_legacy_suffix(struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s,int *completed)
{
 int e;
 if(m->frame.stage==4){
  while(m->frame.index<m->frame.count){e=ssx3_player_post_frame(m->frame.roster[m->frame.index],s,&m->frame.phase);if(e)return fail(m,e);++m->frame.index;}
  m->frame.index=0;m->frame.stage=5;
 }
 if(m->frame.stage==5){int done=0;e=ssx3_player_focus_frame(m->focus,m,s,&done);if(e)return fail(m,e);if(!done)return EBUSY;m->frame.stage=6;}
 if(m->frame.stage==6){e=ssx3_danger_frame(m->danger);if(e)return fail(m,e);m->frame.stage=7;}
 /* Source12304..1230A: this is the only success publication. All native
  * callbacks and their retained operations above have actually completed. */
 if(m->frame.stage!=7||m->tick!=m->frame.tick)return fail(m,EBUSY);
 ++m->tick;m->physics_since_legacy=0;ssx3_player_computer_receipts_clear(m);ssx3_player_ground_receipts_clear(m);memset(&m->frame,0,sizeof m->frame);*completed=1;return 0;
}
static int frame_admit(struct ssx3_player_manager *m,int *completed,struct ssx3_player_reset_services *services)
{
 if(!m||!completed||!m->constructed||!m->gameplay||!m->gameplay->process)return EINVAL;*completed=0;
 if(m->mission_construct.stage||m->populated_init.stage||m->shutdown_stage||m->course_reset_stage||m->transition_reset_stage)return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m)||m->phase_construct.kind||m->phase_retire_kind)return EBUSY;
 if(m->frame.error)return m->frame.error;
 if(m->frame.active&&m->frame.stage==8)return EBUSY;
 if(!m->frame.active){
  if(m->state3_through_physics_effects.stage||m->state3_physics_effects.active||m->state3_spark_frame.stage||
     m->state3_wake_frame.stage||m->state3_post_effects.stage||m->state3_effect_frame.stage||m->state3_course_progress.stage||
     m->state3_pose_frame.stage||m->state3_animation.stage||m->state3_control.stage||m->state3_input.stage||m->state3_preframe.stage||m->state3_prefix_stage)return EBUSY;
  m->frame.active=1;m->frame.stage=1;m->frame.tick=m->tick;
 }
 int e=ssx3_player_manager_course_reset_inputs(m,services);if(e)return fail(m,e);
 if(!services->render_world||!m->focus||!m->danger)return fail(m,ENODATA);
 return 0;
}

static int frame_continue(struct ssx3_player_manager *m,int *completed)
{
 if(m&&((m->frame.active&&m->frame.domain)||m->domain_timing.owner)){if(completed)*completed=0;return EBUSY;}
 struct ssx3_player_reset_services s={0};int e=frame_admit(m,completed,&s);if(e)return e;
 e=frame_legacy_prefix(m,&s);if(e)return e;
 e=frame_player_update(m,&s);if(e)return e;
 return frame_legacy_suffix(m,&s,completed);
}
int ssx3_player_manager_frame(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed||!m->constructed||!m->gameplay||!m->gameplay->process)return EINVAL;*completed=0;
 if(m->frame_executing||m->frame_operation)return EBUSY;
 if(!m->gameplay->process->callbacks)return ENODATA;
 struct ssx3_native_actor_operation operation={0};
 int e=ssx3_native_actor_operation_begin(m->gameplay->process->callbacks->actor,&operation,NULL);if(e)return e;
 m->frame_operation=&operation;m->frame_executing=1;e=frame_continue(m,completed);m->frame_executing=0;
 int ended=ssx3_native_actor_operation_end(&operation);m->frame_operation=NULL;return e?e:ended;
}
static int domain_enter(struct ssx3_player_manager *m,struct ssx3_native_actor_operation *operation)
{
 if(!m||!m->constructed||!m->gameplay||!m->gameplay->process)return EINVAL;
 if(m->frame_executing||m->frame_operation)return EBUSY;
 if(!m->gameplay->process->callbacks)return ENODATA;
 int e=ssx3_native_actor_operation_begin(m->gameplay->process->callbacks->actor,operation,NULL);if(e)return e;
 m->frame_operation=operation;m->frame_executing=1;return 0;
}
static int domain_leave(struct ssx3_player_manager *m,struct ssx3_native_actor_operation *operation,int e)
{
 m->frame_executing=0;int ended=ssx3_native_actor_operation_end(operation);m->frame_operation=NULL;return e?e:ended;
}
static int player_physics_proof(const struct ssx3_player_manager *m,const struct ssx3_player *p,const struct ssx3_menu_mesh_scene *scene)
{
 if(!scene)return ENODATA;
 const struct ssx3_menu_physics_history *h=&scene->physics_history;
 if(!m->physics_steps||!h->current.pose)return ENODATA;
 if(scene->pose_pending||!scene->pose_snapshot||h->current.cut!=h->cut||h->current.time.owner!=m->physics_generation||
    h->current.time.epoch!=m->physics_epoch||h->current.time.step!=m->physics_steps||h->current.time.rate!=90||
    h->current.pose->origin!=scene->pose_origin||h->current.pose->matrix_generation!=scene->matrix_generation||
    p->physics_pose_matrix_generation!=scene->matrix_generation||
    memcmp(p->physics_pose_position,p->motion.position,sizeof p->physics_pose_position)||
    memcmp(p->physics_pose_orientation,p->orientation,sizeof p->physics_pose_orientation)||
    memcmp(h->current.scale,scene->scale,sizeof h->current.scale))return ESTALE;
 return 0;
}
static int current_physics_proof(struct ssx3_player_manager *m)
{
 for(unsigned i=0;i<m->frame.count;i++){
  struct ssx3_player *p=m->frame.roster[i];struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
  int e=player_physics_proof(m,p,scene);if(e)return e;
 }
 return 0;
}
static int rejoin_physics_pose(struct ssx3_player_manager *m,const struct ssx3_player_reset_services *s)
{
 if(!s->render_world)return ENODATA;
 for(unsigned i=0;i<m->frame.count;i++){
  struct ssx3_player *p=m->frame.roster[i];
  if(!ssx3_player_manager_frame_owns(m,i,p)||p->load_state!=7||p->load_reset_pending)return EBUSY;
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);if(!scene)return ENODATA;
  int e=player_physics_proof(m,p,scene);
  if(e||p->effect_owner_active){if(e&&e!=ENODATA&&e!=ESTALE)return e;e=ssx3_player_rejoin_pose(p,scene,s->render_world);if(e)return e;}
 }
 return 0;
}
int ssx3_player_manager_physics_begin(struct ssx3_player_manager *m,const void *owner,int *ready)
{
 if(!owner||!ready)return EINVAL;*ready=0;struct ssx3_native_actor_operation operation={0};int e=domain_enter(m,&operation);if(e)return e;
 if(m->frame.active||(m->domain_timing.owner&&m->domain_timing.owner!=owner)){e=EBUSY;goto out;}
 if(m->gameplay->process->camera.frame_flags&1u){e=ENOTSUP;goto out;}
 struct ssx3_player_reset_services s={0};e=frame_admit(m,ready,&s);
 if(m->frame.active){m->frame.domain=1;m->frame.domain_owner=owner;m->frame.physics_only=1;m->frame.step_rate=90;}
 if(e)goto out;
 e=snapshot(m,0);if(e){e=fail(m,e);goto out;}
 if(!m->frame.count){e=fail(m,ENOTSUP);goto out;}
 m->frame.pose_count=m->physics_since_legacy;m->frame.stage=3;*ready=1;
out:return domain_leave(m,&operation,e);
}
int ssx3_player_manager_physics_step(struct ssx3_player_manager *m,const void *owner,int *completed)
{
 if(!owner||!completed)return EINVAL;*completed=0;struct ssx3_native_actor_operation operation={0};int e=domain_enter(m,&operation);if(e)return e;
 if(!m->frame.active||!m->frame.physics_only||m->frame.domain_owner!=owner||m->frame.stage!=3||m->frame.error){e=m->frame.error?m->frame.error:EBUSY;goto out;}
 if(m->physics_since_legacy==UINT64_MAX){e=EOVERFLOW;goto out;}
 e=ssx3_player_manager_state3_through_pose(m,completed);
 if(*completed){++m->physics_since_legacy;m->frame.pose_count=m->physics_since_legacy;}
 if(e&&(e!=EBUSY||m->state3_pose_frame.error))e=fail(m,e);
out:return domain_leave(m,&operation,e);
}
int ssx3_player_manager_physics_end(struct ssx3_player_manager *m,const void *owner,int *completed)
{
 if(!owner||!completed)return EINVAL;*completed=0;struct ssx3_native_actor_operation operation={0};int e=domain_enter(m,&operation);if(e)return e;
 if(!m->frame.active||!m->frame.physics_only||m->frame.domain_owner!=owner||m->frame.stage!=3||m->frame.error||m->domain_timing.prepared||m->state3_pose_frame.stage||m->state3_pose_frame.executing){e=m->frame.error?m->frame.error:EBUSY;goto out;}
 memset(&m->frame,0,sizeof m->frame);*completed=1;
out:return domain_leave(m,&operation,e);
}
static int needs_timed_pose(const struct ssx3_player_manager *m,const void *owner)
{
 const struct ssx3_native_gameplay_state *g=m->gameplay;
 return m->domain_timing.owner||(owner==&g->schedule&&g->update_frame.handoff_generation&&
    g->update_frame.handoff_generation==m->physics_generation&&g->update_frame.stage==6&&g->simulation_frame.stage==13);
}
int ssx3_player_manager_domain_begin(struct ssx3_player_manager *m,const void *owner,int *ready)
{
 if(!owner||!ready)return EINVAL;*ready=0;struct ssx3_native_actor_operation operation={0};
 int e=domain_enter(m,&operation);if(e)return e;
 if(m->domain_timing.owner&&m->domain_timing.owner!=owner){e=EBUSY;goto out;}
 if(m->frame.active&&(!m->frame.domain||m->frame.physics_only||m->frame.domain_owner!=owner)){e=EBUSY;goto out;}
 struct ssx3_player_reset_services s={0};e=frame_admit(m,ready,&s);
 if(m->frame.active&&!m->frame.domain){m->frame.domain=1;m->frame.domain_owner=owner;}
 if(e)goto out;
 if(m->frame.pose_boundary||m->frame.stage>3){e=EBUSY;goto out;}
 e=frame_legacy_prefix(m,&s);if(e)goto out;
 if(m->frame.paused){e=fail(m,ENOTSUP);goto out;}
 if(needs_timed_pose(m,owner)){m->frame.pose_count=m->physics_since_legacy;m->frame.pose_proven=current_physics_proof(m)==0;}
 *ready=1;
out:return domain_leave(m,&operation,e);
}
int ssx3_player_manager_domain_step(struct ssx3_player_manager *m,const void *owner,unsigned rate,int *completed)
{
 if(!owner||!completed)return EINVAL;*completed=0;struct ssx3_native_actor_operation operation={0};
 int e=domain_enter(m,&operation);if(e)return e;
 if(!m->frame.active||!m->frame.domain||m->frame.physics_only||m->frame.domain_owner!=owner||m->frame.stage!=3||m->frame.pose_boundary){e=EBUSY;goto out;}
 if(m->frame.error){e=m->frame.error;goto out;}
 if(!m->frame.prefix_done||!m->frame.count){e=ENOTSUP;goto out;}
 if(rate==90){if(m->physics_since_legacy==UINT64_MAX){e=EOVERFLOW;goto out;}
  e=ssx3_player_domain_timing_validate(m,m->domain_timing.cutoff_ns,m->domain_timing.sequence);if(e)goto out;}
 else if(rate==60){if(needs_timed_pose(m,owner)){e=EBUSY;goto out;}if(m->frame.pose_count){e=ENOTSUP;goto out;}}
 else {e=ENOTSUP;goto out;}
 m->frame.step_rate=rate;
 e=ssx3_player_manager_state3_through_pose(m,completed);
 if(*completed){if(rate==90){++m->physics_since_legacy;m->frame.pose_count=m->physics_since_legacy;m->frame.pose_proven=1;}else ++m->frame.pose_count;}
 if(e&&(e!=EBUSY||m->state3_pose_frame.error))e=fail(m,e);
out:return domain_leave(m,&operation,e);
}
int ssx3_player_manager_domain_finish(struct ssx3_player_manager *m,const void *owner,int *completed)
{
 if(!owner||!completed)return EINVAL;*completed=0;struct ssx3_native_actor_operation operation={0};
 int e=domain_enter(m,&operation);if(e)return e;
 if(!m->frame.active||!m->frame.domain||m->frame.physics_only||m->frame.domain_owner!=owner){e=EBUSY;goto out;}
 if(m->frame.error){e=m->frame.error;goto out;}
 if(m->domain_timing.prepared){e=EBUSY;goto out;}
 if(m->state3_pose_frame.stage||m->state3_pose_frame.executing){e=EBUSY;goto out;}
 if(m->frame.stage<3){e=EBUSY;goto out;}
 if(m->frame.stage==3&&!m->frame.pose_boundary&&needs_timed_pose(m,owner)){
  struct ssx3_player_reset_services s={0};e=ssx3_player_manager_course_reset_inputs(m,&s);if(!e)e=rejoin_physics_pose(m,&s);
  if(e){e=fail(m,e);goto out;}m->frame.pose_proven=1;
 }
 if(m->frame.stage==3&&m->frame.count&&!m->frame.pose_count&&!m->frame.pose_proven){e=ENOTSUP;goto out;}
 if(m->frame.stage==3){m->frame.pose_boundary=1;struct ssx3_player_reset_services s={0};
  e=ssx3_player_manager_course_reset_inputs(m,&s);if(e){e=fail(m,e);goto out;}
  e=frame_player_update(m,&s);if(e)goto out;
 }
 {struct ssx3_player_reset_services s={0};e=ssx3_player_manager_course_reset_inputs(m,&s);if(e){e=fail(m,e);goto out;}
  if(!s.render_world||!m->focus||!m->danger){e=fail(m,ENODATA);goto out;}
  e=frame_legacy_suffix(m,&s,completed);}
out:return domain_leave(m,&operation,e);
}
int ssx3_player_manager_domain_start90(struct ssx3_player_manager *m,const void *owner,int *ready)
{
 if(!owner||!ready)return EINVAL;*ready=0;struct ssx3_native_actor_operation operation={0};int e=domain_enter(m,&operation);if(e)return e;
 if(!m->frame.physics_only)e=ENOTSUP;
 else e=ssx3_player_domain_timing_start(m,owner,ready);
 return domain_leave(m,&operation,e);
}
int ssx3_player_manager_domain_prepare90(struct ssx3_player_manager *m,const void *owner,uint64_t *cutoff,int *ready)
{
 if(!owner||!cutoff||!ready)return EINVAL;*cutoff=0;*ready=0;struct ssx3_native_actor_operation operation={0};
 int e=domain_enter(m,&operation);if(e)return e;
 if((!m->frame.physics_only&&!m->frame.prefix_done)||m->frame.error)e=m->frame.error?m->frame.error:ENOTSUP;
 else e=ssx3_player_domain_timing_prepare(m,owner,cutoff,ready);
 return domain_leave(m,&operation,e);
}
int ssx3_player_manager_domain_end_admit(struct ssx3_player_manager *m,const void *owner)
{
 if(!owner)return EINVAL;struct ssx3_native_actor_operation operation={0};int e=domain_enter(m,&operation);if(e)return e;
 const struct ssx3_player_domain_timing *o=&m->domain_timing;
 if(o->owner!=owner||o->generation!=m->physics_generation||o->epoch!=m->physics_epoch)e=ESTALE;
 else if(o->error)e=o->error;
 else if(o->input_terminal){struct ssx3_player_causal_status status=ssx3_player_causal_inputs_status(o->inputs);e=status.operation_error?status.operation_error:status.cleanup_error?status.cleanup_error:EIO;}
 else if(!o->clock.active||!o->clock.paused||o->closing||o->prepared||o->world||m->frame.active||m->contact_dispatching||
    m->state3_pose_frame.stage||m->state3_pose_frame.executing)e=EBUSY;
 return domain_leave(m,&operation,e);
}
int ssx3_player_manager_domain_end90(struct ssx3_player_manager *m,const void *owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!owner||!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};struct ssx3_native_actor_operation operation={0};
 int e=domain_enter(m,&operation);if(e)return e;
 if(m->frame.active)e=EBUSY;
 else e=ssx3_player_domain_timing_abort(m,owner,out);
 return domain_leave(m,&operation,e);
}
int ssx3_player_manager_frame_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 if(m->frame_executing||m->frame_operation||(m->gameplay&&(m->gameplay->schedule.running||
    ((m->gameplay->schedule.active||m->gameplay->schedule.starting)&&!m->gameplay->schedule.aborting))))return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.frame;ssx3_runtime_cancel_begin(c,m->frame.error_cleanup?0:m->frame.error);
 if(m->frame.active)m->frame.stage=8;
 if(c->cursor==0){
 {struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_player_manager_state3_through_physics_effects_abort_continue(m,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
 }
 if(m->proximity_failure||m->proximity_rank_launch||m->proximity_queue_evict||m->cancellations.proximity.active){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_player_manager_proximity_abort_continue(m,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
 }
 if(m->focus){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_focus_frame_abort_continue(m->focus,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
 }
 if(m->danger){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_danger_frame_abort_continue(m->danger,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
 }
 c->cursor=1;
 }
 if(c->cursor==1){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_domain_timing_abort(m,m->domain_timing.owner,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);c->cursor=2;}
 if(c->cursor!=2)return ssx3_runtime_cancel_pending(c,out,EINVAL);
 ssx3_player_computer_receipts_clear(m);ssx3_player_ground_receipts_clear(m);
 m->physics_since_legacy=0;memset(&m->frame,0,sizeof m->frame);return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_frame_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->frame.active)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_frame_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
