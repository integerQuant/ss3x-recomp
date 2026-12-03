#ifndef SSX3_NATIVE_GRID_DESCRIPTOR_H
#define SSX3_NATIVE_GRID_DESCRIPTOR_H
#include <stddef.h>
#include <stdint.h>
#include "native_grid_world.h"
/* Decoded world descriptor owns native section, tree and group objects.
 * Serialized indices are resolved once and never retained as addresses. */
struct ssx3_grid_descriptor_group {uint16_t records,identifier;int32_t offset;};
struct ssx3_grid_descriptor_node {
 float minimum[4],maximum[4],child_plane[4],next_plane[4];
 struct ssx3_grid_descriptor_node *child,*next;
 struct ssx3_grid_descriptor_group *group;
};
struct ssx3_grid_descriptor_section {
 char name[24];int32_t group_index;
 int16_t resource_counts[SSX3_WORLD_RESOURCE_TYPES];
 struct ssx3_grid_descriptor_node *root;
};
struct ssx3_grid_descriptor {
 struct ssx3_grid_descriptor_section *sections;
 struct ssx3_grid_descriptor_node *nodes;
 struct ssx3_grid_descriptor_group *groups;
 size_t section_count,node_count,group_count;
 uint32_t identity;
 int16_t shared_counts[SSX3_WORLD_RESOURCE_TYPES];
};
int ssx3_grid_descriptor_decode(struct ssx3_grid_descriptor *,const void *,size_t);
void ssx3_grid_descriptor_close(struct ssx3_grid_descriptor *);
/* Actual loaded descriptor supplies the category/slot counts. */
int ssx3_grid_world_open_descriptor_spatial(struct ssx3_grid_world *,struct ssx3_render_world *,const struct ssx3_grid_descriptor *,struct ssx3_scene_spatial_owner *);
int ssx3_grid_world_open_descriptor(struct ssx3_grid_world *,struct ssx3_render_world *,
 const struct ssx3_grid_descriptor *);
#endif
