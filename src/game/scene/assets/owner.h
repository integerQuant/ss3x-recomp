#ifndef SSX3_NATIVE_SCENE_ASSET_OWNER_H
#define SSX3_NATIVE_SCENE_ASSET_OWNER_H
#include "services/io/async_file_load.h"
#include "services/io/scene_backing.h"
#include <stddef.h>
#include <stdint.h>
/* One native owner for the actual 71EA0 data allocation and live request.
 * The surrounding asset manager owns paths, live-use markers and time stamps. */
struct ssx3_scene_asset_entry {
 char path[256];
 struct ssx3_scene_backing *backing;
 unsigned char *bytes;
 uint32_t allocation_size;
 uint32_t state;
 uint8_t async_active;
 int32_t related_index;
 uint32_t use_marker;
 uint32_t last_use;
 struct ssx3_native_async_file_load *operation;
 struct ssx3_native_file *sync_file;
 int sync_priority;
};
struct ssx3_scene_asset_manager {
 struct ssx3_native_file_channel *channel;
 struct ssx3_scene_asset_entry groups[10][256];
 uint32_t allocation_bytes;
 uint32_t async_load_count;
 uint32_t group_sequence[10];
 struct ssx3_native_file_result last_failure;
};
/* 72580: initialize source-owned entry fields and group sequences. The
 * process lookup-manager construction remains a separate real owner join. */
void ssx3_scene_asset_manager_initialize(struct ssx3_scene_asset_manager *);
/* 71FA0: retain the actual selected slot even if starting its file fails.
 * reset_age corresponds to the source's fifth argument; queued requests
 * with reset_age zero start immediately when no async request is active. */
int ssx3_scene_asset_request(struct ssx3_scene_asset_manager *,struct ssx3_native_file_channel *,unsigned group,const char *path,
 int32_t related,int reset_age,const int32_t *live_priority,int *index,int *native_error);
/* 71B30. Return means that actual evictions did not fail; original control
 * flow may return while still above the limit if no victim exists. All
 * entries and use markers are admitted by the owning asset manager. */
int ssx3_scene_asset_evict_for_allocation(struct ssx3_scene_asset_manager *,unsigned group,uint32_t requested);
/* 71CF0: forced eviction attempts to release the requested byte count;
 * a successful return means actual evictions did not fail, not that a victim
 * existed or that the requested byte count was met. */
int ssx3_scene_asset_force_evict(struct ssx3_scene_asset_manager *,unsigned group,uint32_t requested);
/* 71EA0 after its actual 179800 path-info query. It performs eviction and
 * allocation before reloading the entry's live async selection. */
int ssx3_scene_asset_start_admitted(struct ssx3_scene_asset_manager *,
 struct ssx3_native_file_channel *,unsigned group,unsigned index,uint32_t file_size,const int32_t *live_priority);
/* 71A90 joins the existing 175FF0 operation without cancellation before releasing bytes. On an
 * incomplete join the owner retains its operation and backing for retry. */
int ssx3_scene_asset_evict(struct ssx3_scene_asset_manager *,unsigned group,unsigned index);
#endif
