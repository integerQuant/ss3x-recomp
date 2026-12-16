#include "gameplay/session/owner.h"
#include "rendering/frames/gameplay_scene_draw.h"
#include "gameplay/course/course.h"
#include "services/numeric/renderer_numeric.h"
#include "grid/world/occlusion_volume.h"
#include "grid/world/spatial_marker.h"
#include "rendering/scene/occlusion.h"
#include "rendering/geometry/rotated_quad.h"
#include "player/effects/effect_process.h"
#include "rendering/startup/process.h"
#include "services/process/process_startup.h"
#include "scene/spatial/view_matrix_stack.h"
#include "rendering/scene/camera.h"
#include "rendering/display/widescreen.h"
#include <xmmintrin.h>
#include "grid/objects/dynamic_object_pool.h"
#include "grid/effects/surface_effect_manager.h"
#include "grid/resources/property.h"
#include "gameplay/world/world.h"
#include "rendering/renderer/owner.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/frames/frame.h"
#include "rendering/frames/drain.h"
#include "rendering/startup/process.h"
#include "services/process/game_loop.h"
#include "gameplay/views/layout.h"
#include "services/modes/game_state_fade_draw.h"
#include <stdatomic.h>
#include "services/process/process_startup.h"
#include "scene/spatial/view_matrix_stack.h"
#include "rendering/scene/camera.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/geometry/rotated_quad.h"
#include "rendering/commands/strip_producer.h"
#include "rendering/commands/quad_batch_producer.h"
#include "grid/motion/curve_resource.h"
#include "rendering/renderer/internal.h"
#include <string.h>
#include "gameplay/session/sound_view.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/first_state_context.h"
#include "gameplay/hud/ui.h"
#include "gameplay/hud/message_center.h"
#include "rendering/textures/texture_table.h"
#include "rendering/frames/source.h"
#include "rendering/commands/geometry_caller.h"
#include "scripts/runtime/script_runtime.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_gameplay_queries.h"
#include "audio/world/event.h"
#include "audio/world/triggers.h"
#include "replay/replay_owner.h"
#include "player/manager/manager.h"
#include "services/process/process_callbacks.h"
#include "gameplay/views/layout.h"
#include "physics/world/world_owner.h"
#include "scripts/world/process.h"
#include "scripts/world/missions.h"
#include "gameplay/world/world_section_map.h"
#include "physics/world/surface_properties.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>

int ssx3_native_gameplay_owner_construct(struct ssx3_native_gameplay_state *owner)
{
 if(!owner)return EINVAL;
 if(owner->constructed)return EBUSY;
 *owner=(struct ssx3_native_gameplay_state){.constructed=1};ssx3_gameplay_course_phase_construct(&owner->course_phase);owner->state_service.state_controller_218=-1;owner->state_service.state_three_target=4;owner->state_service.state_two_target=3;owner->state_service.state_two_argument=0;owner->state_service.state_one_mode=4;owner->state_service.state_one_target=2;owner->state_service.state_four_target=5;owner->state_service.state_five_target=7;owner->state_service.state_five_phase=2;owner->state_service.state_six_target=8;owner->state_service.state_seven_target=8;owner->state_service.state_eight_target=11;owner->state_service.state_nine_target=10;owner->state_service.state_eleven_target=10;owner->state_service.state_twelve_target=7;owner->state_service.state_thirteen_target=1;owner->state_service.state_fourteen_target=4;owner->state_service.state_fifteen_target=10;owner->state_service.state_sixteen_target=4;owner->state_thirteen.phase=0;owner->state_fourteen.phase=0;owner->state_fourteen.target=23;return 0;
}
int ssx3_native_gameplay_owner_publish(struct ssx3_native_gameplay_state *owner,
 struct ssx3_native_game_process_context *process)
{
 if(!owner||!owner->constructed||!process||!process->bound||!process->published)return EINVAL;
 if(ssx3_native_game_process_current()!=process||!ssx3_process_callbacks_is_actor(process->callbacks))return EPERM;
 if(owner->published||owner->process||process->gameplay)return EBUSY;
 if(process->published_game_module||process->module_owner!=owner->module_parent)return EBUSY;
 /* Embedded state constructors clear 33A624 before CD1C1 republishes. */
 process->gameplay=owner;owner->process=process;owner->published=1;
 process->camera.frame_stack_index=0;process->camera.frame_stack[0]=0;
 process->camera.frame_flags=process->camera.frame_flag_table[0];return 0;
}
/* CC4E7/CC4F3 publishes the 11BD00 owner. CC92F retires it after World. */
int ssx3_native_gameplay_open_property_caches(struct ssx3_native_gameplay_state *o,const struct ssx3_render_world *render)
{
 if(!o||!o->constructed||!render)return EINVAL;
 if(o->property_caches)return EBUSY;
 struct ssx3_grid_property_caches *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 o->property_caches=c;
 memcpy(c->position[0],render->zero_vector,16);memcpy(c->position[1],render->zero_vector,16);
 return 0;
}
/* The native World load owner borrows the already constructed +4C owner. */
int ssx3_native_gameplay_bind_property_caches(struct ssx3_native_gameplay_state *o)
{
 if(!o||!o->constructed||!o->property_caches||!o->world||!o->world->constructing)return EINVAL;
 if(o->property_caches_bound)return 0;
 if(!ssx3_grid_world_bind_property_caches(&o->world->parent.grid.world,o->property_caches))return EBUSY;
 o->property_caches_bound=1;return 0;
}
int ssx3_native_gameplay_close_property_caches(struct ssx3_native_gameplay_state *o)
{
 if(!o||!o->constructed)return EINVAL;if(!o->property_caches)return 0;
 if(o->property_caches_bound&&o->world&&o->world->constructing)return EBUSY;
 int e=ssx3_grid_property_caches_close(o->property_caches);if(e)return e;
 free(o->property_caches);o->property_caches=NULL;o->property_caches_bound=0;return 0;
}
/* CD007..CD02C publishes the real 1D8B50 bucket-2 owner. */
int ssx3_native_gameplay_open_surface_effects(struct ssx3_native_gameplay_state *o,struct ssx3_render_world *render)
{
 if(!o||!o->constructed||!o->process)return EINVAL;if(o->surface_effects)return EBUSY;
 return ssx3_surface_effect_manager_open(&o->surface_effects,o,render);
}
/* Actual registry destruction normally clears this field through the node. */
int ssx3_native_gameplay_close_surface_effects(struct ssx3_native_gameplay_state *o)
{if(!o||!o->constructed)return EINVAL;if(o->post_menu&&!o->post_menu->closing)return EBUSY;return o->surface_effects?ssx3_surface_effect_manager_close(&o->surface_effects):0;}
/* E2B10/E2620: StreamPauseBlit owns a CPU capture buffer and the real
 * 256-square StreamBlitTex. Until framebuffer capture/update is reconstructed,
 * no active pause frame may consume either allocation. Initial Source storage
 * is uninitialized; the native image is likewise created without an upload. */
