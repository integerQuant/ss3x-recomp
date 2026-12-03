#include "native_player_speed_boost.h"
#include "native_player_owner.h"
#include "native_menu_scene_lifetime.h"
#include "native_menu_mesh_scene.h"
#include "native_renderer_owner.h"
#include "native_renderer_internal.h"
#include "native_renderer_numeric.h"
#include "native_strip_producer.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static int32_t component(float x){uint32_t b=ssx3_native_original_color_component(x);int32_t n;memcpy(&n,&b,4);return n;}
static void vertex(struct ssx3_native_strip_vertex *v,const float *p,float u,float t,float alpha)
{v->u=u;v->v=t;v->red=v->green=v->blue=255;v->alpha=component(alpha);memcpy(v->position,p,sizeof v->position);}
static float clamp(float v){enum ssx3_numeric_order c=ssx3_native_original_compare_f32(v,0);if(c==SSX3_NUM_LESS)return 0;c=ssx3_native_original_compare_f32(v,1);if(c==SSX3_NUM_GREATER)return 1;return v;}
int ssx3_player_speed_boost_draw(const struct ssx3_player_speed_boost *b,const struct ssx3_player *p,const struct ssx3_player_speed_boost_tuning *t,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!b||!p||!t||!r||!banks)return EINVAL;
 if(!b->ribbon_count||ssx3_native_original_compare_f32(b->length,3.0f)==SSX3_NUM_LESS||ssx3_native_original_compare_f32(b->opacity,0x1.99999ap-5f)==SSX3_NUM_LESS||!t->ribbon_draw)return 0;
 if(b->ribbon_count<0||b->ribbon_count>20||b->edge_count<0||b->edge_count>30||b->edge_cursor<0||b->edge_cursor>=30||b->texture<0||b->texture>=SSX3_EFFECT_ASSET_COUNT)return ENODATA;
 if(ssx3_player_speed_boost_ribbon_admit(b)||!p->scene_lifetime||!r->owner||!r->globals||!r->effect_assets||!r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_menu_scene_lifetime *loan=p->scene_lifetime;if(!ssx3_menu_scene_lifetime_retain(loan))return EBUSY;struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);int error=0;int32_t hips=p->load_prefix.binding.hips;
 if(!scene||!scene->pose_current||hips<0||(size_t)hips>=scene->pose_count){error=ENODATA;goto done;}
 struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;struct ssx3_render_state *s=r->current_draw_state;*s=r->globals->default_state;s->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[b->texture];s->flags&=~3u;s->raster|=0x20000u;s->raster&=0xffe3ffffu;s->raster&=0xfffe7fffu;s->raster=(s->raster&0xffff8a7fu)|0xa00u;s->sort_mode=(s->sort_mode&0xfeffffffu)|0x02000000u;s->sort_mode&=0xff00001fu;s->sort_mode=(s->sort_mode&0x03ffffffu)|0x1c000000u;s->raster=(s->raster&0xffffff9fu)|0x1cu;
 __m128 origin=_mm_mul_ps(_mm_loadu_ps(scene->pose_current[hips]+12),_mm_set1_ps(0x1.666666p-1f));float half=ssx3_native_original_mul_f32(b->width,0.5f);__m128 side=_mm_mul_ps(_mm_loadu_ps(p->transform),_mm_set1_ps(half));
 struct ssx3_native_strip_vertex strips[2][40];float factor=ssx3_native_original_div_f32(1.0f,ssx3_native_original_i32_f32((b->ribbon_count-1)*(b->ribbon_count-1)));float step=ssx3_native_original_div_f32(1.0f,ssx3_native_original_i32_f32(b->ribbon_count)),phase=b->phase;int index=b->ribbon_cursor;
 for(int i=0;i<b->ribbon_count;i++){
  if(index<0)index=19;float f=ssx3_native_original_i32_f32(i);double x=ssx3_native_pc24_mul_pair_extended(factor,f);x=ssx3_native_pc24_mul_extended(x,f);x=ssx3_native_pc24_subtract_reverse_memory(x,1.0f);x=ssx3_native_pc24_mul_extended(x,b->opacity);float alpha=ssx3_native_pc24_store_extended(x);if(ssx3_native_original_compare_f32(alpha,0)==SSX3_NUM_LESS)alpha=0;
  __m128 a=_mm_add_ps(_mm_loadu_ps(b->ribbon[index].first),origin),c=_mm_add_ps(_mm_loadu_ps(b->ribbon[index].second),origin);float points[4][4];_mm_storeu_ps(points[0],_mm_sub_ps(a,side));_mm_storeu_ps(points[1],_mm_add_ps(a,side));_mm_storeu_ps(points[2],_mm_sub_ps(c,side));_mm_storeu_ps(points[3],_mm_add_ps(c,side));
  for(unsigned j=0;j<2;j++){vertex(&strips[j][2*i],points[2*j],0,phase,alpha);vertex(&strips[j][2*i+1],points[2*j+1],1,phase,alpha);}phase=ssx3_native_original_add_f32(phase,step);--index;
 }
 if(b->ribbon_count>=2)for(unsigned j=0;j<2;j++){ssx3_native_produce_strip(r,banks,2*b->ribbon_count,strips[j]);if(r->native_error){error=r->native_error;goto restore;}}
 if(b->edge_count>=2){struct ssx3_native_strip_vertex edges[60];float total=ssx3_native_original_compare_f32(b->total_distance,b->length)==SSX3_NUM_LESS?b->total_distance:b->length;float distance=0;
  for(int i=0;i<b->edge_count;i++){distance=ssx3_native_original_add_f32(distance,b->edges[i].distance);float fraction=ssx3_native_original_div_f32(distance,total);float v=ssx3_native_original_add_f32(fraction,b->phase);double alpha=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,fraction),b->opacity);float a=clamp(ssx3_native_pc24_store_extended(alpha));int k=(b->edge_cursor+i)%30;vertex(&edges[2*i],b->edges[k].first,0,v,a);vertex(&edges[2*i+1],b->edges[k].second,1,v,a);}
  ssx3_native_produce_strip(r,banks,2*b->edge_count,edges);if(r->native_error)error=r->native_error;
 }
restore:r->current_draw_state=saved;
done:ssx3_menu_scene_lifetime_release(&loan);return error;
}
