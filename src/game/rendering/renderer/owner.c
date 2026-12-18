#include "rendering/renderer/owner.h"
#include "rendering/textures/texture_table.h"
#include "rendering/renderer/resources.h"
#include "scene/spatial/patch.h"
#include "rendering/scene/occlusion.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/fonts/glyph_producer.h"
#include "rendering/commands/line_producer.h"
#include "rendering/commands/strip_producer.h"
#include "rendering/commands/indexed_producer.h"
#include "rendering/commands/indexed_grid_producer.h"
#include "rendering/commands/geometry_chain_producer.h"
#include "rendering/commands/blit_producer.h"
#include "rendering/commands/clear_producer.h"
#include "rendering/commands/quad_batch_producer.h"
#include "scene/spatial/wrapped_points_producer.h"
#include "scene/mesh/producer.h"
#include "player/presentation/animated_points_producer.h"
#include "scene/weather/weather_producer.h"
#include "scene/mesh/strip_producer.h"
#include <stdlib.h>
#include <string.h>

void ssx3_render_world_initialize(struct ssx3_render_world *world)
{
 memset(world,0,sizeof *world);
 /* Actual title data copied by 223880..223A00; retain mutable process
  * backing independently of any individual GameModule or renderer frame. */
 static const uint32_t lens_colors[9][4]={
  {0x3effeeb3,0x3f800000,0x3f800000,0x00000000},
  {0x3e04a01b,0x3f800000,0x3f800000,0x00000000},
  {0x3e65a6c6,0x3f70b2fb,0x3f0ae1ac,0x39d349bf},
  {0x3eee2fbe,0x3ea4b685,0x3f7e8d54,0x00000000},
  {0x3e36323c,0x3f800000,0x3f800000,0x00000000},
  {0x3ee1e18f,0x3ed3e8de,0x3ea46aa1,0x3ee1309c},
  {0x3f004157,0x3e7e75bc,0x3f800000,0x3f800000},
  {0x3e8dc24c,0x3f23ba56,0x3e0975f3,0x00000000},
  {0x3f64c5da,0x3f06bead,0x3f01512f,0x3f5e6517}};
 static const uint32_t lens_size[9]={0x3d23d70a,0x3d0d7762,0x3e4ccccd,0x3ccd6e63,
  0x3d23d70a,0x3d8f522d,0x3cf6bc04,0x3d23d70a,0x3ca97c70};
 static const uint32_t lens_position[9]={0x3fa66666,0x3f186d02,0x3f000000,0x3e4ccccd,
  0x00000000,0xbf039f70,0xbecd8b99,0xbf1db7be,0xbf800000};
 memcpy(world->lens_tuning.color,lens_colors,sizeof lens_colors);
 memcpy(world->lens_tuning.size,lens_size,sizeof lens_size);
 memcpy(world->lens_tuning.position,lens_position,sizeof lens_position);
 world->lens_tuning.sun_yaw=107.0f;world->lens_tuning.sun_pitch=16.0f;
 world->lens_tuning.sun_extent=320.0f;world->lens_tuning.flare_scale=300.0f;
 world->projection_offset[0]=-9.0f;
 world->projection_scale[0]=1.03f;world->projection_scale[1]=1.0f;
 world->depth_mode=1;
 world->perspective_fov_scale=2.0f;world->perspective_min_near=25.0f;
 {uint32_t bits=0x3f40006eu;memcpy(&world->menu_directional_intensity,&bits,sizeof bits);}
 for(unsigned i=0;i<4;i++)world->menu_lighting_tint_argb[i]=1.0f;
 world->homogeneous_origin[3]=1.0f;
 for(unsigned i=0;i<4;i++)world->identity_matrix[i*4+i]=1.0f;
 /* 21D990/5A440: game coordinates to the renderer's view coordinates.
  * The original constructor transposes its sixteen scalar arguments. */
 static const float camera_basis[16]={0,0,1,0, -1,0,0,0, 0,1,0,0, 0,0,0,1};
 memcpy(world->game_camera_basis,camera_basis,sizeof camera_basis);
 /*224EF0 copies the homogeneous origin and310260 identity quaternion. */
 world->initial_actor_transform[3]=world->initial_actor_transform[7]=1.0f;
 world->identity_transform[3]=world->identity_transform[7]=1.0f;
 world->mesh_packed_store_variant=1;
 for(unsigned i=0;i<3;i++)world->unit_axes[i][i]=1.0f;
 /*224FB0/224F80: shared native inputs to the original RSQRT refinement. */
 for(unsigned i=0;i<4;i++){world->normalization_refinement[i]=3.0f;world->normalization_half[i]=0.5f;}
 {uint32_t bits=UINT32_C(0x40e00327);memcpy(&world->player_rotation_speed_scale,&bits,sizeof bits);}
 ssx3_native_weather_initialize(&world->weather);
 world->globals.grid_draw_enabled=1;
 world->globals.clear_alpha=255;
 world->globals.environment.aspect_numerator=0.05f;
 world->globals.environment.aspect_denominator=1.0f;
 world->globals.environment.display_width=4096;
 world->globals.environment.display_height=32640;
 world->globals.environment.fog_scale=0.8f;
 {static const float env_material[13]={0.0f,1.0f,0.0f,0.0f,1.0f,1.0f,0.0f,0.0f,0.299f,0.587f,0.114f,0.0f,0.3333f};
  memcpy(world->globals.environment.material,env_material,sizeof env_material);}
 world->globals.environment.fog_mode=1;world->globals.environment.fog_start=8500.0f;
 world->globals.environment.fog_end=30000.0f;world->globals.environment.fog_density=5.0f;
 world->globals.environment.depth_divisor=100.0f;
 world->globals.environment.depth_offset=-50000.0f;
 world->globals.environment.direction_origin[1]=1000.0f;
 world->globals.environment.direction_origin[2]=-500.0f;
 for(unsigned i=0;i<4;i++){
  world->globals.environment.normal_three[i]=3.0f;
  world->globals.environment.normal_half[i]=0.5f;
  world->globals.environment.world_vector[i]=1.3f;
 }
 world->globals.environment.environment_scale[0]=1.0f;
 {static const float env_tail[7]={0.6f,0.6f,0.7f,1.0f,0.4f,0.4f,0.4f};
  memcpy(world->globals.environment.material_tail,env_tail,sizeof env_tail);}
 {static const float env_rnum[8]={0.5f,0.5f,0.5f,0.5f,1.0f,1.0f,0.0f,0.0f};
  static const float env_rden[8]={1.0f,1.0f,1.0f,1.0f,1.0f,120.0f,1.0f,1.0f};
  memcpy(world->globals.environment.ratio_numerator,env_rnum,sizeof env_rnum);
  memcpy(world->globals.environment.ratio_denominator,env_rden,sizeof env_rden);}
 {static const float env_enum[3]={1.0f,5.3f,9.0f};
  static const float env_ones[3]={1.0f,1.0f,1.0f};
  memcpy(world->globals.environment.extra_numerator,env_enum,sizeof env_enum);
  memcpy(world->globals.environment.extra_scale,env_ones,sizeof env_ones);
  memcpy(world->globals.environment.extra_denominator,env_ones,sizeof env_ones);}
 world->globals.environment.terminal_numerator=1.0f;
 world->globals.environment.terminal_denominator=1.0f;
 world->globals.environment.source_words[2]=1.0f;
 for(unsigned i=0;i<5;i++)world->visual_material[i]=1.0f;
 world->globals.environment.fog_enabled=1; /* Original30A5C4 starts enabled. */
 world->globals.fog_color[0]=1.0f;world->globals.fog_color[1]=0x1.d91688p-2f;
 world->globals.fog_color[2]=0x1.22d0e6p-1f;world->globals.fog_color[3]=0x1.7b645ap-1f;
 world->globals.mesh_base_texture_enabled=1;
 world->globals.mesh_detail_texture_enabled=1;
 world->globals.mesh_reflection_texture_enabled=1;
 world->globals.effect_size_scale=500.0f;
 world->sphere_fade_high=25000.0f;world->sphere_fade_low=18000.0f;
 world->grid_fade_scale=0x1.ad7f2ap-24f;
 world->grid_basis_dirty=1;
 ssx3_game_random_seed(&world->random,0);
 ssx3_render_flash_initialize(&world->flash);
 {const uint32_t values[3]={0x3d0f5c29u,0x3dcccccdu,0x3df5c28fu};
  memcpy(&world->warp.amplitude_primary,&values[0],4);memcpy(&world->warp.amplitude_secondary,&values[1],4);
  memcpy(&world->warp.amplitude_rotation,&values[2],4);}
 world->warp.radial_factor=50.0f;world->warp.time_frequency_integer=10;
 {uint32_t bits=0x40333333u;memcpy(&world->warp.rotation_frequency,&bits,4);}
 world->warp.secondary_phase_frequency=12.0f;world->warp.spatial_frequency=5.0f;
 ssx3_particle_process_inputs_initialize(&world->particle_inputs);
 ssx3_menu_particle_process_initialize(&world->menu_particles);
 ssx3_player_effect_process_initialize(&world->player_effects);
 ssx3_player_effects_process_initialize(&world->player_effects_tuning);
}

