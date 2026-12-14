#include "frontend/scenes/particles.h"
#include "player/state/owner.h"
#include "frontend/scenes/actor.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
#include <errno.h>

/* 1CAC00. Explicit admission applies to the decoded effect asset and its
 * actual process-owned mode table. Selection/state writes occur in source order. */
int ssx3_menu_particle_prepare(struct ssx3_menu_particle_effect *e,int32_t priority,
 struct ssx3_renderer *r,const struct ssx3_menu_particle_modes *modes,int *draw)
{
 if(!e||!r||!draw)return EINVAL;
 *draw=0;
 if(!e->enabled||!e->active_entries)return 0;
 uint32_t bits=(uint32_t)ssx3_float_to_game_int(e->texture_frame)+(uint32_t)e->texture_selector_base;
 int32_t index;memcpy(&index,&bits,sizeof index);
 if(index<0||index>=SSX3_EFFECT_ASSET_COUNT||!r->effect_assets){ssx3_renderer_native_fail(r);return EINVAL;}
 int32_t selector=r->effect_assets->selectors[index];if(selector<0)return 0;
 if(!modes||!modes->values||e->raster_mode<0||(size_t)e->raster_mode>=modes->count){ssx3_renderer_native_fail(r);return EINVAL;}
 e->state.raster=(e->state.raster&~0x7cu)|((modes->values[e->raster_mode]<<2)&0x7cu);
 e->state.sort_mode=(e->state.sort_mode&0x03ffffffu)|((uint32_t)priority<<26);
 e->state.texture_id[0]=(int16_t)(uint16_t)selector;
 *draw=1;return 0;
}
void ssx3_menu_particle_draw_effect(struct ssx3_menu_particle_effect *e,int32_t priority,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_menu_particle_modes *modes)
{
 int draw=0;if(ssx3_menu_particle_prepare(e,priority,r,modes,&draw)||!draw)return;
 if(!r->owner||!ssx3_renderer_state_scope_available(r)){ssx3_renderer_native_fail(r);return;}
 struct ssx3_render_state *state=r->current_draw_state;
 state[1]=state[0];r->current_draw_state=state+1;
 *r->current_draw_state=e->state;
 ssx3_renderer_produce_animated_tracks(r,banks,e);
 --r->current_draw_state;
}
/* 135260: capture the initial owner-active byte once, then reload the live
 * actor/view and each list entry around the actual producer. */
void ssx3_menu_particles_draw(struct ssx3_menu_particle_collection *list,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_menu_particle_modes *modes)
{
 if(!r)return;
 if(r->native_error)return;
 if(!list||!banks){ssx3_renderer_native_fail(r);return;}
 uint8_t active=(list->view&&list->view->owner_active)||list->actor||
  (list->player&&list->player->effect_owner_active);
 for(unsigned i=0;i<10;i++) {
  struct ssx3_menu_particle_effect *effect=list->effect[i];
  if(!effect)continue;
  struct ssx3_menu_actor *actor=list->actor;
  int32_t priority=7;
  if(actor) {
   if(actor->draw_sort_priority<0)priority=23;
   else {uint32_t bits=(uint32_t)actor->draw_sort_priority+1u;memcpy(&priority,&bits,sizeof priority);}
  }
  struct ssx3_menu_particle_view *view=list->view;
  if(!((view&&view->effects_visible)||(actor&&actor->effects_visible)||
       (list->player&&list->player->effect_draw_visible)))continue;
  effect->owner_active=active;
  ssx3_menu_particle_draw_effect(effect,priority,r,banks,modes);
  if(r->native_error)return;
 }
}
