#include "grid/world/collision_actor.h"
#include "grid/world/collision_cache.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p){uint32_t v=u32(p);float f;memcpy(&f,&v,4);return f;}
static const float unit[8][4]={{-1,-1,-1,0},{-1,-1,1,0},{-1,1,-1,0},{-1,1,1,0},
 {1,-1,-1,0},{1,-1,1,0},{1,1,-1,0},{1,1,1,0}};
int ssx3_grid_collision_actor_open(struct ssx3_grid_collision_actor *a,uint32_t selector,
 struct ssx3_grid_collision_cache *cache,const void *data,size_t size,size_t *consumed)
{
 if(!a||a->levels||!data||size<0x70||!consumed)return EINVAL;
 const unsigned char *p=data;uint32_t pad=u32(p),packed=u32(p+4),mode=u32(p+8),depth=u32(p+12);
 size_t n=(size_t)depth+1;
 if(n>(size-0x70)/12)return EINVAL;
 size_t level_bytes=n*12,tree_at=0x70+level_bytes;
 if(pad>size-tree_at||packed>size-tree_at-pad)return EINVAL;
 size_t bytes=(size_t)pad+packed,required=1;
 for(uint32_t i=0;i<depth;i++){uint32_t stride=u32(p+0x70+(size_t)i*12+8);
  if(stride>INT32_MAX||stride>(SIZE_MAX-required)/8)return EOVERFLOW;required+=(size_t)stride*8;}
 if(mode&&(!cache||!cache->ready))return ENODEV;
 if(required>UINT32_MAX)return EOVERFLOW;
 if(mode&&required>(depth<5?4681u:37449u))return EOVERFLOW;
 if(!mode&&bytes<required)return EINVAL;
 a->levels=calloc(n,sizeof *a->levels);if(!a->levels)return ENOMEM;a->levels_owned=1;
 for(unsigned i=0;i<n;i++){a->levels[i].radius=f32(p+0x70+i*12);a->levels[i].offset=f32(p+0x74+i*12);a->levels[i].stride=u32(p+0x78+i*12);}
 memcpy(a->corners,unit,sizeof unit);a->center[3]=1.0f;a->scale=1.0f;
 for(unsigned i=0;i<3;i++){a->origin[i]=f32(p+0x10+i*4);a->extra[i]=f32(p+0x1c+i*4);a->center[i]=a->origin[i];}
 for(unsigned i=0;i<9;i++){a->basis_a[i]=f32(p+0x28+i*4);a->basis_b[i]=f32(p+0x4c+i*4);}
 a->selector=selector;a->cache=cache;a->depth=depth;a->mode=mode;a->tree_data=p+tree_at;a->tree_size=bytes;a->required=required;
 *consumed=tree_at+bytes;return 0;
}
void ssx3_grid_collision_actor_close(struct ssx3_grid_collision_actor *a)
{if(a){if(a->levels_owned)free(a->levels);memset(a,0,sizeof *a);}}
int ssx3_grid_collision_actor_transform(struct ssx3_grid_collision_actor *a,const float matrix[16],float scale)
{
 if(!a||!a->levels||!matrix)return EINVAL;
 for(unsigned i=0;i<4;i++){
  float v[4];__m128 x=_mm_loadu_ps(unit[i]);x=_mm_mul_ps(x,_mm_set1_ps(scale));_mm_storeu_ps(v,x);
  ssx3_native_project_vector(a->corners[i],v,matrix);
  __m128 y=_mm_sub_ps(_mm_setzero_ps(),_mm_loadu_ps(a->corners[i]));_mm_storeu_ps(a->corners[7-i],y);
 }
 float center[4];for(unsigned i=0;i<3;i++)center[i]=ssx3_native_original_mul_f32(scale,a->origin[i]);center[3]=1.0f;
 ssx3_native_project_vector(a->center,center,matrix);a->scale=scale;return 0;
}
int ssx3_grid_collision_actor_clone(struct ssx3_grid_collision_actor *out,const struct ssx3_grid_collision_actor *source)
{
 if(!out||out->levels||!source||!source->levels||out==source)return EINVAL;
 size_t n=(size_t)source->depth+1;if(n>SIZE_MAX/sizeof *source->levels)return EOVERFLOW;
 struct ssx3_grid_collision_level *levels=malloc(n*sizeof *levels);if(!levels)return ENOMEM;
 memcpy(levels,source->levels,n*sizeof *levels);*out=*source;out->levels=levels;out->levels_owned=1;return 0;
}
int ssx3_grid_collision_actor_project(struct ssx3_grid_collision_actor *out,const struct ssx3_grid_collision_actor *source,const float matrix[16],float scale)
{
 if(!out||!source||!source->levels||!matrix||out==source)return EINVAL;*out=*source;out->levels_owned=0;
 __m128 factor=_mm_set1_ps(scale);float projected[4];
 for(unsigned i=0;i<4;i++){
  ssx3_native_project_vector(projected,source->corners[i],matrix);
  _mm_storeu_ps(out->corners[i],_mm_mul_ps(_mm_loadu_ps(projected),factor));
  _mm_storeu_ps(out->corners[7-i],_mm_sub_ps(_mm_setzero_ps(),_mm_loadu_ps(out->corners[i])));
 }
 ssx3_native_project_vector(projected,source->center,matrix);
 _mm_storeu_ps(out->center,_mm_mul_ps(_mm_loadu_ps(projected),_mm_set_ps(1,scale,scale,scale)));
 out->scale=ssx3_native_original_mul_f32(scale,source->scale);return 0;
}
static int intersect(const struct ssx3_grid_collision_actor *a,const unsigned char *tree,
 const float position[4],float radius,const float center[4],unsigned level,size_t index,float penetration[4],float contact[4])
{
 const struct ssx3_grid_collision_level *l=&a->levels[level];
 float total=ssx3_native_original_mul_add_f32(a->scale,l->radius,radius);
 float total_squared=ssx3_native_original_mul_f32(total,total);
 __m128 delta=_mm_sub_ps(_mm_loadu_ps(position),_mm_loadu_ps(center));
 __m128 square=_mm_mul_ps(delta,delta),sum=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 sum=_mm_add_ps(sum,_mm_shuffle_ps(sum,sum,0x4e));float distance_squared=_mm_cvtss_f32(sum);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(distance_squared,total_squared);
 if(order!=SSX3_NUM_LESS)return 0;
 unsigned mask=tree[index];
 if(level<a->depth&&mask){
  for(unsigned i=0;i<8;i++)if(mask&(1u<<i)){
   __m128 point=_mm_add_ps(_mm_loadu_ps(center),_mm_mul_ps(_mm_loadu_ps(a->corners[i]),_mm_set1_ps(a->levels[level+1].offset)));
   float child[4];_mm_storeu_ps(child,point);
   if(intersect(a,tree,position,radius,child,level+1,index+(size_t)(i+1)*l->stride,penetration,contact))return 1;
  }
  return 0;
 }
 /* 147F0's RSQRTPS plus its one Newton step, in original lane order. */
 __m128 recip=_mm_rsqrt_ps(sum);__m128 n=_mm_mul_ps(sum,recip);n=_mm_mul_ps(n,recip);
 n=_mm_sub_ps(_mm_set1_ps(3.0f),n);n=_mm_mul_ps(n,recip);n=_mm_mul_ps(n,_mm_set1_ps(0.5f));n=_mm_mul_ps(n,delta);
 float distance=ssx3_native_original_sqrt_f32(distance_squared);
 float depth=ssx3_native_original_sub_f32(total,distance);
 _mm_storeu_ps(penetration,_mm_mul_ps(n,_mm_set1_ps(depth)));
 float offset=ssx3_native_original_sub_f32(radius,depth);
 _mm_storeu_ps(contact,_mm_sub_ps(_mm_loadu_ps(position),_mm_mul_ps(n,_mm_set1_ps(offset))));
 return 1;
}
int ssx3_grid_collision_actor_query(struct ssx3_grid_collision_actor *a,const struct ssx3_grid_collision_query *q,
 float penetration[4],float contact[4],int *hit)
{
 if(!a||!a->levels||!q||!penetration||!contact||!hit||
    (q->part_count>0&&(!q->parts||(size_t)q->part_count>q->part_capacity)))return EINVAL;
 const unsigned char *tree=a->tree_data;
 if(a->mode){int e=ssx3_grid_collision_cache_resolve(a->cache,a->selector,a->depth,&a->hint,a->tree_data,a->tree_size,a->required,&tree);if(e)return e;}
 *hit=0;if(!intersect(a,tree,q->root.center,q->root.radius,a->center,0,0,penetration,contact))return 0;
 if(!q->part_count){*hit=1;return 0;}
 for(int32_t i=0;i<q->part_count;i++)if(intersect(a,tree,q->parts[i].center,q->parts[i].radius,a->center,0,0,penetration,contact)){*hit=1;return 0;}
 return 0;
}

