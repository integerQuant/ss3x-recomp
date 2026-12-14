#define _POSIX_C_SOURCE 200809L
#include "host_video_preferences.h"
#include "host_menu_input.h"
#include "native_fe_video_layout.h"
#include <SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int video_layout(void)
{
 static const uint32_t sizes[][2]={{1280,960},{1920,1200},{1920,1080}};
 float prior=0.0f;
 for(unsigned i=0;i<3;i++){
  uint32_t width=sizes[i][0],height=sizes[i][1];
  struct ssx3_fe_video_layout layout=ssx3_fe_video_layout(width,height);
  float span=layout.right-layout.left;
  if(!i&&(layout.left!=70.0f||span!=522.0f||layout.value_x!=378.0f||layout.help_width!=326.0f))return __LINE__;
  float margin=ssx3_widescreen_margin(width,height);
  float menu=ssx3_fe_menu_offset(0x08065fde,0x53c55,margin);
  float pause=ssx3_fe_menu_offset(0x05a57e05,0x53c55,margin);
  if(menu!=ssx3_fe_menu_offset(0x08065fde,0x6ec,margin)||pause!=-margin||pause!=ssx3_fe_menu_offset(0x05a57e05,0x064e4980,margin)||
     (!i&&(menu!=0||pause!=0))||(i&&(menu<=0||pause>=0||ssx3_fe_menu_offset(0x05a57e05,0x09cbb693,margin)<=0||
     ssx3_fe_menu_offset(0x08065fde,0x04a4bda3,margin)>=0||span<522+margin*1.7f)))return __LINE__;
  if(span<=prior||layout.left<40.0f-margin||layout.right>608.0f+margin||layout.value_x<=373.0f||layout.right-layout.value_x<214.0f||
     layout.help_x+layout.help_width>layout.button_x-30.0f||layout.button_x+143.0f>layout.right)return __LINE__;
  if(i){
   if(layout.label_x>=368||layout.value_x<=378||layout.row_scale<=0.6f)return __LINE__;
   struct ssx3_fe_video_layout short_page=layout;short_page.pitch=28.0f;
   for(unsigned j=0;j<7;j++)if(ssx3_fe_video_row_hit(&short_page,7,layout.label_x,ssx3_fe_video_row_y(&short_page,j)+22)!=(int)j)return __LINE__;
  }
  prior=span;
  struct ssx3_host_menu_input_event event={.geometry={.window_width=1280,.window_height=720,
   .drawable_width=2560,.drawable_height=1440,.source_width=width,.source_height=height,.focused=1}};
  for(unsigned row=0;row<9;row++){
   float y=ssx3_fe_video_row_y(&layout,row)+10.0f;
   for(unsigned side=0;side<2;side++){
    float x=side?layout.right-1.0f:layout.left+1.0f,px,py;
    if(ssx3_host_menu_input_map(&event,(int32_t)(640.0f+(x-320.0f)*1.5f),(int32_t)(y*1.5f),&px,&py))return __LINE__;
    if(ssx3_fe_video_row_hit(&layout,9,px,py)!=(int)row||ssx3_fe_video_row_hit(&layout,row,px,py)!=-1)return __LINE__;
   }
  }
  if(ssx3_fe_video_row_hit(&layout,9,layout.left-1,148)!=-1||ssx3_fe_video_row_hit(&layout,9,layout.right,148)!=-1||
     ssx3_fe_video_row_hit(&layout,9,layout.left,401)!=-1||ssx3_fe_video_row_hit(&layout,2,345,194)!=-1)return __LINE__;
 }
 return 0;
}
int ssx3_test_video_preferences(void)
{
 int layout=video_layout();if(layout)return layout;
 const char *xdg=getenv("XDG_DATA_HOME");if(!xdg||xdg[0]!='/')return __LINE__;
 struct ssx3_host_video_preferences p,q;ssx3_host_video_preferences_defaults(&p);
 if(p.physics_hz!=60||p.frame_limit!=60||ssx3_host_video_preferences_validate(&p))return __LINE__;
 static const uint32_t rates[]={60,90,120,144,165,180,240,400};
 for(size_t i=0;i<sizeof rates/sizeof rates[0];i++){
  q=p;q.physics_hz=90;q.frame_limit=rates[i];
  if(ssx3_host_video_preferences_validate(&q)||ssx3_host_video_preferences_equal(&p,&q))return __LINE__;
 }
 q=p;q.physics_hz=120;if(ssx3_host_video_preferences_validate(&q)!=ERANGE)return __LINE__;
 q=p;q.frame_limit=75;if(ssx3_host_video_preferences_validate(&q)!=ERANGE)return __LINE__;
 char *dir=SDL_GetPrefPath("ssx3-recomp","ssx3");if(!dir)return __LINE__;
 size_t rootlen=strlen(xdg);while(rootlen>1&&xdg[rootlen-1]=='/')--rootlen;
 if(strncmp(dir,xdg,rootlen)||dir[rootlen]!='/'){SDL_free(dir);return __LINE__;}
 size_t len=strlen(dir);char *path=malloc(len+sizeof "video.conf");if(!path){SDL_free(dir);return __LINE__;}
 memcpy(path,dir,len);memcpy(path+len,"video.conf",sizeof "video.conf");SDL_free(dir);
 int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);free(path);if(fd<0)return __LINE__;
 static const char legacy[]="SSX3_VIDEO 10\nwidth 1280\nheight 960\nmode 0\npresentation 0\nrender_width 1280\nrender_height 960\naspect 0\nanisotropy 0\nmip_bias_quarters 0\nbrightness 100\nterrain_detail 0\nantialiasing 0\nrefresh 0\nformat 0\nhash 0\nname \nx 0\ny 0\nbounds_width 0\nbounds_height 0\nordinal 0\nwindow_x 0\nwindow_y 0\nwindow_width 1280\nwindow_height 960\nwindow_positioned 0\n";
 size_t at=0;while(at<sizeof legacy-1){ssize_t n=write(fd,legacy+at,sizeof legacy-1-at);if(n<0&&errno==EINTR)continue;if(n<=0){close(fd);return __LINE__;}at+=(size_t)n;}
 if(close(fd))return __LINE__;
 unsigned loaded=0;if(ssx3_host_video_preferences_load(&q,&loaded)||!loaded||q.physics_hz!=60||q.frame_limit!=60||!ssx3_host_video_preferences_equal(&p,&q))return __LINE__;
 q.quality.terrain_detail=SSX3_HOST_TERRAIN_MAXIMUM;
 q.physics_hz=90;q.frame_limit=400;unsigned committed=0;
 if(ssx3_host_video_preferences_save(&q,&committed)||!committed)return __LINE__;
 loaded=0;if(ssx3_host_video_preferences_load(&p,&loaded)||!loaded||!ssx3_host_video_preferences_equal(&p,&q))return __LINE__;
 return 0;
}
