#include "grid/avalanche/owner.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_process.h"
#include "grid/actors/actor_binding.h"
#include "scene/spatial/spatial_query.h"
#include "frontend/scenes/particles.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "player/effects/effect_process.h"
#include <errno.h>
#include <string.h>

/* 13887F..13893D: configure the embedded derived particle with the actual
 * definition, render process and live kind-12 scene setting. */
int ssx3_avalanche_node_start_particle(struct ssx3_avalanche_node *n,struct ssx3_render_world *render,const struct ssx3_player_effect_process *effects)
{
 if(!n||!n->definition||!n->effect.base||!render||!render->renderer||!render->renderer->globals||
    !effects||!effects->constructed||!effects->records[0].settings[8]||
    effects->records[0].settings[8]->kind!=12)return EINVAL;
 const struct ssx3_particle_emitter_parameters *q=&n->definition->particle;
 struct ssx3_particle_curve_preset v={0};
 v.samples_per_track=q->count;v.additional_copies=q->copies;v.duration=q->duration;v.scale=q->scale;v.curve_lifetime=q->lifetime;
 v.radius_center=q->radius_center;v.radius_end=q->radius_end;v.radius=q->radius;v.phase_center=q->phase_center;v.phase_width=q->phase_width;
 v.texture_selector_base=q->texture_base;v.raster_mode=q->raster_mode;v.texture_frame_count=q->texture_limit;v.texture_frame_rate=q->texture_rate;
 memcpy(v.initial_velocity,q->velocity,sizeof v.initial_velocity);
 memcpy(v.vectors.target_center,q->target_center,sizeof v.vectors.target_center);memcpy(v.vectors.target_variation,q->target_variation,sizeof v.vectors.target_variation);
 memcpy(v.vectors.motion_center,q->motion_center,sizeof v.vectors.motion_center);memcpy(v.vectors.motion_variation,q->motion_variation,sizeof v.vectors.motion_variation);v.vectors.motion_divisor=q->scale;
 memcpy(v.color_start_argb,q->color_start,sizeof v.color_start_argb);memcpy(v.color_end_argb,q->color_end,sizeof v.color_end_argb);
 memcpy(v.color_variation_a_argb,q->color_variation_a,sizeof v.color_variation_a_argb);memcpy(v.color_variation_b_argb,q->color_variation_b,sizeof v.color_variation_b_argb);
 if(!ssx3_menu_particle_effect_reset_tracks(n->effect.base,render->particle_zero_37e0a0))return EIO;
 if(!ssx3_menu_particle_effect_configure(n->effect.base,&v,2.0f,render->identity_matrix,render->particle_zero_37e0a0,&render->renderer->globals->default_state,&render->random))return ENOTSUP;
 n->effect.base->owner_active=1;n->derived_color_active=1;
 const float *color=effects->records[0].settings[8]->current;
 n->effect.base->curve.color_origin[0]=color[12];n->effect.base->curve.color_origin[1]=color[13];n->effect.base->curve.color_origin[2]=color[14];n->effect.base->curve.color_origin[3]=0.0f;
 return 0;
}
/* 137900. Its node's embedded effect was constructed by 223670; reset the
 * actual three native track sets through the derived effect's virtual ops. */
int ssx3_avalanche_node_retire_continue(struct ssx3_avalanche_node *n,int force,const struct ssx3_render_world *render,int *done)
{
 if(!done)return EINVAL;*done=0;if(!n||!render)return EINVAL;n->retire_pending=0;
 if(n->definition){
  struct ssx3_avalanche_node_definition *d=n->definition;
  if(!force&&d->kind==2){*done=1;return 0;}
  if(d->object&&d->object->actor){struct ssx3_grid_actor *actor=d->object->actor;struct ssx3_scene_spatial_lifetime *life=actor->lifetime;
   if(!life||!ssx3_scene_spatial_lifetime_retain(life))return EBUSY;int retired=0,e=ssx3_grid_actor_retire_continue(actor,&retired);
   if(actor->retire_operation_error&&!n->retire_operation_error)n->retire_operation_error=actor->retire_operation_error;
   if(actor->retire_cleanup_error&&!n->retire_cleanup_error)n->retire_cleanup_error=actor->retire_cleanup_error;
   if(!retired)n->retire_pending=actor->retire_pending;ssx3_scene_spatial_lifetime_release(life);
   if(!retired)return e?e:EBUSY;if(e&&!n->retire_error)n->retire_error=e;}
  d->active_node=NULL;n->definition=NULL;n->reset_pending=1;
 }
 if(n->reset_pending){
  if(!n->effect.base||!ssx3_menu_particle_effect_reset_tracks(n->effect.base,render->particle_zero_37e0a0))return EIO;
  n->reset_pending=0;
 }
 int error=n->retire_error;n->retire_error=0;*done=1;return error;
}
int ssx3_avalanche_node_retire(struct ssx3_avalanche_node *n,int force,const struct ssx3_render_world *render)
{int done=0;return ssx3_avalanche_node_retire_continue(n,force,render,&done);}

/* 137830: Source multiplies seconds by 30 and spills before both fade
 * comparisons. B0 is geometric scale and B4 is the independent Sound gain. */
int ssx3_avalanche_node_fade(struct ssx3_avalanche_node *n,float seconds)
{
 if(!n||!n->definition)return EINVAL;
 const struct ssx3_avalanche_node_definition *d=n->definition;
 float frame=ssx3_native_original_mul_f32(seconds,30.0f);
 enum ssx3_numeric_order fade_in=ssx3_native_original_compare_f32(frame,d->fade_in);
 if(fade_in==SSX3_NUM_LESS){
  n->scale=1.0f;n->sound_gain=ssx3_native_original_div_f32(frame,d->fade_in);return 0;
 }
 double start=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(d->duration),d->fade_out);
 enum ssx3_numeric_order fade_out=ssx3_native_pc24_compare_registers(start,ssx3_native_pc24_load_extended(frame));
 if(fade_out==SSX3_NUM_GREATER){n->scale=n->sound_gain=1.0f;return 0;}
 if(d->kind!=2){
  double remaining=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(d->duration),frame);
  float value=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(remaining,d->fade_out));
  n->scale=n->sound_gain=value;
  if(ssx3_native_original_compare_f32(value,0.0f)==SSX3_NUM_GREATER)n->scale=ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(value)));
 }
 return 0;
}
