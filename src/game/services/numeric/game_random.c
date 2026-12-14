#include "services/numeric/game_random.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>

/* 202980's authenticated default data equals the 2029A0 seed-zero result.
 * Startup and explicit reseeding address the same native process object. */
void ssx3_game_random_seed(struct ssx3_game_random *random,uint32_t seed)
{
 uint32_t value=seed+UINT32_C(0xf22d0e56);
 random->accumulator=value;
 value-=UINT32_C(0x69fbe76d);random->sum1=value;
 value+=UINT32_C(0x3df3b646);random->sum2=value;
 value+=UINT32_C(0x40dde76d);random->sum3=value;
 value-=UINT32_C(0x68cd851f);random->sum4=value;
 value+=UINT32_C(0xd1a9fbe7);random->counter=value;
}

/* 2029E0: retain each original unsigned comparison, including comparison
 * against the unincremented summand after an add of summand+carry. Replacing
 * these with generic wide-integer carry propagation changes edge cases. */
uint32_t ssx3_game_random_next(struct ssx3_game_random *random)
{
 uint32_t value=random->sum4+random->counter;
 uint32_t carry=value<random->counter || value<random->sum4;
 random->sum4=value;
 value+=random->sum3+carry;carry=value<random->sum3;
 random->sum3=value;
 value+=random->sum2+carry;carry=value<random->sum2;
 random->sum2=value;
 value+=random->sum1+carry;carry=value<random->sum1;
 random->sum1=value;
 random->accumulator+=value+carry;
 if (!++random->counter && !++random->sum4 && !++random->sum3 &&
     !++random->sum2 && !++random->sum1) ++random->accumulator;
 return random->accumulator;
}
double ssx3_game_random_range(struct ssx3_game_random *random,float lower,float upper)
{
 uint32_t bits=(ssx3_game_random_next(random)&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
 float sampled;memcpy(&sampled,&bits,sizeof sampled);
 double width=ssx3_native_pc24_sub_extended(upper,lower);
 double fraction=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(sampled),1.0f);
 return ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_registers(width,fraction),lower);
}
