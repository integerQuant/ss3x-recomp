#ifndef SSX3_NATIVE_WORLD_MESH_CONTACT_H
#define SSX3_NATIVE_WORLD_MESH_CONTACT_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_world_generated_triangle {uint32_t vertex[3];};
struct ssx3_grid_collision_triangle;struct ssx3_grid_collision_partition;
struct ssx3_world_mesh_view {
 size_t count,vertex_count,partition_count;
 const struct ssx3_grid_collision_triangle *triangles;
 const struct ssx3_world_generated_triangle *generated;
 const float (*vertices)[4],(*planes)[4];
 const struct ssx3_grid_collision_partition *partitions;
};
struct ssx3_grid_collision_actor;
struct ssx3_grid_record12_entry;struct ssx3_player_collision_body;struct ssx3_world_contact;
/* 1FB320: entry spans were decoded and admitted by their kind-12 owner. */
int ssx3_world_mesh_contacts(const struct ssx3_grid_record12_entry *,const struct ssx3_player_collision_body *,int,const float[4],struct ssx3_world_contact *,size_t,size_t *);
int ssx3_world_mesh_contacts_gated(const struct ssx3_grid_record12_entry *,const struct ssx3_player_collision_body *,int,const float[4],const float *,struct ssx3_world_contact *,size_t,size_t *);
struct ssx3_player_placement_shape;
int ssx3_world_mesh_placement(const struct ssx3_grid_record12_entry *,const struct ssx3_player_placement_shape *,int,const float[4],struct ssx3_world_contact *,size_t,size_t *);
int ssx3_world_mesh_view_contacts(const struct ssx3_world_mesh_view *,const struct ssx3_player_collision_body *,int,const float[4],const float *,struct ssx3_world_contact *,size_t,size_t *);
int ssx3_world_mesh_view_placement(const struct ssx3_world_mesh_view *,const struct ssx3_player_placement_shape *,int,const float[4],struct ssx3_world_contact *,size_t,size_t *);
int ssx3_world_mesh_view_actor(const struct ssx3_world_mesh_view *,struct ssx3_grid_collision_actor *,int,const float[4],struct ssx3_world_contact *,size_t,size_t *);
int ssx3_world_mesh_actor(const struct ssx3_grid_record12_entry *,struct ssx3_grid_collision_actor *,int,const float[4],struct ssx3_world_contact *,size_t,size_t *);
#endif
