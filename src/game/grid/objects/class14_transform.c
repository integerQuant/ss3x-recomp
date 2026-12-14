#include "grid/objects/class14_transform.h"
#include "grid/objects/class14_motion.h"
#include "grid/class4/motion.h"
#include "grid/objects/object.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_grid_class14_compose(const struct ssx3_grid_object *o,const struct ssx3_grid_class14_motion *m,
 const float root[16],float (*parts)[16],size_t count)
{
 if(!o||!o->model||!m||!root||(!parts&&count))return EINVAL;
 const struct ssx3_patch_model *model=&o->model->model;
 if(model->part_count<0||count!=(size_t)model->part_count||count>model->part_capacity||(!model->parts&&count))return EINVAL;
 float pos[4]={0,0,ssx3_native_original_sub_f32(m->position_4c,root[14]),0};
 float angle[3]={m->angle_50,m->angle_60,0},local_root[16],moving_root[16];
 int e=ssx3_grid_class4_rigid_pose(pos,angle,local_root);if(e)return e;
 memcpy(moving_root,root,sizeof moving_root);ssx3_native_matrix_multiply(moving_root,local_root);
 __m128 scale=_mm_set_ps(1.0f,o->draw.scale,o->draw.scale,o->draw.scale);
 for(size_t i=0;i<count;i++){
  const struct ssx3_patch_model_part *p=&model->parts[i];if(!p->transform)return ENODATA;
  float local[16];memcpy(local,p->transform,sizeof local);_mm_storeu_ps(local+12,_mm_mul_ps(_mm_loadu_ps(local+12),scale));
  const float *parent;if(p->parent<0)parent=moving_root;else {if((size_t)p->parent>=i)return ERANGE;parent=parts[p->parent];}
  memcpy(parts[i],parent,sizeof local);ssx3_native_matrix_multiply(parts[i],local);
 }
 return 0;
}
