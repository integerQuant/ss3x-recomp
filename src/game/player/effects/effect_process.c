#include "player/effects/effect_process.h"
#include "scripts/actions/math.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
void ssx3_player_effect_process_initialize(struct ssx3_player_effect_process *p)
{
 static const uint32_t tint[4]={0x3f800000u,0x3f0ccccdu,0x3f08f5c3u,0x3f0ccccdu};
 memset(p,0,sizeof *p);memcpy(p->surface_tint,tint,sizeof tint);
 for(unsigned i=0;i<4;i++)p->mode_color[i]=p->mode_ambient[i]=1;
 static const uint32_t limits[3]={0x3dcccccdu,0x3ee66666u,0x3f19a14eu};
 memcpy(&p->luminance_first,&limits[0],4);memcpy(&p->luminance_second,&limits[1],4);
 memcpy(&p->luminance_power,&limits[2],4);
 const uint32_t smoothing=0x3f666666u;memcpy(&p->color_smoothing,&smoothing,4);
 p->lighting_smoothing=0.5f;
 p->blend_rate=0.1f;p->contact_depth_minimum=2.0f;p->transition_pending=1;
 p->selected_section=UINT32_MAX;
}
/* 1493F0 updates both the live byte and148210's distinct integer tuning
 * property. Neither is a renderer compatibility register. */
