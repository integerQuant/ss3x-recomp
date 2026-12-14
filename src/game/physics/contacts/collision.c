#include "physics/contacts/collision.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/mesh/hierarchy_asset.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>

static int open_body(struct ssx3_player_collision_body **slot)
{
 if(!slot)return EINVAL;if(*slot)return 0;
 struct ssx3_player_collision_body *b=malloc(sizeof *b);if(!b)return ENOMEM;
 /* 1F3900 initializes selectors; setup admits every other field. */
 b->root_bone=-1;b->selection_mask=UINT32_MAX;b->poses=NULL;b->pose_count=0;b->configured=0;
 *slot=b;return 0;
}
int ssx3_player_rider_collision_open(struct ssx3_player_motion *p)
{return p?open_body(&p->rider):EINVAL;}
int ssx3_player_board_collision_open(struct ssx3_player_motion *p)
{return p?open_body(&p->board):EINVAL;}
void ssx3_player_rider_collision_close(struct ssx3_player_motion *p)
{if(p){free(p->rider);p->rider=NULL;}}
void ssx3_player_board_collision_close(struct ssx3_player_motion *p)
{if(p){free(p->board);p->board=NULL;}}
int ssx3_player_rider_collision_setup(struct ssx3_player_motion *p,const struct ssx3_menu_mesh_scene *scene,float service_scale)
{
 if(!p||!p->rider||!scene||!scene->ready||!scene->groups||!scene->group_count||!scene->bone_transforms)return EINVAL;
 const struct ssx3_menu_mesh_scene_group *g=&scene->groups[0];
 if(!g->hierarchy)return ENODATA;
 static const char *const names[10]={"lowerspine","head","bicepleft","forearmleft",
  "bicepright","forearmright","thighleft","shinleft","thighright","shinright"};
 static const float radii[10]={25,20,15,15,15,15,15,25,20,15};
 int32_t indices[10];
 for(unsigned i=0;i<10;i++){
  int32_t local=ssx3_mesh_hierarchy_find_name(g->hierarchy,names[i]);
  if(local<0||g->first_matrix>=scene->pose_count||(size_t)local>=scene->pose_count-g->first_matrix)return ENODATA;
  size_t index=g->first_matrix+(size_t)local;if(index>INT32_MAX)return EOVERFLOW;
  indices[i]=(int32_t)index;
 }
 struct ssx3_player_collision_body *b=p->rider;
 b->poses=(const float (*)[8])scene->bone_transforms;b->pose_count=scene->pose_count;
 b->root_bone=indices[0];b->selection_mask=UINT32_MAX;b->count=10;
 for(unsigned i=0;i<10;i++){b->bone_indices[i]=indices[i];b->parts[i].radius=radii[i];}
 b->root.radius=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(service_scale),92.0f));
 b->configured=0;return 0;
}
int ssx3_player_rider_collision_refresh(struct ssx3_player_motion *p)
{
 if(!p||!p->rider||!p->rider->poses)return EINVAL;
 struct ssx3_player_collision_body *b=p->rider;
 for(int32_t i=0;i<b->count;i++)memcpy(b->parts[i].center,b->poses[b->bone_indices[i]],4*sizeof(float));
 memcpy(b->root.center,b->poses[b->root_bone],4*sizeof(float));b->configured=1;return 0;
}
static float doubled(double x)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(x,x));}
/* 1DBC0: quaternion's first transformed axis, with actual x87 PC24 stages. */
static void axis(float out[4],const float q[4])
{
 double yy=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(q[1]),q[1]);
 double zz=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(q[2]),q[2]);
 double sum=ssx3_native_pc24_add_registers(yy,zz);
 out[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_add_registers(sum,sum),1.0f));
 double wz=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(q[3]),q[2]);
 double xy=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(q[1]),q[0]);
 out[1]=doubled(ssx3_native_pc24_add_registers(wz,xy));
 double xz=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(q[0]),q[2]);
 double yw=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(q[1]),q[3]);
 out[2]=doubled(ssx3_native_pc24_sub_registers(xz,yw));
 out[3]=0.0f;
}
int ssx3_player_collision_setup_board(struct ssx3_player_motion *p,const float pose[8],float scale)
{
 if(!p||!p->board||!pose)return EINVAL;
 struct ssx3_player_collision_body *b=p->board;
 float direction[4];axis(direction,pose+4);
 __m128 d=_mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(scale));
 __m128 a=_mm_mul_ps(d,_mm_set1_ps(70.0f)),c=_mm_mul_ps(d,_mm_set1_ps(30.0f));
 __m128 origin=_mm_loadu_ps(pose);
 _mm_storeu_ps(b->parts[0].center,_mm_add_ps(origin,a));
 _mm_storeu_ps(b->parts[1].center,_mm_add_ps(origin,c));
 _mm_storeu_ps(b->parts[2].center,_mm_sub_ps(origin,c));
 _mm_storeu_ps(b->parts[3].center,_mm_sub_ps(origin,a));
 for(unsigned i=0;i<4;i++)b->parts[i].radius=20.0f;
 memcpy(b->root.center,pose,4*sizeof(float));
 b->root.radius=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(scale),90.0f));
 b->count=4;b->configured=1;return 0;
}
static void add(float v[4],const float delta[4])
{_mm_storeu_ps(v,_mm_add_ps(_mm_loadu_ps(v),_mm_loadu_ps(delta)));}
int ssx3_player_motion_displace(struct ssx3_player_motion *p,const float delta[4])
{
 if(!p||!p->rider||!p->rider->configured||!delta)return EINVAL;
 /* Each original instruction reloads delta. It may alias an earlier field. */
 add(p->position,delta);add(p->position_990,delta);
 add(p->rider->root.center,delta);
 for(int32_t i=0;i<p->rider->count;i++)add(p->rider->parts[i].center,delta);
 add(p->pose_460,delta);add(p->pose_470,delta);return 0;
}
static int query(struct ssx3_player_collision_body *body,struct ssx3_grid_collision_actor *target,
 float a[4],float b[4],int *hit)
{
 if(!body||!body->configured||!target)return EINVAL;
 struct ssx3_grid_collision_query q={.root=body->root,.parts=body->parts,
  .part_count=body->count,.part_capacity=20};
 return ssx3_grid_collision_actor_query(target,&q,a,b,hit);
}
int ssx3_player_rider_collision_query(struct ssx3_player_motion *p,struct ssx3_grid_collision_actor *target,float a[4],float b[4],int *hit)
{return p?query(p->rider,target,a,b,hit):EINVAL;}
int ssx3_player_board_collision_query(struct ssx3_player_motion *p,struct ssx3_grid_collision_actor *target,float a[4],float b[4],int *hit)
{return p?query(p->board,target,a,b,hit):EINVAL;}

