#ifndef SSX3_NATIVE_GEOMETRY_CALLER_H
#define SSX3_NATIVE_GEOMETRY_CALLER_H
#include "rendering/commands/geometry_chain_producer.h"
#include "rendering/commands/command_order.h"
#include "rendering/commands/indexed_grid_producer.h"
struct ssx3_native_geometry_object;
struct ssx3_native_geometry_entry {
 struct ssx3_native_geometry_object *object;
 uint8_t grid_index,priority_class,record_mode,priority;
 enum ssx3_render_layer layer;
};
struct ssx3_native_geometry_object {
 float minimum[3],maximum[3];
 uint32_t flags;
};
struct ssx3_native_geometry_group {
 struct ssx3_native_geometry_entry *entries;
 size_t entry_count;
 uint32_t pending;
 unsigned mapped;
};
#endif
