#ifndef SSX3_NATIVE_MENU_SCENE_POSE_H
#define SSX3_NATIVE_MENU_SCENE_POSE_H
#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>
struct ssx3_menu_pose_origin;
struct ssx3_menu_pose_snapshot {
 _Atomic size_t refs;
 const struct ssx3_menu_pose_origin *origin;
 uint64_t generation;
 size_t count;
 const float (*current)[16],(*scaled)[16],(*bones)[8];
};
struct ssx3_menu_mesh_scene;
struct ssx3_render_world;
/* Real 20BAF0/20BC20 pose propagation. The actor admits stable, disjoint
 * hierarchy/backing and root inputs through the synchronous operation. */
int ssx3_menu_scene_compose_pose(struct ssx3_menu_mesh_scene *,const float roots[2][8],
 const struct ssx3_render_world *);
int ssx3_menu_scene_publish_pose(struct ssx3_menu_mesh_scene *);
struct ssx3_menu_pose_snapshot *ssx3_menu_scene_pose_borrow(struct ssx3_menu_mesh_scene *);
void ssx3_menu_scene_pose_release(struct ssx3_menu_pose_snapshot **);
void ssx3_menu_scene_pose_origin_release(struct ssx3_menu_pose_origin **);
int ssx3_menu_scene_update_pose_matrices(struct ssx3_menu_mesh_scene *);
#endif
