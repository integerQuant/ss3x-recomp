#ifndef SSX3_NATIVE_MUSIC_STREAM_H
#define SSX3_NATIVE_MUSIC_STREAM_H
#include "native_music_header.h"
#include "native_music_chunks.h"
#include "native_strm_owner.h"
#include "native_audio_eaxa.h"
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

struct ssx3_native_music_stream;
/* 190610/1932C0: the caller holds the real sound actor lock. */
int ssx3_native_music_stream_set_track_prebuffer(struct ssx3_native_music_stream *,uint32_t,int16_t);
/* The actual sound actor serializes stream, track and chunk operations.
 * The shared file channel and process callback queue outlive the stream. */
int ssx3_native_music_stream_open(struct ssx3_native_music_stream **,
 struct ssx3_native_file_channel *,struct ssx3_native_music_chunk_events *,size_t ring_capacity,
 unsigned track_capacity,size_t chunk_capacity);
/*190F80 external movie stream: borrow one already-routed STRM output.
 * The actual Source actor serializes the shared audio owner. The enclosing
 * movie retains STRM and its owned request until audio/decoder retirement. */
int ssx3_native_music_stream_attach(struct ssx3_native_music_stream **,
 struct ssx3_native_music_chunk_events *,struct ssx3_native_strm *,unsigned route,
 unsigned track_capacity,size_t chunk_capacity);
struct ssx3_native_music_stream_status { uint32_t active_tracks,first_track_handle,buffered_ms; };
struct ssx3_native_music_track_status { uint32_t state,elapsed_ms,remaining_ms,extra_ms; };
int ssx3_native_music_stream_track_status(struct ssx3_native_music_stream *,uint32_t,struct ssx3_native_music_track_status *);
void ssx3_native_music_stream_set_index(struct ssx3_native_music_stream *,uint8_t);
int ssx3_native_music_stream_status(struct ssx3_native_music_stream *,struct ssx3_native_music_stream_status *);
struct ssx3_native_music_queue_result { int native_error; int32_t game_result; uint32_t handle; bool committed; };
struct ssx3_native_music_queue_result ssx3_native_music_stream_queue_existing(
 struct ssx3_native_music_stream *,struct ssx3_native_strm_file_entry *,int32_t prebuffer_ms);
struct ssx3_native_music_queue_result ssx3_native_music_stream_queue_owned(struct ssx3_native_music_stream *,const char *,int32_t,int32_t);
struct ssx3_scene_backing;
struct ssx3_native_music_queue_result ssx3_native_music_stream_queue_memory(struct ssx3_native_music_stream *,struct ssx3_scene_backing *,size_t,int32_t);
int ssx3_native_music_stream_queue_file(struct ssx3_native_music_stream *,const char *,int32_t,int32_t prebuffer_ms);
/* 190150 consumes actual routed STRM chunks; a SCHl returns after its real
 * metadata has been captured and its segment returned. */
int ssx3_native_music_stream_pump(struct ssx3_native_music_stream *);
int ssx3_native_music_stream_has_tracks(const struct ssx3_native_music_stream *);
const struct ssx3_native_music_header *ssx3_native_music_stream_header(const struct ssx3_native_music_stream *);
/* Reference channel comes from actual native sound-voice allocation. */
int ssx3_native_music_stream_bind_channels(struct ssx3_native_music_stream *,int reference_channel);
/* 19B9E0 returns actual decoded sample count; a partial underflow zeroes
 * the unfilled requested tail exactly as the source does. */
/* 194150/1942B0 raw hardware-channel consumption. The caller pins any
 * returned segment across a real buffer write. */
int ssx3_native_music_stream_hardware_take(struct ssx3_native_music_stream *,unsigned,struct ssx3_native_music_chunk_view *,bool *);
int ssx3_native_music_stream_hardware_can_progress(struct ssx3_native_music_stream *,unsigned,uint32_t);
int ssx3_native_music_stream_hardware_progress(struct ssx3_native_music_stream *,unsigned,uint32_t);
int ssx3_native_music_stream_pull(struct ssx3_native_music_stream *,unsigned,float *,size_t,size_t *);
/* 1940F0/194370: drain actual sample work and callbacks while preserving
 * the stream and its file/ring owner for the next playback. */
int ssx3_native_music_stream_stop_playback(struct ssx3_native_music_stream *);
int ssx3_native_music_stream_stop_playback_continue(struct ssx3_native_music_stream *,struct ssx3_native_strm_retirement *);
/* 18FD80 after its real voice has stopped; keeps this stream reusable. */
int ssx3_native_music_stream_reset(struct ssx3_native_music_stream *);
int ssx3_native_music_stream_reset_owned(struct ssx3_native_music_stream *,bool *complete);
int ssx3_native_music_stream_reset_join_io(struct ssx3_native_music_stream *,bool *complete);
int ssx3_native_music_stream_playback_drained(const struct ssx3_native_music_stream *);
bool ssx3_native_music_stream_has_next_header(const struct ssx3_native_music_stream *);
int ssx3_native_music_stream_apply_next_header(struct ssx3_native_music_stream *);
int ssx3_native_music_stream_close_continue(struct ssx3_native_music_stream **,struct ssx3_native_file_result *,struct ssx3_native_strm_retirement *,bool join_io);
int ssx3_native_music_stream_reset_continue(struct ssx3_native_music_stream *,struct ssx3_native_strm_retirement *,bool join_io);
int ssx3_native_music_stream_close(struct ssx3_native_music_stream **,struct ssx3_native_file_result *);
int ssx3_native_music_stream_close_join_io(struct ssx3_native_music_stream **,struct ssx3_native_file_result *);
int ssx3_native_music_stream_reset_handoff_error(struct ssx3_native_music_stream *,struct ssx3_native_strm_retirement *);
#endif
