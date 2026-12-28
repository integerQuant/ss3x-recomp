#include "replay/replay_owner.h"
#include "gameplay/ui/overlay.h"
#include "rendering/frames/drain.h"
#include "player/presentation/presentation.h"
#include "grid/actors/draw_history.h"
#include "gameplay/states/transition_manager.h"
#include "gameplay/views/snapshot.h"
#include "rendering/frames/gameplay_scene_draw.h"
#include "platform/common/frame_profile.h"
#include "services/process/fixed_clock.h"
#include "player/state/owner.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "gameplay/world/world_draw.h"
#include "gameplay/world/sky.h"
#include "rendering/startup/graphics_owner.h"
#include "platform/common/video_quality.h"
#include "services/process/game_process_context.h"
#include "services/process/process_startup.h"
#include "rendering/startup/process.h"
#include "rendering/renderer/internal.h"
#include "rendering/display/antialias.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include "rendering/scene/camera.h"
#include "gameplay/views/view.h"
#include "gameplay/views/layout.h"
#include "rendering/effects/game_effect_buckets.h"
#include "player/manager/manager.h"
#include "scene/patches/model_submit.h"
#include "rendering/commands/deferred_owner.h"
#include "rendering/frames/frame.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/geometry/rotated_quad.h"
#include "rendering/fonts/font_draw.h"
#include "rendering/fonts/font_resource.h"
#include "frontend/ui/render.h"
#include "rendering/frames/gameplay_transition_views.h"
#include "frontend/startup/owner.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "services/errors/diagnostics.h"
#include "audio/gameplay/sound_gameplay_frame.h"
#include "audio/movie/owner.h"
#include "services/io/strm_owner.h"
#include "services/process/process_callbacks.h"
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
static int scene_views(struct ssx3_native_gameplay_state *g,struct ssx3_player_presentation *sample,int *admitted,int *join_tail)
{
 if(!g||!g->constructed||!g->process||!g->process->startup||!g->world||!g->world->render||!g->views||!g->players)return EINVAL;
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;
 if(!rp||!rp->initialized||!rp->renderer||g->world->render->renderer!=&rp->renderer->renderer)return ENODATA;
 struct ssx3_renderer *r=&rp->renderer->renderer;struct ssx3_native_game_view_layout *views=g->views;
 struct ssx3_host_video_quality quality=ssx3_host_video_quality_defaults();
 if(g->scene_frame.terrain_detail_valid){quality.terrain_detail=(enum ssx3_host_terrain_detail)g->scene_frame.terrain_detail;quality.antialiasing=(enum ssx3_host_antialiasing)g->scene_frame.antialiasing;}
 else if(r->graphics)ssx3_startup_native_graphics_texture_quality(r->graphics->producer,&quality);
 if(!r->effect_assets||!r->current_draw_state||!r->camera||views->game!=g||views->world!=g->world||views->closing)return ENODATA;
 struct ssx3_game_view_snapshot cameras;
 int capture=sample?ssx3_player_presentation_cameras(sample,g,&cameras):ssx3_game_view_snapshot_capture(views,&cameras);if(capture)return capture;
 int32_t selector=r->effect_assets->particle_selector_index;
 int32_t next=r->effect_assets->particle_next_index;
 if(selector<0||selector>=SSX3_EFFECT_ASSET_COUNT||next<0||next>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
 int extra=admitted!=NULL;
 if(extra){
  if(g->world->render->deferred.draining)return EBUSY;
  int ready=ssx3_gameplay_lens_sample_begin(g,r,cameras.count);if(ready)return ready;
  *admitted=1;
  *join_tail=g->schedule.uncapped&&g->schedule.physics_hz==90&&g->schedule.active&&!g->schedule.suspended&&
   !g->schedule.live_step&&!g->scene_frame.interval_overlay&&!g->state_service.pending&&
   !g->players->domain_timing.playback&&g->players->state==5&&cameras.count==1&&
   (quality.antialiasing==SSX3_HOST_AA_OFF||quality.antialiasing==SSX3_HOST_AA_SSAA_2X);
 }else if(!ssx3_deferred_advance(&g->world->render->deferred))return EBUSY;
 r->effect_assets->particle_current_selector=r->effect_assets->selectors[selector];r->effect_assets->particle_next_selector=r->effect_assets->selectors[next];
 int e=extra?0:ssx3_native_gameplay_lens_set_view_count(g,cameras.count);if(e){fprintf(stderr,"SCENE_VIEW_FAILURE stage=lens_view_count error=%d active=%u camera_count=%u\n",e,cameras.count,views->camera_count);return e;}r->view_count=cameras.count;
 struct ssx3_patch_source_world patch={0};e=ssx3_native_gameplay_patch_world(g,&patch);if(e){fprintf(stderr,"SCENE_VIEW_FAILURE stage=patch_world error=%d active=%u camera_count=%u\n",e,cameras.count,views->camera_count);return e;}
 struct ssx3_game_effect_draw_context effects={.gameplay=g,.renderer=r,.banks=&rp->renderer->commands,.view=&rp->view,.world=&patch,.extra=extra};
 struct ssx3_grid_draw_time grid_time;
 if(ssx3_player_presentation_grid_time(sample,&grid_time))effects.grid_time=&grid_time;
 if(g->surface_effects&&g->schedule.frame_limit>60&&!g->pause_frame.stack_owned){
  if(ssx3_native_fixed_clock_now(&effects.sample_ns))effects.sample_ns=0;
 }
 int32_t aa_viewport[2][4]={{0}};
 for(uint32_t i=0;i<cameras.count;i++){
  const struct ssx3_native_game_camera *camera=&cameras.camera[i];
  effects.sample_camera=sample?camera:NULL;
  r->current_view=i;ssx3_player_shadow_reset_view(r);views->current_view=i;
  if(!ssx3_renderer_set_camera_viewport(r,cameras.viewport[i],1)||!ssx3_renderer_view_stack_set(r,&rp->view,camera->view)||!ssx3_renderer_set_perspective(r,camera->projection[0],1.0f,camera->projection[2]))return r->native_error?r->native_error:EIO;
  if(!r->graphics)return ENODATA;memcpy(aa_viewport[i],r->graphics->viewport,sizeof aa_viewport[i]);
  struct ssx3_render_state *s=r->current_draw_state;s->raster=(s->raster&0xffe3ffffu)|0x40000u;s->raster=(s->raster&0xfffe7fffu)|0x18000u;s->raster=(s->raster&0xffff8a7fu)|0x680u;
  e=ssx3_native_gameplay_draw_sky_camera(g,&patch,camera);if(e){fprintf(stderr,"SCENE_VIEW_FAILURE stage=sky error=%d active=%u camera_count=%u\n",e,cameras.count,views->camera_count);return e;}
  if(!ssx3_renderer_set_perspective(r,camera->projection[0],camera->projection[1],camera->projection[2]))return r->native_error?r->native_error:EIO;
  s->sort_mode=(s->sort_mode&0x03ffffffu)|0x10000000u;uint16_t texture=(uint16_t)r->effect_assets->selectors[selector];memcpy(&s->texture_id[1],&texture,sizeof texture);
  s->raster=(s->raster&0xfffff3ffu)|0x380u;s->flags|=0xcu;s->raster=(s->raster&0xffe3ffffu)|0x40000u;s->raster=(s->raster&0xfffe7fffu)|0x18000u;s->raster=(s->raster&0xffff8a7fu)|0x680u;s->sort_mode=(s->sort_mode&0x03ffffffu)|0x10000000u;
  struct ssx3_native_gameplay_world_draw draw={0};e=ssx3_native_gameplay_world_draw_begin_camera(g,i,camera,&draw);if(e){fprintf(stderr,"SCENE_VIEW_FAILURE stage=world_begin error=%d view=%u\n",e,i);ssx3_native_gameplay_world_draw_end(&draw);return e;}draw.terrain_detail=(unsigned)quality.terrain_detail;
  const char *stage="effects";e=ssx3_native_gameplay_draw_effect_components(g,&effects);
  if(!e){s->sort_mode=(s->sort_mode&0x03ffffffu)|0x10000000u;stage="players";e=sample?ssx3_player_presentation_draw_view(sample,g):ssx3_player_manager_draw(g->players);}
  if(!e){stage="objects";e=ssx3_native_gameplay_world_draw_objects(g,&draw);}
  if(!e){stage="fog";e=ssx3_native_gameplay_world_draw_fog(g,&draw);}
  if(!e){stage="lens";e=extra?ssx3_gameplay_lens_sample_draw(g,i,draw.markers,draw.marker_count):ssx3_native_gameplay_world_draw_lens(g,i,&draw);}
  if(!e){s->sort_mode=(s->sort_mode&0x03ffffffu)|0x08000000u;stage="terrain";e=ssx3_native_gameplay_world_draw_terrain(g,&draw);}
  if(e)fprintf(stderr,"SCENE_VIEW_FAILURE stage=%s error=%d view=%u patches=%zu/%zu objects=%zu/%zu curves=%zu/%zu markers=%zu\n",stage,e,i,draw.patch_count[0],draw.patch_count[1],draw.object_count[0],draw.object_count[1],draw.curve_count[0],draw.curve_count[1],draw.marker_count);ssx3_native_gameplay_world_draw_end(&draw);if(e)return e;
 }
 return ssx3_renderer_antialias_queue(r,&rp->renderer->commands,(unsigned)quality.antialiasing,cameras.count,aa_viewport)?0:(r->native_error?r->native_error:EIO);
}
int ssx3_native_gameplay_scene_views(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_renderer_process *rp=g&&g->process&&g->process->startup?g->process->startup->renderer_process:NULL;
 struct ssx3_renderer *r=rp&&rp->renderer?&rp->renderer->renderer:NULL;
 if(!r)return ENODATA;
 enum ssx3_render_layer layer=r->command_layer;r->command_layer=SSX3_RENDER_LAYER_SCENE;
 struct ssx3_gameplay_schedule *s=&g->schedule;
 struct ssx3_player_presentation *frame=NULL;uint64_t wake=0;
 int e=0;s->aligned=0;
 if(g->scene_frame.event_state){
  e=ssx3_player_presentation_interval(g,1,&frame);
  if(e&&ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_EVENT_FALLBACK state=%u result=%d\n",g->scene_frame.event_state,e);
  if(e==EAGAIN||e==EBUSY||e==ENODATA||e==ESTALE||e==ENOTSUP){
   ssx3_player_event_history_release(g);
   g->scene_frame.event_state=0;e=0;
  }
 }else if((s->active||s->presentation_active)&&!s->suspended&&s->cameras.count>3)e=EILSEQ;
 else if((s->active||s->presentation_active)&&!s->suspended&&!s->presentation_error&&s->cameras.count>=2){
  e=ssx3_player_presentation_acquire(g,s->frame_limit,1,1,&frame,&wake);
  if(e&&ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_SCENE_FALLBACK step=%llu result=%d\n",(unsigned long long)s->committed,e);
  if((e==EAGAIN||e==EBUSY||e==ENODATA||e==ESTALE)&&!s->presentation_error)e=0;
 }
 if(!e)e=scene_views(g,frame,NULL,NULL);
 if(!e&&!g->scene_frame.event_state&&(s->active||s->presentation_active)){
  s->aligned=frame!=NULL;
  if(frame){
   if(s->committed>=s->live_step&&s->committed-s->live_step>=(s->physics_hz==90?3u:2u))s->live_step=s->live_camera_ns=0;
  }
  else{
   s->live_step=s->committed;
   s->live_camera_ns=s->cameras.count&&s->cameras.count<=3?s->cameras.elapsed[s->cameras.count-1]:0;
  }
 }
 ssx3_player_presentation_release(&frame);
 r->command_layer=layer;return e;
}
static int scene_overlay_setup(struct ssx3_renderer_process *);
static int interval_slot(const struct ssx3_gameplay_schedule *s,uint64_t *slot,uint64_t *wake)
{
 if(!s->uncapped)return ssx3_native_present_slot(s->frame_limit,slot,wake);
 *wake=0;return ssx3_native_fixed_clock_now(slot);
}
int ssx3_native_gameplay_scene_sample(struct ssx3_native_gameplay_state *g,uint32_t numerator,uint32_t denominator,uint64_t *wake)
{
 if(!g||!g->process||!g->process->startup||!g->views||!wake)return EINVAL;
 *wake=0;
 if(!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->production_draw_error)return g->production_draw_error;
 int interval=g->scene_frame.interval_overlay!=NULL;
 uint64_t present_slot=0;
 if(interval){
  if(g->pause_restart_inflight)return EBUSY;
  if(!g->scene_frame.event_state&&(!g->pause_frame.stack_owned||!(g->process->camera.frame_flags&1u)))return EBUSY;
  int clock_error=interval_slot(&g->schedule,&present_slot,wake);
  if(clock_error)return clock_error;
  if(present_slot<=g->scene_frame.interval_slot)return EAGAIN;
 }else if(g->schedule.presentation_error||(!g->schedule.aligned&&!g->schedule.live_step))return EAGAIN;
 if(g->process->movie_overlay.active||g->process->movie_overlay.retiring||g->scene_frame.stage||
    g->scene_frame.retiring||g->scene_frame.retire_prepared||g->activation.stage||g->stream_frame.stage||g->field_9d||g->schedule.row_active)return EBUSY;
 for(unsigned i=0;i<2;i++)if(g->transition[i]&&g->transition[i]->active&&g->transition[i]->capture_pending_draw)return EBUSY;
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;
 if(!rp||!rp->initialized||!rp->renderer)return ENODATA;
 struct ssx3_renderer *r=&rp->renderer->renderer;
 if(r->native_error)return r->native_error;
 struct ssx3_gameplay_overlay **slot=interval?&g->scene_frame.interval_overlay:ssx3_player_overlay_slot(g->schedule.effects);
 if(!slot||!*slot)return EAGAIN;
 struct ssx3_player_presentation *frame=NULL;
 int e=interval?ssx3_player_presentation_interval(g,0,&frame):ssx3_player_presentation_acquire(g,numerator,denominator,0,&frame,wake);if(e)return e;
 e=ssx3_gameplay_overlay_ready(*slot,r,interval?g->scene_frame.interval_row:g->schedule.input_row);
 if(e){
  if(!interval&&e==EAGAIN&&ssx3_frame_profile_enabled())
   ssx3_frame_profile_log("NATIVE_SCENE_DEFER cause=overlay step=%llu row=%llu history=%u rider=-1 wake_ns=%llu\n",
    (unsigned long long)g->schedule.committed,(unsigned long long)g->schedule.input_row,
    g->schedule.cameras.count,(unsigned long long)*wake);
  ssx3_player_presentation_release(&frame);return e;
 }
 unsigned char ready=0;
 if(!ssx3_renderer_frame_ready(rp->renderer,&ready)||!ready){
  ssx3_player_presentation_release(&frame);return r->native_error?r->native_error:EBUSY;
 }
 unsigned current=g->views->current_view,renderer_view=r->current_view;int admitted=0,join_tail=0;
 enum ssx3_render_layer layer=r->command_layer;r->command_layer=SSX3_RENDER_LAYER_SCENE;
 e=scene_views(g,frame,&admitted,&join_tail);
 if(!e)e=scene_overlay_setup(rp);
 if(!e)e=ssx3_gameplay_overlay_submit(*slot,r,&rp->renderer->commands);
 if(!e){
  if(join_tail)ssx3_native_renderer_ride_sample(r,&rp->renderer->commands);
  else ssx3_native_renderer_sample_frame(r,&rp->renderer->commands);
  e=r->native_error;
  if(!e&&!interval&&!g->schedule.aligned)ssx3_frame_profile_log("NATIVE_SCENE_REJOIN step=%llu anchor=%llu row=%llu history=%u\n",
   (unsigned long long)g->schedule.committed,(unsigned long long)g->schedule.live_step,
   (unsigned long long)g->schedule.input_row,g->schedule.cameras.count);
 }
 if(!e&&interval)g->scene_frame.interval_slot=present_slot;
 if(e&&admitted){
  if(e==EAGAIN||e==EBUSY)e=EIO;
  g->production_draw_error=e;
 }
 r->current_view=renderer_view;
 r->command_layer=layer;g->views->current_view=current;
 ssx3_player_presentation_release(&frame);return e;
}

static int movie_actor(struct ssx3_native_game_process_context *p)
{return !p||!p->bound||!p->callbacks?EINVAL:(!ssx3_process_callbacks_is_actor(p->callbacks)?EPERM:0);}
struct movie_overlay_load_call {struct ssx3_native_game_process_context *process;const char *path;int error;};
static void movie_overlay_load_on_source(void *context)
{
 struct movie_overlay_load_call *c=context;struct ssx3_native_game_process_context *p=c->process;
 int e=movie_actor(p);if(e){c->error=e;return;}
 if(!c->path||!*c->path||!p->frontend||!p->frontend->audio||!p->frontend->audio->owner||!p->frontend->renderer||!p->frontend->files){c->error=EINVAL;return;}
 struct ssx3_movie_overlay *o=&p->movie_overlay;if(o->movie||o->retiring){c->error=EBUSY;return;}
 struct ssx3_native_sound_context *sound=p->frontend->audio->owner;
 if(!sound->process||!sound->process->scheduler){c->error=ENODATA;return;}
 e=ssx3_native_movie_allocate(&o->movie,sound->process->scheduler,p->frontend->files,p->frontend->renderer);if(e){c->error=e;return;}
 o->movie->defer_playback=1;
 c->error=ssx3_native_movie_open(o->movie,sound->process->scheduler,sound->process->device.stream_registry,p->frontend->files,p->frontend->renderer,c->path,NULL,0,10);
}
static void movie_overlay_resume_load_on_source(void *context)
{
 struct movie_overlay_load_call *c=context;struct ssx3_native_game_process_context *p=c->process;
 int e=movie_actor(p);if(e){c->error=e;return;}
 c->error=p->movie_overlay.retiring?EBUSY:p->movie_overlay.movie?ssx3_native_movie_resume_open(p->movie_overlay.movie):EINVAL;
}
int ssx3_native_movie_overlay_load(struct ssx3_native_game_process_context *p,const char *path)
{
 if(!p||!p->bound||!p->callbacks)return EINVAL;
 struct movie_overlay_load_call call={.process=p,.path=path,.error=0};
 if(ssx3_process_callbacks_is_actor(p->callbacks))movie_overlay_load_on_source(&call);
 else if(p->frontend&&p->frontend->renderer){int native=0;if(!ssx3_renderer_source_call(p->frontend->renderer,movie_overlay_load_on_source,&call,&native))return native?native:EIO;}
 else return EPERM;
 return call.error;
}
int ssx3_native_movie_overlay_resume_load(struct ssx3_native_game_process_context *p)
{
 if(!p||!p->bound||!p->callbacks)return EINVAL;
 struct movie_overlay_load_call call={.process=p,.path=NULL,.error=0};
 if(ssx3_process_callbacks_is_actor(p->callbacks))movie_overlay_resume_load_on_source(&call);
 else if(p->frontend&&p->frontend->renderer){int native=0;if(!ssx3_renderer_source_call(p->frontend->renderer,movie_overlay_resume_load_on_source,&call,&native))return native?native:EIO;}
 else return EPERM;
 return call.error;
}
int ssx3_native_movie_overlay_start(struct ssx3_native_game_process_context *p)
{
 int e=movie_actor(p);if(e)return e;struct ssx3_movie_overlay *o=&p->movie_overlay;o->start_pending=0;if(!o->movie||!p->frontend||!p->frontend->audio||!p->frontend->audio->owner)return ENODATA;if(o->retiring)return EBUSY;if(o->operation_error||o->cleanup_error)return o->operation_error?o->operation_error:o->cleanup_error;if(o->active&&o->start_stage==0)return 0;
 if(!o->start_stage){e=ssx3_native_movie_start_deferred(o->movie);if(e)return e;int32_t index=p->camera.frame_stack_index;if(index<0||index>=7)return ERANGE;p->camera.frame_stack[++index]=10;p->camera.frame_stack_index=index;p->camera.frame_flags=p->camera.frame_flag_table[10];o->frame_depth=index;o->active=1;o->start_stage=1;}
 int admitted=0;struct ssx3_sound_cancel_outcome out={0};e=ssx3_sound_low_pause_owned_continue(p->frontend->audio->owner,o,1,&admitted,&out);if(admitted)o->low_pause_admitted=1;if(out.operation_error&&!o->operation_error)o->operation_error=out.operation_error;if(out.cleanup_error&&!o->cleanup_error)o->cleanup_error=out.cleanup_error;o->start_pending=out.pending&&admitted&&!o->operation_error&&!o->cleanup_error;if(out.completed)o->start_stage=0;if(e||!out.completed||o->operation_error||o->cleanup_error)return e?e:o->operation_error?o->operation_error:o->cleanup_error?o->cleanup_error:EBUSY;return 0;
}
int ssx3_native_movie_overlay_update(struct ssx3_native_game_process_context *p)
{
 int e=movie_actor(p);if(e)return e;struct ssx3_movie_overlay *o=&p->movie_overlay;if(o->retiring)return EBUSY;if(!o->movie||!o->active||o->pause_depth)return 0;
 int complete=0;e=ssx3_native_movie_update(o->movie,&complete);if(e)return e;o->redraw=1;return 0;
}
int ssx3_native_movie_overlay_draw(struct ssx3_native_game_process_context *p,struct ssx3_renderer_process *rp)
{
 int e=movie_actor(p);if(e)return e;struct ssx3_movie_overlay *o=&p->movie_overlay;if(o->retiring)return EBUSY;if(!o->movie||!o->active)return 0;if(!rp||!rp->renderer)return EINVAL;
 int desired=!o->redraw;if(o->movie->paused!=(unsigned)desired){e=ssx3_native_movie_pause(o->movie,desired);if(e)return e;}
 e=ssx3_native_movie_draw(o->movie,&rp->renderer->commands,&rp->view,desired);if(!e)o->redraw=0;return e;
}
int ssx3_native_movie_overlay_hold(struct ssx3_native_game_process_context *p,int hold)
{
 int e=movie_actor(p);if(e)return e;struct ssx3_movie_overlay *o=&p->movie_overlay;if(o->retiring)return EBUSY;if(!o->movie||!o->active)return 0;if(hold)++o->pause_depth;else if(o->pause_depth)--o->pause_depth;return 0;
}
static void overlay_outcome(struct ssx3_movie_overlay *o,struct ssx3_sound_cancel_outcome *out)
{out->operation_error=o->operation_error;out->cleanup_error=o->cleanup_error;}
static void overlay_child(struct ssx3_movie_overlay *o,const struct ssx3_sound_cancel_outcome *out,int cleanup)
{
 if(out->operation_error){int *error=cleanup?&o->cleanup_error:&o->operation_error;if(!*error)*error=out->operation_error;}
 if(out->cleanup_error&&!o->cleanup_error)o->cleanup_error=out->cleanup_error;
}
static int overlay_pop(struct ssx3_native_game_process_context *p,struct ssx3_movie_overlay *o)
{
 if(!o->active||o->close_stage>=2)return 0;
 int32_t index=p->camera.frame_stack_index;
 if(index<=0||index>=8)return ERANGE;
 if(index!=o->frame_depth||p->camera.frame_stack[index]!=10)return EBUSY;
 int32_t item=p->camera.frame_stack[index-1];if(item<0||item>=13)return ERANGE;
 p->camera.frame_stack_index=index-1;p->camera.frame_flags=p->camera.frame_flag_table[item];o->close_stage=2;return 0;
}
int ssx3_native_movie_overlay_close_continue(struct ssx3_native_game_process_context *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int pending_child=0;int e=movie_actor(p);if(e)return e;
 struct ssx3_movie_overlay *o=&p->movie_overlay;overlay_outcome(o,out);
 if(o->retiring==2)return EBUSY;
 if(!o->movie&&!o->active&&!o->start_stage&&!o->close_stage){out->completed=1;return out->cleanup_error;}
 o->retiring=1;
 if(!o->close_stage){struct ssx3_native_strm_retirement child={0};if(o->movie)e=ssx3_native_movie_close_continue(&o->movie,&child);else child.completed=1;
  if(child.operation_error&&!o->operation_error)o->operation_error=child.operation_error;
  if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed){pending_child=child.pending_io;goto pending;}o->close_stage=1;
 }
 if(o->active){
  e=overlay_pop(p,o);if(e)goto pending;
 }
 if(o->low_pause_admitted){
  if(!p->frontend||!p->frontend->audio||!p->frontend->audio->owner){e=ENODATA;goto pending;}
  struct ssx3_sound_cancel_outcome child={0};
  if(o->close_stage==3)e=ssx3_sound_low_pause_owned_abort_continue(p->frontend->audio->owner,o,&child);
  else {int admitted=0;e=ssx3_sound_low_pause_owned_continue(p->frontend->audio->owner,o,0,&admitted,&child);}
  overlay_child(o,&child,1);
  if(!child.completed){pending_child=child.pending;if(child.operation_error||child.cleanup_error)o->close_stage=3;goto pending;}
  o->low_pause_admitted=0;
 }
 overlay_outcome(o,out);out->completed=1;*o=(struct ssx3_movie_overlay){0};return out->cleanup_error;
pending:
 overlay_outcome(o,out);out->pending=pending_child&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_native_movie_overlay_close(struct ssx3_native_game_process_context *p)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_movie_overlay_close_continue(p,&out);return out.completed&&out.operation_error?out.operation_error:e;}

static int scene_overlay_setup(struct ssx3_renderer_process *rp)
{
 struct ssx3_renderer *r=&rp->renderer->renderer;r->command_layer=SSX3_RENDER_LAYER_UI;
 float width=ssx3_native_original_u32_f32(ssx3_renderer_frame_width(r)),height=ssx3_native_original_u32_f32(ssx3_renderer_frame_height(r));
 if(!ssx3_renderer_frame_viewport(r,width,height))return r->native_error?r->native_error:EIO;
 ssx3_renderer_set_orthographic(r,0,0,640,480,0,1,0,0);ssx3_renderer_view_stack_identity(r,&rp->view);
 struct ssx3_render_state *s=r->current_draw_state;s->sort_mode=(s->sort_mode&0x03ffffffu)|0x64000000u;s->raster=(s->raster&0xffffff97u)|0x14u;
 return r->native_error;
}
static int scene_ui(struct ssx3_native_gameplay_state *g,struct ssx3_renderer_process *rp)
{struct ssx3_renderer *r=&rp->renderer->renderer;return ssx3_ui_engine_draw(g->ui,r,&rp->renderer->commands,&rp->view)?0:(r->native_error?r->native_error:EIO);}
static int scene_menu(struct ssx3_native_gameplay_state *g)
{int active=0,e=ssx3_native_gameplay_menu_modal_active(g,&active);if(e)return e;return active?ENOTSUP:0;}
static int scene_submit_visuals(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->startup||!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return EINVAL;
 if(g->scene_frame.retiring||g->scene_frame.retire_prepared)return EBUSY;
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;if(!rp||!rp->renderer)return ENODATA;struct ssx3_renderer *r=&rp->renderer->renderer;int e=0;
 if(!g->scene_frame.terrain_detail_valid){struct ssx3_host_video_quality quality=ssx3_host_video_quality_defaults();
  if(r->graphics)ssx3_startup_native_graphics_texture_quality(r->graphics->producer,&quality);
  g->scene_frame.terrain_detail=(unsigned)quality.terrain_detail;g->scene_frame.antialiasing=(unsigned)quality.antialiasing;g->scene_frame.terrain_detail_valid=1;}
 if(g->scene_frame.stage)return EBUSY;
 g->scene_frame.transition=g->process->movie_overlay.active!=0;
 struct ssx3_gameplay_overlay **overlay=ssx3_player_overlay_slot(g->schedule.effects);
 if(overlay)ssx3_gameplay_overlay_release(overlay);
 ssx3_gameplay_overlay_release(&g->scene_frame.interval_overlay);
 int paused=g->pause_frame.stack_owned&&(g->process->camera.frame_flags&1u)&&!g->pause_restart_inflight;
 int event=!paused&&g->players&&(g->players->state==3||g->players->state==6)&&
   !g->pause_frame.stack_owned&&!g->pause_restart_inflight&&!g->scene_frame.transition&&
   !g->replay_restore_active&&!g->replay_restore_damaged&&!g->state_service.pending&&g->schedule.frame_limit>60;
 g->scene_frame.event_state=event?(unsigned)g->players->state:0;
 if(!event)ssx3_player_event_history_release(g);
 int interval_error=0;
 if(paused||event){
  overlay=&g->scene_frame.interval_overlay;
  uint64_t wake=0;
  interval_error=interval_slot(&g->schedule,&g->scene_frame.interval_slot,&wake);
 }
 unsigned bank=(unsigned)(r->frame_number%2);
 int capture=g->schedule.frame_limit>60&&(paused||event||((g->schedule.active||g->schedule.presentation_active)&&!g->schedule.suspended))&&overlay&&!g->scene_frame.transition&&
  bank<2&&!rp->renderer->commands.bank[bank].used;
  if(g->scene_frame.transition)e=ssx3_native_gameplay_draw_transition_views(g);else e=ssx3_native_gameplay_scene_views(g);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}
  size_t begin=capture?rp->renderer->commands.bank[bank].used:0;
  uint32_t first=r->quad_vertices_used;
  e=scene_overlay_setup(rp);if(!e)e=ssx3_native_gameplay_debug_font_configure(g,1);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}
  if(g->scene_frame.transition){e=ssx3_native_movie_overlay_draw(g->process,rp);if(!e)e=scene_ui(g,rp);if(!e)e=ssx3_native_gameplay_timer_draw(g,rp);if(!e)e=scene_menu(g);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}}
  else{e=scene_menu(g);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}e=ssx3_native_gameplay_debug_font_configure(g,0);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}
   *r->current_draw_state=r->globals->default_state;r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&0x03ffffffu)|0x64000000u;r->current_draw_state->raster=(r->current_draw_state->raster&0xffffff97u)|0x14u;
   e=ssx3_native_gameplay_debug_font_configure(g,0);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}
   if(!g->process->startup->arguments.hud_suppressed){e=ssx3_native_gameplay_debug_font_clear_shadow(g);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}e=scene_ui(g,rp);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}}
   e=ssx3_native_movie_overlay_draw(g->process,rp);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}e=ssx3_native_gameplay_timer_draw(g,rp);if(e){fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u native=%d\n",__LINE__,e,g->scene_frame.transition,g->scene_frame.stage,r->native_error);return e;}
  }
  if(g->scene_frame.transition){memset(r->clear_color_rgb,0,sizeof r->clear_color_rgb);int32_t saved=g->process->debug_enable_30a5c4;g->process->debug_enable_30a5c4=0;ssx3_native_renderer_frame(r,&rp->renderer->commands);g->process->debug_enable_30a5c4=saved;}
  else{
   int interval=paused||g->scene_frame.event_state;
   if(capture&&!r->native_error&&(interval||(!event&&(g->schedule.aligned||ssx3_player_presentation_anchor(g))))){
    int error=interval_error;
    if(!error)error=ssx3_gameplay_overlay_capture(overlay,r,&rp->renderer->commands,begin,first,interval?++g->scene_frame.interval_row:g->schedule.input_row);
    if(interval){
     if(ssx3_frame_profile_enabled())ssx3_frame_profile_log(paused?"NATIVE_PAUSE_FRAME row=%llu limit=%u result=%d\n":"NATIVE_EVENT_FRAME row=%llu limit=%u result=%d\n",
      (unsigned long long)g->scene_frame.interval_row,g->schedule.frame_limit,error);
    }else if(error){g->schedule.presentation_error=error;g->schedule.aligned=0;}
   }
   ssx3_native_renderer_frame(r,&rp->renderer->commands);
  }
  if(r->native_error){
   if(!ssx3_renderer_frame_window_closed(r))
    fprintf(stderr,"SCENE_DRAW_FAILURE line=%d error=%d transition=%u stage=%u\n",__LINE__,r->native_error,g->scene_frame.transition,g->scene_frame.stage);
   return r->native_error;
  }
 return 0;
}
static int scene_sound_continue(struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r)
{
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner||!r)return EINVAL;
 if(g->scene_frame.retiring||g->scene_frame.retire_prepared)return EBUSY;
 if(g->scene_frame.stage!=1&&g->scene_frame.stage!=2)return EPROTO;
 int e=0;
 struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;
 if(g->scene_frame.stage==1){
  sound->gameplay_frame_pause_pending=0;
  e=ssx3_native_sound_context_frame(sound,g->scene_frame.elapsed);
  if(e&&!g->production_draw_error&&(sound->source_frame_error||sound->finish_deferred.error||
     sound->finish_dispatch.error||sound->gameplay_frame_error||
     ((sound->gameplay_frame_phase==5||sound->gameplay_frame_phase==9)&&!sound->gameplay_frame_pause_pending)))
   g->production_draw_error=e;
  if(!e){g->scene_frame.stage=2;g->scene_frame.sound_waits=0;}
 }
 if(!e){
  e=ssx3_native_sound_world_frame(sound);
  if(e&&sound->world_frame_error&&!g->production_draw_error)g->production_draw_error=e;
 }
 if(e){
  unsigned waits=++g->scene_frame.sound_waits;
  if(g->production_draw_error||(e!=EBUSY&&e!=EAGAIN)||!(waits&(waits-1))){
   ssx3_diagnostic("sound draw=%u error=%d waits=%u source=%u/%d gameplay=%u/%u/%d world=%d group=%zu",
    g->scene_frame.stage,e,waits,sound->source_update_phase,sound->source_frame_error,sound->gameplay_frame_phase,
    sound->gameplay_frame_index,sound->gameplay_frame_error,sound->world_frame_error,sound->group_update_cursor);
   ssx3_diagnostic("audio flash=%u contact=%u/%d monitor=%u/%d music=%u countdown=%u pause=%u/%u speech=%u",
    sound->source_flash_state,sound->contact_frame.phase,sound->contact_frame.error,
    sound->contact_monitor.launch_active,sound->contact_monitor.error,sound->transition_music.stage,
    sound->countdown_one.stage,sound->sound_pause.stage,sound->low_pause_stage,sound->speech.update_phase);
   const struct ssx3_sound_inherited *bank=&sound->inherited;
   if(sound->source_update_phase==2&&bank->monitors&&bank->monitor_update_cursor<64){
    const struct ssx3_sound_bank_monitor *m=&bank->monitors[bank->monitor_update_cursor];
    ssx3_diagnostic("monitor slot=%u mode=%d bank=%d instrument=%d handle=%d subject=%d active=%u callback=%u",
     bank->monitor_update_cursor,m->mode,m->bank_slot,m->instrument,m->handle,m->subject.kind,m->enabled,bank->monitor_callback_done);
    ssx3_diagnostic("spatial=%u/%d rider=%u/%d launch=%d context=%d/%u pan=%u factor=%u volume=%u",
     bank->spatial_phase,bank->spatial_error,sound->rider_monitor.stage,sound->rider_monitor.error,
     sound->rider_monitor.launch.error,bank->context.depth,bank->context.push_blocked,
     m->pan_pending,m->factor_pending,m->pending_volume_valid);
   }
   fprintf(stderr,"SCENE_SOUND error=%d waits=%u stage=%u source=%u gameplay=%u terminal=%d\n",
    e,waits,g->scene_frame.stage,sound->source_update_phase,sound->gameplay_frame_phase,g->production_draw_error);
  }
  return e;
 }
 g->field_a8=0;g->scene_frame.stage=g->scene_frame.sound_waits=0;
 g->scene_frame.antialiasing=g->scene_frame.terrain_detail=g->scene_frame.terrain_detail_valid=0;
 return 0;
}
int ssx3_native_gameplay_scene_draw(struct ssx3_native_gameplay_state *g)
{
 struct ssx3_renderer_process *rp=g&&g->process&&g->process->startup?g->process->startup->renderer_process:NULL;
 struct ssx3_renderer *r=rp&&rp->renderer?&rp->renderer->renderer:NULL;
 enum ssx3_render_layer layer=r?r->command_layer:SSX3_RENDER_LAYER_SCENE;
 struct ssx3_frame_profile_stamp start=ssx3_frame_profile_now();
 int e=0;
 if(!g||!g->scene_frame.stage){
  e=scene_submit_visuals(g);
  if(!e){
   g->scene_frame.elapsed=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(ssx3_native_original_i32_f32(g->field_a8)),60.0f));
   g->scene_frame.stage=1;
  }
 }
 if(!e)e=scene_sound_continue(g,r);
 if(r)r->command_layer=layer;
 if(e&&g&&!g->scene_frame.stage)g->scene_frame.antialiasing=g->scene_frame.terrain_detail=g->scene_frame.terrain_detail_valid=0;
 if(start.wall_ns&&g&&g->constructed&&g->process&&r){
  struct ssx3_frame_profile_stamp end=ssx3_frame_profile_now();
  ssx3_frame_profile_log("NATIVE_SCENE_FRAME gameplay=%llu renderer=%llu cycle=%u monotonic_ns=%llu start_ns=%llu wall_ns=%llu cpu_ns=%llu clock_valid=%u result=%d stage=%u transition=%u player_tick=%u history=%u history_error=%d aligned=%u limit=%u\n",
   (unsigned long long)(uintptr_t)g,(unsigned long long)(uintptr_t)r,r->frame_sequence,(unsigned long long)end.wall_ns,(unsigned long long)start.wall_ns,
   (unsigned long long)ssx3_frame_profile_delta(start.wall_ns,end.wall_ns),(unsigned long long)ssx3_frame_profile_delta(start.cpu_ns,end.cpu_ns),ssx3_frame_profile_valid(start,end),e,g->scene_frame.stage,g->scene_frame.transition,g->players?g->players->tick:0,
   g->schedule.cameras.count,g->schedule.presentation_error,g->schedule.aligned,g->schedule.frame_limit);
  if(!e&&g->players&&g->process&&g->players->player_count>=0&&g->players->player_count<=6){
   const struct ssx3_course_progress *progress=&g->process->course_progress;
   for(int32_t i=0;i<g->players->player_count;i++){
    const struct ssx3_player *player=g->players->players[i];if(!player||(player!=g->players->humans[0]&&player!=g->players->humans[1]))continue;
    unsigned known=progress->enabled&&!progress->reset_pending&&progress->geometry!=NULL;
    uint32_t total=0,distance=0,remaining=0,position[3]={0};int32_t segment=-1;
    if(known){memcpy(&total,&progress->geometry->total_distance,4);memcpy(&distance,&progress->rows[i].distance,4);segment=progress->rows[i].segment;}
    memcpy(&remaining,&player->track.course_remaining,4);memcpy(position,player->motion.position,sizeof position);
    ssx3_frame_profile_log("NATIVE_COURSE_MARKER gameplay=%llu renderer=%llu course=%llu cycle=%u monotonic_ns=%llu player=%d player_tick=%u manager_state=%d transition=%u progress_known=%u progress_dirty=%u segment=%d total_bits=%08x distance_bits=%08x remaining_bits=%08x x_bits=%08x y_bits=%08x z_bits=%08x state=%d pending=%d replay=%d course_phase=%d course_stage=%d flags=%u\n",
     (unsigned long long)(uintptr_t)g,(unsigned long long)(uintptr_t)r,(unsigned long long)(uintptr_t)g->course,r->frame_sequence,(unsigned long long)end.wall_ns,i,g->players->tick,g->players->state,g->scene_frame.transition,known,progress->rows[i].dirty,segment,total,distance,remaining,position[0],position[1],position[2],g->state_service.current,g->state_service.pending,g->replay?g->replay->state:-1,g->course_phase.state,g->state_service.course_state,g->process->camera.frame_flags);
   }
  }
 }
 return e;
}

