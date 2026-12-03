#include "native_gameplay_scene_draw.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_world.h"
#include "native_gameplay_world_draw.h"
#include "native_gameplay_sky.h"
#include "native_game_process_context.h"
#include "native_process_startup.h"
#include "native_renderer_process.h"
#include "native_renderer_internal.h"
#include "native_renderer_owner.h"
#include "native_camera.h"
#include "native_game_view.h"
#include "native_game_view_layout.h"
#include "native_game_effect_buckets.h"
#include "native_player_manager.h"
#include "native_patch_model_submit.h"
#include "native_deferred_owner.h"
#include "native_renderer_frame.h"
#include "native_renderer_numeric.h"
#include "native_rotated_quad.h"
#include "native_font_draw.h"
#include "native_font_resource.h"
#include "native_ui_render.h"
#include "native_gameplay_transition_views.h"
#include "native_first_state_owner.h"
#include "native_game_music.h"
#include "native_sound_process.h"
#include "native_sound_gameplay_frame.h"
#include "native_movie_owner.h"
#include "native_process_callbacks.h"
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
int ssx3_native_gameplay_scene_views(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->startup||!g->world||!g->world->render||!g->views||!g->players)return EINVAL;
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;
 if(!rp||!rp->initialized||!rp->renderer||g->world->render->renderer!=&rp->renderer->renderer)return ENODATA;
 struct ssx3_renderer *r=&rp->renderer->renderer;struct ssx3_native_game_view_layout *views=g->views;
 if(!r->effect_assets||!r->current_draw_state||!r->camera||views->game!=g||views->world!=g->world||views->closing)return ENODATA;
 if(views->active_count>views->camera_count||views->camera_count>2)return ERANGE;
 int32_t selector=r->effect_assets->particle_selector_index;
 int32_t next=r->effect_assets->particle_next_index;
 if(selector<0||selector>=SSX3_EFFECT_ASSET_COUNT||next<0||next>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
 if(!ssx3_deferred_advance(&g->world->render->deferred))return EBUSY;
 r->effect_assets->particle_current_selector=r->effect_assets->selectors[selector];r->effect_assets->particle_next_selector=r->effect_assets->selectors[next];
 int e=ssx3_native_gameplay_lens_set_view_count(g,views->active_count);if(e){fprintf(stderr,"SCENE_VIEW_FAILURE stage=lens_view_count error=%d active=%u camera_count=%u\n",e,views->active_count,views->camera_count);return e;}r->view_count=views->active_count;
 struct ssx3_patch_source_world patch={0};e=ssx3_native_gameplay_patch_world(g,&patch);if(e){fprintf(stderr,"SCENE_VIEW_FAILURE stage=patch_world error=%d active=%u camera_count=%u\n",e,views->active_count,views->camera_count);return e;}
 struct ssx3_game_effect_draw_context effects={.gameplay=g,.renderer=r,.banks=&rp->renderer->commands,.view=&rp->view,.world=&patch};
 for(uint32_t i=0;i<views->active_count;i++){
  struct ssx3_game_view *v=views->owned_views[i];struct ssx3_native_game_camera *camera=views->cameras[i];
  if(!v||!v->constructed||!v->frame_ready||camera!=&v->camera)return ENODATA;
  r->current_view=i;ssx3_player_shadow_reset_view(r);views->current_view=i;
  if(!ssx3_renderer_set_camera_viewport(r,views->viewport[i],1)||!ssx3_renderer_view_stack_set(r,&rp->view,camera->view)||!ssx3_renderer_set_perspective(r,camera->projection[0],1.0f,camera->projection[2]))return r->native_error?r->native_error:EIO;
  struct ssx3_render_state *s=r->current_draw_state;s->raster=(s->raster&0xffe3ffffu)|0x40000u;s->raster=(s->raster&0xfffe7fffu)|0x18000u;s->raster=(s->raster&0xffff8a7fu)|0x680u;
  e=ssx3_native_gameplay_draw_sky(g,&patch);if(e){fprintf(stderr,"SCENE_VIEW_FAILURE stage=sky error=%d active=%u camera_count=%u\n",e,views->active_count,views->camera_count);return e;}
  if(!ssx3_renderer_set_perspective(r,camera->projection[0],camera->projection[1],camera->projection[2]))return r->native_error?r->native_error:EIO;
  s->sort_mode=(s->sort_mode&0x03ffffffu)|0x10000000u;uint16_t texture=(uint16_t)r->effect_assets->selectors[selector];memcpy(&s->texture_id[1],&texture,sizeof texture);
  s->raster=(s->raster&0xfffff3ffu)|0x380u;s->flags|=0xcu;s->raster=(s->raster&0xffe3ffffu)|0x40000u;s->raster=(s->raster&0xfffe7fffu)|0x18000u;s->raster=(s->raster&0xffff8a7fu)|0x680u;s->sort_mode=(s->sort_mode&0x03ffffffu)|0x10000000u;
  struct ssx3_native_gameplay_world_draw draw={0};e=ssx3_native_gameplay_world_draw_begin(g,i,&draw);if(e){fprintf(stderr,"SCENE_VIEW_FAILURE stage=world_begin error=%d view=%u\n",e,i);ssx3_native_gameplay_world_draw_end(&draw);return e;}
  const char *stage="effects";e=ssx3_native_gameplay_draw_effect_components(g,&effects);
  if(!e){s->sort_mode=(s->sort_mode&0x03ffffffu)|0x10000000u;stage="players";e=ssx3_player_manager_draw(g->players);}
  if(!e){stage="objects";e=ssx3_native_gameplay_world_draw_objects(g,&draw);}
  if(!e){stage="fog";e=ssx3_native_gameplay_world_draw_fog(g,&draw);}
  if(!e){stage="lens";e=ssx3_native_gameplay_world_draw_lens(g,i,&draw);}
  if(!e){s->sort_mode=(s->sort_mode&0x03ffffffu)|0x08000000u;stage="terrain";e=ssx3_native_gameplay_world_draw_terrain(g,&draw);}
  if(e)fprintf(stderr,"SCENE_VIEW_FAILURE stage=%s error=%d view=%u patches=%zu/%zu objects=%zu/%zu curves=%zu/%zu markers=%zu\n",stage,e,i,draw.patch_count[0],draw.patch_count[1],draw.object_count[0],draw.object_count[1],draw.curve_count[0],draw.curve_count[1],draw.marker_count);ssx3_native_gameplay_world_draw_end(&draw);if(e)return e;
 }
 return 0;
}


