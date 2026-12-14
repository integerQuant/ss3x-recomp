#include "physics/player_rail_reaction.h"
#include "physics/player_rail_owner.h"
#include "physics/player_ground_probe.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float length4(__m128 v)
{
 v=_mm_mul_ps(v,v);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));return _mm_cvtss_f32(_mm_sqrt_ps(v));
}
static float divide(float a,float b)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(a),b));}
int ssx3_player_rail_contact_reaction_scaled(struct ssx3_player_rail *r,
 const struct ssx3_player_ground_contact *c,const float impulse[4],float factor)
{
 if(!r||!c||!impulse||!r->nodes)return EINVAL;
 if(c->segment<0)return 0;
 size_t i=(size_t)c->segment;if(i+1>=r->count)return ERANGE;
 __m128 force=_mm_loadu_ps(impulse);
 if(r->source_class==SSX3_PLAYER_FLOAT_RAIL){
  if(factor!=1.0f)force=_mm_mul_ps(force,_mm_set1_ps(factor));
  float first=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(1.0f,c->route_parameter));
  __m128 a=_mm_loadu_ps(r->nodes[i].other_vectors[0]);
  __m128 b=_mm_loadu_ps(r->nodes[i+1].other_vectors[0]);
  a=_mm_add_ps(a,_mm_mul_ps(force,_mm_set1_ps(first)));
  b=_mm_add_ps(b,_mm_mul_ps(force,_mm_set1_ps(c->route_parameter)));
  _mm_storeu_ps(r->nodes[i].other_vectors[0],a);
  _mm_storeu_ps(r->nodes[i+1].other_vectors[0],b);return 0;
 }
 if(r->source_class!=SSX3_PLAYER_SPRING_RAIL)return EINVAL;
 float magnitude=length4(force);
 if(ssx3_native_original_compare_f32(magnitude,200.0f)==SSX3_NUM_GREATER)
  force=_mm_mul_ps(force,_mm_set1_ps(divide(200.0f,magnitude)));
 if(factor!=1.0f)force=_mm_mul_ps(force,_mm_set1_ps(factor));
 __m128 point=_mm_loadu_ps(c->point),origin=_mm_loadu_ps(r->nodes[0].position);
 __m128 offset=_mm_sub_ps(point,origin),rotated=_mm_shuffle_ps(offset,offset,0xc9);
 __m128 cross=_mm_mul_ps(force,rotated);
 cross=_mm_shuffle_ps(cross,cross,0xc9);
 cross=_mm_sub_ps(cross,_mm_mul_ps(rotated,_mm_shuffle_ps(force,force,0xd2)));
 float dist=length4(offset),gain;memcpy(&gain,&r->control_words[2],4);
 for(size_t j=0;j<=i;j++){
  __m128 relative=j<i?_mm_loadu_ps(r->nodes[j].other_vectors[0]):
   _mm_sub_ps(point,_mm_loadu_ps(r->nodes[j].position));
  float fraction=divide(length4(relative),dist);
  __m128 increment=_mm_mul_ps(cross,_mm_set1_ps(fraction));
  increment=_mm_mul_ps(increment,_mm_set1_ps(gain));
  __m128 old=_mm_loadu_ps(r->nodes[j].other_vectors[3]);
  _mm_storeu_ps(r->nodes[j].other_vectors[3],_mm_add_ps(old,increment));
 }
 return 0;
}

int ssx3_player_rail_contact_reaction(struct ssx3_player_rail *r,const struct ssx3_player_ground_contact *c,const float v[4])
{return ssx3_player_rail_contact_reaction_scaled(r,c,v,1.0f);}
