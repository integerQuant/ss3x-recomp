#include "grid/actors/draw_history.h"
#include "gameplay/views/view.h"
#include "gameplay/views/layout.h"
#include "gameplay/session/owner.h"
#include "player/manager/manager.h"
#include "physics/triggers/course_trigger_event.h"
#include "gameplay/ui/overlay.h"
#include "frontend/loading/ui.h"
#include "physics/contacts/contact_physics.h"
#include "gameplay/views/algorithm.h"
#include "gameplay/views/process.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
#include "gameplay/hud/layout.h"
#include "services/process/fixed_clock.h"
#include "rendering/display/widescreen.h"
#include "rendering/scene/terrain_lod.h"
#include "rendering/frames/frame_packet.h"
#include "rendering/fonts/glyph_producer.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/textures/texture_table.h"
#include "platform/common/frame_clock.h"
#include "rendering/frames/frame.h"
#include "scene/patches/warp.h"
#include "gameplay/world/snowfall.h"
#include "rendering/frames/gameplay_scene_draw.h"
#include "player/presentation/particle_presentation.h"
#include "player/presentation/ribbon_presentation.h"
#include "gameplay/views/snapshot.h"
#include "grid/world/view_frustum.h"
#include "player/presentation/board_presentation.h"
#include "scene/particles/noise.h"
#include "player/presentation/shadow.h"
#include "rendering/renderer/renderer.h"
#include "rendering/scene/occlusion.h"
#include "runtime/vulkan/runtime_draw.h"
#include "player/presentation/menu_physics_pose.h"
#include "frontend/scenes/scene_pose.h"
#include "scene/mesh/palette_asset.h"
#include "scene/mesh/decode.h"
#include "scene/mesh/secondary_shader.h"
#include "frontend/scenes/mesh_scene.h"
#include "services/numeric/renderer_numeric.h"
#include "player/state/owner.h"
#include "scripts/player/player_script.h"
#include "scripts/player/target.h"
#include "scripts/runtime/script_program_asset.h"
#include "frontend/animation/owner.h"
#include "scene/mesh/hierarchy_asset.h"
#include "rendering/renderer/owner.h"
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static int physics_pose_commit(struct ssx3_menu_mesh_scene *scene,struct ssx3_native_physics_stamp *time)
{
 struct ssx3_menu_physics_pose candidate={0};int e=ssx3_menu_scene_physics_prepare(scene,time,&candidate);
 if(!e)e=ssx3_menu_scene_physics_admit(scene,&candidate);
 if(!e)ssx3_menu_scene_physics_commit(scene,&candidate);
 if(candidate.pose){ssx3_menu_physics_pose_release(&candidate);return 0;}return !e;
}
int ssx3_test_player_pose_rejoin(void)
{
 struct ssx3_menu_mesh_scene *scene=NULL;struct ssx3_menu_animation_owner *animation=NULL;
 struct ssx3_menu_pose_snapshot *held=NULL;struct ssx3_player player={0};int ok=0;
 struct ssx3_mesh_hierarchy_node nodes[12]={0};
 struct ssx3_mesh_hierarchy_asset hierarchy={.nodes=nodes,.count=12};
 struct ssx3_menu_mesh_scene_group group={.hierarchy=&hierarchy,.weight_group=-1};
 struct ssx3_render_world world={0};world.homogeneous_origin[3]=1.0f;
 static const char *const names[12]={"lowerspine","head","bicepleft","forearmleft","bicepright","forearmright",
  "thighleft","shinleft","thighright","shinright","boardroot","boardchild"};
 const float identity[8]={0,0,0,1,0,0,0,1};
 if(!ssx3_menu_mesh_scene_construct(&scene))goto done;
 scene->groups=&group;scene->group_count=1;scene->pose_count=12;
 scene->bone_positions=calloc(12,sizeof *scene->bone_positions);scene->bone_rotations=calloc(12,sizeof *scene->bone_rotations);
 scene->bone_transforms=calloc(12,sizeof *scene->bone_transforms);scene->pose_current=calloc(12,sizeof *scene->pose_current);
 scene->scaled_pose=calloc(12,sizeof *scene->scaled_pose);
 if(!scene->bone_positions||!scene->bone_rotations||!scene->bone_transforms||!scene->pose_current||!scene->scaled_pose)goto done;
 for(unsigned i=0;i<4;i++)scene->scale[i]=1.0f;
 for(unsigned i=0;i<12;i++){
  memcpy(nodes[i].name,names[i],strlen(names[i])+1);nodes[i].parent=i==0||i==10?-1:i==11?10:0;
  nodes[i].transform_inputs[0][3]=1.0f;nodes[i].transform_inputs[1][3]=1.0f;
 }
 nodes[1].transform_inputs[0][2]=10.0f;scene->ready=1;
 if(!ssx3_menu_animation_owner_create(&animation,scene,identity))goto done;
 struct ssx3_menu_animation_node *node=ssx3_menu_animation_node_create(animation,2,5,identity);if(!node)goto done;
 node->channel[0].time=3.0f;node->event_active=7;node->event_new=2;
 struct ssx3_menu_animation_node saved=*node;
 player.load_prefix.animation.animation=animation;player.load_prefix.binding.board_root=10;player.load_prefix.binding.board_child=11;
 player.load_state=7;player.physics.constructed=1;player.physics.submode=13;player.orientation[3]=1.0f;
 player.motion.position[0]=100.0f;player.motion.position[3]=1.0f;player.velocity[0]=12.0f;player.reset.value_36c=0.75f;
 if(ssx3_player_rider_collision_open(&player.motion)||ssx3_player_rider_collision_setup(&player.motion,scene,1.0f))goto done;
 if(ssx3_player_rejoin_pose(&player,scene,&world)||scene->bone_transforms[0][0]!=100.0f||scene->bone_transforms[1][2]!=10.0f||
    scene->pose_snapshot->current[0][12]!=100.0f||!player.motion.rider->configured||player.motion.rider->root.center[0]!=100.0f||
    scene->physics_history.current.pose||scene->physics_history.previous.pose||memcmp(node,&saved,sizeof saved))goto done;
 held=ssx3_menu_scene_pose_borrow(scene);if(!held)goto done;
 struct ssx3_native_physics_stamp time={1,1,8,90,0};
 struct ssx3_menu_physics_history *history=&scene->physics_history;
 history->recovery_step=time.step;
 for(unsigned i=0;i<2;i++,time.step++){
  struct ssx3_menu_physics_pose record={0};
  if(ssx3_menu_scene_physics_prepare(scene,&time,&record))goto done;
  record.rider.valid=1;record.rider.position[0]=100.0f+i;
  ssx3_menu_scene_physics_commit(scene,&record);
  if(record.pose){ssx3_menu_physics_pose_release(&record);goto done;}
  const struct ssx3_menu_physics_pose *sample=ssx3_menu_physics_recovery_pose(history,7);
  if(!sample||sample->rider.position[0]!=100.0f||sample->time.step!=8||
     ssx3_menu_physics_recovery_pose(history,8)||ssx3_menu_physics_recovery_pose(history,5))goto done;
 }
 player.motion.position[0]=200.0f;
 if(ssx3_player_rejoin_pose(&player,scene,&world)||history->recovery_step||scene->bone_transforms[0][0]!=200.0f||held->current[0][12]!=100.0f||
    scene->physics_history.current.pose||scene->physics_history.previous.pose||player.velocity[0]!=12.0f||
    player.reset.value_36c!=0.75f||player.orientation[3]!=1.0f||memcmp(node,&saved,sizeof saved))goto done;
 float roots[2][8];memcpy(roots[0],identity,sizeof identity);memcpy(roots[1],identity,sizeof identity);
 roots[0][0]=roots[1][0]=900.0f;
 if(!ssx3_menu_scene_compose_pose(scene,(const float (*)[8])roots,&world))goto done;
 player.effect_owner_active=1;
 if(ssx3_player_rejoin_pose(&player,scene,&world)||scene->pose_snapshot->current[0][12]!=900.0f||
    player.motion.rider->root.center[0]!=900.0f||player.motion.position[0]!=200.0f||memcmp(node,&saved,sizeof saved))goto done;
 uint64_t cut=scene->physics_history.cut,generation=scene->matrix_generation;
 if(ssx3_player_rejoin_pose(&player,scene,NULL)!=EINVAL||scene->physics_history.cut!=cut||scene->matrix_generation!=generation)goto done;
 ssx3_player_rider_collision_close(&player.motion);
 if(ssx3_player_rejoin_pose(&player,scene,&world)!=ENODATA||scene->physics_history.cut!=cut||scene->matrix_generation!=generation)goto done;
 if(ssx3_player_rider_collision_open(&player.motion)||ssx3_player_rider_collision_setup(&player.motion,scene,1.0f)||
    ssx3_player_rejoin_pose(&player,scene,&world)||scene->pose_snapshot->current[0][12]!=900.0f)goto done;
 ok=1;
done:
 ssx3_player_rider_collision_close(&player.motion);ssx3_menu_animation_owner_destroy(&animation);
 if(scene){ssx3_menu_mesh_scene_close(scene);free(scene);}
 if(held&&held->current[0][12]!=100.0f)ok=0;
 ssx3_menu_scene_pose_release(&held);return ok;
}
static int packet_lifetime(void)
{
 struct ssx3_native_frame_packet_arena arena={0};
 struct ssx3_native_frame_packet *held=NULL,*local=NULL;
 struct ssx3_glyph_vertex vertices[3]={{.x=7}};
 uint16_t indices[3]={2,1,0};
 struct ssx3_vk_glyph_uniforms uniforms={.viewport_scale={3}};
 struct ssx3_vk_runtime_draw_request q={.vertex_layout=SSX3_VK_VERTEX_GLYPH,.vertices=vertices,.vertex_count=3,
  .indices=indices,.index_count=3,.glyph_uniforms=&uniforms};
 int ok=0;
 if(ssx3_native_frame_packet_create(&held,&q)||ssx3_native_frame_packet_create_arena(&arena,&local,&q))goto done;
 vertices[0].x=9;indices[0]=0;uniforms.viewport_scale[0]=5;
 for(unsigned i=0;i<2;i++){
  const struct ssx3_vk_runtime_draw_request *copy=ssx3_native_frame_packet_request(i?held:local);
  if(!copy||!copy->vertices||!copy->indices||!copy->glyph_uniforms||copy->glyph_uniforms->viewport_scale[0]!=3||
     copy->indices[0]!=2||((const struct ssx3_glyph_vertex *)copy->vertices)->x!=7||
     ((uintptr_t)copy->vertices&15u)||((uintptr_t)copy->glyph_uniforms&15u))goto done;
  if(!i){
   ssx3_native_frame_packet_destroy(&local);ssx3_native_frame_packet_arena_reset(&arena);
   q.indices=NULL;q.index_count=0;
   if(ssx3_native_frame_packet_create_arena(&arena,&local,&q)||ssx3_native_frame_packet_request(local)->indices)goto done;
  }
 }
 ok=1;
done:
 ssx3_native_frame_packet_destroy(&local);ssx3_native_frame_packet_arena_close(&arena);
 ssx3_native_frame_packet_destroy(&held);return ok;
}
static int overlay_lifetime(void)
{
 struct ssx3_renderer_owner *owner=calloc(1,sizeof *owner);
 struct ssx3_graphics *graphics=calloc(1,sizeof *graphics);
 struct ssx3_gameplay_overlay *overlay=NULL;
 struct ssx3_command_sort_context sort={0};
 struct ssx3_game_texture texture={0};
 struct ssx3_matrix_slot slots[2][32]={0};
 struct ssx3_glyph_vertex vertices[32]={{.x=13}};
 struct ssx3_glyph_command second={.base.ops=&ssx3_glyph_command_ops,.first_vertex=4};
 struct ssx3_glyph_command glyph={.base.ops=&ssx3_glyph_command_ops,.next=&second};
 struct ssx3_line_command line={.base.ops=&ssx3_line_command_ops,.first_vertex=8,.vertex_count=2};
 struct ssx3_render_state state={.texture_id={3,-1,-1,-1}};
 int ok=0;
 if(!owner||!graphics)goto done;
 struct ssx3_renderer *r=&owner->renderer;
 struct ssx3_command_banks *banks=&owner->commands;
 r->owner=owner;r->graphics=graphics;r->command_layer=SSX3_RENDER_LAYER_UI;
 graphics->default_width=640;graphics->default_height=480;
 r->matrix_banks[0]=slots[0];r->matrix_banks[1]=slots[1];
 r->mapped_quad_vertices=vertices;r->quad_vertices_used=10;r->textures.entry[3]=&texture;
 if(!ssx3_command_banks_init(banks,&sort))goto done;
 for(unsigned i=0;i<2;i++){
  struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,&state);
  if(!record||!ssx3_command_record_attach_live_textures(record,i?&line.base:&glyph.base))goto done;
 }
 if(ssx3_gameplay_overlay_capture(&overlay,r,banks,0,0,9)||texture.command_readers!=2||
    ssx3_gameplay_overlay_ready(overlay,r,8)!=EAGAIN)goto done;
 r->textures.entry[3]=NULL;
 if(ssx3_gameplay_overlay_ready(overlay,r,9)!=ESTALE)goto done;
 r->textures.entry[3]=&texture;r->frame_number=1;r->quad_vertices_used=1;
 vertices[0].x=0;glyph.next=NULL;
 if(ssx3_gameplay_overlay_ready(overlay,r,9)||ssx3_gameplay_overlay_submit(overlay,r,banks)!=ENOSPC||
    r->quad_vertices_used!=1||banks->bank[1].used||r->matrix_bank_enabled[1])goto done;
 slots[1][2].key.projection=slots[1][5].key.projection=-1;
 for(unsigned i=0;i<2;i++)if(ssx3_gameplay_overlay_submit(overlay,r,banks))goto done;
 ssx3_gameplay_overlay_release(&overlay);
 if(texture.command_readers||texture.queued_readers!=6||banks->bank[1].used!=4||r->quad_vertices_used!=22)goto done;
 if(vertices[2].x!=13||vertices[12].x!=13||r->matrix_bank_enabled[1]!=2||
    slots[1][2].key.projection!=0||slots[1][5].key.projection!=0||
    (ssx3_command_record_state(banks->bank[1].records)->sort_mode&31u)!=2)goto done;
 ssx3_command_bank_select(banks,1);ssx3_command_bank_sort(r,banks);
 if(r->native_error||!ssx3_command_bank_reset(banks,1))goto done;
 ok=1;
