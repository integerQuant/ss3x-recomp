#include "player/effects/effect_vectors.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
void ssx3_player_effect_vectors_reset(struct ssx3_player_effect_vectors *v)
{
 v->accumulated[0]=v->accumulated[1]=v->accumulated[2]=0.0f;
 v->count=0;v->first_enabled=0;v->second_enabled=0;
}
void ssx3_player_effect_vectors_accumulate(struct ssx3_player_effect_vectors *v,const float a[3])
{
 for(unsigned i=0;i<3;i++)v->accumulated[i]=ssx3_native_original_add_f32(a[i],v->accumulated[i]);
}
int ssx3_player_effect_vectors_append(struct ssx3_player_effect_vectors *v,const float vector[4],const float size[3])
{
 if(!v||!vector||!size)return EINVAL;
 if((uint32_t)v->count>=5u)return ERANGE;
 int32_t i=v->count;
 memcpy(v->sizes[i],size,3*sizeof(float));
 memcpy(v->vectors[i],vector,4*sizeof(float));
 v->count=i+1;return 0;
}
void ssx3_player_effect_vectors_set_first(struct ssx3_player_effect_vectors *v,uint8_t value)
{v->first_enabled=value;}
void ssx3_player_effect_vectors_set_second(struct ssx3_player_effect_vectors *v,uint8_t value)
{v->second_enabled=value;}
