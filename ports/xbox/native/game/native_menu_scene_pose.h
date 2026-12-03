#ifndef SSX3_NATIVE_MENU_SCENE_POSE_H
#define SSX3_NATIVE_MENU_SCENE_POSE_H
struct ssx3_menu_mesh_scene;
struct ssx3_render_world;
/* Real 20BAF0/20BC20 pose propagation. The actor admits stable, disjoint
 * hierarchy/backing and root inputs through the synchronous operation. */
int ssx3_menu_scene_compose_pose(struct ssx3_menu_mesh_scene *,const float roots[2][8],
 const struct ssx3_render_world *);
int ssx3_menu_scene_update_pose_matrices(struct ssx3_menu_mesh_scene *);
#endif
