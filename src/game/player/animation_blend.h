#ifndef SSX3_NATIVE_ANIMATION_BLEND_H
#define SSX3_NATIVE_ANIMATION_BLEND_H
#include "frontend/menu_animation_evaluate.h"
#include <stdint.h>
/* Source's per-mask independent priority layers, consumed by 20AF40. */
struct ssx3_animation_blend_partition {
 uint64_t mask;
 float weight[64];
 float completed_weight,layer_weight;
};
int ssx3_animation_partition(const struct ssx3_menu_animation_owner *,
 const struct ssx3_menu_animation_sample *,size_t,
 struct ssx3_animation_blend_partition out[65],size_t *);
int ssx3_animation_partition_filtered(const struct ssx3_menu_animation_owner *,
 const struct ssx3_menu_animation_sample *,size_t,int,
 struct ssx3_animation_blend_partition out[65],size_t *);
int ssx3_animation_publish_plain(const struct ssx3_menu_animation_owner *,
 const struct ssx3_menu_animation_sample *,size_t,
 const struct ssx3_animation_blend_partition *,size_t);
#endif
