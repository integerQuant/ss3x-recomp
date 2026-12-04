#ifndef SSX3_NATIVE_HIGH_STREAM_H
#define SSX3_NATIVE_HIGH_STREAM_H
#include "native_sound_cancel_outcome.h"
#include "native_audio_event.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_low_stream;
struct ssx3_audio_stream_registry;
struct ssx3_audio_channel_actor;
struct ssx3_script_sound_registry;
struct ssx3_native_file_result;
struct ssx3_scene_backing;
struct ssx3_sound_device;
struct ssx3_native_game_scheduler;
/* One actual process 343268 table, distinct from MIDI and device channels.
 * All operations are serialized by the genuine high-level sound actor. */
struct ssx3_high_stream;
/* banks borrows the actual shared process registry and must outlive every
 * published manual stream and its serialized callback traversal. */
struct ssx3_high_stream_table {struct ssx3_high_stream *slots[24];struct ssx3_script_sound_registry *banks;
 /* Borrowed address of the actual published sound context's +5E35 value. */
 const uint8_t *volume_enabled;};
/* 1056E0/105720/105770: the distinct process manual-event table. The
 * callback borrows payload through its synchronous invocation. */
struct ssx3_manual_stream_event {
 int32_t key, bank_handle, stream_handle;
 void *payload;
 int32_t enabled, priority;
};
typedef void (*ssx3_manual_stream_retire)(void *payload);
struct ssx3_manual_stream_events {
 struct ssx3_manual_stream_event slots[24];
 ssx3_manual_stream_retire retire;
};
/* Three independently mutable values in the real 105DD0 track traversal. */
struct ssx3_high_stream_track {int32_t length,handle,progress;};
void ssx3_manual_stream_events_init(struct ssx3_manual_stream_events *);
/* 105500 installs 1054D0 -> 153E80/201B50 for these real heap owners. */
void ssx3_manual_stream_use_owned_heap(struct ssx3_manual_stream_events *);
/* 105500 clears the high-stream table and only four fields of each manual
 * record. A real retained low-stream owner must first be retired. */
int ssx3_high_stream_tables_reset(struct ssx3_high_stream_table *,struct ssx3_manual_stream_events *);
int32_t ssx3_manual_stream_find(const struct ssx3_manual_stream_events *,int32_t stream,int32_t key);
int32_t ssx3_manual_stream_assign(struct ssx3_manual_stream_events *,int32_t stream,int32_t key,int32_t bank);
/* 105A00's manual branch: callbacks run before each actual slot reset, and
 * the scan restarts after each callback to observe reentrant mutations. */
int ssx3_high_stream_remove_manual(struct ssx3_high_stream_table *,struct ssx3_manual_stream_events *,int32_t handle);
struct ssx3_high_stream {
 struct ssx3_high_stream_table *table;
 struct ssx3_native_low_stream *low_stream;
 struct ssx3_audio_stream_registry *registry;
 struct ssx3_audio_event_request event;
 /* Caller-owned native tracks; original 1058D0 sets only each handle to -1. */
 struct ssx3_high_stream_track *tracks;size_t track_capacity,track_count;
 char name[12];
 int32_t low_handle,second_handle,third_handle,selected_handle;
 int32_t retained_low_slot;
 int32_t published_slot; /* remains available even if lower creation failed */
 int32_t elapsed,volume; /* +10 retains the last send lane; not a clock. */
 struct ssx3_scene_backing *memory;
 size_t memory_offset,memory_size;
 uint32_t saved_factor;
 /* Actual 105DD0/106070 live-query results, distinct from playback controls. */
 int32_t status,position,duration,progress,total,voice_priority,finished;
 uint8_t manual,flag_one,track_count_byte;
};
/* 1058D0 publication/initialization prefix. Caller retains both allocations.
 * The game result is the real slot or -13 if full; native errors are separate.
 * Remaining 190590 effects are NOT done. */
int ssx3_high_stream_publish(struct ssx3_high_stream_table *,struct ssx3_high_stream *,
 const char *name,const struct ssx3_audio_event_request *,size_t tracks,int32_t *game_result);