struct ssx3_gameplay_stream_pause {
 struct ssx3_renderer *renderer;
 void *capture;
 struct ssx3_native_surface *capture_front;
 int capture_clear_disabled;
 uint8_t cooldown;
 uint32_t pause_tick;
 int32_t texture;
 int name_result;
 uint8_t active; /* E2620 +4; only a real E2B80 capture may set this. */
 float x,y,width,height;
};
static void stream_pause_name_on_source(void *context)
{
 struct ssx3_gameplay_stream_pause *p=context;
 p->name_result=ssx3_renderer_texture_set_source_name(p->renderer,p->texture,"StreamBlitTex");
}
int ssx3_native_gameplay_open_stream_pause(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->renderer)return EINVAL;
 if(g->stream_pause)return EBUSY;
 struct ssx3_gameplay_stream_pause *p=calloc(1,sizeof *p);if(!p)return ENOMEM;
 p->renderer=g->process->frontend->renderer;p->texture=-1;
 p->x=330.0f;p->y=223.0f;p->width=p->height=256.0f;
 g->stream_pause=p;
 p->capture=malloc(256u*256u*4u);if(!p->capture)return ENOMEM;
 struct ssx3_texture_load_outcome outcome={0};
 int ok=ssx3_renderer_texture_create_rgba(p->renderer,-1,256,256,1,
  SSX3_GAME_TEXTURE_RGBA8,VK_IMAGE_USAGE_SAMPLED_BIT,NULL,&p->texture,&outcome);
 if(!ok)return outcome.service.native_error?outcome.service.native_error:
  outcome.native_status==SSX3_VK_MEMORY?ENOMEM:EIO;
 int native=0;if(!ssx3_renderer_source_call(p->renderer,stream_pause_name_on_source,p,&native))return native?native:EIO;
 if(!p->name_result)return EIO;
 return 0;
}
int ssx3_native_gameplay_stream_pause_capture(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->stream_pause||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_gameplay_stream_pause *p=g->stream_pause;
 struct ssx3_renderer *r=p->renderer;
 if(!r||!r->owner||!r->graphics||!r->capture_source||!r->default_color_target||!p->capture||p->texture<0)return ENODATA;
 struct ssx3_graphics *graphics=r->graphics;
 if(!graphics->default_width||!graphics->default_height||graphics->target_width!=graphics->default_width||graphics->target_height!=graphics->default_height)return ERANGE;
 if(!ssx3_renderer_drain(r->owner))return r->native_error?r->native_error:EIO;
 if(p->capture_front||p->capture_clear_disabled||p->active)return EBUSY;
 if(graphics->target_width>SIZE_MAX/4u/graphics->target_height)return EOVERFLOW;
 size_t pixel_bytes=(size_t)graphics->target_width*graphics->target_height*4u;
 unsigned char *pixels=malloc(pixel_bytes);if(!pixels)return ENOMEM;
 int error=0,locked=0;
 if(!ssx3_renderer_frame_lock(r))error=EBUSY;else locked=1;
 if(!error&&!ssx3_texture_level_surface(graphics,r->capture_source,0,&p->capture_front))error=EIO;
 if(!error&&!ssx3_graphics_copy_color(graphics,r->default_color_target,p->capture_front))error=EIO;
 if(!error&&!ssx3_graphics_readback_color(graphics,p->capture_front,pixels,pixel_bytes))error=EIO;
 if(!error){
  for(size_t y=0;y<256&&!error;y++)for(size_t x=0;x<256;x++){
   size_t source_y=(size_t)(((uint64_t)(2u*(y+223u)+1u)*graphics->target_height)/960u);
   size_t source_x;
   if((uint64_t)graphics->target_width*3u==(uint64_t)graphics->target_height*4u)
    source_x=(size_t)(((uint64_t)(2u*(x+330u)+1u)*graphics->target_width)/1280u);
   else source_x=(size_t)(((uint64_t)graphics->target_width*480u+(uint64_t)(2u*(x+330u)+1u-640u)*graphics->target_height)/960u);
   if(source_x>=graphics->target_width||source_y>=graphics->target_height){error=ERANGE;break;}
   memcpy((unsigned char *)p->capture+(y*256u+x)*4u,
    pixels+(source_y*graphics->target_width+source_x)*4u,4u);
  }
  struct ssx3_vk_image_level level={(const unsigned char *)p->capture,256,256,256u*256u*4u,256u*4u};
  if(!error&&!ssx3_renderer_texture_update_level0(r,(unsigned)p->texture,&level))error=EIO;
 }
 if(p->capture_front&&!ssx3_surface_release(graphics,&p->capture_front)&&!error)error=EIO;
 if(locked&&!ssx3_renderer_frame_unlock(r)&&!error)error=EIO;
 free(pixels);
 if(!error){r->clear_color_enabled=0;p->capture_clear_disabled=1;}
 return error;
}
int ssx3_native_gameplay_timer_draw(struct ssx3_native_gameplay_state *g,struct ssx3_renderer_process *rp)
{
 if(!g||!g->world||!g->world->render||!rp)return EINVAL;
 struct ssx3_gameplay_timer *timer=g->timer;
 if(!timer)return ENODATA;
 if(!timer->flags)return 0;
 struct ssx3_renderer *r=g->world->render->renderer;
 if(!r||rp->renderer!=r->owner)return ENODATA;
 if(!timer->font.font||!timer->text.text||!r->effect_assets||!ssx3_renderer_state_scope_available(r))return ENODATA;
 if(!r->camera||r->camera<r->owner->cameras||r->camera>=r->owner->cameras+3)return EBUSY;
 struct ssx3_native_font_instance *font=&timer->font.font->style;
 struct ssx3_render_state *prior=r->current_draw_state;
 prior[1]=prior[0];r->current_draw_state=prior+1;
 struct ssx3_camera_state *camera=r->camera;memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,&rp->view)){ssx3_renderer_pop_camera(r);r->current_draw_state=prior;return EBUSY;}
 *r->current_draw_state=r->globals->default_state;
 struct ssx3_render_state *state=r->current_draw_state;
 state->raster=(state->raster&0xfff3ffffu)|0x100000u;state->raster&=0xfffe7fffu;
 state->raster=(state->raster&0xffff8a7fu)|0xa00u;state->raster=(state->raster&0xffffff97u)|0x14u;
 state->sort_mode=(state->sort_mode&0x03ffffffu)|0x80000000u;
 ssx3_renderer_view_stack_identity(r,&rp->view);
 float width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));
 float height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 float rect[4]={0,0,width,height};int ok=ssx3_renderer_set_camera_viewport(r,rect,1);
 if(ok){
  ssx3_renderer_set_orthographic(r,0,0,640,480,0,1,1,0);
  font->color[0]=font->color[1]=font->color[2]=1.0f;font->color[3]=0.0f;
  font->shadow_color[0]=1.0f;font->shadow_color[1]=font->shadow_color[2]=font->shadow_color[3]=0.0f;
  font->scale_x=ssx3_native_original_mul_f32(font->base_scale_x,0x1.666666p-1f);
  font->scale_y=ssx3_native_original_mul_f32(font->base_scale_y,0x1.666666p-1f);
  font->shadow_x=font->shadow_y=3.0f;
  float w=ssx3_native_font_measure16(font,font->scale_x,font->scale_y,timer->text.text,NULL,0);
  float x=ssx3_native_original_sub_f32(620.0f,w);
  double h=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(font->asset->line_height),font->base_scale_y);
  h=ssx3_native_pc24_mul_extended(h,0x1.666666p-2f);
  float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(h,445.0f));
  ssx3_native_font_draw16(r,&r->owner->commands,font,x,y,timer->text.text);
  font->shadow_x=font->shadow_y=2.0f;
  float phase=ssx3_native_original_sub_f32(timer->elapsed,1.0f);
  if(ssx3_native_original_compare_f32(phase,0.0f)==SSX3_NUM_LESS)phase=-phase;
  float center[4]={ssx3_native_original_sub_f32(x,17.0f),445.0f,0,1};
  float extent[2]={ssx3_native_original_mul_f32(phase,18.0f),18.0f},uv0[2]={0,0},uv1[2]={1,1},color[4]={1,1,1,1};
  state->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[70];
  struct ssx3_rotated_quad_input q={.center=center,.extent=extent,.uv0=uv0,.uv1=uv1,.color=color};
  ssx3_native_produce_quad(r,&r->owner->commands,&q);ok=!ssx3_renderer_has_error(r);
 }
 if(!ssx3_renderer_view_stack_pop(r,&rp->view))ok=0;
 ssx3_renderer_pop_camera(r);r->current_draw_state=prior;
 return ok?0:(r->native_error?r->native_error:EIO);
}
static int stream_pause_overlay(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_gameplay_stream_pause *p=g->stream_pause;struct ssx3_renderer *r=p->renderer;
 struct ssx3_renderer_process *rp=g->process->startup?g->process->startup->renderer_process:NULL;
 if(!rp||rp->renderer!=r->owner||!r->globals||!ssx3_renderer_state_scope_available(r))return ENODATA;
 if(!r->camera||r->camera<r->owner->cameras||r->camera>=r->owner->cameras+3)return EBUSY;
 struct ssx3_render_state *prior=r->current_draw_state;prior[1]=prior[0];r->current_draw_state=prior+1;
 struct ssx3_camera_state *camera=r->camera;memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,&rp->view)){ssx3_renderer_pop_camera(r);r->current_draw_state=prior;return EBUSY;}
 *r->current_draw_state=r->globals->default_state;
 struct ssx3_render_state *state=r->current_draw_state;
 state->raster=(state->raster&0xfff3ffffu)|0x100000u;state->raster&=0xfffe7fffu;state->raster&=0xffff807fu;
 state->texture_id[0]=(int16_t)(uint16_t)p->texture;
 ssx3_renderer_view_stack_identity(r,&rp->view);
 float width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r));float height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 float rect[4]={0,0,width,height};int ok=ssx3_renderer_set_camera_viewport(r,rect,1);
 if(ok){ssx3_renderer_set_orthographic(r,0,0,width,height,0,1,0,0);
  struct ssx3_native_strip_vertex vertices[4]={0};
  for(unsigned i=0;i<4;i++){vertices[i].red=vertices[i].green=vertices[i].blue=vertices[i].alpha=255;
   vertices[i].u=(i&1u)?1.0f:0.0f;vertices[i].v=(i&2u)?1.0f:0.0f;
   vertices[i].position[0]=(i&1u)?ssx3_native_original_add_f32(p->x,p->width):p->x;
   vertices[i].position[1]=(i&2u)?ssx3_native_original_add_f32(p->y,p->height):p->y;}
  ssx3_native_produce_strip(r,&r->owner->commands,4,vertices);ok=!ssx3_renderer_has_error(r);
 }
 if(!ssx3_renderer_view_stack_pop(r,&rp->view))ok=0;
 ssx3_renderer_pop_camera(r);r->current_draw_state=prior;
 if(!ok)return r->native_error?r->native_error:EIO;
 int e=ssx3_native_gameplay_timer_draw(g,rp);if(e)return e;
 ssx3_native_renderer_frame(r,&r->owner->commands);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
static int stream_pause_restore(struct ssx3_gameplay_stream_pause *p)
{
 if(!ssx3_renderer_drain(p->renderer->owner))return p->renderer->native_error?p->renderer->native_error:EIO;
 p->renderer->clear_color_enabled=1;p->capture_clear_disabled=0;return 0;
}
int ssx3_native_gameplay_stream_pause_draw(struct ssx3_native_gameplay_state *g,int ready,int *advance)
{
 if(!g||!advance||!g->stream_pause||!g->process||!g->process->callbacks||!g->process->frontend||!g->process->frontend->game_loop||!g->timer)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_gameplay_stream_pause *p=g->stream_pause;struct ssx3_native_game_loop *loop=g->process->frontend->game_loop;
 *advance=0;
 if(!ready){
  if(!p->active){int e=ssx3_native_gameplay_stream_pause_capture(g);if(e)return e;
   p->active=1;p->cooldown=1;p->pause_tick=atomic_load_explicit(&loop->game_updates,memory_order_relaxed);g->timer->flags|=1u;}
  return stream_pause_overlay(g);
 }
 if(p->active){int e=stream_pause_restore(p);if(e)return e;p->active=0;}
 if(p->cooldown){
  uint32_t bits=atomic_load_explicit(&loop->game_updates,memory_order_relaxed)-p->pause_tick;int32_t elapsed;memcpy(&elapsed,&bits,4);
  float frequency=ssx3_native_original_i32_f32(loop->frequency);
  uint32_t threshold_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(frequency,0.5f));int32_t threshold;memcpy(&threshold,&threshold_bits,4);
  if(elapsed>=threshold){p->cooldown=0;g->timer->flags&=~1u;if(!g->timer->flags)g->timer->elapsed=0.0f;}
  else g->timer->flags|=1u;
 }
 *advance=1;return 0;
}
int ssx3_native_gameplay_patch_world(struct ssx3_native_gameplay_state *g,struct ssx3_patch_source_world *out)
{
 if(!g||!g->constructed||!g->world||!g->world->render||!g->world->render->renderer||!out)return EINVAL;
 struct ssx3_gameplay_world *world=g->world;struct ssx3_render_world *render=world->render;struct ssx3_renderer *r=render->renderer;
 if(!ssx3_renderer_is_source(r))return EPERM;
 if(!world->lights_constructed||!world->light_settings||world->closing)return EBUSY;
 *out=(struct ssx3_patch_source_world){.disabled=(int32_t)r->globals->patch_disabled,
  .disable_reflection=(int32_t)r->globals->patch_reflection_disabled,.special_group=render->patch_special_group,
  .special_divisor_owner=&render->patch_special_divisor,.warp_enabled=r->warp_enabled,.warp=&render->warp,
  .tint_scale=ssx3_avalanche_process_tuning()->particle_color_scale,.avalanche=g->process?&g->process->avalanche:NULL,.light_cache=&world->light_cache,
  .light_regions=&world->light_regions,.setting_world=world->light_settings,.setting_query=&world->light_query,.frame=r->frame_number};
 memcpy(out->tint_fallback_argb,render->homogeneous_origin,sizeof out->tint_fallback_argb);
 return 0;
}
static int gameplay_scene_frame(struct ssx3_native_gameplay_state *g,int *value)
{
 int e=ssx3_native_gameplay_scene_draw(g);
 if(e){if(!((e==EBUSY||e==EAGAIN)&&g->scene_frame.stage))g->production_draw_error=e;return e;}
 *value=1;return 0;
}
int ssx3_gameplay_draw_frame(struct ssx3_native_gameplay_state *g,struct ssx3_native_game_state_fade *fade,int *value)
{
 if(!g||!fade||!value||!g->constructed||!g->process||!g->process->callbacks||!g->process->frontend||!g->process->startup)return EINVAL;
 *value=0;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->replay_restore_active)return EBUSY;
 if(g->replay_restore_damaged)return ENOTRECOVERABLE;
 if(g->production_draw_error)return g->production_draw_error;
 if(g->module_stop_active||g->module_runtime_unpublished||g->activation.stage)return EBUSY;
 if(g->scene_frame.stage)return gameplay_scene_frame(g,value);
 struct ssx3_native_first_state_process *frontend=g->process->frontend;
 struct ssx3_renderer_owner *owner=frontend->renderer_owner;
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;
 if(!owner||!frontend->renderer||frontend->renderer!=&owner->renderer||!rp||rp->renderer!=owner||!g->views||!g->stream_pause)return ENODATA;
 unsigned char ready=0;
 if(!ssx3_renderer_frame_ready(owner,&ready))return g->production_draw_error=frontend->renderer->native_error?frontend->renderer->native_error:EIO;
 if(!ready)return 0;
 int e=ssx3_game_view_layout_stream_update(g->views);if(e)return g->production_draw_error=e;
 int stream_ready=0;
 if(!g->field_9c){
  e=ssx3_game_view_layout_stream_ready(g->views,&stream_ready);if(e)return g->production_draw_error=e;
  if(!stream_ready)g->field_9c=g->field_9d=1;
 }
 int advance=0;e=ssx3_native_gameplay_stream_pause_draw(g,stream_ready,&advance);
 if(e)return g->production_draw_error=e;
 if(!advance){*value=1;return 0;}
 int opaque=0,native=0;
 if(!ssx3_native_game_state_fade_draw(fade,frontend->renderer,&owner->commands,&rp->view,&opaque,&native))
  return g->production_draw_error=native?native:EIO;
 if(opaque){*value=1;return 0;}
 return gameplay_scene_frame(g,value);
}
int ssx3_native_gameplay_stream_pause_ready(struct ssx3_native_gameplay_state *g,int *ready)
{
 if(!g||!ready||!g->constructed||!g->stream_pause||!g->process||!g->process->callbacks)return EINVAL;
 *ready=0;if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_gameplay_stream_pause *p=g->stream_pause;
 /* E26C0 calls E2610/1BBBE0 only for a capture actually activated by E2B80.
  * No converted capture producer sets +4 yet. Preserve that boundary. */
 if(p->active){int e=stream_pause_restore(p);if(e)return e;}
 *ready=1;return 0;
}
int ssx3_native_gameplay_close_stream_pause(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed)return EINVAL;
 struct ssx3_gameplay_stream_pause *p=g->stream_pause;if(!p)return 0;
 if(p->capture_front&&!ssx3_surface_release(p->renderer->graphics,&p->capture_front))return EBUSY;
 if(p->capture_clear_disabled){if(!ssx3_renderer_drain(p->renderer->owner))return EIO;p->renderer->clear_color_enabled=1;p->capture_clear_disabled=0;}
 if(p->texture>=0){int error=0;if(!ssx3_renderer_texture_remove_on_source(p->renderer,(unsigned)p->texture,&error))
   return error?error:EBUSY;p->texture=-1;}
 free(p->capture);free(p);g->stream_pause=NULL;return 0;
}
/* CC AE8/CC 88D: actual GameModule +8C owner, retired after its
 * World resource records have been unregistered. */
