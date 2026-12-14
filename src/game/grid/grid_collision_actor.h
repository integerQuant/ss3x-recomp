#ifndef SSX3_NATIVE_GRID_COLLISION_ACTOR_H
#define SSX3_NATIVE_GRID_COLLISION_ACTOR_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_grid_collision_cache;
struct ssx3_grid_collision_level {float radius,offset;uint32_t stride;};
/* Native 1F8CF0/1FA560 actor. Serialized bodies and cache have real owners
 * retained by the containing kind-12 resource and process respectively. */
struct ssx3_grid_collision_actor {
 float corners[8][4],center[4],origin[3],basis_a[9],basis_b[9],extra[3],scale;
 struct ssx3_grid_collision_level *levels;
 const unsigned char *tree_data;size_t tree_size,required;
 struct ssx3_grid_collision_cache *cache;
 uint32_t selector,depth,mode;unsigned hint,levels_owned;
};
struct ssx3_grid_collision_sphere {float center[4],radius;};
struct ssx3_grid_collision_query {struct ssx3_grid_collision_sphere root;const struct ssx3_grid_collision_sphere *parts;int32_t part_count;size_t part_capacity;};
/* Writes actual body byte consumption, as 1FA560 does. */
int ssx3_grid_collision_actor_open(struct ssx3_grid_collision_actor *,uint32_t,struct ssx3_grid_collision_cache *,const void *,size_t,size_t *);
void ssx3_grid_collision_actor_close(struct ssx3_grid_collision_actor *);
/* 1F94D0: actual matrix/scale update on this actor. */
int ssx3_grid_collision_actor_transform(struct ssx3_grid_collision_actor *,const float[16],float);
int ssx3_grid_collision_actor_clone(struct ssx3_grid_collision_actor *,const struct ssx3_grid_collision_actor *);
int ssx3_grid_collision_actor_project(struct ssx3_grid_collision_actor *,const struct ssx3_grid_collision_actor *,const float[16],float);
/* 1FA710: native failure and game hit are distinct. Outputs change only on
 * original hit branches; prior root output remains when all parts decline. */
int ssx3_grid_collision_actor_query(struct ssx3_grid_collision_actor *,const struct ssx3_grid_collision_query *,float[4],float[4],int *);
/* 1FA0A0 calls the same actual recursive sphere consumer directly. */
int ssx3_grid_collision_actor_sphere(struct ssx3_grid_collision_actor *,const float[4],float,float[4],float[4],int *);
/* 1FA0F0: face-oriented box/tree query; native error and hit are separate. */
int ssx3_grid_collision_actor_box(struct ssx3_grid_collision_actor *,const float[4],const float[4],float[4],float[4],int *);
/* 1FC580: face contact only; edges/corners do not substitute for a face.
 * Admitted inputs and outputs are disjoint. Depth receives the authored
 * 1e30 sentinel even on decline; contact and normal change only on a hit. */
int ssx3_grid_collision_box_face(const float minimum[3],const float maximum[3],
 const float center[4],float radius,float normal[4],float contact[4],float *depth);
/* 1FA1F0: oriented triangle against the retained collision tree. */
int ssx3_grid_collision_actor_triangle(struct ssx3_grid_collision_actor *,const float[4],const float[4],const float[4],const float[4],float[4],float[4],int *);
/* 1FA7D0 chooses the triangle normal orientation using the root sphere. */
int ssx3_grid_collision_actor_triangle_two_sided(struct ssx3_grid_collision_actor *,const float[4],const float[4],const float[4],const float[4],float[4],float[4],int *);
/* 1FA140 plane and 1FA3C0 paired-tree operations. */
int ssx3_grid_collision_actor_plane(struct ssx3_grid_collision_actor *,const float[4],float[4],float[4],int *);
int ssx3_grid_collision_actor_pair(struct ssx3_grid_collision_actor *,struct ssx3_grid_collision_actor *,float[4],float[4],int *);
#endif
