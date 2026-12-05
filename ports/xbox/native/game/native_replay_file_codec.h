#ifndef SSX3_NATIVE_REPLAY_FILE_CODEC_H
#define SSX3_NATIVE_REPLAY_FILE_CODEC_H
#include <stddef.h>
int ssx3_replay_file_pack(const void *,size_t,void **,size_t *);
int ssx3_replay_file_unpack(const void *,size_t,void *,size_t);
#endif
