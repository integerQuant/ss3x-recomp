#include "physics/contacts/contact_force.h"
#include "player/state/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
static float negate(float f)
{uint32_t u;memcpy(&u,&f,4);u^=0x80000000u;memcpy(&f,&u,4);return f;}
int ssx3_player_contact_force(struct ssx3_player *p,float owner_4,float owner_8,
 float material_0,float material_1c,float normal_speed,float lateral_speed,float *force)
{
 if(!p||!force)return EINVAL;
 double result;
 enum ssx3_numeric_order o=ssx3_native_original_compare_f32(normal_speed,0.0f);
 if(o==SSX3_NUM_GREATER){
  result=ssx3_native_pc24_mul_pair_extended(material_0,-0x1.11105ep-5f);
  result=ssx3_native_pc24_mul_extended(result,normal_speed);
  float temporary=ssx3_native_pc24_store_extended(result);
  if(ssx3_native_original_compare_f32(lateral_speed,0.0f)==SSX3_NUM_GREATER){
   result=ssx3_native_pc24_mul_pair_extended(lateral_speed,material_1c);
   result=ssx3_native_pc24_subtract_reverse_memory(result,temporary);
   temporary=ssx3_native_pc24_store_extended(result);
  }
  *force=temporary;
 }else{
  float neg4=negate(owner_4);
  if(ssx3_native_original_compare_f32(neg4,normal_speed)==SSX3_NUM_LESS){
   result=ssx3_native_pc24_mul_pair_extended(normal_speed,material_0);
   result=ssx3_native_pc24_divide_memory(result,owner_4);
   result=-result;
  }else{
   float neg8=negate(owner_8);
   if(ssx3_native_original_compare_f32(normal_speed,neg8)!=SSX3_NUM_GREATER)normal_speed=neg8;
   result=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(normal_speed),owner_4);
   result=ssx3_native_pc24_add_registers(result,result);
   double denominator=ssx3_native_pc24_sub_extended(owner_8,owner_4);
   result=ssx3_native_pc24_divide_registers(result,denominator);
   result=ssx3_native_pc24_subtract_reverse_memory(result,1.0f);
   result=ssx3_native_pc24_mul_extended(result,material_0);
  }
  float temporary=ssx3_native_pc24_store_extended(result);
  result=ssx3_native_pc24_mul_pair_extended(lateral_speed,material_1c);
  result=ssx3_native_pc24_subtract_reverse_memory(result,temporary);
  *force=ssx3_native_pc24_store_extended(result);
 }
 result=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(normal_speed),owner_8);
 float impact=ssx3_native_pc24_store_extended(-result);
 p->ground_sound_pressure_728=ssx3_native_original_compare_f32(0.0f,impact)==SSX3_NUM_GREATER?0.0f:impact;
 return 0;
}
