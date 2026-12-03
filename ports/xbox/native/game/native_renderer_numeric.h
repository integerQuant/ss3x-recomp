#ifndef SSX3_NATIVE_RENDERER_NUMERIC_H
#define SSX3_NATIVE_RENDERER_NUMERIC_H

#include <stdint.h>

/* Called once by a native thread owner: RNE, masked exceptions, SSE FTZ with
 * DAZ disabled. PC24 algorithms implement their gradual stores explicitly. */
int ssx3_native_numeric_thread_init(void);
int32_t ssx3_float_to_game_int(float);
/* 212958 integer low word from a retained PC24 stage; no prior F32
 * narrowing. The routine itself preserves the source temporary store. */
uint32_t ssx3_native_pc24_integer_low_word(double retained);
/* Source RNE FRNDINT, C0-conditioned +1, F32 store, then 212958. */
int32_t ssx3_native_original_ceil_i32_f32(float);
/* Source2093B0/20F793: RNE integral, GREATER-only -1, F32/212958. */
int32_t ssx3_native_original_floor_i32_f32(float);
/* Source floating floor stage without a subsequent212958 conversion. */
float ssx3_native_original_floor_f32(float);
/* Source2093B0: outputs correspond to ESI then EDI. */
void ssx3_native_original_rotation_pair(float,float *polynomial,float *root);
int ssx3_native_float_equal(float, float);
float ssx3_native_original_load_store_f32(float);
enum ssx3_numeric_order { SSX3_NUM_LESS, SSX3_NUM_EQUAL, SSX3_NUM_GREATER, SSX3_NUM_UNORDERED };
enum ssx3_numeric_order ssx3_native_original_compare_f32(float, float);
/* Ordered FCOM on retained PC24 stages, without a premature F32 store. */
enum ssx3_numeric_order ssx3_native_pc24_compare_registers(double,double);
enum ssx3_numeric_order ssx3_native_original_sub_compare(float, float, float);
enum ssx3_numeric_order ssx3_native_original_add_compare(float, float, float);
int ssx3_native_pc24_transform(float out[4], const float vector[4],
                               const float matrix[16]);
void ssx3_native_project_vector(float out[4], const float vector[4],
                                 const float matrix[16]);
float ssx3_native_original_mul_f32(float, float);
float ssx3_native_original_negate_f32(float);
float ssx3_native_original_mul3_f32(float, float, float);
float ssx3_native_original_mul_add_f32(float, float, float);
float ssx3_native_original_mul_sub_f32(float, float, float);
float ssx3_native_original_add_f32(float, float);
float ssx3_native_original_sub_f32(float, float);
float ssx3_native_original_sub_mul_f32(float, float, float);
float ssx3_native_original_input_calibrate(float value,float threshold);
int32_t ssx3_native_original_rumble_int(float strength);
float ssx3_native_original_frame_rate_smooth(float weight,int32_t frequency,float scale,int32_t iterations,float previous);
float ssx3_native_original_frame_rate_initial(int32_t frequency,float scale,int32_t iterations);
/* Native scalar algorithm stages allow real shared publications between the
 * original precision operations; there is no represented FP register file. */
