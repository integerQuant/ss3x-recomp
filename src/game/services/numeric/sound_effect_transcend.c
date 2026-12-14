#include "audio/effects/sound_effect_convert_internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <fenv.h>
#include <float.h>
#include <stdint.h>
#include <string.h>

#if !defined(__x86_64__) || LDBL_MANT_DIG != 64
#error Native sound transcendental requires the x64 extended result format
#endif

static int fractional_power_pc24(double fraction,double *out)
{
 /* F2XM1 itself is precision-control independent. Capture its actual F80
  * result before the source FADD 1; compute that addition as an exact
  * unsigned integer rational so midpoint ties cannot double-round. */
 long double term;
 __asm__ volatile("fldl %1; f2xm1; fstpt %0"
  : "=m"(term) : "m"(fraction) : "st");
 unsigned char raw[sizeof term];memcpy(raw,&term,sizeof raw);
 uint64_t significand;uint16_t se;
 memcpy(&significand,raw,sizeof significand);memcpy(&se,raw+8,sizeof se);
 unsigned exponent=se&0x7fffu;int negative=se>>15;
 if(!exponent&&!significand){*out=1.0;return 0;}
 if(exponent==0x7fffu)return ENOTSUP;
 int unbiased=(int)exponent-16383;
 if(!exponent||unbiased< -64){
  if(feraiseexcept(FE_INEXACT))return EIO;
  *out=1.0;return 0;
 }
 if(unbiased> -2)return ENOTSUP; /* FRNDINT gives a fraction in [-.5,.5]. */
 unsigned shift=(unsigned)(63-unbiased);
 if(shift>=128)return ENOTSUP;
 __uint128_t one=(__uint128_t)1<<shift;
 __uint128_t exact=negative?one-significand:one+significand;
 uint64_t high=(uint64_t)(exact>>64),low=(uint64_t)exact;
 unsigned msb=high?127u-(unsigned)__builtin_clzll(high):63u-(unsigned)__builtin_clzll(low);
 unsigned drop=msb-23u;
 __uint128_t q=exact>>drop;
 __uint128_t remainder=exact- (q<<drop);
 __uint128_t half=(__uint128_t)1<<(drop-1u);
 if(remainder>half||(remainder==half&&(q&1)))++q;
 int result_exponent=(int)msb-(int)shift;
 if(q==((__uint128_t)1<<24)){q>>=1;++result_exponent;}
 uint32_t bits=((uint32_t)(result_exponent+127)<<23)|((uint32_t)q&0x7fffffu);
 float rounded;memcpy(&rounded,&bits,sizeof rounded);
 if(remainder&&feraiseexcept(FE_INEXACT))return EIO;
 *out=(double)rounded;return 0;
}

/* Shared exact source sequence after 25C12A's initial F32 store, and after
 * 25C0E8's direct argument load. */
static int power10_stored(float scaled,float *out)
{
 const uint32_t log2_ten_bits=0x40549a78u;float log2_ten;memcpy(&log2_ten,&log2_ten_bits,4);
 double exponent=ssx3_native_pc24_mul_pair_extended(log2_ten,scaled);
 float integral;
 /* Real FRNDINT and its actual F32 store; no saved guest state or FP window. */
 __asm__ volatile("fldl %1; frndint; fstps %0" : "=m"(integral) : "m"(exponent) : "st");
 if(!(integral>=-125.0f&&integral<=125.0f))return ENOTSUP;
 int k=(int)integral;
 double repeated=ssx3_native_pc24_mul_pair_extended(log2_ten,scaled);
 double fraction=ssx3_native_pc24_sub_memory_extended(repeated,integral);
 double power;int error=fractional_power_pc24(fraction,&power);if(error)return error;
 uint64_t scale_bits=(uint64_t)(k+1023)<<52;double scale;memcpy(&scale,&scale_bits,sizeof scale);
 *out=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_registers(power,scale));
 return 0;
}

int ssx3_sound_effect_integer_gain(int32_t input,float *out)
{
 if(!out)return EINVAL;
 /* FILD is exact. Restrict this first native admission to values for which
  * integer-by-F32 multiplication is exact in F64 before the PC24 round. */
 if(input< -100000||input>100000)return ENOTSUP;
 const uint32_t scalar_bits=0x3a03126fu;float scalar;memcpy(&scalar,&scalar_bits,4);
 float scaled=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended((double)input,scalar));
 return power10_stored(scaled,out);
}

int ssx3_sound_effect_real_gain(float input,float *out)
{if(!out)return EINVAL;return power10_stored(input,out);}

