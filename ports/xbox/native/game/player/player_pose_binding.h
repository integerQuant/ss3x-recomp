#ifndef SSX3_NATIVE_PLAYER_POSE_BINDING_H
#define SSX3_NATIVE_PLAYER_POSE_BINDING_H
#include <stdint.h>
struct ssx3_menu_mesh_scene;
/* Actual 26910 state-6 cached names and masks. Values are global indices in
 * the Player-owned scene, not indexes in a frontend actor or Xbox pointers. */
struct ssx3_player_pose_binding {
 int32_t board_root,board_child,hips,head,middle_spine;
 int32_t left_hand,left_forearm,right_hand,right_forearm;
 int32_t right_thigh,right_shin,right_foot,left_thigh,left_shin,left_foot;
 uint64_t full_upper,upper,neck,morph;
 uint8_t availability_900,availability_930,availability_960;
};
/* 26910 state 6: actual 209AE0 group disables, then 209C70's distinct
 * filtered-animation mask for the admitted rider and board groups. */
int ssx3_player_scene_initialize_animation_masks(struct ssx3_menu_mesh_scene *);
/* The caller owns a fully loaded real Player scene throughout this operation
 * and must invoke it at 26910's actual state-6 point. */
int ssx3_player_pose_binding_resolve(struct ssx3_player_pose_binding *,const struct ssx3_menu_mesh_scene *);
/* 2712E..27310 runs after the second actual animation evaluation. */
int ssx3_player_pose_binding_finish_availability(struct ssx3_player_pose_binding *,const struct ssx3_menu_mesh_scene *);
#endif
