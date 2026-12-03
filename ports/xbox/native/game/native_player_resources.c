#include "native_player_resources.h"
#include "native_player_owner.h"
#include "native_player_contact_physics.h"
#include "native_menu_scene_lifetime.h"
#include "native_renderer_owner.h"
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
 p->resources_started=1;p->resource_retirement_error=0;p->load_error=0;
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

int ssx3_player_resources_close(struct ssx3_player *p,struct ssx3_player_focus_list *focus)
{
 if(!p)return EINVAL;
 if(!p->resources_started)return 0;
 /* RiderAnim releases its actual scene borrow before model retirement. */
 ssx3_player_load_prefix_close(&p->load_prefix);
 if(p->scene_lifetime&&!ssx3_menu_scene_lifetime_actor_stop(&p->scene_lifetime))return EBUSY;
 int error=ssx3_player_scene_load_close(&p->scene_load);
 if(error&&p->scene_load.characters)return error;
 if(error&&!p->resource_retirement_error)p->resource_retirement_error=error;
 ssx3_player_rider_collision_close(&p->motion);
 ssx3_player_board_collision_close(&p->motion);
 ssx3_player_contact_physics_destroy(&p->contact_physics);
 if(p->focus_box){int error=ssx3_player_retire_focus(p,focus);if(error)return error;}
 ssx3_player_retire_metrics(p);
 ssx3_player_impact_clear(&p->impact_publication);
 ssx3_player_nearby_close(&p->nearby);
 ssx3_player_intersect_hints_close(&p->intersect_hints);
 if(p->bolt_on.player){
  int error=ssx3_player_bolt_on_close(&p->bolt_on);if(error)return error;
  p->bolt_on=(struct ssx3_player_bolt_on){0};
 }
 {int error=ssx3_player_attached_close(&p->attached_effects);if(error)return error;}
 {int error=ssx3_player_shadow_close(&p->shadow);if(error)return error;}
 p->resources_started=0;p->load_error=0;
 int first_error=p->resource_retirement_error;p->resource_retirement_error=0;
 return first_error;
}
