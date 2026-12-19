#include "frontend/ui/fonts.h"
#include "rendering/fonts/font_measure.h"
#include <stdatomic.h>
#include <SDL.h>
#include "frontend/ui/render.h"
#include "frontend/ui/engine.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "scene/spatial/view_matrix_stack.h"
#include "rendering/scene/camera.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/display/widescreen.h"
#include "platform/common/menu_input.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>

_Static_assert(offsetof(struct ssx3_camera_state,aspect_width)==128,"camera authored prefix");

int ssx3_ui_pointer_map(const struct ssx3_renderer *r,const struct ssx3_host_menu_input_event *event,int32_t x,int32_t y,float *out_x,float *out_y)
{
 if(!r||!r->owner||!r->owner->world||!out_x||!out_y)return EINVAL;
 float px,py;int e=ssx3_host_menu_input_map(event,x,y,&px,&py);if(e)return e;
 const struct ssx3_render_world *world=r->owner->world;
 *out_x=ssx3_native_original_mul_add_f32(world->projection_scale[0],px,world->projection_offset[0]);
 *out_y=ssx3_native_original_mul_add_f32(world->projection_scale[1],py,world->projection_offset[1]);
 return 0;
}
static int draw_contexts(struct ssx3_ui_context *context,struct ssx3_renderer *r,
                         struct ssx3_command_banks *banks)
{
 while(context){
  if(context->state_flags&8u){
   if(!context->ops||!context->ops->draw)return 0;
   context->ops->draw(context,r,banks);
   if(ssx3_renderer_has_error(r))return 0;
  }
  /* 1AA960 reloads the live link after the virtual draw. */
  context=context->next;
 }
 return 1;
}

static void autosave_notice(struct ssx3_ui_engine *engine,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!engine->autosave_notice||!engine->fonts||!engine->fonts->count)return;
 uint64_t status=atomic_load(engine->autosave_notice);
 if(!status||(status!=1&&SDL_GetTicks64()>=(status>>2)))return;
 struct ssx3_native_font_resource *font=engine->fonts->entries[0].font;
 if(!font)return;
 int failed=(status&3)==3;
 const char *label=failed?"Autosave failed":status==1?"Saving...":"Autosaved";
 struct ssx3_native_font_instance style=font->style;
 style.scale_x=style.base_scale_x*0.53f;style.scale_y=style.base_scale_y*0.53f;
 style.shadow_x=style.shadow_y=1.5f;
 style.color[0]=style.color[1]=1.0f;style.color[2]=style.color[3]=failed?0.4f:1.0f;
 *r->current_draw_state=r->globals->default_state;
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&0x03ffffffu)|0x80000000u;
 ssx3_native_font_draw8(r,banks,&style,460.0f,12.0f,(const uint8_t *)label);
}

int ssx3_ui_engine_draw(struct ssx3_ui_engine *engine,struct ssx3_renderer *r,
                        struct ssx3_command_banks *banks,struct ssx3_native_view_matrix_stack *view)
{
 if(!engine||!r||!r->owner||!banks||!view||!ssx3_renderer_state_scope_available(r))return 0;
 unsigned wide=r->graphics&&r->graphics->color_target==r->default_color_target&&ssx3_widescreen_scale(r->graphics->default_width,r->graphics->default_height)!=1.0f;
 int32_t saved_viewport[4];float saved_min_depth=0.0f,saved_max_depth=1.0f;
 if(wide){memcpy(saved_viewport,r->graphics->viewport,sizeof saved_viewport);saved_min_depth=r->graphics->min_depth;saved_max_depth=r->graphics->max_depth;}
 struct ssx3_camera_state *camera=r->camera;
 if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3)return 0;

 /* Original push copies the old state, then overwrites it with the live
  * process default; the caller establishes stack capacity at admission. */
 struct ssx3_render_state *state=r->current_draw_state;
 state[1]=state[0];r->current_draw_state=state+1;
 *r->current_draw_state=r->globals->default_state;
 if(!ssx3_renderer_view_stack_push(r,view)){r->current_draw_state=state;return 0;}
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 int ok=1;
 if(wide){const float rectangle[4]={0,0,640,480};ok=ssx3_renderer_set_camera_viewport(r,rectangle,0);}
 if(ok)ssx3_renderer_set_orthographic(r,0.0f,0.0f,640.0f,480.0f,-1.0f,1.0f,0,1);
 ssx3_renderer_view_stack_identity(r,view);

 struct ssx3_render_state *current=r->current_draw_state;
 current->raster|=0x20000u;
 current->raster=(current->raster&0xfff3ffffu)|0x100000u;
 current->raster&=0xfffe7fffu;
 current->raster=(current->raster&0xffff8a7fu)|0xa00u;
 current->raster=(current->raster&0xffffff97u)|0x14u;
 current->flags|=3u;
 ok=ok&&!ssx3_renderer_has_error(r)&&draw_contexts(engine->first_primary_context,r,banks);
 if(ok)ok=draw_contexts(engine->first_context,r,banks);
 if(ok){autosave_notice(engine,r,banks);ok=!ssx3_renderer_has_error(r);}

 /* The native failure path still restores every real owner already pushed. */
 ssx3_renderer_pop_camera(r);
 if(wide&&!ssx3_graphics_set_viewport(r->graphics,saved_viewport,saved_min_depth,saved_max_depth))ok=0;
 if(!ssx3_renderer_view_stack_pop(r,view))ok=0;
 --r->current_draw_state;
 return ok&&!ssx3_renderer_has_error(r);
}
