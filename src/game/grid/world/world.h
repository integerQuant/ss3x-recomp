#ifndef SSX3_NATIVE_GRID_WORLD_H
#define SSX3_NATIVE_GRID_WORLD_H
#include "grid/world/patch_publication.h"
#include "rendering/renderer/owner.h"
#include "services/io/strm_owner.h"
#include "services/process/grid_capacity.h"
#include "grid/objects/object.h"
#include "scene/patches/stream_asset.h"
#include "scene/patches/model_asset.h"
#include "scene/patches/material.h"
#include "grid/effects/texture.h"
#include "grid/motion/path.h"
#include "grid/resources/record12.h"
#include "grid/resources/record16.h"
#include "grid/resources/trigger_resource.h"
#include "grid/resources/light.h"
#include "grid/world/spatial_marker.h"
#include "grid/motion/curve_resource.h"
#include "grid/resources/sound_resource.h"
#include "grid/resources/property.h"
#include "grid/world/course_progress_scene.h"
#include "grid/avalanche/resource.h"
#include "scripts/player/marker_scene.h"
struct ssx3_course_progress;struct ssx3_player_course_trigger;struct ssx3_gameplay_world;
struct ssx3_scene_setting_actor;
struct ssx3_grid_metadata_parent;
struct ssx3_grid_collision_cache;
struct ssx3_player_track_identifiers;struct ssx3_ai_paths;struct ssx3_native_game_process_context;
struct ssx3_game_services_owner;struct ssx3_player_manager;
struct ssx3_grid_retirement_outcome {unsigned completed;int operation_error,cleanup_error;};
struct ssx3_grid_world_retirement;
/* The 1A56C0 stream owner outlives world unload/reload. All pacing calls
 * run on the serialized world actor; process and its loop outlive the loan. */
struct ssx3_grid_stream_pacing {
 struct ssx3_native_game_process_context *process;
 int32_t bytes_per_second;
 float interval,remaining;
 uint32_t previous_update;
 unsigned enabled;
};
int ssx3_grid_stream_pacing_open(struct ssx3_grid_stream_pacing *,struct ssx3_native_game_process_context *);
int ssx3_grid_stream_pacing_set_rate(struct ssx3_grid_stream_pacing *,int32_t);
int ssx3_grid_stream_pacing_close(struct ssx3_grid_stream_pacing *);
/* One actual 1A4640 child owns this collection array, shared collection and
 * spatial tree. The resource-use arrays are the real load-group owners. */
