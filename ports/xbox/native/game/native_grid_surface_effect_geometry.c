#include "native_grid_surface_effect_geometry.h"
#include "native_grid_object_quad.h"
#include "native_renderer_numeric.h"
#include <errno.h>
/* 1D8C70 spills each multiply/add while bilinearly expanding the real quad. */
static float blend4(float a,float b,float c,float d,float x,float y)
{
 float inverse_x=ssx3_native_original_sub_f32(1.0f,x);
 float inverse_y=ssx3_native_original_sub_f32(1.0f,y);
 float top=ssx3_native_original_add_f32(ssx3_native_original_mul_f32(a,inverse_x),ssx3_native_original_mul_f32(b,x));
 float bottom=ssx3_native_original_add_f32(ssx3_native_original_mul_f32(c,inverse_x),ssx3_native_original_mul_f32(d,x));
 return ssx3_native_original_add_f32(ssx3_native_original_mul_f32(top,inverse_y),ssx3_native_original_mul_f32(bottom,y));
}
/* The color path keeps each PC24 intermediate live until its final store;
 * 1D9125 adds the lower-row term before the upper-row term. */
static float blend_color(float a,float b,float c,float d,float x,float y)
{
 float inverse_x=ssx3_native_original_sub_f32(1.0f,x);
 float inverse_y=ssx3_native_original_sub_f32(1.0f,y);
 double lower=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(d,x),
  ssx3_native_pc24_mul_pair_extended(inverse_x,c));
 lower=ssx3_native_pc24_mul_extended(lower,y);
 double upper=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(b,x),
  ssx3_native_pc24_mul_pair_extended(inverse_x,a));
 upper=ssx3_native_pc24_mul_extended(upper,inverse_y);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(lower,upper));
}
int ssx3_surface_effect_geometry_initial(struct ssx3_surface_effect_geometry *g,
 const struct ssx3_grid_object_quad *q,size_t rows)
{
 if(!g||!q||(rows!=2&&rows!=5))return EINVAL;g->rows=rows;
 for(size_t j=0;j<rows;j++)for(size_t i=0;i<8;i++){
  float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended((float)i),7.0f));
  float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended((float)j),(float)(rows-1)));
  size_t n=j*8+i;for(unsigned k=0;k<3;k++)g->positions[n][k]=blend4(q->position[0][k],q->position[1][k],q->position[2][k],q->position[3][k],x,y);
  for(unsigned k=0;k<2;k++)g->uv[n][k]=blend4(q->uv[0][k],q->uv[1][k],q->uv[2][k],q->uv[3][k],x,y);
  g->colors[n][0]=1.0f;for(unsigned k=1;k<4;k++)g->colors[n][k]=blend_color(q->color[0][k],q->color[1][k],q->color[2][k],q->color[3][k],x,y);
 }
 return 0;
}

#include "native_grid_surface_effect.h"
#include <string.h>
static float stored_product2(float a,float b){return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(a,b));}
static float stored_product3(float a,float b,float c)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_mul_pair_extended(a,b),c));}
static float average(float a,float b)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(a),b),2.0f));}
static unsigned trig_index(float angle)
{
 double v=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(angle),256.0f);
 v=ssx3_native_pc24_divide_memory(v,0x1.921fb6p+1f);
 return ssx3_native_pc24_integer_low_word(v)&511u;
}
static float phase_angle(float phase)
{return stored_product2(phase,-0x1.921fb6p+2f);}
static float local_angle(float x,float scale,float phase)
{
 double v=ssx3_native_pc24_mul_pair_extended(x,scale);
 v=ssx3_native_pc24_mul_extended(v,0x1.921fb6p+2f);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(v,phase));
}
/* 1D8430 consumes the process sine table and live manager strength. It also
 * preserves the Source locked-first-row output cursor when flag2 is set. */
