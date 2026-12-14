#ifndef SSX3_NATIVE_WORLD_CONTACT_H
#define SSX3_NATIVE_WORLD_CONTACT_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_grid_collision_actor;
struct ssx3_grid_record12;
struct ssx3_grid_object;
struct ssx3_renderer_grid_patch;
/* Native fields produced by the admitted static traversal and 1F0320
 * selection. The caller keeps world resources alive while consuming the
 * returned pointers; this is not a completed Player-response owner. */
struct ssx3_world_contact {
 float point[4],normal[4],auxiliary0[4],auxiliary1[4];
 float distance;
 int32_t kind,part,material,triangle;
 struct ssx3_grid_collision_actor *collision_actor;
 struct ssx3_grid_record12 *collision_definition;
 struct ssx3_grid_object *object;
 struct ssx3_renderer_grid_patch *patch;
 float coordinates[2];
};
/* 28E50: actual object/patch priority for equal query distances. */
int ssx3_world_contact_precedes(const struct ssx3_world_contact *,const struct ssx3_world_contact *);
/* 1F0320 and 1F07E0 choose among their admitted traversal records (64 and 128 respectively). A miss leaves
 * out untouched. In source ties objects precede patches, then unsigned keys
 * choose the earlier key within the same class. */
int ssx3_world_contact_select(const struct ssx3_world_contact *,size_t,float,
 struct ssx3_world_contact *,int *);
#endif
