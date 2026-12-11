#ifndef SSX3_NATIVE_WIDESCREEN_H
#define SSX3_NATIVE_WIDESCREEN_H
#include <stdint.h>
static inline float ssx3_widescreen_scale(uint32_t width,uint32_t height)
{
 if(!width||!height||(uint64_t)width*3u==(uint64_t)height*4u)return 1.0f;
 return (float)((double)height*4.0/((double)width*3.0));
}
static inline float ssx3_widescreen_margin(uint32_t width,uint32_t height)
{
 float scale=ssx3_widescreen_scale(width,height);
 return scale==1.0f?0.0f:320.0f*(1.0f/scale-1.0f);
}
#endif