static int movie_actor(struct ssx3_native_game_process_context *p)
{return !p||!p->bound||!p->callbacks?EINVAL:(!ssx3_process_callbacks_is_actor(p->callbacks)?EPERM:0);}
int ssx3_native_movie_overlay_load(struct ssx3_native_game_process_context *p,const char *path)
{
 int e=movie_actor(p);if(e)return e;if(!path||!*path||!p->frontend||!p->frontend->audio||!p->frontend->audio->owner||!p->frontend->renderer||!p->frontend->files)return EINVAL;
 struct ssx3_movie_overlay *o=&p->movie_overlay;if(o->movie)return EBUSY;struct ssx3_native_sound_context *sound=p->frontend->audio->owner;
 if(!sound->process||!sound->process->scheduler)return ENODATA;
 e=ssx3_native_movie_allocate(&o->movie,sound->process->scheduler,p->frontend->files,p->frontend->renderer);if(e)return e;o->movie->defer_image_start=1;
 return ssx3_native_movie_open(o->movie,sound->process->scheduler,sound->process->device.stream_registry,p->frontend->files,p->frontend->renderer,path,NULL,0,10);
}
int ssx3_native_movie_overlay_resume_load(struct ssx3_native_game_process_context *p)
{int e=movie_actor(p);if(e)return e;return p->movie_overlay.movie?ssx3_native_movie_resume_open(p->movie_overlay.movie):EINVAL;}
int ssx3_native_movie_overlay_start(struct ssx3_native_game_process_context *p)
{
 int e=movie_actor(p);if(e)return e;struct ssx3_movie_overlay *o=&p->movie_overlay;if(!o->movie||!p->frontend||!p->frontend->audio||!p->frontend->audio->owner)return ENODATA;if(o->active&&o->start_stage==0)return 0;
 if(!o->start_stage){e=ssx3_native_movie_start_deferred(o->movie);if(e)return e;int32_t index=p->camera.frame_stack_index;if(index<0||index>=7)return ERANGE;p->camera.frame_stack[++index]=10;p->camera.frame_stack_index=index;p->camera.frame_flags=p->camera.frame_flag_table[10];o->active=1;o->start_stage=1;}
 int done=0;e=ssx3_sound_low_pause(p->frontend->audio->owner,1,&done);if(e||!done)return e?e:EBUSY;o->start_stage=0;return 0;
}
int ssx3_native_movie_overlay_update(struct ssx3_native_game_process_context *p)
{
 int e=movie_actor(p);if(e)return e;struct ssx3_movie_overlay *o=&p->movie_overlay;if(!o->movie||!o->active||o->pause_depth)return 0;
 int complete=0;e=ssx3_native_movie_update(o->movie,&complete);if(e)return e;o->redraw=1;return 0;
}
int ssx3_native_movie_overlay_draw(struct ssx3_native_game_process_context *p,struct ssx3_renderer_process *rp)
{
 int e=movie_actor(p);if(e)return e;struct ssx3_movie_overlay *o=&p->movie_overlay;if(!o->movie||!o->active)return 0;if(!rp||!rp->renderer)return EINVAL;
 int desired=!o->redraw;if(o->movie->paused!=(unsigned)desired){e=ssx3_native_movie_pause(o->movie,desired);if(e)return e;}
 e=ssx3_native_movie_draw(o->movie,&rp->renderer->commands,&rp->view,desired);if(!e)o->redraw=0;return e;
}
int ssx3_native_movie_overlay_hold(struct ssx3_native_game_process_context *p,int hold)
{
 int e=movie_actor(p);if(e)return e;struct ssx3_movie_overlay *o=&p->movie_overlay;if(!o->movie||!o->active)return 0;if(hold)++o->pause_depth;else if(o->pause_depth)--o->pause_depth;return 0;
}
int ssx3_native_movie_overlay_close(struct ssx3_native_game_process_context *p)
{
 int e=movie_actor(p);if(e)return e;struct ssx3_movie_overlay *o=&p->movie_overlay;if(!o->movie&&!o->close_stage)return 0;
 if(!o->close_stage){int native=0;if(!ssx3_native_movie_close(&o->movie,&native))return native?native:EBUSY;o->close_stage=1;if(native&&!o->cleanup_error)o->cleanup_error=native;}
 if(o->active){if(!p->frontend||!p->frontend->audio||!p->frontend->audio->owner)return ENODATA;if(o->close_stage==1){int32_t index=p->camera.frame_stack_index;if(index<=0||index>=8)return ERANGE;--index;int32_t item=p->camera.frame_stack[index];if(item<0||item>=13)return ERANGE;p->camera.frame_stack_index=index;p->camera.frame_flags=p->camera.frame_flag_table[item];o->close_stage=2;}
  int done=0;e=ssx3_sound_low_pause(p->frontend->audio->owner,0,&done);if(e||!done)return e?e:EBUSY;
 }
 e=o->cleanup_error;*o=(struct ssx3_movie_overlay){0};return e;
}

