#include "frontend/scenes/scene_pose.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/mesh/hierarchy_asset.h"
#include "scene/mesh/palette_asset.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <math.h>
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
int ssx3_menu_scene_pose_retain(struct ssx3_menu_pose_snapshot *p)
{
 if(!p)return 0;size_t n=atomic_load_explicit(&p->refs,memory_order_relaxed);
 while(n&&n<SIZE_MAX){if(atomic_compare_exchange_weak_explicit(&p->refs,&n,n+1,memory_order_relaxed,memory_order_relaxed))return 1;}
 return 0;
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
 p->kind=kind;p->matrix_generation=scene->matrix_generation;memcpy(p->scale,scene->scale,sizeof p->scale);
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
int ssx3_pose_sample_quaternion(const float a[4],const float b[4],float alpha,float out[4])
{
 if(!a||!b||!out||!isfinite(alpha)||alpha<0||alpha>1)return EINVAL;
 double qa[4],qb[4],aa=0.0,bb=0.0,dot=0.0;
 for(unsigned i=0;i<4;i++){if(!isfinite(a[i])||!isfinite(b[i]))return EDOM;qa[i]=a[i];qb[i]=b[i];aa+=qa[i]*qa[i];bb+=qb[i]*qb[i];}
 if(!(aa>0.0)||!(bb>0.0)||!isfinite(aa)||!isfinite(bb))return EDOM;
 aa=1.0/sqrt(aa);bb=1.0/sqrt(bb);
 for(unsigned i=0;i<4;i++){qa[i]*=aa;qb[i]*=bb;dot+=qa[i]*qb[i];}
 if(dot<0.0){dot=-dot;for(unsigned i=0;i<4;i++)qb[i]=-qb[i];}
 if(dot>1.0)dot=1.0;
 double wa,wb;
 if(dot>0.9995){wa=1.0-(double)alpha;wb=alpha;}
 else{
  double angle=(double)alpha*acos(dot);
  wb=sin(angle)/sqrt((1.0-dot)*(1.0+dot));wa=cos(angle)-dot*wb;
 }
 double norm=0.0,value[4];for(unsigned i=0;i<4;i++){value[i]=wa*qa[i]+wb*qb[i];norm+=value[i]*value[i];}
 if(!(norm>0.0)||!isfinite(norm))return EDOM;norm=1.0/sqrt(norm);
 for(unsigned i=0;i<4;i++)out[i]=(float)(value[i]*norm);return 0;
}
static void sample_coordinates(float *out,const float *a,const float *b,unsigned count,float alpha)
{
 for(unsigned i=0;i<count;i++)out[i]=(float)((double)a[i]+((double)b[i]-a[i])*alpha);
}
int ssx3_rider_pose_sample(const struct ssx3_rider_pose *a,const struct ssx3_rider_pose *b,float alpha,struct ssx3_rider_pose *out)
{
 if(!a||!b||!out||!isfinite(alpha)||alpha<0.0f||alpha>1.0f)return EINVAL;
 if(!a->valid||!b->valid||a->override!=b->override)return EAGAIN;
 if(alpha==0.0f||alpha==1.0f){*out=alpha==0.0f?*a:*b;return 0;}
 struct ssx3_rider_pose result={.valid=1,.override=a->override};
 int e=ssx3_pose_sample_quaternion(a->orientation,b->orientation,alpha,result.orientation);if(e)return e;
 sample_coordinates(result.position,a->position,b->position,4,alpha);
 sample_coordinates(result.minimum,a->minimum,b->minimum,3,alpha);
 sample_coordinates(result.maximum,a->maximum,b->maximum,3,alpha);
 sample_coordinates(result.center,a->center,b->center,4,alpha);
 if(result.override){
  sample_coordinates(result.board_min,a->board_min,b->board_min,3,alpha);
  sample_coordinates(result.board_max,a->board_max,b->board_max,3,alpha);
 }
 float matrix[16];ssx3_native_mesh_local_transform(matrix,result.position,result.orientation);
 memcpy(result.up,matrix+8,sizeof result.up);*out=result;return 0;
}
static void sampled_bone_matrix(float out[16],const float bone[8])
{
 float x=bone[4],y=bone[5],z=bone[6],w=bone[7];
 float xx=(x+x)*x,yy=(y+y)*y,zz=(z+z)*z,xy=(y+y)*x,xz=(z+z)*x,yz=(z+z)*y;
 float wx=(x+x)*w,wy=(y+y)*w,wz=(z+z)*w;
 _mm_storeu_ps(out,_mm_setr_ps(1-yy-zz,wz+xy,xz-wy,0));
 _mm_storeu_ps(out+4,_mm_setr_ps(xy-wz,1-xx-zz,wx+yz,0));
 _mm_storeu_ps(out+8,_mm_setr_ps(wy+xz,yz-wx,1-xx-yy,0));
 _mm_storeu_ps(out+12,_mm_setr_ps(bone[0],bone[1],bone[2],1));
}
static void carry_bone(float carried[8],const float start[8],const float origin[4],
 const float destination[4],const float *rotation)
{
 float offset[4]={0};
 for(unsigned i=0;i<3;i++)offset[i]=start[i]-origin[i];
 if(rotation){
  rotate(carried,rotation,offset);
  quaternion_product(carried+4,rotation,start+4);
 }else{
  memcpy(carried,offset,sizeof offset);memcpy(carried+4,start+4,4*sizeof(float));
 }
 for(unsigned i=0;i<3;i++)carried[i]+=destination[i];
 carried[3]=start[3];
}
static void reorient_bone(float bone[8],const float pivot[4],const float rotation[4])
{
 float offset[4]={0},result[4];
 for(unsigned i=0;i<3;i++)offset[i]=bone[i]-pivot[i];
 rotate(result,rotation,offset);
 for(unsigned i=0;i<3;i++)bone[i]=pivot[i]+result[i];
 quaternion_product(result,rotation,bone+4);
 memcpy(bone+4,result,sizeof result);
}
static int sample_pose(const struct ssx3_menu_physics_pose *previous,const struct ssx3_menu_physics_pose *current,float alpha,int returning,struct ssx3_menu_pose_snapshot **out)
{
 if(!previous||!current||!previous->pose||!current->pose||!out||*out||!isfinite(alpha)||alpha<0.0f||alpha>1.0f)return EINVAL;
 const struct ssx3_menu_pose_snapshot *a=previous->display?previous->display:previous->pose;
 const struct ssx3_menu_pose_snapshot *b=current->display?current->display:current->pose;
 float rotation[4]={0,0,0,1};
 int landing=returning&&previous->anchor.submode==5&&current->anchor.submode!=5;
 const float *carry_origin=landing?previous->rider.position:previous->anchor.position;
 int turn=returning&&previous->anchor.submode==current->anchor.submode&&previous->anchor.stance==current->anchor.stance;
 unsigned hips=returning?current->anchor.hips_index_plus_one:0;
 if(hips&&hips!=previous->anchor.hips_index_plus_one)return EINVAL;
 if(turn){
  float from[4],to[4];
  int e=ssx3_pose_sample_quaternion(previous->anchor.orientation,current->anchor.orientation,0,from);if(e)return e;
  e=ssx3_pose_sample_quaternion(previous->anchor.orientation,current->anchor.orientation,1,to);if(e)return e;
  for(unsigned i=0;i<3;i++)from[i]=-from[i];
  quaternion_product(rotation,to,from);
  if(hips&&fabsf(rotation[3])<0.9659258f)turn=0;
 }
 if(!a->origin||a->origin!=b->origin||a->count!=b->count||a->weight_count!=b->weight_count||memcmp(previous->scale,current->scale,sizeof previous->scale))return EINVAL;
 float align[4],unwind[4],pivot[8]={0},center[4]={0};
 if(hips){
  if(hips>a->count||!a->bones||!b->bones)return EINVAL;
  const float *next=b->bones[hips-1];
  float from[4],to[4];
  carry_bone(pivot,a->bones[hips-1],carry_origin,current->anchor.position,turn?rotation:NULL);
  sample_coordinates(center,pivot,next,3,alpha);
  int e=ssx3_pose_sample_quaternion(pivot+4,next+4,1,to);if(e)return e;
  e=ssx3_pose_sample_quaternion(pivot+4,next+4,0,from);if(e)return e;
  for(unsigned i=0;i<3;i++)from[i]=-from[i];
  quaternion_product(align,to,from);
  const float identity[4]={0,0,0,1};
  e=ssx3_pose_sample_quaternion(align,identity,alpha,unwind);if(e)return e;
  for(unsigned i=0;i<3;i++)unwind[i]=-unwind[i];
 }
 if(a->count>(SIZE_MAX-sizeof(struct pose_snapshot_storage))/(40*sizeof(float)))return EOVERFLOW;
 size_t bytes=a->count*40*sizeof(float);
 if(a->weight_count>(SIZE_MAX-sizeof(struct pose_snapshot_storage)-bytes)/(sizeof(float)+1))return EOVERFLOW;
 if((a->count&&(!a->current||!a->scaled||!a->bones||!b->current||!b->scaled||!b->bones))||
    (a->weight_count&&(!a->weights||!a->weight_initialized||!b->weights||!b->weight_initialized)))return EINVAL;
 struct pose_snapshot_storage *storage=calloc(1,sizeof *storage+bytes+a->weight_count*(sizeof(float)+1));if(!storage)return ENOMEM;
 struct ssx3_menu_pose_origin *origin=(struct ssx3_menu_pose_origin *)a->origin;
 size_t refs=atomic_load_explicit(&origin->refs,memory_order_relaxed);
 while(refs&&refs<SIZE_MAX&&!atomic_compare_exchange_weak_explicit(&origin->refs,&refs,refs+1,memory_order_relaxed,memory_order_relaxed)){}
 if(!refs||refs==SIZE_MAX){free(storage);return EOVERFLOW;}
 struct ssx3_menu_pose_snapshot *p=&storage->view;atomic_init(&p->refs,1);p->origin=origin;p->kind=SSX3_MENU_POSE_SAMPLED;
 memcpy(p->scale,current->scale,sizeof p->scale);
 p->count=a->count;p->weight_count=a->weight_count;
 p->current=(const float (*)[16])storage->data;p->scaled=(const float (*)[16])(storage->data+a->count*16);
 p->bones=(const float (*)[8])(storage->data+a->count*32);p->weights=storage->data+a->count*40;
 p->weight_initialized=(const unsigned char *)(storage->data+a->count*40+a->weight_count);
 float (*matrices)[16]=(float (*)[16])p->current;float (*scaled)[16]=(float (*)[16])p->scaled;float (*bones)[8]=(float (*)[8])p->bones;
 float *weights=(float *)p->weights;unsigned char *valid=(unsigned char *)p->weight_initialized;int e=0;
 if(alpha==0.0f||alpha==1.0f){const struct ssx3_menu_pose_snapshot *source=alpha==0.0f?a:b;
  if(p->count){memcpy(matrices,source->current,p->count*16*sizeof(float));memcpy(scaled,source->scaled,p->count*16*sizeof(float));memcpy(bones,source->bones,p->count*8*sizeof(float));}
  for(size_t i=0;i<p->weight_count;i++){valid[i]=source->weight_initialized[i];if(valid[i])memcpy(&weights[i],&source->weights[i],sizeof(float));}
 }else{
  for(unsigned row=0;row<4;row++)if(!isfinite(current->scale[row])){e=EDOM;goto fail;}
  for(size_t i=0;i<p->count;i++){
   const float *start=a->bones[i];float carried[8];
   if(returning){
    carry_bone(carried,start,carry_origin,current->anchor.position,turn?rotation:NULL);
    if(hips)reorient_bone(carried,pivot,align);
    start=carried;
   }
   for(unsigned j=0;j<4;j++)if(!isfinite(start[j])||!isfinite(b->bones[i][j])){e=EDOM;goto fail;}
   sample_coordinates(bones[i],start,b->bones[i],4,alpha);
   e=ssx3_pose_sample_quaternion(start+4,b->bones[i]+4,alpha,bones[i]+4);if(e)goto fail;
   if(hips)reorient_bone(bones[i],center,unwind);
   sampled_bone_matrix(matrices[i],bones[i]);
   for(unsigned row=0;row<4;row++)_mm_storeu_ps(scaled[i]+row*4,mul4(_mm_loadu_ps(matrices[i]+row*4),_mm_set1_ps(current->scale[row])));
  }
  for(size_t i=0;i<p->weight_count;i++)if(a->weight_initialized[i]&&b->weight_initialized[i]){
   if(!isfinite(a->weights[i])||!isfinite(b->weights[i])){e=EDOM;goto fail;}
   weights[i]=(float)((double)a->weights[i]+((double)b->weights[i]-a->weights[i])*alpha);valid[i]=1;
  }
 }
 *out=p;return 0;
fail:ssx3_menu_scene_pose_release(&p);return e;
}
int ssx3_menu_pose_sample_create(const struct ssx3_menu_physics_pose *a,const struct ssx3_menu_physics_pose *b,float alpha,struct ssx3_menu_pose_snapshot **out)
{return sample_pose(a,b,alpha,0,out);}
int ssx3_menu_pose_return_create(const struct ssx3_menu_physics_pose *a,const struct ssx3_menu_physics_pose *b,float alpha,struct ssx3_menu_pose_snapshot **out)
{
 if(!(alpha>0&&alpha<1))return EINVAL;
 return sample_pose(a,b,alpha,1,out);
}
