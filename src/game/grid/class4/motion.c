#include "grid/class4/motion.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/matrix_math.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_grid_class4_motion_bind(struct ssx3_grid_class4_motion *m,const struct ssx3_patch_motion_secondary *s)
{
 if(!m||!s||m->secondary)return EINVAL;
 unsigned channels=0;for(unsigned i=0;i<16;i++)if(s->flags&(1u<<i))++channels;
 if(channels>s->curve_count||(channels&&!s->curves))return ENODATA;
 for(unsigned i=0;i<channels;i++)if(!s->curves[i].count||!s->curves[i].knots)return ENODATA;
 memset(m,0,sizeof *m);m->secondary=s;memcpy(m->values,s->defaults,sizeof s->defaults);return 0;
}
static int interval(float time,const struct ssx3_patch_motion_knot *k)
{
 enum ssx3_numeric_order start=ssx3_native_original_compare_f32(time,k->values[4]);
 enum ssx3_numeric_order end=ssx3_native_original_compare_f32(time,k->values[5]);
 return (start==SSX3_NUM_EQUAL||start==SSX3_NUM_GREATER)&&end==SSX3_NUM_LESS;
}
static int knot_at(struct ssx3_grid_class4_motion *m,size_t channel,float time,const struct ssx3_patch_motion_knot **out)
{
 const struct ssx3_patch_motion_secondary *s=m->secondary;
 if(channel>=s->curve_count||!s->curves||!s->curves[channel].count||!s->curves[channel].knots)return EINVAL;
 const struct ssx3_patch_motion_curve *curve=&s->curves[channel];uint32_t index=m->cursor[channel];
 if(index>=curve->count)return EINVAL;
 const struct ssx3_patch_motion_knot *k=&curve->knots[index];
 if(!interval(time,k)){
  ++index;
  if(index<curve->count&&interval(time,&curve->knots[index]))k=&curve->knots[index];
  else {
   index=0;k=&curve->knots[0];
   while((size_t)index+1<curve->count){
    if(ssx3_native_original_compare_f32(time,k->values[5])==SSX3_NUM_LESS)break;
    k=&curve->knots[++index];
   }
  }
  m->cursor[channel]=index;
 }
 *out=k;return 0;
}
int ssx3_grid_class4_motion_sample(struct ssx3_grid_class4_motion *m,float time)
{
 if(!m||!m->secondary)return EINVAL;
 const struct ssx3_patch_motion_secondary *s=m->secondary;size_t channel=0;
 for(unsigned i=0;i<16;i++)if(s->flags&(1u<<i)){
  const struct ssx3_patch_motion_knot *k;int e=knot_at(m,channel,time,&k);if(e)return e;
  double t=ssx3_native_pc24_load_extended(time);
  double value=ssx3_native_pc24_mul_registers(t,ssx3_native_pc24_load_extended(k->values[0]));
  value=ssx3_native_pc24_add_memory_extended(value,k->values[1]);
  value=ssx3_native_pc24_mul_registers(value,t);
  value=ssx3_native_pc24_add_memory_extended(value,k->values[2]);
  value=ssx3_native_pc24_mul_registers(value,t);
  value=ssx3_native_pc24_add_memory_extended(value,k->values[3]);
  m->values[i]=ssx3_native_pc24_store_extended(value);++channel;
 }
 return 0;
}
int ssx3_grid_class4_motion_rates(struct ssx3_grid_class4_motion *m,float time,float linear[4],float angular[4])
{
 if(!m||!m->secondary||!linear||!angular)return EINVAL;
 float result[16]={0};size_t channel=0;
 for(unsigned i=0;i<16;i++)if(m->secondary->flags&(1u<<i)){
  const struct ssx3_patch_motion_knot *k;int e=knot_at(m,channel,time,&k);if(e)return e;
  double t=ssx3_native_pc24_load_extended(time);
  double first=ssx3_native_pc24_mul_registers(t,ssx3_native_pc24_load_extended(k->values[0]));
  first=ssx3_native_pc24_mul_registers(first,t);
  first=ssx3_native_pc24_mul_registers(first,ssx3_native_pc24_load_extended(3.0f));
  double second=ssx3_native_pc24_mul_registers(t,ssx3_native_pc24_load_extended(k->values[1]));
  second=ssx3_native_pc24_add_registers(second,second);
  first=ssx3_native_pc24_add_registers(first,second);
  result[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(first,k->values[2]));++channel;
 }
 linear[0]=result[0];linear[1]=result[1];linear[2]=result[2];linear[3]=0;
 angular[0]=-result[3];angular[1]=-result[4];angular[2]=-result[5];angular[3]=0;
 return 0;
}
int ssx3_grid_class4_rigid_pose(const float position[4],const float angles[3],float matrix[16])
{
 if(!position||!angles||!matrix)return EINVAL;
 float c[3],s[3];
 for(unsigned i=0;i<3;i++)if(!ssx3_native_original_sincos_f32(angles[i],&c[i],&s[i]))return EDOM;
 float sc=ssx3_native_original_mul_f32(s[1],s[0]);
 float cs=ssx3_native_original_mul_f32(s[2],c[0]);
 memset(matrix,0,16*sizeof *matrix);
 matrix[0]=ssx3_native_original_mul_f32(c[2],c[1]);
 matrix[1]=-ssx3_native_original_mul_f32(s[2],c[1]);
 matrix[2]=s[1];
 matrix[4]=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(c[2],sc),cs);
 matrix[5]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(
  ssx3_native_pc24_mul_pair_extended(c[2],c[0]),ssx3_native_pc24_mul_pair_extended(s[2],sc)));
 matrix[6]=-ssx3_native_original_mul_f32(c[1],s[0]);
 double term=ssx3_native_pc24_mul_pair_extended(c[2],s[1]);
 term=ssx3_native_pc24_mul_registers(term,ssx3_native_pc24_load_extended(c[0]));
 matrix[8]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(ssx3_native_pc24_mul_pair_extended(s[2],s[0]),term));
 matrix[9]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(
  ssx3_native_pc24_mul_pair_extended(c[2],s[0]),ssx3_native_pc24_mul_pair_extended(s[1],cs)));
 matrix[10]=ssx3_native_original_mul_f32(c[1],c[0]);
 memcpy(matrix+12,position,3*sizeof *matrix);matrix[15]=1.0f;return 0;
}
int ssx3_grid_class4_motion_pose(struct ssx3_grid_class4_motion *m,float time,float matrix[16])
{
 if(!m||!matrix)return EINVAL;
 int e=ssx3_grid_class4_motion_sample(m,time);if(e)return e;
 float angles[3];for(unsigned i=0;i<3;i++)angles[i]=ssx3_native_original_mul_f32(m->values[3+i],-0x1.1df46ap-6f);
 int result=ssx3_grid_class4_rigid_pose(m->values,angles,matrix);
 if(!result){memcpy(m->local_matrix,matrix,16*sizeof(float));m->local_ready=1;}
 return result;
}
int ssx3_grid_class4_compose_snapshot(const struct ssx3_patch_model *model,struct ssx3_grid_class4_motion *motions,
 float time,float object_scale,const float base[16],float (*parts)[16],size_t count,const float (*snapshot)[16])
{
 if(!model||!base||(!parts&&count)||(!motions&&count)||model->part_count<0||
    count!=(size_t)model->part_count||count>model->part_capacity||(!model->parts&&count))return EINVAL;
 for(size_t i=0;i<count;i++){
  const struct ssx3_patch_model_part *part=&model->parts[i];float local[16];
  if(part->secondary){
   if(motions[i].secondary!=part->secondary)return EINVAL;
   int e=ssx3_grid_class4_motion_pose(&motions[i],time,local);if(e)return e;
   if(snapshot&&part->secondary->curve_count){
    float combined[16];memcpy(combined,snapshot[i],sizeof combined);
    ssx3_native_matrix_multiply(combined,local);memcpy(local,combined,sizeof local);
    memcpy(motions[i].local_matrix,local,sizeof local);
   }
  }else {if(!part->transform)return EINVAL;memcpy(local,part->transform,sizeof local);}
  __m128 scale=_mm_set_ps(1.0f,object_scale,object_scale,object_scale);
  _mm_storeu_ps(local+12,_mm_mul_ps(_mm_loadu_ps(local+12),scale));
  if(part->parent==-1)memcpy(parts[i],base,16*sizeof(float));
  else {if(part->parent<0||(size_t)part->parent>=i)return EINVAL;memcpy(parts[i],parts[part->parent],16*sizeof(float));}
  ssx3_native_matrix_multiply(parts[i],local);
 }
 return 0;
}

int ssx3_grid_class4_compose(const struct ssx3_patch_model *model,struct ssx3_grid_class4_motion *motions,
 float time,float object_scale,const float base[16],float (*parts)[16],size_t count)
{return ssx3_grid_class4_compose_snapshot(model,motions,time,object_scale,base,parts,count,NULL);}
