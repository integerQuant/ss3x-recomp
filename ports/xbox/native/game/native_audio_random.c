#include "native_audio_random.h"

/* 195470 uses the same six seed constants as 2029A0. The separate object is
 * essential: 190C9D supplies the live audio configuration's seed. */
void ssx3_audio_random_seed(struct ssx3_audio_random *r,uint32_t seed)
{ssx3_game_random_seed(&r->state,seed);}

/* 1954D0 and 2029E0 have the same six-word unsigned sequence. */
uint32_t ssx3_audio_random_next(struct ssx3_audio_random *r)
{return ssx3_game_random_next(&r->state);}

/* 1971D0 always advances RNG, including width zero; the product fits in a
 * signed 32-bit integer after the source clamp. SAR rounds toward -infinity. */
int32_t ssx3_audio_random_signed_range(struct ssx3_audio_random *r,int32_t width)
{
 if(width<0)width=0;else if(width>65536)width=65536;
 int32_t x=(int32_t)(ssx3_audio_random_next(r)&0x7fffu)-0x4000;
 int32_t product=x*width;
 if(product>=0)return product/16384;
 return -(int32_t)(((uint32_t)(-(int64_t)product)+16383u)/16384u);
}
