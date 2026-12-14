#ifndef SSX3_NATIVE_SCREEN_RECTANGLE_H
#define SSX3_NATIVE_SCREEN_RECTANGLE_H
#include "rendering/commands/strip_producer.h"
/*1B6D40: two admitted corners, source alpha/red/green/blue float color,
 * and the actual depth. The producer consumes these native locals before
 * return; renderer-owned stream/command backing retains all queued output. */
void ssx3_native_produce_screen_rectangle(struct ssx3_renderer *,
 struct ssx3_command_banks *,const float lower[2],const float upper[2],
 const float color_argb[4],float depth);
#endif
