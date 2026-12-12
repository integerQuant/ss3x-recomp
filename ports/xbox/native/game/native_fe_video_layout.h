#ifndef SSX3_NATIVE_FE_VIDEO_LAYOUT_H
#define SSX3_NATIVE_FE_VIDEO_LAYOUT_H
#include "native_widescreen.h"
struct ssx3_fe_video_layout {
 float left,right,value_x,help_x,help_width,button_x,label_x,row_scale,pitch;
};
static inline struct ssx3_fe_video_layout ssx3_fe_video_layout(uint32_t width,uint32_t height)
{
 float margin=ssx3_widescreen_margin(width,height);
 if(margin<0.0f)margin=0.0f;
 if(margin>108.0f)margin=108.0f;
 float spread=margin*0.55f;
 return (struct ssx3_fe_video_layout){70.0f-margin*0.25f,592.0f+spread,378.0f+margin*0.125f,
  68.0f-margin*0.18f,326.0f+margin*0.27f,432.0f+margin*0.69f,345.0f+margin*0.1f,
  0.6f+margin*0.0005f,24.0f};
}
static inline float ssx3_fe_video_row_y(const struct ssx3_fe_video_layout *layout,unsigned row)
{return 148.0f+layout->pitch*row;}
static inline int ssx3_fe_video_row_hit(const struct ssx3_fe_video_layout *layout,unsigned count,float x,float y)
{
 if(x>=layout->left&&x<layout->right)
  for(unsigned i=0;i<count;i++){
   float top=ssx3_fe_video_row_y(layout,i)-2.0f;
   if(y>=top&&y<top+layout->pitch)return (int)i;
  }
 return -1;
}
#endif
