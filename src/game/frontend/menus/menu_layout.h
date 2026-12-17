#ifndef SSX3_NATIVE_FE_MENU_LAYOUT_H
#define SSX3_NATIVE_FE_MENU_LAYOUT_H
#include <stdint.h>

static inline float ssx3_fe_menu_left(float margin){return -0.86f*margin;}
static inline float ssx3_fe_menu_right(float margin){return 0.92f*margin;}
struct ssx3_fe_badge_layout {float x,y,width,height;};
static inline struct ssx3_fe_badge_layout ssx3_fe_menu_badge(float margin)
{return (struct ssx3_fe_badge_layout){ssx3_fe_menu_left(margin)+22.0f,13.0f,54.0f,48.0f};}
static inline float ssx3_fe_menu_heading(float margin,int badge)
{return ssx3_fe_menu_left(margin)+(badge&&margin>0.0f?40.0f:0.0f);}
static inline float ssx3_fe_menu_split(float margin){return 0.39f*margin;}
static inline float ssx3_fe_map_image_offset(float margin){return 0.72f*margin;}
static inline float ssx3_fe_map_list_offset(float margin)
{return ssx3_fe_map_image_offset(margin)-(margin<24.0f?margin:24.0f);}
static inline float ssx3_fe_pause_icon_size(float margin){return margin>0.0f?30.0f:37.0f;}

#define SSX3_FE_MAP_TEMPLATE UINT32_C(0x0437fec5)
#define SSX3_FE_MAP_TITLE UINT32_C(0x0b9d1d65)
#define SSX3_OV_SAVE_REPLAY UINT32_C(0x0c5f6769)
#define SSX3_OV_REPLAY UINT32_C(0x0b8c75a9)
#define SSX3_FE_MESSAGE_LIST UINT32_C(0x0c046722)
#define SSX3_FE_MESSAGE_VIEW UINT32_C(0x0ad36355)

static inline float ssx3_fe_prompt_offset(uint32_t asset,uint32_t group,float margin)
{
 if(asset==SSX3_OV_SAVE_REPLAY)return 0.0f;
 switch(group){
 case 0x06196af3:case 0x0069acf4:case 0x09cbb693:case 0x09cb6f33:return ssx3_fe_menu_right(margin);
 default:return 0.0f;
 }
}

static inline float ssx3_fe_message_edge(float margin){return 0.80f*margin;}
static inline float ssx3_fe_message_gap(float margin){return margin<6.0f?margin:6.0f;}
static inline float ssx3_fe_message_subject(float margin){return -0.28f*margin;}

static inline float ssx3_fe_message_column(uint32_t node,float margin)
{
 switch(node){
 case 0x0ebe40d3:case 0x01cc2a45:return ssx3_fe_message_subject(margin);
 case 0x0ab58bbc:return ssx3_fe_message_edge(margin);
 case 0x059d35c3:case 0x062b9005:case 0x0d117cb3:case 0x075c9ab3:
 case 0x0902a8d3:case 0x0d4df77c:case 0x0985bbde:case 0x068986c0:
  return -ssx3_fe_message_edge(margin);
 default:return 0.0f;
 }
}

static inline float ssx3_fe_menu_offset(uint32_t screen,uint32_t node,float margin)
{
 float left=ssx3_fe_menu_left(margin),right=ssx3_fe_menu_right(margin);
 switch(screen){
 case SSX3_FE_MESSAGE_LIST:
  if(node==0x0a8b05e5||node==0x03253174)return -ssx3_fe_message_edge(margin);
  if(node==0x09cbb693)return ssx3_fe_message_edge(margin);
  break;
 case 0x08065fde:
  if(node==0x53c55||node==0x6ec||node==0x0e75f658)return ssx3_fe_menu_split(margin);
  if(!node||node==0x0a52d295||node==0x04f567fb||node==0x04d99bc9||node==0x04a4bda3||
     node==0x09b8aac5||node==0x07bde3c2||node==0x05c5de78)return left;
  break;
 case 0x0768bc7f:
  if(node==0x0aba3a9f)return right;
  break;
 case 0x0b32ce73:
 case 0x0ca31fa2:
  if(node==0x007b0b25)return left;
  if(node==0x0d27e835||node==0x0aba3a9f)return right;
  if(node==0x53c55||node==0x6ec||node==0x05c5de78||node==0x0e75f658||node==0x0c485b75)return right;
  break;
 case 0x063496a4:
 case 0x067aafb3:
  if(node==0x091ba3d3)return left;
  if(node==0x53c55||node==0x6ec||node==0x05c5de78||node==0x0e75f658)return right;
  break;
 case 0x0c23e1a2:
  if(node==0x0541d202||node==0x0ee727a9||node==0x0e75f658||node==0x05c5de78)return left;
  if(node==0x53c55||node==0x08f4dda3||node==0x0648bf23||node==0x096efaf4||node==0x06e5eed4||
     node==0x061a3f05||node==0x00cfa1f3||node==0x06cc88cc||node==0x0870ff82||node==0x0674fb82||
     (node>=0x3762&&node<=0x3d62&&(node&255)==0x62))return 0.78f*margin;
  break;
 case SSX3_FE_MAP_TEMPLATE:
  if(node==0x05c5de78)return left;
  if(node==0x02a2a302||node==0x0e75f658)return 0.72f*margin;
  break;
 case 0x5380:
  if(node==SSX3_FE_MAP_TITLE||node==0x0c35a534)return left;
  if(node==0x00535a23)return ssx3_fe_map_list_offset(margin);
  if(node==0x0ba2533b||node==0x0328a1dc||node==0x0a3f5134||node==0x07386894||
     node==0x006bfdc0||node==0x0f92bfd3||node==0x0c5faa7b||node==0x0ec1897b||
     node==0x05a2a931||node==0x05a2a932)return ssx3_fe_map_image_offset(margin);
  break;
 case 0x05a57e05:
  if(node==0x53c55||node==0x064e4980)return -1.8f*margin;
  if(node==0x03253174)return -0.8f*margin;
  if(node==0x09cbb693)return right;
  break;
 case 0x061777d3:
  if(node==0x068996e3)return 0.52f*margin;
  if(node==0x39)return -0.52f*margin;
  if(node==0x03253174)return -0.8f*margin;
  if(node==0x09c562b3)return right;
  if(node==0x0073a63d)return left;
  break;
 case 0x0cee25e5:
  if(node==0x08fd646e)return right;
  break;
 }
 return 0.0f;
}
#endif
