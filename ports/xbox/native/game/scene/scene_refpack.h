#ifndef SSX3_NATIVE_SCENE_REFPACK_H
#define SSX3_NATIVE_SCENE_REFPACK_H
#include <stddef.h>
#include <stdint.h>
enum ssx3_scene_expand_status { SSX3_SCENE_EXPAND_OK, SSX3_SCENE_EXPAND_RAW,
 SSX3_SCENE_EXPAND_INVALID };
/* 17C7D0: reports the source allocation size for recognized RefPack headers.
 * RAW includes nonpositive source allocation sizes, as in 726A0. */
enum ssx3_scene_expand_status ssx3_scene_refpack_allocation(const void *,size_t,size_t *);
/* 17C790/17C910: decode actual tokens into an already admitted destination.
 * The exact source allocation bound is enforced; no output is published on
 * an invalid input. The caller discards a partially written private buffer. */
enum ssx3_scene_expand_status ssx3_scene_refpack_decode(const void *,size_t,
 void *,size_t,size_t *written);
enum ssx3_scene_expand_status ssx3_scene_refpack_decode_exact(const void *,size_t,
 void *,size_t,size_t *written);
#endif
