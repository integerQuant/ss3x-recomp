#ifndef SSX3_NATIVE_PLAYER_RAIL_OWNER_H
#define SSX3_NATIVE_PLAYER_RAIL_OWNER_H
#include "native_scene_spatial_query.h"
#include "native_scene_light_region.h"
#include "native_grid_actor_binding.h"
#include <stdint.h>
struct ssx3_grid_object;
struct ssx3_player_rail_process;
struct ssx3_grid_actor_process;
struct ssx3_grid_world;struct ssx3_grid_dynamic_object_pool;
/* The source rail classes differ in their node vectors and selector fields.
 * The current decoder retains all numeric lanes for their other consumers. */
enum ssx3_player_rail_class {SSX3_PLAYER_FLOAT_RAIL,SSX3_PLAYER_SPRING_RAIL};
struct ssx3_player_rail_node {
 float position[4],other_vectors[4][4];
 int32_t attachment,material_part;
 uint32_t source_words[2];
};
struct ssx3_player_rail {
 struct ssx3_scene_spatial_item spatial;
 struct ssx3_scene_spatial_owner *scene;
 struct ssx3_grid_actor actor;
 struct ssx3_scene_spatial_lifetime lifetime;
 struct ssx3_scene_spatial_box box;
 struct ssx3_grid_object *object;
 struct ssx3_grid_world *world;struct ssx3_grid_dynamic_object_pool *object_pool;
 struct ssx3_grid_object **node_objects;
 struct ssx3_player_rail_node *nodes;
 float (*curves)[16];
 size_t count;
 uint32_t flags,header_words[2],control_words[3];
 enum ssx3_player_rail_class source_class;
 unsigned registered,retiring;int update_failure;
};
/* 1D69C0 begins the actual actor before WScript resolves its rail nodes.
 * A failure after allocation returns a closable partial owner in *slot. */
int ssx3_player_rail_begin_script(struct ssx3_player_rail **,struct ssx3_scene_spatial_owner *,
 struct ssx3_grid_world *,struct ssx3_grid_dynamic_object_pool *,struct ssx3_grid_object *,struct ssx3_grid_actor_process *,enum ssx3_player_rail_class);
int ssx3_player_rail_finish_script(struct ssx3_player_rail *,const struct ssx3_player_rail_process *,
 uint32_t,const struct ssx3_player_rail_node *,size_t);
/* 1D9930/1D9980: the resource loader owns its returned rail; nearby query
 * loans retain both the rail and its bound live object through retirement. */
int ssx3_player_rail_open(struct ssx3_player_rail **,struct ssx3_scene_spatial_owner *,
 struct ssx3_grid_world *,struct ssx3_grid_dynamic_object_pool *,struct ssx3_grid_object *,const struct ssx3_player_rail_process *,
 uint32_t,const struct ssx3_player_rail_node *,size_t);
/* Actual 1DB9D0/1DBD20 bodies: header is the 0x30-byte common rail
 * record, controls are the following 12 bytes, then source-class nodes.
 * The outer loader supplies the real resolved object and owns stream order. */
int ssx3_player_rail_open_serialized(struct ssx3_player_rail **,struct ssx3_scene_spatial_owner *,
 struct ssx3_grid_world *,struct ssx3_grid_dynamic_object_pool *,struct ssx3_grid_object *,struct ssx3_grid_actor_process *,unsigned bucket,uint32_t source_id,uint32_t object_flags,
 const struct ssx3_player_rail_process *,enum ssx3_player_rail_class,
 const void *header,size_t header_size,const void *controls,size_t control_size,
 const void *records,size_t records_size);
/* ECF30/EC700: consume one class-20 or class-21 actor from the real stream.
 * The object selector resolves against the live World resource collections. */
int ssx3_player_rail_restore_stream(struct ssx3_player_rail **,struct ssx3_scene_spatial_owner *,
 struct ssx3_grid_world *,struct ssx3_grid_dynamic_object_pool *,struct ssx3_grid_actor_process *,unsigned bucket,
 const struct ssx3_player_rail_process *,const void *,size_t,size_t *consumed);
struct ssx3_replay_frame;
int ssx3_player_rail_replay_write(const struct ssx3_player_rail *,struct ssx3_replay_frame *);
int ssx3_player_rail_replay_restore(struct ssx3_player_rail **,struct ssx3_scene_spatial_owner *,struct ssx3_grid_world *,struct ssx3_grid_dynamic_object_pool *,struct ssx3_grid_actor_process *,unsigned,const struct ssx3_player_rail_process *,struct ssx3_replay_frame *);
int ssx3_player_rail_close(struct ssx3_player_rail **,struct ssx3_scene_spatial_owner *);
#endif
