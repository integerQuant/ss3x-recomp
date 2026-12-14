#include "gameplay/hud/draw.h"
#include "gameplay/hud/layout.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/layout.h"
#include "frontend/ui/textures.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/commands/strip_producer.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

static int glow_strip(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const float color[4],float x,float y,float width,float height,float u0,float v0,float u1,float v1)
{
 int32_t a=(int32_t)ssx3_native_original_ui_color_128(color[0]);
 int32_t red=(int32_t)ssx3_native_original_ui_color_128(color[1]);
 int32_t green=(int32_t)ssx3_native_original_ui_color_128(color[2]);
 int32_t blue=(int32_t)ssx3_native_original_ui_color_128(color[3]);
 float right=ssx3_native_original_add_f32(x,width),bottom=ssx3_native_original_add_f32(y,height);
 struct ssx3_native_strip_vertex vertices[8];unsigned count=4;
 vertices[0]=(struct ssx3_native_strip_vertex){u0,v0,red,green,blue,a,{x,y,0}};
 vertices[1]=(struct ssx3_native_strip_vertex){u1,v0,red,green,blue,a,{right,y,0}};
 if(ssx3_native_original_compare_f32(height,72.0f)==SSX3_NUM_GREATER){
  float mid=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
   ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(v0),ssx3_native_pc24_load_extended(v1)),0.5f));
  float first=ssx3_native_original_add_f32(y,36.0f),last=ssx3_native_original_sub_f32(bottom,36.0f);
  vertices[2]=(struct ssx3_native_strip_vertex){u0,mid,red,green,blue,a,{x,first,0}};
  vertices[3]=(struct ssx3_native_strip_vertex){u1,mid,red,green,blue,a,{right,first,0}};
  vertices[4]=(struct ssx3_native_strip_vertex){u0,mid,red,green,blue,a,{x,last,0}};
  vertices[5]=(struct ssx3_native_strip_vertex){u1,mid,red,green,blue,a,{right,last,0}};
  vertices[6]=(struct ssx3_native_strip_vertex){u0,v1,red,green,blue,a,{x,bottom,0}};
  vertices[7]=(struct ssx3_native_strip_vertex){u1,v1,red,green,blue,a,{right,bottom,0}};count=8;
 }else{
  vertices[2]=(struct ssx3_native_strip_vertex){u0,v1,red,green,blue,a,{x,bottom,0}};
  vertices[3]=(struct ssx3_native_strip_vertex){u1,v1,red,green,blue,a,{right,bottom,0}};
 }
 ssx3_native_produce_strip(r,banks,count,vertices);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

int ssx3_hud_meter_glow(struct ssx3_hud_notice *h,struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const float source_color[4],float x,float y,float width,float height,float phase,float scale_x,float scale_y,
 float minimum,float maximum)
{
 if(!h||!r||!r->current_draw_state||!banks||!source_color)return EINVAL;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(phase,1.0f);
 if(order==SSX3_NUM_GREATER||order==SSX3_NUM_UNORDERED)phase=ssx3_native_original_sub_f32(2.0f,phase);
 uint16_t selector=(uint16_t)(uint32_t)h->source_474;
 memcpy(&r->current_draw_state->texture_id[0],&selector,sizeof selector);
 double blend=ssx3_native_pc24_sub_extended(maximum,minimum);
 blend=ssx3_native_pc24_mul_extended(blend,phase);
 blend=ssx3_native_pc24_add_memory_extended(blend,minimum);
 float color[4];memcpy(color,source_color,sizeof color);
 color[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(blend,color[0]));
 double dx=ssx3_native_pc24_sub_extended(scale_x,1.0f);
 dx=ssx3_native_pc24_mul_extended(dx,width);float dw=ssx3_native_pc24_store_extended(dx);
 double dy=ssx3_native_pc24_sub_extended(scale_y,1.0f);
 dy=ssx3_native_pc24_mul_extended(dy,height);float dh=ssx3_native_pc24_store_extended(dy);
 x=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(dw,0.5f),x));
 y=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(dh,0.5f),y));
 width=ssx3_native_original_add_f32(width,dw);height=ssx3_native_original_add_f32(height,dh);
 if(ssx3_native_original_compare_f32(width,72.0f)!=SSX3_NUM_GREATER)
  return glow_strip(r,banks,color,x,y,width,height,h->source_484,h->source_480,h->source_488,h->source_48c);
 float mid=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(h->source_488),ssx3_native_pc24_load_extended(h->source_484)),0.5f));
 int e=glow_strip(r,banks,color,x,y,36.0f,height,h->source_484,h->source_480,mid,h->source_48c);if(e)return e;
 x=ssx3_native_original_add_f32(x,36.0f);
 float middle=ssx3_native_original_sub_f32(width,72.0f);
 e=glow_strip(r,banks,color,x,y,middle,height,mid,h->source_480,mid,h->source_48c);if(e)return e;
 x=ssx3_native_original_add_f32(x,middle);
 return glow_strip(r,banks,color,x,y,36.0f,height,mid,h->source_480,h->source_488,h->source_48c);
}

