#ifndef SSX3_NATIVE_WORLD_MESH_CONTACT_H
#define SSX3_NATIVE_WORLD_MESH_CONTACT_H
#include <stddef.h>
struct ssx3_grid_record12_entry;struct ssx3_player_collision_body;struct ssx3_world_contact;
/* 1FB320: entry spans were decoded and admitted by their kind-12 owner. */
int ssx3_world_mesh_contacts(const struct ssx3_grid_record12_entry *,const struct ssx3_player_collision_body *,int,const float[4],struct ssx3_world_contact *,size_t,size_t *);
int ssx3_world_mesh_contacts_gated(const struct ssx3_grid_record12_entry *,const struct ssx3_player_collision_body *,int,const float[4],const float *,struct ssx3_world_contact *,size_t,size_t *);
struct ssx3_player_placement_shape;
int ssx3_world_mesh_placement(const struct ssx3_grid_record12_entry *,const struct ssx3_player_placement_shape *,int,const float[4],struct ssx3_world_contact *,size_t,size_t *);
#endif