void ssx3_player_effect_set_course_auto(struct ssx3_player_effect_process *p,uint8_t value)
{p->course_auto=value;p->course_auto_setting=value!=0;}
int32_t *ssx3_player_effect_course_auto_setting(struct ssx3_player_effect_process *p)
{return &p->course_auto_setting;}
/* 148070 copies the actual native palette name; NULL disables its override. */
void ssx3_player_effect_override_palette(struct ssx3_player_effect_process *p,
 const struct ssx3_scene_setting_name *name)
{p->override_enabled=name!=NULL;if(name)p->override_name=*name;}
void ssx3_player_effect_blend_color(struct ssx3_player_effect_process_record *r,
 const float color[4],const float ambient[4],float amount)
{
 float inverse=ssx3_native_original_sub_f32(1,amount),next[4];
 for(unsigned i=0;i<4;i++) {
  float old=ssx3_native_original_mul_f32(inverse,r->color[i]);
  float incoming=ssx3_native_original_mul_f32(amount,color[i]);
  next[i]=ssx3_native_original_add_f32(old,incoming);
 }
 memcpy(r->color,next,sizeof next);
 for(unsigned i=0;i<4;i++) {
  float old=ssx3_native_original_mul_f32(inverse,r->ambient[i]);
  float incoming=ssx3_native_original_mul_f32(amount,ambient[i]);
  next[i]=ssx3_native_original_add_f32(old,incoming);
 }
 memcpy(r->ambient,next,sizeof next);
}
void ssx3_player_effect_smooth_color(struct ssx3_player_effect_process *p,unsigned player,
 const float color[4],const float ambient[4],uint8_t immediate)
{ssx3_player_effect_blend_color(&p->records[player],color,ambient,immediate?1.0f:p->color_smoothing);}
int ssx3_player_effect_luminance(const struct ssx3_player_effect_process *p,const float color[4],float *out,int *native_error)
{
 if(!p||!color||!out||!native_error)return EINVAL;
 *native_error=0;
 static const uint32_t bits[3]={0x3e991687u,0x3f1645a2u,0x3de978d5u};
 float coefficients[3];memcpy(coefficients,bits,sizeof bits);
 float value=ssx3_native_original_dot3_zyx(color+1,coefficients);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->luminance_first,p->luminance_second);
 float lo=order==SSX3_NUM_LESS?p->luminance_first:p->luminance_second;
 float hi=order==SSX3_NUM_LESS?p->luminance_second:p->luminance_first;
 order=ssx3_native_original_compare_f32(value,lo);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){*out=0;return 0;}
 order=ssx3_native_original_compare_f32(value,hi);
 if(order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL){*out=1;return 0;}
 float denominator=ssx3_native_original_sub_f32(hi,lo);uint32_t mask;
 memcpy(&mask,&denominator,4);mask&=0x7fffffffu;memcpy(&denominator,&mask,4);
 double numerator=ssx3_native_pc24_sub_extended(value,lo);
 float ratio=ssx3_native_pc24_div_store(numerator,denominator);
 float logarithm=ssx3_action_log(ratio),result;
 double argument=ssx3_native_pc24_mul_pair_extended(p->luminance_power,logarithm);
 if(!ssx3_native_original_game_exp_f64(argument,&result,native_error))return EIO;
 order=ssx3_native_original_compare_f32(result,0);
 if(order==SSX3_NUM_LESS)result=0;
 else if(ssx3_native_original_compare_f32(result,1)==SSX3_NUM_GREATER)result=1;
 *out=result;return 0;
}
const struct ssx3_quadratic_lighting *ssx3_player_effect_palette(struct ssx3_player_effect_process *p,unsigned player,unsigned name)
{
 if(!p||!p->constructed||!p->world||!p->world->palette||player>=8||name>=3)return NULL;
 struct ssx3_scene_setting_name *selected=p->override_enabled?&p->override_name:
  &p->records[player].settings[7]->lighting.current.current[name];
 return ssx3_scene_light_palette_default(p->world->palette,selected,p->world->default_palette_index);
}
static float *row(struct ssx3_quadratic_lighting *x,unsigned n)
{return n==0?x->constant:n<4?x->squared[n-1]:n<7?x->cross_xy_zx_yz[n-4]:x->linear[n-7];}
static void scale_lighting(struct ssx3_quadratic_lighting *x,float amount)
{
 __m128 factor=_mm_set1_ps(amount);
 for(unsigned i=0;i<10;i++){float *v=row(x,i);__m128 value=_mm_loadu_ps(v);
  __asm__ volatile("mulps %1,%0":"+x"(value):"x"(factor));_mm_storeu_ps(v,value);}
}
static void add_lighting(struct ssx3_quadratic_lighting *out,struct ssx3_quadratic_lighting *a,struct ssx3_quadratic_lighting *b)
{
 for(unsigned i=0;i<10;i++)ssx3_native_sse_add4(row(out,i),row(a,i),row(b,i));
}
int ssx3_player_effect_update_lighting(struct ssx3_player_effect_process *p,unsigned player,int *native_error)
{
 if(!p||!p->constructed||player>=8||!native_error)return EINVAL;
 struct ssx3_player_effect_process_record *r=&p->records[player];
 float keep=ssx3_native_original_sub_f32(1,p->lighting_smoothing);
 if(ssx3_native_original_compare_f32(r->blend,0.1f)==SSX3_NUM_GREATER) {
  scale_lighting(&r->lighting,keep);
  const struct ssx3_quadratic_lighting *source=ssx3_player_effect_palette(p,player,2);
  if(!source)return ENOTSUP;
  struct ssx3_quadratic_lighting a=*source;scale_lighting(&a,p->lighting_smoothing);
  struct ssx3_quadratic_lighting result;add_lighting(&result,&a,&r->lighting);r->lighting=result;return 0;
 }
 const struct ssx3_quadratic_lighting *first=ssx3_player_effect_palette(p,player,0);
 if(!first)return ENOTSUP;struct ssx3_quadratic_lighting a=*first;
 const struct ssx3_quadratic_lighting *second=ssx3_player_effect_palette(p,player,1);
 if(!second)return ENOTSUP;struct ssx3_quadratic_lighting b=*second;
 float luminance;int e=ssx3_player_effect_luminance(p,r->ambient,&luminance,native_error);if(e)return e;
 float weight=ssx3_native_original_mul_f32(luminance,p->records[player].settings[7]->lighting.current.weight[0]);
 scale_lighting(&r->lighting,keep);
 scale_lighting(&b,ssx3_native_original_sub_f32(1,weight));scale_lighting(&a,weight);
 struct ssx3_quadratic_lighting result;add_lighting(&result,&a,&b);
 scale_lighting(&result,p->lighting_smoothing);add_lighting(&a,&result,&r->lighting);r->lighting=a;
 return 0;
}
void ssx3_player_effect_process_close(struct ssx3_player_effect_process *p)
{
 if(!p)return;
 for(unsigned i=0;i<8;i++)for(unsigned j=0;j<9;j++) {
  ssx3_player_effect_setting_close(p->records[i].settings[j]);
  free(p->records[i].settings[j]);p->records[i].settings[j]=NULL;
 }
 p->world=NULL;p->constructed=0;
}
int ssx3_player_effect_process_construct(struct ssx3_player_effect_process *p,
 struct ssx3_scene_setting_world *world)
{
 if(!p || !world || p->constructed || p->world)return EINVAL;
 p->world=world;
 for(unsigned i=0;i<8;i++) {
  struct ssx3_player_effect_process_record *r=&p->records[i];
  for(unsigned j=0;j<9;j++) {
   r->settings[j]=malloc(sizeof *r->settings[j]);
   if(!r->settings[j]){ssx3_player_effect_process_close(p);return ENOMEM;}
   int e=ssx3_player_effect_setting_construct(r->settings[j],world,j+4);
   if(e){ssx3_player_effect_process_close(p);return e;}
  }
  r->blend=0;
  for(unsigned j=0;j<4;j++)r->color[j]=r->ambient[j]=1;
 }
 p->constructed=1;return 0;
}
int ssx3_player_effect_camera_settings(struct ssx3_player_effect_process *p,unsigned view,float x,float y,float *far_depth)
{
 if(!p||!p->constructed||view>=2||!far_depth)return EINVAL;
 struct ssx3_player_effect_process_record *r=&p->records[view+6];
 uint32_t bits=0xc7c34f80u;float automatic;memcpy(&automatic,&bits,sizeof automatic);
 for(unsigned i=0;i<9;i++){int e=ssx3_player_effect_setting_update(r->settings[i],x,y,automatic);if(e)return e;}
 *far_depth=r->settings[0]->current[0];return 0;
}
