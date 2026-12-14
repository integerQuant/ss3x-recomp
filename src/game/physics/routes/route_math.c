#include "physics/routes/route_math.h"
#include "grid/motion/path.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>
static void multiply(const float matrix[16],const float weight[4],float out[4])
{
 __m128 v=_mm_mul_ps(_mm_loadu_ps(matrix),_mm_set1_ps(weight[0]));
 v=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(matrix+4),_mm_set1_ps(weight[1])),v);
 v=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(matrix+8),_mm_set1_ps(weight[2])),v);
 v=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(matrix+12),_mm_set1_ps(weight[3])),v);
 _mm_storeu_ps(out,v);
}
void ssx3_player_curve_sample(const float matrix[16],float t,float out[4])
{
 float square=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(t,t));
 float cube=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(square,t));
 float w[4]={cube,square,t,1.0f};multiply(matrix,w,out);
}
void ssx3_player_curve_tangent(const float matrix[16],float t,float out[4])
{
 double sq=ssx3_native_pc24_mul_pair_extended(t,t);
 float triple=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(sq,3.0f));
 double d=ssx3_native_pc24_load_extended(t);
 float twice=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(d,d));
 float w[4]={triple,twice,1.0f,0.0f};multiply(matrix,w,out);
}

void ssx3_player_route_sample(const struct ssx3_grid_path_node *node,float t,float out[4])
{ssx3_player_curve_sample(node->coefficients,t,out);}
void ssx3_player_route_tangent(const struct ssx3_grid_path_node *node,float t,float out[4])
{ssx3_player_curve_tangent(node->coefficients,t,out);}
