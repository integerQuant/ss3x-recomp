#include "services/startup/startup_screen.h"
#include "services/numeric/renderer_numeric.h"
void ssx3_native_startup_screen_init(struct ssx3_native_startup_screen *s)
{
 *s=(struct ssx3_native_startup_screen){.color={1.0f,1.0f,1.0f,1.0f}};
}
/* D6AC0: the thread has already installed the single native FP policy. The
 * actual native FRNDINT and FCOM preserve their exception effects. A float
 * store occurs both before and after the integer adjustment in the source. */
void ssx3_native_startup_screen_advance(struct ssx3_native_startup_screen *s)
{
 float v=ssx3_native_original_add_f32(s->phase,0x1.111112p-6f);
 float integral; unsigned short status;
 s->phase=v;
 __asm__ volatile("flds %2\n\tfrndint\n\tfcoms %2\n\tfnstsw %0\n\tfstps %1"
                  : "=am"(status),"=m"(integral) : "m"(v) : "st");
 /* FCOM's C0/C2/C3 are bits 8/10/14. Strict greater adjusts down. */
 if(!(status & 0x4500u))integral=ssx3_native_original_sub_f32(integral,1.0f);
 s->phase=ssx3_native_original_sub_f32(s->phase,integral);
}
void ssx3_native_startup_screen_fade_in(struct ssx3_native_startup_screen *s)
{
 float value=ssx3_native_original_add_f32(s->opacity,0x1.555556p-4f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(value,1.0f);
 s->opacity=value;
 if(order==SSX3_NUM_GREATER)s->opacity=1.0f;
}
void ssx3_native_startup_screen_fade_out(struct ssx3_native_startup_screen *s)
{
 float value=ssx3_native_original_sub_f32(s->opacity,0x1.555556p-4f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(value,0.0f);
 s->opacity=value;
 if(order==SSX3_NUM_LESS)s->opacity=0.0f;
}

#include "rendering/renderer/owner.h"
#include "scene/spatial/view_matrix_stack.h"
#include "rendering/scene/camera.h"
#include "rendering/commands/command_banks.h"
#include "rendering/geometry/rotated_quad.h"
#include "services/startup/startup_images.h"
#include <string.h>
/* D7730. The caller admits the renderer, both texture owners and its actual
 * Source actor. Existing command-bank ownership retains submitted vertices. */
int ssx3_native_startup_screen_draw(struct ssx3_native_startup_screen *s,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 struct ssx3_native_view_matrix_stack *view,const struct ssx3_native_startup_images *images)
{
 if(!s||!r||!r->owner||!banks||!view||!images||!ssx3_renderer_state_scope_available(r))return 0;
 struct ssx3_camera_state *camera=r->camera;
 if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3)return 0;
 int16_t icon,language;
 unsigned index;

 struct ssx3_render_state *prior=r->current_draw_state;
 prior[1]=prior[0];r->current_draw_state=prior+1;
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,view)){ssx3_renderer_pop_camera(r);r->current_draw_state=prior;return 0;}
 *r->current_draw_state=r->globals->default_state;
 struct ssx3_render_state *state=r->current_draw_state;
 state->raster=(state->raster&0xfff3ffffu)|0x100000u;
 state->raster&=0xfffe7fffu;
 state->raster=(state->raster&0xffff8a7fu)|0xa00u;
 state->raster=(state->raster&0xffffff97u)|0x14u;
 state->sort_mode=(state->sort_mode&0x03ffffffu)|0x80000000u;
 ssx3_renderer_view_stack_identity(r,view);
 float height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 float width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 float rect[4]={0.0f,0.0f,width,height};
 int ok=ssx3_renderer_set_camera_viewport(r,rect,1);
 if(ok){
  ssx3_renderer_set_orthographic(r,0.0f,0.0f,640.0f,480.0f,0.0f,1.0f,1,0);
  float angle=ssx3_native_original_mul_f32(s->phase,0x1.921fb6p+2f);
  float cosine=ssx3_native_original_cos_f32(angle);
  double sum=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(cosine),1.0f);
  float extent[2]={ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(sum,9.0f)),18.0f};
  float center[4]={599.0f,445.0f,0.0f,1.0f},uv0[2]={0,0},uv1[2]={1,1};
  if(!ssx3_native_startup_image_icon(images,&icon)){ok=0;goto restore;}
  s->color[0]=s->opacity;state->texture_id[0]=icon;
  struct ssx3_rotated_quad_input in={center,extent,uv0,uv1,s->color,0,0};
  ssx3_native_produce_quad(r,banks,&in);
  index=s->image_mode==1?1:s->image_mode==2?2:s->image_mode==3?3:0;
  if(!ssx3_native_startup_image_language(images,index,&language)){ok=0;goto restore;}
  state->texture_id[0]=language;state->flags|=3u;
  center[0]=index==1?320.0f:index==2?392.0f:index==3?340.0f:368.0f;
  center[1]=290.0f;extent[0]=128.0f;extent[1]=64.0f;s->color[0]=s->opacity;
  ssx3_native_produce_quad(r,banks,&in);
  ok=!ssx3_renderer_has_error(r);
 }
restore:
 if(!ssx3_renderer_view_stack_pop(r,view))ok=0;
 ssx3_renderer_pop_camera(r);r->current_draw_state=prior;
 return ok&&!ssx3_renderer_has_error(r);
}
