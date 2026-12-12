#include "native_player_step.h"
#include "native_player_presentation.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include "native_menu_mesh_scene.h"
#include "native_menu_animation_owner.h"
#include "native_menu_scene_lifetime.h"
#include "native_menu_physics_pose.h"
#include <errno.h>
#include <string.h>
int ssx3_player_physics_discontinuity(struct ssx3_player *p)
{
 if(!p)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 return scene?ssx3_menu_scene_physics_cut(scene):0;
}
int ssx3_player_manager_physics_epoch(struct ssx3_player_manager *m)
{
 if(!m||!m->constructed)return EINVAL;
 if(m->domain_timing.owner)return EBUSY;
 if(m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->contact_dispatching)return EBUSY;
 if(m->physics_epoch==UINT64_MAX)return EOVERFLOW;
 struct ssx3_menu_mesh_scene *scenes[6]={0};unsigned count=0;
 for(unsigned i=0;i<6;i++)if(m->players[i]){
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(m->players[i]->scene_lifetime);
  if(!scene)continue;unsigned seen=0;for(unsigned j=0;j<count;j++)if(scenes[j]==scene)seen=1;
  if(!seen){if(scene->physics_history.cut==UINT64_MAX)return EOVERFLOW;scenes[count++]=scene;}
 }
 for(unsigned i=0;i<count;i++){int e=ssx3_menu_scene_physics_cut(scenes[i]);if(e)return e;}
 ++m->physics_epoch;m->physics_steps=0;m->physics_since_legacy=0;return 0;
}
void ssx3_player_step_poses_release(struct ssx3_player_step *step)
{
 if(!step)return;
 for(unsigned i=0;i<6;i++)ssx3_menu_physics_pose_release(&step->poses[i]);
 memset(step->pose_scenes,0,sizeof step->pose_scenes);
}
void ssx3_player_capture_rider_pose(const struct ssx3_player *p,struct ssx3_rider_pose *r)
{
  memcpy(r->position,p->motion.position,sizeof r->position);
  memcpy(r->orientation,p->orientation,sizeof r->orientation);
  memcpy(r->up,p->transform+8,sizeof r->up);
  memcpy(r->minimum,p->motion.pose_460,sizeof r->minimum);
  memcpy(r->maximum,p->motion.pose_470,sizeof r->maximum);
  memcpy(r->center,p->bounds_center,sizeof r->center);
  r->override=p->pose_override!=0;
  if(r->override){
   memcpy(r->board_min,p->physics.board.previous_position,sizeof r->board_min);
   memcpy(r->board_max,p->physics.board.initial_position,sizeof r->board_max);
  }
  r->valid=1;
}
int ssx3_player_step_poses_complete(struct ssx3_player_manager *m)
{
 int e=ssx3_player_step_validate(m);if(e)return e;
 struct ssx3_player_step *step=&m->state3_pose_frame;
 if(!step->executing||step->stage!=7||step->index!=step->count)return EBUSY;
 for(unsigned i=0;i<step->count;i++){
  struct ssx3_player *p=step->roster[i];
  if(!p||step->pose_scenes[i]!=ssx3_menu_scene_lifetime_scene(p->scene_lifetime))return EBUSY;
  e=ssx3_menu_scene_physics_admit(step->pose_scenes[i],&step->poses[i]);if(e)return e;
 }
 for(unsigned i=0;i<step->count;i++){
  struct ssx3_player *p=step->roster[i];
  struct ssx3_menu_physics_pose *record=&step->poses[i];
  ssx3_player_capture_rider_pose(p,&record->rider);
  record->submode=p->physics.submode;
  if(p->load_prefix.animation.animation)record->clip=p->load_prefix.animation.animation->current[2];
  e=ssx3_menu_physics_pose_settle(&step->pose_scenes[i]->physics_history.current,record);if(e)return e;
 }
 for(unsigned i=0;i<step->count;i++){
  struct ssx3_player *p=step->roster[i];
  memcpy(p->physics_pose_position,p->motion.position,sizeof p->physics_pose_position);
  memcpy(p->physics_pose_orientation,p->orientation,sizeof p->physics_pose_orientation);
  p->physics_pose_matrix_generation=step->pose_scenes[i]->matrix_generation;
  ssx3_menu_scene_physics_commit(step->pose_scenes[i],&step->poses[i]);
 }
 ++m->physics_steps;return 0;
}