int ssx3_grid_collision_actor_sphere(struct ssx3_grid_collision_actor *a,const float position[4],float radius,
 float penetration[4],float contact[4],int *hit)
{
 if(!position)return EINVAL;struct ssx3_grid_collision_query q={0};
 memcpy(q.root.center,position,sizeof q.root.center);q.root.radius=radius;
 return ssx3_grid_collision_actor_query(a,&q,penetration,contact,hit);
}

/* 1FC580 chooses the least penetrating eligible box face in x,y,z order.
 * A face is eligible only when the other two center coordinates lie inside
 * their corresponding interval; edge/corner contact is not substituted. */
int ssx3_grid_collision_box_face(const float lo[3],const float hi[3],const float center[4],float radius,
 float normal[4],float contact[4],float *depth)
{
 static const unsigned other[3][2]={{1,2},{0,2},{0,1}};
 float best=1.0e30f; int found=0;*depth=best;
 for(unsigned axis=0;axis<3;axis++){
  int eligible=1;
  for(unsigned j=0;j<2;j++){
   unsigned coordinate=other[axis][j];
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(center[coordinate],lo[coordinate]);
   if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){eligible=0;break;}
   order=ssx3_native_original_compare_f32(center[coordinate],hi[coordinate]);
   if(order==SSX3_NUM_GREATER||order==SSX3_NUM_UNORDERED){eligible=0;break;}
  }
  if(!eligible)continue;
  /* Source stores only after subtract+add, retaining PC24's exponent range
   * between them. A float spill after subtract would introduce underflow. */
  float d[2]={ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
                ssx3_native_pc24_sub_extended(center[axis],lo[axis]),radius)),
              ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
                ssx3_native_pc24_sub_extended(hi[axis],center[axis]),radius))};
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(d[0],0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)continue;
  order=ssx3_native_original_compare_f32(d[1],0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)continue;
  for(unsigned side=0;side<2;side++)if(ssx3_native_original_compare_f32(d[side],best)==SSX3_NUM_LESS){
   best=d[side];memcpy(contact,center,4*sizeof(float));contact[axis]=side?hi[axis]:lo[axis];
   memset(normal,0,4*sizeof(float));normal[axis]=side?1.0f:-1.0f;found=1;
  }
 }
 if(found)*depth=best;return found;
}
static int box_intersect(const struct ssx3_grid_collision_actor *a,const unsigned char *tree,
 const float lo[4],const float hi[4],const float center[4],unsigned level,size_t index,
 float penetration[4],float contact[4])
{
 float normal[4],point[4],depth;
 const struct ssx3_grid_collision_level *l=&a->levels[level];
 float radius=ssx3_native_original_mul_f32(a->scale,l->radius);
 if(!ssx3_grid_collision_box_face(lo,hi,center,radius,normal,point,&depth))return 0;
 unsigned mask=tree[index];
 if(level<a->depth&&mask){
  for(unsigned i=0;i<8;i++)if(mask&(1u<<i)){
   __m128 p=_mm_add_ps(_mm_loadu_ps(center),_mm_mul_ps(_mm_loadu_ps(a->corners[i]),_mm_set1_ps(a->levels[level+1].offset)));
   float child[4];_mm_storeu_ps(child,p);
   if(box_intersect(a,tree,lo,hi,child,level+1,index+(size_t)(i+1)*l->stride,penetration,contact))return 1;
  }
  return 0;
 }
 _mm_storeu_ps(penetration,_mm_mul_ps(_mm_loadu_ps(normal),_mm_set1_ps(depth)));
 memcpy(contact,point,sizeof point);return 1;
}
int ssx3_grid_collision_actor_box(struct ssx3_grid_collision_actor *a,const float lo[4],const float hi[4],
 float penetration[4],float contact[4],int *hit)
{
 if(!a||!a->levels||!lo||!hi||!penetration||!contact||!hit)return EINVAL;
 const unsigned char *tree=a->tree_data;
 if(a->mode){int e=ssx3_grid_collision_cache_resolve(a->cache,a->selector,a->depth,&a->hint,a->tree_data,a->tree_size,a->required,&tree);if(e)return e;}
 *hit=box_intersect(a,tree,lo,hi,a->center,0,0,penetration,contact);return 0;
}

