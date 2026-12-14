#include "frontend/scenes/lighting.h"
#include "frontend/scenes/direction.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
#include <xmmintrin.h>
static float from_bits(uint32_t bits)
{float value;memcpy(&value,&bits,sizeof value);return value;}
static __m128 mul4(__m128 a,__m128 b)
{__asm__ volatile("mulps %1,%0":"+x"(a):"x"(b));return a;}
static __m128 add4(__m128 a,__m128 b)
{__asm__ volatile("addps %1,%0":"+x"(a):"x"(b));return a;}
/* 5A750: source stores the fourth row after every term, and loads/stores the
 * translation coordinates in W,Z,Y,X order before each SSE product. */
static void append_translation(float matrix[16],const float position[4])
{
 __m128 row=_mm_loadu_ps(matrix+12);
 float v=ssx3_native_original_load_store_f32(position[3]);
 row=mul4(row,_mm_set1_ps(v));_mm_storeu_ps(matrix+12,row);
 for(int i=2;i>=0;i--) {
  v=ssx3_native_original_load_store_f32(position[i]);
  __m128 term=mul4(_mm_loadu_ps(matrix+4*i),_mm_set1_ps(v));
  row=add4(term,row);_mm_storeu_ps(matrix+12,row);
 }
}
/* 1B52A0: process inputs are actual live camera, world vectors and intensity.
 * The RSQRTPS estimate in direction_prepare remains subject to Xbox/host
 * hardware qualification; this candidate must remain inactive until joined. */
int ssx3_menu_lighting_add_camera_direction(struct ssx3_renderer *r,
 struct ssx3_quadratic_lighting *destination,const float point[4],float scale,
 const float *directional_intensity)
{
 if(!r||!r->owner||!r->owner->world||!r->camera||!destination||!point||!directional_intensity)return 0;
 struct ssx3_render_world *world=r->owner->world;
 struct ssx3_quadratic_lighting directional={0};
 /* The original constructs only alpha lanes, then rotates channel 3. */
 directional.constant[3]=ssx3_native_original_mul_sub_f32(0.0f,from_bits(0x3f62dfc6u),from_bits(0xbefda72au));
 float zero=ssx3_native_original_mul_f32(0.0f,from_bits(0x3edbab86u));
 directional.squared[0][3]=zero;
 directional.squared[1][3]=ssx3_native_original_negate_f32(zero);
 zero=ssx3_native_original_add_f32(zero,zero);
 for(unsigned i=0;i<3;i++)directional.cross_xy_zx_yz[i][3]=zero;
 zero=ssx3_native_original_mul_f32(0.0f,from_bits(0x3f02fc69u));
 zero=ssx3_native_original_add_f32(zero,zero);
 directional.linear[1][3]=directional.linear[2][3]=zero;
 directional.squared[2][3]=from_bits(0xbfbe3d71u);
 directional.linear[0][3]=from_bits(0x3e5193dbu);
 float camera_point[4],plane[4],horizontal,elevation;
 ssx3_menu_direction_prepare(camera_point,plane,&horizontal,&elevation,
   world->zero_vector,r->camera->first_transform,point);
 float heading=ssx3_menu_direction_heading(plane,horizontal,world->unit_axes[0]);
 float matrix[16];memcpy(matrix,world->identity_matrix,sizeof matrix);
 append_translation(matrix,camera_point);
 if(!ssx3_native_matrix_rotate_axis(matrix,world->unit_axes[1],ssx3_native_original_negate_f32(elevation),world->homogeneous_origin))return 0;
 if(!ssx3_native_matrix_rotate_axis(matrix,world->unit_axes[2],ssx3_native_original_negate_f32(heading),world->homogeneous_origin))return 0;
 float transposed[16];
 for(unsigned i=0;i<4;i++)for(unsigned j=0;j<4;j++)transposed[i*4+j]=matrix[j*4+i];
 /* The only native consumer of the original lazy constant 379760. */
 static const float basis[16]={0,0,1,0, -1,0,0,0, 0,1,0,0, 0,0,0,1};
 float product[16],rotation[9];ssx3_matrix_multiply(product,basis,transposed);
 for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)rotation[i*3+j]=product[i*4+j];
 ssx3_menu_lighting_rotate_alpha(&directional,rotation);
 float strength=ssx3_native_original_mul_f32(*directional_intensity,scale);
 ssx3_menu_lighting_add_alpha(destination,&directional,strength);
 return 1;
}
