#ifndef SSX3_NATIVE_REPLAY_FILE_H
#define SSX3_NATIVE_REPLAY_FILE_H
#include "native_sound_cancel_outcome.h"
#include <stddef.h>
#include <stdint.h>
enum {SSX3_REPLAY_LEGACY_BYTES=0x80000,SSX3_REPLAY_MIB=0x100000,SSX3_REPLAY_MAX_BYTES=6*SSX3_REPLAY_MIB};
static inline int ssx3_replay_payload_valid(uint64_t size)
{return size==SSX3_REPLAY_LEGACY_BYTES||(size>=2*SSX3_REPLAY_MIB&&size<=SSX3_REPLAY_MAX_BYTES&&size%SSX3_REPLAY_MIB==0);}
static inline size_t ssx3_replay_payload_size(size_t needed)
{
 if(!needed||needed>SSX3_REPLAY_MAX_BYTES)return 0;
 if(needed<=SSX3_REPLAY_LEGACY_BYTES)return SSX3_REPLAY_LEGACY_BYTES;
 if(needed<=2*SSX3_REPLAY_MIB)return 2*SSX3_REPLAY_MIB;
 return ((needed-1)/SSX3_REPLAY_MIB+1)*SSX3_REPLAY_MIB;
}
struct ssx3_native_replay;struct ssx3_native_gameplay_state;struct ssx3_replay_file_capture;struct ssx3_replay_file_image;
struct ssx3_replay_file_header {int32_t humans,participants[2];uint32_t frames;};
int ssx3_native_replay_file_seal(unsigned char *,size_t,size_t,size_t *);
int ssx3_native_replay_file_peek(const void *,size_t,struct ssx3_replay_file_header *);
int ssx3_native_replay_file_encode(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,void **,size_t *);
int ssx3_native_replay_file_capture_close(struct ssx3_native_replay *,int *);
int ssx3_native_replay_file_publish(struct ssx3_native_replay *,struct ssx3_native_gameplay_state *,const void *,size_t,int *);
int ssx3_native_replay_file_image_close(struct ssx3_native_replay *);
int ssx3_native_replay_file_capture_pending(const struct ssx3_native_replay *);
int ssx3_native_replay_file_publish_pending(const struct ssx3_native_replay *,int);
int ssx3_native_replay_file_playback(const struct ssx3_native_replay *);
int ssx3_native_replay_file_capture_close_continue(struct ssx3_native_replay *,struct ssx3_sound_cancel_outcome *);
#endif
