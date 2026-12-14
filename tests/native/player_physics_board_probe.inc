#include "physics/player_board_frame.h"
#include "player/player_process.h"
#include "player/player_bounds.h"
#include "physics/player_bailout.h"
/* Complete Board operations on the retained 105 Player/terrain lifetime.
 * These explicit physical inputs do not execute the outer Player scheduler. */
static int player_physics_board_probe(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_native_game_action_owner *actions)
{
 unsigned nearby_active=p->nearby.functional_active;
 const char *stage="terrain input";int e=0,found=0,views_open=0;
 const struct ssx3_render_world *w=f->reset.render_world;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 struct ssx3_world_contact contact;
 if(!w||!scene||!p->motion.rider||!p->nearby.scene||!actions)return EINVAL;
 e=player_fixture_open_views(f,actions,0);if(e)goto done;views_open=1;
 struct ssx3_scene_spatial_box nearby_bounds;memcpy(nearby_bounds.minimum,p->motion.pose_460,16);memcpy(nearby_bounds.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&nearby_bounds,&(int){0});if(e)goto done;
 e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,f->reset.world,
  f->game.process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),NULL,
  p->intersect_hints.wall,&contact,&found);if(e)goto done;
 if(!found||!contact.patch||!isfinite(contact.distance)){e=EIO;goto done;}
 /* A physical tangent derived from the actual normal supplies real motion. */
 float tangent[4]={-contact.normal[1],contact.normal[0],0.0f,0.0f};
 float length=sqrtf(tangent[0]*tangent[0]+tangent[1]*tangent[1]);
 if(!(length>0.001f)||!isfinite(length)){
  tangent[0]=0.0f;tangent[1]=-contact.normal[2];tangent[2]=contact.normal[1];
  length=sqrtf(tangent[1]*tangent[1]+tangent[2]*tangent[2]);
 }
 if(!(length>0.001f)||!isfinite(length)){e=ENODATA;goto done;}
 for(unsigned i=0;i<3;i++)tangent[i]/=length;
 stage="actual speed service and mode-zero entry";
 /* 36520 is an actual explicit component initializer. Its startup caller is
  * not established and this fixture does not claim whole Player timing. */
 ssx3_player_speed_table_initialize(&f->game.process->player);
 e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)goto done;
 /* 29400 accumulated the preceding physical query displacement at +990.
  * Undo it with the same real operation, then 25610 places the Player at
  * the selected authored patch without inventing an offset or cached pose. */
 float rebase[4];for(unsigned i=0;i<4;i++)rebase[i]=-p->motion.position_990[i];
 e=ssx3_player_motion_displace(&p->motion,rebase);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 float position[4];for(unsigned i=0;i<3;i++)position[i]=contact.point[i]+contact.normal[i]*10.0f-
  (p->motion.rider->root.center[i]-p->motion.position[i]);position[3]=1.0f;
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,contact.normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 /* Re-evaluate the live Rider root after the actual orientation change. */
 for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+contact.point[i]+contact.normal[i]*10.0f-p->motion.rider->root.center[i];
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,contact.normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 found=0;e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,f->reset.world,
  f->game.process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),NULL,
  p->intersect_hints.wall,&contact,&found);if(e)goto done;
 if(!found||!contact.patch||!isfinite(contact.distance)){e=EIO;goto done;}
 /* 48770 snapshots the actual board-child pose, not the Rider root. Place
  * that live bone against the selected original patch before the 0x169
  * operation, then publish the actual new pose and nearby bounds. */
 stage="actual board-child physical placement";
 int32_t board_child=p->load_prefix.binding.board_child;
 if(board_child<0||(size_t)board_child>=scene->pose_count){e=ENODATA;goto done;}
 for(unsigned attempt=0;attempt<2;attempt++){
  for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+contact.point[i]+contact.normal[i]*10.0f-
   scene->bone_transforms[board_child][i];
  e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,contact.normal,w->unit_axes[2],
   w->normalization_refinement,w->normalization_half);if(e)goto done;
  e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 }
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 for(unsigned i=0;i<3;i++)p->velocity[i]=tangent[i]*300.0f;p->velocity[3]=0.0f;
 e=ssx3_player_update_speed_limit(p);if(e)goto done;
 stage="2F5B0 authored override and natural Board release";
 struct ssx3_player_bailout_contact entry={0};memcpy(entry.point,contact.point,16);memcpy(entry.normal,contact.normal,16);
 entry.strength=sqrtf(p->velocity[0]*p->velocity[0]+p->velocity[1]*p->velocity[1]+p->velocity[2]*p->velocity[2]);
 e=ssx3_player_bailout(p,&f->reset,0x169u,0,contact.material,&entry);if(e)goto done;
 if(p->physics.mode!=2||p->physics.board.state!=0||!p->pose_override){e=EIO;goto done;}
 struct ssx3_replay_input_record neutral={0};unsigned release_frames=0;
 while(p->physics.bailout.phase==0&&release_frames++<300){
  e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
  e=ssx3_player_bailout_frame(p,&f->reset,&neutral);if(e)goto done;
 }
 /* Phase advancement here follows authored wrap -> 40830 -> 48840; the
  * Board angular velocity is not supplied by this fixture. */
 if(p->physics.bailout.phase==0||!p->pose_override||!player_dynamic_finite(p->physics.board.release_angular_velocity,4)){e=EIO;goto done;}
 stage="4A520 ground motion and override integration";
 float before[4],velocity[4],override_before[4];
 memcpy(before,p->motion.position,16);memcpy(velocity,p->velocity,16);memcpy(override_before,p->pose_override_transform,16);
 e=ssx3_player_board_first_phase(p,&f->reset);if(e)goto done;
 if(!player_dynamic_finite(p->motion.position,4)||!player_dynamic_finite(p->velocity,4)||
    !player_dynamic_finite(p->pose_override_transform,8)||!memcmp(override_before,p->pose_override_transform,16)||
    (!memcmp(before,p->motion.position,16)&&!memcmp(velocity,p->velocity,16))){e=EIO;goto done;}
 stage="4A540 ground contact and override collision";
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 memcpy(override_before,p->pose_override_transform,16);
 e=ssx3_player_board_second_phase(p,&f->reset);if(e)goto done;
 if(!p->motion.board||!p->motion.board->configured||!player_dynamic_finite(p->pose_override_transform,8)||
    !player_dynamic_finite(p->velocity,4)||!memcmp(override_before,p->pose_override_transform,16)){
  fprintf(stderr,"PLAYER_BOARD_OVERRIDE configured=%d pose_finite=%d velocity_finite=%d moved=%d override=(%g,%g,%g)\n",
   p->motion.board&&p->motion.board->configured,player_dynamic_finite(p->pose_override_transform,8),
   player_dynamic_finite(p->velocity,4),memcmp(override_before,p->pose_override_transform,16)!=0,
   p->pose_override_transform[0],p->pose_override_transform[1],p->pose_override_transform[2]);e=EIO;goto done;}
 stage="real contact-flight bailout entry";
 /* 2F5B0 enters submode 8 again and resets its genuine impact owner. The
  * previous mode 1 makes 48610 construct Board state 1 and its trajectory. */
 memcpy(position,p->motion.position,16);
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,contact.normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 /* The prior override collision moved the live pose. Reposition through the
  * real 25610 orientation operation against the retained authored contact,
  * then publish bounds and refresh the actual nearby borrow before querying. */
 for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+contact.point[i]+contact.normal[i]*10.0f-p->motion.rider->root.center[i];
 e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,contact.normal,w->unit_axes[2],
  w->normalization_refinement,w->normalization_half);if(e)goto done;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 for(unsigned i=0;i<3;i++)p->velocity[i]=-contact.normal[i]*600.0f;p->velocity[3]=0.0f;
 e=ssx3_player_physics_change_mode(p,&f->reset,1);if(e)goto done;
 stage="contact-flight actual sphere query";
 found=0;e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,f->reset.world,
  f->game.process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),NULL,
  p->intersect_hints.wall,&contact,&found);if(e)goto done;
 if(!found||!contact.patch||!isfinite(contact.distance)){
  fprintf(stderr,"PLAYER_BOARD_ENTRY_QUERY found=%d patch=%d distance=%g rider=(%g,%g,%g)\n",found,
   found&&contact.patch!=NULL,found?contact.distance:-1.0f,p->motion.rider->root.center[0],
   p->motion.rider->root.center[1],p->motion.rider->root.center[2]);e=EIO;goto done;}
 memcpy(entry.point,contact.point,16);memcpy(entry.normal,contact.normal,16);entry.strength=600.0f;
 stage="actual 148 bailout producer";
 e=ssx3_player_bailout(p,&f->reset,0x148u,0,contact.material,&entry);if(e)goto done;
 if(p->physics.board.state!=1||!p->contact_physics->configured||p->physics.bailout.flag_54){e=EIO;goto done;}
 stage="4A520 flight and 4A540 impact publication";
 memcpy(before,p->motion.position,16);
 e=ssx3_player_board_first_phase(p,&f->reset);if(e)goto done;
 if(!player_dynamic_finite(p->motion.position,4)||!player_dynamic_finite(p->velocity,4)||
    !memcmp(before,p->motion.position,16)){e=EIO;goto done;}
 if(p->physics.bailout.flag_54){e=EIO;goto done;}
 /* The genuine pose operation refreshes the Rider sphere after 15010. */
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 struct ssx3_world_contact measured;int measured_hit=0;
 e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,f->reset.world,
  f->game.process->player.impact_zero_direction,(uint8_t)!ssx3_player_view_icon_class(p),NULL,
  p->intersect_hints.wall,&measured,&measured_hit);if(e)goto done;
 e=ssx3_player_board_second_phase(p,&f->reset);if(e)goto done;
 if(!p->physics.bailout.flag_54||p->physics.board.state!=0||
    !player_dynamic_finite(p->physics.bailout.impact_velocity_60,4)||
    !isfinite(p->surface_plane_offset_4b4)){
  fprintf(stderr,"PLAYER_BOARD_IMPACT measured_hit=%d distance=%g patch=%d pos=(%g,%g,%g) velocity=(%g,%g,%g) flag=%u state=%d\n",
   measured_hit,measured_hit?measured.distance:-1.0f,measured_hit&&measured.patch!=NULL,
   p->motion.position[0],p->motion.position[1],p->motion.position[2],p->velocity[0],p->velocity[1],p->velocity[2],
   p->physics.bailout.flag_54,p->physics.board.state);e=EIO;goto done;}
 stage="real reset and retained cleanup";
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 if(!player_dynamic_finite(p->motion.position,4)||!player_dynamic_finite(p->velocity,4)){e=EIO;goto done;}
 done:
 if(!nearby_active&&p->nearby.scene&&p->nearby.functional_active){int x=ssx3_player_nearby_complete(&p->nearby,f->game.dynamic_objects);if(!e)e=x;}
 if(views_open){int close=ssx3_native_gameplay_close_view_effects(&f->game);if(!close)close=ssx3_native_gameplay_close_views(&f->game);if(!e)e=close;}
 if(e)fprintf(stderr,"PLAYER_PHYSICS_BOARD stage=%s error=%d mode=%d state=%d submode=%d\n",
  stage,e,p->physics.mode,p->physics.board.state,p->physics.submode);
 else puts("PLAYER_PHYSICS_BOARD_PASS actual_36520_36550 mode0_1_to2 both_4A520_4A540_branches 2F5B0_48770_natural_48840_override_contact real_49846_impact terrain_query reset_reuse component_scope");
 return e;
}