/* 1B3480/1C2ED0: ordinary native construction, including publication of the
 * same process renderer and the four initial state cells. Numeric PCs here
 * identify offline evidence; execution uses the C ABI and native pointers. */
int ssx3_renderer_owner_allocate(struct ssx3_renderer_owner **out,
 struct ssx3_render_world *world,struct ssx3_graphics *graphics)
{
 if(!out||*out||!world||!graphics)return 0;
 struct ssx3_renderer_owner *owner=calloc(1,sizeof *owner);
 if(!owner)return 0;
 struct ssx3_renderer *r=&owner->renderer;
 owner->source_thread=pthread_self();owner->projection_mode=1;
 owner->world=world;r->owner=owner;r->graphics=graphics;r->globals=&world->globals;
 r->view_count=1;r->current_view=0;
 world->globals.default_state=(struct ssx3_render_state){
  .flags=0x02c00000u,.raster=0x00058014u,.sort_mode=0x10000000u,
  .texture_id={-1,-1,-1,-1}};
 world->renderer=r;
 r->effect_assets=&owner->effect_assets;
 ssx3_effect_assets_initialize(&owner->effect_assets);
 for(unsigned i=0;i<4;i++)owner->states[i]=world->globals.default_state;
 r->current_draw_state=owner->states;
 r->previous_patch_state=(struct ssx3_render_state){.texture_id={-1,-1,-1,-1}};
 for(unsigned i=0;i<4;i++)r->current.texture_id[i]=-1;
 owner->viewport_offset[0]=world->initial_viewport_offset[0];
 owner->viewport_offset[1]=world->initial_viewport_offset[1];
 r->matrix_banks[0]=owner->matrices[0];r->matrix_banks[1]=owner->matrices[1];
 r->camera=owner->cameras;
 /* The command record allocation belongs to construction, like the original
  * embedded records. Failure leaves a real partial owner for normal cleanup. */
 *out=owner;
 return ssx3_command_banks_init(&owner->commands,&world->sort_context);
}

