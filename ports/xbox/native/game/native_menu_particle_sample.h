#ifndef SSX3_NATIVE_MENU_PARTICLE_SAMPLE_H
#define SSX3_NATIVE_MENU_PARTICLE_SAMPLE_H
#include <stdint.h>
/* 1B9ED0/1C8990: caller admits the renderer's real 32768-float random
 * backing once and owns the local stream cursor throughout the operation. */
double ssx3_menu_particle_sample(const float values[32768],uint32_t *cursor);
/* 1C3BA0..1C3BBA uses the retained sample for a PC24 multiply/add
 * with a single binary32 store. */
float ssx3_menu_particle_gate(const float values[32768],uint32_t *cursor,
 float multiplier,float offset);
/* 1C89B0 updates that same local cursor using game uint32 wrap. */
void ssx3_menu_particle_skip(uint32_t *cursor,uint32_t words);
#endif
