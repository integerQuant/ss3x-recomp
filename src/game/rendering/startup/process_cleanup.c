#include "rendering/startup/process_cleanup.h"
#include "rendering/renderer/owner.h"
#include "rendering/buffers/targets.h"
#include "rendering/renderer/resources.h"
#include "rendering/textures/texture_table.h"
#include "rendering/buffers/buffer_group_storage.h"
#include "scene/mesh/secondary_pool.h"
#include "player/presentation/animated_variant_pool.h"
#include "rendering/geometry/sphere.h"
/* The original owning lifecycle calls destruction after its real actor and
 * command readers stop. The host leases have explicit, retryable releases. */
int ssx3_renderer_process_cleanup(struct ssx3_renderer_owner **slot)
{
 if(!slot||!*slot)return 1;
 struct ssx3_renderer_owner *owner=*slot;struct ssx3_renderer *r=&owner->renderer;
 if(owner->crowd2d_model_borrowers||owner->commands.traversal_depth)return 0;
 if(!ssx3_renderer_default_targets_close(r))return 0;
 if(r->target_slots==r->owned_target_slots)for(size_t i=0;i<r->target_slot_count;i++)ssx3_renderer_texture_release_reader(&r->target_slots[i].target_hold);
 r->target_slot_count=0;
 if(!ssx3_renderer_texture_table_close(r))return 0;
 if(!ssx3_renderer_streams_close(r))return 0;
 if(!ssx3_renderer_owner_close_effect_geometry(owner))return 0;
 if(!ssx3_renderer_buffer_group_storage_close(r))return 0;
 ssx3_renderer_palette_storage_close(owner);
 ssx3_renderer_mesh_secondary_pools_close(r);
 ssx3_renderer_animated_points_variant_pools_close(r);
 ssx3_native_sphere_close(&owner->world->sphere);
 return ssx3_renderer_owner_free_storage(slot);
}