static __m128 cross4(__m128 a,__m128 b)
{
 __m128 x=_mm_mul_ps(a,_mm_shuffle_ps(b,b,0xc9));
 __m128 y=_mm_mul_ps(_mm_shuffle_ps(a,a,0xd2),_mm_shuffle_ps(b,b,0xc9));
 return _mm_sub_ps(_mm_shuffle_ps(x,x,0xc9),y);
}
static float dot4(__m128 a,__m128 b)
{
 __m128 x=_mm_mul_ps(a,b);x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));
 x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));return _mm_cvtss_f32(x);
}
/* 1FAA10, including its source determinant threshold and PC24 scalar stages. */
static int triangle_contains(const float a[4],const float b[4],const float c[4],__m128 point)
{
 __m128 va=_mm_loadu_ps(a),e1=_mm_sub_ps(_mm_loadu_ps(b),va),e2=_mm_sub_ps(_mm_loadu_ps(c),va);
 __m128 n=cross4(e1,e2),p=cross4(n,e2),delta=_mm_sub_ps(point,va);
 float det=dot4(e1,p);if(det>-1.000000013351432e-10f&&det<1.000000013351432e-10f)return 0;
 float inv=ssx3_native_original_div_f32(1.0f,det);
 float u=ssx3_native_original_mul_f32(dot4(delta,p),inv);
 if(ssx3_native_original_compare_f32(u,0.0f)==SSX3_NUM_LESS||
    ssx3_native_original_compare_f32(u,1.0f)==SSX3_NUM_GREATER)return 0;
 float v=ssx3_native_original_mul_f32(dot4(n,cross4(delta,e1)),inv);
 return ssx3_native_original_compare_f32(v,0.0f)!=SSX3_NUM_LESS&&ssx3_native_pc24_compare_registers(
  ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(v),ssx3_native_pc24_load_extended(u)),
  ssx3_native_pc24_load_extended(1.0f))!=SSX3_NUM_GREATER;
}
/* 1F2F30 tests a segment against the current node sphere. */
static int segment_sphere(__m128 from_center,float length_squared,__m128 edge,float radius_squared)
{
 float edge_length=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(dot4(edge,edge))));
 float along=ssx3_native_original_div_f32(dot4(from_center,edge),edge_length);
 if(ssx3_native_original_compare_f32(along,0.0f)==SSX3_NUM_LESS)return 0;
 float distance=ssx3_native_original_sub_f32(length_squared,ssx3_native_original_mul_f32(along,along));
 if(ssx3_native_original_compare_f32(distance,radius_squared)==SSX3_NUM_GREATER)return 0;
 float inside=ssx3_native_original_sub_f32(radius_squared,distance);
 float root=ssx3_native_original_sqrt_f32(inside);
 enum ssx3_numeric_order o=ssx3_native_original_sub_compare(along,root,edge_length);
 return o!=SSX3_NUM_GREATER;
}
static int node_overlaps_triangle(const float a[4],const float b[4],const float c[4],
 __m128 center,__m128 projected,float radius,int leaf)
{
 if(triangle_contains(a,b,c,projected))return 1;
 if(leaf||ssx3_native_original_compare_f32(radius,20.0f)==SSX3_NUM_LESS)return 0;
 __m128 va=_mm_loadu_ps(a),vb=_mm_loadu_ps(b),vc=_mm_loadu_ps(c),delta=_mm_sub_ps(center,va);
 float rr=ssx3_native_original_mul_f32(radius,radius),d=dot4(delta,delta);
 if(ssx3_native_original_compare_f32(d,rr)!=SSX3_NUM_GREATER||segment_sphere(delta,d,_mm_sub_ps(vb,va),rr)||segment_sphere(delta,d,_mm_sub_ps(vc,va),rr))return 1;
 delta=_mm_sub_ps(center,vb);d=dot4(delta,delta);
 return segment_sphere(delta,d,_mm_sub_ps(vc,vb),rr);
}
struct triangle_walk {const struct ssx3_grid_collision_actor *actor;const unsigned char *tree;
 const float *a,*b,*c,*normal;unsigned order[8];float best;float *penetration,*contact;};
