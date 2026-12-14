#include "physics/player_rail_coefficients.h"
#include <xmmintrin.h>
#include <string.h>
#include <errno.h>
void ssx3_player_rail_process_initialize(struct ssx3_player_rail_process *p)
{
 static const float initial[16]={-.5f,1,-.5f,0, 1.5f,-2.5f,0,1, -1.5f,2,.5f,0, .5f,-.5f,0,0};
 memcpy(p->basis,initial,sizeof initial);
}
static __m128 transform(const float basis[16],float a,float b,float c,float d)
{
 __m128 r=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(basis+4),_mm_set1_ps(b)),
                      _mm_mul_ps(_mm_loadu_ps(basis),_mm_set1_ps(a)));
 r=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(basis+8),_mm_set1_ps(c)),r);
 return _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(basis+12),_mm_set1_ps(d)),r);
}
void ssx3_player_rail_coefficients(const float basis[16],const float a[4],const float b[4],
 const float c[4],const float d[4],float out[16])
{
 __m128 x=transform(basis,a[0],b[0],c[0],d[0]);
 __m128 y=transform(basis,a[1],b[1],c[1],d[1]);
 __m128 z=transform(basis,a[2],b[2],c[2],d[2]);
 __m128 w=_mm_set_ps(1,0,0,0);
 _MM_TRANSPOSE4_PS(x,y,z,w);
 _mm_storeu_ps(out,x);_mm_storeu_ps(out+4,y);_mm_storeu_ps(out+8,z);_mm_storeu_ps(out+12,w);
}

int ssx3_player_rail_build_curves(const struct ssx3_player_rail_process *p,
 const float (*positions)[4],size_t count,float (*curves)[16])
{
 if(!p||!positions||!curves)return EINVAL;
 if(count<3)return ENODATA;
 for(size_t i=0;i<count-1;i++)
  ssx3_player_rail_coefficients(p->basis,positions[i?i-1:0],positions[i],
   positions[i+1],positions[i+2<count?i+2:count-1],curves[i]);
 return 0;
}
