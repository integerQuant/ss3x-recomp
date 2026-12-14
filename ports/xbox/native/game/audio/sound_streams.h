#ifndef SSX3_NATIVE_SOUND_STREAMS_H
#define SSX3_NATIVE_SOUND_STREAMS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_strm_retirement;
struct ssx3_sound_stream;struct ssx3_native_music_voice_gain_snapshot;
struct ssx3_audio_stream_registry;
struct ssx3_audio_event_request;
struct ssx3_audio_stream_queue_result;
struct ssx3_audio_stream_query_result;
struct ssx3_audio_track_query_result;
struct ssx3_audio_stream_mutation_result;
/* The 11B120 sound stream owner. Live stream creation and its 11ACE0
 * destruction remain unadmitted until their file/audio owners are joined. */
struct ssx3_sound_streams {
 struct ssx3_sound_stream **items;
 size_t count;
 size_t update_cursor,close_cursor;unsigned update_in_progress,close_started,close_active;
 int close_operation_error,close_error,update_error,update_abort_error;unsigned update_aborting,update_reset_active,update_running;
};
int ssx3_sound_streams_construct(struct ssx3_sound_streams *,size_t);
/* 11B8E0/11B5E0 creates the lower eight-track, 300-chunk stream with
 * its real source workspace and retains an actual partially published slot. */
int ssx3_sound_streams_open_speech(struct ssx3_sound_streams *,size_t,struct ssx3_audio_stream_registry *,const struct ssx3_audio_event_request *,int8_t base_volume,float *live_volume,size_t extra_bytes);
/* 11AD20 retains the real index-only BIG directory for later sample lookup. */
int ssx3_sound_streams_set_bigfile(struct ssx3_sound_streams *,size_t,const char *,const int *live_priority);
/* 11B000/18FD60: real directory lookup and lower stream insertion. */
int ssx3_sound_streams_queue_sample(struct ssx3_sound_streams *,size_t,const char *,int32_t offset,int32_t prebuffer,struct ssx3_audio_stream_queue_result *);
int ssx3_sound_streams_live_gain(struct ssx3_sound_streams *,size_t,struct ssx3_native_music_voice_gain_snapshot *);
int ssx3_sound_streams_query(struct ssx3_sound_streams *,size_t,struct ssx3_audio_stream_query_result *);
int ssx3_sound_streams_first_track_query(struct ssx3_sound_streams *,size_t,struct ssx3_audio_track_query_result *);
int ssx3_sound_streams_track_query(struct ssx3_sound_streams *,size_t,int32_t,struct ssx3_audio_track_query_result *);
int ssx3_sound_stream_retain_slot(struct ssx3_sound_streams *,size_t,struct ssx3_sound_stream **);
/* The caller holds the stream registry's audio actor. A live loan prevents
 * lower stream retirement until the actual consumer releases it. */
int ssx3_sound_stream_retain_live_slot(struct ssx3_sound_streams *,size_t,struct ssx3_sound_stream **);
void ssx3_sound_stream_release_live(struct ssx3_sound_stream *);
int ssx3_sound_stream_query(struct ssx3_sound_stream *,struct ssx3_audio_stream_query_result *);
int ssx3_sound_stream_first_track_query(struct ssx3_sound_stream *,struct ssx3_audio_track_query_result *);
int ssx3_sound_stream_release_track(struct ssx3_sound_stream *,int32_t,struct ssx3_audio_stream_mutation_result *);
int ssx3_sound_stream_bind_volume(struct ssx3_sound_stream *,float *);
void ssx3_sound_stream_release(struct ssx3_sound_stream *);
int ssx3_sound_stream_track_query(struct ssx3_sound_stream *,int32_t,struct ssx3_audio_track_query_result *);
int ssx3_sound_stream_set_base_volume(struct ssx3_sound_stream *,int32_t);
int ssx3_sound_stream_set_pan(struct ssx3_sound_stream *,int32_t,int32_t,struct ssx3_audio_stream_mutation_result *);
int ssx3_sound_stream_set_factor(struct ssx3_sound_stream *,int32_t,struct ssx3_audio_stream_mutation_result *);
int ssx3_sound_stream_reset_continue(struct ssx3_sound_stream *,struct ssx3_native_strm_retirement *);
int ssx3_sound_streams_close_one_continue(struct ssx3_sound_streams *,size_t,struct ssx3_native_strm_retirement *);
int ssx3_sound_streams_close_continue(struct ssx3_sound_streams *,struct ssx3_native_strm_retirement *);
int ssx3_sound_stream_reset(struct ssx3_sound_stream *,int *completed);
int ssx3_sound_stream_reset_is_pending(struct ssx3_sound_stream *,int *pending);
int ssx3_sound_streams_release_track(struct ssx3_sound_streams *,size_t,int32_t,struct ssx3_audio_stream_mutation_result *);
int ssx3_sound_streams_bind_volume(struct ssx3_sound_streams *,size_t,float *);
int ssx3_sound_streams_update_continue(struct ssx3_sound_streams *,struct ssx3_native_strm_retirement *);
int ssx3_sound_streams_update(struct ssx3_sound_streams *);
int ssx3_sound_streams_abort_update_continue(struct ssx3_sound_streams *,struct ssx3_native_strm_retirement *);
int ssx3_sound_streams_abort_update(struct ssx3_sound_streams *);
int ssx3_sound_streams_begin_close_locked(struct ssx3_sound_streams *,size_t,int *timer_wait);
int ssx3_sound_streams_close_one(struct ssx3_sound_streams *,size_t);
int ssx3_sound_streams_close(struct ssx3_sound_streams *);
#endif
