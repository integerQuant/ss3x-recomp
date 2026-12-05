#ifndef SSX3_NATIVE_REPLAY_ORIGINAL_FILE_H
#define SSX3_NATIVE_REPLAY_ORIGINAL_FILE_H
#include "native_replay_frames.h"
#include "native_replay_input_history.h"
#include "native_replay_file.h"
struct ssx3_replay_original_file {
 struct ssx3_replay_file_header header;
 struct ssx3_replay_frame frames[10];
 struct ssx3_replay_input_record *inputs[2];
 uint32_t counts[2],keyframe_interval,capacity_stop,recording_tick,input_tick;
};
int ssx3_replay_original_file_peek(const void *,size_t,struct ssx3_replay_file_header *);
int ssx3_replay_original_file_open(struct ssx3_replay_original_file **,const void *,size_t);
int ssx3_replay_original_file_close(struct ssx3_replay_original_file **);
#endif
