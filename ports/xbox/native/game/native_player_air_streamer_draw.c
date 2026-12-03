#include "native_player_air_streamer.h"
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
static void vertex(struct ssx3_native_strip_vertex *v,__m128 p,float u,float t,const float color[4])
{float pos[4];_mm_storeu_ps(pos,p);v->u=u;v->v=t;v->red=component(color[1]);v->green=component(color[2]);v->blue=component(color[3]);v->alpha=component(color[0]);memcpy(v->position,pos,sizeof v->position);}
int ssx3_player_air_draw(const struct ssx3_player_air_streamer *o,const struct ssx3_player *p,struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_player_air_tuning *t)
{
 if(!o||!p||!r||!banks||!t)return EINVAL;if(o->count<2)return 0;
 if(!o->trail||o->count>25||o->limit<2||o->cursor<0||o->cursor>=25||!p->scene_lifetime)return ENODATA;
 if(!r->owner||!r->globals||!r->effect_assets||!r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_menu_scene_lifetime *loan=p->scene_lifetime;if(!ssx3_menu_scene_lifetime_retain(loan))return EBUSY;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);int e=0;int32_t hips=p->load_prefix.binding.hips,board=p->load_prefix.binding.board_child;
 if(!scene||!scene->pose_current||!scene->scaled_pose||hips<0||board<0||(size_t)hips>=scene->pose_count||(size_t)board>=scene->pose_count){e=ENODATA;goto done;}
 int textured=!t->force_37a18c&&ssx3_native_original_compare_f32(p->air_stream_intensity,0.0f)!=SSX3_NUM_GREATER;
 struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;struct ssx3_render_state *s=r->current_draw_state;*s=r->globals->default_state;
 s->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[textured?63:61];if(textured)s->flags|=3u;else s->flags&=~3u;
 s->raster|=0x20000u;s->raster&=0xffe3ffffu;s->raster&=0xfffe7fffu;s->raster=(s->raster&0xffff8a7fu)|0xa00u;s->sort_mode&=0xfcffffffu;s->sort_mode&=0xff00001fu;s->sort_mode=(s->sort_mode&0x03ffffffu)|0x20000000u;s->raster=(s->raster&0xffffff9fu)|0x1cu;
 __m128 origin=_mm_mul_ps(_mm_loadu_ps(scene->pose_current[hips]+12),_mm_set1_ps(0x1.666666p-1f));
 __m128 side=_mm_mul_ps(_mm_loadu_ps(scene->scaled_pose[board]+8),_mm_set1_ps(textured?7.5f:18.75f));
 struct ssx3_native_strip_vertex v[2][50];float phase=textured?0.0f:o->phase,step=ssx3_native_original_div_f32(1.0f,ssx3_native_original_i32_f32(o->count));
 int32_t span=o->limit-1;float denom=ssx3_native_original_i32_f32(span*span);float factor=ssx3_native_original_div_f32(1.0f,denom);int index=o->cursor;
 for(int i=0;i<o->count;i++){
  if(index<0)index=24;float fi=ssx3_native_original_i32_f32(i);
  double x=ssx3_native_pc24_mul_pair_extended(factor,fi);x=ssx3_native_pc24_mul_extended(x,fi);x=ssx3_native_pc24_subtract_reverse_memory(x,1.0f);x=ssx3_native_pc24_mul_extended(x,textured?0.3f:1.0f);
  float alpha=ssx3_native_pc24_store_extended(x);if(ssx3_native_original_compare_f32(alpha,0)==SSX3_NUM_LESS)alpha=0;
  float shade=textured?1.0f:t->shade,color[4]={alpha,shade,shade,shade};
  __m128 a=_mm_add_ps(_mm_loadu_ps(o->trail[index].first),origin),b=_mm_add_ps(_mm_loadu_ps(o->trail[index].second),origin);
  vertex(&v[0][2*i],_mm_sub_ps(a,side),0,phase,color);vertex(&v[0][2*i+1],_mm_add_ps(a,side),1,phase,color);
  vertex(&v[1][2*i],_mm_sub_ps(b,side),0,phase,color);vertex(&v[1][2*i+1],_mm_add_ps(b,side),1,phase,color);
  phase=ssx3_native_original_add_f32(phase,step);--index;
 }
 for(unsigned i=0;i<2;i++){ssx3_native_produce_strip(r,banks,o->count*2,v[i]);if(r->native_error){e=r->native_error;break;}}r->current_draw_state=saved;
done:ssx3_menu_scene_lifetime_release(&loan);return e;
}
