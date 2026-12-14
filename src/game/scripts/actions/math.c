#include "scripts/actions/math.h"
#include "services/numeric/renderer_numeric.h"

#if !defined(__x86_64__)
#error These original native numeric operations require x64
#endif

/* FPATAN, FSIN, FCOS, and FYL2X do not use the x87 precision-control field.
 * Execute the source instructions directly, including FSIN/FCOS C2 behavior
 * and the actual F32 result store; no FP control window or guest state exists. */
float ssx3_action_atan2(float left,float right)
{float result;__asm__ volatile("flds %1; flds %2; fpatan; fstps %0"
 :"=m"(result):"m"(left),"m"(right):"st","st(1)");return result;}
float ssx3_action_atan(float value)
{float result;__asm__ volatile("flds %1; fld1; fpatan; fstps %0"
 :"=m"(result):"m"(value):"st","st(1)");return result;}
float ssx3_action_sin(float value)
{float result;__asm__ volatile("flds %1; fsin; fstps %0"
 :"=m"(result):"m"(value):"st");return result;}
float ssx3_action_cos(float value)
{float result;__asm__ volatile("flds %1; fcos; fstps %0"
 :"=m"(result):"m"(value):"st");return result;}
float ssx3_action_log(float value)
{float result;__asm__ volatile("fldln2; flds %1; fyl2x; fstps %0"
 :"=m"(result):"m"(value):"st","st(1)");return result;}
/* Every finite nonnegative F32 input has a normal square root. An inexact
 * root cannot lie at, or within a PC64 rounding step of, an F32 midpoint:
 * the midpoint's squared odd significand needs at least 49 bits, while the
 * source significand has at most 24. Thus PC64 FSQRT followed by the actual
 * F32 store has the PC24 result; exact roots are representable at PC24 too. */
float ssx3_action_sqrt(float value)
{float result;__asm__ volatile("flds %1; fsqrt; fstps %0"
 :"=m"(result):"m"(value):"st");return result;}

/* The source first rounds to an integer under RNE, then applies its own
 * compare/one-unit correction. The correction is exact for stored F32 inputs
 * where it is selected; the native FST retains the original exceptions. */
float ssx3_action_floor(float value)
{
 float result;
 __asm__ volatile("flds %1; frndint; fcoms %1; fnstsw %%ax; testb $0x45,%%ah;"
                  "jnz 1f; fld1; .byte 0xde,0xe9; 1: fstps %0"
 :"=m"(result):"m"(value):"ax","cc","st","st(1)");
 return result;
}
float ssx3_action_ceil(float value)
{
 float result;
 __asm__ volatile("flds %1; frndint; fcoms %1; fnstsw %%ax; testb $1,%%ah;"
                  "jz 1f; fld1; .byte 0xde,0xc1; 1: fstps %0"
 :"=m"(result):"m"(value):"ax","cc","st","st(1)");
 return result;
}

/* 13F70: PC24 multiply/add, stored floor, then a PC24 multiply followed by
 * reverse subtract and the caller's sole final F32 store. */
float ssx3_action_wrap_angle(float value)
{
 float turns=ssx3_native_original_mul_add_f32(value,0x1.45f306p-3f,0.5f);
 float whole=ssx3_action_floor(turns);
 return ssx3_native_original_sub_product(value,whole,0x1.921fb6p+2f);
}
