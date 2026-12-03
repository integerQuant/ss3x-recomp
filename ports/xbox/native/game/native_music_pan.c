#include "native_music_pan.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

static float f32(uint32_t bits){float value;memcpy(&value,&bits,sizeof(value));return value;}
static double mul(double a,double b){return ssx3_native_pc24_mul_registers(a,b);}
static double add(double a,double b){return ssx3_native_pc24_add_registers(a,b);}
static double sub(double a,double b){return ssx3_native_pc24_sub_registers(a,b);}
static double load(float a){return ssx3_native_pc24_load_extended(a);}
/* 197740 and 1977C0, for the admitted [0,pi/2] angle produced by the
 * five-position source layout. No host trigonometric approximation. */
static float cosine(float angle)
{
 double x=load(angle),a=mul(x,x),b=mul(a,a),c=mul(b,a),d=mul(b,b);
 double y=sub(load(1.0f),mul(a,load(f32(0x3f000000u))));
 y=add(y,mul(b,load(f32(0x3d2aaaabu))));
 y=sub(y,mul(c,load(f32(0x3ab60b61u))));
 y=add(y,mul(d,load(f32(0x37d00d01u))));
 y=sub(y,mul(mul(d,a),load(f32(0x3493f27eu))));
 y=add(y,mul(mul(c,c),load(f32(0x310f76c8u))));
 return ssx3_native_pc24_store_extended(y);
}
static float sine(float angle)
{
 double x=load(angle),a=mul(x,x),b=mul(a,x),c=mul(b,a),d=mul(c,a),e=mul(d,a);
 double x11=mul(e,a);float x11_store=ssx3_native_pc24_store_extended(x11);
 double y=sub(x,mul(b,load(f32(0x3e2aaaabu))));
 y=add(y,mul(c,load(f32(0x3c088885u))));
 y=sub(y,mul(d,load(f32(0x39500d01u))));
 y=add(y,mul(e,load(f32(0x3638ef1du))));
 y=sub(y,mul(load(x11_store),load(f32(0x32d7322bu))));
 y=add(y,mul(mul(load(x11_store),a),load(f32(0x2f309211u))));
 return ssx3_native_pc24_store_extended(y);
}
static float angle_for(int32_t base,int32_t value,int32_t other)
{
 float scale=f32(0x38c910a4u),half_pi=f32(0x3fc90fdbu);
 double a=mul(load((float)base),load(scale));
 double b=mul(load((float)value),load(scale));
 double numerator=sub(b,a);
 double c=mul(load((float)other),load(scale));
 double denominator=sub(c,a);
 return ssx3_native_pc24_store_extended(mul(ssx3_native_pc24_divide_registers(numerator,denominator),load(half_pi)));
}
static uint8_t gain_byte(float value)
{
 float scaled=ssx3_native_original_mul_f32(value,f32(0x477fff00u));
 int32_t integer=_mm_cvtss_si32(_mm_set_ss(scaled));
 return (uint8_t)(integer>>8);
}
static void pair(uint8_t table[5][256],unsigned column,unsigned first,unsigned second,float angle)
{
 /* Source invokes sine first and stores it, then cosine, before scaling. */
 float s=sine(angle),c=cosine(angle);
 table[first][column]=gain_byte(s);table[second][column]=gain_byte(c);
}
int ssx3_native_music_pan_five(uint8_t output[5][256],const uint16_t p[5])
{
 if(!output||!p||p[0]!=0)return EINVAL;
 for(unsigned i=1;i<5;i++)if(p[i]<=p[i-1]||p[i]==65535)return ENOTSUP;
 uint8_t table[5][256]={{0}};
 for(unsigned col=0;col<256;col++){
  int32_t a=(int32_t)(col<<8);
  if(a<=p[0]){pair(table,col,0,1,angle_for(p[1],a,p[0]));continue;}
  if(a>=p[4]){pair(table,col,0,4,angle_for((int32_t)p[4]-65535,a-65535,p[0]));continue;}
  for(unsigned i=0;i<4;i++)if(a>=p[i]&&a<=p[i+1])pair(table,col,i,i+1,angle_for(p[i+1],a,p[i]));
 }
 memcpy(output,table,sizeof table);return 0;
}
