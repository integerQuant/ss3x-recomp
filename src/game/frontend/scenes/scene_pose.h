#ifndef SSX3_NATIVE_MENU_SCENE_POSE_H
#define SSX3_NATIVE_MENU_SCENE_POSE_H
#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>
enum ssx3_menu_pose_publication_kind { SSX3_MENU_POSE_INITIAL,SSX3_MENU_POSE_WEIGHTS,SSX3_MENU_POSE_MATRICES,SSX3_MENU_POSE_SAMPLED };
struct ssx3_menu_pose_origin;
struct ssx3_menu_pose_snapshot {
 _Atomic size_t refs;
 const struct ssx3_menu_pose_origin *origin;
 uint64_t generation,matrix_generation;
 enum ssx3_menu_pose_publication_kind kind;
 float scale[4];
 size_t count,weight_count;
 const float (*current)[16],(*scaled)[16],(*bones)[8];
 const float *weights;
 const unsigned char *weight_initialized;
};
struct ssx3_menu_mesh_scene;
struct ssx3_render_world;
struct ssx3_menu_physics_pose;
/* Real 20BAF0/20BC20 pose propagation. The actor admits stable, disjoint
 * hierarchy/backing and root inputs through the synchronous operation. */
int ssx3_menu_scene_compose_pose(struct ssx3_menu_mesh_scene *,const float roots[2][8],
 const struct ssx3_render_world *);
int ssx3_menu_scene_publish_pose(struct ssx3_menu_mesh_scene *);
int ssx3_menu_scene_publish_weights(struct ssx3_menu_mesh_scene *);
struct ssx3_menu_pose_snapshot *ssx3_menu_scene_pose_borrow(struct ssx3_menu_mesh_scene *);
int ssx3_menu_scene_pose_retain(struct ssx3_menu_pose_snapshot *);
int ssx3_pose_sample_quaternion(const float [4],const float [4],float,float [4]);
int ssx3_menu_pose_return_create(const struct ssx3_menu_physics_pose *,const struct ssx3_menu_physics_pose *,float,struct ssx3_menu_pose_snapshot **);
int ssx3_menu_pose_sample_create(const struct ssx3_menu_physics_pose *,const struct ssx3_menu_physics_pose *,float,struct ssx3_menu_pose_snapshot **);
void ssx3_menu_scene_pose_release(struct ssx3_menu_pose_snapshot **);
void ssx3_menu_scene_pose_origin_release(struct ssx3_menu_pose_origin **);
int ssx3_menu_scene_update_pose_matrices(struct ssx3_menu_mesh_scene *);
#endif
