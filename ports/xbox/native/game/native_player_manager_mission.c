#include "native_player_manager.h"
#include "native_player_mission.h"
#include "native_player_lifecycle.h"
#include "native_player_reset.h"
#include "native_player_manager_selection.h"
#include "native_gameplay_course_input.h"
#include "native_gameplay_owner.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_game_services.h"
#include "native_game_services_data.h"
#include "native_menu_scene_lifetime.h"
#include <errno.h>
#include <string.h>
static int failed(struct ssx3_player_manager *m,int e)
{if(!m->mission_construct.error)m->mission_construct.error=e?e:EIO;return m->mission_construct.error;}
int ssx3_player_manager_construct_mission(struct ssx3_player_manager *m,
 struct ssx3_game_services_owner *services,int *completed)
{
 if(!m||!services||!completed||!m->constructed||!m->gameplay||!m->gameplay->process)return EINVAL;
 *completed=0;
 if(m->cancellations.mission_construct.active||m->cancellations.construction.active)return EBUSY;
 if(m->frame.active||m->populated_init.stage||m->phase_construct.kind||m->phase_retire_kind||
    m->shutdown_stage||m->course_reset_stage||m->transition_reset_stage||m->state3_through_physics_effects.stage||m->state3_prefix_stage||m->state3_preframe.stage||
    m->state3_input.stage||m->state3_control.stage||m->state3_animation.stage||m->state3_pose_frame.stage||
    m->state3_course_progress.stage||m->state3_effect_frame.stage||m->state3_post_effects.stage||
    m->state3_wake_frame.stage||m->state3_spark_frame.stage||m->state3_physics_effects.active)return EBUSY;
 if(m->mission_construct.error)return m->mission_construct.error;
 if(!m->mission_construct.stage){
  if(m->mission_count<0||m->mission_count>1||m->player_count<0||m->player_count>6)return ERANGE;
  if(m->mission_count==1){*completed=1;return 0;} /*127E4*/
  if(m->player_count==6)return ERANGE;
  m->mission_construct.stage=1;
 }
 struct ssx3_player_lifecycle_inputs parents;
 if(!m->owned_humans[0])return failed(m,ENODATA);
 int e=ssx3_player_human_lifecycle_inputs_borrow(m->owned_humans[0],&parents);if(e)return failed(m,e);
 if(parents.gameplay!=m->gameplay||parents.services!=services)return failed(m,EINVAL);
 struct ssx3_player_reset_services reset={0};
 e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)return failed(m,e);
 if(m->mission_construct.stage==1){
  int present=0;e=ssx3_game_services_kind_access(services,0,&present);if(e)return failed(m,e);
  if(!present)return failed(m,ENODATA);
  m->mission_construct.selection=m->player_count;
  e=ssx3_native_gameplay_course_input_acquire_controller(m->gameplay,&m->mission_construct.input_loan,&m->mission_construct.input);
  if(e)return failed(m,e);m->mission_construct.stage=2;
 }
 if(m->mission_construct.stage==2){
  e=ssx3_player_mission_create(&m->mission_construct.owner,&parents);if(e)return failed(m,e);
  m->mission_construct.stage=3;
 }
 struct ssx3_mission_rider *owner=m->mission_construct.owner;
 struct ssx3_player *p=ssx3_player_mission_player(owner);if(!p)return failed(m,ENODATA);
 if(m->mission_construct.stage==3){
  p->input=m->mission_construct.input;owner->controller_loan=m->mission_construct.input_loan;
  m->mission_construct.input_loan=NULL;m->mission_construct.stage=4; /*12842..12859*/
 }
 if(m->mission_construct.stage==4){
  struct ssx3_menu_mesh_scene *scene=p->scene_lifetime?ssx3_menu_scene_lifetime_scene(p->scene_lifetime):p->scene_load.scene;
  if(scene){scene->scale[0]=scene->scale[1]=scene->scale[2]=0.5f;scene->scale[3]=1.0f;}
  else {p->scene_load.initial_scale[0]=p->scene_load.initial_scale[1]=p->scene_load.initial_scale[2]=0.5f;
   p->scene_load.initial_scale[3]=1.0f;p->scene_load.initial_scale_pending=1;}
  m->mission_construct.stage=5;
 }
 if(m->mission_construct.stage==5){
  int present=0;e=ssx3_game_services_kind_access(services,3,&present);if(e)return failed(m,e);
  if(!present)return failed(m,ENODATA);
  e=ssx3_player_manager_set_computer_values(parents.characters,parents.service_data,(unsigned)m->mission_construct.selection,5);
  if(e)return failed(m,e);m->mission_construct.stage=6;
 }
 unsigned n=(unsigned)m->mission_construct.selection;
 if(m->mission_construct.stage==6){
  if(n>=6||m->player_count!=(int32_t)n||m->players[n])return failed(m,EBUSY);
  m->players[n]=p;p->selection_index=(int32_t)n;p->local_human_index=0;
  m->mission_construct.stage=7;
 }
 if(m->mission_construct.stage==7){e=ssx3_player_prepare_focus(p,m->focus);if(e)return failed(m,e);m->mission_construct.stage=8;}
 if(m->mission_construct.stage==8){e=ssx3_player_prepare_metrics(p);if(e)return failed(m,e);m->mission_construct.stage=9;}
 if(m->mission_construct.stage==9){
  struct ssx3_native_file_channel *files=NULL;const struct ssx3_player_reset_services *borrowed=NULL;
  e=ssx3_player_human_load_inputs_borrow(m->owned_humans[0],&files,&borrowed);if(e)return failed(m,e);
  int loaded=0;e=ssx3_player_mission_load(owner,files,&reset,&loaded);
  if(e)return failed(m,e);if(!loaded)return 0;m->mission_construct.stage=10;
 }
 if(m->mission_construct.stage==10){
  e=ssx3_player_manager_selection_order(parents.service_data->mode_selection,n,n);if(e)return failed(m,e);
  m->mission_riders[0]=owner;p->manager_owner=m;m->mission_count=1;m->player_count=(int32_t)n+1;
  memset(&m->mission_construct,0,sizeof m->mission_construct);*completed=1;return 0;
 }
 return failed(m,EINVAL);
}
int ssx3_player_manager_construct_mission_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 struct ssx3_runtime_cancel *c=&m->cancellations.mission_construct;ssx3_runtime_cancel_begin(c,m->mission_construct.error);
 ssx3_runtime_cancel_cleanup(c,m->mission_construct.cleanup_error);
 if(!m->mission_construct.stage)return ssx3_runtime_cancel_complete(c,out);
 struct ssx3_player *p=ssx3_player_mission_player(m->mission_construct.owner);
 if(c->cursor==0){if(m->mission_construct.owner){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_player_mission_close_continue(&m->mission_construct.owner,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
  }
  for(unsigned i=0;i<6;i++)if(m->players[i]==p)m->players[i]=NULL;c->cursor=1;
 }
 int e=ssx3_native_gameplay_course_input_release_controller(&m->mission_construct.input_loan);
 if(e)return ssx3_runtime_cancel_pending(c,out,e);
 memset(&m->mission_construct,0,sizeof m->mission_construct);return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_construct_mission_abort(struct ssx3_player_manager *m)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_manager_construct_mission_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}

