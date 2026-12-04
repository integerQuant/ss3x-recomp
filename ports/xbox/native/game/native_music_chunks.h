#ifndef SSX3_NATIVE_MUSIC_CHUNKS_H
#define SSX3_NATIVE_MUSIC_CHUNKS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Process-owned 194300 callback storage and a single 193FB0 channel ring.
 * Both are serialized by the actual sound actor. STRM segment loans survive
 * until the deferred callback has performed the real return. */
struct ssx3_native_strm_segment;struct ssx3_native_strm_retirement;
struct ssx3_native_music_chunks;
struct ssx3_native_music_track;
struct ssx3_native_music_track_node {
 struct ssx3_native_music_track_node *next,*previous;
 struct ssx3_native_music_track *owner;
 uint32_t processed,total,remaining,handle;
 uint32_t encoded_bytes_per_second;
 uint16_t sample_rate;bool data_started,packet_big_endian;
 int32_t prebuffer_ms;
};
struct ssx3_native_music_track {
 struct ssx3_native_music_track_node *active_first,*active_last;
 struct ssx3_native_music_track_node *free_first,*free_last,*last_created;
 uint32_t active_count,free_count;
};
enum ssx3_native_music_chunk_event_kind { SSX3_NATIVE_MUSIC_PROGRESS,SSX3_NATIVE_MUSIC_SEGMENT_RETURN };
struct ssx3_native_music_callback_loan { struct ssx3_native_strm_segment *segment; bool active; };
struct ssx3_native_music_chunk_event {
 struct ssx3_native_music_chunks *owner;
 enum ssx3_native_music_chunk_event_kind kind;
 struct ssx3_native_strm_segment *segment;
 uint32_t samples;
 uint64_t token;
 bool completed;
};
struct ssx3_native_music_chunk_events {
 struct ssx3_native_music_chunk_event *items;
 struct ssx3_native_music_callback_loan *loans;
 size_t count,capacity;
 size_t owners;
 uint64_t next_token;
 unsigned dispatch_depth,dispatch_active,cleanup_dispatch;int operation_error,cleanup_error;
};
struct ssx3_native_music_chunk {
 const uint8_t *channel[6];
 struct ssx3_native_strm_segment *segment;
 uint32_t sequence,samples;
 bool continuation;
};
struct ssx3_native_music_chunks {
 struct ssx3_native_music_chunk_events *events;
 struct ssx3_native_music_chunk *slots;
 size_t capacity,write_slot,retire_slot;
 size_t read_slot[6],queued[6];
 uint32_t written,retired,consumed[6],released,queued_samples;
 uint32_t in_flight_samples;
 struct ssx3_native_music_track *track;
 unsigned channels,callback_depth;
 int reference_channel;
 /* An actual reset return whose segment-state read must be retried. */
 struct ssx3_native_strm_segment *reset_segment;
 size_t reset_loan;
 bool reset_advanced;unsigned reset_active;int reset_operation_error,reset_cleanup_error;
};
struct ssx3_native_music_chunk_view {
 const uint8_t *bytes;
 size_t bytes_available;
 struct ssx3_native_strm_segment *segment;
 uint32_t samples;
 bool continuation;
};
int ssx3_native_music_chunk_events_open(struct ssx3_native_music_chunk_events *,size_t);
int ssx3_native_music_chunk_events_dispatch(struct ssx3_native_music_chunk_events *);
int ssx3_native_music_chunk_events_dispatch_continue(struct ssx3_native_music_chunk_events *,struct ssx3_native_strm_retirement *);
int ssx3_native_music_chunk_events_close(struct ssx3_native_music_chunk_events *);
int ssx3_native_music_chunks_open(struct ssx3_native_music_chunks *,struct ssx3_native_music_chunk_events *,size_t,unsigned,int,struct ssx3_native_music_track *);
int ssx3_native_music_chunks_configure(struct ssx3_native_music_chunks *,unsigned,int);
int ssx3_native_music_chunks_put(struct ssx3_native_music_chunks *,struct ssx3_native_strm_segment *,const uint8_t *const *,uint32_t,bool);
int ssx3_native_music_chunks_get(struct ssx3_native_music_chunks *,unsigned,struct ssx3_native_music_chunk_view *,bool *);
int ssx3_native_music_chunks_consume(struct ssx3_native_music_chunks *,unsigned,uint32_t);
size_t ssx3_native_music_chunks_available(const struct ssx3_native_music_chunks *);
int ssx3_native_music_chunks_close(struct ssx3_native_music_chunks *);
/* Only after source voice stop and deferred callback dispatch join. */
int ssx3_native_music_chunks_discard_stopped(struct ssx3_native_music_chunks *);
/* 194370 reset after the actual voice has stopped; retains the allocated
 * queue and its process event owner for the next use. */
int ssx3_native_music_chunks_reset(struct ssx3_native_music_chunks *);
int ssx3_native_music_chunks_reset_continue(struct ssx3_native_music_chunks *,struct ssx3_native_strm_retirement *);
int ssx3_native_music_chunks_reset_handoff_error(struct ssx3_native_music_chunks *,struct ssx3_native_strm_retirement *);
#endif
