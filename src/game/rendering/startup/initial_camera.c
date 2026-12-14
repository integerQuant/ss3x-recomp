#include "rendering/startup/initial_camera.h"
#include "scene/spatial/view_matrix_stack.h"
#include "rendering/renderer/owner.h"
#include "rendering/scene/camera.h"
#include "services/numeric/renderer_numeric.h"
/* 1C688C..1C6977: initialize the distinct projection and view stacks,
 * viewport, projection, and force the real default state application. */
int ssx3_renderer_initialize_camera(struct ssx3_renderer_owner *owner,
 struct ssx3_native_view_matrix_stack *view,float (*view_backing)[16],size_t capacity)
{
 if(!owner || !owner->display_mode || !owner->renderer.current_draw_state)return 0;
 struct ssx3_renderer *r=&owner->renderer;
 r->camera=owner->cameras;
 if(!ssx3_renderer_view_stack_bind(r,view,view_backing,capacity))return 0;
 ssx3_renderer_set_viewport_limit_mode(r,0);
 ssx3_renderer_view_stack_identity(r,view);
 float height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 float width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 float viewport[4]={0.0f,0.0f,width,height};
 if(!ssx3_renderer_set_camera_viewport(r,viewport,1))return 0;
 ssx3_renderer_set_orthographic(r,0.0f,0.0f,640.0f,480.0f,0.0f,1000.0f,0,0);
 if(ssx3_renderer_has_error(r))return 0;
 *r->current_draw_state=r->globals->default_state;
 const struct ssx3_render_state *state=r->current_draw_state;
 r->current.flags=~state->flags;r->current.raster=~state->raster;
 r->current.sort_mode=~state->sort_mode;
 for(unsigned i=0;i<4;i++)r->current.texture_id[i]=32767;
 ssx3_renderer_apply_state(r,state);
 return !ssx3_renderer_has_error(r);
}
