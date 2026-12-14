#ifndef SSX3_NATIVE_GRID_CLASS9_OWNER_H
#define SSX3_NATIVE_GRID_CLASS9_OWNER_H
#include "grid/actors/actor_binding.h"
#include "scene/spatial/spatial_query.h"
#include "grid/motion/deform_geometry.h"
#include "grid/objects/class9_motion.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_grid_dynamic_object_pool;
struct ssx3_grid_script_actor_services;struct ssx3_player_impact;
struct ssx3_renderer;struct ssx3_patch_source_world;struct ssx3_mesh_strip_drawable;struct ssx3_grid_world;struct ssx3_render_world;struct ssx3_wscript_process;
/* 1E0030 retains all nine serialized words, including unclassified cells. */
struct ssx3_grid_class9_actor {
 struct ssx3_grid_actor actor;struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_grid_object *object;struct ssx3_grid_world *world;struct ssx3_grid_dynamic_object_pool *pool;
 struct ssx3_render_world *render;struct ssx3_wscript_process *script;struct ssx3_mesh_strip_drawable *strip;
 struct ssx3_grid_deform_geometry geometry;struct ssx3_grid_class9_motion motion;
 uint32_t source_words[4],object_selector,object_flags;
 float displacement,positions[48];
 struct ssx3_grid_object *left,*right;
 unsigned retiring;int failure;
};
struct ssx3_grid_class9_tuning {float wave[8];};
struct ssx3_grid_class9_tuning *ssx3_grid_class9_process_tuning(void);
/* EC700: the stream's 16-byte base and 36-byte class9 body are consumed
 * once; selector is resolved through the actual live World collection. */
int ssx3_grid_class9_restore_stream(struct ssx3_grid_class9_actor **,
 struct ssx3_grid_world *,struct ssx3_grid_actor_process *,struct ssx3_grid_dynamic_object_pool *,unsigned,
 struct ssx3_render_world *,struct ssx3_wscript_process *,const void *,size_t,size_t *);
int ssx3_grid_class9_open_impact(struct ssx3_grid_class9_actor **,
 const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,
 const uint32_t words[4],const struct ssx3_player_impact *);
int ssx3_grid_class9_propagate(struct ssx3_grid_class9_actor *,struct ssx3_grid_object *,int);
int ssx3_grid_class9_draw(struct ssx3_grid_class9_actor *,struct ssx3_renderer *,struct ssx3_patch_source_world *);
int ssx3_grid_class9_finish(struct ssx3_grid_class9_actor *);
int ssx3_grid_class9_frame(struct ssx3_grid_class9_actor *,int *finished);
int ssx3_grid_class9_notify(struct ssx3_grid_class9_actor *,const struct ssx3_player_impact *);
int ssx3_grid_class9_write_stream(const struct ssx3_grid_class9_actor *,void *,size_t,size_t *);
int ssx3_grid_class9_close(struct ssx3_grid_class9_actor **);
#endif
