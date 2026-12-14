#include "rendering/startup/initialize.h"
#include "rendering/renderer/owner.h"
#include "rendering/buffers/targets.h"
#include "rendering/renderer/resources.h"
#include "scene/mesh/strip_producer.h"
#include "rendering/buffers/buffer_group_storage.h"
#include "rendering/startup/initial_pools.h"
#include "rendering/startup/initial_wrappers.h"
#include "rendering/startup/initial_camera.h"
#include "rendering/startup/initial_rotation.h"
#include "rendering/scene/camera.h"
#include "rendering/textures/texture_table.h"
#include "rendering/scene/occlusion.h"
#include "rendering/geometry/sphere.h"
#include "rendering/display/gamma.h"

/* Genuine native service joins still being reconstructed. These declarations
 * intentionally have no stub or default success implementation. The reset
 * must release/reacquire the real target loans, the pipeline owner must admit
 * real authored programs, and device setup must preserve all source effects. */
int ssx3_renderer_reset_initial_display(struct ssx3_renderer_owner *);
int ssx3_renderer_initialize_pipeline_resources(struct ssx3_renderer *);
int ssx3_renderer_initialize_device_services(struct ssx3_renderer *);

/* 1C5DA0 connected ownership order. Source SDK descriptor/cache objects are
 * retired only at typed draw boundaries; all native backing, reset, stream,
 * material, device, sphere and gamma effects remain real operations. */
int ssx3_renderer_initialize_resources(struct ssx3_renderer_owner *owner,
 struct ssx3_native_view_matrix_stack *view,float (*view_backing)[16],size_t view_capacity,
 const uint8_t gamma_curve[256])
{
 if(!owner || !view || !view_backing || !view_capacity || !gamma_curve)return 0;
 struct ssx3_renderer *r=&owner->renderer;
 r->clear_color_enabled=1;
 if(!ssx3_renderer_default_targets_open(r))return 0;
 r->globals->default_state.flags=0x02c00000u;
 r->globals->default_state.raster=0x00058014u;
 r->globals->default_state.sort_mode=0x10000000u;
 for(unsigned i=0;i<4;i++)r->globals->default_state.texture_id[i]=-1;
 r->frame_tail_callback=NULL;r->frame_tail_context=NULL;
 ssx3_renderer_occlusion_slots_initialize(r);
 /* 1C5EFF establishes the source tile-binding table before the palette.
  * Native keys point at owned semantic slots, with no SDK wrapper objects. */
 if(!ssx3_patch_tile_registry_open(&owner->patch_tiles))return 0;
 owner->patch_tiles.renderer=r;
 if(!ssx3_renderer_palette_storage_open(owner))return 0;
 if(!ssx3_renderer_mesh_strip_instances_open(r))return 0;
 if(!ssx3_renderer_buffer_group_storage_open(r))return 0;
 if(!ssx3_renderer_initialize_command_pools(r))return 0;
 ssx3_renderer_initialize_resource_wrappers(r);
 /* 1C67F1: the first consuming command must restore the standard transform. */
 r->alternate_transform_active=1;
 owner->current_display_mode=-1;
 ssx3_renderer_display_modes_initialize(r);
 if(!ssx3_renderer_reset_initial_display(owner))return 0;
 if(!ssx3_renderer_streams_open(r))return 0;
 ssx3_renderer_texture_table_initialize(r);
 if(!ssx3_renderer_initialize_camera(owner,view,view_backing,view_capacity))return 0;
 if(!ssx3_renderer_initialize_rotations(owner))return 0;
 if(!ssx3_renderer_initialize_pipeline_resources(r))return 0;
 if(!ssx3_renderer_initialize_device_services(r))return 0;
 if(!ssx3_renderer_owner_open_lock(owner))return 0;
 if(!ssx3_renderer_owner_open_effect_geometry(owner))return 0;
 if(!ssx3_renderer_sphere_initialize(r))return 0;
 return ssx3_renderer_gamma_initialize(r,gamma_curve);
}
