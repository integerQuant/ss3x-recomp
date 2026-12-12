#ifndef SSX3_NATIVE_HUD_LAYOUT_H
#define SSX3_NATIVE_HUD_LAYOUT_H
#include <stdint.h>
struct ssx3_hud_layout {
 int16_t position[2],size[2];
 float scale[2],color[4];
 int8_t horizontal,vertical,sort,flags;
};
const struct ssx3_hud_layout *ssx3_hud_layouts(unsigned active_views);
void ssx3_hud_layout_wide(struct ssx3_hud_layout [80],unsigned,float);
#endif
