#include "physics/control/control.h"
#include "player/state/owner.h"
#include "player/state/process.h"
#include "player/state/service_scale.h"
#include "physics/world/surface_properties.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>

static int less(float a,float b)
{return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_LESS;}
static int greater(float a,float b)
{return ssx3_native_original_compare_f32(a,b)==SSX3_NUM_GREATER;}
/*36707..36792: do not reassociate the four terms or narrow the retained
 * PC24 sums. Every weight, product row and final row has its own F32 store. */
static float row(const float t[3][4][2],unsigned material,unsigned boost,const float w[4])
{
 double x=ssx3_native_pc24_mul_pair_extended(w[3],t[material+1][boost][1]);
 double y=ssx3_native_pc24_mul_pair_extended(w[1],t[material+1][boost][0]);
 x=ssx3_native_pc24_add_registers(x,y);
 y=ssx3_native_pc24_mul_pair_extended(w[2],t[material][boost][1]);
 x=ssx3_native_pc24_add_registers(x,y);
 y=ssx3_native_pc24_mul_pair_extended(w[0],t[material][boost][0]);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(x,y));
}
int ssx3_player_control_speed_limit(struct ssx3_player *p,const struct ssx3_player_process *t,
 const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 const struct ssx3_surface_properties_cache *surfaces)
{
 if(!p||!t||!surfaces||!surfaces->rows)return EINVAL;
 int ground=p->physics.mode==0;
 if(ground&&(p->surface_material_index<0||p->surface_material_index>=SSX3_SURFACE_PROPERTY_COUNT))return ERANGE;
 double stat;int e=ssx3_player_service_speed(c,d,(unsigned)p->selection_index,p->speed_stat_override_adc,&stat);if(e)return e;
 stat=ssx3_native_pc24_add_memory_extended(stat,1.0f);
 float fraction=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(stat,1.0f));
 float material=ground?surfaces->rows[p->surface_material_index].parameter04:1.0f;
 unsigned positive=greater(material,0.0f);
 if(!positive)material=ssx3_native_original_add_f32(material,1.0f);
 float boost=p->camera_scalar_368;
 /*The original TEST AH,05 parity branches put unordered in tier3. */
 unsigned tier=less(boost,0.1f)?0:less(boost,0.4f)?1:less(boost,0.8f)?2:3;
 float lean=ground?p->channels[SSX3_PLAYER_CAMERA_290].current:1.0f;
 float inverse_lean=ssx3_native_original_sub_f32(1.0f,lean);
 float inverse_material=ssx3_native_original_sub_f32(1.0f,material);
 float weights[4]={ssx3_native_original_mul_f32(inverse_material,inverse_lean),
  ssx3_native_original_mul_f32(inverse_lean,material),
  ssx3_native_original_mul_f32(inverse_material,lean),ssx3_native_original_mul_f32(lean,material)};
 float first=row(t->speed_table[0],positive,tier,weights);
 float second=row(t->speed_table[1],positive,tier,weights);
 if(p->physics.mode==1){p->speed_limit_350=0x1.a0aaacp+11f;return 0;}
 p->reset.value_600=0;
 double x=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,fraction),first);
 double y=ssx3_native_pc24_mul_pair_extended(second,fraction);
 x=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_registers(x,y),0x1.bc71c8p+4f);
 float target=ssx3_native_pc24_store_extended(x);
 if(p->current_stance!=p->spawn_stance&&!greater(boost,0.0f))target=ssx3_native_original_mul_f32(target,0.98f);
 float keep=less(target,p->speed_limit_350)?0.97f:0.9f;
 x=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,keep),target);
 y=ssx3_native_pc24_mul_pair_extended(keep,p->speed_limit_350);
 p->speed_limit_350=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(x,y));
 if(p->effect_mode_360>10&&greater(boost,0.0f)&&!greater(p->speed_limit_350,p->effect_scalar_378))
  p->speed_limit_350=p->effect_scalar_378; /*Source MAX, including unordered selection, not a cap. */
 return 0;
}
