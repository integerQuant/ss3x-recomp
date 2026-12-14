#include "grid/class4/owner.h"
#include "grid/objects/object.h"
#include "physics/ground/ground_contact.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>
int ssx3_grid_class4_contact_scaled(struct ssx3_grid_class4_actor *a,
 const struct ssx3_player_ground_contact *contact,const float impulse[4],float factor)
{
 if(!a||!a->object||!a->object->model||!a->render||!contact||!impulse)return EINVAL;
 int32_t part=contact->material_part;if(part<0)return 0;
 if((size_t)part>=a->part_count)return ERANGE;
 if(!a->object->model->model.parts[part].secondary)return 0;
 float matrix[16];int e=ssx3_grid_class4_part_transform(a,part,matrix);if(e)return e;
 __m128 f=_mm_loadu_ps(impulse),sum=_mm_mul_ps(f,f);
 sum=_mm_add_ps(sum,_mm_shuffle_ps(sum,sum,0xb1));
 sum=_mm_add_ps(sum,_mm_shuffle_ps(sum,sum,0x4e));
 float length=_mm_cvtss_f32(_mm_sqrt_ps(sum));
 if(ssx3_native_original_compare_f32(length,100.0f)!=SSX3_NUM_GREATER)return 0;
 if(factor!=1.0f)f=_mm_mul_ps(f,_mm_set1_ps(factor));
 __m128 relative=_mm_sub_ps(_mm_loadu_ps(contact->point),_mm_loadu_ps(matrix+12));
 __m128 zero=_mm_loadu_ps(a->render->zero_vector);
 if(ssx3_native_original_compare_f32(a->scale_54,0.0f)==SSX3_NUM_LESS)relative=_mm_sub_ps(zero,relative);
 if(a->mask_78&(1u<<((unsigned)part&31u)))relative=_mm_sub_ps(zero,relative);
 const float *axis=a->render->unit_axes[1];
 __m128 direction=_mm_mul_ps(_mm_loadu_ps(matrix),_mm_set1_ps(axis[0]));
 direction=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(matrix+4),_mm_set1_ps(axis[1])),direction);
 direction=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(matrix+8),_mm_set1_ps(axis[2])),direction);
 direction=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(matrix+12),_mm_set1_ps(axis[3])),direction);
 __m128 rotated=_mm_shuffle_ps(f,f,0xc9),r2=_mm_shuffle_ps(relative,relative,0xd2);
 __m128 cross=_mm_sub_ps(_mm_shuffle_ps(_mm_mul_ps(relative,rotated),_mm_mul_ps(relative,rotated),0xc9),_mm_mul_ps(rotated,r2));
 sum=_mm_mul_ps(direction,cross);sum=_mm_add_ps(sum,_mm_shuffle_ps(sum,sum,0xb1));
 sum=_mm_add_ps(sum,_mm_shuffle_ps(sum,sum,0x4e));
 a->force_4c=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(_mm_cvtss_f32(sum)),a->force_4c);
 return 0;
}

int ssx3_grid_class4_contact(struct ssx3_grid_class4_actor *a,const struct ssx3_player_ground_contact *c,const float v[4])
{return ssx3_grid_class4_contact_scaled(a,c,v,1.0f);}
