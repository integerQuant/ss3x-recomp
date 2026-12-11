#include "native_menu_scene_pose.h"
#include "native_menu_mesh_scene.h"
#include "native_mesh_hierarchy_asset.h"
#include "native_mesh_palette_asset.h"
#include "native_renderer_owner.h"
#include "native_renderer_numeric.h"
#include <xmmintrin.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
static __m128 mul4(__m128 a,__m128 b)
{__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 add4(__m128 a,__m128 b)
{__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 sub4(__m128 a,__m128 b)
{__asm__ volatile("subps %1,%0":"+x"(a):"x"(b));return a;}
static double product(float a,float b){return ssx3_native_pc24_mul_pair_extended(a,b);}
static double plus(double a,double b){return ssx3_native_pc24_add_registers(a,b);}
static double minus(double a,double b){return ssx3_native_pc24_sub_registers(a,b);}
static float store(double a){return ssx3_native_pc24_store_extended(a);}
static float difference_of_products(float a,float b,float c,float d)
{double first=product(a,b);double second=product(c,d);return store(minus(first,second));}
/* 1D670: each product remains PC24 until the named output store. */
static void quaternion_product(float out[4],const float a[4],const float b[4])
{
 double t=product(a[3],b[3]);t=minus(t,product(b[0],a[0]));
 t=minus(t,product(a[1],b[1]));t=minus(t,product(a[2],b[2]));out[3]=store(t);
 t=product(a[3],b[0]);t=plus(t,product(a[0],b[3]));
 t=plus(t,product(a[1],b[2]));t=minus(t,product(a[2],b[1]));out[0]=store(t);
 t=product(b[1],a[3]);t=plus(t,product(a[1],b[3]));
 t=plus(t,product(a[2],b[0]));t=minus(t,product(b[2],a[0]));out[1]=store(t);
 t=product(b[2],a[3]);t=plus(t,product(b[1],a[0]));
 t=plus(t,product(a[2],b[3]));t=minus(t,product(a[1],b[0]));out[2]=store(t);
}
/* 1D920 preserves every actual F32 temporary and arithmetic order. */
static void rotate(float out[4],const float q[4],const float v[4])
{
 float a=difference_of_products(v[1],q[0],v[0],q[1]);
 float b=difference_of_products(q[2],v[0],q[0],v[2]);
 float c=difference_of_products(q[1],v[2],v[1],q[2]);
 float d=difference_of_products(b,q[0],c,q[1]);
 float e=difference_of_products(c,q[2],a,q[0]);
 float f=difference_of_products(a,q[1],b,q[2]);
 float d2=ssx3_native_original_add_f32(d,d);
 float e2=ssx3_native_original_add_f32(e,e);
 float f2=ssx3_native_original_add_f32(f,f);
 float w2=ssx3_native_original_add_f32(q[3],q[3]);
 float aw=ssx3_native_original_mul_f32(a,w2);
 float bw=ssx3_native_original_mul_f32(b,w2);
 float cw=ssx3_native_original_mul_f32(c,w2);
 aw=ssx3_native_original_add_f32(aw,v[2]);
 bw=ssx3_native_original_add_f32(bw,v[1]);
 cw=ssx3_native_original_add_f32(cw,v[0]);
 d2=ssx3_native_original_add_f32(d2,aw);
 e2=ssx3_native_original_add_f32(e2,bw);
 f2=ssx3_native_original_add_f32(cw,f2);
 out[0]=f2;out[1]=e2;out[2]=d2;out[3]=0.0f;
}
static void compose(float out[8],const float local[8],const float parent[8],const float origin[4])
{
 float quat[4],delta[4],rotated[4];
 quaternion_product(quat,parent+4,local+4);
 _mm_storeu_ps(delta,sub4(_mm_loadu_ps(local),_mm_loadu_ps(origin)));
 rotate(rotated,parent+4,delta);
 _mm_storeu_ps(out,add4(_mm_loadu_ps(rotated),_mm_loadu_ps(parent)));
 memcpy(out+4,quat,sizeof quat);
}
int ssx3_menu_scene_compose_pose(struct ssx3_menu_mesh_scene *scene,const float roots[2][8],
 const struct ssx3_render_world *world)
{
 if(!scene||!roots||!world||(scene->group_count&&!scene->groups)||
    (scene->pose_count&&(!scene->bone_positions||!scene->bone_rotations||
     !scene->bone_transforms||!scene->pose_current||!scene->scaled_pose)))return 0;
 size_t root=0;
 for(size_t g=0;g<scene->group_count;g++) {
  const struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
  if(!group->hierarchy||group->first_matrix>scene->pose_count||
     group->hierarchy->count>scene->pose_count-group->first_matrix)return 0;
  for(size_t j=0;j<group->hierarchy->count;j++) {
   size_t index=group->first_matrix+j;
   int16_t parent_index=group->hierarchy->nodes[j].parent;
   const float *parent;
   if(parent_index<0) {if(root>=2)return 0;parent=roots[root++];}
   else {if((size_t)parent_index>=scene->pose_count)return 0;parent=scene->bone_transforms[parent_index];}
   float local[8],result[8];
   _mm_storeu_ps(local,mul4(_mm_loadu_ps(scene->bone_positions[index]),_mm_loadu_ps(scene->scale)));
   memcpy(local+4,scene->bone_rotations[index],4*sizeof(float));
   compose(result,local,parent,world->homogeneous_origin);
   memcpy(scene->bone_transforms[index],result,sizeof result);
  }
 }
 return 1;
}
struct ssx3_menu_pose_origin { _Atomic size_t refs; };
struct pose_snapshot_storage { struct ssx3_menu_pose_snapshot view;float data[]; };
void ssx3_menu_scene_pose_origin_release(struct ssx3_menu_pose_origin **slot)
{
 if(!slot||!*slot)return;struct ssx3_menu_pose_origin *p=*slot;*slot=NULL;
 if(atomic_fetch_sub_explicit(&p->refs,1,memory_order_acq_rel)==1)free(p);
}
void ssx3_menu_scene_pose_release(struct ssx3_menu_pose_snapshot **slot)
{
 if(!slot||!*slot)return;struct ssx3_menu_pose_snapshot *p=*slot;*slot=NULL;
 if(atomic_fetch_sub_explicit(&p->refs,1,memory_order_acq_rel)==1){
  struct ssx3_menu_pose_origin *origin=(struct ssx3_menu_pose_origin *)p->origin;
  ssx3_menu_scene_pose_origin_release(&origin);free(p);}
}
struct ssx3_menu_pose_snapshot *ssx3_menu_scene_pose_borrow(struct ssx3_menu_mesh_scene *scene)
{
 if(!scene||!scene->pose_snapshot)return NULL;
 struct ssx3_menu_pose_snapshot *p=scene->pose_snapshot;
 size_t n=atomic_load_explicit(&p->refs,memory_order_relaxed);
 while(n&&n<SIZE_MAX){if(atomic_compare_exchange_weak_explicit(&p->refs,&n,n+1,memory_order_relaxed,memory_order_relaxed))return p;}
 return NULL;
}
static struct ssx3_menu_pose_snapshot *pose_allocate(struct ssx3_menu_mesh_scene *scene)
{
 if(!scene)return NULL;
 if(scene->pose_generation==UINT64_MAX||scene->pose_count>(SIZE_MAX-sizeof(struct pose_snapshot_storage))/(40*sizeof(float))){scene->pose_error=EOVERFLOW;return NULL;}
 size_t pose_bytes=scene->pose_count*40*sizeof(float);
 if(scene->weight_count>(SIZE_MAX-sizeof(struct pose_snapshot_storage)-pose_bytes)/(sizeof(float)+1)){scene->pose_error=EOVERFLOW;return NULL;}
 if(scene->weight_count&&(!scene->weights||!scene->weight_initialized)){scene->pose_error=EINVAL;return NULL;}
 if(scene->pose_count&&(!scene->bone_transforms||!scene->pose_current||!scene->scaled_pose)){scene->pose_error=EINVAL;return NULL;}
 size_t n=scene->pose_count;
 struct pose_snapshot_storage *storage=malloc(sizeof *storage+pose_bytes+scene->weight_count*(sizeof(float)+1));if(!storage){scene->pose_error=ENOMEM;return NULL;}
 struct ssx3_menu_pose_snapshot *p=&storage->view;
 struct ssx3_menu_pose_origin *origin=scene->pose_origin;
 if(!origin){origin=malloc(sizeof *origin);if(!origin){free(p);scene->pose_error=ENOMEM;return NULL;}
  atomic_init(&origin->refs,1);scene->pose_origin=origin;}
 size_t refs=atomic_load_explicit(&origin->refs,memory_order_relaxed);
 while(refs&&refs<SIZE_MAX&&!atomic_compare_exchange_weak_explicit(&origin->refs,&refs,refs+1,memory_order_relaxed,memory_order_relaxed)){}
 if(!refs||refs==SIZE_MAX){free(p);scene->pose_error=EOVERFLOW;return NULL;}
 scene->pose_error=0;atomic_init(&p->refs,1);p->origin=origin;p->count=n;p->weight_count=scene->weight_count;p->generation=scene->pose_generation+1;
 p->current=(const float (*)[16])storage->data;p->scaled=(const float (*)[16])(storage->data+n*16);p->bones=(const float (*)[8])(storage->data+n*32);p->weights=storage->data+n*40;p->weight_initialized=(const unsigned char *)(storage->data+n*40+scene->weight_count);return p;
}
static void pose_commit(struct ssx3_menu_mesh_scene *scene,struct ssx3_menu_pose_snapshot *p,enum ssx3_menu_pose_publication_kind kind)
{
 size_t n=p->count;struct pose_snapshot_storage *storage=(struct pose_snapshot_storage *)p;
 if(n){memcpy(storage->data,scene->pose_current,n*16*sizeof(float));
  memcpy(storage->data+n*16,scene->scaled_pose,n*16*sizeof(float));
  memcpy(storage->data+n*32,scene->bone_transforms,n*8*sizeof(float));}
 if(p->weight_count){unsigned char *valid=(unsigned char *)(storage->data+n*40+p->weight_count);
  memcpy(valid,scene->weight_initialized,p->weight_count);
  for(size_t i=0;i<p->weight_count;i++)if(valid[i])memcpy(storage->data+n*40+i,scene->weights+i,sizeof(float));}
 p->kind=kind;p->matrix_generation=scene->matrix_generation;
 ssx3_menu_scene_pose_release(&scene->previous_pose_snapshot);
 scene->previous_pose_snapshot=scene->pose_snapshot;scene->pose_snapshot=p;scene->pose_generation=p->generation;scene->pose_pending=0;
}
int ssx3_menu_scene_publish_pose(struct ssx3_menu_mesh_scene *scene)
{
 struct ssx3_menu_pose_snapshot *p=pose_allocate(scene);if(!p)return 0;pose_commit(scene,p,SSX3_MENU_POSE_INITIAL);return 1;
}
int ssx3_menu_scene_publish_weights(struct ssx3_menu_mesh_scene *scene)
{
 struct ssx3_menu_pose_snapshot *p=pose_allocate(scene);if(!p)return 0;pose_commit(scene,p,SSX3_MENU_POSE_WEIGHTS);return 1;
}
int ssx3_menu_scene_update_pose_matrices(struct ssx3_menu_mesh_scene *scene)
{
 if(scene&&scene->matrix_generation==UINT64_MAX){scene->pose_error=EOVERFLOW;return 0;}
 struct ssx3_menu_pose_snapshot *p=pose_allocate(scene);if(!p)return 0;
 for(size_t i=0;i<scene->pose_count;i++) {
  ssx3_native_mesh_local_transform(scene->pose_current[i],scene->bone_transforms[i],scene->bone_transforms[i]+4);
  for(unsigned row=0;row<4;row++) {
   float scalar=ssx3_native_original_load_store_f32(scene->scale[row]);
   _mm_storeu_ps(scene->scaled_pose[i]+row*4,mul4(_mm_loadu_ps(scene->pose_current[i]+row*4),_mm_set1_ps(scalar)));
  }
 }
 ++scene->matrix_generation;pose_commit(scene,p,SSX3_MENU_POSE_MATRICES);return 1;
}