int ssx3_player_manager_retire_mission_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(m&&m->constructed&&m->cancellations.mission_retire.active)*out=m->cancellations.mission_retire.outcome;
 if(!m||!m->constructed||!m->gameplay)return EINVAL;
 if(m->mission_count<0||m->mission_count>1)return ERANGE;
 if(!m->mission_count){if(m->mission_riders[0])return EBUSY;out->completed=1;return 0;}
 unsigned frame=m->gameplay->simulation_frame.stage;
 int state_two_rebuild=frame==2&&m->gameplay->state_two.active&&m->gameplay->state_two.stage==100&&
  m->phase_rebuild_stage==1&&m->gameplay->state_service.current_present&&m->gameplay->state_service.current==1&&
  m->gameplay->state_service.pending==2;
 if((frame&&!state_two_rebuild&&!ssx3_native_gameplay_course_input_owns_operation(m->gameplay))||m->populated_init.stage||m->mission_construct.stage||m->phase_construct.kind||m->phase_retire_kind||m->transition_reset_stage||m->course_reset_stage)return EBUSY;
 struct ssx3_player *p=ssx3_player_mission_player(m->mission_riders[0]);if(!p)return ENODATA;
 int32_t n=p->selection_index;
 if(n<0||n>=6||m->player_count!=n+1||m->players[n]!=p)return EBUSY;
 struct ssx3_runtime_cancel *c=&m->cancellations.mission_retire;ssx3_runtime_cancel_begin(c,0);
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_mission_close_continue(&m->mission_riders[0],&child);ssx3_runtime_cancel_join(c,&child);
 if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
 m->players[n]=NULL;--m->player_count;m->mission_count=0;m->state_flag_8d=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_retire_mission(struct ssx3_player_manager *m)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_manager_retire_mission_continue(m,&out);return out.operation_error?out.operation_error:e;
}