done:
 ssx3_gameplay_overlay_release(&overlay);
 if(owner&&!ssx3_command_banks_destroy(&owner->commands))ok=0;
 free(graphics);free(owner);return ok&&!texture.queued_readers&&!texture.command_readers;
}
static int overlay_indices(void)
{
 uint32_t index;
 for(uint32_t i=0;i<0x8000u-16;i++){
  uint32_t dest=i+(i&1u);
  if(ssx3_overlay_vertex_index(11,4,10,12,dest,0,&index)||index!=dest+1)return 0;
  if(ssx3_overlay_vertex_index(7,4,10,12,dest,1,&index)||index!=dest/2+2)return 0;
 }
 return ssx3_overlay_vertex_index(7,4,10,11,0,1,&index)==ERANGE&&
  ssx3_overlay_vertex_index(4,4,10,12,0,1,&index)==ERANGE&&
  ssx3_overlay_vertex_index(7,4,10,12,1,1,&index)==EINVAL&&
  ssx3_overlay_vertex_index(UINT32_MAX,4,0,8,0,1,&index)==ERANGE&&
  ssx3_overlay_vertex_index(0,4,0,8,0x7ff9,0,&index)==EINVAL;
}
static int snowfall_sampling(void)
{
 float base[4]={1,-1,3,1},original[4],a[4],b[4];
 const float first[4]={-2,2,3,0},second[4]={5,-5,0,0},crossing[4]={-6,6,1,0};
 float wind[4]={750,-500,-125,0};
 for(unsigned i=0;i<240;i++){
  wind[0]+=5.0f;wind[1]-=3.0f;wind[2]-=1.5f;
  ssx3_snowfall_wrap_origin(wind,2000.0f);
  float x=750.0f+5.0f*(i+1),y=-500.0f-3.0f*(i+1);
  if(fabsf(wind[0]-(x>1000.0f?x-2000.0f:x))>0.001f||fabsf(wind[1]-(y< -1000.0f?y+2000.0f:y))>0.001f||
     wind[2]!=-125.0f-1.5f*(i+1)||wind[3]!=1.0f)return 0;
 }
 memcpy(original,base,sizeof base);
 ssx3_snowfall_view_origin(base,first,8,a);
 if(a[0]!=3||a[1]!=-3||a[2]!=0||a[3]!=1)return 0;
 ssx3_snowfall_view_origin(base,second,8,b);
 if(b[0]!=-4||b[1]!=4||b[2]!=3||b[3]!=1)return 0;
 ssx3_snowfall_view_origin(base,crossing,8,b);
 if(!isfinite(b[0])||!isfinite(b[1])||b[0]==7||b[1]==-7||b[2]!=2||b[3]!=1)return 0;
 ssx3_snowfall_view_origin(base,first,8,b);
 return !memcmp(a,b,sizeof a)&&!memcmp(base,original,sizeof base);
}
static int window_pacing(void)
{
 uint64_t slot,wake,before,after;
 if(ssx3_native_present_slot(0,&slot,&wake)!=EINVAL)return 0;
 const uint32_t rates[]={60,90,120,144,165,180,240,300,400};
 for(unsigned i=0;i<sizeof rates/sizeof rates[0];i++){
  uint32_t hz=rates[i];
  if(ssx3_native_fixed_clock_now(&before)||ssx3_native_present_slot(hz,&slot,&wake)||ssx3_native_fixed_clock_now(&after))return 0;
  if(slot<(__uint128_t)before*hz/1000000000u||slot>(__uint128_t)after*hz/1000000000u||
     !wake||(__uint128_t)(wake-1)*hz/1000000000u!=slot||(__uint128_t)wake*hz/1000000000u!=slot+1)return 0;
 }
 ssx3_host_frame_clock *clock=NULL;
 ssx3_frame_clock_prepared p={1,SSX3_FRAME_CLOCK_MONOTONIC_ABSOLUTE_V1,SSX3_FRAME_CLOCK_RATE,60,1};
 ssx3_frame_clock_state state={0};
 if(ssx3_host_frame_clock_create(&clock,&p).code||ssx3_host_frame_clock_pause(clock).code)return 0;
 p.rate_numerator=180;
 int ok=!ssx3_host_frame_clock_set_rate(clock,&p).code&&!ssx3_host_frame_clock_get_state(clock,&state).code&&
  state.paused&&state.prepared.rate_numerator==180&&!ssx3_host_frame_clock_resume(clock).code;
 ssx3_frame_clock_frame receipt={0};
 if(ok&&!ssx3_host_frame_clock_wait(clock,&receipt).code){
  p.rate_numerator=60;
  ok=ssx3_host_frame_clock_set_rate(clock,&p).code==SSX3_FRAME_CLOCK_BUSY;
  if(ssx3_host_frame_clock_acknowledge(clock,&receipt).code)ok=0;
  if(ssx3_host_frame_clock_set_rate(clock,&p).code||ssx3_host_frame_clock_get_state(clock,&state).code||
     state.paused||state.prepared.rate_numerator!=60||state.next_schedule_index!=1)ok=0;
 }else ok=0;
 return !ssx3_host_frame_clock_destroy(&clock).code&&ok;
}
static int frame_timing(void)
{
 const float basis[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},axis[3]={0,0,1};
 struct ssx3_patch_warp regular={.time_frequency_integer=10,.amplitude_primary=1,.amplitude_rotation=1,
  .rotation_frequency=2,.amplitude_secondary=1,.secondary_phase_frequency=3},sampled=regular;
 int32_t physical=0,source=0;
 for(int32_t i=0;i<4;i++)ssx3_renderer_frame_advance(&physical,&source,0);
 if(physical!=4||source!=4)return 0;
 for(int32_t row=0;row<120;row++){
  if(!ssx3_patch_warp_update(&regular,(uint32_t)(row+4),basis,axis)||
     !ssx3_patch_warp_update(&sampled,(uint32_t)source,basis,axis)||
     memcmp(regular.matrices,sampled.matrices,sizeof regular.matrices))return 0;
  ssx3_renderer_frame_advance(&physical,&source,0);
  for(int32_t extra=0;extra<2;extra++){
   ssx3_renderer_frame_advance(&physical,&source,1);
   if(source!=row+5||physical!=row*3+6+extra)return 0;
  }
 }
 ssx3_renderer_frame_advance(&physical,&source,0);
 if(physical!=365||source!=125)return 0;
 physical=source=INT32_MAX;
 ssx3_renderer_frame_advance(&physical,&source,1);
 if(physical!=INT32_MIN||source!=INT32_MAX)return 0;
 ssx3_renderer_frame_advance(&physical,&source,0);
 return physical==INT32_MIN+1&&source==INT32_MIN;
}
static int lens_timing(void)
{
 struct ssx3_vk_runtime_draw_request q={.logical_width=640,.logical_height=480,.viewport={0,0,640,480,0,1}};
 struct ssx3_game_query_slot slot={.samples=32,.samples_per_pixel=ssx3_native_occlusion_density(&q,1)};
 if(ssx3_native_occlusion_fraction(&slot,128)!=0.25f)return 0;
 q.viewport.width=3840;q.viewport.height=2160;q.projection_x_scale=0.75f;
 slot.samples_per_pixel=ssx3_native_occlusion_density(&q,4);
 slot.samples=32*81;
 if(ssx3_native_occlusion_fraction(&slot,128)!=0.25f)return 0;
 slot.samples=129*81;if(ssx3_native_occlusion_fraction(&slot,128)!=1.0f)return 0;
 slot.samples=0;if(ssx3_native_occlusion_fraction(&slot,128)!=0.0f)return 0;
 const unsigned rates[]={60,90,120,144,165,180,240,300,400};
 for(unsigned rate=0;rate<sizeof rates/sizeof rates[0];rate++){
  struct ssx3_lens_banks banks={.source={0,1}};
  unsigned updates=0,consumed=0,last=0;
  for(unsigned frame=0;frame<=rates[rate]*10;frame++){
   unsigned physical=frame&1u,repeat=frame*60/rates[rate]<updates;
   uint32_t cycle=UINT32_MAX-32u+frame;
   if(ssx3_lens_banks_select(&banks,physical,cycle,repeat))return 0;
   if(ssx3_lens_banks_select(&banks,physical,cycle,1)!=EBUSY)return 0;
   if(!repeat){
    if(ssx3_lens_banks_select(&banks,physical,cycle,0)||banks.selected!=(updates&1u))return 0;
    ++updates;
   }
   if(frame){
    unsigned bank=2;
    int e=ssx3_lens_banks_tail(&banks,physical^1u,&bank);
    if(last){if(e!=EAGAIN||bank!=2)return 0;}
    else if(e||bank!=(consumed++&1u))return 0;
   }
   last=repeat;
  }
  if(consumed!=600||updates!=601)return 0;
 }
 return 1;
}
static int maximum_terrain(void)
{
 struct ssx3_terrain_lod original,maximum;
 if(!ssx3_terrain_lod_init(&original,6000,SSX3_HOST_TERRAIN_ORIGINAL)||
    !ssx3_terrain_lod_init(&maximum,6000,SSX3_HOST_TERRAIN_MAXIMUM))return 0;
 float origin[4]={0,0,0,1};
 for(unsigned i=0;i<3;i++){
  float x=i==0?0.0f:i==1?6000.0f:40000.0f;
  float corners[12]={x,0,0,x,100,0,x+100,100,0,x+100,0,0};
  float original_fade,fade;
  uint32_t original_visual,original_geometry,visual,geometry;
  ssx3_terrain_lod_select(&original,corners,origin,&original_geometry,&original_visual,&original_fade);
  ssx3_terrain_lod_select(&maximum,corners,origin,&geometry,&visual,&fade);
  if(visual!=original_visual||visual!=original_geometry||fade!=original_fade||geometry!=0x08080808u||
     (!i&&geometry!=visual)||(i==2&&geometry==visual))return 0;
 }
 return 1;
}
static int sampled_views(void)
{
 const float basis[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
 float lo[4],hi[4],depths[3]={1,2,8};
 if(ssx3_grid_frustum_bounds(basis,basis,depths,lo,hi)||fabsf(lo[0]+8)>0.001f||fabsf(hi[1]-8)>0.001f||
    fabsf(lo[2])>0.001f||fabsf(hi[2]-8)>0.001f||lo[3]!=1||hi[3]!=1)return 0;
 float offset[16];memcpy(offset,basis,sizeof offset);offset[14]=-3;
 if(ssx3_grid_frustum_bounds(basis,offset,depths,lo,hi)||fabsf(lo[2]-6)>0.001f||fabsf(hi[2]-32)>0.001f)return 0;
 depths[1]=1;
 if(ssx3_grid_frustum_bounds(basis,offset,depths,lo,hi)||fabsf(lo[2]-3)>0.001f||fabsf(hi[2]-32)>0.001f)return 0;
 depths[2]=16;
 if(ssx3_grid_frustum_bounds(basis,basis,depths,lo,hi)||fabsf(hi[0]-16)>0.001f||
    fabsf(lo[1]+16)>0.001f||fabsf(hi[2]-16)>0.001f)return 0;
 struct ssx3_game_view_snapshot views={.count=2,.controller={2,2}};
 struct ssx3_game_view_history history={0};
 struct ssx3_game_view_presentation_time sample={0};
 for(unsigned i=0;i<2;i++){
  views.camera[i].orientation[3]=1;
  views.camera[i].projection[1]=1;views.camera[i].projection[2]=1000;
  views.viewport[i][0]=0.5f*i;
 }
 struct ssx3_game_view_snapshot end=views,blended;
 end.camera[1].position[0]=80;end.camera[0].orientation[3]=-1;
 if(ssx3_game_view_snapshot_blend(&views,&end,basis,0.25f,&blended)||blended.camera[1].position[0]!=20||
    fabsf(blended.camera[0].orientation[3])!=1.0f||views.camera[1].position[0]!=0)return 0;
 end.controller[1]++;
 if(ssx3_game_view_snapshot_blend(&views,&end,basis,0.5f,&blended)!=ESTALE)return 0;
 end=views;end.viewport[0][0]=0.1f;
 if(ssx3_game_view_snapshot_blend(&views,&end,basis,0.5f,&blended)!=ESTALE)return 0;
 end=views;end.camera[0].target_projection[0]=2;
 if(ssx3_game_view_snapshot_blend(&views,&end,basis,0.5f,&blended)!=ESTALE)return 0;
 if(ssx3_game_view_history_sample(&history,0,&sample)!=EAGAIN)return 0;
 {
  struct ssx3_game_view_history chase={0};
  struct ssx3_game_view_snapshot single=views;
  single.count=1;single.camera[0].position[0]=12;
  uint64_t at=1027777778;
  if(ssx3_game_view_history_publish_step(&chase,&single,89,90,basis)||
     ssx3_game_view_history_chase(&chase,at,92,&sample)!=EAGAIN||
     ssx3_game_view_history_publish_step(&chase,&single,90,90,basis)||
     ssx3_game_view_history_chase(&chase,1022222223,92,&sample)!=EAGAIN||
     ssx3_game_view_chase_time(&chase,at,92,90,0,0)!=at||
     ssx3_game_view_chase_time(&chase,at,92,240,0,1)!=1038888889||
     ssx3_game_view_history_chase(&chase,1038888889,92,&sample)||sample.step!=91||
     sample.source_ns!=1000000000||fabsf(sample.alpha-0.5f)>1e-6f||
     ssx3_game_view_chase_time(&chase,1033333333,92,240,0,1)!=1044444444||
     ssx3_game_view_chase_time(&chase,1033333334,92,240,0,1)!=1033333334||
     ssx3_game_view_chase_time(&chase,at,93,240,0,1)!=at||
     ssx3_game_view_chase_time(&chase,at,92,120,0,0)!=at+1388888||
     ssx3_game_view_chase_time(&chase,at,92,144,0,0)!=at+2083333||
     ssx3_game_view_chase_time(&chase,at,92,240,0,0)!=at+2083333||
     ssx3_game_view_chase_time(&chase,1033000000,92,144,0,0)!=1033333333||
     ssx3_game_view_chase_time(&chase,at,93,144,0,0)!=at||
     ssx3_game_view_chase_time(&chase,1024000000,92,144,1026000000,0)!=1031555555||
     ssx3_game_view_chase_time(&chase,1024000000,92,144,1023000000,0)!=1026083333||
     ssx3_game_view_chase_time(&chase,1024000000,92,144,1034000000,0)!=1026083333||
     ssx3_game_view_chase_time(&chase,1024000000,92,240,1024000000,0)!=1029555555||
     ssx3_game_view_chase_time(&chase,at,92,144,1029000000,0)!=1034555555||
     ssx3_game_view_history_chase(&chase,1034555555,92,&sample)||sample.step!=91||
     sample.source_ns!=1000000000||fabsf(sample.alpha-0.11f)>1e-6f||
     ssx3_game_view_history_chase(&chase,1034555555,93,&sample)!=EAGAIN||
     ssx3_game_view_chase_time(&chase,1039000000,92,144,1044000000,0)!=1044444444||
     ssx3_game_view_chase_time(&chase,UINT64_MAX,92,144,0,0)!=UINT64_MAX||
     ssx3_game_view_history_chase(&chase,at,90,&sample)!=EAGAIN||
     ssx3_game_view_history_chase(&chase,at,93,&sample)!=EAGAIN||
     ssx3_game_view_history_chase(&chase,1033333334,93,&sample)!=EAGAIN||
     ssx3_game_view_history_chase(&chase,at,92,&sample)||sample.step!=90||
     sample.source_ns!=1000000000||fabsf(sample.alpha-0.5f)>1e-6f)return 0;
  struct ssx3_game_view_chase_draw carried={.camera=single.camera[0],.step=90,.publication=100,.cut=1,
   .player=1,.scene=2,.alpha=0.75f,.position={10,20,30,1},.selection=61,.carried=1};
  struct ssx3_game_view_chase_draw published=carried;
  published.step=91;published.alpha=0;published.publication=101;published.carried=0;
  published.camera.position[0]+=44;published.position[0]+=4;
  struct ssx3_game_view_chase_draw joined=published;
  if(ssx3_game_view_chase_join(&carried,&joined,basis,published.position)||joined.remaining!=0.75f||
     joined.camera.position[0]!=carried.camera.position[0]+14)return 0;
  struct ssx3_game_view_chase_draw settled=published;
  settled.alpha=0.75f;
  if(ssx3_game_view_chase_join(&joined,&settled,basis,settled.position)||settled.remaining||
     memcmp(&published.camera,&settled.camera,sizeof settled.camera))return 0;
  published.cut++;
  if(ssx3_game_view_chase_join(&carried,&published,basis,published.position)||published.remaining||
     memcmp(&published.camera,&settled.camera,sizeof settled.camera))return 0;
  const float origin[4]={80,10,-6,1},shown[4]={84,8,-5,1};
  struct ssx3_menu_physics_pose air={.rider.position={80,10,-6,1}},
   contact={.rider.position={128,-14,52,1},.anchor={.position={88,6,-4,1},.valid=1,.submode=5,.rotation_exit=1}},
   ground={.rider.position={136,-16,48,1}};
  float target[4];
  ssx3_menu_physics_chase_position(&air,&air,&contact,0,origin,target);
  if(memcmp(target,origin,sizeof target))return 0;
  ssx3_menu_physics_chase_position(&air,&air,&contact,0.5f,(float[4]){104,-2,23,1},target);
  if(memcmp(target,shown,sizeof target))return 0;
  ssx3_menu_physics_chase_position(&air,&air,&contact,1,contact.rider.position,target);
  if(memcmp(target,contact.anchor.position,sizeof target))return 0;
  const float landed[4]={132,-15,50,1};
  ssx3_menu_physics_chase_position(&air,&contact,&ground,0.5f,landed,target);
  if(memcmp(target,(float[4]){92,5,-6,1},sizeof target))return 0;
  ssx3_menu_physics_chase_position(&contact,&contact,&ground,0.5f,landed,target);
  if(memcmp(target,landed,sizeof target))return 0;
  struct ssx3_native_game_camera moved=single.camera[0];
  moved.position[0]=16;moved.position[1]=-2;moved.position[2]=1;
  ssx3_native_game_camera_update_view(&moved,basis);
  if(ssx3_game_view_chase_move(&sample.views.camera[0],basis,origin,shown)||
     memcmp(&sample.views.camera[0],&moved,sizeof moved)||chase.frames[1].camera[0].position[0]!=12||
     ssx3_game_view_history_publish_step(&chase,&single,91,90,basis)||
     ssx3_game_view_history_chase(&chase,at,92,&sample)!=EAGAIN||
     ssx3_game_view_history_frame(&chase,at,0,92,0,0,&sample))return 0;
 }
 {
  struct ssx3_game_view_history resume={0};
  const uint64_t anchor=1000000000;
  if(ssx3_game_view_history_publish_step(&resume,&views,90,90,basis))return 0;
  if(ssx3_game_view_history_frame(&resume,1009000000,0,90,90,anchor,&sample)!=EAGAIN||
     ssx3_game_view_history_frame(&resume,1016666667,1,91,90,anchor,&sample)!=EAGAIN||
     ssx3_game_view_history_frame(&resume,1016666667,0,91,90,anchor+1,&sample)!=EAGAIN||
     ssx3_game_view_history_frame(&resume,1016666667,0,92,90,anchor,&sample)!=EAGAIN||
     ssx3_game_view_history_frame_rate(&resume,1016666667,0,60,61,60,anchor,&sample)!=EAGAIN)return 0;
  if(ssx3_game_view_history_frame(&resume,1016666667,0,91,90,anchor,&sample)||
     sample.source_ns!=anchor||sample.step!=90||fabsf(sample.alpha-0.5f)>1e-6f||
     sample.views.count!=2||sample.views.camera[1].position[0]!=0)return 0;
  struct ssx3_game_view_history later_camera=resume;
  end=views;end.camera[1].position[0]=80;
  if(ssx3_game_view_history_publish_step(&resume,&end,91,90,basis)||
     ssx3_game_view_history_frame(&resume,1016666667,1,91,90,anchor,&sample)||
     sample.step!=90||fabsf(sample.alpha-0.5f)>1e-6f||fabsf(sample.views.camera[1].position[0]-40)>1e-4f||
     ssx3_game_view_history_frame(&resume,1027777778,0,92,90,anchor,&sample)||
     sample.step!=90||fabsf(sample.alpha-5.0f/6)>1e-6f||fabsf(sample.views.camera[1].position[0]-200.0f/3)>1e-4f||
     ssx3_game_view_history_frame(&resume,1033333334,0,93,90,anchor,&sample)||
     sample.step!=91||sample.alpha>1e-6f||sample.source_ns!=1011111112)return 0;
  if(ssx3_game_view_history_publish_step(&later_camera,&end,92,90,basis)||
     ssx3_game_view_history_frame(&later_camera,1016666667,0,91,90,anchor,&sample)!=EAGAIN||
     ssx3_game_view_history_frame(&later_camera,1027777778,1,92,90,anchor,&sample)||
     sample.step!=90||sample.source_ns!=anchor||fabsf(sample.alpha-5.0f/6)>1e-6f||
     fabsf(sample.views.camera[1].position[0]-100.0f/3)>1e-4f)return 0;
  for(unsigned lag=0;lag<=1;lag++){
   struct ssx3_game_view_history countdown={0};
   if(ssx3_game_view_history_publish_step(&countdown,&views,270-lag,90,basis)||
      ssx3_game_view_history_publish_step(&countdown,&end,271,90,basis))return 0;
   uint64_t camera_ns=countdown.elapsed[0];
   for(unsigned n=1;n<=3;n++){
    uint64_t elapsed=((270u+n)*UINT64_C(1000000000)+89)/90;
    if(ssx3_game_view_history_frame(&countdown,elapsed,n!=2,270+n,270,camera_ns,&sample)||
       sample.step!=270+n/3||fabsf(sample.alpha-(n%3)/3.0f)>1e-6f||
       fabsf(sample.views.camera[1].position[0]-80*(lag+n/3.0f)/(1+lag))>1e-4f)return 0;
   }
  }
  end.controller[1]++;
  if(ssx3_game_view_history_publish_step(&resume,&end,92,90,basis)||resume.count!=1||
     ssx3_game_view_history_frame(&resume,1027777778,0,92,90,anchor,&sample)!=EAGAIN)return 0;
 }
 unsigned earlier=0,later=0;
 for(uint64_t frame=0;frame<=1800;frame++){
  uint64_t now=(frame*1000000000+179)/180;
  if(!(frame%3)){
   for(unsigned i=0;i<2;i++){
    struct ssx3_native_game_camera *c=&views.camera[i];
    c->position[0]=(float)(frame+10*i);c->projection[0]=1.0f+(float)frame*0.0001f;
    c->orientation[3]=-c->orientation[3];ssx3_native_game_camera_update_view(c,basis);
   }
   if(ssx3_game_view_history_publish(&history,&views,now,basis))return 0;
  }
  if(frame<8)continue;
  if(ssx3_game_view_history_frame(&history,now,frame%3==0,frame/2,1,16666667,&sample))return 0;
  if(sample.source_ns!=(((frame-4)/3)*1000000000+59)/60)return 0;
  if(sample.step!=(frame-4)/2||fabsf(sample.alpha-((frame-4)%2)*0.5f)>0.000001f)return 0;
  if(frame/2-sample.step==2)++earlier;else if(frame/2-sample.step==1)++later;else return 0;
  for(unsigned i=0;i<2;i++){
   struct ssx3_native_game_camera *c=&sample.views.camera[i];
   if(fabsf(c->position[0]-(float)(frame-4+10*i))>0.0002f||fabsf(c->orientation[3])!=1.0f||
      fabsf(c->projection[0]-(1.0f+(float)(frame-4)*0.0001f))>0.000001f||!isfinite(c->view[12]))return 0;
  }
 }
 if(!earlier||later||history.count!=3||ssx3_game_view_history_publish(&history,&views,1,basis)!=ERANGE)return 0;
 if(ssx3_game_view_history_sample(&history,UINT64_MAX,&sample)!=EAGAIN)return 0;
 if(ssx3_game_view_history_frame(&history,10022222223ULL,0,901,0,0,&sample)||
    sample.step!=900||sample.alpha!=0||sample.source_ns!=10000000000ULL)return 0;
 if(ssx3_game_view_history_frame(&history,10033333334ULL,0,902,0,0,&sample)!=EAGAIN)return 0;
 {
  struct ssx3_game_view_history pending=history;
  struct ssx3_game_view_snapshot next=views;
  uint64_t elapsed=10027777778ULL;
  if(ssx3_game_view_history_frame(&pending,elapsed,0,902,0,0,&sample)!=EAGAIN)return 0;
  for(unsigned i=0;i<2;i++){
   next.camera[i].position[0]+=4;
   ssx3_native_game_camera_update_view(&next.camera[i],basis);
  }
  if(ssx3_game_view_history_publish_step(&pending,&next,902,90,basis)||
     ssx3_game_view_history_frame(&pending,elapsed,1,902,0,0,&sample)||
     sample.step!=900||fabsf(sample.alpha-0.5f)>1e-6f||
     fabsf(sample.views.camera[1].position[0]-1811)>0.0002f)return 0;
  if(ssx3_game_view_history_frame(&pending,10036111111ULL,0,902,0,0,&sample)||
     sample.step!=901||fabsf(sample.alpha-0.25f)>1e-6f||
     fabsf(sample.views.camera[1].position[0]-1812.5f)>0.0002f)return 0;
 }
 if(ssx3_game_view_history_frame(&history,10022222223ULL,1,901,0,0,&sample)||
    sample.step!=900||sample.alpha!=0||sample.source_ns!=10000000000ULL||sample.views.camera[1].position[0]!=1810)return 0;
 if(ssx3_game_view_history_frame(&history,10000000000ULL,1,900,899,0,&sample)||sample.step!=899||
    ssx3_game_view_history_frame(&history,10000000000ULL,1,900,0,10000000000ULL,&sample)!=EAGAIN)return 0;
 views.controller[1]=3;
 if(ssx3_game_view_history_publish(&history,&views,10000000000ULL,basis)||history.count!=1)return 0;
 if(ssx3_game_view_history_publish(&history,&views,10000000000ULL,basis)||history.count!=1)return 0;
 if(ssx3_game_view_history_publish(&history,&views,10016666667ULL,basis)||history.count!=2)return 0;
 views.viewport[0][0]=0.5f;
 return !ssx3_game_view_history_publish(&history,&views,10033333334ULL,basis)&&history.count==1;
}
static int coupled_views(void)
{
 const uint32_t rates[]={60,90,120,144,165,180,240,300,400};
 const uint64_t second=1000000000;
 const float basis[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
 for(uint32_t physics=60;physics<=90;physics+=30)for(unsigned r=0;r<sizeof rates/sizeof *rates;r++){
  uint32_t rate=rates[r];uint64_t row=0;
  struct ssx3_game_view_history history={0};
  struct ssx3_game_view_snapshot views={.count=1};
  views.camera[0].orientation[3]=1;views.camera[0].projection[1]=1;views.camera[0].projection[2]=1000;
  double prior=0;
  for(uint64_t slot=0;slot<=rate*10;slot++){
   uint64_t now=(slot*second+rate-1)/rate;
   int source=0;
   while((row*second+59)/60<=now){
    uint64_t step=row*physics/60;
    views.camera[0].position[0]=(float)step-5;
    ssx3_native_game_camera_update_view(&views.camera[0],basis);
    if(ssx3_game_view_history_publish_step(&history,&views,step,physics,basis))return 0;
    ++row;source=1;
   }
   if(now<100000000)continue;
   uint64_t completed=now*physics/second;
   struct ssx3_game_view_presentation_time sample;
   if(ssx3_game_view_history_frame_rate(&history,now,source,physics,completed,0,0,&sample))return 0;
   double position=(double)sample.step+sample.alpha;
   if((prior&&fabs(position-prior-(double)physics/rate)>0.00001)||
      fabs(position-sample.views.camera[0].position[0]-5)>0.0001)return 0;
   prior=position;
  }
 }
 return 1;
}
static int sampled_view_rates(void)
{
 const uint32_t rates[]={90,120,144,165,180,240,300,400};
 const uint64_t second=1000000000;
 const float basis[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
 for(uint32_t physics=60;physics<=90;physics+=30)for(unsigned r=0;r<sizeof rates/sizeof *rates;r++){
  uint32_t rate=rates[r];uint64_t row=0;
  struct ssx3_game_view_history history={0};
  struct ssx3_game_view_snapshot views={.count=1};
  views.camera[0].orientation[3]=1;views.camera[0].projection[1]=1;views.camera[0].projection[2]=1000;
  for(uint64_t slot=0;slot<=rate*10;slot++){
   uint64_t now=(slot*second+rate-1)/rate;
   while((row*second+59)/60<=now){
    uint64_t stamp=(row*second+59)/60;
    views.camera[0].position[0]=(float)((double)stamp/second);
    ssx3_native_game_camera_update_view(&views.camera[0],basis);
    if(ssx3_game_view_history_publish(&history,&views,stamp,basis))return 0;
    ++row;
   }
   if(now<100000000)continue;
   uint64_t completed=(__uint128_t)now*physics/second;
   struct ssx3_game_view_presentation_time sample;
   if(ssx3_game_view_history_frame_rate(&history,now,0,physics,completed,0,0,&sample))return 0;
   uint64_t delay=physics==90?2:1;
   __uint128_t time=(__uint128_t)now*physics-delay*second;
   uint64_t period=second;
   if(sample.step!=(uint64_t)(time/period)||
      fabsf(sample.alpha-(float)((double)(time%period)/(double)period))>0.000001f||
      fabsf(sample.views.camera[0].position[0]-(float)((double)now/second-(double)delay/physics))>0.00001f)return 0;
  }
 }
 return 1;
}
static int particle_selector_changes(void)
{
 struct ssx3_player player={0};
 struct ssx3_menu_particle_collection list={.player=&player};
 struct ssx3_player_effects_process tuning={0};
 struct ssx3_effect_assets assets={0};
 struct ssx3_renderer *renderer=calloc(1,sizeof *renderer);if(!renderer)return 0;
 renderer->effect_assets=&assets;
 float tracks[2][4]={{0}};
 struct ssx3_menu_particle_effect base={0},track={.first_track=tracks,.second_track=tracks+1,
  .active_entries=1,.track_count=1,.track_capacity=1,.enabled=1,.texture_selector_base=12};
 struct ssx3_game_derived_particle spark={.base=&track,.extra_track=tracks};
 struct ssx3_player_anger_view anger[2]={0};anger[1].intensity=1.0f;
 player.physics.effects.anger.views=anger;player.physics.effects.glow.active=1;
 player.attached_effects.collection=&list;list.effect[0]=&track;
 player.physics.effects.spark.emitter=&spark;
 for(unsigned i=0;i<10;i++)player.physics.effects.spray.emitter[i].base=&base;
 player.physics.effects.spray.emitter[9]=spark;list.effect[9]=&track;
 struct ssx3_player_particle_sample *sample=NULL;
 struct ssx3_particle_readers readers={0};
 int ok=0;
 if(ssx3_player_particle_capture(&player,&tuning,renderer,&sample))goto done;
 const unsigned slots[]={12,23,24};
 for(unsigned i=0;i<3;i++){
  assets.selectors[slots[i]]=1;
  if(ssx3_player_particle_acquire(&readers,sample,renderer)!=ESTALE||readers.sample||readers.count)goto done;
  assets.selectors[slots[i]]=0;
 }
 ok=1;
done:
 ssx3_player_particle_drop(&readers);ssx3_player_particle_release(&sample);free(renderer);return ok;
}
static int particle_sampling(void)
{
 float first[65][4],second[65][4],color[65][4];
 for(unsigned i=0;i<65;i++)for(unsigned j=0;j<4;j++){
  first[i][j]=4*i+j;second[i][j]=first[i][j]+300;color[i][j]=second[i][j]+300;
 }
 float copy[130][4];
 if(ssx3_particle_tracks_copy(copy,130,first,second,NULL,64,65)!=EINVAL||
    ssx3_particle_tracks_copy(copy,130,first,second,color,65,0)!=EINVAL||
    ssx3_particle_tracks_copy(copy,128,first,second,color,65,43)!=ENOSPC)return 0;
 if(ssx3_particle_tracks_copy(copy,130,first,second,NULL,65,65))return 0;
 int ok=!memcmp(copy,first,sizeof first)&&!memcmp(copy+65,second,sizeof second);
 if(!ok||ssx3_particle_tracks_copy(copy,129,first,second,color,65,43))return 0;
 first[42][3]=second[42][3]=color[42][3]=0;
 ok=copy[0][0]==0&&copy[42][3]==171&&copy[85][3]==471&&copy[128][3]==771;
 return ok&&particle_selector_changes();
}
static int ribbon_sampling(void)
{
 const float hips[4]={10,0,0,1},side[4]={1,0,0,0};
 struct ssx3_player_air_vertex_pair air_ring[25]={0};
 struct ssx3_player_air_streamer air={.trail=air_ring,.count=25,.limit=25,.phase=0.5f};
 struct ssx3_player_air_tuning at={.shade=1};
 struct ssx3_air_sample as;
 air_ring[24].first[0]=2;air_ring[1].second[0]=6;
 if(ssx3_air_sample_capture(&air,&at,0,hips,side,&as)||as.count!=50||!as.textured||
    as.strips[0][2].position[0]!=1.5f||as.strips[1][49].position[0]!=20.5f||as.strips[0][0].v!=0)return 0;
 air_ring[24].first[0]=4;
 if(as.strips[0][2].position[0]!=1.5f||ssx3_air_sample_capture(&air,&at,1,hips,side,&as)||
    as.textured||as.strips[0][2].position[0]!=-7.75f||as.strips[0][0].v!=0.5f)return 0;
 air.cursor=25;
 if(ssx3_air_sample_capture(&air,&at,1,hips,side,&as)!=ENODATA||as.count)return 0;
 air.count=1;
 if(ssx3_air_sample_capture(&air,&at,1,NULL,NULL,&as)||as.count)return 0;
 struct ssx3_player_speed_boost_pair ring[20]={0};
 struct ssx3_player_speed_boost b={.length=4,.opacity=1,.width=2,.total_distance=4,.ribbon=ring,
  .ribbon_count=20,.edge_cursor=29,.edge_count=30};
 struct ssx3_player_speed_boost_tuning bt={.ribbon_draw=1};
 struct ssx3_boost_sample bs;
 memset(b.ribbon_written,1,sizeof b.ribbon_written);
 b.ribbon_written[1]=0;
 if(ssx3_boost_sample_capture(&b,&bt,hips,side,&bs)!=ENODATA||bs.count||bs.edges)return 0;
 b.ribbon_written[1]=1;ring[19].first[0]=3;ring[1].second[0]=12;
 b.edges[0].distance=1;b.edges[29].first[0]=15;b.edges[28].second[0]=17;
 if(ssx3_boost_sample_capture(&b,&bt,hips,side,&bs)||bs.count!=40||bs.edges!=60||
    bs.strips[0][2].position[0]!=9||bs.strips[1][39].position[0]!=20||
    bs.edge[0].position[0]!=15||bs.edge[59].position[0]!=17||bs.edge[0].v!=0.25f)return 0;
 struct ssx3_ribbon_history_entry row={0};
 struct ssx3_player_air_planes planes={.count=2,.cursor=2};
 planes.endpoints[0][0]=3;
 air.cursor=0;air.count=25;
 b.ribbon_written[1]=0;
 if(ssx3_ribbon_history_capture(&row,&air,&b,&planes,&at,&bt,1)!=ENODATA)return 0;
 b.ribbon_written[1]=1;
 if(ssx3_ribbon_history_capture(&row,&air,&b,&planes,&at,&bt,1))return 0;
 ring[19].first[0]=0;b.edges[29].first[0]=0;b.ribbon_count=1;
 air_ring[24].first[0]=0;planes.endpoints[0][0]=0;
 if(row.planes.endpoints[0][0]!=3||row.air.trail!=row.trail||row.boost.ribbon!=row.ribbon||
    ssx3_air_sample_capture(&row.air,&row.air_tuning,row.intensity,hips,side,&as)||as.strips[0][2].position[0]!=-7.75f||
    ssx3_boost_sample_capture(&row.boost,&row.boost_tuning,hips,side,&bs)||bs.count!=40)return 0;
 if(bs.strips[0][2].position[0]!=9||bs.edge[0].position[0]!=15||
    ssx3_boost_sample_capture(&b,&bt,hips,side,&bs)||bs.count||bs.edges!=60)return 0;
 b.length=2;
 return !ssx3_boost_sample_capture(&b,&bt,NULL,NULL,&bs)&&!bs.count&&!bs.edges;
}
static int board_sampling(void)
{
 struct ssx3_trail_sample trail={0};
 int16_t seams[48];for(unsigned i=0;i<48;i++)seams[i]=(int16_t)i;
 trail.colors[0][3]=0xff123456u;trail.colors[0][4]=0xffabcdefu;
 if(ssx3_trail_sample_geometry(&trail,2,64,seams,2,0)||trail.index.strip_count!=124||
    trail.index.wide_count!=854||trail.index.seam_count!=294||trail.index.strip!=trail.strip||
    trail.strip[0]!=5||trail.wide[0]!=133||trail.seams[288]!=5)return 0;
 for(unsigned i=0;i<6;i++)if(trail.colors[i][3]!=trail.colors[0][3]||
    (trail.colors[i][3]&0xffffffu)!=0x123456u||trail.colors[i][4]!=0xffabcdefu)return 0;
 if(ssx3_trail_sample_geometry(&trail,2,64,seams,2,64)||trail.index.wide_count)return 0;
 seams[47]=64;if(ssx3_trail_sample_geometry(&trail,2,64,seams,2,0)!=ERANGE)return 0;
 struct ssx3_particle_noise noise;ssx3_particle_noise_initialize(&noise);
 struct ssx3_player_board_wake wake={0};
 const float zero[4]={0},direction[4]={1,0,0,0},color[4]={1,1,1,1};
 for(int player=-1;player<=0;player++){
  struct ssx3_wake_sample sample={0};
  if(ssx3_player_board_wake_open(&wake,player,1.0f,zero))goto fail;
  int capacity=player<0?20:30;
  for(int i=0;i<=capacity;i++){
   const float point[4]={(float)i,2,3,1};
   if(ssx3_player_board_wake_advance(&wake,0.5f,0.2f,color)||
      ssx3_player_board_wake_emit(&wake,&noise,0.1f,point,zero,zero,direction,point,1.0f))goto fail;
  }
  if(ssx3_wake_sample_capture(&wake,0,56,&sample)||sample.used!=capacity||sample.cursor!=capacity-1||
     sample.tracks!=(player<0?4:5)||sample.selector!=56||sample.age!=0.0f)goto fail;
  for(int i=0;i<sample.tracks;i++)if(memcmp(sample.strips[i],wake.strips[i],(size_t)capacity*sizeof wake.strips[i][0]))goto fail;
  ssx3_player_board_wake_close(&wake);
  if(sample.strips[0][capacity-1].position[0]!=(float)capacity-5||sample.strips[0][0].position[0]!=(float)capacity-6)return 0;
 }
 return 1;
fail:
 ssx3_player_board_wake_close(&wake);return 0;
}
static int rider_sampling(void)
{
 struct ssx3_rider_pose a={.valid=1,.orientation={0,0,0,1},.up={0,0,1},.position={2,0,0,1},
  .minimum={-2,-1,-4},.maximum={6,1,4},.center={2,0,0,4}};
 struct ssx3_rider_pose b=a,sample={0};
 b.position[0]=10;b.minimum[0]=6;b.maximum[0]=14;b.center[0]=10;b.orientation[3]=-1;
 if(ssx3_rider_pose_sample(&a,&b,0,&sample)||memcmp(sample.position,a.position,sizeof a.position))return 0;
 if(ssx3_rider_pose_sample(&a,&b,1,&sample)||sample.orientation[3]!=-1)return 0;
 if(ssx3_rider_pose_sample(&a,&b,0.5f,&sample)||sample.position[0]!=6||sample.minimum[0]!=2||
    sample.maximum[0]!=10||sample.center[0]!=6||sample.center[3]!=4||sample.up[2]!=1)return 0;
 b.override=1;if(ssx3_rider_pose_sample(&a,&b,0.5f,&sample)!=EAGAIN)return 0;
 a.override=1;a.board_min[0]=1;b.board_min[0]=5;
 if(ssx3_rider_pose_sample(&a,&b,0.5f,&sample)||sample.board_min[0]!=3)return 0;
 b.valid=0;if(ssx3_rider_pose_sample(&a,&b,0.5f,&sample)!=EAGAIN)return 0;
 if(ssx3_rider_pose_sample(&a,&b,NAN,&sample)!=EINVAL)return 0;
 float matrices[6][16]={{0}};
 for(unsigned i=0;i<6;i++){
  matrices[i][12]=(float)i*2;matrices[i][13]=(float)(i%3);matrices[i][14]=3;matrices[i][15]=1;
 }
 struct ssx3_player_shadow shadow={.width=128,.height=128,.bone_indices={0,1,2,3,4,5}};
 if(ssx3_player_shadow_prepare_pose(&shadow,matrices,6,1,3,sample.up,0.25f)||!shadow.draw_prepared||
    shadow.draw_origin[0]!=4||shadow.draw_origin[1]!=0.5f||shadow.draw_origin[2]!=3||
    shadow.draw_viewport[0]!=64||shadow.draw_viewport[1]!=64)return 0;
 for(unsigned i=0;i<16;i++)if(!isfinite(shadow.draw_capture[i])||!isfinite(shadow.draw_texture[i])||
    !isfinite(shadow.draw_projection[i]))return 0;
 float receiver[3]={4,0.5f,0};
 if(ssx3_native_box_visibility(receiver,receiver,shadow.draw_projection)==1)return 0;
 receiver[2]=-8900;
 if(ssx3_native_box_visibility(receiver,receiver,shadow.draw_projection)==1)return 0;
 receiver[0]=1000;
 if(ssx3_native_box_visibility(receiver,receiver,shadow.draw_projection)!=1)return 0;
 receiver[0]=4;receiver[2]=-9100;
 if(ssx3_native_box_visibility(receiver,receiver,shadow.draw_projection)!=1)return 0;
 receiver[2]=4;
 if(ssx3_native_box_visibility(receiver,receiver,shadow.draw_projection)!=1)return 0;
 shadow.bone_indices[5]=6;
 if(ssx3_player_shadow_prepare_pose(&shadow,matrices,6,1,3,sample.up,0.25f)!=ENODATA||shadow.draw_prepared)return 0;
 if(ssx3_player_shadow_prepare_pose(&shadow,matrices,6,-1,3,sample.up,0.25f)!=EINVAL||shadow.draw_prepared)return 0;
 shadow.bone_indices[5]=5;
 return !ssx3_player_shadow_prepare_pose(&shadow,matrices,6,1,3,sample.up,0.25f)&&shadow.draw_prepared;
}
static int wide_hud(void)
{
 struct ssx3_hud_layout rows[80];
 ssx3_hud_layout_wide(rows,1,ssx3_widescreen_margin(640,480));
 if(memcmp(rows,ssx3_hud_layouts(1),sizeof rows))return 0;
 const uint32_t widths[]={1920,2560,3840};
 for(unsigned i=0;i<3;i++){
  float margin=ssx3_widescreen_margin(widths[i],1080)*720.0f/640.0f;
  int edge=(int)(margin+0.5f)+40;
  ssx3_hud_layout_wide(rows,1,margin);
  if(rows[23].position[0]!=20-edge||rows[23].position[1]!=-20||
     rows[17].position[0]!=620+edge||rows[17].position[1]!=-20||
     rows[60].position[1]!=500||rows[52].position[0]!=60-edge||
     rows[4].position[0]!=582+edge||rows[4].position[1]!=392||
     memcmp(rows+26,ssx3_hud_layouts(1)+26,sizeof *rows))return 0;
  ssx3_hud_layout_wide(rows,2,margin);
  for(unsigned j=0;j<80;j++)if(rows[j].position[1]!=ssx3_hud_layouts(2)[j].position[1])return 0;
 }
 return 1;
}
struct loading_probe {struct ssx3_ui_object object;float observed;int fail;};
static void loading_position(struct ssx3_ui_object *o,struct ssx3_renderer *r,struct ssx3_command_banks *b,float x,float y)
{
 (void)b;(void)y;
 struct loading_probe *probe=(void *)o;
 probe->observed=o->position[0]+x;
 if(probe->fail)r->native_error=EIO;
}
static int loading_layout(void)
{
 struct ssx3_graphics *g=calloc(1,sizeof *g);
 struct ssx3_renderer *r=calloc(1,sizeof *r);
 int ok=0;if(!g||!r)goto done;
 struct ssx3_camera_state camera={.vector={0,0,659.2f,480}};
 r->graphics=g;r->camera=&camera;
 const struct ssx3_ui_node_ops ops={.draw=loading_position};
 struct ssx3_ui_object bg={.identifier=0x687};
 struct loading_probe nodes[5]={0};
 struct ssx3_ui_object *objects[5];
 const uint32_t id[]={0x07ac4687,0x08f97494,0x25,0x0efd5af4,0x11};
 const float initial[]={1,335,550,476,180};
 for(unsigned i=0;i<5;i++){
  objects[i]=&nodes[i].object;
  *objects[i]=(struct ssx3_ui_object){.identifier=id[i],.flags=0x40,.node_ops=&ops,.position={initial[i]}};
  if(i)objects[i-1]->next=objects[i];
 }
 objects[0]->parent=&bg;
 struct ssx3_ui_screen screen={.root={.flags=0x40},.first=objects[0],.graph={.objects=objects,.count=5}};
 struct ssx3_ui_context context={.first_screen=&screen};
 const unsigned widths[]={960,1152,1280};
 const float margin[]={0,64,320.0f/3};
 for(unsigned j=0;j<3;j++){
  g->default_width=widths[j];g->default_height=720;
  ssx3_native_loading_draw_screens(&context,r,NULL);
  for(unsigned i=0;i<5;i++){
   float expected=initial[i]+(i==0?(j?-1:0):i==4?0:margin[j]*1.03f);
   if(fabsf(nodes[i].observed-expected)>0.001f||objects[i]->position[0]!=initial[i])goto done;
  }
 }
 nodes[1].fail=1;
 ssx3_native_loading_draw_screens(&context,r,NULL);
 if(r->native_error!=EIO)goto done;
 for(unsigned i=0;i<5;i++)if(objects[i]->position[0]!=initial[i])goto done;
 ok=1;
done:
 free(r);free(g);return ok;
}
static int replay_trigger_views(struct ssx3_render_world *w,struct ssx3_game_view_process *p,struct ssx3_player *rider)
{
 static const int32_t selections[][2]={{32,32},{4,7},{13,13},{18,18}};
 struct ssx3_native_gameplay_state *game=calloc(1,sizeof *game);
 struct ssx3_player_manager *players=calloc(1,sizeof *players);
 struct ssx3_game_view_chase_controller controller={0};
 struct ssx3_native_game_view_layout views={.controllers={&controller},.camera_count=1};
 struct ssx3_game_view view={.game=game};struct ssx3_game_splash_views splash={0};
 struct ssx3_game_view_replay_operation op={0};
 int ok=0,finished=0;
 if(!game||!players)goto done;
 game->views=&views;game->players=players;views.owned_views[0]=&view;
 if(ssx3_game_view_chase_construct(&view.chase,rider,p,w,w->normalization_refinement,w->normalization_half)||
    ssx3_game_view_controller_construct(&controller,&view.chase,&view,&splash,0))goto done;
 for(size_t i=0;i<sizeof selections/sizeof selections[0];i++){
  struct ssx3_course_trigger_event event={.selection=selections[i][0]};
  players->tick+=4;
  if(ssx3_game_view_controller_replay_override(&op,&controller,94,players->tick,&finished)||!finished||
     ssx3_course_trigger_event_dispatch(&event,rider,game)||controller.last_added!=94||
     controller.requested!=selections[i][1]||controller.algorithms->count!=1||
     ssx3_game_view_controller_replay_override(&op,&controller,93,players->tick+1,&finished)||!finished||
     controller.last_added!=selections[i][1]||ssx3_game_view_algorithms_frame(controller.algorithms,players->tick+2))goto done;
  event.selection=42;
  if(ssx3_course_trigger_event_dispatch(&event,rider,game)||controller.last_added!=p->preferred_camera[0]||
     controller.algorithms->count!=1||controller.pending_algorithm||controller.replay_busy)goto done;
 }
 struct ssx3_game_view_algorithm_node retiring={0};unsigned stage=0;
 view.constructed=1;view.controller=&controller;view.selected_controller=2;
 game->schedule.cameras.count=2;
 controller.algorithms->retiring=&retiring;
 int refused=ssx3_game_view_reset_active(&view,1,&stage)==EBUSY&&!stage&&
  ssx3_game_view_reset_player(&view,rider,1)==EBUSY&&
  ssx3_game_view_retarget(&view,rider,1,&stage)==EBUSY&&!stage&&
  ssx3_game_view_controller_reset(&controller,1)==EBUSY;
 controller.algorithms->retiring=NULL;
 if(!refused||game->schedule.cameras.count!=2)goto done;
 struct ssx3_player other={.selection_index=1,.local_human_index=-1};
 if(ssx3_game_view_reset_player(&view,&other,players->tick)||game->schedule.cameras.count!=2)goto done;
 struct ssx3_game_view_algorithm *active=controller.algorithms->first->algorithm;
 if(!ssx3_game_view_chases_rider(&view,rider)||ssx3_game_view_chases_rider(&view,&other)||
    ssx3_game_view_algorithm_retarget(active,rider,&other)||ssx3_game_view_follows_other_rider(&view,&other)||
    ssx3_game_view_chases_rider(&view,rider)||
    ssx3_game_view_algorithm_retarget(active,&other,rider)||!ssx3_game_view_follows_other_rider(&view,&other))goto done;
 game->replay_restore_active=1;
 if(ssx3_game_view_chases_rider(&view,rider)||ssx3_game_view_reset_player(&view,&other,players->tick)||game->schedule.cameras.count)goto done;
 game->replay_restore_active=0;game->schedule.cameras.count=2;
 if(ssx3_game_view_reset_player(&view,rider,players->tick)||game->schedule.cameras.count)goto done;
 game->schedule.cameras.count=2;
 if(ssx3_game_view_select_controller(&view,3)||game->schedule.cameras.count)goto done;
 ok=1;
done:
 if(op.stage)ssx3_game_view_controller_replay_abort(&op,&finished);
 if(ssx3_game_view_controller_close(&controller)||ssx3_game_view_chase_close(&view.chase)||rider->camera_borrowers)ok=0;
 free(players);free(game);return ok;
}
static int replay_camera_motion(struct ssx3_render_world *w,struct ssx3_game_view_process *process)
{
 static const int32_t ids[]={7,9,10,13,18,19,20,21,22,23,24,25,32,33,34,35,36,37,38,39,40,41};
 struct ssx3_player rider={0},second={0};
 float head[1][8]={{10,20,120,1,0,0,0,1}};
 struct ssx3_menu_mesh_scene scene={.pose_count=1,.bone_transforms=head};
 rider.scene_load.scene=&scene;rider.transform[5]=1.0f;rider.velocity[1]=600.0f;
 if(!replay_trigger_views(w,process,&rider))return 0;
 second.scene_load.scene=&scene;second.transform[5]=1.0f;second.velocity[1]=500.0f;second.selection_index=1;
 struct ssx3_game_view_algorithm_list list={0};struct ssx3_game_view_algorithm *camera=NULL;
 struct ssx3_game_view_algorithm_sample a={0},b={0};
 int ok=0;float right=0;
 for(size_t i=0;i<sizeof ids/sizeof ids[0];i++){
  int32_t id=ids[i];head[0][1]=20;
  if(ssx3_game_view_algorithm_create_replay_selection(&rider,process,w,w->normalization_refinement,w->normalization_half,id,&camera)||
     ssx3_game_view_algorithm_selection(camera)!=(id==10?9:id)||
     ssx3_game_view_algorithms_insert(&list,&camera,i?0.5f:1.0f,1,0)||camera||
     ssx3_game_view_algorithm_reset(list.first->algorithm,0)||ssx3_game_view_algorithms_frame(&list,1)||
     ssx3_game_view_algorithms_pose(&list,w,&a)||list.count!=(i?2u:1u)||rider.camera_borrowers!=list.count||
     ssx3_game_view_algorithms_frame(&list,2)||list.count!=1||
     ssx3_game_view_algorithm_sample(list.first->algorithm,w,&a))goto done;
  for(unsigned j=0;j<4;j++)if(!isfinite(a.position[j])||!isfinite(a.target[j])||!isfinite(a.orientation[j]))goto done;
  if(!isfinite(a.projection[0])||a.projection[0]<=0)goto done;
  if(id==9)right=a.position[0]-head[0][0];
  if(id==10&&right*(a.position[0]-head[0][0])>=0)goto done;
  if(id==18&&(a.position[0]>=a.target[0]||fabsf(a.position[1]-a.target[1])>0.01f))goto done;
  if(id==32&&a.position[1]<=a.target[1])goto done;
  head[0][1]+=65;
  if(ssx3_game_view_algorithms_frame(&list,3)||ssx3_game_view_algorithm_sample(list.first->algorithm,w,&b)||
     !isfinite(b.target[1])||a.target[1]==b.target[1])goto done;
  if(id==7&&(memcmp(a.position,b.position,sizeof a.position)||b.target[1]!=head[0][1]))goto done;
  if(id==13&&(b.position[1]==a.position[1]||b.position[1]-a.position[1]>=65))goto done;
  if(ssx3_game_view_algorithm_retarget(list.first->algorithm,&rider,&second)||rider.camera_borrowers||second.camera_borrowers!=1||
     ssx3_game_view_algorithm_player(list.first->algorithm)!=&second||
     ssx3_game_view_algorithm_reset_player(list.first->algorithm,1,4)||
     ssx3_game_view_algorithm_retarget(list.first->algorithm,&second,&rider)||second.camera_borrowers)goto done;
 }
 ok=1;
done:
 if(!ok&&list.first)fprintf(stderr,"REPLAY_CAMERA_MOTION selection=%d count=%u\n",ssx3_game_view_algorithm_selection(list.first->algorithm),list.count);
 if(camera&&ssx3_game_view_algorithm_destroy(&camera))ok=0;
 if(ssx3_game_view_algorithms_close(&list)||rider.camera_borrowers||second.camera_borrowers)ok=0;
 return ok;
}
static int replay_chase_cameras(void)
{
 struct ssx3_render_world w={0};ssx3_render_world_initialize(&w);
 struct ssx3_game_view_process process;ssx3_game_view_process_construct(&process);
 struct ssx3_player rider={0};
 static const int32_t selections[][2]={{0,61},{1,62},{2,60},{3,61},{6,61},{12,61},{16,61},{28,61},{42,61},{59,61},{60,60},{61,61},{62,62},{64,61},{74,61}};
 for(unsigned i=0;i<sizeof selections/sizeof *selections;i++){
  struct ssx3_game_view_algorithm *camera=NULL;
  int e=ssx3_game_view_algorithm_create_replay_selection(&rider,&process,&w,w.normalization_refinement,w.normalization_half,selections[i][0],&camera);
  if(e||!camera||rider.camera_borrowers!=1||ssx3_game_view_algorithm_selection(camera)!=selections[i][1])return 0;
  if(ssx3_game_view_algorithm_destroy(&camera)||camera||rider.camera_borrowers)return 0;
 }
 return ssx3_game_view_algorithm_selection_preflight(&rider,&process,0x45)==ENOTSUP&&replay_camera_motion(&w,&process);
}
static int flight_samples(void)
{
 const float origin[4]={-207121.64f,29468.80f,-299451.97f,1},velocity[4]={-2700,180,600,0};
 const float zero[4]={0},axis[4]={0,0,1,0},defaults[2]={0};
 struct ssx3_player_contact_physics contact={0};
 float position[4],speed[4];
 ssx3_player_contact_physics_configure(&contact,origin,velocity,10000,zero,axis,defaults);
 if(ssx3_player_contact_advance(&contact,60,1.0f/180,position,speed)||memcmp(position,origin,sizeof origin)||memcmp(speed,velocity,sizeof velocity))return 0;
 for(unsigned rate=60;rate<=90;rate+=30){
  ssx3_player_contact_physics_configure(&contact,origin,velocity,10000,zero,axis,defaults);
  float reference[4],direction[4];memcpy(reference,origin,sizeof reference);memcpy(direction,velocity,sizeof direction);
  float last=origin[0];
  for(unsigned i=1;i<=rate*2;i++){
   if(ssx3_player_contact_advance(&contact,rate,1.0f/rate,position,speed))return 0;
   if(fabsf((position[0]-last)-direction[0]/rate)>0.15f)return 0;
   last=position[0];
   if((i*60)/rate>((i-1)*60)/rate)ssx3_player_contact_integrate(&contact,reference,direction,reference,direction);
   if(!(i*60%rate))for(unsigned k=0;k<4;k++)
    if(fabsf(reference[k]-position[k])>0.06f||fabsf(direction[k]-speed[k])>0.02f)return 0;
  }
 }
 return 1;
}
static int rider_geometry(void)
{
 unsigned char data[5*24]={0},deltas[5*12]={0},zero[12]={0};
 uint16_t words[]={0,2,4,3,3,2};
 struct ssx3_mesh_part part={.palette_count=1,.index_count=5,.palette_and_strip_indices=words,.palette_and_strip_count=6};
 struct ssx3_native_stream first={data,sizeof data},morph={deltas,sizeof deltas},constant={zero,sizeof zero};
 struct ssx3_native_mesh mesh={.parts=&part,.part_count=1,.first_stream=&first};
 struct ssx3_vk_mesh_vertex expected[5],*scratch=NULL;
 struct ssx3_mesh_geometry view;
 struct ssx3_native_frame_packet *packets[2]={0};
 struct ssx3_vk_mesh_uniforms primary={0};
 struct ssx3_vk_mesh_secondary_uniforms secondary={0};
 size_t capacity=0;
 int ok=0;
 for(unsigned i=0;i<5;i++){
  float p[3]={(float)i,2.5f,-4.0f};
  uint32_t normal=0x80030400u+i,uv=0x7fff8000u+i;
  memcpy(data+24*i,p,12);memcpy(data+24*i+12,&normal,4);memcpy(data+24*i+16,&uv,4);
  memcpy(deltas+12*i,p,12);
 }
 if(!ssx3_mesh_vertex_cache_open(&mesh)||ssx3_mesh_vertex_cache_open(&mesh))goto done;
 for(unsigned pass=0;pass<2;pass++){
  const struct ssx3_native_stream *m=pass?&morph:&constant;
  size_t stride=pass?12:0;
  if(!ssx3_native_mesh_decode_vertices(expected,5,data,sizeof data,m->bytes,m->size,stride)||
     !ssx3_mesh_geometry_select(&mesh,0,&part,&first,m,stride,&scratch,&capacity,&view)||
     view.first!=2||view.count!=3||(!pass&&scratch)||(pass&&scratch!=view.vertices))goto done;
  for(unsigned i=0;i<5;i++)if(view.indices[i]+2!=words[i+1]||
     memcmp(&view.vertices[view.indices[i]],&expected[words[i+1]],sizeof *expected))goto done;
  struct ssx3_vk_runtime_draw_request q={.vertex_layout=pass?SSX3_VK_VERTEX_MESH_SECONDARY:SSX3_VK_VERTEX_MESH,
   .vertices=view.vertices,.vertex_count=view.count,.indices=view.indices,.index_count=5,
   .mesh_uniforms=pass?NULL:&primary,.mesh_secondary_uniforms=pass?&secondary:NULL};
  if(ssx3_native_frame_packet_create(&packets[pass],&q))goto done;
 }
 morph.size--;
 if(ssx3_mesh_geometry_select(&mesh,0,&part,&first,&morph,12,&scratch,&capacity,&view))goto done;
 morph.size++;
 ssx3_mesh_vertex_cache_close(&mesh);
 if(!ssx3_mesh_geometry_select(&mesh,0,&part,&first,&morph,12,&scratch,&capacity,&view)||
    view.first||view.count!=5||memcmp(view.vertices,expected,sizeof expected))goto done;
 words[2]=5;
 if(ssx3_mesh_geometry_select(&mesh,0,&part,&first,&morph,12,&scratch,&capacity,&view))goto done;
 words[2]=4;
 float invalid=4.0f;memcpy(data+24*4+20,&invalid,4);
 if(ssx3_mesh_geometry_select(&mesh,0,&part,&first,&morph,12,&scratch,&capacity,&view))goto done;
 for(unsigned i=0;i<2;i++){
  const struct ssx3_vk_runtime_draw_request *q=ssx3_native_frame_packet_request(packets[i]);
  if(!q||q->vertex_count!=3||q->indices[1]!=2||q->indices[4]!=0)goto done;
  const struct ssx3_vk_mesh_vertex *v=q->vertices;
  if(v[2].position[0]!=4.0f||v[2].morph_delta[0]!=(i?4.0f:0.0f))goto done;
 }
 ok=1;
done:
 ssx3_native_frame_packet_destroy(&packets[0]);ssx3_native_frame_packet_destroy(&packets[1]);
 ssx3_mesh_vertex_cache_close(&mesh);free(scratch);return ok;
}
static int start_shadows(void)
{
 struct ssx3_native_raster receiver={0};
 ssx3_native_raster_word(&receiver,0,0x24u);
 if(receiver.blend_source!=VK_BLEND_FACTOR_ZERO||receiver.blend_destination!=VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR)return 0;
 for(int mode=0;mode<=1;mode++){
  float board[4],rider[4];
  ssx3_player_shadow_colors(mode,board,rider);
  if(board[0]!=1.0f||rider[0]!=1.0f)return 0;
  for(unsigned i=1;i<4;i++)if(rider[i]!=0.3f||board[i]!=(mode?0.3f:0.0f))return 0;
 }
 for(int state=3;state<=4;state++){
  struct ssx3_start_shadow_key a={.state=state,.player=1,.scene=2,.cut=3,.serial=4,.epoch=5,.generation=6,.row=7,.mode=1};
  struct ssx3_start_shadow_key b=a;
  if(!ssx3_player_start_shadow_matches(&a,&b))return 0;
  b.serial++;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
  b=a;b.cut++;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
  b=a;b.epoch++;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
  b=a;b.generation++;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
  b=a;b.row++;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
  b=a;b.scene++;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
  b=a;b.player++;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
  b=a;b.controller++;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
  b=a;b.mode=0;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
  b=a;b.state=7-state;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
  a.state=b.state=5;if(ssx3_player_start_shadow_matches(&a,&b))return 0;
 }
 return 1;
}
static int scripted_wall(void)
{
 struct ssx3_render_world world={0};ssx3_render_world_initialize(&world);
 struct ssx3_player rider={0},target={0};
 struct ssx3_player_script script={.world=&world,.player=&rider};
 struct ssx3_script_rider_metadata metadata={0};
 static const float directions[][2]={{1,0},{0,1},{-1,0},{0,-1},{0.374f,-0.927f},{-0.986f,-0.165f}};
 target.motion.position[0]=100;target.motion.position[1]=20;target.motion.position[2]=40;target.motion.position[3]=1;
 for(unsigned i=0;i<sizeof directions/sizeof *directions;i++){
  float x=directions[i][0],y=directions[i][1],length=sqrtf(x*x+y*y);
  target.transform[4]=x;target.transform[5]=y;
  float position[4],angles[3];
  if(ssx3_player_script_target_frame(&target,position,angles)||ssx3_player_script_transform_begin(&script,&metadata)||
     ssx3_player_script_transform_finish(&script,position,angles))return 0;
  script.event_position[0]=0;script.event_position[1]=150;script.event_position[2]=0;script.event_position[3]=1;
  if(ssx3_player_script_enter_pose(&script,world.normalization_refinement,world.normalization_half))return 0;
  if(fabsf(rider.motion.position[0]-(100-150*y/length))>0.001f||fabsf(rider.motion.position[1]-(20+150*x/length))>0.001f||
     rider.motion.position[2]!=40||fabsf(rider.transform[10]-1)>0.0001f||fabsf(rider.transform[4]-x/length)>0.0001f||
     fabsf(rider.transform[5]-y/length)>0.0001f)return 0;
  const float step[6]={25,150,0,0,0,90};
  if(ssx3_player_script_update_motion(&script,step,world.normalization_refinement,world.normalization_half)||
     rider.motion.position[2]!=40||fabsf(rider.transform[10]-1)>0.0001f)return 0;
  memset(script.event_rotation,0,sizeof script.event_rotation);
 }
 float origin[4]={0,0,0,1},angles[3]={0.4f,-0.2f,0.75f};
 metadata.rotation_degrees[0]=90;metadata.rotation_degrees[2]=-90;
 return !ssx3_player_script_transform_begin(&script,&metadata)&&!ssx3_player_script_transform_finish(&script,origin,angles)&&
  fabsf(script.rotation[0]-(0.4f-0x1.921fb6p+0f))<0.0001f&&script.rotation[1]==angles[1]&&
  fabsf(script.rotation[2]-(0.75f+0x1.921fb6p+0f))<0.0001f;
}
static int trick_return(struct ssx3_menu_mesh_scene *scene,unsigned rate,unsigned variant)
{
 struct ssx3_menu_physics_pose record={0},a={0},b={0};
 struct ssx3_menu_pose_snapshot *sample=NULL;
 struct ssx3_native_physics_stamp time={.owner=1,.epoch=3,.rate=rate,.legacy_tick=9};
 unsigned span=rate==90?6:4;
 int ok=0;
 if(ssx3_menu_scene_physics_cut(scene))return 0;
 for(unsigned i=0;i<=span;i++){
  time.step=i+1;
  float x=10.0f*i;
  int turned=variant==1||variant==2||variant>=4;
  float bone[8]={i?x:turned?-1:1,0,0,1,0,0,i||turned?1:0,i||turned?0:1};
  memcpy(scene->bone_transforms[0],bone,sizeof bone);
  if(!ssx3_menu_scene_update_pose_matrices(scene)||ssx3_menu_scene_physics_prepare(scene,&time,&record))goto done;
  record.rider.valid=1;
  record.anchor.valid=1;record.anchor.position[0]=x;record.anchor.orientation[i?2:3]=1;
  record.anchor.submode=i&&variant==1?(i==1?0:2):5;
  if(i&&variant>=4&&variant<=6)record.anchor.submode=variant==4?7:variant==5?1:8;
  record.anchor.stance=variant==2&&i;record.anchor.trick_phase=variant==3&&i?5:0;
  record.anchor.clip=!i||variant==3?0x10du:i>1?0x128u:variant==2?0x120u:0x11fu;
  record.anchor.trick_motion=variant==7||variant==2||variant==1;
  if(variant==7){
   record.anchor.trick_phase=!i?2:i==1?5:0;
   record.anchor.clip=i<2?72:i==2?0x11fu:0x131u;
  }
  record.rider.position[0]=0;record.rider.orientation[2]=0;record.rider.orientation[3]=1;
  if(ssx3_menu_physics_pose_settle(&scene->physics_history.current,&record))goto done;
  if(i&&i<span&&variant<6){
   float t=(float)i/span,expected=x-(1-t)*(1-t)*(1+2*t);
   if(!record.display||record.settle!=i||fabsf(record.display->bones[0][0]-expected)>0.0001f||
      fabsf(fabsf(record.display->bones[0][6])-1)>0.0001f||record.pose->bones[0][0]!=x||
      record.pose!=scene->pose_snapshot||scene->bone_transforms[0][0]!=x)goto done;
  }else if(record.display||record.settle)goto done;
  ssx3_menu_scene_physics_commit(scene,&record);if(record.pose)goto done;
  if(variant==6&&i==1){ok=1;goto done;}
  if(i==2&&ssx3_menu_scene_physics_pair(scene,&a,&b))goto done;
 }
 if(ssx3_menu_scene_physics_cut(scene))goto done;
 if(variant==7){
  if(a.display||b.display||ssx3_menu_physics_sample(&a,&b,0.5f,&sample)||
     fabsf(sample->bones[0][0]-15.0f)>0.0001f)goto done;
  ok=1;goto done;
 }
 if(!a.display||!b.display||
    ssx3_menu_physics_sample(&a,&b,0.5f,&sample)||
    fabsf(sample->bones[0][0]-(a.display->bones[0][0]+b.display->bones[0][0])*0.5f)>0.0001f)goto done;
 ok=1;
done:
 ssx3_menu_scene_pose_release(&sample);ssx3_menu_physics_pose_release(&record);
 ssx3_menu_physics_pose_release(&a);ssx3_menu_physics_pose_release(&b);return ok;
}
static int spin_finish(unsigned rate,int landing)
{
 struct ssx3_menu_mesh_scene *scene=NULL;
 struct ssx3_menu_physics_pose record={0};
 struct ssx3_native_physics_stamp time={.owner=1,.epoch=3,.rate=rate,.legacy_tick=9};
 unsigned span=(unsigned)ceilf(3.14159265f*rate/12);
 int ok=0;
 if(!ssx3_menu_mesh_scene_construct(&scene))goto done;
 scene->pose_count=2;scene->pose_current=calloc(2,sizeof *scene->pose_current);
 scene->scaled_pose=calloc(2,sizeof *scene->scaled_pose);scene->bone_transforms=calloc(2,sizeof *scene->bone_transforms);
 if(!scene->pose_current||!scene->scaled_pose||!scene->bone_transforms)goto done;
 scene->ready=1;
 for(unsigned k=0;k<4;k++)scene->scale[k]=1;
 for(unsigned i=0;i<=span;i++){
  time.step=i+1;
  float x=20.0f*i;
  for(unsigned j=0;j<2;j++){
   float bone[8]={x+(i?-3:3)*(float)j,0,0,1,0,0,i?1:0,i?0:1};
   memcpy(scene->bone_transforms[j],bone,sizeof bone);
  }
  if(!ssx3_menu_scene_update_pose_matrices(scene)||ssx3_menu_scene_physics_prepare(scene,&time,&record))goto done;
  record.rider.valid=1;record.rider.position[0]=x;
  record.anchor.valid=1;record.anchor.position[0]=x;record.anchor.orientation[3]=1;
  if(landing&&!i){record.anchor.position[0]+=32;record.anchor.position[1]-=18;}
  record.anchor.hips_index_plus_one=1;record.anchor.submode=landing&&i?0:5;
  record.anchor.stance=!landing&&i;record.anchor.clip=i?0x120:0x10d;
  if(ssx3_menu_physics_pose_settle(&scene->physics_history.current,&record))goto done;
  if(i&&i<span){
   if(!record.display||record.settle!=i||record.settle_span!=span)goto done;
   const float *hips=record.display->bones[0];
   if(fabsf(hips[0]-x)>0.001f||fabsf(hips[1])>0.001f)goto done;
   const float *tip=record.display->bones[1];
   float t=(float)i/span,angle=3.14159265f*t*t*(3-2*t);
   if(fabsf(tip[0]-x-3*cosf(angle))>0.001f||fabsf(tip[1]-3*sinf(angle))>0.001f||
      fabsf(tip[6]-sinf(angle*0.5f))>0.001f||record.pose->bones[1][0]!=x-3)goto done;
  }else if(record.display||record.settle)goto done;
  ssx3_menu_scene_physics_commit(scene,&record);if(record.pose)goto done;
 }
 ok=1;
done:
 ssx3_menu_physics_pose_release(&record);
 if(scene){ssx3_menu_mesh_scene_close(scene);free(scene);}
 return ok;
}
static int prop_motion(unsigned rate)
{
 struct ssx3_grid_draw_history *history=NULL,*clone=NULL;
 struct ssx3_grid_draw_time time={.owner=1,.epoch=1,.step=10,.rate=rate,.delay=rate==90?2:1};
 float pose[2][16]={{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},{1,0,0,0,0,1,0,0,0,0,1,0,1,0,0,1}};
 const float (*live)[16]=(const float (*)[16])pose;
 const float (*out)[16]=NULL;
 int ok=0;
 for(unsigned i=0;i<6;i++,time.step++){
  pose[0][12]=10.0f*i;pose[1][12]=10.0f*i+1;
  if(i==1){pose[1][0]=pose[1][5]=0;pose[1][1]=1;pose[1][4]=-1;}
  if(ssx3_grid_draw_sample(&clone,&time,live+1,1,&out))goto done;
  for(unsigned k=0;k<=2;k++){
   time.alpha=k*0.5f;
   float expected=i<time.delay?0:10*(i-time.delay+time.alpha);
   if(ssx3_grid_draw_sample(&history,&time,live,2,&out)||
      out[0][12]!=expected||out[1][12]!=expected+1||pose[0][12]!=10.0f*i)goto done;
   if(i==time.delay&&k==1&&(fabsf(out[1][0]-0.70710678f)>0.00001f||
      fabsf(out[1][4]+0.70710678f)>0.00001f||fabsf(out[1][10]-1)>0.00001f))goto done;
  }
 }
 time.alpha=0.25f;time.step+=2;pose[0][12]=200;
 if(ssx3_grid_draw_sample(&history,&time,live,2,&out)||out[0][12]!=200)goto done;
 time.step++;time.epoch++;pose[0][12]=-100;
 if(ssx3_grid_draw_sample(&history,&time,live,2,&out)||out[0][12]!=-100)goto done;
 if(ssx3_grid_draw_sample(&history,&time,live+1,1,&out)||out[0][12]!=pose[1][12])goto done;
 if(ssx3_grid_draw_sample(&history,NULL,live,2,&out)||out!=live||history)goto done;
 if(rate==90){
  const unsigned steps[]={20,22,23,25,26};
  time.alpha=0.5f;
  for(unsigned k=0;k<sizeof steps/sizeof *steps;k++){
   time.step=steps[k];pose[0][12]=10.0f*steps[k];
   float expected=k?10.0f*(steps[k]-2)+5:200;
   if(ssx3_grid_draw_sample(&history,&time,live,2,&out)||out[0][12]!=expected)goto done;
  }
 }
 ok=1;
done:
 ssx3_grid_draw_release(&history);ssx3_grid_draw_release(&clone);
 return ok;
}
int ssx3_test_menu_physics_pose(void)
{
 struct ssx3_menu_mesh_scene *scene=NULL;struct ssx3_menu_physics_pose old={0},current={0},stale={0},next={0};
 struct ssx3_menu_pose_snapshot *sample=NULL;int ok=0;
 if(!ssx3_native_numeric_thread_init()||!flight_samples()||!replay_chase_cameras()||!maximum_terrain()||!loading_layout()||!rider_geometry()||!start_shadows()||!scripted_wall()||!wide_hud()||!overlay_indices()||!packet_lifetime()||!overlay_lifetime()||!snowfall_sampling()||!window_pacing()||!frame_timing()||!lens_timing()||!sampled_views()||!sampled_view_rates()||!coupled_views()||!rider_sampling()||!board_sampling()||!ribbon_sampling()||!particle_sampling()||!ssx3_menu_mesh_scene_construct(&scene))goto done;
 scene->pose_count=1;scene->pose_current=calloc(1,sizeof *scene->pose_current);scene->scaled_pose=calloc(1,sizeof *scene->scaled_pose);
 scene->bone_transforms=calloc(1,sizeof *scene->bone_transforms);scene->weight_count=2;
 scene->weights=calloc(2,sizeof *scene->weights);scene->weight_initialized=calloc(2,1);
 if(!scene->pose_current||!scene->scaled_pose||!scene->bone_transforms||!scene->weights||!scene->weight_initialized)goto done;
 scene->ready=1;scene->scale[0]=1;scene->scale[1]=1;scene->scale[2]=1;scene->scale[3]=2;
 scene->bone_transforms[0][7]=1.0f;scene->weight_initialized[0]=1;scene->weights[0]=0.2f;
 struct ssx3_native_physics_stamp time={.owner=1,.epoch=1,.step=1,.rate=60,.legacy_tick=7};
 if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 if(ssx3_menu_scene_physics_pair(scene,&old,&current)!=EAGAIN)goto done;
 scene->scale[3]=3.0f;if(ssx3_menu_scene_physics_prepare(scene,&time,&stale)!=ESTALE)goto done;scene->scale[3]=2.0f;
 scene->weights[0]=0.4f;if(!ssx3_menu_scene_publish_weights(scene))goto done;
 if(ssx3_menu_scene_physics_prepare(scene,&time,&stale)!=ENODATA)goto done;
 scene->bone_transforms[0][0]=10.0f;scene->bone_transforms[0][6]=1.0f;scene->bone_transforms[0][7]=0.0f;
 scene->weights[0]=0.8f;scene->weight_initialized[1]=1;scene->weights[1]=0.5f;
 time.step=2;if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 if(ssx3_menu_scene_physics_pair(scene,&old,&current))goto done;
 struct ssx3_native_physics_stamp mismatch=current.time;++mismatch.legacy_tick;
 if(ssx3_menu_scene_physics_sample_acquire(scene,&old.time,&mismatch,current.cut,0.5f,&sample)!=ESTALE||sample)goto done;
 if(ssx3_menu_scene_physics_sample_acquire(scene,&old.time,&current.time,current.cut+1,0.5f,&sample)!=ESTALE||sample)goto done;
 if(ssx3_menu_scene_physics_sample_acquire(scene,&old.time,&current.time,current.cut,0.5f,&sample)||
    !sample||fabsf(sample->bones[0][0]-5.0f)>0.0001f)goto done;
 ssx3_menu_scene_pose_release(&sample);
 if(ssx3_menu_physics_sample(&old,&current,0.0f,&sample)||sample->kind!=SSX3_MENU_POSE_SAMPLED||sample->generation||
  memcmp(sample->current,old.pose->current,16*sizeof(float))||memcmp(sample->bones,old.pose->bones,8*sizeof(float))||sample->weights[0]!=0.2f||sample->weight_initialized[1])goto done;
 ssx3_menu_scene_pose_release(&sample);
 if(ssx3_menu_physics_sample(&old,&current,1.0f,&sample)||memcmp(sample->scaled,current.pose->scaled,16*sizeof(float))||sample->weights[1]!=0.5f)goto done;
 ssx3_menu_scene_pose_release(&sample);
 if(ssx3_menu_physics_sample(&old,&current,0.5f,&sample)||sample->weight_initialized[1]||!sample->weight_initialized[0]||
  fabsf(sample->bones[0][0]-5.0f)>0.00001f||fabsf(sample->bones[0][6]-0.70710678f)>0.0001f||
  fabsf(sample->bones[0][7]-0.70710678f)>0.0001f||fabsf(sample->weights[0]-0.5f)>0.00001f||
  fabsf(sample->scaled[0][12]-10.0f)>0.0001f)goto done;
 float reference[16];
 ssx3_native_mesh_local_transform(reference,sample->bones[0],sample->bones[0]+4);
 for(unsigned i=0;i<16;i++)if(fabsf(reference[i]-sample->current[0][i])>0.000001f)goto done;
 ssx3_menu_scene_pose_release(&sample);
 if(ssx3_menu_physics_sample(&old,&current,NAN,&sample)!=EINVAL||sample)goto done;
 time.step=3;if(ssx3_menu_scene_physics_prepare(scene,&time,&stale))goto done;
 if(ssx3_menu_scene_physics_cut(scene)||ssx3_menu_scene_physics_admit(scene,&stale)!=ESTALE)goto done;
 ssx3_menu_physics_pose_release(&stale);
 if(ssx3_menu_scene_physics_pair(scene,&stale,&next)!=EAGAIN)goto done;
 scene->bone_transforms[0][6]=0;scene->bone_transforms[0][7]=1;
 if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 time.step=4;scene->bone_transforms[0][7]=-1;
 if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 if(ssx3_menu_scene_physics_pair(scene,&stale,&next)||ssx3_menu_physics_sample(&stale,&next,0.5f,&sample))goto done;
 if(fabsf(sample->bones[0][7]-1.0f)>0.0001f||fabsf(sample->bones[0][6])>0.0001f)goto done;
 ssx3_menu_scene_pose_release(&sample);ssx3_menu_physics_pose_release(&stale);ssx3_menu_physics_pose_release(&next);
 time.epoch=2;time.step=1;time.rate=90;if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 if(ssx3_menu_scene_physics_pair(scene,&stale,&next)!=EAGAIN)goto done;
 if(ssx3_menu_scene_physics_prepare(scene,&time,&stale)||ssx3_menu_scene_physics_admit(scene,&stale)!=ESTALE)goto done;
 ssx3_menu_scene_physics_commit(scene,&stale);if(!stale.pose||scene->physics_history.current.time.step!=1)goto done;
 ssx3_menu_physics_pose_release(&stale);
 time.epoch=1;time.step=100;if(ssx3_menu_scene_physics_prepare(scene,&time,&stale)||ssx3_menu_scene_physics_admit(scene,&stale)!=ESTALE)goto done;
 ssx3_menu_physics_pose_release(&stale);
 time.epoch=2;time.step=2;scene->bone_transforms[0][0]=20.0f;
 if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 if(ssx3_menu_scene_physics_pair(scene,&stale,&next)||ssx3_menu_physics_sample(&stale,&next,0.5f,&sample)||fabsf(sample->bones[0][0]-15.0f)>0.0001f)goto done;
 ssx3_menu_scene_pose_release(&sample);ssx3_menu_physics_pose_release(&stale);ssx3_menu_physics_pose_release(&next);
 time.step=3;scene->bone_transforms[0][0]=30.0f;
 if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 struct ssx3_menu_physics_history *h=&scene->physics_history;
 if(!h->older.pose||h->older.time.step!=1||h->previous.time.step!=2||h->current.time.step!=3)goto done;
 if(ssx3_menu_scene_physics_sample_acquire(scene,&h->older.time,&h->previous.time,h->cut,0.5f,&sample)||
    fabsf(sample->bones[0][0]-15.0f)>0.0001f)goto done;
 ssx3_menu_scene_pose_release(&sample);
 if(ssx3_menu_scene_physics_sample_acquire(scene,&h->previous.time,&h->current.time,h->cut,0.5f,&sample)||
    fabsf(sample->bones[0][0]-25.0f)>0.0001f)goto done;
 ssx3_menu_scene_pose_release(&sample);
 for(unsigned i=0;i<7;i++){
  time.step=4+i;
  if(!ssx3_menu_scene_update_pose_matrices(scene)||ssx3_menu_scene_physics_prepare(scene,&time,&stale))goto done;
  stale.rider.valid=1;stale.rider.override=i>=2&&i<5;
  ssx3_menu_scene_physics_commit(scene,&stale);if(stale.pose)goto done;
  const struct ssx3_menu_physics_pose *held=ssx3_menu_physics_recovery_pose(h,time.step-2);
  if(i==2||i==3||i==5||i==6){
   if(!held||held->time.step!=(i<5?6u:9u)||held->rider.override!=(i<5))goto done;
  }else if(held)goto done;
  if(i==0||i==2||i==5){
   if(h->older.pose||h->previous.pose||ssx3_menu_scene_physics_pair(scene,&stale,&next)!=EAGAIN)goto done;
  }else{
   if(ssx3_menu_scene_physics_sample_acquire(scene,&h->previous.time,&h->current.time,h->cut,0.5f,&sample))goto done;
   ssx3_menu_scene_pose_release(&sample);
   if(i==4&&!h->older.pose)goto done;
  }
 }
 time.step=1;if(ssx3_menu_scene_physics_prepare(scene,&time,&stale)||ssx3_menu_scene_physics_admit(scene,&stale)!=ESTALE)goto done;
 ssx3_menu_physics_pose_release(&stale);
 if(!prop_motion(60)||!prop_motion(90))goto done;
 for(int landing=0;landing<=1;landing++)if(!spin_finish(60,landing)||!spin_finish(90,landing))goto done;
 for(unsigned variant=0;variant<8;variant++)if(!trick_return(scene,60,variant)||!trick_return(scene,90,variant))goto done;
 ssx3_menu_mesh_scene_close(scene);
 if(old.pose->bones[0][0]!=0.0f||current.pose->bones[0][0]!=10.0f||
    ssx3_menu_physics_sample(&old,&current,0.5f,&sample)||fabsf(sample->bones[0][0]-5.0f)>0.0001f)goto done;
 ssx3_menu_scene_pose_release(&sample);
 scene->pose_count=1;scene->pose_current=calloc(1,sizeof *scene->pose_current);scene->scaled_pose=calloc(1,sizeof *scene->scaled_pose);
 scene->bone_transforms=calloc(1,sizeof *scene->bone_transforms);scene->weight_count=2;
 scene->weights=calloc(2,sizeof *scene->weights);scene->weight_initialized=calloc(2,1);
 if(!scene->pose_current||!scene->scaled_pose||!scene->bone_transforms||!scene->weights||!scene->weight_initialized)goto done;
 scene->ready=1;scene->bone_transforms[0][7]=1.0f;time.epoch=1;time.step=2;
 if(!ssx3_menu_scene_update_pose_matrices(scene)||ssx3_menu_scene_physics_prepare(scene,&time,&stale))goto done;
 if(ssx3_menu_physics_sample(&old,&stale,0.5f,&sample)!=EINVAL||sample)goto done;
 ok=1;
done:
 ssx3_menu_scene_pose_release(&sample);ssx3_menu_physics_pose_release(&old);ssx3_menu_physics_pose_release(&current);
 ssx3_menu_physics_pose_release(&stale);ssx3_menu_physics_pose_release(&next);
 if(scene){ssx3_menu_mesh_scene_close(scene);free(scene);}return ok;
}
