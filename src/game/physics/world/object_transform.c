#include "physics/world/object_transform.h"
#include "grid/objects/object.h"
#include "rendering/renderer/matrix_math.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static void scaled(float dst[16],const float src[16],float scale)
{
 memcpy(dst,src,16*sizeof(float));
 __m128 f=_mm_set_ps(1.0f,scale,scale,scale);
 _mm_storeu_ps(dst+12,_mm_mul_ps(_mm_loadu_ps(dst+12),f));
}
int ssx3_player_object_part_transform_root(const struct ssx3_grid_object *o,int32_t part,const float root[16],float out[16])
{
 if(!o||!o->model||!root||!out)return EINVAL;
 if(part<0){memcpy(out,root,16*sizeof(float));return 0;}
 const struct ssx3_patch_model *m=&o->model->model;
 if(!m->parts||(size_t)part>=m->part_capacity||part>=m->part_count)return ERANGE;
 int32_t index=part;size_t remaining=m->part_capacity;
 if(!m->parts[index].transform)return ENODATA;
 scaled(out,m->parts[index].transform,o->draw.scale);
 while((index=m->parts[index].parent)!=-1){
  if(index<0||(size_t)index>=m->part_capacity||index>=m->part_count||!remaining--)return ERANGE;
  if(!m->parts[index].transform)return ENODATA;
  float parent[16];scaled(parent,m->parts[index].transform,o->draw.scale);
  ssx3_native_matrix_multiply(parent,out);memcpy(out,parent,sizeof parent);
 }
 float world[16];memcpy(world,root,sizeof world);
 ssx3_native_matrix_multiply(world,out);memcpy(out,world,sizeof world);return 0;
}
int ssx3_player_object_static_part_transform(const struct ssx3_grid_object *o,int32_t part,float out[16])
{return o?ssx3_player_object_part_transform_root(o,part,o->draw.lighting_subject.transform,out):EINVAL;}