static int scene_2d_setup(struct ssx3_native_gameplay_state *g,struct ssx3_renderer_process *rp)
{
 struct ssx3_renderer *r=&rp->renderer->renderer;
 float width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r)),height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 if(!ssx3_renderer_frame_viewport(r,width,height))return r->native_error?r->native_error:EIO;
 ssx3_renderer_set_orthographic(r,0,0,640,480,0,1,0,0);ssx3_renderer_view_stack_identity(r,&rp->view);
 struct ssx3_render_state *s=r->current_draw_state;s->sort_mode=(s->sort_mode&0x03ffffffu)|0x64000000u;s->raster=(s->raster&0xffffff97u)|0x14u;
 return ssx3_native_gameplay_debug_font_configure(g,1);
}
static int scene_ui(struct ssx3_native_gameplay_state *g,struct ssx3_renderer_process *rp)
{struct ssx3_renderer *r=&rp->renderer->renderer;return ssx3_ui_engine_draw(g->ui,r,&rp->renderer->commands,&rp->view)?0:(r->native_error?r->native_error:EIO);}
static int scene_menu(struct ssx3_native_gameplay_state *g)
{int active=0,e=ssx3_native_gameplay_menu_modal_active(g,&active);if(e)return e;return active?ENOTSUP:0;}
int ssx3_native_gameplay_scene_draw(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->startup||!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return EINVAL;
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;if(!rp||!rp->renderer)return ENODATA;struct ssx3_renderer *r=&rp->renderer->renderer;int e=0;
 if(!g->scene_frame.stage){g->scene_frame.transition=g->process->movie_overlay.active!=0;
  if(g->scene_frame.transition)e=ssx3_native_gameplay_draw_transition_views(g);else e=ssx3_native_gameplay_scene_views(g);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}
  e=scene_2d_setup(g,rp);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}
  if(g->scene_frame.transition){e=ssx3_native_movie_overlay_draw(g->process,rp);if(!e)e=scene_ui(g,rp);if(!e)e=ssx3_native_gameplay_timer_draw(g,rp);if(!e)e=scene_menu(g);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}}
  else{e=scene_menu(g);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}e=ssx3_native_gameplay_debug_font_configure(g,0);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}
   *r->current_draw_state=r->globals->default_state;r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&0x03ffffffu)|0x64000000u;r->current_draw_state->raster=(r->current_draw_state->raster&0xffffff97u)|0x14u;
   e=ssx3_native_gameplay_debug_font_configure(g,0);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}
   if(!g->process->startup->arguments.hud_suppressed){e=ssx3_native_gameplay_debug_font_clear_shadow(g);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}e=scene_ui(g,rp);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}}
   e=ssx3_native_movie_overlay_draw(g->process,rp);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}e=ssx3_native_gameplay_timer_draw(g,rp);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}
  }
  if(g->scene_frame.transition){memset(r->clear_color_rgb,0,sizeof r->clear_color_rgb);int32_t saved=g->process->debug_enable_30a5c4;g->process->debug_enable_30a5c4=0;ssx3_native_renderer_frame(r,&rp->renderer->commands);g->process->debug_enable_30a5c4=saved;}
  else ssx3_native_renderer_frame(r,&rp->renderer->commands);
  if(r->native_error){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u\n",__LINE__,r->native_error,g->scene_frame.transition,g->scene_frame.stage);return r->native_error;}
  g->scene_frame.elapsed=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(ssx3_native_original_i32_f32(g->field_a8)),60.0f));g->scene_frame.stage=1;
 }
 struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;
 if(g->scene_frame.stage==1){e=ssx3_native_sound_context_frame(sound,g->scene_frame.elapsed);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}g->scene_frame.stage=2;}
 if(g->scene_frame.stage==2){e=ssx3_native_sound_world_frame(sound);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}g->field_a8=0;g->scene_frame.stage=0;}
 return 0;
}