struct ssx3_grid_world {
 struct ssx3_render_world *world;
 unsigned danger_frame_borrowers;
 int source_error; /* first failed Source rendezvous during this load */
 struct ssx3_renderer_grid_scene scene;
 struct ssx3_world_resource_collection **categories;
 struct ssx3_world_resource_collection *shared;
 struct ssx3_scene_spatial_owner spatial;
 struct ssx3_scene_spatial_owner *spatial_owner;
 unsigned owns_spatial_publication;
 struct ssx3_world_resource_uses *groups;
 size_t group_count,category_count;
 size_t close_group,close_category;
 struct ssx3_grid_world_retirement *close_retirements;
 struct ssx3_grid_patch_retirement retirement;
 struct ssx3_grid_capacity *capacity;
 struct ssx3_grid_backend_context *backend_context;
 struct ssx3_grid_metadata_parent *metadata_parent;
 struct ssx3_grid_collision_cache *collision_cache;
 struct ssx3_course_progress *course_progress;
 struct ssx3_avalanche_owner *avalanche;
 struct ssx3_ai_paths *ai_paths;
 struct ssx3_native_game_process_context *track_process;
 struct ssx3_game_services_owner *track_services;
 const struct ssx3_player_track_identifiers *track_identifiers;
 struct ssx3_player_manager *track_manager;size_t track_pending;
 struct ssx3_player_script_markers *script_markers;
 const struct ssx3_player_track_identifiers *script_identifiers;
 struct ssx3_player_script_marker_retirement marker_retirement;
 struct ssx3_grid_object *retiring_object;
 struct ssx3_grid_stream_pacing *stream_pacing;
 struct ssx3_native_strm *stream;
 struct ssx3_native_strm_file_entry *stream_request;
 struct ssx3_native_strm_segment *stream_segment;
 unsigned segment_pinned,segment_returned,segment_decoded;
 struct ssx3_native_file_result stream_result;
 struct ssx3_grid_world_load *stream_load;
 unsigned char *stream_scratch,*record_bytes;
 size_t stream_group,scratch_size,scratch_cursor,record_size,record_read;
 uint32_t record_selector,records_remaining;
 uint8_t record_kind,header[8],header_used,record_existing,record_heap,record_admitted;
 uint16_t texture_base;
 int stream_error,close_error,group_retirement_error,consumed_retirement_error,operation_error;
 struct ssx3_scene_setting_actor *settings;
 void *retiring_setting;
 uint8_t retiring_setting_layer,retiring_setting_active;
 struct ssx3_patch_tile_asset *retiring_tile;
 uint32_t retiring_tile_selector;
 uint8_t retiring_tile_kind,retiring_tile_active,retiring_tile_detached;
 struct ssx3_grid_texture *retiring_texture;
 struct ssx3_grid_path *retiring_path;
 struct ssx3_grid_light *retiring_light;
 struct ssx3_grid_spatial_marker *retiring_spatial_marker;
 struct ssx3_grid_curve_instance *retiring_curve_instance;
 struct ssx3_grid_sound_resource *retiring_sound_resource;
 struct ssx3_native_sound_process *sound_process;size_t sound_pending;int sound_retirement_error;
 struct ssx3_grid_property_record *retiring_property;
 struct ssx3_grid_property_caches *property_caches;
 struct ssx3_grid_record12 *retiring_record12;
 struct ssx3_world_resource_uses *cleanup_uses;
 unsigned closing,cache_reset,close_dependents_ready;
};
struct ssx3_grid_occlusion_volume;
struct ssx3_grid_world_load {
 struct ssx3_grid_trigger_load trigger;
 struct ssx3_course_load course;
 struct ssx3_grid_avalanche_load avalanche;
 struct ssx3_player_script_marker_load marker;
 struct ssx3_grid_patch_load patch;
 struct ssx3_world_resource_pending material,model,object,path,record12,record16,light,property,occlusion,spatial_marker,curve,curve_instance,sound,track;
 void *track_record;int track_error;unsigned track_started,track_counted;
 struct ssx3_grid_occlusion_volume *occlusion_owner;
 struct ssx3_grid_property_record *property_owner;int property_error;
 struct ssx3_grid_light *light_owner;
 struct ssx3_grid_spatial_marker *spatial_marker_owner;
 struct ssx3_grid_curve_resource *curve_owner;
 struct ssx3_grid_curve_instance *curve_instance_owner;
 struct ssx3_grid_sound_resource *sound_owner;int sound_error;unsigned sound_counted;
 struct ssx3_grid_path *path_owner;
 struct ssx3_grid_record12 *record12_owner;int record12_error;
 struct ssx3_grid_record16 *record16_owner;int record16_error;
 struct ssx3_grid_object *object_owner;
 struct ssx3_patch_material *material_owner;
 struct ssx3_patch_model_asset *model_owner;
 struct ssx3_world_resource_pending texture;
 struct ssx3_grid_texture *texture_owner;
 struct ssx3_world_resource_pending normals;
 struct ssx3_renderer_grid_normals *normal_owner;
 struct ssx3_world_resource_pending setting;
 void *setting_owner;
 uint8_t setting_layer,setting_published,setting_empty;
 struct ssx3_world_resource_pending tile;
 struct ssx3_patch_tile_asset *tile_owner;
 uint32_t tile_selector;
 uint32_t tile_normal_selector;
 uint8_t tile_kind,tile_published,tile_normal_resolved;
};
int ssx3_grid_world_open(struct ssx3_grid_world *,struct ssx3_render_world *,size_t,size_t);
int ssx3_grid_world_open_borrowed_spatial(struct ssx3_grid_world *,struct ssx3_render_world *,struct ssx3_scene_spatial_owner *,size_t,size_t);
/* Called by the actual spatial owner after its world and query borrowers retire. */
int ssx3_grid_spatial_owner_close(struct ssx3_scene_spatial_owner *);
/* The process-owned 1A7520 context must remain live until this world retires. */
/* Source FD390 Sound owner borrowed until real group/resource retirement. */
int ssx3_grid_world_bind_ai_paths(struct ssx3_grid_world *,struct ssx3_native_game_process_context *,
 struct ssx3_game_services_owner *,const struct ssx3_player_track_identifiers *,struct ssx3_player_manager *);
/* The World may load AIPaths before CCD0E publishes Manager. Transfer its
 * subsequent replacement callback to that real Manager until retirement. */