int ssx3_native_gameplay_open_occlusion(struct ssx3_native_gameplay_state *o)
{if(!o||!o->constructed)return EINVAL;if(o->occlusion)return EBUSY;o->occlusion=calloc(1,sizeof *o->occlusion);return o->occlusion?0:ENOMEM;}
int ssx3_native_gameplay_close_occlusion(struct ssx3_native_gameplay_state *o)
{if(!o||!o->constructed)return EINVAL;if(!o->occlusion)return 0;if(o->world&&o->world->cc370_owner)return EBUSY;if(o->occlusion->count)return EBUSY;free(o->occlusion);o->occlusion=NULL;return 0;}
/* CCC0B and CC7B7: the real GameModule-owned category 0x80 pool. */
int ssx3_native_gameplay_open_dynamic_objects(struct ssx3_native_gameplay_state *o)
{
 if(!o||!o->constructed)return EINVAL;if(o->dynamic_objects)return EBUSY;
 o->dynamic_objects=calloc(1,sizeof *o->dynamic_objects);if(!o->dynamic_objects)return ENOMEM;
 return ssx3_grid_dynamic_object_pool_open(o->dynamic_objects);
}
int ssx3_native_gameplay_close_dynamic_objects(struct ssx3_native_gameplay_state *o)
{
 if(!o||!o->constructed)return EINVAL;if(!o->dynamic_objects)return 0;
 /* Actor/WScript services retain this pool pointer until registry unbind. */
 if(o->actor_registry)return EBUSY;
 if(o->dynamic_objects->slots){int e=ssx3_grid_dynamic_object_pool_close(o->dynamic_objects);if(e)return e;}
 free(o->dynamic_objects);o->dynamic_objects=NULL;return 0;
}
/* CCC3A/A6800 and CC teardown own this separate 16-byte object. */
int ssx3_native_gameplay_open_timer(struct ssx3_native_gameplay_state *g)
{if(!g||!g->constructed)return EINVAL;if(g->timer)return EBUSY;g->timer=calloc(1,sizeof *g->timer);return g->timer?0:ENOMEM;}
int ssx3_native_gameplay_close_timer(struct ssx3_native_gameplay_state *g)
{if(g&&(g->replay_restore_active||g->state_service.module_snapshot_active))return EBUSY;if(ssx3_gameplay_pause_transition_retained(g))return EBUSY;if(!g||!g->constructed)return EINVAL;if(g->simulation_frame.stage||g->stream_frame.stage)return EBUSY;if(g->activation.stage||(g->state_two.active||g->state_three.stage||g->state_three_update.stage||g->state_service.state_four_stage)||g->course_phase.script||g->state_service.state_one_stage||g->state_service.state_one_update_stage)return EBUSY;if(g->timer){ssx3_ui_locale_release_loan(&g->timer->text);ssx3_ui_fonts_release_loan(&g->timer->font);}free(g->timer);g->timer=NULL;return 0;}
/* CCB6B constructs the WScript parent and invokes 167D30. This native
 * owner exposes only the initialized queue subset needed by Human resets. */
/* CCB6B/1682E0 owns the section maps, list heads and 167D30 reset.
 * At this point World metadata has its initial, unloaded slot. */
int ssx3_native_gameplay_open_wscript(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->callbacks||!g->world||
    !g->world->constructing||!g->world->parent.constructed)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks)&&!ssx3_gameplay_prefix_is_worker(g))return EPERM;
 if(g->wscript_queue||g->wscript_full_constructed)return EBUSY;
 if(!g->world->parent.metadata.slots||g->world->parent.metadata.count>50)return ENODATA;
 struct ssx3_wscript_process *p=calloc(1,sizeof *p);if(!p)return ENOMEM;
 g->wscript_queue=p;g->wscript_full_constructed=1;
 ssx3_wscript_mission_lists_construct(p);
 p->mission_selector=-1;p->challenge_reset_selector=-1;
 for(unsigned i=0;i<64;i++)p->challenge_reset_values[i]=-1;
 ssx3_wscript_process_initialize_queue(p);
 int e=ssx3_gameplay_world_construct_maps(g->world);if(e)return e;
 e=ssx3_wscript_bind_map(p,&g->world->maps);if(e)return e;
 /* 166730 resets every already-live metadata section, if present. */
 for(size_t i=0;i<g->world->parent.metadata.count;i++){
  struct ssx3_grid_metadata_slot *slot=&g->world->parent.metadata.slots[i];
  if(slot->state>=2&&slot->value){e=ssx3_world_section_maps_reset(&g->world->maps.sections,(unsigned)i);if(e)return e;}
 }
 return 0;
}
/* 1666F0 first releases section maps, then the three mission lists. The
 * serialized loader/retirement caller must have joined all active users. */
int ssx3_native_gameplay_close_wscript(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->wscript_full_constructed)return g->wscript_queue?EBUSY:0;
 struct ssx3_wscript_process *p=g->wscript_queue;if(!p)return EINVAL;
 if((g->post_menu&&g->post_menu->retire_stage<SSX3_POST_MENU_CHILDREN_RETIRED)||
    g->process_registry_owned||g->actor_registry||p->actor_borrowers||p->vm_depth||p->actor_services||
    p->course_reset_running||(p->course_reset_owner&&p->course_reset_owner!=p)||p->current_object||p->current_impact||p->current_contact||p->mission_current||p->mission_child_current||
    (p->course_reset_stage&&p->course_reset_stage<6)||p->course_exit_stage==1)return EBUSY;
 if(g->roster&&g->roster->course&&!g->roster->closing)return EBUSY;
 if(p->map_process){
  ssx3_world_section_maps_close(&p->map_process->sections);
  struct ssx3_wscript_mission_node **heads[3]={&p->mission_pending,&p->mission_active,&p->mission_standby};
  for(unsigned i=0;i<3;i++)while(*heads[i]){struct ssx3_wscript_mission_node *n=*heads[i];*heads[i]=n->next;ssx3_wscript_mission_destroy(&n);}
  int e=ssx3_wscript_unbind_map(p);if(e)return e;
 }
 free(p);g->wscript_queue=NULL;g->wscript_full_constructed=0;return 0;
}
int ssx3_native_gameplay_open_wscript_queue(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->wscript_queue)return EBUSY;
 struct ssx3_wscript_process *p=calloc(1,sizeof *p);if(!p)return ENOMEM;
 ssx3_wscript_process_initialize_queue(p);g->wscript_queue=p;return 0;
}
int ssx3_native_gameplay_close_wscript_queue(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed)return EINVAL;if(!g->wscript_queue)return 0;
 if(g->wscript_full_constructed)return EBUSY;
 if(!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_wscript_process *p=g->wscript_queue;
 if((g->roster&&!g->roster->children_retired)||g->players||g->player_borrowers||g->actor_registry||p->actor_borrowers||p->event_count||
    p->current_object||p->mission_current||p->mission_active||p->mission_pending||p->mission_standby||
    p->course_reset_running||p->course_reset_owner||p->course_reset_stage||p->course_exit_stage||p->vm_depth||p->map_process||p->actor_services)return EBUSY;
 free(p);g->wscript_queue=NULL;return 0;
}
int ssx3_native_gameplay_open_players(struct ssx3_native_gameplay_state *owner)
{
 if(!owner||!owner->constructed)return EINVAL;
 if(owner->players)return EBUSY;
 owner->players=calloc(1,sizeof *owner->players);if(!owner->players)return ENOMEM;
 return ssx3_player_manager_construct(owner->players,owner);
}
int ssx3_native_gameplay_open_course_triggers(struct ssx3_native_gameplay_state *owner)
{
 if(!owner||!owner->constructed||!owner->process)return EINVAL;
 return ssx3_player_course_trigger_open(&owner->process->player.course_triggers,owner);
}
int ssx3_native_gameplay_close_course_triggers(struct ssx3_native_gameplay_state *owner)
{
 if(!owner||!owner->constructed||!owner->process)return EINVAL;
 if(owner->world&&owner->world->cc370_owner&&!owner->world->cc370_owner->closing)return EBUSY;
 return ssx3_player_course_trigger_close(&owner->process->player.course_triggers);
}
int ssx3_native_gameplay_close_players(struct ssx3_native_gameplay_state *owner)
{if(owner&&(owner->replay_restore_active||owner->state_service.module_snapshot_active))return EBUSY;if(ssx3_gameplay_pause_transition_retained(owner))return EBUSY;
 if(owner&&(owner->stream_frame.stage||owner->hud_stop.stage||owner->hud_stop.retained||owner->hud_stop.aborting||owner->ui_frame.stage||owner->ui_frame.abort_stage||owner->ui_frame.retire_context||(owner->process&&(owner->process->message_center.abort_active||owner->process->message_center.context))||owner->message_sound.stage||owner->pause_frame.abort_stage||owner->pause_frame.retire_child||owner->pause_frame.sound_abort_stage||owner->pause_frame.stage||owner->pause_frame.context||owner->pause_frame.stack_owned||owner->pause_frame.sound||owner->pause_audio_menu||owner->pause_request_menu||owner->pause_profile))return EBUSY;
 if(!owner||!owner->constructed)return EINVAL;
 if(owner->world&&owner->world->cc370_owner&&!owner->world->cc370_owner->closing){
  struct ssx3_gameplay_cc370 *course=owner->world->cc370_owner;
  if(course->stage!=19||!course->roster||!course->roster->closing)return EBUSY;
 }
 if(owner->simulation_frame.stage)return EBUSY;
 if((owner->state_two.active||owner->state_three.stage||owner->state_three_update.stage||owner->state_service.state_four_stage)||owner->state_service.course_transition_stage||owner->state_service.course_entry_stage||owner->state_service.state_one_stage||owner->state_service.state_one_update_stage||owner->state_service.state_one_source_owner||owner->course_phase.script)return EBUSY;
 if(!owner->players)return 0;
 if(owner->actor_registry)return EBUSY;
 int error=ssx3_player_manager_close(owner->players);if(error)return error;
 free(owner->players);owner->players=NULL;return 0;
}
int ssx3_native_gameplay_open_replay(struct ssx3_native_gameplay_state *owner)
{
 if(!owner||!owner->constructed)return EINVAL;
 if(owner->replay)return EBUSY;
 owner->replay=calloc(1,sizeof *owner->replay);if(!owner->replay)return ENOMEM;
 return ssx3_native_replay_construct(owner->replay);
}
int ssx3_native_gameplay_close_replay(struct ssx3_native_gameplay_state *owner)
{if(owner&&(owner->replay_restore_active||owner->state_service.module_snapshot_active))return EBUSY;if(ssx3_gameplay_pause_transition_retained(owner))return EBUSY;
 if(owner&&(owner->stream_frame.stage||owner->hud_stop.stage||owner->hud_stop.retained||owner->hud_stop.aborting||owner->ui_frame.stage||owner->ui_frame.abort_stage||owner->ui_frame.retire_context||(owner->process&&(owner->process->message_center.abort_active||owner->process->message_center.context))||owner->message_sound.stage||owner->pause_frame.abort_stage||owner->pause_frame.retire_child||owner->pause_frame.sound_abort_stage||owner->pause_frame.stage||owner->pause_frame.context||owner->pause_frame.stack_owned||owner->pause_frame.sound||owner->pause_audio_menu||owner->pause_request_menu||owner->pause_profile))return EBUSY;
 if(owner&&owner->players&&(owner->players->mission_construct.stage||owner->players->frame.active||owner->players->state3_physics_effects.active||owner->players->state3_through_physics_effects.stage))return EBUSY;
 if(!owner||!owner->constructed)return EINVAL;
 if(owner->roster&&owner->roster->course&&!owner->roster->closing)return EBUSY;
 if(owner->simulation_frame.stage)return EBUSY;
 if((owner->state_two.active||owner->state_three.stage||owner->state_three_update.stage||owner->state_service.state_four_stage)||owner->state_service.course_transition_stage||owner->state_service.course_entry_stage||owner->state_service.state_one_stage||owner->state_service.state_one_update_stage||owner->state_service.state_one_source_owner||owner->course_phase.script)return EBUSY;
 if(!owner->replay)return 0;
 int error=ssx3_native_replay_close(owner->replay);if(error)return error;
 free(owner->replay);owner->replay=NULL;return 0;
}
int ssx3_native_gameplay_owner_acquire_player(struct ssx3_native_gameplay_state *owner)
{
 if(!owner||!owner->constructed)return EINVAL;
 if(owner->retirement_quiesced)return EBUSY;
 if(owner->player_borrowers==UINT_MAX)return EOVERFLOW;
 ++owner->player_borrowers;return 0;
}
int ssx3_native_gameplay_open_surfaces(struct ssx3_native_gameplay_state *o)
{
 if(!o||!o->constructed||!o->process||!o->world)return EINVAL;
 if(o->surfaces||o->retired_surfaces||o->retirement_quiesced)return EBUSY;
 o->surfaces=calloc(1,sizeof *o->surfaces);if(!o->surfaces)return ENOMEM;
 return ssx3_surface_properties_cache_open(o->surfaces,&o->process->surface_tuning);
}
/* CCA4F allocates Nash with its query/cache slots empty. CC4F6 later starts
 * the surface cache on this same owner; CC70D stops it, CC8DB frees it. */
