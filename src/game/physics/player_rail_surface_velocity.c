#include "physics/player_rail_surface_velocity.h"
#include "physics/player_rail_owner.h"
#include "physics/player_ground_contact.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>
int ssx3_player_rail_surface_velocity(const struct ssx3_player_rail *r,struct ssx3_player_ground_contact *c)
{
 if(!r||!c||!r->nodes)return EINVAL;
 if(c->segment<0)return 0;
 size_t i=(size_t)c->segment;
 if(r->source_class==SSX3_PLAYER_FLOAT_RAIL){
  if(i+1>=r->count)return ERANGE;
  __m128 v=_mm_loadu_ps(c->auxiliary0);
  v=_mm_add_ps(v,_mm_mul_ps(_mm_loadu_ps(r->nodes[i].other_vectors[1]),_mm_set1_ps(c->route_parameter)));
  float inverse=ssx3_native_original_sub_f32(1.0f,c->route_parameter);
  v=_mm_add_ps(v,_mm_mul_ps(_mm_loadu_ps(r->nodes[i+1].other_vectors[1]),_mm_set1_ps(inverse)));
  _mm_storeu_ps(c->auxiliary0,v);return 0;
 }
 if(r->source_class!=SSX3_PLAYER_SPRING_RAIL||i>=r->count)return ERANGE;
 __m128 point=_mm_loadu_ps(c->point),v=_mm_loadu_ps(c->auxiliary0);
 for(size_t j=0;j<=i;j++){
  __m128 lever=_mm_sub_ps(point,_mm_loadu_ps(r->nodes[j].position));
  __m128 omega=_mm_shuffle_ps(_mm_loadu_ps(r->nodes[j].other_vectors[2]),_mm_loadu_ps(r->nodes[j].other_vectors[2]),0xc9);
  __m128 a=_mm_mul_ps(lever,omega);a=_mm_shuffle_ps(a,a,0xc9);
  __m128 b=_mm_mul_ps(omega,_mm_shuffle_ps(lever,lever,0xd2));
  v=_mm_add_ps(v,_mm_sub_ps(a,b));
 }
 _mm_storeu_ps(c->auxiliary0,v);return 0;
}