static void triangle_walk_node(struct triangle_walk *w,const float center[4],unsigned level,size_t index)
{
 const struct ssx3_grid_collision_actor *a=w->actor;const struct ssx3_grid_collision_level *l=&a->levels[level];
 __m128 ctr=_mm_loadu_ps(center),normal=_mm_loadu_ps(w->normal);
 float d=dot4(normal,_mm_sub_ps(ctr,_mm_loadu_ps(w->a)));
 if(level==0&&d<0.0f)return;
 float radius=ssx3_native_original_mul_f32(l->radius,a->scale);
 if(ssx3_native_pc24_compare_registers(
    ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(radius),ssx3_native_pc24_load_extended(w->best)),
    ssx3_native_pc24_load_extended(d))!=SSX3_NUM_GREATER)return;
 unsigned mask=w->tree[index];int leaf=level>=a->depth||level>=3||!mask;
 __m128 projected=_mm_sub_ps(ctr,_mm_mul_ps(normal,_mm_set1_ps(d)));
 if(!node_overlaps_triangle(w->a,w->b,w->c,ctr,projected,radius,leaf))return;
 if(leaf){
  float depth=ssx3_native_original_sub_f32(d,radius);if(!(depth<w->best))return;
  _mm_storeu_ps(w->penetration,_mm_mul_ps(normal,_mm_set1_ps(ssx3_native_original_negate_f32(depth))));
  _mm_storeu_ps(w->contact,projected);w->best=depth;return;
 }
 for(unsigned k=0;k<8;k++){unsigned i=w->order[k];if(mask&(1u<<i)){
  __m128 p=_mm_add_ps(ctr,_mm_mul_ps(_mm_loadu_ps(a->corners[i]),_mm_set1_ps(a->levels[level+1].offset)));
  float child[4];_mm_storeu_ps(child,p);triangle_walk_node(w,child,level+1,index+(size_t)(i+1)*l->stride);
 }}
}
int ssx3_grid_collision_actor_triangle(struct ssx3_grid_collision_actor *a,const float p[4],const float q[4],
 const float r[4],const float normal[4],float penetration[4],float contact[4],int *hit)
{
 if(!a||!a->levels||!p||!q||!r||!normal||!penetration||!contact||!hit)return EINVAL;
 const unsigned char *tree=a->tree_data;
 if(a->mode){int e=ssx3_grid_collision_cache_resolve(a->cache,a->selector,a->depth,&a->hint,a->tree_data,a->tree_size,a->required,&tree);if(e)return e;}
 struct triangle_walk w={a,tree,p,q,r,normal,{0,1,2,3,4,5,6,7},0.0f,penetration,contact};
 int32_t score[8];__m128 sort_direction=_mm_mul_ps(_mm_loadu_ps(normal),_mm_set1_ps(-1000.0f));
 for(unsigned i=0;i<4;i++){
  score[i]=(int32_t)ssx3_native_pc24_integer_low_word((double)dot4(_mm_loadu_ps(a->corners[i]),sort_direction));
  score[7-i]=(int32_t)(0u-(uint32_t)score[i]);
 }
 /* 1F8ED0's descending Shell insertion sort uses gaps 4, then 1 for eight. */
 for(unsigned gap=4;gap;gap=gap==4?1:0)for(unsigned i=gap;i<8;i++){
  int32_t x=score[i];unsigned o=w.order[i],j=i;
  while(j>=gap&&score[j-gap]<x){score[j]=score[j-gap];w.order[j]=w.order[j-gap];j-=gap;}
  score[j]=x;w.order[j]=o;
 }
 triangle_walk_node(&w,a->center,0,0);*hit=w.best<0.0f;return 0;
}
int ssx3_grid_collision_actor_triangle_two_sided(struct ssx3_grid_collision_actor *a,const float p[4],const float q[4],
 const float r[4],const float normal[4],float penetration[4],float contact[4],int *hit)
{
 if(!a||!a->levels||!p||!q||!r||!normal||!penetration||!contact||!hit)return EINVAL;
 float d=dot4(_mm_loadu_ps(normal),_mm_sub_ps(_mm_loadu_ps(a->center),_mm_loadu_ps(p)));
 float radius=ssx3_native_original_mul_f32(a->levels[0].radius,a->scale);
 uint32_t bits;memcpy(&bits,&d,sizeof bits);bits&=UINT32_C(0x7fffffff);float magnitude;memcpy(&magnitude,&bits,sizeof magnitude);
 if(magnitude>radius){*hit=0;return 0;}
 float flipped[4];if(d<0.0f){_mm_storeu_ps(flipped,_mm_sub_ps(_mm_setzero_ps(),_mm_loadu_ps(normal)));normal=flipped;}
 return ssx3_grid_collision_actor_triangle(a,p,q,r,normal,penetration,contact,hit);
}