int ssx3_native_gameplay_construct_player_world(struct ssx3_native_gameplay_state *o)
{
 if(!o||!o->constructed)return EINVAL;if(o->player_world)return EBUSY;
 o->player_world=calloc(1,sizeof *o->player_world);if(!o->player_world)return ENOMEM;
 o->player_world_early=1;return 0;
}
int ssx3_native_gameplay_destroy_player_world(struct ssx3_native_gameplay_state *o)
{
 if(!o||!o->constructed)return EINVAL;if(!o->player_world)return 0;
 if(!o->player_world_early||o->player_world->world||o->player_borrowers||o->world)return EBUSY;
 free(o->player_world);o->player_world=NULL;o->player_world_early=0;return 0;
}
int ssx3_native_gameplay_start_player_world(struct ssx3_native_gameplay_state *o)
{
 if(!o||!o->constructed||!o->world||!o->surfaces)return EINVAL;
 if(o->retirement_quiesced)return EBUSY;
 if(o->player_world){if(!o->player_world_early||o->player_world->world)return EBUSY;}
 else {o->player_world=calloc(1,sizeof *o->player_world);if(!o->player_world)return ENOMEM;}
 return ssx3_player_world_owner_start(o->player_world,o->world);
}
int ssx3_native_gameplay_open_player_world(struct ssx3_native_gameplay_state *o)
{
 int e=ssx3_native_gameplay_open_surfaces(o);if(e)return e;
 return ssx3_native_gameplay_start_player_world(o);
}
int ssx3_native_gameplay_close_surfaces(struct ssx3_native_gameplay_state *o)
{
 if(!o||!o->constructed)return EINVAL;if(o->player_borrowers&&!o->retirement_quiesced)return EBUSY;
 if(o->world&&o->world->cc370_owner&&!o->world->cc370_owner->closing)return EBUSY;
 if(o->surfaces){
  if(o->player_borrowers){if(o->retired_surfaces)return EBUSY;o->retired_surfaces=o->surfaces;o->surfaces=NULL;}
  else {ssx3_surface_properties_cache_close(o->surfaces);free(o->surfaces);o->surfaces=NULL;}
 }
 return 0;
}
int ssx3_native_gameplay_stop_player_world(struct ssx3_native_gameplay_state *o)
{
 if(!o||!o->constructed)return EINVAL;if(o->player_borrowers&&!o->retirement_quiesced)return EBUSY;
 if(o->world&&o->world->cc370_owner&&!o->world->cc370_owner->closing)return EBUSY;
 if(o->player_world){ssx3_player_world_owner_stop(o->player_world);if(!o->player_world_early){free(o->player_world);o->player_world=NULL;}}
 return 0;
}
int ssx3_native_gameplay_close_player_world(struct ssx3_native_gameplay_state *o)
{
 int e=ssx3_native_gameplay_close_surfaces(o);if(e)return e;
 return ssx3_native_gameplay_stop_player_world(o);
}
int ssx3_native_gameplay_owner_release_player(struct ssx3_native_gameplay_state *owner)
{
 if(!owner||!owner->constructed||!owner->player_borrowers)return EINVAL;
 --owner->player_borrowers;
 if(!owner->player_borrowers&&owner->retired_surfaces){
  ssx3_surface_properties_cache_close(owner->retired_surfaces);free(owner->retired_surfaces);owner->retired_surfaces=NULL;
 }
 return 0;
}
int ssx3_native_gameplay_unpublish_runtime(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->published||!g->process||!g->module_stop_active)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->update_frame.stage||g->world||g->players||g->ui||g->restart_request.owner||g->course_restart.owner)return EBUSY;
 if(g->module_runtime_unpublished)return g->process->gameplay?EBUSY:0;
 if(g->process->gameplay!=g)return EINVAL;
 g->process->gameplay=NULL;g->module_runtime_unpublished=1;return 0;
}
int ssx3_native_gameplay_owner_close(struct ssx3_native_gameplay_state *owner)
{if(owner&&(owner->replay_restore_active||owner->state_service.module_snapshot_active||owner->restart_request.owner||owner->course_restart.owner))return EBUSY;if(ssx3_gameplay_pause_transition_retained(owner))return EBUSY;
 if(!owner)return EINVAL;
 if(owner->schedule.active||owner->schedule.starting||owner->schedule.aborting||owner->update_frame.handoff_generation)return EBUSY;
 if(owner->scene_frame.stage||owner->update_frame.stage||owner->simulation_frame.stage||owner->stream_frame.stage||owner->hud_stop.stage||owner->hud_stop.retained||owner->hud_stop.aborting||owner->ui_frame.stage||owner->ui_frame.abort_stage||owner->ui_frame.retire_context||(owner->process&&(owner->process->message_center.abort_active||owner->process->message_center.context))||owner->message_sound.stage||owner->pause_frame.abort_stage||owner->pause_frame.retire_child||owner->pause_frame.sound_abort_stage||owner->pause_frame.stage||owner->pause_frame.context||owner->pause_frame.stack_owned||owner->pause_frame.sound||owner->pause_audio_menu||owner->pause_request_menu||owner->pause_profile)return EBUSY;
 if((owner->state_two.active||owner->state_three.stage||owner->state_three_update.stage||owner->state_service.state_four_stage)||owner->course_phase.script||owner->script_channels)return EBUSY;
 if(!owner->constructed)return 0;
 if(owner->simulation_frame.stage||owner->activation_texture_marks||owner->loading_prefix||owner->course_archive||owner->stream_pause||owner->input_gate||owner->post_menu||owner->snowfall||owner->debug_font||owner->menu||owner->roster||owner->wscript_queue||owner->course_input||owner->timer||owner->sky||owner->fog||owner->lens||owner->course||owner->crowd2d||owner->crowd3d||owner->effect_groups||owner->actor_registry||owner->process_registry_owned||owner->occlusion||owner->property_caches||owner->dynamic_objects||owner->surface_effects||owner->player_borrowers||owner->avalanche_borrowers||owner->players||owner->world||owner->replay||owner->ui||owner->surfaces||owner->retired_surfaces||owner->player_world||owner->effect_settings||
    (owner->process&&owner->process->player.course_triggers.constructed)||
    owner->views||owner->viewport_effect||owner->transition[0]||owner->transition[1]||
    owner->splash.splash[0]||owner->splash.splash[1])return EBUSY;
 if(owner->published){
  if(!owner->process||(owner->process->gameplay!=owner&&
     !(owner->module_runtime_unpublished&&!owner->process->gameplay)))return EINVAL;
  if(owner->process->published_game_module&&owner->process->published_game_module!=owner)return EINVAL;
  owner->process->published_game_module=NULL;owner->process->gameplay=NULL;
 }
 *owner=(struct ssx3_native_gameplay_state){0};return 0;
}
int ssx3_native_gameplay_sound_view(const struct ssx3_native_gameplay_state *owner,
 const struct ssx3_native_game_view_layout **views,const int32_t **phase_state)
{
 if(!owner||!owner->constructed||!views||!phase_state)return EINVAL;
 if(owner->replay&&!owner->replay->constructed)return EINVAL;
 *views=owner->views;
 *phase_state=owner->replay?&owner->replay->state:NULL;
 return 0;
}
struct ssx3_transition_manager *ssx3_gameplay_module_transition(struct ssx3_native_gameplay_state *owner,int32_t index)
{
 if(!owner||!owner->constructed||index<0||index>=2)return NULL;
 return owner->transition[index];
}
const struct ssx3_game_splash_views *ssx3_gameplay_module_splash_views(struct ssx3_native_gameplay_state *owner)
{return owner&&owner->constructed?&owner->splash:NULL;}

int ssx3_native_gameplay_acquire_avalanche(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->world)return EINVAL;
 if(g->avalanche_borrowers==UINT_MAX)return EOVERFLOW;
 int e=ssx3_gameplay_world_acquire_avalanche(g->world);if(e)return e;
 ++g->avalanche_borrowers;return 0;
}
int ssx3_native_gameplay_release_avalanche(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->world||!g->avalanche_borrowers)return EINVAL;
 int e=ssx3_gameplay_world_release_avalanche(g->world);if(e)return e;
 --g->avalanche_borrowers;return 0;
}

/* CC35E tail-calls A6820 once per actual GameModule update. The initial
 * sum is stored as F32 before the x87 compare/subtract loop. */
int ssx3_native_gameplay_tick_timer(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->timer)return EINVAL;
 if(!g->timer->flags)return 0;
 float sum=ssx3_native_original_add_f32(g->timer->elapsed,0x1.111112p-6f);
 g->timer->elapsed=sum;
 double value=ssx3_native_pc24_load_extended(sum);
 const double limit=ssx3_native_pc24_load_extended(2.0f);
 if(ssx3_native_pc24_compare_registers(value,limit)==SSX3_NUM_GREATER){
  do {value=ssx3_native_pc24_sub_memory_extended(value,2.0f);}
  while(ssx3_native_pc24_compare_registers(value,limit)==SSX3_NUM_GREATER);
  g->timer->elapsed=ssx3_native_pc24_store_extended(value);
 }
 return 0;
}

