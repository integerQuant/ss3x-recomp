#include "physics/world/world_contact.h"
#include "grid/objects/object.h"
#include "rendering/renderer/grid_cache.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
static float absolute_bits(float x)
{
 uint32_t bits;memcpy(&bits,&x,sizeof bits);bits&=UINT32_C(0x7fffffff);
 memcpy(&x,&bits,sizeof x);return x;
}
int ssx3_world_contact_precedes(const struct ssx3_world_contact *a,const struct ssx3_world_contact *b)
{
 if(a->object) return !b->object||a->object->draw.lighting_subject.handle<b->object->draw.lighting_subject.handle;
 return !b->object&&a->patch->resource_key<b->patch->resource_key;
}
int ssx3_world_contact_select(const struct ssx3_world_contact *records,size_t count,
 float reference,struct ssx3_world_contact *out,int *hit)
{
 if(!out||!hit||(!records&&count)||count>128)return EINVAL;
 *hit=0;if(!count)return 0;
 size_t chosen=0;float best=absolute_bits(ssx3_native_original_sub_f32(records[0].distance,reference));
 for(size_t i=1;i<count;i++){
  float candidate=absolute_bits(ssx3_native_original_sub_f32(records[i].distance,reference));
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(candidate,best);
  if(order==SSX3_NUM_LESS||(ssx3_native_float_equal(candidate,best)&&ssx3_world_contact_precedes(&records[i],&records[chosen])))
   {chosen=i;best=candidate;}
 }
 *out=records[chosen];*hit=1;return 0;
}
