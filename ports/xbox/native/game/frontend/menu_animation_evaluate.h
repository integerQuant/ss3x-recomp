#ifndef SSX3_NATIVE_MENU_ANIMATION_EVALUATE_H
#define SSX3_NATIVE_MENU_ANIMATION_EVALUATE_H
#include "frontend/menu_animation_owner.h"
#include <stddef.h>
/* Semantic snapshot of one active node channel. Its packed selector is a
 * meaningful game integer; the real clip bank owns decoded backing. */
struct ssx3_menu_animation_sample {
 uint32_t clip_selector;
 float time,weight,transform[8];
 int32_t priority;
 uint32_t mask[2];
 uint8_t transform_enabled;
};
/* 20F450, then the six source lists at 20E480. A real 64-slot native array
 * admits only inputs fitting the source's actual temporary backing. */
int ssx3_menu_animation_collect(const struct ssx3_menu_animation_owner *,
 struct ssx3_menu_animation_sample out[64],size_t *count);
enum ssx3_menu_animation_eval_result {
 SSX3_MENU_ANIMATION_EVAL_OK,SSX3_MENU_ANIMATION_EVAL_INVALID,
 SSX3_MENU_ANIMATION_EVAL_CLIPS_UNJOINED
};
int ssx3_menu_animation_eval_error(const struct ssx3_menu_animation_owner *,enum ssx3_menu_animation_eval_result,int,int);
/* Actual 20E480 evaluates the node lists and publishes scene channels. */
enum ssx3_menu_animation_eval_result ssx3_menu_animation_evaluate(
 const struct ssx3_menu_animation_owner *);
/* The source caller passes Player +AC5 through 20E480 to 20AF40. */
enum ssx3_menu_animation_eval_result ssx3_menu_animation_evaluate_filtered(
 const struct ssx3_menu_animation_owner *,int);
#endif
