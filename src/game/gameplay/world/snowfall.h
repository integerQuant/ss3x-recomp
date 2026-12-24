#ifndef SSX3_NATIVE_GAMEPLAY_SNOWFALL_H
#define SSX3_NATIVE_GAMEPLAY_SNOWFALL_H
#include <stdint.h>
struct ssx3_native_gameplay_state;
struct ssx3_snowfall_override {int32_t enabled;float parameters[16];};
extern int32_t ssx3_snowfall_draw_disabled,ssx3_snowfall_blend_mode;
extern struct ssx3_snowfall_override ssx3_snowfall_override;
/* CD03F: 14A4F0 and its 149DD0 children, on the real bucket and renderer. */
int ssx3_gameplay_snowfall_open(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_snowfall_close(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_snowfall_snapshot_restore(struct ssx3_native_gameplay_state *);
/* 14A940 requires the live weather/view frame producer. */
int ssx3_gameplay_snowfall_update(struct ssx3_native_gameplay_state *);
void ssx3_snowfall_wrap_origin(float [4],float);
void ssx3_snowfall_view_origin(const float [4],const float [4],float,float [4]);
#endif
