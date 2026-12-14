#include "physics/control/physics_frame.h"
#include "physics/ground/ground_probe.h"
#include "player/physics/bounds.h"
/* Explicit physical component input over the already-owned BAM8 actor/path.
 * Both Physics phases use the genuine selector and retained Player owners. */
static int player_physics_mode4_probe(struct player_speech_fixture *f,struct ssx3_player *p,
 const float sample[4],const struct ssx3_player_ground_contact *prior,struct ssx3_grid_object *object)
{
 unsigned nearby_active=p->nearby.functional_active;
 const char *stage="entry and physical placement";int e=0,found=0;
 const struct ssx3_render_world *w=f->reset.render_world;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||!scene->bone_transforms||!object||!prior||!p->nearby.scene)return EINVAL;
 int32_t root=p->load_prefix.binding.board_root;
 if(root<0||(size_t)root>=scene->pose_count)return ENODATA;
 /* Undo the preceding real query displacements through 29400. 25610 then
  * places the actual model; no saved contact or collision matrix is edited. */
 float move[4];for(unsigned i=0;i<4;i++)move[i]=-p->motion.position_990[i];
 e=ssx3_player_motion_displace(&p->motion,move);if(e)goto done;
 e=ssx3_player_physics_change_submode(p,&f->reset,0);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 float position[4];for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+sample[i]-scene->bone_transforms[root][i];position[3]=1.0f;
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,prior->normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 e=ssx3_player_physics_change_mode(p,&f->reset,4);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+sample[i]-scene->bone_transforms[root][i];
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,prior->normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 struct ssx3_player_ground_contact contact={0};
 stage="real board-root spline query";
 e=ssx3_player_nearby_nearest_ground(&p->nearby,w,scene->bone_transforms[root],300.0f,1,&contact,&found);if(e)goto done;
 if(!found||contact.object!=object||!player_dynamic_finite(contact.point,4)||!player_dynamic_finite(contact.normal,4)){
  fprintf(stderr,"PLAYER_MODE4_QUERY found=%d object=%d root=(%g,%g,%g)\n",found,found&&contact.object==object,
   scene->bone_transforms[root][0],scene->bone_transforms[root][1],scene->bone_transforms[root][2]);e=EIO;goto done;}
 /* Live authored path tangent is a physical incoming velocity, not a
  * replacement for the subsequently sampled contact or published axis. */
 for(unsigned i=0;i<3;i++)p->velocity[i]=contact.normal[i]*300.0f;p->velocity[3]=0.0f;
 ssx3_player_speed_table_initialize(&f->game.process->player);
 e=ssx3_player_update_speed_limit(p);if(e)goto done;
 stage="2FE50 actual 46E10";
 float before[4];memcpy(before,p->motion.position,16);
 e=ssx3_player_physics_first_phase(p,&f->reset);if(e)goto done;
 if(p->physics.mode4_contact.flag_20||!(p->physics.mode4_contact.value_14>0.0f)||
    !player_dynamic_finite(p->physics.mode4_contact.collision_axis_00,4)||
    !isfinite(p->physics.mode4_contact.value_18)||!player_dynamic_finite(p->velocity,4)||
    !player_dynamic_finite(p->motion.position,4)||!memcmp(before,p->motion.position,16)){
  fprintf(stderr,"PLAYER_MODE4_FIRST flag=%u elapsed=%g angle=%g mode=%d\n",p->physics.mode4_contact.flag_20,
   p->physics.mode4_contact.value_14,p->physics.mode4_contact.value_18,p->physics.mode);e=EIO;goto done;}
 /* Reapply the explicit physical placement through 25610 on successive
  * real 46E10 calls, so the actual value_14 producer crosses 0.6 and
  * reaches the shared 56F80 service without a supplied clock or field. */
 stage="real accepted-contact progression";unsigned frames=1;
 /* Forty genuine 1/60 updates cross the 0.6-second gate. Each frame uses
  * the live board root, real spline query and normal, and 25610 placement. */
 for(unsigned frame=1;frame<40;frame++){
  for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+sample[i]-scene->bone_transforms[root][i];
  e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,contact.normal,w->unit_axes[2],
   w->normalization_refinement,w->normalization_half);if(e)goto done;
  e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
  ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
  memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
  e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
  e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
  found=0;e=ssx3_player_nearby_nearest_ground(&p->nearby,w,scene->bone_transforms[root],300.0f,1,&contact,&found);if(e)goto done;
  if(!found||contact.object!=object||!player_dynamic_finite(contact.normal,4)||fabsf(contact.normal[2])>0.92f){e=EIO;goto done;}
  e=ssx3_player_physics_first_phase(p,&f->reset);if(e)goto done;++frames;
  if(p->physics.mode4_contact.flag_20||!player_dynamic_finite(p->velocity,4)||
     !player_dynamic_finite(p->motion.position,4)){e=EIO;goto done;}
 }
 if(!(p->physics.mode4_contact.value_14>=0.6f)){e=EIO;goto done;}
 float published_axis[4];memcpy(published_axis,p->physics.mode4_contact.collision_axis_00,16);
 float axis_length=0;for(unsigned i=0;i<3;i++)axis_length+=published_axis[i]*published_axis[i];
 if(!(axis_length>0.01f)||!isfinite(axis_length)){e=EIO;goto done;}
 stage="2FEC0 actual 481A0";
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 e=ssx3_player_physics_second_phase(p,&f->reset);if(e)goto done;
 if(!player_dynamic_finite(p->velocity,4)||!player_dynamic_finite(p->motion.position,4)){e=EIO;goto done;}
 stage="real reset";e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 if(memcmp(published_axis,p->physics.mode4_contact.collision_axis_00,16)||
    !player_dynamic_finite(p->motion.position,4)||!player_dynamic_finite(p->velocity,4)){e=EIO;goto done;}
 stage="real mode4 re-entry and exit";
 e=ssx3_player_physics_change_mode(p,&f->reset,4);if(e)goto done;
 if(memcmp(published_axis,p->physics.mode4_contact.collision_axis_00,16)){e=EIO;goto done;}
 e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)goto done;
 done:
 if(!nearby_active&&p->nearby.scene&&p->nearby.functional_active){int x=ssx3_player_nearby_complete(&p->nearby,f->game.dynamic_objects);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_PHYSICS_MODE4 stage=%s error=%d mode=%d submode=%d\n",stage,e,p->physics.mode,p->physics.submode);
 else fprintf(stderr,"PLAYER_PHYSICS_MODE4_PASS real_BAM8_spline 2FE50_46E10_29BC0 frames=%u 2FEC0_481A0 reset\n",frames);
 return e;
}

