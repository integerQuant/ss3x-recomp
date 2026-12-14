#include "grid/effects/surface_effect.h"
#include "services/process/game_process_context.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
void ssx3_surface_effect_tuning_initialize(struct ssx3_surface_effect_tuning *t)
{if(t)*t=(struct ssx3_surface_effect_tuning){1,1,0,0.0f,1.0f,{0.15f,0.3f,0.45f},1.0f};}
_Static_assert(sizeof(struct ssx3_surface_effect_configuration)==0x58,"Source effect comparison width");
/* 1D7F70 independently reloads FILD frequency for each of six ratios. */
static int rate(const struct ssx3_native_game_process_context *p,float value,float *out)
{
 int32_t frequency;int e=ssx3_native_game_process_frequency(p,&frequency);if(e)return e;
 float f=ssx3_native_original_i32_f32(frequency);
 double q=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),f);
 *out=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(q,value));return 0;
}
int ssx3_surface_effect_configure(struct ssx3_surface_effect_configuration *out,
 const struct ssx3_surface_effect_parameters *p,const struct ssx3_native_game_process_context *process)
{
 if(!out||!p||!process)return EINVAL;
 out->flags[0]=p->flag0!=0;out->flags[1]=p->flag1!=0;out->flags[2]=p->flag2!=0;out->flags[3]=p->flag3!=0;
 memcpy(out->vector0,p->vector0,sizeof out->vector0);memcpy(out->vector1,p->vector1,sizeof out->vector1);out->scalar=p->scalar;
 int e=rate(process,p->scroll0,&out->scroll[0]);if(e)return e;
 e=rate(process,p->scroll1,&out->scroll[1]);if(e)return e;
 const float rates[4]={p->rate0,p->rate1,p->rate2,p->rate3};
 const float lows[4]={p->low0,p->low1,p->low2,p->low3};
 const float highs[4]={p->high0,p->high1,p->high2,p->high3};
 for(unsigned i=0;i<4;i++){e=rate(process,rates[i],&out->rate[i]);if(e)return e;out->low[i]=lows[i];out->high[i]=highs[i];}
 return 0;
}