/* CC615/146120: the fog particle renderer snapshots the actual shared
 * default render state and the renderer's authored mist selector (index69).
 * Particle production/draw 1461F0 remains outside this constructor. */
struct ssx3_gameplay_fog {
 struct ssx3_gameplay_world *world;
 struct ssx3_native_sphere_effect draw;
 int32_t count;unsigned drawing;
};
struct fog_snapshot_call {struct ssx3_renderer *renderer;struct ssx3_render_state state;uint16_t selector;};
static void fog_snapshot_source(void *argument)
{
 struct fog_snapshot_call *call=argument;
 call->state=call->renderer->globals->default_state;
 call->selector=(uint16_t)call->renderer->effect_assets->selectors[69];
}
int ssx3_native_gameplay_open_fog(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->world||!g->world->constructing||g->world->closing)return EINVAL;
 if(g->fog)return EBUSY;
 struct ssx3_gameplay_world *w=g->world;struct ssx3_renderer *r=w->render?w->render->renderer:NULL;
 if(!r||!r->globals||!r->effect_assets)return ENODATA;
 if(w->tail_effect_borrowers==UINT_MAX)return EOVERFLOW;
 struct ssx3_gameplay_fog *f=calloc(1,sizeof *f);if(!f)return ENOMEM;
 struct fog_snapshot_call call={.renderer=r};int native=0;
 if(!ssx3_renderer_source_call(r,fog_snapshot_source,&call,&native)){free(f);return native?native:EIO;}
 f->world=w;f->draw.state=call.state;
 f->draw.state.raster|=0x20000u;f->draw.state.raster=(f->draw.state.raster&0xffffff97u)|0x14u;
 f->draw.state.raster&=0xfffe7fffu;f->draw.state.sort_mode=(f->draw.state.sort_mode&0x03ffffffu)|0x18000000u;
 f->draw.state.raster=(f->draw.state.raster&0xfffffffdu)|1u;
 memcpy(&f->draw.state.texture_id[0],&call.selector,2);
 ++w->tail_effect_borrowers;g->fog=f;return 0;
}
int ssx3_native_gameplay_draw_fog(struct ssx3_native_gameplay_state *g,struct ssx3_grid_curve_instance *const *curves,size_t count,unsigned clipping)
{
 (void)clipping;
 if(!g||!g->fog||!g->world||!g->world->render||!g->world->render->renderer||(!curves&&count))return EINVAL;
 struct ssx3_gameplay_fog *f=g->fog;struct ssx3_renderer *r=g->world->render->renderer;
 if(!ssx3_renderer_is_source(r))return EPERM;
 if(f->world!=g->world||f->drawing)return EBUSY;
 if(count>128)return EOVERFLOW;
 struct ssx3_native_sphere_object *objects[128];
 for(size_t n=0;n<count;n++){
  struct ssx3_grid_curve_instance *c=curves[n];
  if(!c||!c->ready||!c->registered||!c->curve||!c->curve->ready||c->draw.groups!=&c->curve->draw)return ENODATA;
  objects[n]=&c->draw;
 }
 f->drawing=1;ssx3_native_submit_sphere_effect(r,&r->owner->commands,&f->draw,objects,(int32_t)count);f->drawing=0;
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}
int ssx3_native_gameplay_finish_fog(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->fog||!g->world||!g->world->render||!g->world->render->renderer)return EINVAL;
 if(!ssx3_renderer_is_source(g->world->render->renderer))return EPERM;
 if(g->fog->drawing)return EBUSY;
 return g->fog->count?ENOTSUP:0;
}
int ssx3_native_gameplay_close_fog(struct ssx3_native_gameplay_state *g)
{
 if(!g)return EINVAL;if(!g->fog)return 0;
 struct ssx3_gameplay_fog *f=g->fog;
 if(!f->world||!f->world->tail_effect_borrowers)return EINVAL;
 if(f->drawing)return EBUSY;
 if(f->world->cc370_owner&&!f->world->cc370_owner->closing)return EBUSY;
 --f->world->tail_effect_borrowers;free(f);g->fog=NULL;return 0;
}
/* Source 146790 initializes only an entry's selector and next/owner slot;
 * the remaining fields are written by the real producer before consumption. */
struct cc370_lens_entry {int32_t selector;struct ssx3_grid_spatial_marker *owner;uint16_t visible,onscreen;int32_t samples;float rectangle[4],clamped[4],screen[4],depth,angle;};
struct cc370_lens_item {float position,size,color[4];int32_t kind;};
struct cc370_lens_child {struct cc370_lens_entry entry;uint16_t visible,onscreen;
 struct cc370_lens_item items[9];unsigned count;float intensity;};
