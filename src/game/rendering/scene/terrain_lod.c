#include "rendering/scene/terrain_lod.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>

int ssx3_terrain_lod_init(struct ssx3_terrain_lod *out,float near,enum ssx3_host_terrain_detail detail)
{
 if(!out||(unsigned)detail>=SSX3_HOST_TERRAIN_COUNT)return 0;
 float far=ssx3_native_original_add_f32(near,1.0f);
 float near_square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(near,near),ssx3_native_pc24_mul_pair_extended(near,near)));
 float far_square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(far,far),ssx3_native_pc24_mul_pair_extended(far,far)));
 double numerator=ssx3_native_pc24_sub_extended(1.0f,2.0f),denominator=ssx3_native_pc24_sub_extended(far_square,near_square);
 float slope=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(numerator,denominator));
 double product=ssx3_native_pc24_mul_pair_extended(slope,near_square);
 float offset=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(product,2.0f));
 out->slope=slope;out->offset=offset;out->detail_slope=slope;out->detail_offset=offset;out->detail=detail;
 if(detail==SSX3_HOST_TERRAIN_LOW||detail==SSX3_HOST_TERRAIN_HIGH){
  float detail_near=ssx3_native_original_mul_f32(near,detail==SSX3_HOST_TERRAIN_LOW?0.5f:1.5f);
  float detail_far=ssx3_native_original_add_f32(detail_near,1.0f);
  float detail_near_square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(detail_near,detail_near),ssx3_native_pc24_mul_pair_extended(detail_near,detail_near)));
  float detail_far_square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(detail_far,detail_far),ssx3_native_pc24_mul_pair_extended(detail_far,detail_far)));
  double detail_denominator=ssx3_native_pc24_sub_extended(detail_far_square,detail_near_square);
  out->detail_slope=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(numerator,detail_denominator));
  double detail_product=ssx3_native_pc24_mul_pair_extended(out->detail_slope,detail_near_square);
  out->detail_offset=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(detail_product,2.0f));
 }
 return 1;
}
static uint32_t terrain_mask(const float detail[12],const float origin[4],float slope,float offset,float *fade_out)
{
 __m128 p[4],o=_mm_loadu_ps(origin);
 for(unsigned i=0;i<4;i++){
  float point[4]={detail[3*i],detail[3*i+1],detail[3*i+2],1.0f};
  p[i]=_mm_sub_ps(_mm_loadu_ps(point),o);p[i]=_mm_mul_ps(p[i],p[i]);
 }
 __m128 a=p[0],b=p[1],c=p[2],d=p[3],e=a,f=c;
 a=_mm_shuffle_ps(a,b,0x44);c=_mm_shuffle_ps(c,d,0x44);
 e=_mm_shuffle_ps(e,b,0x66);f=_mm_shuffle_ps(f,d,0x66);
 __m128 q=e;a=_mm_shuffle_ps(a,c,0x88);q=_mm_shuffle_ps(q,c,0xdd);e=_mm_shuffle_ps(e,f,0x88);
 a=_mm_add_ps(a,q);a=_mm_add_ps(a,e);b=_mm_shuffle_ps(a,a,0x8d);a=_mm_add_ps(a,b);
 a=_mm_mul_ps(a,_mm_set1_ps(slope));a=_mm_add_ps(a,_mm_set1_ps(offset));
 a=_mm_min_ps(a,_mm_set1_ps(2.0f));a=_mm_max_ps(a,_mm_set1_ps(1.0f));
 *fade_out=_mm_cvtss_f32(b);
 float v[4];_mm_storeu_ps(v,a);static const unsigned order[4]={0,3,2,1};uint32_t mask=0;
 for(unsigned i=0;i<4;i++)mask|=(uint32_t)(uint8_t)((uint32_t)ssx3_float_to_game_int(v[order[i]])<<2)<<(8*i);
 return mask;
}
void ssx3_terrain_lod_select(const struct ssx3_terrain_lod *lod,const float detail[12],const float origin[4],uint32_t *geometry_mask,uint32_t *original_mask,float *original_fade)
{
 *original_mask=terrain_mask(detail,origin,lod->slope,lod->offset,original_fade);
 *geometry_mask=*original_mask;
 if(lod->detail==SSX3_HOST_TERRAIN_MAXIMUM)*geometry_mask=UINT32_C(0x08080808);
 else if(lod->detail!=SSX3_HOST_TERRAIN_ORIGINAL){float ignored;*geometry_mask=terrain_mask(detail,origin,lod->detail_slope,lod->detail_offset,&ignored);}
}