static int meter_segment(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_ui_texture_element *texture,float x,float y,float right,float bottom,
 int32_t red,int32_t green,int32_t blue,int32_t alpha,const float *upper_v)
{
 if(!texture)return ENODATA;
 uint16_t selector=(uint16_t)(uint32_t)texture->texture_selector;
 memcpy(&r->current_draw_state->texture_id[0],&selector,sizeof selector);
 float u0=texture->coordinate[1],u1=texture->coordinate[2],v0=upper_v?*upper_v:texture->coordinate[0],v1=texture->coordinate[3];
 struct ssx3_native_strip_vertex vertices[4]={
  {u0,v0,red,green,blue,alpha,{x,y,0}},{u1,v0,red,green,blue,alpha,{right,y,0}},
  {u0,v1,red,green,blue,alpha,{x,bottom,0}},{u1,v1,red,green,blue,alpha,{right,bottom,0}}};
 ssx3_native_produce_strip(r,banks,4,vertices);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

int ssx3_hud_meter_fraction(struct ssx3_hud_notice *h,unsigned view,unsigned row,unsigned group,float factor,float fraction,const float color[4],
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,float bounds[4],const struct ssx3_hud_draw_scope *scope)
{
 if(!scope||!scope->layouts||!h||!h->game||!h->game->views||!r||!r->current_draw_state||!banks||!color)return EINVAL;
 const struct ssx3_hud_layout *layout=&scope->layouts[row];
 float position[2]={ssx3_native_original_i32_f32(layout->position[0]),ssx3_native_original_i32_f32(layout->position[1])};
 float size[2]={layout->size[0]>=0?ssx3_native_original_i32_f32(layout->size[0]):0.0f,
  layout->size[1]>=0?ssx3_native_original_i32_f32(layout->size[1]):0.0f};
 float sx=ssx3_native_original_mul_f32(layout->scale[0],factor),sy=ssx3_native_original_mul_f32(layout->scale[1],1.0f);
 size[0]=ssx3_native_original_mul_f32(size[0],sx);size[1]=ssx3_native_original_mul_f32(size[1],sy);
 float gauge=scope->active_views==1?h->source_53c:h->source_544;
 const int32_t *count=scope->active_views==1?&h->source_540:&h->source_548;
 sy=ssx3_native_original_mul_f32(sy,gauge);
 int horizontal=layout->horizontal;
 if(view&1u){position[0]=ssx3_native_original_sub_f32(640.0f,position[0]);if(!(view&2u))horizontal=-horizontal;}
 for(unsigned j=0;j<2;j++){
  int alignment=j?layout->vertical:horizontal;
  if(alignment>=0){double extent=ssx3_native_pc24_mul_pair_extended(size[j],1.0f);
   if(!alignment)extent=ssx3_native_pc24_mul_extended(extent,0.5f);
   position[j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(extent,position[j]));
  }
 }
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|((uint32_t)(int32_t)layout->sort<<26);
 int32_t alpha=(int32_t)ssx3_native_original_ui_color_128(color[0]);
 int32_t red=(int32_t)ssx3_native_original_ui_color_128(color[1]);
 int32_t green=(int32_t)ssx3_native_original_ui_color_128(color[2]);
 int32_t blue=(int32_t)ssx3_native_original_ui_color_128(color[3]);
 int full=ssx3_native_original_compare_f32(fraction,1.0f)==SSX3_NUM_EQUAL;
 if(bounds){bounds[0]=position[0];bounds[1]=position[1];bounds[2]=size[0];bounds[3]=size[1];}
 float end=ssx3_native_original_add_f32(position[1],size[1]);
 float limit=position[1];
 if(!full){double remaining=ssx3_native_pc24_sub_extended(1.0f,fraction);
  remaining=ssx3_native_pc24_mul_extended(remaining,size[1]);
  limit=ssx3_native_pc24_add_store(remaining,position[1]);
  if(bounds){bounds[1]=limit;bounds[3]=ssx3_native_original_sub_f32(end,limit);}
 }
 float segment=ssx3_native_original_mul_f32(sy,23.0f);
 float right=ssx3_native_original_add_f32(position[0],size[0]);
 int32_t segments=*count>0?*count:0;
 for(int32_t j=-1;j<=segments;j++){
  unsigned slot=j<0?2u:j==segments?0u:1u;
  const struct ssx3_ui_texture_element *texture=h->meter_slots[group*3+slot];if(!texture)return ENODATA;
  float length=slot==0?ssx3_native_original_mul_f32(sy,31.0f):segment;
  float start=ssx3_native_original_sub_f32(end,length);float clipped=start,uv=texture->coordinate[0];int finish=0;
  if(!full){enum ssx3_numeric_order order=ssx3_native_original_compare_f32(start,limit);
   if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){
    double uv_delta=ssx3_native_pc24_sub_extended(texture->coordinate[3],texture->coordinate[0]);
    double delta=ssx3_native_pc24_sub_extended(limit,start);
    delta=ssx3_native_pc24_mul_registers(uv_delta,delta);
    delta=ssx3_native_pc24_divide_memory(delta,length);
    uv=ssx3_native_pc24_add_store(delta,texture->coordinate[0]);clipped=limit;finish=1;
   }
  }
  int e=meter_segment(r,banks,texture,position[0],clipped,right,end,red,green,blue,alpha,finish?&uv:NULL);if(e)return e;
  if(finish)return 0;end=start;
 }
 return 0;
}

int ssx3_hud_meter_full(struct ssx3_hud_notice *h,unsigned view,unsigned row,unsigned group,float factor,const float color[4],
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,float bounds[4],const struct ssx3_hud_draw_scope *scope)
{
 return ssx3_hud_meter_fraction(h,view,row,group,factor,1.0f,color,r,banks,bounds,scope);
}
