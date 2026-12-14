#ifndef SSX3_NATIVE_PLAYER_GROUND_CONTACT_H
#define SSX3_NATIVE_PLAYER_GROUND_CONTACT_H
#include <stdint.h>
struct ssx3_grid_object;struct ssx3_grid_path;
/* The query borrows the retained nearby resources until the next refresh. */
struct ssx3_player_ground_contact {
 float point[4],normal[4],auxiliary0[4],auxiliary1[4];
 int32_t kind,surface_index;
 struct ssx3_grid_object *object;
 struct ssx3_grid_path *path;
 int32_t material_part,segment;
 float route_parameter;
};
#endif
