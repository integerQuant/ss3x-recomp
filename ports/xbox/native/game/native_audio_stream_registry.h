#ifndef SSX3_NATIVE_AUDIO_STREAM_REGISTRY_H
#define SSX3_NATIVE_AUDIO_STREAM_REGISTRY_H
#include "native_audio_event.h"
#include "native_music_stream.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_sound_device;
struct ssx3_audio_channel_actor;
struct ssx3_native_music_voice;
struct ssx3_audio_stream_slot {
 struct ssx3_native_music_stream *stream;
 struct ssx3_native_music_voice *voice;
 struct ssx3_audio_event_request event;
 unsigned operations,retiring,reset_pending,starting,voice_bound,transition_pending;
 unsigned reset_stage;
 int retirement_error,retirement_operation_error,reset_error,reset_operation_error;
};
struct ssx3_audio_stream_registry {
 struct ssx3_sound_device *device;
 struct ssx3_audio_channel_actor *actor;
 struct ssx3_native_file_channel *files;
 struct ssx3_native_music_chunk_events *events;
 struct ssx3_audio_stream_slot *slots;
 size_t capacity,shutdown_cursor;
 unsigned installed,shutdown_active,shutdown_complete,shutdown_started;
 int shutdown_operation_error,shutdown_cleanup_error;
};
struct ssx3_audio_stream_result {
 int32_t game_handle,retained_slot;
 int native_error;
 unsigned committed;
};
int ssx3_audio_stream_registry_open(struct ssx3_audio_stream_registry *,struct ssx3_sound_device *,
 struct ssx3_audio_channel_actor *,struct ssx3_native_file_channel *,
 struct ssx3_native_music_chunk_events *,size_t);
/* Source caller owns the event. Native storage is copied at publication. */
struct ssx3_audio_stream_result ssx3_audio_stream_create(struct ssx3_audio_stream_registry *,
 const struct ssx3_audio_event_request *,unsigned track_count,unsigned chunk_count,void *workspace,size_t workspace_bytes);
/*190F80: native caller attaches the actual movie's routed audio STRM.
 * Parent retains STRM/request until this stream and its callbacks retire. */
struct ssx3_audio_stream_result ssx3_audio_stream_attach(struct ssx3_audio_stream_registry *,
 const struct ssx3_audio_event_request *,unsigned tracks,unsigned chunks,
 struct ssx3_native_strm *,unsigned route);
struct ssx3_audio_stream_query_result {
 uint32_t active_tracks,first_track_handle,buffered_ms;
 int32_t game_result;int native_error;
};
struct ssx3_audio_track_query_result {
 int32_t state,elapsed_ms,remaining_ms,extra_ms,game_result;int native_error;
};
struct ssx3_audio_track_query_result ssx3_audio_stream_track_query(struct ssx3_audio_stream_registry *,int32_t);
struct ssx3_audio_stream_query_result ssx3_audio_stream_query(struct ssx3_audio_stream_registry *,int32_t);
struct ssx3_audio_stream_priority_result { int32_t game_result;int native_error; };
struct ssx3_audio_stream_priority_result ssx3_audio_stream_priority(struct ssx3_audio_stream_registry *,int32_t);
struct ssx3_native_music_voice_gain_snapshot;
int ssx3_audio_stream_live_gain(struct ssx3_audio_stream_registry *,int32_t,struct ssx3_native_music_voice_gain_snapshot *);
struct ssx3_audio_stream_queue_result { int32_t game_result,retained_handle;int native_error;unsigned committed; };
struct ssx3_audio_stream_queue_result ssx3_audio_stream_queue_existing(struct ssx3_audio_stream_registry *,
 int32_t,struct ssx3_native_strm_file_entry *,int32_t prebuffer);
struct ssx3_audio_stream_queue_result ssx3_audio_stream_queue(struct ssx3_audio_stream_registry *,int32_t,const char *,int32_t,int32_t);
struct ssx3_scene_backing;
struct ssx3_audio_stream_queue_result ssx3_audio_stream_queue_memory(struct ssx3_audio_stream_registry *,int32_t,struct ssx3_scene_backing *,size_t,int32_t);
struct ssx3_audio_stream_mutation_result { int32_t game_result;int native_error;unsigned committed,completed; };
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_track_prebuffer(struct ssx3_audio_stream_registry *,int32_t,int16_t);
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_factor(struct ssx3_audio_stream_registry *,int32_t,int32_t);
/*190AF0 stores both actual event words before updating an existing physical
 * voice. A later native error retains the committed event for retry/reuse. */
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_pan(struct ssx3_audio_stream_registry *,int32_t,int32_t,int32_t);
/*18F670 stores the actual event byte, divides source milliseconds by10,
 * and installs the Q16 physical-channel ramp; no immediate-volume shortcut. */
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_filter(struct ssx3_audio_stream_registry *,int32_t,int32_t cutoff);
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_ramp_volume(struct ssx3_audio_stream_registry *,int32_t,int32_t milliseconds,int32_t target);
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_volume(struct ssx3_audio_stream_registry *,int32_t,int32_t);
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_level(struct ssx3_audio_stream_registry *,int32_t,int8_t);
struct ssx3_audio_stream_mutation_result ssx3_audio_stream_set_send(struct ssx3_audio_stream_registry *,int32_t,int8_t index,int8_t value);
int ssx3_audio_stream_start_voice(struct ssx3_audio_stream_registry *,int32_t,uint16_t,uint8_t,uint16_t);
int ssx3_audio_stream_reset(struct ssx3_audio_stream_registry *,int32_t);
struct ssx3_audio_stream_reset_result { int native_error,operation_error,cleanup_error; unsigned completed,admitted,pending_io; };
struct ssx3_audio_stream_reset_result ssx3_audio_stream_reset_attempt(struct ssx3_audio_stream_registry *,int32_t);
struct ssx3_audio_stream_reset_result ssx3_audio_stream_reset_join_io(struct ssx3_audio_stream_registry *,int32_t);
struct ssx3_audio_stream_remove_result { int native_error,operation_error,cleanup_error; int32_t game_result; unsigned retired,absent,pending_io; };
struct ssx3_audio_stream_remove_result ssx3_audio_stream_remove(struct ssx3_audio_stream_registry *,int32_t,struct ssx3_native_file_result *);
struct ssx3_audio_stream_remove_result ssx3_audio_stream_remove_join_io(struct ssx3_audio_stream_registry *,int32_t,struct ssx3_native_file_result *);
/* 190340: retire each currently published stream in physical order. */
int ssx3_audio_stream_registry_shutdown_continue(struct ssx3_audio_stream_registry *,struct ssx3_native_file_result *,struct ssx3_native_strm_retirement *);
int ssx3_audio_stream_registry_shutdown(struct ssx3_audio_stream_registry *,struct ssx3_native_file_result *);
int ssx3_audio_stream_registry_close(struct ssx3_audio_stream_registry *);
int ssx3_audio_stream_reset_handoff_error(struct ssx3_audio_stream_registry *,int32_t,struct ssx3_native_strm_retirement *);
#endif
