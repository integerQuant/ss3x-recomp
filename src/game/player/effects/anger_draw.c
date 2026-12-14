#include "player/presentation/particle_presentation.h"
#include "player/effects/anger.h"
#include "player/state/owner.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/layout.h"
#include "frontend/scenes/scene_lifetime.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/commands/strip_producer.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

static int32_t component(float value)
{
 uint32_t bits=ssx3_native_original_color_component(value);int32_t result;memcpy(&result,&bits,4);return result;
}
int ssx3_player_anger_draw(const struct ssx3_player_anger *anger,const struct ssx3_player *p,
 const struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!anger||!p||!g||!r||!banks)return EINVAL;
 if(p->view_icon_class)return 0;
 if(!anger->views||!g->views||g->views->current_view>=2)return ENODATA;
 const struct ssx3_player_anger_view *view=&anger->views[g->views->current_view];
 if(ssx3_native_float_equal(view->intensity,0.0f))return 0;
 if(!p->scene_lifetime||!r->camera_matrix||!r->owner||!r->globals||!r->effect_assets||
    !r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_menu_scene_lifetime *loan=p->scene_lifetime;if(!ssx3_menu_scene_lifetime_retain(loan))return EBUSY;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);int error=0;int32_t head=p->load_prefix.binding.head;
 if(!scene||head<0||(size_t)head>=scene->pose_count||!scene->pose_current){error=ENODATA;goto done;}
 error=ssx3_player_anger_submit(view,scene->pose_current[head]+12,r,banks);
done:ssx3_menu_scene_lifetime_release(&loan);return error;
}
int ssx3_player_anger_submit(const struct ssx3_player_anger_view *view,const float *head_position,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!view||!head_position||!r||!banks)return EINVAL;
 if(ssx3_native_float_equal(view->intensity,0.0f))return 0;
 if(!r->camera_matrix||!r->owner||!r->globals||!r->effect_assets||
    !r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 int error=0;
 float projected[4];ssx3_native_project_vector(projected,head_position,r->camera_matrix);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(projected[2],0.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)return 0;
 order=ssx3_native_original_compare_f32(projected[2],2000.0f);
 if(order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL)return 0;
 float depth=ssx3_native_original_mul_f32(projected[2],0.003f);
 float width=ssx3_native_original_add_f32(depth,view->scale[0]);
 float height=ssx3_native_original_add_f32(depth,view->scale[1]);
 float fade=1.0f;
 if(ssx3_native_original_compare_f32(projected[2],1500.0f)==SSX3_NUM_GREATER)
  fade=ssx3_native_original_sub_mul_f32(2000.0f,projected[2],0.002f);
 __m128 side=_mm_set_ps(0,r->camera_matrix[8],r->camera_matrix[4],r->camera_matrix[0]);
 __m128 up=_mm_set_ps(0,r->camera_matrix[9],r->camera_matrix[5],r->camera_matrix[1]);
 __m128 center=_mm_add_ps(_mm_loadu_ps(head_position),_mm_mul_ps(up,_mm_set1_ps(35.0f)));
 height=ssx3_native_original_mul_f32(height,18.0f);width=ssx3_native_original_mul_f32(width,9.0f);
 __m128 top=_mm_add_ps(center,_mm_mul_ps(up,_mm_set1_ps(height)));
 side=_mm_mul_ps(side,_mm_set1_ps(width));
 __m128 positions[4]={_mm_sub_ps(center,side),_mm_add_ps(center,side),_mm_sub_ps(top,side),_mm_add_ps(top,side)};
 float alpha=ssx3_native_original_mul_f32(view->color[0],fade);
 struct ssx3_native_strip_vertex vertices[4];
 for(unsigned i=0;i<4;i++){
  vertices[i].u=(float)(i&1u);vertices[i].v=i<2?1.0f:0.0f;
  vertices[i].red=component(view->color[1]);vertices[i].green=component(view->color[2]);
  vertices[i].blue=component(view->color[3]);vertices[i].alpha=component(alpha);
  float position[4];_mm_storeu_ps(position,positions[i]);memcpy(vertices[i].position,position,sizeof vertices[i].position);
 }
 struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;
 struct ssx3_render_state *state=r->current_draw_state;*state=r->globals->default_state;
 state->raster|=0x20000u;state->sort_mode=(state->sort_mode&0xfcffffffu)|0x02000000u;
 state->sort_mode&=0xff00001fu;state->sort_mode=(state->sort_mode&0x03ffffffu)|0x1c000000u;
 state->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[23];
 ssx3_native_produce_strip(r,banks,4,vertices);if(r->native_error)error=r->native_error;
 r->current_draw_state=saved;
 return error;
}
