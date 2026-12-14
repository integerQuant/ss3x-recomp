#ifndef SSX3_NATIVE_REPLAY_FILE_H
#define SSX3_NATIVE_REPLAY_FILE_H
#include "audio/process/sound_cancel_outcome.h"
#include <stddef.h>
#include <stdint.h>
enum {SSX3_REPLAY_LEGACY_BYTES=0x80000,SSX3_REPLAY_MIB=0x100000,SSX3_REPLAY_MAX_BYTES=8*SSX3_REPLAY_MIB};
static inline int ssx3_replay_payload_valid(uint64_t size)
{return size>=SSX3_REPLAY_LEGACY_BYTES&&size<=SSX3_REPLAY_MAX_BYTES;}
static inline size_t ssx3_replay_payload_size(size_t needed)
{
 if(!needed||needed>SSX3_REPLAY_MAX_BYTES)return 0;
 return needed<SSX3_REPLAY_LEGACY_BYTES?SSX3_REPLAY_LEGACY_BYTES:needed;
}
struct ssx3_native_replay;struct ssx3_native_gameplay_state;struct ssx3_replay_file_capture;struct ssx3_replay_file_image;
struct ssx3_replay_file_header {int32_t humans,participants[2];uint32_t frames;};
struct ssx3_replay_timing_stream;
int ssx3_native_replay_file_timing_pack(const void *,size_t,const struct ssx3_replay_timing_stream *,void **,size_t *);
int ssx3_native_replay_file_timing_open(const void *,size_t,struct ssx3_replay_timing_stream *,void **,size_t *);
int ssx3_native_replay_file_seal(unsigned char *,size_t,size_t,size_t *);
int ssx3_native_replay_file_peek(const void *,size_t,struct ssx3_replay_file_header *);
int ssx3_native_replay_file_admit_extended(const void *,size_t);
int ssx3_native_replay_file_encode(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,void **,size_t *);
int ssx3_native_replay_file_capture_close(struct ssx3_native_replay *,int *);
int ssx3_native_replay_file_publish(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,const void *,size_t,int *);
int ssx3_native_replay_file_image_close(struct ssx3_native_replay *);
int ssx3_native_replay_file_capture_pending(const struct ssx3_native_replay *);
int ssx3_native_replay_file_publish_pending(const struct ssx3_native_replay *,int);
int ssx3_native_replay_file_playback(const struct ssx3_native_replay *);
int ssx3_native_replay_file_capture_close_continue(struct ssx3_native_replay *,struct ssx3_sound_cancel_outcome *);
#endif