int ssx3_grid_world_attach_track_manager(struct ssx3_grid_world *,struct ssx3_player_manager *);
int ssx3_grid_world_detach_track_manager(struct ssx3_grid_world *,struct ssx3_player_manager *);
int ssx3_grid_world_unbind_ai_paths(struct ssx3_grid_world *);
int ssx3_grid_world_bind_sound(struct ssx3_grid_world *,struct ssx3_native_sound_process *);
int ssx3_grid_world_unbind_sound(struct ssx3_grid_world *);
int ssx3_grid_world_bind_property_caches(struct ssx3_grid_world *,struct ssx3_grid_property_caches *);
int ssx3_grid_world_bind_course_progress(struct ssx3_grid_world *,struct ssx3_course_progress *);
int ssx3_grid_world_bind_script_markers(struct ssx3_grid_world *,struct ssx3_player_script_markers *,const struct ssx3_player_track_identifiers *);
int ssx3_grid_world_unbind_script_markers(struct ssx3_grid_world *);
int ssx3_grid_world_bind_backend(struct ssx3_grid_world *,struct ssx3_grid_backend_context *);
int ssx3_grid_world_bind_metadata_parent(struct ssx3_grid_world *,struct ssx3_grid_metadata_parent *);
/* Actual 1A2570 process cache, retained through world and actor retirement. */
int ssx3_grid_world_bind_collision_cache(struct ssx3_grid_world *,struct ssx3_grid_collision_cache *);
int ssx3_grid_world_open_category(struct ssx3_grid_world *,unsigned,const int16_t[SSX3_WORLD_RESOURCE_TYPES]);
int ssx3_grid_world_open_shared(struct ssx3_grid_world *,const int16_t[SSX3_WORLD_RESOURCE_TYPES]);
int ssx3_grid_world_open_group(struct ssx3_grid_world *,size_t,size_t);
/* 1A3B96: the section actor publishes state 5 before this call, after the
 * section's actual group completion; failure does not undo that store. */
int ssx3_grid_world_category_ready(struct ssx3_grid_world *,unsigned category);
int ssx3_grid_world_close_category(struct ssx3_grid_world *,unsigned category);
int ssx3_grid_world_bind_settings(struct ssx3_grid_world *,struct ssx3_scene_setting_actor *);
int ssx3_grid_world_retire_group_continue(struct ssx3_grid_world *,size_t,int *);
int ssx3_grid_world_retire_group(struct ssx3_grid_world *,size_t);
int ssx3_grid_world_set_stream_rate(struct ssx3_grid_world *,int32_t);
/* CBD94/CBDC2: caller supplies the real GameModule readiness branch. */
int ssx3_grid_world_set_stream_pacing(struct ssx3_grid_world *,int enabled);
int ssx3_grid_world_stream_open(struct ssx3_grid_world *,struct ssx3_native_file_channel *);
int ssx3_grid_world_stream_begin(struct ssx3_grid_world *,size_t,const char *,int32_t,uint32_t,uint16_t);
int ssx3_grid_world_stream_pump(struct ssx3_grid_world *);
int ssx3_grid_world_stream_cancel(struct ssx3_grid_world *);
/* Input is an admitted actual record. Kinds 0, 1, 2, 3, 6, 8, 9, 10, 12, 13, 15, 16, 23, 24 and 26 publish
 * native owners; kind 12 subtype 3 and other kinds fail explicitly. */
int ssx3_grid_world_load(struct ssx3_grid_world *,struct ssx3_grid_world_load *,
 size_t,uint8_t,uint32_t,const void *,size_t,uint16_t);
int ssx3_grid_world_load_close(struct ssx3_grid_world *,struct ssx3_grid_world_load *);
/* Source actor joins all active operations before close. The world destructor
 * resets its real renderer cache before releasing category resources. */
int ssx3_grid_world_close_continue(struct ssx3_grid_world *,struct ssx3_grid_retirement_outcome *);
int ssx3_grid_world_unload_continue(struct ssx3_grid_world *,struct ssx3_native_strm **,unsigned char **,struct ssx3_grid_retirement_outcome *);
int ssx3_grid_world_close(struct ssx3_grid_world *,int *retired_error);
/* 1A5100 retains the embedded stream across an actual unload/reload. */
int ssx3_grid_world_unload(struct ssx3_grid_world *,struct ssx3_native_strm **,
 unsigned char **scratch,int *retired_error);
#endif