int ssx3_native_movie_overlay_abort_continue(struct ssx3_native_game_process_context *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int pending_child=0;int e=movie_actor(p);if(e)return e;
 struct ssx3_movie_overlay *o=&p->movie_overlay;overlay_outcome(o,out);
 if(!o->movie&&!o->active&&!o->start_stage&&!o->close_stage&&!o->abort_stage){out->completed=1;return out->cleanup_error;}
 o->retiring=2;
 if(!o->abort_stage){
  if(o->low_pause_admitted){
   if(!p->frontend||!p->frontend->audio||!p->frontend->audio->owner){e=ENODATA;goto pending;}
   struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_low_pause_owned_abort_continue(p->frontend->audio->owner,o,&child);
   overlay_child(o,&child,o->close_stage>=2);if(!child.completed){pending_child=child.pending;goto pending;}o->low_pause_admitted=0;
  }
  o->abort_stage=1;
 }
 if(o->abort_stage==1){struct ssx3_native_strm_retirement child={0};if(o->movie)e=ssx3_native_movie_close_continue(&o->movie,&child);else child.completed=1;
  if(child.operation_error&&!o->operation_error)o->operation_error=child.operation_error;
  if(child.cleanup_error&&!o->cleanup_error)o->cleanup_error=child.cleanup_error;
  if(!child.completed){pending_child=child.pending_io;goto pending;}o->abort_stage=2;
 }
 if(o->abort_stage==2){e=overlay_pop(p,o);if(e)goto pending;o->abort_stage=3;}
 overlay_outcome(o,out);out->completed=1;*o=(struct ssx3_movie_overlay){0};return out->cleanup_error;
pending:
 overlay_outcome(o,out);out->pending=pending_child&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;
}
int ssx3_native_movie_overlay_abort(struct ssx3_native_game_process_context *p,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_movie_overlay_abort_continue(p,&out);
 *done=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
static void scene_child(struct ssx3_native_gameplay_state *g,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!g->scene_frame.cancel.operation_error)g->scene_frame.cancel.operation_error=child->operation_error;
 if(child->cleanup_error&&!g->scene_frame.cancel.cleanup_error)g->scene_frame.cancel.cleanup_error=child->cleanup_error;
}
int ssx3_native_gameplay_scene_prepare_retire_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->module_stop_active||!g->process||!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return EINVAL;
 *out=g->scene_frame.cancel;
 if(!g->scene_frame.stage||g->scene_frame.retire_prepared){if(!g->scene_frame.stage)g->scene_frame.antialiasing=g->scene_frame.terrain_detail=g->scene_frame.terrain_detail_valid=0;out->completed=1;return out->cleanup_error;}
 if(g->scene_frame.stage==2)return ssx3_native_gameplay_scene_abort_continue(g,out);
 if(g->scene_frame.stage!=1)return EINVAL;g->scene_frame.retiring=1;
 struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_sound_frame_prepare_retire_continue(g->process->frontend->audio->owner,&child);
 scene_child(g,&child);if(child.completed)g->scene_frame.retire_prepared=1;
 *out=g->scene_frame.cancel;out->completed=child.completed;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return out->completed?out->cleanup_error:e?e:EBUSY;
}
int ssx3_native_gameplay_scene_prepare_retire(struct ssx3_native_gameplay_state *g,int *prepared)
{
 if(!prepared)return EINVAL;*prepared=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_gameplay_scene_prepare_retire_continue(g,&out);
 *prepared=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_native_gameplay_scene_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->audio||!g->process->frontend->audio->owner)return EINVAL;
 struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;g->scene_frame.retiring=1;
 struct ssx3_sound_cancel_outcome child={0};int e=0;
 if(g->scene_frame.stage==1)e=ssx3_native_sound_frame_abort_continue(sound,&child);
 else if(g->scene_frame.stage==2)e=ssx3_native_sound_world_frame_abort_continue(sound,&child);
 else if(!g->scene_frame.stage)child.completed=1;else return EINVAL;
 scene_child(g,&child);*out=g->scene_frame.cancel;
 if(!child.completed)return e?e:EBUSY;
 out->completed=1;g->scene_frame.stage=g->scene_frame.retire_prepared=g->scene_frame.retiring=0;g->scene_frame.antialiasing=g->scene_frame.terrain_detail=g->scene_frame.terrain_detail_valid=0;
 g->scene_frame.cancel=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
}
int ssx3_native_gameplay_scene_abort(struct ssx3_native_gameplay_state *g,int *done)
{
 if(!done)return EINVAL;*done=0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_gameplay_scene_abort_continue(g,&out);
 *done=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
