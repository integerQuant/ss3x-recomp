#ifndef SSX3_NATIVE_MENU_PHYSICS_POSE_H
#define SSX3_NATIVE_MENU_PHYSICS_POSE_H
#include "player/physics/physics_stamp.h"
#include <stdint.h>
struct ssx3_menu_mesh_scene;struct ssx3_menu_pose_snapshot;
struct ssx3_rider_pose {
 float position[4],orientation[4],up[3],minimum[3],maximum[3],center[4],board_min[3],board_max[3];
 unsigned valid,override;
};
int ssx3_rider_pose_sample(const struct ssx3_rider_pose *,const struct ssx3_rider_pose *,float,struct ssx3_rider_pose *);
struct ssx3_menu_pose_anchor {
 float position[4],orientation[4];
 unsigned valid,submode,clip,stance,trick_phase,trick_motion,hips_index_plus_one,rotation_exit;
};
struct ssx3_menu_physics_pose {struct ssx3_rider_pose rider;struct ssx3_menu_pose_anchor anchor;struct ssx3_native_physics_stamp time;uint64_t cut;struct ssx3_menu_pose_snapshot *pose,*display;float scale[4];unsigned settle,settle_span;};
struct ssx3_menu_physics_history {struct ssx3_menu_physics_pose current,previous,older;uint64_t cut,recovery_step;};
void ssx3_menu_physics_chase_position(const struct ssx3_menu_physics_pose *,const struct ssx3_menu_physics_pose *,
 const struct ssx3_menu_physics_pose *,float,const float [4],float [4]);
int ssx3_menu_physics_pose_settle(const struct ssx3_menu_physics_pose *,struct ssx3_menu_physics_pose *);
int ssx3_menu_scene_physics_prepare(struct ssx3_menu_mesh_scene *,const struct ssx3_native_physics_stamp *,struct ssx3_menu_physics_pose *);
int ssx3_menu_scene_physics_admit(struct ssx3_menu_mesh_scene *,const struct ssx3_menu_physics_pose *);
void ssx3_menu_scene_physics_commit(struct ssx3_menu_mesh_scene *,struct ssx3_menu_physics_pose *);
void ssx3_menu_physics_pose_release(struct ssx3_menu_physics_pose *);
const struct ssx3_menu_physics_pose *ssx3_menu_physics_recovery_pose(const struct ssx3_menu_physics_history *,uint64_t);
int ssx3_menu_scene_physics_cut(struct ssx3_menu_mesh_scene *);
int ssx3_menu_scene_physics_pair(struct ssx3_menu_mesh_scene *,struct ssx3_menu_physics_pose *,struct ssx3_menu_physics_pose *);
int ssx3_menu_scene_physics_sample_acquire(struct ssx3_menu_mesh_scene *,const struct ssx3_native_physics_stamp *,const struct ssx3_native_physics_stamp *,uint64_t,float,struct ssx3_menu_pose_snapshot **);
int ssx3_menu_physics_sample(const struct ssx3_menu_physics_pose *,const struct ssx3_menu_physics_pose *,float,struct ssx3_menu_pose_snapshot **);
#endif