struct plane_walk {const struct ssx3_grid_collision_actor *actor;const unsigned char *tree;
 const float *plane;unsigned order[8];float best;float *penetration,*contact;};
static void plane_walk_node(struct plane_walk *w,const float center[4],unsigned level,size_t index)
{
 const struct ssx3_grid_collision_actor *a=w->actor;const struct ssx3_grid_collision_level *l=&a->levels[level];
 __m128 ctr=_mm_loadu_ps(center),plane=_mm_loadu_ps(w->plane);
 float d=dot4(plane,ctr),radius=ssx3_native_original_mul_f32(a->scale,l->radius);
 if(ssx3_native_pc24_compare_registers(
    ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(radius),ssx3_native_pc24_load_extended(w->best)),
    ssx3_native_pc24_load_extended(d))!=SSX3_NUM_GREATER)return;
 unsigned mask=w->tree[index];
 if(level<a->depth&&mask){
  for(unsigned k=0;k<8;k++){unsigned i=w->order[k];if(mask&(1u<<i)){
   __m128 p=_mm_add_ps(ctr,_mm_mul_ps(_mm_loadu_ps(a->corners[i]),_mm_set1_ps(a->levels[level+1].offset)));
   float child[4];_mm_storeu_ps(child,p);plane_walk_node(w,child,level+1,index+(size_t)(i+1)*l->stride);
  }}return;
 }
 float depth=ssx3_native_original_sub_f32(d,radius);if(!(depth<w->best))return;
 float n[4]={w->plane[0],w->plane[1],w->plane[2],0.0f};__m128 direction=_mm_loadu_ps(n);
 _mm_storeu_ps(w->penetration,_mm_mul_ps(direction,_mm_set1_ps(depth)));
 _mm_storeu_ps(w->contact,_mm_sub_ps(ctr,_mm_mul_ps(direction,_mm_set1_ps(d))));w->best=depth;
}
int ssx3_grid_collision_actor_plane(struct ssx3_grid_collision_actor *a,const float plane[4],
 float penetration[4],float contact[4],int *hit)
{
 if(!a||!a->levels||!plane||!penetration||!contact||!hit)return EINVAL;
 const unsigned char *tree=a->tree_data;
 if(a->mode){int e=ssx3_grid_collision_cache_resolve(a->cache,a->selector,a->depth,&a->hint,a->tree_data,a->tree_size,a->required,&tree);if(e)return e;}
 struct plane_walk w={a,tree,plane,{0,1,2,3,4,5,6,7},0.0f,penetration,contact};
 float xyz[4]={plane[0],plane[1],plane[2],0.0f};__m128 dir=_mm_mul_ps(_mm_loadu_ps(xyz),_mm_set1_ps(-1000.0f));
 int32_t score[8];for(unsigned i=0;i<4;i++){
  score[i]=(int32_t)ssx3_native_pc24_integer_low_word((double)dot4(_mm_loadu_ps(a->corners[i]),dir));
  score[7-i]=(int32_t)(0u-(uint32_t)score[i]);
 }
 for(unsigned gap=4;gap;gap=gap==4?1:0)for(unsigned i=gap;i<8;i++){
  int32_t x=score[i];unsigned o=w.order[i],j=i;
  while(j>=gap&&score[j-gap]<x){score[j]=score[j-gap];w.order[j]=w.order[j-gap];j-=gap;}
  score[j]=x;w.order[j]=o;
 }
 plane_walk_node(&w,a->center,0,0);*hit=w.best<0.0f;return 0;
}
static int pair_walk(const struct ssx3_grid_collision_actor *a,const unsigned char *tree,
 const struct ssx3_grid_collision_actor *other,const unsigned char *other_tree,
 const float center[4],unsigned level,size_t index,float penetration[4],float contact[4])
{
 unsigned mask=tree[index];if(level>=a->depth||level>=4||!mask)return 1;
 const struct ssx3_grid_collision_level *l=&a->levels[level];
 float radius=ssx3_native_original_mul_f32(l->radius,a->scale);
 for(unsigned i=0;i<8;i++)if(mask&(1u<<i)){
  __m128 p=_mm_add_ps(_mm_loadu_ps(center),_mm_mul_ps(_mm_loadu_ps(a->corners[i]),_mm_set1_ps(a->levels[level+1].offset)));
  float child[4];_mm_storeu_ps(child,p);
  if(intersect(other,other_tree,child,radius,other->center,0,0,penetration,contact)&&
     pair_walk(a,tree,other,other_tree,child,level+1,index+(size_t)(i+1)*l->stride,penetration,contact))return 1;
 }
 return 0;
}
int ssx3_grid_collision_actor_pair(struct ssx3_grid_collision_actor *a,struct ssx3_grid_collision_actor *b,
 float penetration[4],float contact[4],int *hit)
{
 if(!a||!a->levels||!b||!b->levels||!penetration||!contact||!hit)return EINVAL;
 const unsigned char *ta=a->tree_data,*tb=b->tree_data;int e=0;struct ssx3_grid_collision_cache_lease la={0},lb={0};
 if(a->mode){e=ssx3_grid_collision_cache_acquire(a->cache,a->selector,a->depth,&a->hint,a->tree_data,a->tree_size,a->required,&ta,&la);if(e)goto end;}
 if(b->mode){e=ssx3_grid_collision_cache_acquire(b->cache,b->selector,b->depth,&b->hint,b->tree_data,b->tree_size,b->required,&tb,&lb);if(e)goto end;}
 if(!a->depth||!ta[0]){float radius=ssx3_native_original_mul_f32(a->levels[0].radius,a->scale);*hit=intersect(b,tb,a->center,radius,b->center,0,0,penetration,contact);}
 else *hit=pair_walk(a,ta,b,tb,a->center,0,0,penetration,contact);
end:ssx3_grid_collision_cache_release(&lb);ssx3_grid_collision_cache_release(&la);return e;
}