static void extended_bits(long double value,uint64_t *significand,uint16_t *sign_exponent)
{
 unsigned char raw[sizeof value];memcpy(raw,&value,sizeof raw);
 memcpy(significand,raw,sizeof *significand);memcpy(sign_exponent,raw+8,sizeof *sign_exponent);
}
/* Exact F80 significand product followed by one source PC24 rounding. */
static int rounded_multiply(long double a,long double b,double *out)
{
 uint64_t sa,sb;uint16_t ea,eb;extended_bits(a,&sa,&ea);extended_bits(b,&sb,&eb);
 unsigned xa=ea&0x7fffu,xb=eb&0x7fffu;uint64_t sign=(uint64_t)((ea^eb)>>15)<<63;
 if((!xa&&!sa)||(!xb&&!sb)){memcpy(out,&sign,sizeof sign);return 0;}
 if(!xa||!xb||xa==0x7fffu||xb==0x7fffu)return ENOTSUP;
 __uint128_t product=(__uint128_t)sa*sb;
 uint64_t high=(uint64_t)(product>>64),low=(uint64_t)product;
 unsigned msb=high?127u-(unsigned)__builtin_clzll(high):63u-(unsigned)__builtin_clzll(low);
 unsigned drop=msb-23u;__uint128_t q=product>>drop;
 __uint128_t remainder=product-(q<<drop),half=(__uint128_t)1<<(drop-1u);
 if(remainder>half||(remainder==half&&(q&1)))++q;
 int exponent=(int)msb+(int)xa+(int)xb-2*(16383+63);
 if(q==((__uint128_t)1<<24)){q>>=1;++exponent;}
 if(exponent< -1022||exponent>1023)return ENOTSUP;
 uint64_t bits=sign|((uint64_t)(exponent+1023)<<52)|((uint64_t)((uint32_t)q&0x7fffffu)<<29);
 if(remainder&&feraiseexcept(FE_INEXACT))return EIO;
 memcpy(out,&bits,sizeof bits);return 0;
}
/* Exact 1 - FCOS result, without first narrowing the real F80 cosine. */
static int one_minus_extended(long double input,double *out)
{
 uint64_t sig;uint16_t se;extended_bits(input,&sig,&se);
 unsigned e=se&0x7fffu;int negative=se>>15;
 if(!e&&!sig){*out=1.0;return 0;}
 if(e==0x7fffu)return ENOTSUP;
 int unbiased=(int)e-16383;
 if(!e||unbiased< -64){if(feraiseexcept(FE_INEXACT))return EIO;*out=1.0;return 0;}
 if(unbiased>0)return ENOTSUP;
 unsigned shift=(unsigned)(63-unbiased);
 __uint128_t one=(__uint128_t)1<<shift;
 __uint128_t exact=negative?one+sig:one-sig;
 if(!exact){*out=0.0;return 0;}
 uint64_t high=(uint64_t)(exact>>64),low=(uint64_t)exact;
 unsigned msb=high?127u-(unsigned)__builtin_clzll(high):63u-(unsigned)__builtin_clzll(low);
 unsigned drop=msb>23u?msb-23u:0;__uint128_t q=drop?exact>>drop:exact<<(23u-msb);
 __uint128_t remainder=drop?exact-(q<<drop):0;
 if(drop){__uint128_t half=(__uint128_t)1<<(drop-1u);if(remainder>half||(remainder==half&&(q&1)))++q;}
 int exponent=(int)msb-(int)shift;
 if(q==((__uint128_t)1<<24)){q>>=1;++exponent;}
 if(exponent< -1022||exponent>1023)return ENOTSUP;
 uint64_t bits=((uint64_t)(exponent+1023)<<52)|((uint64_t)((uint32_t)q&0x7fffffu)<<29);
 if(remainder&&feraiseexcept(FE_INEXACT))return EIO;
 memcpy(out,&bits,sizeof bits);return 0;
}

int ssx3_sound_effect_filter(int32_t gain,int32_t high_gain,float frequency,float rate,float *alpha,float *output)
{
 if(!alpha||!output)return EINVAL;
 /* The real caller admits finite device frequency and a positive rate. */
 if(!(frequency>=0.0f&&frequency<=96000.0f&&rate>0.0f&&rate<=192000.0f))return ENOTSUP;
 const uint32_t two_pi_bits=0x40c90fdbu;float two_pi;memcpy(&two_pi,&two_pi_bits,4);
 double angle=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(frequency),rate);
 angle=ssx3_native_pc24_mul_extended(angle,two_pi);
 if(gain<=-10000){*alpha=0.0f;*output=0.0f;return 0;}
 if(!gain&&!high_gain){*alpha=0.0f;*output=1.0f;return 0;}
 if(!high_gain){*alpha=0.0f;float low;int error=ssx3_sound_effect_integer_gain(gain,&low);if(error)return error;*output=low;return 0;}
 float low,high;int error=ssx3_sound_effect_integer_gain(gain,&low);if(error)return error;
 uint32_t twice_bits=(uint32_t)high_gain*2u;int32_t twice;memcpy(&twice,&twice_bits,sizeof twice);
 error=ssx3_sound_effect_integer_gain(twice,&high);if(error)return error;
 long double cosine;unsigned short status;
 __asm__ volatile("fldl %2; fcos; fnstsw %%ax; fstpt %0" : "=m"(cosine),"=a"(status) : "m"(angle) : "st");
 if(status&0x400u)return ENOTSUP;
 double ch,t1,one_minus_c,term,c2,radical;
 if((error=rounded_multiply(cosine,(long double)high,&ch)))return error;
 t1=ssx3_native_pc24_subtract_reverse_memory(ch,1.0f);
 if((error=one_minus_extended(cosine,&one_minus_c)))return error;
 term=ssx3_native_pc24_mul_extended(one_minus_c,high);
 term=ssx3_native_pc24_add_registers(term,term);
 if((error=rounded_multiply(cosine,cosine,&c2)))return error;
 c2=ssx3_native_pc24_subtract_reverse_memory(c2,1.0f);
 c2=ssx3_native_pc24_mul_extended(c2,high);
 c2=ssx3_native_pc24_mul_extended(c2,high);
 radical=ssx3_native_pc24_sub_registers(term,c2);
 radical=ssx3_native_pc24_sqrt_extended(radical);
 double numerator=ssx3_native_pc24_sub_registers(t1,radical);
 double denominator=ssx3_native_pc24_sub_extended(1.0f,high);
 double retained=ssx3_native_pc24_divide_registers(numerator,denominator);
 *alpha=ssx3_native_pc24_store_extended(retained);
 double other=ssx3_native_pc24_subtract_reverse_memory(retained,1.0f);
 *output=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(other,low));
 return 0;
}
