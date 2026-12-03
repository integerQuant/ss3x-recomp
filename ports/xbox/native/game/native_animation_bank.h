#ifndef SSX3_NATIVE_ANIMATION_BANK_H
#define SSX3_NATIVE_ANIMATION_BANK_H
#include "native_animation_segment.h"
#include <stddef.h>
#include <stdint.h>
/* Meaningful clip identifiers and event tokens remain 32/16-bit game values;
 * serialized offsets are resolved only while opening the bank. */
struct ssx3_animation_event { uint16_t time,token; };
struct ssx3_animation_bank_segment { uint8_t group; struct ssx3_animation_segment keys; };
struct ssx3_animation_clip {
 uint32_t name_id,first_segment;
 uint16_t group_count,segments_per_group,frame_count,frames_per_segment;
 uint16_t first_event,event_count;
};
struct ssx3_animation_bank {
 struct ssx3_animation_clip *clips;size_t clip_count;
 struct ssx3_animation_bank_segment *segments;size_t segment_count;
 struct ssx3_animation_event *events;size_t event_count;
 unsigned char *source_bytes;size_t source_size;
};
/* f3f40/208F10 receives clip_count from the actual animation asset manager.
 * The bank retains its own original bytes for source-adjacent key reads. */
enum ssx3_animation_decode_result ssx3_animation_bank_open(
 struct ssx3_animation_bank *,const void *,size_t,size_t clip_count);
void ssx3_animation_bank_close(struct ssx3_animation_bank *);
/* 208F60: select the actual clip segment and sample its admitted channels.
 * Unwritten output words remain caller-owned, as in the source. */
int ssx3_animation_bank_sample(const struct ssx3_animation_bank *,size_t clip_index,
 size_t group,size_t first,size_t requested,float time,float *out,size_t *written);
#endif
