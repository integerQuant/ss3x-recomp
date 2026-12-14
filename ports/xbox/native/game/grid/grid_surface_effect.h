#ifndef SSX3_NATIVE_GRID_SURFACE_EFFECT_H
#define SSX3_NATIVE_GRID_SURFACE_EFFECT_H
#include <stdint.h>
struct ssx3_native_game_process_context;
/* Original mutable process data 30A9EC/30A9F0 and 30FA58..68. */
struct ssx3_surface_effect_tuning {int32_t animate_enabled,draw_enabled,next_parity;float lower,upper,peak[3],wave;};
void ssx3_surface_effect_tuning_initialize(struct ssx3_surface_effect_tuning *);
/* Source native12's 27 typed words; reserved is retained BSS storage. */
struct ssx3_surface_effect_parameters {
 int32_t target,flag0,flag1,flag2;
 float rate0,low0,high0,rate1,low1,high1,rate2,low2,high2,rate3,low3,high3;
 float vector0[3],vector1[3],scalar,scroll0,scroll1;
 int32_t flag3,reserved;
};
/* The 0x58-byte value compared by 1D8150, independently of native pointers. */
struct ssx3_surface_effect_configuration {
 uint8_t flags[4];float rate[4],low[4],high[4],vector0[3],vector1[3],scalar,scroll[2];
};
int ssx3_surface_effect_configure(struct ssx3_surface_effect_configuration *,
 const struct ssx3_surface_effect_parameters *,const struct ssx3_native_game_process_context *);
#endif
