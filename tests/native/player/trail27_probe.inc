#include "player/presentation/board_trail_frame.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "rendering/renderer/owner.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
/* Declared Physics inputs vary; scene poses, animation, palette, RNG, trail
 * allocation and lifecycle are the loaded Human's actual resource owners. */
static int player_trail27_probe(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s,struct ssx3_command_banks *banks)
{
 (void)banks;
 if(!p||!s||!s->effects||!s->renderer||!s->renderer->owner||!s->renderer->owner->world||!p->scene_lifetime||!s->module||!s->module->process)return EINVAL;
 struct ssx3_render_world *w=s->renderer->owner->world;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 int bone=p->load_prefix.binding.board_child;
 if(!scene||!scene->scaled_pose||bone<0||(size_t)bone>=scene->pose_count||!p->load_prefix.animation.animation)return ENODATA;
 struct ssx3_player_board_trail *o=&p->physics.effects.board_trail;
 if(!o->positions||!o->colors||!o->coordinates)return ENODATA;
 float old_velocity[4],old_normal[4],old_contact[4];
 memcpy(old_velocity,p->velocity,sizeof old_velocity);memcpy(old_normal,p->surface_normal,sizeof old_normal);
 memcpy(old_contact,p->surface_contact_position,sizeof old_contact);
 int32_t old_mode=p->physics.mode,old_surface=p->surface_material_index,old_anim=p->animation_state_398,old_board=p->physics.board.state;
 uint8_t a=p->effect_owner_active,b=p->effect_flag_a87,c=p->effect_flag_aac,d=p->effect_flag_aad,old_override=p->pose_override;
 float old_plane=p->surface_plane_offset_4b4;uint32_t old_rng=w->particle_inputs.lcg_state;
 int e=ssx3_player_board_trail_reset(o,&s->effects->trail.uv,w->homogeneous_origin,w->zero_vector);
 p->physics.mode=3;p->surface_material_index=0;p->animation_state_398=0;
 p->effect_owner_active=1;p->effect_flag_a87=0;p->effect_flag_aac=1;p->effect_flag_aad=1;
 p->surface_plane_offset_4b4=0.0f;
 const float *m=scene->scaled_pose[bone];
 for(unsigned j=0;j<4;j++){
  p->velocity[j]=m[j]*150.0f;p->surface_normal[j]=m[4+j];p->surface_contact_position[j]=m[12+j];
 }
 /* Real writes precede the rollover reads; no history cells are supplied. */
 for(unsigned frame=0;!e&&frame<4;frame++){
  p->surface_contact_position[0]=m[12]+(float)(frame*200);
  e=ssx3_player_board_trail_update_mode3(p,&s->effects->trail,w,&s->module->process->player);
  if(!e){unsigned cur=(unsigned)o->cursor,prev=(cur+63u)&63u;
   for(unsigned lane=0;lane<6;lane++)
    if(!o->position_written[lane][cur]||!o->position_written[lane][prev]||
       o->color_bytes_written[lane][cur]!=15u||o->color_bytes_written[lane][prev]!=15u){e=EIO;break;}
  }
 }
 if(!e&&(o->used<3||w->particle_inputs.lcg_state==old_rng))e=EIO;
 if(!e){p->effect_flag_aad=0;e=ssx3_player_board_trail_update_mode3(p,&s->effects->trail,w,&s->module->process->player);if(!e&&o->mode!=0)e=EIO;}
 /* Mode 0 enters without the effect flags; mode 2 takes the loaded Human's
  * hand poses when the flags are inactive. Board state is a declared Physics input. */
 if(!e)e=ssx3_player_board_trail_reset(o,&s->effects->trail.uv,w->homogeneous_origin,w->zero_vector);
 if(!e){p->physics.mode=0;e=ssx3_player_board_trail_update(p,&s->effects->trail,w,&s->module->process->player);}
 if(!e){
  e=ssx3_player_board_trail_reset(o,&s->effects->trail.uv,w->homogeneous_origin,w->zero_vector);
  p->physics.mode=2;p->physics.board.state=0;p->pose_override=0;
  if(!e)e=ssx3_player_board_trail_update(p,&s->effects->trail,w,&s->module->process->player);
  if(!e){p->pose_override=1;e=ssx3_player_board_trail_update(p,&s->effects->trail,w,&s->module->process->player);}
  if(!e){p->physics.board.state=1;e=ssx3_player_board_trail_update(p,&s->effects->trail,w,&s->module->process->player);if(!e&&o->mode!=0)e=EIO;}
 }

 {int reset=ssx3_player_board_trail_reset(o,&s->effects->trail.uv,w->homogeneous_origin,w->zero_vector);if(!e)e=reset;}
 p->physics.mode=old_mode;p->physics.board.state=old_board;p->surface_material_index=old_surface;p->animation_state_398=old_anim;
 p->effect_owner_active=a;p->effect_flag_a87=b;p->effect_flag_aac=c;p->effect_flag_aad=d;p->pose_override=old_override;
 p->surface_plane_offset_4b4=old_plane;w->particle_inputs.lcg_state=old_rng;
 memcpy(p->velocity,old_velocity,sizeof old_velocity);memcpy(p->surface_normal,old_normal,sizeof old_normal);
 memcpy(p->surface_contact_position,old_contact,sizeof old_contact);
 if(!e)fprintf(stderr,"PLAYER_TRAIL27_PASS real_Human_pose_palette emission_history rollover reset\n");
 return e;
}