int ssx3_native_movie_overlay_abort(struct ssx3_native_game_process_context *p,int *done)
{
 if(!done)return EINVAL;*done=0;int e=movie_actor(p);if(e)return e;struct ssx3_movie_overlay *o=&p->movie_overlay;
 if(!o->movie&&!o->active&&!o->start_stage&&!o->close_stage&&!o->abort_stage){*done=1;return 0;}
 if(!p->frontend||!p->frontend->audio||!p->frontend->audio->owner)return ENODATA;
 if(!o->abort_stage){if(o->active||o->start_stage||o->close_stage>=2){int finished=0;e=ssx3_sound_low_pause_abort(p->frontend->audio->owner,&finished);if(!finished)return e?e:EBUSY;if(e&&!o->cleanup_error)o->cleanup_error=e;}o->abort_stage=1;}
 if(o->abort_stage==1){if(o->movie){int native=0;int consumed=ssx3_native_movie_close(&o->movie,&native);if(!consumed)return native?native:EBUSY;if(native&&!o->cleanup_error)o->cleanup_error=native;}o->abort_stage=2;}
 if(o->abort_stage==2){if(o->active&&o->close_stage<2){int32_t index=p->camera.frame_stack_index;if(index<=0||index>=8)return ERANGE;--index;int32_t item=p->camera.frame_stack[index];if(item<0||item>=13)return ERANGE;p->camera.frame_stack_index=index;p->camera.frame_flags=p->camera.frame_flag_table[item];}o->abort_stage=3;}
 e=o->cleanup_error;*o=(struct ssx3_movie_overlay){0};*done=1;return e;
}

int ssx3_native_gameplay_scene_prepare_retire(struct ssx3_native_gameplay_state *g,int *prepared)
{
 if(!g||!prepared||!g->module_stop_active||!g->process||!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return EINVAL;
 *prepared=0;
 if(!g->scene_frame.stage||g->scene_frame.retire_prepared){*prepared=1;return 0;}
 if(g->scene_frame.stage==2)return ssx3_native_gameplay_scene_abort(g,prepared);
 if(g->scene_frame.stage!=1)return EINVAL;
 int e=ssx3_native_sound_frame_prepare_retire(g->process->frontend->audio->owner,prepared);
 if(*prepared)g->scene_frame.retire_prepared=1;
 return e;
}
int ssx3_native_gameplay_scene_abort(struct ssx3_native_gameplay_state *g,int *done)
{
 if(!g||!done||!g->process||!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return EINVAL;*done=0;
 struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;int e=0,finished=0;
 if(g->scene_frame.stage==1)e=ssx3_native_sound_frame_abort(sound,&finished);
 else if(g->scene_frame.stage==2)e=ssx3_native_sound_world_frame_abort(sound,&finished);
 else if(!g->scene_frame.stage)finished=1;else return EINVAL;
 if(!finished)return e?e:EBUSY;g->scene_frame.stage=g->scene_frame.retire_prepared=0;*done=1;return e;
}