/* Separate real terrain placement exercises a positive 47D30 and the true
 * no-path → 2CD00/115390 exit, with the same retained Human parents. */
static int player_physics_mode4_terrain_probe(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_native_game_action_owner *actions)
{
 unsigned nearby_active=p->nearby.functional_active;
 const char *stage="actual patch placement";int e=0,found=0,views_open=0;
 const struct ssx3_render_world *w=f->reset.render_world;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!w||!scene||!p->motion.rider||!actions)return EINVAL;
 float retained_axis[4];memcpy(retained_axis,p->physics.mode4_contact.collision_axis_00,16);
 e=player_fixture_open_views(f,actions,0);if(e)goto done;views_open=1;
 struct ssx3_world_contact contact={0};
 struct ssx3_scene_spatial_box nearby_bounds;memcpy(nearby_bounds.minimum,p->motion.pose_460,16);memcpy(nearby_bounds.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&nearby_bounds,&(int){0});if(e)goto done;
 e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,f->reset.world,
  f->game.process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),NULL,
  p->intersect_hints.wall,&contact,&found);if(e)goto done;
 if(!found||!contact.patch||!isfinite(contact.distance)){e=EIO;goto done;}
 float board_point[4],board_normal[4];
 memcpy(board_point,contact.point,16);memcpy(board_normal,contact.normal,16);
 e=ssx3_player_physics_change_submode(p,&f->reset,0);if(e)goto done;
 e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)goto done;
 float move[4];for(unsigned i=0;i<4;i++)move[i]=-p->motion.position_990[i];
 e=ssx3_player_motion_displace(&p->motion,move);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 float position[4];for(unsigned i=0;i<3;i++)position[i]=contact.point[i]+contact.normal[i]*10.0f-
  (p->motion.rider->root.center[i]-p->motion.position[i]);position[3]=1.0f;
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,contact.normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 e=ssx3_player_physics_change_mode(p,&f->reset,4);if(e)goto done;
 if(memcmp(retained_axis,p->physics.mode4_contact.collision_axis_00,16)){e=EIO;goto done;}
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+contact.point[i]+contact.normal[i]*10.0f-p->motion.rider->root.center[i];
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,contact.normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 stage="actual 1F41A0 positive contact";found=0;
 e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,f->reset.world,
  f->game.process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),NULL,
  p->intersect_hints.wall,&contact,&found);if(e)goto done;
 float dot=0;for(unsigned i=0;i<4;i++)dot+=p->surface_normal[i]*contact.normal[i];
 if(!found||!contact.patch||!isfinite(contact.distance)||!(contact.distance>0.0f)||!(dot>-0.9999f)){
  fprintf(stderr,"PLAYER_MODE4_TERRAIN_QUERY found=%d patch=%d distance=%g dot=%g\n",found,
   found&&contact.patch!=NULL,found?contact.distance:-1.0f,dot);e=EIO;goto done;}
 for(unsigned i=0;i<3;i++)p->velocity[i]=-contact.normal[i]*30.0f;p->velocity[3]=0.0f;
 float before[4];memcpy(before,p->motion.position,16);
 stage="positive 47D30 response";e=ssx3_player_mode4_collision_frame(p,&f->reset);if(e)goto done;
 if(!player_dynamic_finite(p->motion.position,4)||!player_dynamic_finite(p->velocity,4)||
    !memcmp(before,p->motion.position,16)||p->physics.mode!=4){e=EIO;goto done;}
 /* Move the actual Player away from the authored geometry and refresh its
  * real nearby list. The original nearest-ground operation must itself miss. */
 stage="real no-path physical placement";
 float away[4]={10000.0f,10000.0f,10000.0f,0.0f};
 e=ssx3_player_motion_displace(&p->motion,away);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 int32_t root=p->load_prefix.binding.board_root;
 if(root<0||(size_t)root>=scene->pose_count){e=ENODATA;goto done;}
 struct ssx3_player_ground_contact ground={0};found=0;
 e=ssx3_player_nearby_nearest_ground(&p->nearby,w,scene->bone_transforms[root],300.0f,1,&ground,&found);if(e)goto done;
 if(found){e=EIO;goto done;}
 stage="real first-phase miss";e=ssx3_player_physics_first_phase(p,&f->reset);if(e)goto done;
 if(!p->physics.mode4_contact.flag_20||p->physics.mode!=4||
    memcmp(retained_axis,p->physics.mode4_contact.collision_axis_00,16)){e=EIO;goto done;}
 stage="2CD00 and 115390 exit";e=ssx3_player_physics_second_phase(p,&f->reset);if(e)goto done;
 if(p->physics.mode!=1||!player_dynamic_finite(p->velocity,4)||!player_dynamic_finite(p->motion.position,4)){e=EIO;goto done;}
 stage="reset after actual exit";e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 if(!player_dynamic_finite(p->motion.position,4)||!player_dynamic_finite(p->velocity,4)||
    memcmp(retained_axis,p->physics.mode4_contact.collision_axis_00,16)){e=EIO;goto done;}
 /* The following Board component starts from this same real terrain. Reset
  * put the Player at its authored spawn; restore an explicit physical patch
  * placement using the retained query's point and normal, then republish the
  * actual Rider pose, bounds and nearby loans. */
 stage="restore actual patch placement";
 for(unsigned i=0;i<4;i++)move[i]=-p->motion.position_990[i];
 e=ssx3_player_motion_displace(&p->motion,move);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 for(unsigned i=0;i<3;i++)position[i]=board_point[i]+board_normal[i]*10.0f-
  (p->motion.rider->root.center[i]-p->motion.position[i]);position[3]=1.0f;
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,board_normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+board_point[i]+board_normal[i]*10.0f-p->motion.rider->root.center[i];
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,board_normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 struct ssx3_world_contact restored={0};found=0;
 e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,f->reset.world,
  f->game.process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),NULL,
  p->intersect_hints.wall,&restored,&found);if(e)goto done;
 if(!found||!restored.patch||!isfinite(restored.distance)){e=EIO;goto done;}
 done:
 if(!nearby_active&&p->nearby.scene&&p->nearby.functional_active){int x=ssx3_player_nearby_complete(&p->nearby,f->game.dynamic_objects);if(!e)e=x;}
 if(views_open){int close=ssx3_native_gameplay_close_view_effects(&f->game);
  if(!close)close=ssx3_native_gameplay_close_views(&f->game);if(!e)e=close;}
 if(e)fprintf(stderr,"PLAYER_MODE4_TERRAIN stage=%s error=%d mode=%d submode=%d\n",stage,e,p->physics.mode,p->physics.submode);
 else fprintf(stderr,"PLAYER_MODE4_TERRAIN_PASS positive_1F41A0_47D30 actual_no_path 2CD00_115390_call mode1 axis_retained reset\n");
 return e;
}
