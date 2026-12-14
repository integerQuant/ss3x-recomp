#ifndef SSX3_NATIVE_AUDIO_OUTPUT_OWNER_H
#define SSX3_NATIVE_AUDIO_OUTPUT_OWNER_H
#include <stdint.h>
struct ssx3_native_audio_engine;
struct ssx3_audio_buffers;
struct ssx3_audio_channel_actor;
struct ssx3_audio_voice_pool;
struct ssx3_audio_voice_process_state;
struct ssx3_native_music_chunk_events;
struct ssx3_audio_output_owner;
int ssx3_audio_output_owner_prepare(struct ssx3_audio_output_owner **,struct ssx3_audio_voice_process_state *);
int ssx3_audio_output_owner_attach(struct ssx3_audio_output_owner *,struct ssx3_native_audio_engine *,struct ssx3_audio_buffers *);
/* Borrowed during construction; lifetime is the output owner. */
struct ssx3_audio_channel_actor *ssx3_audio_output_owner_prepared_actor(struct ssx3_audio_output_owner *);
struct ssx3_native_audio_voice;
/* The shared process owner joins the existing real mixer, event queue and
 * output ring. It does not start the original audio thread or establish a
 * hardware-equivalent cursor; those remain required before live publication. */
int ssx3_audio_output_owner_open(struct ssx3_audio_output_owner **,
 struct ssx3_native_audio_engine *,struct ssx3_audio_buffers *,struct ssx3_audio_voice_process_state *);
/* 1921D0 holds the sound actor lock before acquiring the real write cursor;
 * the caller retains that lock through this operation (the lock is recursive). */
int ssx3_audio_output_owner_service(struct ssx3_audio_output_owner *,uint32_t voice_write_byte_cursor);
/* The fixed PCM16 ring's real SDK write position is its current voice byte
 * position plus 32 frames. The position must be acquired from an admitted
 * current-voice consumer while holding the same sound actor lock. */
int ssx3_audio_output_owner_service_voice_position(struct ssx3_audio_output_owner *,uint32_t voice_position_bytes);
struct ssx3_audio_channel_actor *ssx3_audio_output_owner_actor(struct ssx3_audio_output_owner *);
struct ssx3_audio_voice_pool *ssx3_audio_output_owner_voice_pool(struct ssx3_audio_output_owner *);
struct ssx3_native_music_chunk_events *ssx3_audio_output_owner_events(struct ssx3_audio_output_owner *);
/* Borrowed until output-owner close, with Source serialization. */
struct ssx3_native_audio_voice *ssx3_audio_output_owner_voice(struct ssx3_audio_output_owner *);
/* Real worker lifetime loan; caller holds the shared actor lock. */
int ssx3_audio_output_owner_retain_thread(struct ssx3_audio_output_owner *);
int ssx3_audio_output_owner_release_thread(struct ssx3_audio_output_owner *);
int ssx3_audio_output_owner_retire_components(struct ssx3_audio_output_owner *);
/* Call only after the real scheduler and voice users have stopped/joined. */
int ssx3_audio_output_owner_close(struct ssx3_audio_output_owner **);
#endif
