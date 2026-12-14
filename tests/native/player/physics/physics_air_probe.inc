#include "physics/air/air_physics.h"
#include "physics/control/physics_frame.h"
#include "physics/triggers/placement_shape.h"
/* An explicit physical mode-1 component operation on the retained authored
 * patch and Human. The whole Player/manager scheduler is not admitted. */
static int player_physics_air_probe(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_native_game_action_owner *actions)
{
 unsigned nearby_active=p->nearby.functional_active;
 const char *stage="authored terrain";int e=0,found=0,views_open=0,sweep_found=0;
 const struct ssx3_render_world *w=f->reset.render_world;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 struct ssx3_world_contact ground={0},sweep={0};
 if(!w||!scene||!p->motion.rider||!p->nearby.scene||!actions)return EINVAL;
 e=player_fixture_open_views(f,actions,0);if(e)goto done;views_open=1;
 struct ssx3_scene_spatial_box nearby_bounds;memcpy(nearby_bounds.minimum,p->motion.pose_460,16);memcpy(nearby_bounds.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&nearby_bounds,&(int){0});if(e)goto done;
 e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,f->reset.world,
  f->game.process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),NULL,
  p->intersect_hints.wall,&ground,&found);if(e)goto done;
 if(!found||!ground.patch||!player_dynamic_finite(ground.point,4)||!player_dynamic_finite(ground.normal,4)){e=EIO;goto done;}
 float rebase[4];for(unsigned i=0;i<4;i++)rebase[i]=-p->motion.position_990[i];
 e=ssx3_player_motion_displace(&p->motion,rebase);if(e)goto done;
 stage="actual mode-1 entry and first phase";
 for(unsigned i=0;i<3;i++)p->velocity[i]=ground.normal[i]*300.0f;p->velocity[3]=0;
 e=ssx3_player_physics_change_mode(p,&f->reset,1);if(e)goto done;
 float first_position[4];memcpy(first_position,p->motion.position,16);
 e=ssx3_player_physics_first_phase(p,&f->reset);if(e)goto done;
 if(!player_dynamic_finite(p->motion.position,4)||!player_dynamic_finite(p->velocity,4)||
  !memcmp(first_position,p->motion.position,16)){e=EIO;goto done;}
 stage="real board-root sweep physical placement";
 int32_t root=p->load_prefix.binding.board_root;
 if(root<0||(size_t)root>=scene->pose_count){e=ENODATA;goto done;}
 float position[4];struct ssx3_scene_spatial_box box;
 /* Each attempt uses 25610, real pose/bounds and the complete 41850 query;
  * it does not alter a cached contact, surface flag or selected triangle. */
 for(unsigned attempt=0;attempt<9&&!sweep_found;attempt++){
  float depth=10.0f+(float)attempt*15.0f;
  e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
  for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+ground.point[i]-depth*ground.normal[i]-scene->bone_transforms[root][i];
  position[3]=1.0f;
  e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,ground.normal,w->unit_axes[2],
   w->normalization_refinement,w->normalization_half);if(e)goto done;
  e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
  ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
  e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
  e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
  float start[4],end[4];for(unsigned i=0;i<4;i++){
   start[i]=scene->bone_transforms[root][i]-p->board_transform[8+i]*200.0f;
   end[i]=scene->bone_transforms[root][i]+p->board_transform[8+i]*200.0f;
  }
  struct ssx3_player_placement_shape shape;
  e=ssx3_player_placement_shape_init(&shape,start,end,0x1.266666p-1f,2);if(e)goto done;
  int hit=0;e=ssx3_player_nearby_select_placement(&p->nearby,&shape,f->reset.world,p->intersect_hints.line,&sweep,&hit);if(e)goto done;
  if(hit&&sweep.patch&&sweep.distance>=0.5f&&isfinite(sweep.distance)&&player_dynamic_finite(sweep.normal,4)&&
   sweep.material>=0&&sweep.material<SSX3_SURFACE_PROPERTY_COUNT&&
   !f->reset.surfaces->rows[sweep.material].flag44&&!((sweep.patch->spatial.kind>>16)&2u))sweep_found=1;
 }
 if(!sweep_found){e=EIO;goto done;}
 for(unsigned i=0;i<3;i++)p->velocity[i]=sweep.auxiliary0[i]-sweep.normal[i]*500.0f;p->velocity[3]=0;
 float before[4];memcpy(before,p->velocity,16);
 if(!f->reset.scripts){e=ENODATA;goto done;}
 int32_t events_before=f->reset.scripts->event_count;
 stage="41D80 genuine landing";
 e=ssx3_player_physics_second_phase(p,&f->reset);if(e)goto done;
 int land_event=0;
 for(int32_t i=events_before;i<f->reset.scripts->event_count;i++)
  if(f->reset.scripts->events[i].kind==SSX3_WSCRIPT_LAND)land_event=1;
 if(!player_dynamic_finite(p->velocity,4)||!player_dynamic_finite(p->surface_contact_position,4)||
  !isfinite(p->surface_plane_offset_4b4)||p->surface_material_index!=sweep.material||
  !memcmp(before,p->velocity,16)||p->physics.mode!=0||!land_event){e=EIO;goto done;}
 stage="actual reset and terrain restore";
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 /* Restore a real live patch pose for the following Board component. */
 for(unsigned i=0;i<4;i++)rebase[i]=-p->motion.position_990[i];
 e=ssx3_player_motion_displace(&p->motion,rebase);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+ground.point[i]+ground.normal[i]*10.0f-p->motion.rider->root.center[i];
 position[3]=1.0f;
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,ground.normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+ground.point[i]+ground.normal[i]*10.0f-p->motion.rider->root.center[i];
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,ground.normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);
 done:
 if(!nearby_active&&p->nearby.scene&&p->nearby.functional_active){int x=ssx3_player_nearby_complete(&p->nearby,f->game.dynamic_objects);if(!e)e=x;}
 if(views_open){int close=ssx3_native_gameplay_close_view_effects(&f->game);if(!close)close=ssx3_native_gameplay_close_views(&f->game);if(!e)e=close;}
 if(e)fprintf(stderr,"PLAYER_PHYSICS_AIR stage=%s error=%d mode=%d submode=%d sweep=%d fraction=%g material=%d\n",
  stage,e,p->physics.mode,p->physics.submode,sweep_found,sweep.distance,sweep.material);
 else puts("PLAYER_PHYSICS_AIR_PASS real_41590_41D80 authored_sweep ordinary_landing_queued_event motion_and_retirement component_scope");
 return e;
}
