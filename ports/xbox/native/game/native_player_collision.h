#ifndef SSX3_NATIVE_PLAYER_COLLISION_H
#define SSX3_NATIVE_PLAYER_COLLISION_H
#include "native_grid_collision_actor.h"
#include <stdint.h>
/* Real Player-owned mutable sphere backing. Rider load2744C and board48610
 * allocate separate owners; their actual pose sources outlive queries. */
struct ssx3_player_collision_body {
 struct ssx3_grid_collision_sphere root,parts[20];
 int32_t root_bone,count,bone_indices[20];
 /* 1F2AC0: zero selects the root; other bits select child spheres. */
 uint32_t selection_mask;
 const float (*poses)[8]; size_t pose_count;
 unsigned configured;
};
/* These four vectors are Player-owned live fields updated together by 29400;
 * this component must be embedded in the actual Player owner, never mirrored
 * from a frontend actor. */
struct ssx3_player_motion {
 float position[4],position_990[4],pose_460[4],pose_470[4];
 struct ssx3_player_collision_body *rider,*board;
};
int ssx3_player_rider_collision_open(struct ssx3_player_motion *);
int ssx3_player_board_collision_open(struct ssx3_player_motion *);
void ssx3_player_rider_collision_close(struct ssx3_player_motion *);
void ssx3_player_board_collision_close(struct ssx3_player_motion *);
/* 1F3960 retains the real model pose; the source Player resolves the ten
 * authored names and root on that same owned model before admission.
 * service_scale comes from the actual4DDD0 caller, not inferred draw state. */
struct ssx3_menu_mesh_scene;
/* The borrowed scene must be the real Player-owned model and remain alive
 * until the rider collision closes. Names resolve once at admission; the
 * caller supplies the actual 4DDD0 service scale at the original load stage. */
int ssx3_player_rider_collision_setup(struct ssx3_player_motion *,const struct ssx3_menu_mesh_scene *,float service_scale);
/* 28D50/1F2A00 copies the current live model centers. */
int ssx3_player_rider_collision_refresh(struct ssx3_player_motion *);
/* 48B50/1F2980: source's actual selected scene bone transform (position and
 * quaternion) and its live model scale; no fallback pose is invented. */
int ssx3_player_collision_setup_board(struct ssx3_player_motion *,const float bone_transform[8],float scale);
/* 29400/1F2A70 moves the four real Player vectors and all owned spheres. */
int ssx3_player_motion_displace(struct ssx3_player_motion *,const float delta[4]);
/* Synchronous query borrows the collision backing for its actual operation. */
int ssx3_player_rider_collision_query(struct ssx3_player_motion *,struct ssx3_grid_collision_actor *,float[4],float[4],int *);
int ssx3_player_board_collision_query(struct ssx3_player_motion *,struct ssx3_grid_collision_actor *,float[4],float[4],int *);
/* 1F2D20: real first overlapping retained sphere pair. */
int ssx3_player_collision_pair(const struct ssx3_player_collision_body *,const struct ssx3_player_collision_body *,
 const float refinement[4],const float half[4],float displacement[4],float point[4],int *hit);
#endif