int ssx3_surface_effect_geometry_animate(const struct ssx3_surface_effect_geometry *g,
 const struct ssx3_surface_effect_configuration *c,const float phase[4],float current,
 float wave,const float sine[640],float out[40][3])
{
 if(!g||!c||!phase||!sine||!out||(g->rows!=2&&g->rows!=5))return EINVAL;
 /* Source leaves eight output positions unwritten when this flag locks row 0. */
 if(c->flags[2])return ENOTSUP;
 double weight=ssx3_native_pc24_sub_extended(1.0f,c->scalar);
 weight=ssx3_native_pc24_mul_extended(weight,current);
 float w=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(weight,c->scalar));
 float inverse_w=ssx3_native_original_sub_f32(1.0f,w),amplitude[4],angle_phase[4];
 for(unsigned k=0;k<4;k++){amplitude[k]=stored_product2(w,c->low[k]);angle_phase[k]=phase_angle(phase[k]);}
 int both=c->flags[0]&&c->flags[1],neither=!c->flags[0]&&!c->flags[1];
 float offsets[8][3],acc0=0.0f,acc1=0.0f;
 for(unsigned i=0;i<8;i++){
  float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended((float)i),7.0f));
  float factor=x;if(neither)factor=1.0f;else if(both&&ssx3_native_original_compare_f32(x,0.5f)==SSX3_NUM_GREATER)factor=ssx3_native_original_sub_f32(1.0f,x);
  unsigned dest=!both&&c->flags[1]==1?7-i:i;
  float x_circle=stored_product2(x,0x1.921fb6p+2f);
  for(unsigned k=0;k<2;k++){
   double v=ssx3_native_pc24_mul_pair_extended(x_circle,c->high[k]);
   float angle=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(v,angle_phase[k]));
   unsigned ix=trig_index(angle);float *acc=k?&acc1:&acc0;
   if(!both){double term=ssx3_native_pc24_mul_pair_extended(wave,amplitude[k]);term=ssx3_native_pc24_mul_extended(term,sine[ix+128]);term=ssx3_native_pc24_mul_extended(term,factor);
    *acc=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(term,*acc));}
   float x_part=stored_product3(amplitude[k],sine[ix],factor);
   if(!k){offsets[dest][0]=x_part;offsets[dest][1]=*acc;offsets[dest][2]=0.0f;}
   else{offsets[dest][0]=ssx3_native_original_add_f32(x_part,offsets[dest][0]);
    offsets[dest][1]=ssx3_native_original_add_f32(*acc,offsets[dest][1]);
    offsets[dest][2]=ssx3_native_original_add_f32(offsets[dest][2],0.0f);}
  }
  for(unsigned k=0;k<3;k++){
   float a=stored_product2(stored_product2(factor,c->vector0[k]),inverse_w);
   float b=stored_product2(stored_product2(factor,c->vector1[k]),w);
   offsets[dest][k]=ssx3_native_original_add_f32(ssx3_native_original_add_f32(a,b),offsets[dest][k]);
  }
 }
 size_t cursor=0;
 for(size_t row=0;row<g->rows;row++)for(unsigned col=0;col<8;col++){
  float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended((float)row),(float)(g->rows-1)));
  float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended((float)col),7.0f));
  float factor=x;
  if(both){if(ssx3_native_original_compare_f32(x,0.5f)==SSX3_NUM_GREATER)factor=ssx3_native_original_sub_f32(1.0f,x);}
  else if(c->flags[1]==1){x=ssx3_native_original_sub_f32(1.0f,x);factor=ssx3_native_original_sub_f32(1.0f,factor);}
  else if(neither)factor=1.0f;
  if(c->flags[2]&&ssx3_native_original_compare_f32(y,0.0f)==SSX3_NUM_EQUAL){memcpy(out[cursor],g->positions[cursor],sizeof out[cursor]);continue;}
  out[cursor][0]=ssx3_native_original_add_f32(offsets[col][0],g->positions[cursor][0]);
  out[cursor][1]=ssx3_native_original_add_f32(g->positions[cursor][1],offsets[col][1]);
  out[cursor][2]=ssx3_native_original_add_f32(offsets[col][2],g->positions[cursor][2]);
  if(ssx3_native_original_compare_f32(x,0.0f)==SSX3_NUM_GREATER){
   for(unsigned k=2;k<4;k++)if(ssx3_native_original_compare_f32(amplitude[k],0.01f)==SSX3_NUM_GREATER){
    float a=average(x,y),b=average(factor,y);float angle=local_angle(a,c->high[k],angle_phase[k]);unsigned ix=trig_index(angle);
    float sx=k==2?stored_product2(sine[ix],amplitude[k]):0.0f;float dx=k==2?stored_product2(sx,factor):stored_product3(sine[ix],amplitude[k],factor);
    float dy=stored_product3(sine[ix+128],b,amplitude[k]);
    float dz;
    if(k==2)dz=stored_product2(sx,y);
    else {double z=ssx3_native_pc24_sub_extended(1.0f,y);z=ssx3_native_pc24_mul_extended(z,sine[ix]);
     dz=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(z,amplitude[k]));}
    out[cursor][0]=ssx3_native_original_add_f32(dx,out[cursor][0]);
    out[cursor][1]=ssx3_native_original_add_f32(dy,out[cursor][1]);
    out[cursor][2]=ssx3_native_original_add_f32(dz,out[cursor][2]);
   }
  }
  cursor++;
 }
 return 0;
}