/* 1F2D20: pair the real retained Player sphere owners in source order.
 * Only the first part pair hit publishes the response vectors. */
static int pair_overlap(const struct ssx3_grid_collision_sphere *a,const struct ssx3_grid_collision_sphere *b,int reverse_radius)
{
 float radius=reverse_radius?ssx3_native_original_add_f32(b->radius,a->radius):ssx3_native_original_add_f32(a->radius,b->radius);
 float limit=ssx3_native_original_mul_f32(radius,radius);
 __m128 delta=_mm_sub_ps(_mm_loadu_ps(b->center),_mm_loadu_ps(a->center));
 __m128 square=_mm_mul_ps(delta,delta);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 return ssx3_native_original_compare_f32(_mm_cvtss_f32(square),limit)!=SSX3_NUM_GREATER;
}
int ssx3_player_collision_pair(const struct ssx3_player_collision_body *a,const struct ssx3_player_collision_body *b,
 const float refinement[4],const float half[4],float displacement[4],float point[4],int *hit)
{
 if(!a||!b||!refinement||!half||!displacement||!point||!hit||!a->configured||!b->configured)return EINVAL;
 if(a->count<0||a->count>20||b->count<0||b->count>20)return ERANGE;
 *hit=0;if(!pair_overlap(&a->root,&b->root,0))return 0;
 for(int32_t i=0;i<a->count;i++){
  const struct ssx3_grid_collision_sphere *first=&a->parts[i];
  if(!pair_overlap(first,&b->root,0))continue;
  for(int32_t j=0;j<b->count;j++){
   const struct ssx3_grid_collision_sphere *second=&b->parts[j];if(!pair_overlap(first,second,1))continue;
   __m128 delta=_mm_sub_ps(_mm_loadu_ps(second->center),_mm_loadu_ps(first->center));
   __m128 square=_mm_mul_ps(delta,delta);square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
   square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
   __m128 reciprocal=_mm_rsqrt_ps(square);
   __m128 normal=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(refinement),
    _mm_mul_ps(_mm_mul_ps(square,reciprocal),reciprocal)),reciprocal),_mm_loadu_ps(half)),delta);
   float radius=ssx3_native_original_add_f32(second->radius,first->radius);
   float penetration=ssx3_native_original_sub_f32(radius,_mm_cvtss_f32(_mm_sqrt_ps(square)));
   _mm_storeu_ps(displacement,_mm_mul_ps(normal,_mm_set1_ps(penetration)));
   float offset=ssx3_native_original_sub_f32(first->radius,penetration);
   _mm_storeu_ps(point,_mm_sub_ps(_mm_loadu_ps(first->center),_mm_mul_ps(normal,_mm_set1_ps(offset))));
   *hit=1;return 0;
  }
 }
 return 0;
}