struct ssx3_gameplay_lens {
 struct ssx3_gameplay_world *world;struct ssx3_renderer *renderer;
 struct cc370_lens_entry entries[1024];struct cc370_lens_child child[4];
 uint32_t per_view_count[4],view_count;
 unsigned last[2],published;
 struct ssx3_lens_banks banks;
 int draw_error;
 unsigned drawing;
 uint8_t disabled;
};
int ssx3_native_gameplay_lens_set_view_count(struct ssx3_native_gameplay_state *g,uint32_t count)
{
 if(!g||!g->lens||count>2)return EINVAL;
 g->lens->view_count=count;return 0;
}
static int lens_read_visibility(struct ssx3_renderer *r,struct cc370_lens_entry *entry,float *value,int *pending)
{
 *value=0.0f;*pending=0;
 if(entry->selector<0)return 0;
 if(r->globals->occlusion_force_visible){*value=1.0f;return 0;}
 if((uint32_t)entry->selector>=512)return ERANGE;
 struct ssx3_game_query_slot *slot=&r->query_slots[entry->selector];
 if(slot->state!=2)return 0;
 if(!slot->available){
  if(!ssx3_graphics_resolve_query(r->graphics,slot))return EIO;
  if(!slot->available){*pending=1;return 0;}
 }
 *value=ssx3_native_occlusion_fraction(slot,entry->samples);slot->state=0;return 0;
}
int ssx3_lens_banks_select(struct ssx3_lens_banks *banks,unsigned physical,uint32_t cycle,unsigned sampled)
{
 if(!banks||physical>=2||sampled>1)return EINVAL;
 if(banks->valid&&banks->cycle==cycle&&(sampled||banks->sampled[physical]))return EBUSY;
 banks->valid=1;banks->cycle=cycle;
 banks->sampled[physical]=sampled;
 if(sampled)banks->offset^=1u;
 else banks->source[physical]=banks->selected=physical^banks->offset;
 return 0;
}
int ssx3_lens_banks_tail(struct ssx3_lens_banks *banks,unsigned physical,unsigned *source)
{
 if(!banks||physical>=2||!source)return EINVAL;
 if(banks->sampled[physical]){banks->sampled[physical]=0;return EAGAIN;}
 *source=banks->source[physical];return 0;
}
static void cc370_lens_frame(void *context)
{
 struct ssx3_gameplay_lens *lens=context;struct ssx3_renderer *r=lens->renderer;
 if(lens->disabled)return;
 int32_t bank=r->frame_number%2;if(bank<0||lens->view_count>2){ssx3_renderer_native_fail(r);return;}
 unsigned source;
 if(ssx3_lens_banks_tail(&lens->banks,(unsigned)bank,&source))return;
 bank=(int32_t)source;
 for(uint32_t view=0;view<lens->view_count;view++){
  unsigned index=(unsigned)bank*2u+view,other=((unsigned)bank^1u)*2u+view;
  struct cc370_lens_child *child=&lens->child[index];
  if(lens->world->render->lens_enabled&&child->entry.onscreen){
   float value;int pending;int error=lens_read_visibility(r,&child->entry,&value,&pending);
   if(error){ssx3_renderer_native_fail(r);return;}
   child->intensity=pending?lens->child[other].intensity:value;
  }
  if(lens->per_view_count[index]>256){ssx3_renderer_native_fail(r);return;}
  for(uint32_t i=0;i<lens->per_view_count[index];i++){
   struct cc370_lens_entry *entry=&lens->entries[index*256u+i];
   if(!entry->onscreen)continue;
   if(!entry->owner){ssx3_renderer_native_fail(r);return;}
   float value;int pending;int error=lens_read_visibility(r,entry,&value,&pending);
   if(error){ssx3_renderer_native_fail(r);return;}
   if(!pending)entry->owner->visibility[view]=value;
  }
 }
}
int ssx3_native_gameplay_lens_begin(struct ssx3_native_gameplay_state *g,unsigned view,
 struct ssx3_grid_spatial_marker *const *markers,size_t count)
{
 if(!g||!g->lens||!g->views||!g->process||!g->process->callbacks||(!markers&&count))return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_gameplay_lens *lens=g->lens;struct ssx3_renderer *r=lens->renderer;
 if(lens->draw_error)return lens->draw_error;
 if(lens->drawing||view>=g->views->active_count||g->views->active_count>2||count>256)return EINVAL;
 int32_t bank=r->frame_number%2;if(bank<0)return ERANGE;
 int e=ssx3_lens_banks_select(&lens->banks,(unsigned)bank,r->frame_sequence,0);if(e)return e;
 if(!view)lens->published=0;
 unsigned index=lens->banks.selected*2u+view;
 lens->disabled=1;lens->drawing=1;lens->view_count=g->views->active_count;
 lens->per_view_count[index]=0;
 for(size_t i=0;i<count;i++){
  struct ssx3_grid_spatial_marker *marker=markers[i];
  if(!marker||!marker->ready||!ssx3_scene_spatial_lifetime_retain(&marker->lifetime))return lens->draw_error=EINVAL;
  struct cc370_lens_entry *entry=&lens->entries[index*256u+i];
  if(entry->owner)ssx3_scene_spatial_lifetime_release(&entry->owner->lifetime);
  *entry=(struct cc370_lens_entry){.selector=-1,.owner=marker};
  ++lens->per_view_count[index];
 }
 return 0;
}
static float lens_scale(const struct ssx3_renderer *r)
{
 const struct ssx3_graphics *g=r->graphics;
 if(!g||!g->color_target||g->color_target!=r->default_color_target)return 1.0f;
 return ssx3_widescreen_scale(g->default_width,g->default_height);
}
static float lens_x(const struct ssx3_renderer *r,float x)
{
 float scale=lens_scale(r);if(scale==1.0f)return x;
 return ssx3_native_original_add_f32(320.0f,ssx3_native_original_div_f32(ssx3_native_original_sub_f32(x,320.0f),scale));
}
static unsigned lens_project(struct ssx3_renderer *r,const float point[4],float screen[4],int always)
{
 float view[4],clip[4];
 ssx3_native_project_vector(view,point,r->camera_matrix);
 ssx3_native_project_vector(clip,view,r->camera->first_transform);
 __m128 v=_mm_loadu_ps(clip),w=_mm_shuffle_ps(v,v,0xff),zero=_mm_setzero_ps();
 __m128 negative=_mm_sub_ps(zero,w);
 unsigned below=(unsigned)_mm_movemask_ps(_mm_cmpnle_ps(negative,v))&7u;
 unsigned above=(unsigned)_mm_movemask_ps(_mm_cmple_ps(w,v))&7u;
 unsigned clipped=below|(above<<3);
 if(clipped&&!always)return clipped;
 float x=ssx3_native_original_div_f32(clip[0],clip[3]);
 float y=ssx3_native_original_div_f32(clip[1],clip[3]);
 float z=ssx3_native_original_div_f32(clip[2],clip[3]);
 struct ssx3_camera_state *camera=r->camera;
 float hx=ssx3_native_original_mul_f32(camera->viewport[2],0.5f);
 float hy=ssx3_native_original_mul_f32(camera->viewport[3],-0.5f);
 double xvalue=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(x),1.0f);
 xvalue=ssx3_native_pc24_mul_extended(xvalue,hx);
 screen[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(xvalue,camera->viewport[0]));
 screen[0]=lens_x(r,screen[0]);
 double yvalue=ssx3_native_pc24_mul_pair_extended(y,hy);
 yvalue=ssx3_native_pc24_add_memory_extended(yvalue,camera->viewport[1]);
 screen[1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(yvalue,hy));
 double scale=ssx3_native_pc24_sub_extended(camera->far_depth,camera->near_depth);
 scale=ssx3_native_pc24_mul_extended(scale,16777215.0f);
 float depth_scale=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(scale,camera->far_depth));
 double bias=ssx3_native_pc24_mul_pair_extended(camera->near_depth,16777215.0f);
 float depth_bias=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(bias,camera->far_depth));
 screen[2]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(z,depth_scale),depth_bias));
 screen[3]=clip[3];return clipped;
}
static float lens_clamp(float low,float value,float high)
{
 enum ssx3_numeric_order a=ssx3_native_original_compare_f32(value,low);
 if(a==SSX3_NUM_LESS)return low;
 a=ssx3_native_original_compare_f32(value,high);
 if(a==SSX3_NUM_GREATER)return high;
 return value;
}
struct lens_projection {
 struct cc370_lens_child sun;
 struct cc370_lens_entry entries[256];
 unsigned count;
};
static int lens_prepare_sun(struct ssx3_native_gameplay_state *g,unsigned view,struct lens_projection *sample)
{
 if(!g||!g->lens||!g->views||!g->effect_settings||!g->effect_settings->constructed)return EINVAL;
 struct ssx3_gameplay_lens *lens=g->lens;struct ssx3_renderer *r=lens->renderer;
 if((!sample&&!lens->drawing)||lens->draw_error||view>=lens->view_count||!r->camera||!r->camera_matrix)return EINVAL;
 struct ssx3_player_effect_setting *first=g->effect_settings->records[6].settings[5];
 struct ssx3_player_effect_setting *setting=g->effect_settings->records[6+view].settings[5];
 if(!first||!setting||first->kind!=9||setting->kind!=9)return ENODATA;
 int32_t bank=r->frame_number%2;if(bank<0)return ERANGE;
 struct cc370_lens_child *child=sample?&sample->sun:&lens->child[lens->banks.selected*2u+view];
 if(first->integer==-1){child->entry.visible=child->entry.onscreen=0;return 0;}
 float yaw=ssx3_native_original_mul_f32(setting->current[1],0x1.1df46ap-6f);
 float pitch=ssx3_native_original_mul_f32(setting->current[0],0x1.1df46ap-6f);
 enum ssx3_numeric_order pitch_order=ssx3_native_original_compare_f32(pitch,0.0f),yaw_order=ssx3_native_original_compare_f32(yaw,0.0f);
 if(pitch_order==SSX3_NUM_EQUAL||pitch_order==SSX3_NUM_UNORDERED||yaw_order==SSX3_NUM_EQUAL||yaw_order==SSX3_NUM_UNORDERED){
  yaw=ssx3_native_original_mul_f32(lens->world->render->lens_tuning.sun_yaw,0x1.1df46ap-6f);
  pitch=ssx3_native_original_mul_f32(lens->world->render->lens_tuning.sun_pitch,0x1.1df46ap-6f);
 }
 float cy,sy,cp,sp;
 if(!ssx3_native_original_sincos_f32(yaw,&cy,&sy)||!ssx3_native_original_sincos_f32(pitch,&cp,&sp))return EDOM;
 float negative[4],origin[4];ssx3_native_sse_sub4(negative,lens->world->render->zero_vector,r->camera_matrix+12);
 if(!ssx3_native_pc24_transform(origin,negative,r->camera_matrix))return EIO;
 float distance=ssx3_native_original_sub_f32(r->camera->far_depth,500.0f);
 float direction[4]={ssx3_native_original_mul_f32(cp,sy),ssx3_native_original_mul_f32(cp,cy),sp,0};
 __m128 position=_mm_add_ps(_mm_loadu_ps(origin),_mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(distance)));
 float point[4];_mm_storeu_ps(point,position);point[3]=1.0f;float screen[4];
 if(lens_project(r,point,screen,0)){child->entry.visible=child->entry.onscreen=0;child->intensity=0;return 0;}
 child->entry.visible=child->entry.onscreen=1;memcpy(child->entry.screen,screen,sizeof screen);
 float x=ssx3_native_original_sub_f32(screen[0],8.0f),y=ssx3_native_original_sub_f32(screen[1],8.0f);
 child->entry.rectangle[0]=ssx3_native_original_sub_f32(screen[0],8.0f);
 child->entry.rectangle[1]=ssx3_native_original_sub_f32(screen[1],8.0f);
 child->entry.rectangle[2]=child->entry.rectangle[3]=16.0f;
 float right=ssx3_native_original_sub_f32(lens_x(r,ssx3_native_original_add_f32(r->camera->viewport[2],r->camera->viewport[0])),16.0f);
 float bottom=ssx3_native_original_sub_f32(ssx3_native_original_add_f32(r->camera->viewport[3],r->camera->viewport[0]),16.0f);
 child->entry.clamped[0]=lens_clamp(lens_scale(r)==1.0f?0.0f:lens_x(r,r->camera->viewport[0]),x,right);child->entry.clamped[1]=lens_clamp(0,y,bottom);
 child->entry.clamped[2]=child->entry.clamped[3]=16.0f;
 child->entry.depth=screen[2];
 if(sample)return 0;
 child->entry.selector=ssx3_native_produce_occlusion(r,&r->owner->commands,child->entry.rectangle,child->entry.depth);
 child->entry.samples=256;
 if(ssx3_renderer_has_error(r))return lens->draw_error=r->native_error?r->native_error:EIO;
 return 0;
}
static int lens_prepare_markers(struct ssx3_native_gameplay_state *g,unsigned view,struct lens_projection *sample)
{
 if(!g||!g->lens||!g->views)return EINVAL;
 struct ssx3_gameplay_lens *lens=g->lens;struct ssx3_renderer *r=lens->renderer;
 if((!sample&&!lens->drawing)||lens->draw_error||!r->camera||!r->camera_matrix||view>=lens->view_count)return EINVAL;
 int32_t bank=r->frame_number%2;if(bank<0)return ERANGE;
 unsigned index=lens->banks.selected*2u+view;
 unsigned count=sample?sample->count:lens->per_view_count[index];
 struct cc370_lens_entry *entries=sample?sample->entries:&lens->entries[index*256u];
 for(uint32_t i=0;i<count;i++){
  struct cc370_lens_entry *entry=&entries[i];struct ssx3_grid_spatial_marker *marker=entry->owner;
  float point[4]={marker->position[0],marker->position[1],marker->position[2],1.0f};
  float screen[4];unsigned clipped=lens_project(r,point,screen,0);
  if(clipped){entry->visible=entry->onscreen=0;continue;}
  entry->visible=1;memcpy(entry->screen,screen,sizeof screen);
  float depth=ssx3_native_original_div_f32(screen[2],16777215.0f);
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(depth,ssx3_grid_spatial_marker_tuning.depth_cutoff);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)continue;
  entry->onscreen=1;
  uint32_t wb=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(depth,800.0f));
  uint32_t hb=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(depth,400.0f));
  int32_t width,height;memcpy(&width,&wb,4);memcpy(&height,&hb,4);
  if(width<1)width=1;else if(width>16)width=16;
  if(height<1)height=1;else if(height>8)height=8;
  entry->rectangle[0]=ssx3_native_original_sub_f32(screen[0],ssx3_native_original_i32_f32(width/2));
  entry->rectangle[1]=ssx3_native_original_sub_f32(screen[1],ssx3_native_original_i32_f32(height/2));
  entry->rectangle[2]=ssx3_native_original_i32_f32(width);entry->rectangle[3]=ssx3_native_original_i32_f32(height);
  float clamp_x=ssx3_native_original_sub_f32(screen[0],8.0f),clamp_y=ssx3_native_original_sub_f32(screen[1],4.0f);
  float right=ssx3_native_original_sub_f32(lens_x(r,ssx3_native_original_add_f32(r->camera->viewport[0],r->camera->viewport[2])),16.0f);
  float bottom=ssx3_native_original_sub_f32(ssx3_native_original_add_f32(r->camera->viewport[1],r->camera->viewport[3]),8.0f);
  entry->clamped[0]=lens_clamp(lens_scale(r)==1.0f?0.0f:lens_x(r,r->camera->viewport[0]),clamp_x,right);entry->clamped[1]=lens_clamp(0,clamp_y,bottom);
  entry->clamped[2]=16.0f;entry->clamped[3]=8.0f;
  float radius=0;switch(marker->flags&0x70u){case 0x10:radius=ssx3_grid_spatial_marker_tuning.query_radius[0];break;case 0x20:radius=ssx3_grid_spatial_marker_tuning.query_radius[1];break;case 0x40:radius=ssx3_grid_spatial_marker_tuning.query_radius[2];break;}
  for(unsigned k=0;k<3;k++)point[k]=ssx3_native_original_sub_f32(marker->position[k],ssx3_native_original_mul_f32(r->camera_matrix[4*k+2],radius));
  float back[4];(void)lens_project(r,point,back,1);entry->depth=back[2];
  float relative=ssx3_native_original_sub_f32(screen[0],lens_x(r,r->camera->viewport[0]));
  double angle=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(relative),ssx3_native_pc24_load_extended(relative));
  float angle_width=r->camera->viewport[2];float scale=lens_scale(r);if(scale!=1.0f)angle_width=ssx3_native_original_div_f32(angle_width,scale);
  angle=ssx3_native_pc24_divide_memory(angle,angle_width);
  float normalized=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(angle,1.0f));
  entry->angle=ssx3_native_original_mul_f32(normalized,0x1.921fb6p+0f);
  if(sample)continue;
  entry->selector=ssx3_native_produce_occlusion(r,&r->owner->commands,entry->rectangle,entry->depth);
  if(ssx3_renderer_has_error(r))return lens->draw_error=r->native_error?r->native_error:EIO;
  entry->samples=width*height;
 }
 return 0;
}
static int lens_draw_sun(struct ssx3_native_gameplay_state *g,unsigned view,struct lens_projection *sample)
{
 if(!g||!g->lens||!g->process||!g->process->startup||!g->effect_settings||view>=2)return EINVAL;
 struct ssx3_gameplay_lens *lens=g->lens;struct ssx3_renderer *r=lens->renderer;
 if((!sample&&!lens->drawing)||lens->draw_error||view>=lens->view_count||!r->camera||!r->effect_assets||!ssx3_renderer_state_scope_available(r))return EINVAL;
 int32_t bank=r->frame_number%2;if(bank<0)return ERANGE;
 struct cc370_lens_child *child=sample?&sample->sun:&lens->child[lens->banks.selected*2u+view];if(!child->entry.visible||!lens->world->render->lens_enabled)return 0;
 struct ssx3_player_effect_setting *setting=g->effect_settings->records[6+view].settings[5];
 struct ssx3_player_effect_setting *first=g->effect_settings->records[6].settings[5];
 if(!setting||!first||setting->kind!=9||first->kind!=9)return ENODATA;
 float alpha=ssx3_native_original_mul3_f32(setting->current[5],child->intensity,1.0f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(alpha,0.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)return 0;
 int32_t selector=setting->integer;if(selector<0||selector>=SSX3_EFFECT_ASSET_COUNT-51)return ERANGE;
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;
 if(!rp||rp->renderer!=r->owner||!r->globals)return ENODATA;
 struct ssx3_camera_state *camera=r->camera;if(camera<r->owner->cameras||camera>=r->owner->cameras+3)return EBUSY;
 struct ssx3_render_state *prior=r->current_draw_state;prior[1]=prior[0];r->current_draw_state=prior+1;
 float viewport[4];memcpy(viewport,camera->viewport,sizeof viewport);
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,&rp->view)){ssx3_renderer_pop_camera(r);r->current_draw_state=prior;return EBUSY;}
 struct ssx3_render_state *state=r->current_draw_state;*state=r->globals->default_state;
 ssx3_renderer_set_orthographic(r,viewport[0],viewport[1],viewport[2],viewport[3],0,1,1,0);
 ssx3_renderer_view_stack_identity(r,&rp->view);
 state->raster|=0x20000u;state->raster=(state->raster&~0x1dff80u)|0x100000u|0xa00u;
 state->sort_mode&=0xfcffffffu;state->sort_mode&=0xff00001fu;
 state->raster=(state->raster&0xffffff9fu)|0x1cu;state->sort_mode=(state->sort_mode&0x03ffffffu)|0x20000000u;
 state->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[51+selector];
 float extent_value=ssx3_native_float_equal(setting->current[8],1.0f)?lens->world->render->lens_tuning.sun_extent:setting->current[8];
 float center[4]={child->entry.screen[0],child->entry.screen[1],0,1};float extent[2]={extent_value,extent_value};
 float uv0[2]={0,0},uv1[2]={1,1},color[4]={alpha,setting->current[2],setting->current[3],setting->current[4]};
 struct ssx3_rotated_quad_input q={center,extent,uv0,uv1,color,0,0};ssx3_native_produce_quad(r,&r->owner->commands,&q);
 state->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[45];
 float width=ssx3_native_original_div_f32(ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r)),2.0f);
 float height=ssx3_native_original_div_f32(ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r)),2.0f);
 if(lens_scale(r)!=1.0f){width=lens_x(r,ssx3_native_original_add_f32(viewport[0],ssx3_native_original_mul_f32(viewport[2],0.5f)));height=ssx3_native_original_add_f32(viewport[1],ssx3_native_original_mul_f32(viewport[3],0.5f));}
 float dx=ssx3_native_original_sub_f32(child->entry.screen[0],width);
 float dy=ssx3_native_original_sub_f32(child->entry.screen[1],height);
 for(unsigned i=0;i<child->count&&!ssx3_renderer_has_error(r);i++){
  struct cc370_lens_item *item=&child->items[i];
  center[0]=ssx3_native_original_add_f32(ssx3_native_original_mul_f32(dx,item->position),width);
  center[1]=ssx3_native_original_add_f32(ssx3_native_original_mul_f32(dy,item->position),height);
  extent[0]=extent[1]=ssx3_native_original_mul_f32(lens->world->render->lens_tuning.flare_scale,item->size);
  memcpy(color,item->color,sizeof color);
  color[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_mul_pair_extended(first->current[7],child->intensity),color[0]));
  switch(item->kind){case 0:uv0[0]=0;uv0[1]=0;uv1[0]=0.5f;uv1[1]=0.5f;break;
   case 1:uv0[0]=0.5f;uv0[1]=0;uv1[0]=1;uv1[1]=0.5f;break;
   case 2:uv0[0]=0;uv0[1]=0.5f;uv1[0]=0.5f;uv1[1]=1;break;
   case 3:uv0[0]=0.5f;uv0[1]=0.5f;uv1[0]=1;uv1[1]=1;break;
   default:uv0[0]=uv0[1]=0;uv1[0]=uv1[1]=1;break;}
  ssx3_native_produce_quad(r,&r->owner->commands,&q);
 }
 int ok=ssx3_renderer_view_stack_pop(r,&rp->view);ssx3_renderer_pop_camera(r);r->current_draw_state=prior;
 if(!ok||ssx3_renderer_has_error(r))return lens->draw_error=r->native_error?r->native_error:EIO;
 return 0;
}
uint32_t ssx3_lens_marker_raster(uint32_t raster)
{
 return (raster&~(0x1c0000u|0x18000u|0x7f80u|0x7cu))|0x40000u|0x20000u|0xa00u|0x1cu;
}
static int lens_draw_markers(struct ssx3_native_gameplay_state *g,unsigned view,struct lens_projection *sample)
{
 if(!g||!g->lens||!g->views)return EINVAL;
 struct ssx3_gameplay_lens *lens=g->lens;struct ssx3_renderer *r=lens->renderer;
 if((!sample&&!lens->drawing)||lens->draw_error||view>=lens->view_count||!r->effect_assets||!ssx3_renderer_state_scope_available(r))return EINVAL;
 int32_t bank=r->frame_number%2;if(bank<0)return ERANGE;
 struct ssx3_render_state *prior=r->current_draw_state;prior[1]=prior[0];r->current_draw_state=prior+1;
 struct ssx3_render_state *state=r->current_draw_state;*state=r->globals->default_state;
 state->raster=ssx3_lens_marker_raster(state->raster);
 state->sort_mode=(state->sort_mode&0xfeffffffu)|0x02000000u;
 state->sort_mode&=0xff00001fu;
 state->sort_mode=(state->sort_mode&0x03ffffffu)|0x1c000000u;
 unsigned index=lens->banks.selected*2u+view;
 unsigned count=sample?sample->count:lens->per_view_count[index];
 struct cc370_lens_entry *entries=sample?sample->entries:&lens->entries[index*256u];
 for(uint32_t i=0;i<count;i++){
  struct cc370_lens_entry *entry=&entries[i];if(!entry->visible)continue;
  struct ssx3_grid_spatial_marker *marker=entry->owner;
  double a=ssx3_native_pc24_mul_pair_extended(marker->color[0],marker->color[0]);
  double b=ssx3_native_pc24_mul_pair_extended(marker->color[1],marker->color[1]);
  double c=ssx3_native_pc24_mul_pair_extended(marker->color[2],marker->color[2]);
  float square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_add_registers(a,b),c));
  float length=ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(square)));
  float color[4]={entry->onscreen?marker->visibility[view]:1.0f,marker->color[0],marker->color[1],marker->color[2]};
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(length,0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_GREATER||order==SSX3_NUM_UNORDERED){
   float inverse=ssx3_native_original_div_f32(1.0f,length);
   for(unsigned k=1;k<4;k++)color[k]=ssx3_native_original_mul_f32(inverse,color[k]);
  }
  order=ssx3_native_original_compare_f32(color[0],0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)continue;
  float radius=0;uint32_t kind=marker->flags&0x70u;
  if(kind==0x10u||kind==0x40u){radius=ssx3_grid_spatial_marker_tuning.radius[kind==0x10u?0:2];state->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[53];}
  else if(kind==0x20u){radius=ssx3_grid_spatial_marker_tuning.radius[1];state->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[54];}
  float center[4]={marker->position[0],marker->position[1],marker->position[2],1.0f};
  float extent[2]={radius,radius},uv0[2]={0,0},uv1[2]={1,1};
  struct ssx3_rotated_quad_input q={center,extent,uv0,uv1,color,entry->angle,2};
  ssx3_native_produce_rotated_quads(r,&r->owner->commands,&q);
  if(ssx3_renderer_has_error(r)){r->current_draw_state=prior;return lens->draw_error=r->native_error?r->native_error:EIO;}
 }
 r->current_draw_state=prior;return 0;
}
int ssx3_native_gameplay_lens_prepare_sun(struct ssx3_native_gameplay_state *g,unsigned view)
{return lens_prepare_sun(g,view,NULL);}
int ssx3_native_gameplay_lens_prepare_markers(struct ssx3_native_gameplay_state *g,unsigned view)
{return lens_prepare_markers(g,view,NULL);}
int ssx3_native_gameplay_lens_draw_sun(struct ssx3_native_gameplay_state *g,unsigned view)
{return lens_draw_sun(g,view,NULL);}
int ssx3_native_gameplay_lens_draw_markers(struct ssx3_native_gameplay_state *g,unsigned view)
{return lens_draw_markers(g,view,NULL);}
int ssx3_native_gameplay_lens_end(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->lens||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_gameplay_lens *lens=g->lens;if(!lens->drawing)return EINVAL;
 if(lens->draw_error)return lens->draw_error;
 lens->drawing=0;lens->disabled=0;return 0;
}
int ssx3_native_gameplay_lens_draw_view(struct ssx3_native_gameplay_state *g,unsigned view,
 struct ssx3_grid_spatial_marker *const *markers,size_t count)
{
 int error=ssx3_native_gameplay_lens_begin(g,view,markers,count);if(error)return error;
 error=ssx3_native_gameplay_lens_prepare_sun(g,view);if(error)return g->lens->draw_error=error;
 error=ssx3_native_gameplay_lens_prepare_markers(g,view);if(error)return g->lens->draw_error=error;
 error=ssx3_native_gameplay_lens_draw_sun(g,view);if(error)return g->lens->draw_error=error;
 error=ssx3_native_gameplay_lens_draw_markers(g,view);if(error)return g->lens->draw_error=error;
 error=ssx3_native_gameplay_lens_end(g);if(error)return error;
 struct ssx3_gameplay_lens *lens=g->lens;
 lens->last[view]=lens->banks.selected*2u+view;
 lens->published|=1u<<view;
 return 0;
}
int ssx3_gameplay_lens_sample_begin(struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r,unsigned count)
{
 if(!g||!g->lens||!r||!count||count>2||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_gameplay_lens *lens=g->lens;
 if(lens->draw_error)return lens->draw_error;
 if(lens->drawing||lens->disabled||lens->renderer!=r||r->frame_number%2<0)return EBUSY;
 if(lens->view_count!=count||lens->published!=((1u<<count)-1u))return EAGAIN;
 return ssx3_lens_banks_select(&lens->banks,(unsigned)(r->frame_number%2),r->frame_sequence,1);
}
int ssx3_gameplay_lens_sample_draw(struct ssx3_native_gameplay_state *g,unsigned view,
 struct ssx3_grid_spatial_marker *const *markers,size_t count)
{
 if(!g||!g->lens||view>=2||count>256||(!markers&&count)||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_gameplay_lens *lens=g->lens;
 struct ssx3_renderer *r=lens->renderer;
 if(!r||lens->drawing||lens->disabled||!(lens->published&(1u<<view))||
    lens->banks.cycle!=r->frame_sequence||!lens->banks.sampled[(unsigned)r->frame_number&1u])return EBUSY;
 struct lens_projection sample={.sun=lens->child[lens->last[view]],.count=(unsigned)count};
 for(size_t i=0;i<count;i++){
  if(!markers[i]||!markers[i]->ready)return ESTALE;
  sample.entries[i].owner=markers[i];sample.entries[i].selector=-1;
 }
 int e=lens_prepare_sun(g,view,&sample);if(e)return e;
 e=lens_prepare_markers(g,view,&sample);if(e)return e;
 e=lens_draw_sun(g,view,&sample);if(e)return e;
 return lens_draw_markers(g,view,&sample);
}
struct lens_install_call {struct ssx3_native_gameplay_state *game;struct ssx3_gameplay_lens *lens;int error;};
static void lens_install_source(void *argument)
{
 struct lens_install_call *call=argument;struct ssx3_gameplay_lens *lens=call->lens;
 struct ssx3_renderer *r=lens->renderer;struct ssx3_gameplay_world *w=lens->world;
 if(!ssx3_renderer_frame_lock(r)){call->error=EBUSY;return;}
 if(r->frame_tail_callback){ssx3_renderer_frame_unlock(r);call->error=EBUSY;return;}
 r->frame_tail_callback=cc370_lens_frame;r->frame_tail_context=lens;
 ++w->tail_effect_borrowers;call->game->lens=lens;w->render->lens_enabled=1;
 if(!ssx3_renderer_frame_unlock(r))call->error=EIO;
}
int ssx3_native_gameplay_open_lens(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->world||!g->world->constructing||g->world->closing)return EINVAL;
 if(g->lens)return EBUSY;
 struct ssx3_gameplay_world *w=g->world;struct ssx3_renderer *r=w->render?w->render->renderer:NULL;
 if(!r||!r->owner||!r->owner->mutex_open)return ENODATA;
 if(w->tail_effect_borrowers==UINT_MAX)return EOVERFLOW;
 struct ssx3_gameplay_lens *lens=calloc(1,sizeof *lens);if(!lens)return ENOMEM;
 lens->world=w;lens->renderer=r;
 lens->banks.source[1]=1;
 for(unsigned i=0;i<1024;i++)lens->entries[i].selector=-1;
 static const int32_t kinds[9]={1,3,0,2,0,0,1,3,1};
 for(unsigned i=0;i<4;i++){
  struct cc370_lens_child *c=&lens->child[i];c->entry.selector=-1;c->count=9;
  for(unsigned j=0;j<9;j++){
   memcpy(c->items[j].color,w->render->lens_tuning.color[j],sizeof c->items[j].color);
   c->items[j].position=w->render->lens_tuning.position[j];
   c->items[j].size=w->render->lens_tuning.size[j];c->items[j].kind=kinds[j];
  }
 }
 lens->disabled=1;
 struct lens_install_call call={.game=g,.lens=lens};int native=0;
 if(!ssx3_renderer_source_call(r,lens_install_source,&call,&native)){
  if(g->lens!=lens)free(lens);return native?native:EIO;
 }
 if(call.error){if(g->lens!=lens)free(lens);return call.error;}
 return 0;
}
int ssx3_native_gameplay_close_lens(struct ssx3_native_gameplay_state *g)
{
 if(!g)return EINVAL;if(!g->lens)return 0;
 struct ssx3_gameplay_lens *lens=g->lens;struct ssx3_renderer *r=lens->renderer;
 if(!lens->world||!lens->world->tail_effect_borrowers||!r)return EINVAL;
 if(lens->world->cc370_owner&&!lens->world->cc370_owner->closing)return EBUSY;
 if(!ssx3_renderer_frame_lock(r))return EBUSY;
 if(r->frame_tail_callback!=cc370_lens_frame||r->frame_tail_context!=lens){ssx3_renderer_frame_unlock(r);return EBUSY;}
 r->frame_tail_callback=NULL;r->frame_tail_context=NULL;
 /* Once the hook is detached while holding the frame mutex, no future
  * callback can retain this owner. Consume it even if unlock reports an
  * error; the enclosing close remembers that error without replaying this
  * already committed unregistration. */
 int unlocked=ssx3_renderer_frame_unlock(r);
 lens->world->render->lens_enabled=0;
 for(unsigned i=0;i<1024;i++){
  struct cc370_lens_entry *entry=&lens->entries[i];
  if(entry->owner)ssx3_scene_spatial_lifetime_release(&entry->owner->lifetime);
 }
 --lens->world->tail_effect_borrowers;free(lens);g->lens=NULL;
 return unlocked?0:EIO;
}

/* ABC30 uses the locale and font registries owned by the real process and
 * gameplay UI. Each successful Source pointer store replaces its prior loan. */
int ssx3_native_gameplay_timer_activate(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->timer||!g->process||!g->process->frontend||!g->ui)return EINVAL;
 struct ssx3_ui_locale *locale=g->process->frontend->locale;
 struct ssx3_ui_fonts *fonts=g->ui->fonts;if(!locale||!fonts)return ENODATA;
 struct ssx3_ui_locale_loan text={0};int error=0;
 if(!ssx3_ui_locale_lookup_loan(locale,ssx3_ui_name_id("kT_ovrcmnloading"),&text,&error))return error?error:EIO;
 ssx3_ui_locale_release_loan(&g->timer->text);g->timer->text=text;
 struct ssx3_ui_font_loan font={0};error=ssx3_ui_fonts_lookup_loan(fonts,ssx3_ui_name_id("fefont"),&font);
 if(error)return error;
 ssx3_ui_fonts_release_loan(&g->timer->font);g->timer->font=font;
 g->timer->flags=0;g->timer->elapsed=0.0f;return 0;
}

