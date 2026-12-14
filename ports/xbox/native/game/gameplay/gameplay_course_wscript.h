#ifndef SSX3_NATIVE_GAMEPLAY_COURSE_WSCRIPT_H
#define SSX3_NATIVE_GAMEPLAY_COURSE_WSCRIPT_H
#include <stdint.h>
struct ssx3_native_gameplay_state;
/* D4AF0 -> 166CA0/166CF0, actual kind0 course/section map and VM value.
 * A VM failure may follow real game effects and is terminal to its caller. */
int ssx3_native_gameplay_course_wscript_named(struct ssx3_native_gameplay_state *,uint32_t name);
#endif
