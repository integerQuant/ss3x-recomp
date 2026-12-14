#include "rendering/frames/gameplay_transition_views.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "services/process/game_process_context.h"
#include "services/process/process_startup.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/view.h"
#include "rendering/scene/camera.h"
#include "rendering/renderer/internal.h"
#include "rendering/startup/process.h"
#include "rendering/effects/game_effect_buckets.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
int ssx3_native_gameplay_draw_transition_views(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->process->startup||!g->world||!g->views)return EINVAL;
 if(g->transition_view_draw_failure)return g->transition_view_draw_failure;
 struct ssx3_native_game_view_layout *layout=g->views;
 struct ssx3_renderer_process *rp=g->process->startup->renderer_process;
 if(layout->game!=g||layout->world!=g->world||layout->closing||layout->construction_error||
    !g->world->constructing||g->world->closing||!g->world->render||!rp||!rp->initialized||
    !rp->renderer||g->world->render->renderer!=&rp->renderer->renderer)return ENODATA;
 struct ssx3_renderer *r=&rp->renderer->renderer;
 if(!r->camera||!r->current_draw_state||!r->effect_assets||!g->process->effect_buckets.opened)return ENODATA;
 if(layout->active_count>layout->camera_count||layout->camera_count>2)return ERANGE;
 if(r->effect_assets->particle_selector_index<0||r->effect_assets->particle_selector_index>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
 for(uint32_t i=0;i<layout->active_count;i++){
  if(!layout->owned_views[i]||!layout->cameras[i]||layout->cameras[i]!=&layout->owned_views[i]->camera)return ENODATA;
  if(!layout->owned_views[i]->constructed||!layout->owned_views[i]->frame_ready)return ENODATA;
 }
 struct ssx3_game_effect_draw_context draw={.gameplay=g,.renderer=r,.banks=&rp->renderer->commands,.view=&rp->view};
 for(uint32_t i=0;i<layout->active_count;i++){
  layout->current_view=i;
  if(!ssx3_renderer_set_camera_viewport(r,layout->viewport[i],1)){int e=r->native_error?r->native_error:EIO;g->transition_view_draw_failure=e;return e;}
  int e=ssx3_game_view_apply(layout->owned_views[i],&rp->view);if(e){g->transition_view_draw_failure=e;return e;}
  struct ssx3_render_state *s=r->current_draw_state;
  int32_t index=r->effect_assets->particle_selector_index;
  if(index<0||index>=SSX3_EFFECT_ASSET_COUNT){g->transition_view_draw_failure=ERANGE;return ERANGE;}
  uint16_t bits=(uint16_t)r->effect_assets->selectors[index];memcpy(&s->texture_id[1],&bits,sizeof bits);
  s->raster=(s->raster&0xfffff3ffu)|0x380u;s->flags|=0xcu;
  s->raster=(s->raster&0xffe7ffffu)|0x40000u;s->raster|=0x18000u;
  s->raster=(s->raster&0xffff86ffu)|0x680u;
  s->sort_mode=(s->sort_mode&0x03ffffffu)|0x10000000u;
  e=ssx3_game_effect_bucket_draw(&g->process->effect_buckets,3,&draw);if(e){g->transition_view_draw_failure=e;return e;}
 }
 return 0;
}
