#ifndef SSX3_NATIVE_ANIMATION_SEGMENT_H
#define SSX3_NATIVE_ANIMATION_SEGMENT_H
#include <stddef.h>
#include <stdint.h>
/* Native decoded component of a 20FFA0 animation segment. Kinds are title
 * interpolation forms; integer key values have already been unpacked. */
struct ssx3_animation_component {
 uint8_t kind;
 float coefficients[4];
 uint16_t *integer_keys;
 float *float_keys;
 size_t key_count; /* Decoded backing, including a real adjacent key when present. */
 size_t stream_offset,stream_stride; unsigned stream_width;
};
struct ssx3_animation_segment {
 struct ssx3_animation_component *components;
 size_t component_count,frame_count;
 const unsigned char *bank_bytes; size_t bank_size,bank_offset;
};
enum ssx3_animation_decode_result { SSX3_ANIMATION_DECODE_OK,
 SSX3_ANIMATION_DECODE_INVALID,SSX3_ANIMATION_DECODE_NOMEM };
/* 20FFA0 locates key streams relative to the serialized segment itself.
 * Raw offsets never leave this load boundary. */
enum ssx3_animation_decode_result ssx3_animation_segment_decode(
 struct ssx3_animation_segment *,const void *,size_t,size_t frame_count);
void ssx3_animation_segment_close(struct ssx3_animation_segment *);
/* 20F970 evaluates the admitted component span using source PC24 arithmetic.
 * Invalid sample positions are refused at operation admission. */
int ssx3_animation_segment_sample(const struct ssx3_animation_segment *,
 size_t first,size_t count,float time,float *out);
#endif