double ssx3_native_pc24_sub_extended(float,float);
double ssx3_native_pc24_load_extended(float);
double ssx3_native_pc24_sub_memory_extended(double,float);
/* FSUBR m32 keeps register/memory NaN precedence as operands reverse. */
double ssx3_native_pc24_subtract_reverse_memory(double subtrahend,float minuend);
double ssx3_native_pc24_mul_extended(double,float);
double ssx3_native_pc24_divide_memory(double numerator,float denominator);
/* FDIVP between retained native numeric stages. */
double ssx3_native_pc24_divide_registers(double numerator,double denominator);
double ssx3_native_pc24_divide_reverse_memory(double denominator,float numerator);
double ssx3_native_pc24_mul_pair_extended(float,float);
double ssx3_native_pc24_add_registers(double left,double right);
double ssx3_native_pc24_sub_registers(double left,double right);
double ssx3_native_pc24_mul_registers(double left,double right);
/* Retained PC24 square root, without a premature F32 exponent/store. */
double ssx3_native_pc24_sqrt_extended(double value);
/* Store a retained PC24 stage, preserving its source F32 conversion. */
float ssx3_native_pc24_store_extended(double value);
float ssx3_native_pc24_div_store(double,float);
float ssx3_native_pc24_add_store(double,float);
/* Reconstructed CRT exp through the actual transition caller's F32 store. */
int ssx3_native_original_game_exp(float,float *,int *native_error);
/* Real binary64 argument used by native game expression operations. */
int ssx3_native_original_game_exp_f64(double,float *,int *native_error);
int ssx3_native_game_math_errno(void);
void ssx3_native_game_math_set_errno(int);
float ssx3_native_original_div_f32(float, float);
float ssx3_native_original_mul_div_f32(float, float, float);
float ssx3_native_original_div_mul_f32(float, float, float);
float ssx3_native_original_sub_mul_div_f32(float, float, float, float);
float ssx3_native_original_i32_f32(int32_t);
float ssx3_native_original_u32_f32(uint32_t);
float ssx3_native_original_project_axis(int32_t, float, float, float);
float ssx3_native_original_glyph_center(float, float, float, float);
int ssx3_native_original_sincos_f32(float, float *cosine, float *sine);
uint32_t ssx3_native_original_color_component(float);
uint32_t ssx3_native_original_ui_half_color(float);
uint32_t ssx3_native_original_ui_div2_color(float);
uint32_t ssx3_native_original_ui_color_128(float);
float ssx3_native_original_ui_add3(float,float,float);
/* Scene lighting: Z product, Y product, sum, X product, final sum/store. */
float ssx3_native_original_dot3_zyx(const float left[3],const float right[3]);
float ssx3_native_original_scene_light_fade(float first,float second);
float ssx3_native_original_scene_light_base(float reciprocal,int32_t exponent,float scale,float fade);
float ssx3_native_original_scene_light_power_mul(float value,int32_t exponent,float base);
float ssx3_native_original_scene_light_cone_mix(float cosine,float outer,float inner,float base);
float ssx3_native_original_light_z_basis(float z);
float ssx3_native_original_light_xy_basis(float x,float y);
float ssx3_native_original_light_constant_add(float a,float k1,float b,float k2,float old);
float ssx3_native_original_add_mul_f32(float a,float b,float scale);
void ssx3_native_original_setting_mix_pair(float parameter,const float previous[2],const float incoming[2],float output[2]);
int32_t ssx3_native_original_setting_map_coordinate(float coordinate,float origin,float scale);
float ssx3_native_original_setting_movement(const float previous[2],const float current[2],float elapsed);
void ssx3_native_game_color(const float input[4], uint8_t rgba[4]);
uint8_t ssx3_native_strip_grid_alpha(uint8_t, float);
void ssx3_native_original_orthographic(float out[16], float left, float right,
    float bottom, float top, float near_depth, float far_depth);
/* Source249633: actual half-angle stores and retained cotangent/depth. */
int ssx3_native_original_perspective(float out[16],float field_of_view,float aspect,float near_depth,float far_depth);
float ssx3_native_original_cos_f32(float);
float ssx3_native_original_sin_f32(float);
float ssx3_native_original_sqrt_f32(float);
float ssx3_native_original_one_minus_square(float);
float ssx3_native_original_depth_fade(float depth, float high, float low);
void ssx3_native_original_linear_fog(float start,float end,float fallback,float out[2]);
float ssx3_native_original_lod_bias(float stage_bias,float device_bias);
int32_t ssx3_native_original_weather_count(const float displacement[3],float divisor,float metric,float density);
int32_t ssx3_native_original_weather_seed(float x,float y,float z);
float ssx3_native_original_sub_product(float initial,float count,float step);
float ssx3_native_original_add_div_f32(float left,float right,float denominator);
float ssx3_native_original_ui_curve_lerp(int32_t elapsed,uint16_t span,int16_t next,int16_t previous);
int32_t ssx3_native_original_doubled_product_int(float left,float right);
float ssx3_native_original_interval_debt(float interval,float elapsed,float debt);
int32_t ssx3_native_original_sum_int(float left,float right);
/* Shared process 60 Hz clock: admitted finite positive interval/remainder. */
int32_t ssx3_native_original_clock_step(float interval,float *remainder);
void ssx3_native_sse_add4(float out[4], const float left[4], const float right[4]);
void ssx3_native_sse_sub4(float out[4], const float left[4], const float right[4]);

/* 1C7760: source signed remainder; negative indices require real owner
 * admission rather than wrapping to a different process matrix. */
int32_t ssx3_native_original_radial_matrix_index(float x,float y,float factor);
float ssx3_native_original_mul_div_add_f32(float a,float b,float divisor,float addend);
uint32_t ssx3_native_original_divide_integer(float numerator,float denominator);
double ssx3_native_pc24_add_memory_extended(double value,float addend);
float ssx3_native_original_sub_sub_f32(float initial,float first,float second);
#endif
