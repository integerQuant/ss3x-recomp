#ifndef SSX3_NATIVE_MAP_TEXTURES_H
#define SSX3_NATIVE_MAP_TEXTURES_H
#include "native_file_channel.h"
#include "native_texture_table.h"
#include <stddef.h>
#include <stdint.h>

/* Original title data decoded once. No executable span or serialized pointer
 * is retained by ordinary map requests. */
struct ssx3_course_descriptor { int32_t key;char name[20];uint32_t tail[5]; };
struct ssx3_map_texture_catalog {
 char peak[4][64];
 struct ssx3_course_descriptor maps[22];
};
int ssx3_map_texture_catalog_decode(struct ssx3_map_texture_catalog *,const void *,size_t);
struct ssx3_native_async_file_load;
struct ssx3_map_texture_slot {
 char path[256];
 unsigned char *bytes;
 size_t capacity,received;
 struct ssx3_native_async_file_load *load;
 struct ssx3_native_file *failed_file;
 int32_t texture,state,retire_after;
 uint8_t asynchronous;
 /* Real in-flight completion/upload progress, retained across native failure. */
 unsigned publish_pending;
 int native_error;
 /* Native Source owner of a slot selected before later service callbacks. */
 const void *reservation;
 struct ssx3_native_file_result file_result;
 struct ssx3_texture_load_outcome texture_result;
};
struct ssx3_map_textures {
 struct ssx3_native_file_channel *files;
 struct ssx3_renderer *renderer;
 const struct ssx3_map_texture_catalog *catalog;
 const int32_t *live_priority;
 struct ssx3_native_file_provider *archive;
 struct ssx3_map_texture_slot slots[5];
 struct ssx3_native_file_result file_result;
 unsigned initialized,executing;
};
/* 71310/71370 at E1E23: the Source actor owns the slots. Renderer, native
 * file service, catalog and priority storage outlive their actual consumers.
 * Partial open remains owned through *out. No game state is started here. */
int ssx3_map_textures_open(struct ssx3_map_textures **,struct ssx3_native_file_channel *,
 struct ssx3_renderer *,const struct ssx3_map_texture_catalog *,const int32_t *);
/* 713B0/713D0/713F0 retain the actual meaningful signed game values. */
int32_t ssx3_map_texture_state(const struct ssx3_map_textures *,unsigned);
int ssx3_map_texture_set_state(struct ssx3_map_textures *,unsigned,int32_t);
int32_t ssx3_map_texture_find_idle(const struct ssx3_map_textures *);
int ssx3_map_texture_reserve(struct ssx3_map_textures *,const void *owner,int32_t *slot);
int ssx3_map_texture_unreserve(struct ssx3_map_textures *,const void *owner,unsigned slot);
/* 71530/71580/715D0: queue mountain, peak or actual kind-10 map key. The
 * kind-10 lazy service call must have occurred at its original caller before
 * queue_map; a missing map name is an explicit invalid source input. */
int ssx3_map_texture_queue_mountain(struct ssx3_map_textures *,unsigned,uint8_t);
int ssx3_map_texture_queue_peak(struct ssx3_map_textures *,unsigned,unsigned,uint8_t);
int ssx3_map_texture_queue_mountain_owned(struct ssx3_map_textures *,const void *owner,unsigned,uint8_t);
int ssx3_map_texture_queue_peak_owned(struct ssx3_map_textures *,const void *owner,unsigned,unsigned,uint8_t);
int ssx3_map_texture_queue_map_owned(struct ssx3_map_textures *,const void *owner,int32_t,unsigned,uint8_t);
int ssx3_map_texture_queue_map(struct ssx3_map_textures *,int32_t,unsigned,uint8_t);
/* 71700 consumes actual renderer frame_number (virtual 1C32B0), never a
 * host timer or fabricated frame. Source serializes update and all mutations. */
int ssx3_map_textures_update(struct ssx3_map_textures *);
/* 71640/71800 join a pending read, or schedule the real 14-frame retirement. */
int ssx3_map_texture_release(struct ssx3_map_textures *,unsigned);
int ssx3_map_texture_release_owned(struct ssx3_map_textures *,const void *owner,unsigned);
int ssx3_map_textures_release_all(struct ssx3_map_textures *);
/* 71410: call only after pending readers have joined. Removes actual table
 * images before releasing their retained CPU bytes. */
int ssx3_map_textures_reset(struct ssx3_map_textures *);
/* 71340 at E213D only unmounts the archive and destroys this owner. Earlier
 * game/UI cleanup has retired slots before the renderer itself is destroyed;
 * this operation does not dereference a retired renderer borrow. */
int ssx3_map_textures_close(struct ssx3_map_textures **);
#endif