void ssx3_renderer_device_state_initialize(struct ssx3_renderer *r)
{
 /* 1C6EE0 and 1C7000. Source actor and native device ownership precede these
  * stores; coefficient emission remains at the original dirty draw boundary. */
 ssx3_native_sampler_initial_filters(&r->graphics->raster);
 r->globals->native_fog.enabled=1;
 r->globals->fog_dirty=1;
}

int ssx3_renderer_owner_open_lock(struct ssx3_renderer_owner *owner)
{
 if(!owner||owner->mutex_open)return 0;
 pthread_mutexattr_t attr;
 if(pthread_mutexattr_init(&attr))return 0;
 int error=pthread_mutexattr_settype(&attr,PTHREAD_MUTEX_RECURSIVE);
 if(!error)error=pthread_mutex_init(&owner->mutex,&attr);
 pthread_mutexattr_destroy(&attr);
 if(error)return 0;
 owner->mutex_open=1;return 1;
}
int ssx3_renderer_frame_lock(struct ssx3_renderer *r)
{
 return r->owner->mutex_open&&!pthread_mutex_lock(&r->owner->mutex);
}
int ssx3_renderer_frame_unlock(struct ssx3_renderer *r)
{
 return r->owner->mutex_open&&!pthread_mutex_unlock(&r->owner->mutex);
}

