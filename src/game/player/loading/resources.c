#include "player/loading/resources.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "physics/contacts/contact_physics.h"
#include "frontend/scenes/scene_lifetime.h"
#include "rendering/renderer/owner.h"
#include <errno.h>
#include <string.h>

int ssx3_player_resources_construct(struct ssx3_player *p,struct ssx3_render_world *render,
 struct ssx3_scene_spatial_owner *spatial)
{
 if(!p||!render||!render->renderer||!spatial)return EINVAL;
 if(p->resources_started)return EBUSY;
 ssx3_player_channels_construct(p->channels);
 return ssx3_player_resources_construct_after_script(p,render,spatial);
}
int ssx3_player_resources_construct_after_script(struct ssx3_player *p,struct ssx3_render_world *render,
 struct ssx3_scene_spatial_owner *spatial)
{
 if(!p||!render||!render->renderer||!spatial)return EINVAL;
 if(p->resources_started)return EBUSY;
 p->resources_started=1;p->resource_retirement_error=0;p->load_error=0;p->load_error_is_cleanup=0;p->load_finalizing=p->load_reset_pending=0;p->resource_cancel=(struct ssx3_runtime_cancel){0};
 /* 20980's represented live motion fields, followed by24320's stores.
  * Pose axes remain the real zero-filled allocation until their producers;
  * they are not replaced by a fabricated identity pose. */
 p->source_value_4b0=-1;
 p->surface_patch_key=-1;p->load_state=0;p->source_flag_84c=1;p->source_frame_850=-1;
 p->selection_index=p->local_human_index=-1;
 p->view_icon_class=0;p->excluded_845=0;p->animation_events_enabled=1;
 p->frame_flag_45c=p->frame_flag_a64=0; /* 24320 */
 p->surface_blend=0;p->surface_kind=49;
 {uint32_t initial=UINT32_MAX;memcpy(&p->surface_tangent[0],&initial,sizeof initial);}
 p->effect_owner_active=p->effect_draw_visible=p->effect_draw_suppressed=p->animation_filter=0;
 int error=ssx3_player_nearby_open(&p->nearby,spatial);if(error)return error;
 error=ssx3_player_attached_construct(&p->attached_effects,p,&render->menu_particles);
 if(error)return error;
 ssx3_player_bolt_on_construct(&p->bolt_on,p,&p->attached_effects);
 error=ssx3_player_intersect_hints_construct(&p->intersect_hints);if(error)return error;
 p->effect_flag_a87=p->effect_flag_aac=0;p->effect_flag_aad=1;
 return ssx3_player_shadow_construct(&p->shadow,render->renderer);
}

int ssx3_player_resources_close_continue(struct ssx3_player *p,struct ssx3_player_focus_list *focus,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p)return EINVAL;
 if(!p->resources_started){out->completed=1;return 0;}
 if(p->load_finalizing||p->impact_publication.dispatching||(p->manager_owner&&p->manager_owner->contact_dispatching))return EBUSY;
 struct ssx3_runtime_cancel *c=&p->resource_cancel;ssx3_runtime_cancel_begin(c,p->load_error_is_cleanup?0:p->load_error);
 ssx3_runtime_cancel_cleanup(c,p->resource_retirement_error);
 if(c->cursor==0){ssx3_player_load_prefix_close(&p->load_prefix);c->cursor=1;}
 if(c->cursor==1){if(p->scene_lifetime){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_menu_scene_lifetime_actor_stop_continue(&p->scene_lifetime,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);
  }c->cursor=2;
 }
 if(c->cursor==2){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_player_scene_load_close_continue(&p->scene_load,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);c->cursor=3;
 }
 if(c->cursor==3){
  ssx3_player_rider_collision_close(&p->motion);ssx3_player_board_collision_close(&p->motion);
  ssx3_player_contact_physics_destroy(&p->contact_physics);
  if(p->focus_box){int e=ssx3_player_retire_focus(p,focus);if(e)return ssx3_runtime_cancel_pending(c,out,e);}
  ssx3_player_retire_metrics(p);int e=ssx3_player_impact_clear(&p->impact_publication);if(e)return ssx3_runtime_cancel_pending(c,out,e);
  ssx3_player_nearby_close(&p->nearby);ssx3_player_intersect_hints_close(&p->intersect_hints);c->cursor=4;
 }
 if(c->cursor==4){if(p->bolt_on.player){int e=ssx3_player_bolt_on_close(&p->bolt_on);
   if(e)return ssx3_runtime_cancel_pending(c,out,e);
   p->bolt_on=(struct ssx3_player_bolt_on){0};
  }c->cursor=5;
 }
 if(c->cursor==5){int e=ssx3_player_attached_close(&p->attached_effects);
  if(e)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=6;
 }
 if(c->cursor==6){struct ssx3_player_shadow *shadow=&p->shadow;
  if(shadow->allocation_failure&&!c->outcome.operation_error)c->outcome.operation_error=shadow->allocation_failure;
  if(shadow->renderer&&shadow->selector>=0){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_renderer_texture_remove_on_source_continue(shadow->renderer,(unsigned)shadow->selector,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);shadow->selector=-1;
  }shadow->renderer=NULL;shadow->allocation_failure=0;c->cursor=7;
 }
 p->resources_started=0;p->load_error=0;p->load_error_is_cleanup=0;p->load_reset_pending=0;p->resource_retirement_error=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_resources_close(struct ssx3_player *p,struct ssx3_player_focus_list *focus)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_resources_close_continue(p,focus,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}
