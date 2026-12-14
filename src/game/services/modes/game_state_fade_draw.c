#include "services/modes/game_state_fade_draw.h"
#include "scene/spatial/screen_rectangle.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include "rendering/scene/camera.h"
#include "scene/spatial/view_matrix_stack.h"
#include <errno.h>

int ssx3_native_game_state_fade_draw(struct ssx3_native_game_state_fade *fade,
 struct ssx3_renderer *renderer,struct ssx3_command_banks *banks,
 struct ssx3_native_view_matrix_stack *view,int *opaque,int *error)
{
 if(!error||!opaque)return 0;*error=0;*opaque=0;
 if(!fade||!renderer||!banks||!view||!ssx3_renderer_is_source(renderer)){
  *error=EINVAL;return 0;
 }
 if(ssx3_native_original_compare_f32(fade->phase,0.0f)!=SSX3_NUM_GREATER)return 1;
 /* Admit the actual owner-backed draw-state cell and current view before
  * the source push. Subsequent stores address ordinary native memory. */
 if(!renderer->owner||!renderer->camera||!ssx3_renderer_state_scope_available(renderer)||
    !view->matrices||view->current>=view->capacity||renderer->camera_matrix!=view->matrices[view->current]){
  *error=EINVAL;return 0;
 }
 struct ssx3_render_state *previous=renderer->current_draw_state;
 previous[1]=previous[0];renderer->current_draw_state=previous+1;
 *renderer->current_draw_state=renderer->globals->default_state;
 ssx3_renderer_set_orthographic(renderer,-1.0f,-1.0f,1.0f,1.0f,0.0f,1.0f,0,0);
 if(!ssx3_renderer_set_full_frame_orthographic(renderer)){
  renderer->current_draw_state=previous;*error=EIO;return 0;
 }
 ssx3_renderer_view_stack_identity(renderer,view);
 struct ssx3_render_state *state=renderer->current_draw_state;
 state->sort_mode=(state->sort_mode&0x03ffffffu)|0x80000000u;
 state->raster=(state->raster&0xfff3ffffu)|0x100000u;
 state->raster&=0xfffe7fffu;state->raster&=0xffff807fu;
 float alpha=ssx3_native_original_div_f32(fade->phase,0.2f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(alpha,0.0f);
 if(order==SSX3_NUM_LESS)alpha=0.0f;
 else if(ssx3_native_original_compare_f32(alpha,1.0f)==SSX3_NUM_GREATER)alpha=1.0f;
 const float lower[2]={-1.0f,-1.0f},upper[2]={1.0f,1.0f};
 const float color_argb[4]={alpha,0.0f,0.0f,0.0f};
 ssx3_native_produce_screen_rectangle(renderer,banks,lower,upper,color_argb,0.0f);
 order=ssx3_native_original_compare_f32(alpha,1.0f);
 renderer->current_draw_state=previous;
 *opaque=order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER;
 if(ssx3_renderer_has_error(renderer)){*error=EIO;return 0;}
 return 1;
}