static void activation_clear_grid_queue(void *context)
{((struct ssx3_native_geometry_group *)context)->entry_count=0;}

int ssx3_native_gameplay_activate(struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!g||!completed||!g->constructed||!g->process||!g->process->frontend)return EINVAL;
 *completed=0;struct ssx3_native_game_process_context *p=g->process;
 struct ssx3_native_first_state_process *f=p->frontend;
 if(!p->callbacks||!ssx3_process_callbacks_is_actor(p->callbacks))return EPERM;
 if(!g->activation.stage){
  if(p->gameplay!=g||p->published_game_module!=g||!g->post_menu||g->post_menu->closing||!g->ui||!g->timer||!g->world||
     !g->world->render||!f->renderer||!f->locale||!f->files||!g->script_channels||
     g->state_service.current_present||g->state_service.pending_argument)return ENOTSUP;
  if(!g->post_menu->roster)return ENODATA;
  int playback=g->post_menu->roster->playback;
  if(playback){if(!g->replay||g->replay->state!=8||!g->replay->input_gate_601||g->state_service.pending!=16||
     g->state_service.phase_present||g->state_service.phase_pending||g->course_phase.script)return ENOTSUP;}
  else if(g->course_phase.script!=g->script_channels||!g->state_service.phase_present||g->state_service.phase!=10||
     g->state_service.phase_pending||g->state_service.pending!=10||g->course_phase.state!=5||g->course_phase.entry_stage!=6)return ENOTSUP;
  if(g->world->render->renderer!=f->renderer||g->ui->locale!=f->locale||g->ui->fonts!=f->fonts)return ENODATA;
  /* Only the real CD178 HUD has been registered. PDATemplate is an
   * allocation label, not an authenticated UI context identity. */
  if(!g->post_menu->ui_owner||g->post_menu->ui_owner->game!=g||
     !g->post_menu->ui_owner->hud.hud)return ENODATA;
  struct ssx3_ui_context *hud=&g->post_menu->ui_owner->hud.hud->context;
  if(!hud->registered||hud->engine!=g->ui||hud->next||hud->previous||
     g->ui->first_context!=hud||g->ui->last_context!=hud||
     g->ui->first_primary_context||g->ui->last_primary_context)return ENOTSUP;
  if(!g->post_menu->sound||!g->post_menu->sound->process||
     !g->post_menu->sound->process->world_audio||!g->world->render->geometry_group)return ENODATA;
  g->activation.script=g->script_channels;g->activation.sound=g->post_menu->sound;g->activation.stage=1;
 }
 if(g->activation.canceling)return ECANCELED;
 if(g->activation.error)return g->activation.error;
 if(!g->post_menu||g->post_menu->closing||g->script_channels!=g->activation.script||
    g->post_menu->sound!=g->activation.sound)return EBUSY;
 int e=0,native=0;
 if(g->activation.stage==1){
  if(!ssx3_ui_locale_leave_frontend(f->locale,f->files,&native)){e=native?native:EIO;goto failed;}
  g->activation.stage=2;
 }
 if(g->activation.stage==2){e=ssx3_gameplay_pda_close(g);if(e)goto failed;g->activation.stage=3;}
 if(g->activation.stage==3){e=ssx3_native_gameplay_timer_activate(g);if(e)goto failed;g->activation.stage=4;}
 if(g->activation.stage==4){e=ssx3_script_course_set_input_gate(g->activation.script,0);if(e)goto failed;g->activation.stage=5;}
 if(g->activation.stage==5){
  /* 1B85C0 indexes the queue with +8 and 1B86A6 increments it.
   * 1B8E70 clears that count; stale entries retain native loans until
   * normal overwrite/close, as after the real scene submission. +10 is a
   * different pending byte and 1B79E0 immediately returns. */
  if(!ssx3_renderer_source_call(f->renderer,activation_clear_grid_queue,
      g->world->render->geometry_group,&native)){e=native?native:EIO;goto failed;}
  g->activation.stage=6;
 }
 if(g->activation.stage==6){e=ssx3_renderer_texture_marks_snapshot(f->renderer);if(e)goto failed;g->activation_texture_marks=1;g->activation.stage=7;}
 if(g->activation.stage==7){e=ssx3_native_grid_actor_activate_objects(&g->world->parent.grid);if(e)goto failed;g->activation.stage=8;}
 if(g->activation.stage==8){struct ssx3_sound_cancel_outcome child={0};
  e=ssx3_world_audio_group_retire_all_continue(g->activation.sound,g->activation.sound->process->world_audio,&child);
  if(child.completed)g->activation.stage=9;
  if(child.operation_error||child.cleanup_error){e=child.operation_error?child.operation_error:child.cleanup_error;goto failed;}
  if(!child.completed)return e?e:EBUSY;
 }
 if(g->activation.stage==9){e=ssx3_world_audio_clear_selected(g->activation.sound->process->world_audio);if(e)goto failed;g->activation.stage=10;}
 if(g->activation.stage==10){int done=0;e=ssx3_sound_gameplay_queries_start(g->activation.sound,g,&done);
  const struct ssx3_native_sound_context *sound=g->activation.sound;
  if(!done&&!sound->gameplay_query_start.error&&!sound->gameplay_query_start.cleanup_error){
   if(e==EBUSY)return EBUSY;
   if(e==EAGAIN&&(sound->gameplay_query_start.music_pending||sound->gameplay_query_start.mode_op.music_pending))return EBUSY;
  }
  if(e)goto failed;if(!done)return EBUSY;g->activation.stage=11;
 }
 if(g->activation.stage==11){
  g->world->render->globals.environment.fog_enabled=1;
  p->debug_enable_30a5ec=p->debug_enable_30a674=1;
  memset(&g->activation,0,sizeof g->activation);*completed=1;return 0;
 }
 return EINVAL;
