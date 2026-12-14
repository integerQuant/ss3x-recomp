#include "player/presentation/ribbon_presentation.h"
#include "player/effects/speed_boost.h"
#include "player/state/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/commands/strip_producer.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static int32_t component(float x){uint32_t b=ssx3_native_original_color_component(x);int32_t n;memcpy(&n,&b,4);return n;}
static void vertex(struct ssx3_native_strip_vertex *v,const float *p,float u,float t,float alpha)
{v->u=u;v->v=t;v->red=v->green=v->blue=255;v->alpha=component(alpha);memcpy(v->position,p,sizeof v->position);}
static float clamp(float v){enum ssx3_numeric_order c=ssx3_native_original_compare_f32(v,0);if(c==SSX3_NUM_LESS)return 0;c=ssx3_native_original_compare_f32(v,1);if(c==SSX3_NUM_GREATER)return 1;return v;}
static int boost_visible(const struct ssx3_player_speed_boost *b,const struct ssx3_player_speed_boost_tuning *t)
{
 return b->ribbon_count&&ssx3_native_original_compare_f32(b->length,3.0f)!=SSX3_NUM_LESS&&
  ssx3_native_original_compare_f32(b->opacity,0x1.99999ap-5f)!=SSX3_NUM_LESS&&t->ribbon_draw;
}
int ssx3_ribbon_history_capture(struct ssx3_ribbon_history_entry *out,const struct ssx3_player_air_streamer *air,
 const struct ssx3_player_speed_boost *boost,const struct ssx3_player_air_planes *planes,
 const struct ssx3_player_air_tuning *at,const struct ssx3_player_speed_boost_tuning *bt,float intensity)
{
 if(!out||!air||!boost||!planes||!at||!bt)return EINVAL;
 if(air->count>=2&&(!air->trail||air->count>25||air->cursor<0||air->cursor>=25))return ENODATA;
 if(planes->count>1&&(planes->count>3||planes->cursor<0||planes->cursor>=3))return ERANGE;
 int visible=boost_visible(boost,bt);
 if(visible&&ssx3_player_speed_boost_ribbon_admit(boost))return ENODATA;
 out->intensity=intensity;out->air_tuning=*at;out->boost_tuning=*bt;
 out->air=*air;out->air.trail=out->trail;
 if(air->count>=2)for(int i=0;i<air->count;i++){
  int j=(air->cursor+25-i)%25;out->trail[j]=air->trail[j];
 }
 out->boost=*boost;out->boost.ribbon=out->ribbon;
 if(visible)for(int i=0;i<boost->ribbon_count;i++){
  int j=(boost->ribbon_cursor+20-i)%20;out->ribbon[j]=boost->ribbon[j];
 }
 out->planes=*planes;
 return 0;
}
int ssx3_boost_sample_capture(const struct ssx3_player_speed_boost *b,const struct ssx3_player_speed_boost_tuning *t,
 const float *hips,const float *axis,struct ssx3_boost_sample *out)
{
 if(!b||!t||!out)return EINVAL;
 out->count=out->edges=0;
 if(!boost_visible(b,t))return 0;
 if(b->ribbon_count<0||b->ribbon_count>20||b->edge_count<0||b->edge_count>30||b->edge_cursor<0||b->edge_cursor>=30||b->texture<0||b->texture>=SSX3_EFFECT_ASSET_COUNT)return ENODATA;
 if(ssx3_player_speed_boost_ribbon_admit(b)||!hips||!axis)return ENODATA;
 if(b->ribbon_count>=2){
  __m128 origin=_mm_mul_ps(_mm_loadu_ps(hips),_mm_set1_ps(0x1.666666p-1f));float half=ssx3_native_original_mul_f32(b->width,0.5f);__m128 side=_mm_mul_ps(_mm_loadu_ps(axis),_mm_set1_ps(half));
  struct ssx3_native_strip_vertex (*strips)[40]=out->strips;float factor=ssx3_native_original_div_f32(1.0f,ssx3_native_original_i32_f32((b->ribbon_count-1)*(b->ribbon_count-1)));float step=ssx3_native_original_div_f32(1.0f,ssx3_native_original_i32_f32(b->ribbon_count)),phase=b->phase;int index=b->ribbon_cursor;
  for(int i=0;i<b->ribbon_count;i++){
   if(index<0)index=19;float f=ssx3_native_original_i32_f32(i);double x=ssx3_native_pc24_mul_pair_extended(factor,f);x=ssx3_native_pc24_mul_extended(x,f);x=ssx3_native_pc24_subtract_reverse_memory(x,1.0f);x=ssx3_native_pc24_mul_extended(x,b->opacity);float alpha=ssx3_native_pc24_store_extended(x);if(ssx3_native_original_compare_f32(alpha,0)==SSX3_NUM_LESS)alpha=0;
   __m128 a=_mm_add_ps(_mm_loadu_ps(b->ribbon[index].first),origin),c=_mm_add_ps(_mm_loadu_ps(b->ribbon[index].second),origin);float points[4][4];_mm_storeu_ps(points[0],_mm_sub_ps(a,side));_mm_storeu_ps(points[1],_mm_add_ps(a,side));_mm_storeu_ps(points[2],_mm_sub_ps(c,side));_mm_storeu_ps(points[3],_mm_add_ps(c,side));
   for(unsigned j=0;j<2;j++){vertex(&strips[j][2*i],points[2*j],0,phase,alpha);vertex(&strips[j][2*i+1],points[2*j+1],1,phase,alpha);}phase=ssx3_native_original_add_f32(phase,step);--index;
  }
  out->count=2*b->ribbon_count;
 }
 if(b->edge_count>=2){struct ssx3_native_strip_vertex *edges=out->edge;float total=ssx3_native_original_compare_f32(b->total_distance,b->length)==SSX3_NUM_LESS?b->total_distance:b->length;float distance=0;
  for(int i=0;i<b->edge_count;i++){distance=ssx3_native_original_add_f32(distance,b->edges[i].distance);float fraction=ssx3_native_original_div_f32(distance,total);float v=ssx3_native_original_add_f32(fraction,b->phase);double alpha=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,fraction),b->opacity);float a=clamp(ssx3_native_pc24_store_extended(alpha));int k=(b->edge_cursor+i)%30;vertex(&edges[2*i],b->edges[k].first,0,v,a);vertex(&edges[2*i+1],b->edges[k].second,1,v,a);}
  out->edges=2*b->edge_count;
 }
 return 0;
}
int ssx3_boost_sample_draw(const struct ssx3_boost_sample *sample,int32_t selector,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!sample||!r||!banks)return EINVAL;
 if(!sample->count&&!sample->edges)return 0;
 if(sample->count<0||sample->count>40||sample->edges<0||sample->edges>60)return ERANGE;
 if(!r->owner||!r->globals||!r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;struct ssx3_render_state *s=r->current_draw_state;*s=r->globals->default_state;s->texture_id[0]=(int16_t)(uint16_t)selector;s->flags&=~3u;s->raster|=0x20000u;s->raster&=0xffe3ffffu;s->raster&=0xfffe7fffu;s->raster=(s->raster&0xffff8a7fu)|0xa00u;s->sort_mode=(s->sort_mode&0xfeffffffu)|0x02000000u;s->sort_mode&=0xff00001fu;s->sort_mode=(s->sort_mode&0x03ffffffu)|0x1c000000u;s->raster=(s->raster&0xffffff9fu)|0x1cu;
 if(sample->count)for(unsigned j=0;j<2;j++){
  ssx3_native_produce_strip(r,banks,sample->count,sample->strips[j]);
  if(r->native_error)break;
 }
 if(!r->native_error&&sample->edges)ssx3_native_produce_strip(r,banks,sample->edges,sample->edge);
 r->current_draw_state=saved;
 return r->native_error;
}
int ssx3_player_speed_boost_draw(const struct ssx3_player_speed_boost *b,const struct ssx3_player *p,const struct ssx3_player_speed_boost_tuning *t,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!b||!p||!t||!r||!banks)return EINVAL;
 if(!boost_visible(b,t))return 0;
 if(!p->scene_lifetime||!r->owner||!r->globals||!r->effect_assets||!r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_menu_scene_lifetime *loan=p->scene_lifetime;if(!ssx3_menu_scene_lifetime_retain(loan))return EBUSY;struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);int error=0;int32_t hips=p->load_prefix.binding.hips;
 if(!scene||!scene->pose_current||hips<0||(size_t)hips>=scene->pose_count){error=ENODATA;goto done;}
 struct ssx3_boost_sample sample;
 error=ssx3_boost_sample_capture(b,t,scene->pose_current[hips]+12,p->transform,&sample);
 if(!error)error=ssx3_boost_sample_draw(&sample,r->effect_assets->selectors[b->texture],r,banks);
done:ssx3_menu_scene_lifetime_release(&loan);return error;
}
