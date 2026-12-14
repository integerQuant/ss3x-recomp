#include "physics/ground/ground_physics_frame.h"
#include "physics/routes/track_frame.h"
#include "physics/control/physics_frame.h"
/* Real selected Human, AIPaths and activated authored terrain; operation
 * inputs are physical velocity and placement, not fabricated frame state. */
static int player_physics_ground_probe(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_native_game_action_owner *actions)
{
 unsigned nearby_active=p->nearby.functional_active;
 const char *stage="authored terrain";int e=0,found=0,views_open=0;
 const struct ssx3_render_world *w=f->reset.render_world;
 struct ssx3_world_contact contact={0};
 if(!w||!p->motion.rider||!p->track.other_path||!f->reset.track||!actions)return EINVAL;
 e=player_fixture_open_views(f,actions,0);if(e)goto done;views_open=1;
 struct ssx3_scene_spatial_box nearby_bounds;memcpy(nearby_bounds.minimum,p->motion.pose_460,16);memcpy(nearby_bounds.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&nearby_bounds,&(int){0});if(e)goto done;
 e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,f->reset.world,
  f->game.process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),NULL,
  p->intersect_hints.wall,&contact,&found);if(e)goto done;
 if(!found||!contact.patch||!player_dynamic_finite(contact.point,4)||!player_dynamic_finite(contact.normal,4)){e=EIO;goto done;}
 float original[4],normal[4];memcpy(original,contact.point,16);memcpy(normal,contact.normal,16);
 float rebase[4];for(unsigned i=0;i<4;i++)rebase[i]=-p->motion.position_990[i];
 e=ssx3_player_motion_displace(&p->motion,rebase);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 float position[4];struct ssx3_scene_spatial_box box;
 for(unsigned attempt=0;attempt<2;attempt++){
  for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+original[i]+normal[i]*10.0f-p->motion.rider->root.center[i];position[3]=1.0f;
  e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,normal,w->unit_axes[2],
   w->normalization_refinement,w->normalization_half);if(e)goto done;
  e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 }
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 float tangent[4]={-normal[1],normal[0],0,0};float length=sqrtf(tangent[0]*tangent[0]+tangent[1]*tangent[1]);
 if(!(length>0.001f)){tangent[0]=0;tangent[1]=-normal[2];tangent[2]=normal[1];length=sqrtf(tangent[1]*tangent[1]+tangent[2]*tangent[2]);}
 if(!(length>0.001f)||!isfinite(length)){e=ENODATA;goto done;}
 for(unsigned i=0;i<3;i++)p->velocity[i]=tangent[i]*300.0f/length;p->velocity[3]=0;
 stage="actual Ground entry and live track update";
 e=ssx3_player_physics_change_submode(p,&f->reset,0);if(e)goto done;
 e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)goto done;
 e=ssx3_player_update_speed_limit(p);if(e)goto done;
 e=ssx3_player_track_frame(p,&f->reset);if(e)goto done;
 if(!isfinite(p->track.other_heading)||!player_dynamic_finite(p->track.other_nearest,4)||!player_dynamic_finite(p->track.other_ahead,4)){e=EIO;goto done;}
 float before[4];memcpy(before,p->motion.position,16);
 stage="43D00 actual force and authored surface";
 e=ssx3_player_physics_first_phase(p,&f->reset);if(e)goto done;
 if(!player_dynamic_finite(p->motion.position,4)||!player_dynamic_finite(p->velocity,4)||
  !player_dynamic_finite(p->surface_normal,4)||!isfinite(p->ground_forward_force_458)||
  !isfinite(p->ground_sound_pressure_728)||!isfinite(p->surface_plane_offset_4b4)||
  p->physics.ground.flag!=0||p->surface_patch_key<0||!memcmp(before,p->motion.position,16)){e=EIO;goto done;}
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 stage="45880 real collision and frame outputs";
 e=ssx3_player_physics_second_phase(p,&f->reset);if(e)goto done;
 if(!player_dynamic_finite(p->velocity,4)||!player_dynamic_finite(p->pose_twist_axis_3f0,4)||
  !isfinite(p->ground_sound_turn_720)||!isfinite(p->ground_sound_side_724)||!isfinite(p->vertical_speed)){e=EIO;goto done;}
 stage="actual reset and terrain restore";
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 for(unsigned i=0;i<4;i++)rebase[i]=-p->motion.position_990[i];
 e=ssx3_player_motion_displace(&p->motion,rebase);if(e)goto done;
 for(unsigned attempt=0;attempt<2;attempt++){
  e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
  for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+original[i]+normal[i]*10.0f-p->motion.rider->root.center[i];position[3]=1.0f;
  e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,normal,w->unit_axes[2],
   w->normalization_refinement,w->normalization_half);if(e)goto done;
 }
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);
 done:
 if(!nearby_active&&p->nearby.scene&&p->nearby.functional_active){int x=ssx3_player_nearby_complete(&p->nearby,f->game.dynamic_objects);if(!e)e=x;}
 if(views_open){int close=ssx3_native_gameplay_close_view_effects(&f->game);if(!close)close=ssx3_native_gameplay_close_views(&f->game);if(!e)e=close;}
 if(e)fprintf(stderr,"PLAYER_PHYSICS_GROUND stage=%s error=%d mode=%d submode=%d material=%d patch=%d\n",
  stage,e,p->physics.mode,p->physics.submode,p->surface_material_index,p->surface_patch_key);
 else puts("PLAYER_PHYSICS_GROUND_PASS real_36290_43D00_43580_45880 authored_terrain motion_and_retirement component_scope");
 return e;
}
