#ifndef SSX3_NATIVE_COURSE_INPUT_STREAM_H
#define SSX3_NATIVE_COURSE_INPUT_STREAM_H
#include "services/numeric/game_random.h"
#include <stddef.h>
#include <stdint.h>
#define SSX3_COURSE_INPUT_CAPACITY UINT32_C(0x1c200)
struct ssx3_native_game_controls;
struct ssx3_course_input_stream {
 uint32_t capacity,cursor,used;
 int32_t tick;
 struct ssx3_game_random random;
 unsigned char values[SSX3_COURSE_INPUT_CAPACITY];
};
void ssx3_course_input_stream_reset(struct ssx3_course_input_stream *);
int ssx3_course_input_stream_decode(struct ssx3_course_input_stream *,const void *,size_t);
int ssx3_course_input_stream_frame(struct ssx3_course_input_stream *,int32_t,
 const struct ssx3_native_game_controls *,struct ssx3_native_game_controls *,int *);
#endif