int ssx3_renderer_state_scope_available(struct ssx3_renderer *r)
{
 /* A scope is an operation admission boundary, not a check on ordinary state
  * loads/stores. Its caller preserves the original push/pop/reentry order. */
 return r->current_draw_state<r->owner->states+3;
}
int ssx3_renderer_owner_open_effect_geometry(struct ssx3_renderer_owner *owner)
{
 if(!owner||owner->renderer.effect_geometry)return 0;
 if(!ssx3_effect_geometry_open(&owner->effect_geometry,&owner->world->random))return 0;
 owner->renderer.effect_geometry=&owner->effect_geometry;
 return 1;
}
int ssx3_renderer_owner_close_effect_geometry(struct ssx3_renderer_owner *owner)
{
 if(!owner)return 1;
 struct ssx3_renderer *r=&owner->renderer;
 /* All queued native command users must already be drained by the original
  * shutdown/frame owner. An outstanding GPU/MAIN operation still owns reads. */
 if(r->graphics->draw_active||r->graphics->clear_active)return 0;
 ssx3_effect_geometry_close(&owner->effect_geometry);
 r->effect_geometry=NULL;
 return 1;
}
int ssx3_renderer_owner_free_storage(struct ssx3_renderer_owner **slot)
{
 if(!slot||!*slot)return 1;
 struct ssx3_renderer_owner *owner=*slot;struct ssx3_renderer *r=&owner->renderer;
 if(r->graphics->shadow_target_count||r->graphics->saved_color||r->graphics->saved_depth)return 0;
 if(r->graphics->draw_active||r->graphics->clear_active||r->graphics->shadow_count||r->graphics->packet_clear.aspects||r->graphics->packet_count||r->graphics->packet_active||r->graphics->packet_flushing||r->capture_source||r->effect_geometry||owner->palette_storage||r->buffer_groups||
  r->mesh_secondary_pools[0]||r->animated_points_variant_pools[0]||
  r->default_color_target||r->default_depth_target||owner->default_back_image||owner->default_depth_image||
  r->textures.static_count||r->textures.dynamic_count||r->textures.retired||r->quad_streams[0]||r->quad_streams[1]||r->quad_streams[2])return 0;
 if(owner->crowd2d_model_borrowers||owner->commands.traversal_depth||owner->viewport_limit_borrowers||r->frame_tail_callback||
    owner->effect_frontend||owner->effect_gameplay)return 0;
 if(owner->mutex_open){
  if(pthread_mutex_destroy(&owner->mutex))return 0;
  owner->mutex_open=0;
 }
 ssx3_renderer_geometry_chain_pools_close(r);ssx3_renderer_glyph_pools_close(r);
 ssx3_renderer_indexed_pools_close(r);ssx3_renderer_strip_pools_close(r);
 ssx3_renderer_line_pools_close(r);ssx3_renderer_blit_pools_close(r);
 ssx3_renderer_default_target_pools_close(r);ssx3_renderer_clear_pools_close(r);
 ssx3_renderer_grid_pools_close(r);
 ssx3_renderer_quad_batch_pools_close(r);ssx3_renderer_wrapped_points_pools_close(r);
 if(!ssx3_renderer_mesh_draw_pools_close(r))return 0;
 ssx3_renderer_animated_points_pools_close(r);
 ssx3_renderer_patch_pools_close(r);
 ssx3_renderer_occlusion_pools_close(r);
 ssx3_renderer_quad_pools_close(r);
 ssx3_renderer_texture_target_pools_close(r);
 ssx3_renderer_mesh_strip_pools_close(r);
 ssx3_renderer_mesh_strip_instances_close(r);
 if(!ssx3_command_banks_destroy(&owner->commands))return 0;
 ssx3_native_weather_dispose(&owner->world->weather);if(!ssx3_renderer_weather_pools_close(r))return 0;
 if(owner->patch_tiles.slots&&!ssx3_patch_tile_registry_close(&owner->patch_tiles))return 0;
 if(r->target_slots==r->owned_target_slots)for(size_t i=0;i<r->target_slot_count;i++)ssx3_renderer_texture_release_reader(&r->target_slots[i].target_hold);
 free(r->owned_target_slots);r->owned_target_slots=r->target_slots=NULL;r->target_slot_count=0;
 if(owner->world->renderer==r)owner->world->renderer=NULL;
 free(owner);*slot=NULL;return 1;
}