failed: g->activation.error=e?e:EIO;return g->activation.error;
}
int ssx3_native_gameplay_abort_activation_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(!g->activation.stage){out->completed=1;return 0;}
 if(!g->activation.canceling){g->activation.canceling=1;g->activation.cancel.operation_error=g->activation.error;}
 struct ssx3_native_sound_context *sound=g->activation.sound;int e=0;struct ssx3_sound_cancel_outcome child={0};
 if(sound&&g->activation.stage==8&&sound->process&&sound->process->world_audio&&sound->process->world_audio->retirement_active){
  e=ssx3_world_audio_group_retire_all_continue(sound,sound->process->world_audio,&child);
  if(child.operation_error&&!g->activation.cancel.operation_error)g->activation.cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->activation.cancel.cleanup_error)g->activation.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed)goto pending;
 }
 if(sound&&sound->gameplay_query_start.stage){child=(struct ssx3_sound_cancel_outcome){0};e=ssx3_sound_gameplay_queries_abort_start_continue(sound,&child);
  if(child.operation_error&&!g->activation.cancel.operation_error)g->activation.cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!g->activation.cancel.cleanup_error)g->activation.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed)goto pending;
 }
 *out=g->activation.cancel;out->completed=1;memset(&g->activation,0,sizeof g->activation);return out->cleanup_error;
pending:
 *out=g->activation.cancel;return e?e:EBUSY;
}
int ssx3_native_gameplay_abort_activation(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_gameplay_abort_activation_continue(g,&out);return out.completed&&out.operation_error?out.operation_error:e;}
