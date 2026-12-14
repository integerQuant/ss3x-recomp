#include "grid/world/view_frustum.h"
#include "grid/world/occlusion_volume.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>

/* 1A6D5F registers the actual kind11 wire record in the GameModule +8C
 * owner. Native allocation is independent of the borrowed stream buffer. */
int ssx3_grid_occlusion_open(struct ssx3_grid_occlusion_owner *o,struct ssx3_grid_occlusion_volume **out,const void *bytes,size_t size)
{
 if(!o||!out||*out||!bytes||size<208)return EINVAL;
 struct ssx3_grid_occlusion_volume *v=calloc(1,sizeof *v);if(!v)return ENOMEM;
 const unsigned char *p=bytes;memcpy(v->vertices,p,80);memcpy(v->primary,p+80,16);
 memcpy(v->edge_planes,p+96,64);memcpy(v->minimum,p+160,12);memcpy(v->maximum,p+172,12);
 v->next=o->first;if(v->next)v->next->previous=v;o->first=v;++o->count;o->view_valid=0;*out=v;return 0;
}
void ssx3_grid_occlusion_close(struct ssx3_grid_occlusion_owner *o,struct ssx3_grid_occlusion_volume **slot)
{
 if(!o||!slot||!*slot)return;struct ssx3_grid_occlusion_volume *v=*slot;
 if(v->previous)v->previous->next=v->next;else o->first=v->next;
 if(v->next)v->next->previous=v->previous;
 --o->count;o->candidate_count=o->selected_count=0;o->mask=0;o->view_valid=0;*slot=NULL;free(v);
}
static __m128 mul(__m128 a,__m128 b){__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 add(__m128 a,__m128 b){__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 sub(__m128 a,__m128 b){__asm__ volatile("subps %1,%0":"+x"(a):"x"(b));return a;}
static float dot(__m128 a,__m128 b)
{__m128 p=mul(a,b);p=add(p,_mm_shuffle_ps(p,p,0xb1));p=add(p,_mm_shuffle_ps(p,p,0x4e));return _mm_cvtss_f32(p);}
/* DF050 uses exactly one RSQRTPS refinement, then the FCHS/F32 plane W. */
static void edge(float out[4],const float a[4],const float b[4],const float camera[4],const float refinement[4],const float half[4])
{
 __m128 c=_mm_loadu_ps(camera),d=sub(_mm_loadu_ps(a),c),v=sub(_mm_loadu_ps(b),c);
 __m128 sh=_mm_shuffle_ps(v,v,0xc9),left=mul(d,sh),right=mul(sh,_mm_shuffle_ps(d,d,0xd2));
 __m128 n=sub(_mm_shuffle_ps(left,left,0xc9),right),square=mul(n,n);
 square=add(square,_mm_shuffle_ps(square,square,0xb1));square=add(square,_mm_shuffle_ps(square,square,0x4e));
 __m128 estimate=_mm_rsqrt_ps(square),product=mul(mul(square,estimate),estimate);
 __m128 gain=mul(sub(_mm_loadu_ps(refinement),product),estimate);
 n=mul(mul(gain,_mm_loadu_ps(half)),n);float values[4];_mm_storeu_ps(values,n);
 out[0]=values[0];out[1]=values[1];out[2]=values[2];out[3]=ssx3_native_original_negate_f32(dot(c,n));
}
static int compare(const struct ssx3_grid_occlusion_candidate *a,const struct ssx3_grid_occlusion_candidate *b)
{
 enum ssx3_numeric_order v=ssx3_native_original_compare_f32(a->distance,b->distance);
 return v==SSX3_NUM_LESS?-1:v==SSX3_NUM_GREATER?1:0;
}
static void swap(struct ssx3_grid_occlusion_candidate *v,ptrdiff_t a,ptrdiff_t b)
{struct ssx3_grid_occlusion_candidate t=v[a];v[a]=v[b];v[b]=t;}
/* 212AB0 including the small-sort and equal-pivot exchanges. */
static void sort(struct ssx3_grid_occlusion_candidate *v,ptrdiff_t lo,ptrdiff_t hi)
{
 if(lo>=hi)return;if(hi-lo+1<=8){while(hi>lo){ptrdiff_t largest=lo;for(ptrdiff_t i=lo+1;i<=hi;i++)if(compare(&v[i],&v[largest])>0)largest=i;if(largest!=hi)swap(v,largest,hi);--hi;}return;}
 ptrdiff_t mid=lo+(hi-lo+1)/2;if(compare(&v[lo],&v[mid])>0)swap(v,lo,mid);if(compare(&v[lo],&v[hi])>0)swap(v,lo,hi);if(compare(&v[mid],&v[hi])>0)swap(v,mid,hi);
 ptrdiff_t left=lo,right=hi;for(;;){if(mid>left){do{++left;}while(left<mid&&compare(&v[left],&v[mid])<=0);}if(mid<=left){do{++left;}while(left<=hi&&compare(&v[left],&v[mid])<=0);}do{--right;}while(right>mid&&compare(&v[right],&v[mid])>0);if(left>right)break;if(left!=right)swap(v,left,right);if(mid==right)mid=left;}
 ++right;if(mid<right){do{--right;}while(right>mid&&compare(&v[right],&v[mid])==0);}if(mid>=right){do{--right;}while(right>lo&&compare(&v[right],&v[mid])==0);}
 if(lo<right)sort(v,lo,right);if(left<hi)sort(v,left,hi);
}
static int intersects(const float view_min[3],const float view_max[3],const struct ssx3_grid_occlusion_volume *v)
{
 for(unsigned i=0;i<3;i++){
  enum ssx3_numeric_order a=ssx3_native_original_compare_f32(view_min[i],v->maximum[i]);
  if(a==SSX3_NUM_GREATER||a==SSX3_NUM_UNORDERED)return 0;
  a=ssx3_native_original_compare_f32(view_max[i],v->minimum[i]);
  if(a==SSX3_NUM_LESS||a==SSX3_NUM_UNORDERED)return 0;
 }return 1;
}
/* DF360: input bounds belong to the actual D3416 view caller; never infer
 * a camera frustum or publish the selected mask from a fabricated default. */
int ssx3_grid_occlusion_view(struct ssx3_grid_occlusion_owner *o,const struct ssx3_renderer *r,const float view_min[3],const float view_max[3])
{
 if(!o||!r||!r->owner||!r->owner->world||!view_min||!view_max||!r->camera_matrix)return EINVAL;
 o->candidate_count=o->selected_count=0;o->mask=0;o->view_valid=0;
 if(!o->count){o->view_valid=1;return 0;}
 float camera[4],translation[4],projection[16];__m128 zero=_mm_loadu_ps(r->owner->world->zero_vector),t=_mm_loadu_ps(r->camera_matrix+12);_mm_storeu_ps(translation,sub(zero,t));
 if(!ssx3_native_pc24_transform(camera,translation,r->camera_matrix))return EIO;camera[3]=1.0f;
 memcpy(projection,r->first_transform,sizeof projection);ssx3_native_matrix_multiply(projection,r->camera_matrix);
 for(struct ssx3_grid_occlusion_volume *v=o->first;v;v=v->next){
  if(!intersects(view_min,view_max,v)||ssx3_native_box_visibility(v->minimum,v->maximum,projection)==1)continue;
  float face=dot(_mm_loadu_ps(camera),_mm_loadu_ps(v->primary));
  if(ssx3_native_original_compare_f32(face,0.0f)==SSX3_NUM_GREATER)continue;
  if(o->candidate_count==32)return ENOTSUP;float d[4];_mm_storeu_ps(d,sub(_mm_loadu_ps(camera),_mm_loadu_ps(v->vertices[0])));
  double z=ssx3_native_pc24_mul_pair_extended(d[2],d[2]);double y=ssx3_native_pc24_mul_pair_extended(d[1],d[1]);
  double x=ssx3_native_pc24_mul_pair_extended(d[0],d[0]);
  o->candidates[o->candidate_count++]=(struct ssx3_grid_occlusion_candidate){v,ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_add_registers(z,y),x))};
 }
 if(o->candidate_count>1)sort(o->candidates,0,(ptrdiff_t)o->candidate_count-1);
 o->selected_count=o->candidate_count<2?o->candidate_count:2;
 for(size_t i=0;i<o->selected_count;i++){struct ssx3_grid_occlusion_volume *v=o->candidates[i].volume;
  o->mask|=1u<<i;edge(v->edge_planes[0],v->vertices[2],v->vertices[1],camera,r->owner->world->normalization_refinement,r->owner->world->normalization_half);
  edge(v->edge_planes[1],v->vertices[3],v->vertices[2],camera,r->owner->world->normalization_refinement,r->owner->world->normalization_half);
  edge(v->edge_planes[2],v->vertices[4],v->vertices[3],camera,r->owner->world->normalization_refinement,r->owner->world->normalization_half);
  edge(v->edge_planes[3],v->vertices[1],v->vertices[4],camera,r->owner->world->normalization_refinement,r->owner->world->normalization_half);}
 o->view_valid=1;return 0;
}
/* Real D2940 view bounds precede the existing DF360 candidate selection. */
int ssx3_grid_occlusion_view_selected(struct ssx3_grid_occlusion_owner *o,const struct ssx3_renderer *r,const struct ssx3_game_view *view)
{
 float minimum[4],maximum[4];int e=ssx3_grid_view_frustum_bounds(r,view,minimum,maximum);if(e)return e;
 return ssx3_grid_occlusion_view(o,r,minimum,maximum);
}
/* 1E210/1E0B0: the fourth object word is the real radius operand, while
 * center W is the original unit value. Unordered plane comparisons reject. */
int ssx3_grid_occlusion_test(const struct ssx3_grid_occlusion_owner *o,const float sphere[4],int *blocked)
{
 if(!o||!sphere||!blocked)return EINVAL;if(!o->view_valid)return ENODATA;*blocked=0;
 float point[4]={sphere[0],sphere[1],sphere[2],1.0f};__m128 p=_mm_loadu_ps(point);
 for(size_t i=0;i<o->selected_count;i++)if(o->mask&(1u<<i)){
  struct ssx3_grid_occlusion_volume *v=o->candidates[i].volume;int inside=1;
  for(unsigned j=0;j<5;j++){const float *plane=j?v->edge_planes[j-1]:v->primary;
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(dot(p,_mm_loadu_ps(plane)),sphere[3]);
   if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){inside=0;break;}}
  if(inside){*blocked=1;return 0;}
 }return 0;
}
