#ifndef SSX3_NATIVE_GRID_SPLINE_INSTANCE_H
#define SSX3_NATIVE_GRID_SPLINE_INSTANCE_H
#include "scene/spatial/spatial_query.h"
#include <stdint.h>
struct ssx3_render_world;struct ssx3_player_ground_contact;
struct ssx3_grid_class4_actor;struct ssx3_grid_actor;struct ssx3_grid_object;struct ssx3_grid_path;struct ssx3_scene_spatial_owner;
struct ssx3_grid_spline_instance {
 struct ssx3_scene_spatial_item spatial;
 struct ssx3_grid_spline_instance *next;uint32_t selector;
 struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_scene_spatial_box box;
 struct ssx3_scene_spatial_owner *scene;
 struct ssx3_grid_object *object;struct ssx3_grid_actor *actor;
 struct ssx3_grid_class4_actor *class4;
 struct ssx3_grid_path *path;
 int32_t part;
 float inverse_initial[16];
 size_t detached,restored;
 unsigned inserted,retiring;int admission_error;
};
/* 1E6350/1E5670: controller_box is the actual actor virtual +B0 box when
 * virtual +AC is true; otherwise NULL selects the object's admitted box. */
int ssx3_grid_spline_instance_open(struct ssx3_grid_spline_instance **,
 struct ssx3_scene_spatial_owner *,struct ssx3_grid_object *,struct ssx3_grid_path *,
 int32_t part,const struct ssx3_scene_spatial_box *controller_box,const float zero[4]);
/* 1E5500: remove dynamic node and restore the path's original static nodes.
 * A failed spatial operation leaves the retained owner in place for retry. */
int ssx3_grid_spline_instance_close(struct ssx3_grid_spline_instance **);
/* 1E5850: only an actual controller box changes the source box. */
int ssx3_grid_spline_instance_update(struct ssx3_grid_spline_instance *,
 const struct ssx3_scene_spatial_box *controller_box);
/* 1E58D0: current is the actual actor part pose, including its controller. */
int ssx3_grid_spline_instance_nearest(struct ssx3_grid_spline_instance *,
 const struct ssx3_render_world *,const float center[4],
 unsigned filter,float *best,int *found,struct ssx3_player_ground_contact *);
int ssx3_player_nearby_spline_nearest(const struct ssx3_scene_spatial_item *,
 const struct ssx3_render_world *,const float low[4],const float high[4],const float center[4],
 unsigned filter,float *best,int *found,struct ssx3_player_ground_contact *);
void ssx3_grid_spline_instance_transform(const struct ssx3_grid_spline_instance *,
 const float current[16],float result[16]);
struct ssx3_replay_frame;struct ssx3_grid_world;
int ssx3_grid_spline_instance_replay_write(const struct ssx3_grid_spline_instance *,struct ssx3_replay_frame *);
int ssx3_grid_spline_instance_replay_restore(struct ssx3_grid_spline_instance **,struct ssx3_scene_spatial_owner *,struct ssx3_grid_object *,struct ssx3_grid_world *,const float [4],struct ssx3_replay_frame *);
#endif
