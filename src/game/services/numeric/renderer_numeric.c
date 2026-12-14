#include "services/numeric/renderer_numeric.h"

#include <fenv.h>
#include <float.h>
#include <limits.h>
#include <stdatomic.h>
#include <string.h>
#include <xmmintrin.h>

#pragma STDC FENV_ACCESS ON

#if !defined(__x86_64__) || !defined(__SSE2__) || defined(__FAST_MATH__)
#error Native numeric code requires strict x64 arithmetic
#endif
#if defined(_WIN32) && !defined(_UCRT)
#error Windows native numeric code requires UCRT
#endif
_Static_assert(CHAR_BIT == 8 && sizeof(int) == 4 && sizeof(void *) == 8, "native x64 data model");
_Static_assert(FLT_RADIX == 2 && FLT_MANT_DIG == 24 && DBL_MANT_DIG == 53 &&
               LDBL_MANT_DIG == 64 && LDBL_MAX_EXP == 16384 && FLT_EVAL_METHOD == 0,
               "native binary32, binary64 and extended precision");
_Static_assert(sizeof(__uint128_t) == 16 && ATOMIC_INT_LOCK_FREE == 2 &&
               ATOMIC_LLONG_LOCK_FREE == 2 && ATOMIC_POINTER_LOCK_FREE == 2,
               "wide arithmetic and lock-free publications");

/* These are the renderer's PC24 numeric algorithms, not a represented FPU.
 * F32 products fit exactly in binary64 (48 significand bits, exponent range
 * -298..255). Once rounded to 24 bits, additions also round correctly through
 * binary64: the only half-ulp cases have operands close enough to add exactly.
 * No intermediate is narrowed to the F32 exponent range before its source
 * store. Keep contraction/reassociation disabled for this translation unit. */

#define F64_SIGN UINT64_C(0x8000000000000000)
#define F64_EXP UINT64_C(0x7ff0000000000000)
#define F64_FRAC UINT64_C(0x000fffffffffffff)
#define F64_QUIET UINT64_C(0x0008000000000000)

