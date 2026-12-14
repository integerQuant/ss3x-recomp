#ifndef SSX3_NATIVE_AUDIO_OUTPUT_RING_H
#define SSX3_NATIVE_AUDIO_OUTPUT_RING_H
#include <stdint.h>
struct ssx3_native_audio_engine;
struct ssx3_audio_buffers;
struct ssx3_audio_channel_actor;
struct ssx3_audio_output_ring;
struct ssx3_native_audio_voice;
/* The process owns the engine, buffers and actor through close. This candidate
 * has no admitted cursor source: the actual voice write cursor must be
 * joined before the update operation can be called from the game actor. */
int ssx3_audio_output_ring_open(struct ssx3_audio_output_ring **,
 struct ssx3_native_audio_engine *,struct ssx3_audio_buffers *,struct ssx3_audio_channel_actor *);
int ssx3_audio_output_ring_update(struct ssx3_audio_output_ring *,uint32_t voice_write_byte_cursor);
/* Borrowed while the process owner excludes output-ring close. */
struct ssx3_native_audio_voice *ssx3_audio_output_ring_voice(struct ssx3_audio_output_ring *);
int ssx3_audio_output_ring_close(struct ssx3_audio_output_ring **);
#endif
