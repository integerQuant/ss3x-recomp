#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <float.h>
#include <fenv.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>

#if !defined(__x86_64__) || LDBL_MANT_DIG != 64
#error The reconstructed CRT exponential requires native x64 extended arithmetic
#endif

/* The fixed thread policy already supplies the CRT's authenticated PC64/RNE
 * masked arithmetic. These are ordinary native long-double locals and CPU
 * instructions. No caller environment or represented machine state is saved.
 * Original 217C61/217D9E use a positive fractional power and its reciprocal
 * for a negative fraction; replacing that sequence with exp/exp2 changes it. */
static long double binary_exponent(float argument)
{
 long double result;
 __asm__ volatile("flds %1; fldl2e; fmulp; fstpt %0"
  :"=m"(result):"m"(argument):"st","st(1)");
 return result;
}
static long double binary_exponent_f64(double argument)
{
 long double result;
 __asm__ volatile("fldl %1; fldl2e; fmulp; fstpt %0"
  :"=m"(result):"m"(argument):"st","st(1)");
 return result;
}
static long double nearest_integer(long double argument)
{
 long double result;
 __asm__ volatile("fldt %1; frndint; fstpt %0"
  :"=m"(result):"m"(argument):"st");
 return result;
}
static long double fractional_power(long double fraction)
{
 long double result;
 __asm__ volatile("fldt %1; fabs; f2xm1; fstpt %0"
  :"=m"(result):"m"(fraction):"st");
 return result;
}
static long double scale_power(long double value,long double exponent)
{
 long double result;
 __asm__ volatile("fldt %2; fldt %1; fscale; fstpt %0; fstp %%st(0)"
  :"=m"(result):"m"(value),"m"(exponent):"st","st(1)");
 return result;
}

/* The title's CRT errno is one process-owned 32-bit game integer, not the
 * host libc's thread-local errno. Original 218F8D writes 33 for domain and
 * 34 for overflow; its underflow case4 does not change errno. 21B895 is the
 * authenticated three-byte default matherr returning zero. */
static _Atomic int game_math_errno;
int ssx3_native_game_math_errno(void)
{return atomic_load_explicit(&game_math_errno,memory_order_relaxed);}
void ssx3_native_game_math_set_errno(int number)
{atomic_store_explicit(&game_math_errno,number,memory_order_relaxed);}
static int exceptional_result(float result,int exceptions,int number,float *value,int *error)
{
 if(exceptions&&feraiseexcept(exceptions)){*error=EIO;return 0;}
 if(number)ssx3_native_game_math_set_errno(number);
 *value=result;return 1;
}

/* 2176E2 scales the retained extended result by2^1536, then 218DA0
 * normalizes a binary64 significand and shifts it to its original exponent
 * without rounding the discarded bits. Loading that resulting subnormal is
 * a real native numeric operation, including its denormal-operand status.
 * This is not a saved/represented FP environment. */
static int underflow_result(long double original,float *value,int *error)
{
 long double scaled=scale_power(original,1536.0L);
 if(scaled<(long double)DBL_MIN)scaled*=0.0L;
 double handler_value=(double)scaled;
 uint64_t bits;memcpy(&bits,&handler_value,sizeof bits);
 unsigned exponent=(unsigned)((bits>>52)&0x7ffu);
 uint64_t output_bits=0;
 if(exponent) {
  unsigned shift=1537u-exponent;
  if(shift<=52u)output_bits=((bits&UINT64_C(0xfffffffffffff))|UINT64_C(0x10000000000000))>>shift;
 }
 double subnormal;memcpy(&subnormal,&output_bits,sizeof subnormal);
 if(feraiseexcept(FE_UNDERFLOW|FE_INEXACT)){*error=EIO;return 0;}
 __asm__ volatile("fldl %1; fstps %0":"=m"(*value):"m"(subnormal):"st");
 return 1;
}

/* Shared finite CRT kernel: the argument's real source width is loaded
 * by its caller, with no extra binary32/binary64 rounding of the exponent. */