/* The nonpositive lower-size branch of 1058D0 has no low-level stream. */
int ssx3_high_stream_finish_manual(struct ssx3_high_stream_table *,int32_t slot);
int ssx3_high_stream_start_manual(struct ssx3_high_stream_table *,struct ssx3_high_stream *,
 const char *,const struct ssx3_audio_event_request *,size_t tracks,int32_t *game_result);
/* 1058D0 direct branch. Workspace remains borrowed through real retirement;
 * native failure and the signed game result are independent. */
int ssx3_high_stream_start_direct(struct ssx3_high_stream_table *,struct ssx3_high_stream *,
 struct ssx3_audio_stream_registry *,const char *,const struct ssx3_audio_event_request *,
 size_t tracks,unsigned chunks,void *workspace,size_t workspace_bytes,int32_t *game_result);
int ssx3_high_stream_remove_direct_continue(struct ssx3_high_stream_table *,int32_t,struct ssx3_native_file_result *,struct ssx3_sound_cancel_outcome *);
int ssx3_high_stream_remove_direct(struct ssx3_high_stream_table *,int32_t slot,
 struct ssx3_native_file_result *);
/* 105DD0(1): invalidate the actual live slots under the shared sound lock. */
int ssx3_high_stream_invalidate(struct ssx3_high_stream_table *,struct ssx3_audio_channel_actor *);
/* 105DD0(0), direct-stream operation for a live entry. The caller holds the
 * shared recursive sound lock; all queries use its real stream registry. */
int ssx3_high_stream_refresh_direct(struct ssx3_high_stream *);
/* 105B10's direct-stream output pair comes from the last live track query. */
int ssx3_high_stream_timing(struct ssx3_high_stream *,struct ssx3_audio_channel_actor *,int32_t *,int32_t *);
/* The source's 105DD0(0) visits every live slot, in physical order. */
int ssx3_high_stream_refresh_all(struct ssx3_high_stream_table *,struct ssx3_audio_channel_actor *);
/* 106310: save the live event factor on pause and send zero; resume sends
 * the saved low 16 bits. Caller owns the high-stream table and actor. */
int ssx3_high_stream_pause_attempt(struct ssx3_high_stream *,struct ssx3_audio_channel_actor *,int pause,int *completed);
int ssx3_high_stream_pause(struct ssx3_high_stream *,struct ssx3_audio_channel_actor *,int pause);
int ssx3_high_stream_stop(struct ssx3_high_stream *,struct ssx3_audio_channel_actor *,int *completed);
int ssx3_high_stream_set_volume(struct ssx3_high_stream *,struct ssx3_audio_channel_actor *,int32_t,int32_t *game_result);
int ssx3_high_stream_set_level(struct ssx3_high_stream *,struct ssx3_audio_channel_actor *,int8_t,int32_t *game_result);
int ssx3_high_stream_set_send(struct ssx3_high_stream *,struct ssx3_audio_channel_actor *,int8_t lane,int8_t value,int32_t *game_result);
/* 1065E0's direct-file branch. A committed lower track is published in the
 * real high-level history even if a later native synchronization fails. */
int ssx3_high_stream_queue_file(struct ssx3_high_stream *,const char *path,
 int32_t offset,int32_t prebuffer_ms,int32_t length,int reset,
 int32_t *game_result);
int ssx3_high_stream_bind_memory(struct ssx3_high_stream *,struct ssx3_scene_backing *,size_t offset,size_t size);
int ssx3_high_stream_queue_memory(struct ssx3_high_stream *,size_t offset,int32_t prebuffer_ms,int32_t length,int reset,int32_t *game_result);
/* 1060C0 samples the actual scheduler at the call site. */
uint32_t ssx3_high_stream_clock_ms(const struct ssx3_native_game_scheduler *,int32_t frequency);
/* 1065E0 manual branch. selection contains game bank/instrument selectors,
 * not an address. Device, event table, scheduler and tracks remain live. */
int ssx3_high_stream_queue_manual(struct ssx3_high_stream *,struct ssx3_manual_stream_events *,
 struct ssx3_sound_device *,const struct ssx3_native_game_scheduler *,int32_t frequency,
 uint32_t selection,int32_t step,int32_t length,int32_t *game_result);
/* 105690: remove every actual slot pointing to this owner. This does not
 * terminate a low stream: its real 105A00 caller performs that first. */
void ssx3_high_stream_unpublish(struct ssx3_high_stream_table *,struct ssx3_high_stream *);
#endif