static uint64_t double_bits(double value)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static double bits_double(uint64_t bits)
{
    double value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static uint32_t float_bits(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static float bits_float(uint32_t bits)
{
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

int ssx3_native_numeric_thread_init(void)
{
    unsigned short control, status;
    __asm__ volatile("fninit; fnstcw %0; fnstsw %1" : "=m"(control), "=m"(status) : : "memory");
    _mm_setcsr(0x9f80u);
    return control == 0x037fu && status == 0 && _mm_getcsr() == 0x9f80u;
}

/* CVTSS2SD preserves all F32 payload bits and establishes the load's actual
 * denormal/invalid sticky flags, including quieting a signaling NaN. DAZ is
 * disabled by the thread policy. This operation is never folded into a later
 * multiply: loading a signaling source is itself observable. */
static double load_scalar(float value)
{
    double result;
    __asm__ volatile("cvtss2sd %1, %0" : "=x"(result) : "x"(value));
    return result;
}

static int is_nan(uint64_t bits)
{
    return (bits & F64_EXP) == F64_EXP && (bits & F64_FRAC);
}

/* Loaded operands are quiet. Original x87 arithmetic selects the larger
 * significand if both are quiet NaNs; equal payloads prefer positive. */
static double quiet_nan(double a, double b)
{
    uint64_t x = double_bits(a), y = double_bits(b);
    if (!is_nan(x)) return b;
    if (!is_nan(y)) return a;
    uint64_t px = x & F64_FRAC, py = y & F64_FRAC;
    if (px != py) return px > py ? a : b;
    return (x & F64_SIGN) ? b : a;
}

static void raise_inexact(void)
{
#if defined(_WIN32) && defined(__MINGW32__)
    /* MinGW raises precision in both x87 and MXCSR. Only skip a redundant
     * raise under the masked title controls. The caller can clear either
     * unit independently, so consult live flags on every inexact result. */
    unsigned short status, control;
    __asm__ volatile("fnstsw %0; fnstcw %1" : "=am"(status), "=m"(control) : : "memory");
    if (control == 0x037fu && (status & 0xa0u) == 0x20u &&
        (_mm_getcsr() & ~0x1fu) == 0x9fa0u) return;
#elif defined(__GLIBC__) && (defined(__x86_64__) || defined(__i386__))
    unsigned short status, control;
    __asm__ volatile("fnstsw %0" : "=am"(status) : : "memory");
    __asm__ volatile("fnstcw %0" : "=m"(control) : : "memory");
    if ((status & 0x20u) && !(status & 0x80u) &&
        !(status & (unsigned short)~control & 0x3fu)) return;
#endif
    feraiseexcept(FE_INEXACT);
}

static double round_significand(double value)
{
    uint64_t bits = double_bits(value);
    if ((bits & F64_EXP) == F64_EXP) return value;
    const uint64_t mask = (UINT64_C(1) << 29) - 1;
    if (!(bits & mask)) return value;
    raise_inexact();
    bits += (UINT64_C(1) << 28) - 1 + ((bits >> 29) & 1);
    return bits_double(bits & ~mask);
}

static double multiply_memory(double left, float right)
{
    uint32_t original = float_bits(right);
    double loaded = load_scalar(right);
    uint64_t a = double_bits(left), b = double_bits(loaded);
    if (is_nan(a) || is_nan(b)) {
        /* A quiet register NaN takes precedence over a signaling memory NaN. */
        if (is_nan(a) && (original & 0x7fc00000u) == 0x7f800000u &&
            (original & 0x003fffffu)) return left;
        return quiet_nan(left, loaded);
    }
    double result;
    __asm__ volatile("mulsd %2, %0" : "=x"(result) : "0"(left), "x"(loaded));
    return round_significand(result);
}

static double add_registers(double left, double right)
{
    if (is_nan(double_bits(left)) || is_nan(double_bits(right)))
        return quiet_nan(left, right);
    double result;
    __asm__ volatile("addsd %2, %0" : "=x"(result) : "0"(left), "x"(right));
    return round_significand(result);
}

static double multiply_registers(double left, double right)
{
    if (is_nan(double_bits(left)) || is_nan(double_bits(right)))
        return quiet_nan(left, right);
    double result;
    __asm__ volatile("mulsd %2, %0" : "=x"(result) : "0"(left), "x"(right));
    return round_significand(result);
}

static double divide_registers(double left, double right)
{
    if (is_nan(double_bits(left)) || is_nan(double_bits(right)))
        return quiet_nan(left, right);
    double result;
    __asm__ volatile("divsd %2, %0" : "=x"(result) : "0"(left), "x"(right));
    return round_significand(result);
}

/* For a retained 24-bit significand, a squared 24-bit rounding midpoint
 * has at most 50 significant bits. Binary64 SQRT's error is smaller than
 * the separation from such a midpoint, so the explicit PC24 rounding cannot
 * double-round these F32-derived stages. Keep native exception flags. */
static double sqrt_register(double value)
{
    double result;
    __asm__ volatile("sqrtsd %1, %0" : "=x"(result) : "x"(value));
    return round_significand(result);
}

static double subtract_registers(double left,double right)
{
    if(is_nan(double_bits(left))||is_nan(double_bits(right)))return quiet_nan(left,right);
    double result;
    __asm__ volatile("subsd %2, %0":"=x"(result):"0"(left),"x"(right));
    return round_significand(result);
}

static double add_memory(double left, float right)
{
    uint32_t original = float_bits(right);
    double loaded = load_scalar(right);
    if (is_nan(double_bits(left)) &&
        (original & 0x7fc00000u) == 0x7f800000u &&
        (original & 0x003fffffu)) return left;
    return add_registers(left, loaded);
}

static double divide_memory(double left, float right)
{
    uint32_t original = float_bits(right);
    double loaded = load_scalar(right);
    if (is_nan(double_bits(left)) || is_nan(double_bits(loaded))) {
        if (is_nan(double_bits(left)) &&
            (original & 0x7fc00000u) == 0x7f800000u &&
            (original & 0x003fffffu)) return left;
        return quiet_nan(left, loaded);
    }
    double result;
    __asm__ volatile("divsd %2, %0" : "=x"(result) : "0"(left), "x"(loaded));
    /* For 24-bit numerator/denominator significands the distance from an
     * exact quotient to a PC24 midpoint is resolved within binary64. */
    return round_significand(result);
}

/* FDIVR m32 uses the memory numerator and retained register denominator.
 * A quiet register NaN still wins over a signaling memory operand; do not
 * reverse the NaN operand roles along with the arithmetic operands. */
double ssx3_native_pc24_divide_reverse_memory(double denominator,float numerator)
{
    uint32_t original = float_bits(numerator);
    double loaded = load_scalar(numerator);
    if (is_nan(double_bits(denominator)) || is_nan(double_bits(loaded))) {
        if (is_nan(double_bits(denominator)) &&
            (original & 0x7fc00000u) == 0x7f800000u &&
            (original & 0x003fffffu)) return denominator;
        return quiet_nan(denominator, loaded);
    }
    double result;
    __asm__ volatile("divsd %2, %0" : "=x"(result) : "0"(loaded), "x"(denominator));
    return round_significand(result);
}

static double subtract_memory(double left, float right)
{
    uint32_t original = float_bits(right);
    double loaded = load_scalar(right);
    if (is_nan(double_bits(left)) || is_nan(double_bits(loaded))) {
        if (is_nan(double_bits(left)) &&
            (original & 0x7fc00000u) == 0x7f800000u &&
            (original & 0x003fffffu)) return left;
        return quiet_nan(left, loaded);
    }
    double result;
    __asm__ volatile("subsd %2, %0" : "=x"(result) : "0"(left), "x"(loaded));
    return round_significand(result);
}

double ssx3_native_pc24_subtract_reverse_memory(double subtrahend,float minuend)
{
    uint32_t original = float_bits(minuend);
    double loaded = load_scalar(minuend);
    if (is_nan(double_bits(subtrahend)) || is_nan(double_bits(loaded))) {
        if (is_nan(double_bits(subtrahend)) &&
            (original & 0x7fc00000u) == 0x7f800000u &&
            (original & 0x003fffffu)) return subtrahend;
        return quiet_nan(subtrahend,loaded);
    }
    double result;
    __asm__ volatile("subsd %2, %0" : "=x"(result) : "0"(loaded), "x"(subtrahend));
    return round_significand(result);
}

static enum ssx3_numeric_order compare_memory(double left, float right)
{
    double loaded = load_scalar(right);
    if (is_nan(double_bits(left)) || is_nan(double_bits(loaded))) {
        /* FCOMP signals for quiet as well as signaling NaNs. */
        feraiseexcept(FE_INVALID);
        return SSX3_NUM_UNORDERED;
    }
    return left < loaded ? SSX3_NUM_LESS : left > loaded ?
        SSX3_NUM_GREATER : SSX3_NUM_EQUAL;
}

enum ssx3_numeric_order ssx3_native_pc24_compare_registers(double left,double right)
{
    if (is_nan(double_bits(left)) || is_nan(double_bits(right))) {
        feraiseexcept(FE_INVALID);
        return SSX3_NUM_UNORDERED;
    }
    return left < right ? SSX3_NUM_LESS : left > right ?
        SSX3_NUM_GREATER : SSX3_NUM_EQUAL;
}

enum ssx3_numeric_order ssx3_native_original_compare_f32(float left, float right)
{
    return compare_memory(load_scalar(left), right);
}

enum ssx3_numeric_order ssx3_native_original_add_compare(float left, float addend, float right)
{
    return compare_memory(add_memory(load_scalar(left), addend), right);
}

enum ssx3_numeric_order ssx3_native_original_sub_compare(float left, float subtrahend, float right)
{
    return compare_memory(subtract_memory(load_scalar(left), subtrahend), right);
}

/* Source FST rounds gradually even when the SSE side of the original uses
 * FTZ. Integer rounding here makes that store independent of host FTZ and
 * avoids an intermediate SSE underflow before the original store boundary. */
static float store_scalar(double value)
{
    uint64_t bits = double_bits(value);
    uint32_t sign = (uint32_t)(bits >> 32) & 0x80000000u;
    unsigned exponent = (unsigned)((bits & F64_EXP) >> 52);
    uint64_t fraction = bits & F64_FRAC;
    if (exponent == 0x7ffu) {
        uint32_t payload = (uint32_t)(fraction >> 29);
        return bits_float(sign | 0x7f800000u | payload);
    }
    if (!exponent && !fraction) return bits_float(sign);
    int e = (int)exponent - 1023;
    if (e > 127) {
        feraiseexcept(FE_OVERFLOW | FE_INEXACT);
        return bits_float(sign | 0x7f800000u);
    }
    if (e >= -126)
        return bits_float(sign | (uint32_t)(e + 127) << 23 |
                          (uint32_t)(fraction >> 29));
    uint64_t significand = (UINT64_C(1) << 52) | fraction;
    unsigned shift = (unsigned)(-e - 97);
    uint64_t rounded = 0, lost = significand;
    if (shift < 64) {
        rounded = significand >> shift;
        lost = significand & ((UINT64_C(1) << shift) - 1);
        uint64_t half = UINT64_C(1) << (shift - 1);
        if (lost > half || (lost == half && (rounded & 1))) ++rounded;
    }
    if (lost) feraiseexcept(FE_UNDERFLOW | FE_INEXACT);
    return bits_float(sign | (uint32_t)rounded);
}

uint32_t ssx3_native_pc24_integer_low_word(double value)
{
    /* All inputs here have 24 significant bits, so FISTP64 followed by the
     * source residual correction has the same integer result as truncation.
     * CVTTSD2SI provides the original indefinite result for invalid operands
     * without an undefined C conversion. The source also performs FST F32
     * before conversion, even when that temporary isn't used by the result. */
    (void)store_scalar(value);
    int64_t result;
    __asm__ volatile("cvttsd2si %1, %0" : "=r"(result) : "x"(value));
    return (uint32_t)(uint64_t)result;
}

float ssx3_native_original_load_store_f32(float value)
{
    return store_scalar(load_scalar(value));
}

int32_t ssx3_float_to_game_int(float value)
{
    uint32_t low = ssx3_native_pc24_integer_low_word(load_scalar(value));
    int32_t result;
    memcpy(&result, &low, sizeof result);
    return result;
}

/* FRNDINT uses the fixed RNE policy. The input is
 * an actual F32 load, so finite exponents >=23 are already integral.
 * Round by bits to retain signed zero, gradual operands and source sticky
 * precision without changing the thread environment. */
static double round_integral_f32(float value)
{
    double rounded = load_scalar(value);
    uint64_t bits = double_bits(rounded);
    unsigned exponent = (unsigned)((bits & F64_EXP) >> 52);
    if (exponent != 0x7ffu && (bits & ~F64_SIGN)) {
        int e = (int)exponent - 1023;
        if (e < 0) {
            uint64_t magnitude = bits & ~F64_SIGN;
            /* Exactly one half rounds to the even integer zero. */
            rounded = bits_double((bits & F64_SIGN) |
                (magnitude > UINT64_C(0x3fe0000000000000) ?
                 UINT64_C(0x3ff0000000000000) : 0));
            raise_inexact();
        } else if (e < 23) {
            unsigned shift = (unsigned)(52 - e);
            uint64_t mask = (UINT64_C(1) << shift) - 1;
            if (bits & mask) {
                bits += (UINT64_C(1) << (shift - 1)) - 1 +
                        ((bits >> shift) & 1);
                rounded = bits_double(bits & ~mask);
                raise_inexact();
            }
        }
    }
    return rounded;
}

/* 1CA9F4/1CAA20: C0-conditioned increment after the real FCOM. */
int32_t ssx3_native_original_ceil_i32_f32(float value)
{
    double rounded = round_integral_f32(value);
    /* Original TEST AH,1 branches for C0: less OR unordered. The FCOM
     * itself signals invalid for quiet NaNs as well as signaling inputs. */
    enum ssx3_numeric_order order = compare_memory(rounded, value);
    if (order == SSX3_NUM_LESS || order == SSX3_NUM_UNORDERED)
        rounded = add_registers(rounded, 1.0);
    float stored = store_scalar(rounded);
    uint32_t low = ssx3_native_pc24_integer_low_word(load_scalar(stored));
    int32_t result;
    memcpy(&result, &low, sizeof result);
    return result;
}

/* 1472E2 and the floor/212958 callers share this FRNDINT, FCOM,
 * GREATER-only subtraction and F32 spill. Keep the floating result when
 * the original caller performs no integer conversion. */
float ssx3_native_original_floor_f32(float input)
{
    double integral = round_integral_f32(input);
    if (compare_memory(integral,input) == SSX3_NUM_GREATER)
        integral = subtract_registers(integral,1.0);
    return store_scalar(integral);
}
/*2093B0 and20F793 additionally consume212958. */
static uint32_t floor_low_word(float input)
{
    float stored = ssx3_native_original_floor_f32(input);
    return ssx3_native_pc24_integer_low_word(load_scalar(stored));
}
int32_t ssx3_native_original_floor_i32_f32(float input)
{
    uint32_t bits = floor_low_word(input);
    int32_t result;
    memcpy(&result,&bits,sizeof result);
    return result;
}

/* 2093B0 is the title's periodic rotation approximation, not sin/cos.
 * Preserve FRNDINT/FCOM, 212958's low word, signed SAR and each F32 store.
 * Output order is the actual ESI polynomial followed by EDI signed root. */
void ssx3_native_original_rotation_pair(float input,float *polynomial,float *root)
{
    uint32_t period = floor_low_word(input);
    uint32_t half_bits = (period >> 1) | (period & UINT32_C(0x80000000));
    int32_t half;
    memcpy(&half,&half_bits,sizeof half);
    float half_period = ssx3_native_original_i32_f32(half);
    double loaded_half = load_scalar(half_period);
    double doubled = add_registers(loaded_half,loaded_half);
    /* The input memory load is already quiet unless it was a signaling NaN;
     * doubled is always finite because it came from a signed integer. */
    float reduced = store_scalar(subtract_registers(load_scalar(input),doubled));
    double factor = (period & 2u) ? subtract_memory(load_scalar(reduced),2.0f) :
        subtract_memory(load_scalar(2.0f),reduced);
    *polynomial = store_scalar(multiply_memory(factor,reduced));
    /* Source rereads the just-published first output, then stores 1-p*p
     * before SQRT and stores the root before applying its final sign. */
    float first = *polynomial;
    double square = multiply_memory(load_scalar(first),first);
    float remainder = store_scalar(subtract_registers(load_scalar(1.0f),square));
    float magnitude = store_scalar(sqrt_register(load_scalar(remainder)));
    if ((period + UINT32_C(1)) & 2u)
        *root = store_scalar(bits_double(double_bits(load_scalar(magnitude)) ^ F64_SIGN));
    else
        *root = magnitude;
}

int ssx3_native_float_equal(float a, float b)
{
    double left = load_scalar(a);
    double right = load_scalar(b);
    if (is_nan(double_bits(left)) || is_nan(double_bits(right))) return 0;
    return left == right;
}

float ssx3_native_original_mul_f32(float a, float b)
{
    double product = multiply_memory(load_scalar(a), b);
    return store_scalar(product);
}

float ssx3_native_original_negate_f32(float value)
{
    double loaded = load_scalar(value);
    return store_scalar(bits_double(double_bits(loaded) ^ F64_SIGN));
}

float ssx3_native_original_mul3_f32(float a, float b, float c)
{
    double product = multiply_memory(load_scalar(a), b);
    return store_scalar(multiply_memory(product, c));
}

float ssx3_native_original_mul_add_f32(float a, float b, float c)
{
    double product = multiply_memory(load_scalar(a), b);
    return store_scalar(add_memory(product, c));
}

float ssx3_native_original_mul_sub_f32(float a, float b, float c)
{
    double product = multiply_memory(load_scalar(a), b);
    return store_scalar(subtract_memory(product, c));
}

float ssx3_native_original_add_f32(float a, float b)
{
    return store_scalar(add_memory(load_scalar(a), b));
}

float ssx3_native_original_sub_f32(float a, float b)
{
    return store_scalar(subtract_memory(load_scalar(a), b));
}

float ssx3_native_original_div_f32(float a, float b)
{
    return store_scalar(divide_memory(load_scalar(a), b));
}

float ssx3_native_original_mul_div_f32(float a, float b, float divisor)
{
    double product = multiply_memory(load_scalar(a), b);
    return store_scalar(divide_memory(product, divisor));
}

float ssx3_native_original_div_mul_f32(float a, float divisor, float b)
{
    double quotient = divide_memory(load_scalar(a), divisor);
    return store_scalar(multiply_memory(quotient, b));
}

float ssx3_native_original_sub_mul_div_f32(float a, float b, float scale,
                                         float divisor)
{
    double difference = subtract_memory(load_scalar(a), b);
    double product = multiply_memory(difference, scale);
    return store_scalar(divide_memory(product, divisor));
}

float ssx3_native_original_i32_f32(int32_t value)
{
    return store_scalar(round_significand((double)value));
}

float ssx3_native_original_u32_f32(uint32_t value)
{
    return store_scalar(round_significand((double)value));
}

float ssx3_native_original_project_axis(int32_t extent, float matrix_scale,
                                       float input_scale, float quarter)
{
    float extent_f = ssx3_native_original_i32_f32(extent);
    double product = multiply_memory(load_scalar(extent_f), matrix_scale);
    product = multiply_memory(product, input_scale);
    return store_scalar(multiply_memory(product, quarter));
}

float ssx3_native_original_glyph_center(float dimension, float offset,
                                       float scale, float center)
{
    double value = multiply_memory(load_scalar(dimension), 0.5f);
    value = add_memory(value, offset);
    value = multiply_memory(value, scale);
    return store_scalar(add_memory(value, center));
}

/* 1D1E50 stores both FSINCOS results to F32 before using them. FSINCOS does
 * not use the x87 precision-control field; the fixed native RNE/masked thread
 * policy therefore supplies both its arithmetic and original F32 stores.
 * C2 means hardware produced no pair. Do not fabricate a second value from a
 * former software stack when the original instruction leaves its input. */
int ssx3_native_original_sincos_f32(float input, float *cosine, float *sine)
{
    unsigned short status;
    float c, s;
    __asm__ volatile(
        "flds %3\n\t"
        "fsincos\n\t"
        "fnstsw %%ax\n\t"
        "testw $0x400, %%ax\n\t"
        "jnz 1f\n\t"
        "fstps %0\n\t"
        "fstps %1\n\t"
        "jmp 2f\n"
        "1:\n\t"
        "fstp %%st(0)\n"
        "2:"
        : "=m"(c), "=m"(s), "=a"(status)
        : "m"(input)
        : "cc", "st", "st(1)");
    if (status & 0x400u) return 0;
    *cosine = c; *sine = s;
    return 1;
}

uint32_t ssx3_native_original_color_component(float input)
{
    return ssx3_native_pc24_integer_low_word(multiply_memory(load_scalar(input), 255.0f));
}

int ssx3_native_pc24_transform(float out[4], const float vector[4],
                               const float matrix[16])
{
    float result[4];
    for (int row = 3; row >= 0; --row) {
        const float *m = matrix + row * 4;
        unsigned order[4] = {3, row ? 0u : 2u, row ? 2u : 1u, row ? 1u : 0u};
        double sum = multiply_memory(load_scalar(m[order[0]]), vector[order[0]]);
        for (unsigned j = 1; j < 4; ++j) {
            unsigned k = order[j];
            double product = multiply_memory(load_scalar(m[k]), vector[k]);
            sum = add_registers(sum, product);
        }
        result[row] = store_scalar(sum);
    }
    memcpy(out, result, sizeof result);
    return 1;
}

static __m128 multiply_vector(__m128 left, __m128 right)
{
    __asm__ volatile("mulps %1, %0" : "+x"(left) : "x"(right));
    return left;
}

static __m128 add_vector(__m128 left, __m128 right)
{
    __asm__ volatile("addps %1, %0" : "+x"(left) : "x"(right));
    return left;
}

/* 01D580 is a SIMD linear combination of matrix rows, unlike 0D15E0's
 * PC24 scalar row dots. The input loads quiet signaling values before the
 * corresponding SSE products, retaining the original load/effect order. */
void ssx3_native_project_vector(float out[4], const float vector[4],
                                 const float matrix[16])
{
    float x = store_scalar(load_scalar(vector[0]));
    __m128 first = _mm_loadu_ps(matrix), second = _mm_loadu_ps(matrix + 4);
    float y = store_scalar(load_scalar(vector[1]));
    double loaded_z = load_scalar(vector[2]);
    first = multiply_vector(first, _mm_set1_ps(x));
    float z = store_scalar(loaded_z);
    double loaded_w = load_scalar(vector[3]);
    second = multiply_vector(second, _mm_set1_ps(y));
    float w = store_scalar(loaded_w);
    second = add_vector(second, first);
    first = multiply_vector(_mm_loadu_ps(matrix + 8), _mm_set1_ps(z));
    first = add_vector(first, second);
    second = multiply_vector(_mm_loadu_ps(matrix + 12), _mm_set1_ps(w));
    second = add_vector(second, first);
    _mm_storeu_ps(out, second);
}

void ssx3_native_game_color(const float input[4], uint8_t rgba[4])
{
    uint8_t channel[4];
    for (unsigned i = 0; i < 4; ++i) {
        float value = ssx3_native_original_mul_f32(input[i], 255.0f);
        double loaded = load_scalar(value);
        if (is_nan(double_bits(loaded))) {
            /* FCOMP, unlike FUCOMPP, signals for quiet NaNs too. */
            feraiseexcept(FE_INVALID);
        } else if (loaded < 0.0) value = 0.0f;
        else if (loaded > 255.0) value = 255.0f;
        channel[i] = (uint8_t)(uint32_t)ssx3_float_to_game_int(value);
    }
    rgba[0] = channel[1]; rgba[1] = channel[2];
    rgba[2] = channel[3]; rgba[3] = channel[0];
}

uint8_t ssx3_native_strip_grid_alpha(uint8_t alpha, float multiplier)
{
    float product = store_scalar(multiply_memory(load_scalar((float)alpha), multiplier));
    double loaded = load_scalar(product);
    if (is_nan(double_bits(loaded))) {
        /* The source uses FCOMP for both bounds; unordered reaches 212958. */
        feraiseexcept(FE_INVALID);
    } else if (loaded <= 0.0) product = 0.0f;
    else if (loaded > 255.0) product = 255.0f;
    return (uint8_t)(uint32_t)ssx3_float_to_game_int(product);
}

/* 24998D keeps the horizontal reciprocal extended until its last product,
 * stores the vertical reciprocal before use, and stores the depth reciprocal
 * twice. Preserve those actual boundaries under the fixed native policy. */
void ssx3_native_original_orthographic(float out[16], float left, float right,
    float bottom, float top, float near_depth, float far_depth)
{
    double inverse_x = divide_registers(1.0, subtract_memory(load_scalar(right), left));
    float inverse_y = store_scalar(divide_registers(1.0,
        subtract_memory(load_scalar(top), bottom)));
    out[0] = store_scalar(multiply_memory(inverse_x, 2.0f));
    out[1] = out[2] = out[3] = out[4] = 0.0f;
    out[5] = store_scalar(multiply_memory(load_scalar(inverse_y), 2.0f));
    out[6] = out[7] = out[8] = out[9] = 0.0f;
    double depth = divide_registers(1.0,
        subtract_memory(load_scalar(far_depth), near_depth));
    float stored_depth = store_scalar(depth);
    out[10] = store_scalar(depth);
    out[11] = 0.0f;
    double horizontal = multiply_registers(add_memory(load_scalar(left), right), inverse_x);
    out[12] = store_scalar(bits_double(double_bits(horizontal) ^ F64_SIGN));
    double vertical = multiply_memory(add_memory(load_scalar(bottom), top), inverse_y);
    out[13] = store_scalar(bits_double(double_bits(vertical) ^ F64_SIGN));
    double translated_depth = multiply_memory(load_scalar(stored_depth), near_depth);
    out[14] = store_scalar(bits_double(double_bits(translated_depth) ^ F64_SIGN));
    out[15] = 1.0f;
}

/* 249633 preserves the cotangent and depth quotient across their first
 * F32 stores; the subsequent divide/multiply must use the retained stages. */
int ssx3_native_original_perspective(float out[16],float fov,float aspect,float near_depth,float far_depth)
{
 float half=store_scalar(multiply_memory(load_scalar(fov),0.5f));
 float cosine,sine;
 if(!ssx3_native_original_sincos_f32(half,&cosine,&sine))return 0;
 double cotangent=divide_memory(load_scalar(cosine),sine);
 /* Aspect is FLD first, then register/register FDIVR: preserve NaN roles. */
 out[0]=store_scalar(divide_registers(cotangent,load_scalar(aspect)));
 out[1]=out[2]=out[3]=out[4]=0.0f;
 out[5]=store_scalar(cotangent);
 out[6]=out[7]=out[8]=out[9]=0.0f;
 double depth=ssx3_native_pc24_divide_reverse_memory(
     subtract_memory(load_scalar(far_depth),near_depth),far_depth);
 out[10]=store_scalar(depth);out[11]=1.0f;out[12]=out[13]=0.0f;
 double translation=multiply_memory(depth,near_depth);
 out[14]=store_scalar(bits_double(double_bits(translation)^F64_SIGN));
 out[15]=0.0f;
 return 1;
}

float ssx3_native_original_cos_f32(float input)
{
    float output;
    /* FCOS does not use precision control. C2 leaves the original operand;
     * the following store then has exactly that hardware behavior as well. */
    __asm__ volatile("flds %1; fcos; fstps %0" : "=m"(output) : "m"(input) : "st");
    return output;
}

float ssx3_native_original_sin_f32(float input)
{
    float output;
    __asm__ volatile("flds %1; fsin; fstps %0" : "=m"(output) : "m"(input) : "st");
    return output;
}

float ssx3_native_original_sqrt_f32(float input)
{
    return store_scalar(sqrt_register(load_scalar(input)));
}

float ssx3_native_original_one_minus_square(float input)
{
    double square = multiply_memory(load_scalar(input), input), result;
    if (is_nan(double_bits(square))) return store_scalar(square);
    __asm__ volatile("subsd %2, %0" : "=x"(result) : "0"(1.0), "x"(square));
    return store_scalar(round_significand(result));
}

/* 1461F0 arithmetic branch: retain both extended PC24 differences until the
 * quotient's sole F32 store. Comparisons remain at their actual caller sites. */
float ssx3_native_original_depth_fade(float depth, float high, float low)
{
    double numerator = subtract_memory(load_scalar(high), depth);
    double denominator = subtract_memory(load_scalar(high), low);
    return store_scalar(divide_registers(numerator, denominator));
}
void ssx3_native_sse_add4(float out[4], const float left[4], const float right[4])
{
    __m128 a = _mm_loadu_ps(left), b = _mm_loadu_ps(right);
    _mm_storeu_ps(out, add_vector(a, b));
}
void ssx3_native_sse_sub4(float out[4], const float left[4], const float right[4])
{
    __m128 a=_mm_loadu_ps(left),b=_mm_loadu_ps(right),result;
    __asm__ volatile("subps %2, %0" : "=x"(result) : "0"(a), "x"(b));
    _mm_storeu_ps(out,result);
}

/* 231E80 compares with FUCOMPP/TEST AH,44/parity: only ordered equality
 * selects fallback. Both inequalities and unordered take the arithmetic path.
 * Retain the extended reciprocal through p0 and the later negated p1 store. */
void ssx3_native_original_linear_fog(float start,float end,float fallback,float out[2])
{
    double reciprocal;
    if (ssx3_native_float_equal(start,end)) reciprocal=load_scalar(fallback);
    else reciprocal=divide_registers(1.0,subtract_memory(load_scalar(end),start));
    double bias=add_memory(multiply_registers(load_scalar(end),reciprocal),1.0f);
    out[0]=store_scalar(bias);
    out[1]=store_scalar(bits_double(double_bits(reciprocal)^F64_SIGN));
}

/* 231D83 -> 2304A0: one F32 store after the complete PC24 expression,
 * followed by the actual truncating SSE conversion (including indefinite
 * INT32_MIN and FE_INVALID for NaN/out-of-range). The signed 13-bit result
 * is a native sampler bias in units of 1/256, not an NV method word. */
float ssx3_native_original_lod_bias(float stage_bias,float device_bias)
{
    double sum=add_memory(load_scalar(stage_bias),device_bias);
    float stored=store_scalar(add_memory(multiply_memory(sum,256.0f),0.5f));
    int32_t quantized;
    __asm__ volatile("cvttss2si %1, %0" : "=r"(quantized) : "x"(stored));
    if (quantized < -4096) quantized=-4096;
    else if (quantized > 4095) quantized=4095;
    return (float)quantized*(1.0f/256.0f);
}

/* 1CE960: the three displacement stores precede these extended PC24 squares,
 * sums and density products. 212958 observes the extended result, not an
 * extra F32 narrowing inserted at the call boundary. */
int32_t ssx3_native_original_weather_count(const float displacement[3],float divisor,float metric,float density)
{
    double x=multiply_memory(load_scalar(displacement[0]),displacement[0]);
    double y=multiply_memory(load_scalar(displacement[1]),displacement[1]);
    double sum=add_registers(x,y);
    double z=multiply_memory(load_scalar(displacement[2]),displacement[2]);
    sum=add_registers(sum,z);
    sum=multiply_memory(multiply_memory(divide_memory(sum,divisor),metric),density);
    uint32_t bits=ssx3_native_pc24_integer_low_word(sum);
    int32_t result;memcpy(&result,&bits,sizeof result);return result;
}
int32_t ssx3_native_original_weather_seed(float x,float y,float z)
{
    double sum=add_memory(multiply_memory(load_scalar(z),y),x);
    uint32_t bits=ssx3_native_pc24_integer_low_word(sum);
    int32_t value;memcpy(&value,&bits,sizeof value);
    int32_t remainder=value%32768;
    return remainder<0?-remainder:remainder;
}

/* 1BE84B/1BEBA0 retain the PC24 product until FSUBR's final F32 store.
 * Callers perform the explicit source FILD/F32 count store before entry. */
float ssx3_native_original_sub_product(float initial,float count,float step)
{
    double product=multiply_memory(load_scalar(count),step);
    uint32_t original=float_bits(initial);
    double loaded=load_scalar(initial),result;
    if(is_nan(double_bits(product))||is_nan(double_bits(loaded))){
        if(is_nan(double_bits(product))&&(original&0x7fc00000u)==0x7f800000u&&
           (original&0x003fffffu))return store_scalar(product);
        return store_scalar(quiet_nan(product,loaded));
    }
    __asm__ volatile("subsd %2, %0" : "=x"(result) : "0"(loaded),"x"(product));
    return store_scalar(round_significand(result));
}
float ssx3_native_original_add_div_f32(float left,float right,float denominator)
{
    /* 1BEB70's FILD/FSTP stores only its integer divisor. The numerator's
     * earlier sum remains extended until this final quotient store. */
    return store_scalar(divide_memory(add_memory(load_scalar(left),right),denominator));
}
int32_t ssx3_native_original_doubled_product_int(float left,float right)
{
    double product=multiply_memory(load_scalar(left),right);
    product=add_registers(product,product);
    uint32_t bits=ssx3_native_pc24_integer_low_word(product);
    int32_t result;memcpy(&result,&bits,sizeof result);return result;
}

/* 205E60 stores only after the subtract/add chain; its final scheduling
 * conversion likewise receives the extended sum without an extra F32 store. */
float ssx3_native_original_interval_debt(float interval,float elapsed,float debt)
{
 double remaining=subtract_memory(load_scalar(interval),elapsed);
 return store_scalar(add_memory(remaining,debt));
}
int32_t ssx3_native_original_sum_int(float left,float right)
{
 uint32_t bits=ssx3_native_pc24_integer_low_word(add_memory(load_scalar(left),right));
 int32_t result;memcpy(&result,&bits,sizeof result);return result;
}

/* FRNDINT round-down for an admitted finite positive clock input. Integer
 * bit selection supplies its exact value; fractional input accrues the same
 * precision exception without an FP environment save/restore window. */
static double clock_floor(double value)
{
 uint64_t bits=double_bits(value);
 unsigned field=(unsigned)((bits&F64_EXP)>>52);
 if(field==0x7ffu)return value;
 int exponent=(int)field-1023;
 if(exponent>=52||!(bits&~F64_SIGN))return value;
 if(exponent<0){
  raise_inexact();
  return bits&F64_SIGN?-1.0:0.0;
 }
 uint64_t mask=(UINT64_C(1)<<(52-exponent))-1;
 if(!(bits&mask))return value;
 double integral=bits_double(bits&~mask);
 if(bits&F64_SIGN)__asm__ volatile("subsd %1,%0":"+x"(integral):"x"(1.0));
 raise_inexact();return integral;
}
int32_t ssx3_native_original_clock_step(float interval,float *remainder)
{
 double sum=add_memory(load_scalar(*remainder),interval);
 float stored_sum=store_scalar(sum);
 double integral=clock_floor(sum),left=load_scalar(stored_sum),fraction;
 if(is_nan(double_bits(left))||is_nan(double_bits(integral)))fraction=quiet_nan(left,integral);
 else{
  __asm__ volatile("subsd %2,%0":"=x"(fraction):"0"(left),"x"(integral));
  fraction=round_significand(fraction);
 }
 *remainder=store_scalar(fraction);
 uint32_t bits=ssx3_native_pc24_integer_low_word(integral);
 int32_t result;memcpy(&result,&bits,sizeof result);return result;
}

float ssx3_native_original_sub_mul_f32(float value,float subtrahend,float multiplier)
{
 return store_scalar(multiply_memory(subtract_memory(load_scalar(value),subtrahend),multiplier));
}
/* 2011F0 computes the numerator before loading/subtracting the denominator;
 * both retain PC24's exponent range until the one final F32 store. */
float ssx3_native_original_input_calibrate(float value,float threshold)
{
 double numerator=subtract_memory(load_scalar(value),threshold);
 double denominator=subtract_memory(load_scalar(1.0f),threshold);
 return store_scalar(divide_registers(numerator,denominator));
}

/* 2017A0 reaches 212958 with the unstored PC24 multiply/add result. The
 * caller preserves its actual zero guard and signed 0..65535 clamp. */
int32_t ssx3_native_original_rumble_int(float strength)
{
 double product=multiply_memory(load_scalar(strength),45535.0f);
 uint32_t bits=ssx3_native_pc24_integer_low_word(add_memory(product,20000.0f));
 int32_t result;memcpy(&result,&bits,sizeof result);return result;
}

/* 205874/2058A7 store each signed FILD input to F32 at its actual position
 * in the chain; all following arithmetic retains PC24's exponent range until
 * the final F32 result. The fixed thread environment is never switched. */
float ssx3_native_original_frame_rate_smooth(float weight,int32_t frequency,
 float scale,int32_t iterations,float previous)
{
 double value=subtract_memory(load_scalar(1.0f),weight);
 float frequency_f=ssx3_native_original_i32_f32(frequency);
 value=multiply_memory(value,frequency_f);
 value=multiply_memory(value,scale);
 float iterations_f=ssx3_native_original_i32_f32(iterations);
 value=divide_memory(value,iterations_f);
 double history=multiply_memory(load_scalar(weight),previous);
 return store_scalar(add_registers(value,history));
}
float ssx3_native_original_frame_rate_initial(int32_t frequency,float scale,int32_t iterations)
{
 float frequency_f=ssx3_native_original_i32_f32(frequency);
 double value=multiply_memory(load_scalar(frequency_f),scale);
 float iterations_f=ssx3_native_original_i32_f32(iterations);
 return store_scalar(divide_memory(value,iterations_f));
}
double ssx3_native_pc24_sub_extended(float left,float right)
{return subtract_memory(load_scalar(left),right);}
double ssx3_native_pc24_load_extended(float value)
{return load_scalar(value);}
double ssx3_native_pc24_sub_memory_extended(double value,float subtrahend)
{return subtract_memory(value,subtrahend);}
double ssx3_native_pc24_divide_memory(double numerator,float denominator)
{return divide_memory(numerator,denominator);}
double ssx3_native_pc24_mul_extended(double value,float multiplier)
{return multiply_memory(value,multiplier);}
double ssx3_native_pc24_mul_pair_extended(float left,float right)
{return multiply_memory(load_scalar(left),right);}
double ssx3_native_pc24_add_registers(double left,double right)
{return add_registers(left,right);}
double ssx3_native_pc24_sub_registers(double left,double right)
{return subtract_registers(left,right);}
double ssx3_native_pc24_mul_registers(double left,double right)
{return multiply_registers(left,right);}
double ssx3_native_pc24_sqrt_extended(double value)
{return sqrt_register(value);}
float ssx3_native_pc24_store_extended(double value)
{return store_scalar(value);}
float ssx3_native_pc24_div_store(double value,float divisor)
{return store_scalar(divide_memory(value,divisor));}
float ssx3_native_pc24_add_store(double value,float addend)
{return store_scalar(add_memory(value,addend));}

/* 1AC61B/1AC650 integer key stores, then 1AC689's interpolation. Keep the
 * ratio and product at PC24 precision with extended exponent until the final
 * actual F32 store; no algebraic reassociation or fused multiply-add. */
float ssx3_native_original_ui_curve_lerp(int32_t elapsed,uint16_t span,int16_t next,int16_t previous)
{
 float prior=ssx3_native_original_i32_f32(previous);
 float following=ssx3_native_original_i32_f32(next);
 float amount=ssx3_native_original_i32_f32(elapsed);
 float width=ssx3_native_original_i32_f32((int32_t)span);
 double ratio=divide_memory(load_scalar(amount),width);
 double difference=subtract_memory(load_scalar(following),prior);
 double product=multiply_registers(ratio,difference);
 return store_scalar(add_memory(product,prior));
}

/* 1B3AC0 passes its PC24 half-color product directly to 212958. That
 * converter's own F32 probe is retained without narrowing the live product. */
uint32_t ssx3_native_original_ui_half_color(float input)
{return ssx3_native_pc24_integer_low_word(multiply_memory(load_scalar(input),0.5f));}

/* The line leaf uses a source FDIV, distinct from triangle FMUL0.5. */
uint32_t ssx3_native_original_ui_div2_color(float input)
{return ssx3_native_pc24_integer_low_word(divide_memory(load_scalar(input),2.0f));}
/* 1AF1EB retains the PC24 multiply until 212958's own F32 probe. */
uint32_t ssx3_native_original_ui_color_128(float input)
{return ssx3_native_pc24_integer_low_word(multiply_memory(load_scalar(input),128.0f));}
/* Source UI line positioning stores only after both ordered PC24 adds. */
float ssx3_native_original_ui_add3(float first,float second,float third)
{return store_scalar(add_memory(add_memory(load_scalar(first),second),third));}

/* 151B00 uses this order for the stored XYZ differences and its optional
 * direction. Keep each product and both additions at PC24 precision with
 * extended exponent; there is one source binary32 result store. */
float ssx3_native_original_dot3_zyx(const float left[3],const float right[3])
{
    double z=multiply_memory(load_scalar(left[2]),right[2]);
    double y=multiply_memory(load_scalar(left[1]),right[1]);
    double sum=add_registers(z,y);
    double x=multiply_memory(load_scalar(left[0]),right[0]);
    return store_scalar(add_registers(sum,x));
}

/* 151D70, through its callers' actual final F32 store. The ordered tests
 * preserve both short circuits; unordered comparisons raise original FCOM
 * invalid and continue. The quotient keeps its extended exponent. */
float ssx3_native_original_scene_light_fade(float first,float second)
{
    if(compare_memory(load_scalar(first),5000.0f)==SSX3_NUM_LESS)return 1.0f;
    enum ssx3_numeric_order order=compare_memory(load_scalar(second),3750.0f);
    if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)return 1.0f;
    double quotient=divide_memory(subtract_memory(load_scalar(second),3750.0f),1250.0f);
    if(is_nan(double_bits(quotient)))return store_scalar(quotient);
    double result;
    __asm__ volatile("subsd %2, %0":"=x"(result):"0"(1.0),"x"(quotient));
    return store_scalar(round_significand(result));
}

/* 151CC0 into 151FB0. Its argument is the stored reciprocal, not the
 * separately stored distance fade. Five finite F32 factors fit binary64's
 * exponent range; PC24 rounding is explicit, with only source F32 stores. */
float ssx3_native_original_scene_light_base(float reciprocal,int32_t exponent,float scale,float fade)
{
    float input=store_scalar(multiply_memory(load_scalar(reciprocal),100.0f));
    double power=1.0;
    if(compare_memory(load_scalar(input),1.0f)==SSX3_NUM_LESS&&exponent>=1&&exponent<=3){
        power=load_scalar(input);
        for(int32_t i=1;i<exponent;i++)power=multiply_memory(power,input);
    }
    power=multiply_memory(power,scale);
    return store_scalar(multiply_memory(power,fade));
}

/* General 151A90 is used only beyond 151D10's short 0..4 branches here.
 * The actual light owner supplies a signed-byte exponent. Both accumulator
 * and factor have real F32 stores each iteration; retain even the final
 * unused factor square, whose overflow/underflow exceptions are observable. */
static double scene_light_general_power(float input,int32_t exponent)
{
    if(ssx3_native_float_equal(input,0.0f))return load_scalar(0.0f);
    uint32_t magnitude=(uint32_t)exponent;
    if(exponent<0){
        input=store_scalar(divide_memory(load_scalar(1.0f),input));
        magnitude=0u-magnitude;
    }
    float accumulator=1.0f;
    while(magnitude){
        if(magnitude&1u)accumulator=store_scalar(multiply_memory(load_scalar(accumulator),input));
        magnitude>>=1;
        input=store_scalar(multiply_memory(load_scalar(input),input));
    }
    return load_scalar(accumulator);
}
float ssx3_native_original_scene_light_power_mul(float value,int32_t exponent,float base)
{
    double power;
    if((uint32_t)exponent<=4u){
        power=1.0;
        if(exponent){
            power=load_scalar(value);
            for(int32_t i=1;i<exponent;i++)power=multiply_memory(power,value);
        }
    }else power=scene_light_general_power(value,exponent);
    return store_scalar(multiply_memory(power,base));
}
float ssx3_native_original_scene_light_cone_mix(float cosine,float outer,float inner,float base)
{
    double numerator=subtract_memory(load_scalar(cosine),outer);
    double denominator=subtract_memory(load_scalar(inner),outer);
    double ratio=divide_registers(numerator,denominator);
    return store_scalar(multiply_memory(ratio,base));
}

float ssx3_native_original_light_z_basis(float z)
{
    double square=multiply_memory(load_scalar(z),z);
    return store_scalar(subtract_memory(multiply_memory(square,3.0f),1.0f));
}
float ssx3_native_original_light_xy_basis(float x,float y)
{
    double xx=multiply_memory(load_scalar(x),x);
    double yy=multiply_memory(load_scalar(y),y);
    return store_scalar(subtract_registers(xx,yy));
}
float ssx3_native_original_light_constant_add(float a,float k1,float b,float k2,float old)
{
    double first=multiply_memory(load_scalar(a),k1);
    double second=multiply_memory(load_scalar(b),k2);
    return store_scalar(add_memory(subtract_registers(first,second),old));
}
float ssx3_native_original_add_mul_f32(float a,float b,float scale)
{
    return store_scalar(multiply_memory(add_memory(load_scalar(a),b),scale));
}
void ssx3_native_original_setting_mix_pair(float parameter,const float previous[2],const float incoming[2],float output[2])
{
    /* 16E4A0 computes both common F32 terms once before its two fields. */
    float square=store_scalar(multiply_memory(load_scalar(parameter),parameter));
    float inverse=store_scalar(subtract_memory(load_scalar(1.0f),square));
    for(unsigned i=0;i<2;i++){
        double before=multiply_memory(load_scalar(inverse),previous[i]);
        double after=multiply_memory(load_scalar(square),incoming[i]);
        output[i]=store_scalar(add_registers(before,after));
    }
}
int32_t ssx3_native_original_setting_map_coordinate(float coordinate,float origin,float scale)
{
    double offset=subtract_memory(load_scalar(coordinate),origin);
    uint32_t word=ssx3_native_pc24_integer_low_word(multiply_memory(offset,scale));
    int32_t result;memcpy(&result,&word,sizeof result);return result;
}
float ssx3_native_original_setting_movement(const float previous[2],const float current[2],float elapsed)
{
    float dx=store_scalar(subtract_memory(load_scalar(previous[0]),current[0]));
    float dy=store_scalar(subtract_memory(load_scalar(previous[1]),current[1]));
    double yy=multiply_memory(load_scalar(dy),dy);
    double xx=multiply_memory(load_scalar(dx),dx);
    float squared=store_scalar(add_registers(yy,xx));
    float distance=ssx3_native_original_sqrt_f32(squared);
    return store_scalar(add_memory(load_scalar(distance),elapsed));
}

/* 1C7760 stores the PC24 sum and FSQRT result separately, then passes the
 * retained live-factor product through 212958. The source remainder is
 * signed; the matrix owner admits the resulting index against its backing. */
int32_t ssx3_native_original_radial_matrix_index(float x,float y,float factor)
{
    double xx=multiply_memory(load_scalar(x),x);
    double yy=multiply_memory(load_scalar(y),y);
    float sum=store_scalar(add_registers(xx,yy));
    float radius=ssx3_native_original_sqrt_f32(sum);
    uint32_t bits=ssx3_native_pc24_integer_low_word(multiply_memory(load_scalar(factor),radius));
    int32_t result;memcpy(&result,&bits,sizeof result);
    return result%8;
}

/* 1C74D0 retains the ordered PC24 product, quotient and sum until its one
 * F32 phase store. No reassociation or replacement multiply is permitted. */
float ssx3_native_original_mul_div_add_f32(float a,float b,float divisor,float addend)
{
    double product=multiply_memory(load_scalar(a),b);
    double quotient=divide_memory(product,divisor);
    return store_scalar(add_memory(quotient,addend));
}

/* 1A8E38 passes the retained PC24 quotient straight into 212958. */
uint32_t ssx3_native_original_divide_integer(float numerator,float denominator)
{return ssx3_native_pc24_integer_low_word(divide_memory(load_scalar(numerator),denominator));}

double ssx3_native_pc24_add_memory_extended(double value,float addend)
{return add_memory(value,addend);}

/* 1E48B keeps both ordered PC24 subtractions until one F32 store. */
float ssx3_native_original_sub_sub_f32(float initial,float first,float second)
{return store_scalar(subtract_memory(subtract_memory(load_scalar(initial),first),second));}

double ssx3_native_pc24_divide_registers(double numerator,double denominator)
{return divide_registers(numerator,denominator);}