static int finite_exponential(long double exponent,float *value,int *error)
{
 /* 217D9E compares against the exact extended constant32767.5 before
  * FRNDINT. Its signed large-range branch supplies the real CRT outcomes. */
 if(exponent>=32767.5L) {
  uint32_t infinity=0x7f800000u;float result;memcpy(&result,&infinity,sizeof result);
  return exceptional_result(result,FE_OVERFLOW|FE_INEXACT,34,value,error);
 }
 if(exponent<=-32767.5L)
  return exceptional_result(0.0f,FE_UNDERFLOW|FE_INEXACT,0,value,error);
 long double integral=nearest_integer(exponent);
 long double fraction=exponent-integral;
 long double result=fractional_power(fraction)+1.0L;
 if(fraction<0.0L)result=1.0L/result;
 if(integral!=0.0L)result=scale_power(result,integral);
 double range_probe=(double)result;
 uint64_t probe_bits;memcpy(&probe_bits,&range_probe,sizeof probe_bits);
 unsigned field=(unsigned)((probe_bits>>52)&0x7ffu);
 if(!field) {
  /* Preserve the handler's actual significand truncation and subsequent
   * native load/store effects, including denormal operands. The game errno
   * stays unchanged on this original type4 underflow path. */
  return underflow_result(result,value,error);
 }
 if(field==0x7ffu) {
  uint32_t infinity=0x7f800000u;float output;memcpy(&output,&infinity,sizeof output);
  return exceptional_result(output,FE_OVERFLOW|FE_INEXACT,34,value,error);
 }
 /* The native long-double conversion uses the actual x87 FST F32, whose
  * gradual store is independent of SSE's fixed FTZ policy. */
 *value=(float)result;
 return 1;
}

/* Reconstruct the exp call used by 2055E0: its input has already been
 * stored to F32, and its returned extended result is stored directly to F32.
 * Native arithmetic runs under the one PC64/RNE masked thread policy.
 * Original 217662 FST probes binary64 without popping the extended result;
 * ordinary returns therefore must not be rounded through binary64. */
int ssx3_native_original_game_exp(float argument,float *value,int *error)
{
 if(!value||!error)return 0;
 *error=0;uint32_t bits;memcpy(&bits,&argument,sizeof bits);
 uint32_t absolute=bits&0x7fffffffu;
 if(absolute>=0x7f800000u) {
  if(absolute==0x7f800000u) {
   /* Special dispatch 217D91 returns +infinity or +zero with no range
    * error marker; this does not enter the finite overflow handler. */
   uint32_t result_bits=(bits>>31)?0u:0x7f800000u;
   memcpy(value,&result_bits,sizeof result_bits);return 1;
  }
  uint32_t result_bits=bits|0x00400000u;float result;
  memcpy(&result,&result_bits,sizeof result);
  /* Quiet NaN's CRT type7 becomes domain type1 but skips the invalid
   * exception path. An input signaling NaN is quieted by its actual load. */
  return exceptional_result(result,(bits&0x00400000u)?0:FE_INVALID,33,value,error);
 }
 if(!absolute){*value=1.0f;return 1;}
 return finite_exponential(binary_exponent(argument),value,error);
}

/* Expression operations 18/23 pass a binary64 argument to the same title
 * CRT, then perform their actual binary32 result store. Keeping this entry
 * distinct prevents a hidden narrowing of that real caller parameter. */
int ssx3_native_original_game_exp_f64(double argument,float *value,int *error)
{
 if(!value||!error)return 0;
 *error=0;uint64_t bits;memcpy(&bits,&argument,sizeof bits);
 uint64_t absolute=bits&UINT64_C(0x7fffffffffffffff);
 if(absolute>=UINT64_C(0x7ff0000000000000)) {
  if(absolute==UINT64_C(0x7ff0000000000000)) {
   uint32_t result_bits=(bits>>63)?0u:0x7f800000u;
   memcpy(value,&result_bits,sizeof result_bits);return 1;
  }
  /* The actual native load quiets a signaling source and retains the
   * source NaN sign/payload through the original final F32 store. */
  float result;
  __asm__ volatile("fldl %1; fstps %0":"=m"(result):"m"(argument):"st");
  return exceptional_result(result,0,33,value,error);
 }
 if(!absolute){*value=1.0f;return 1;}
 return finite_exponential(binary_exponent_f64(argument),value,error);
}
