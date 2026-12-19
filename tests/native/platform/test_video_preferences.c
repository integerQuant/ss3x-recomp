#define _POSIX_C_SOURCE 200809L
#include "../lifecycle/lifecycle_host.h"
#include "platform/common/video_preferences.h"
#include "platform/common/menu_input.h"
#include "frontend/options/video_layout.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/text.h"
#include <math.h>
#include <SDL.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int menu_snow(void)
{
 static const uint32_t widths[]={1440,1728,1920,2560,3840};
 static const float end[][5]={{689,72,45,45,520},{659,30,90,25,180},{694,55,0,0,180}};
 struct ssx3_ui_screen screen={.asset_id=ssx3_ui_name_id("snowanim")};
 for(unsigned j=0;j<sizeof end/sizeof *end;j++){
  struct ssx3_ui_sprite sprite={0};
  struct ssx3_ui_object *o=&sprite.object;
  o->screen=&screen;o->flags=9u<<13;o->position[0]=end[j][0];
  o->parameters[0]=end[j][1];o->parameters[1]=j==2?45:end[j][1];
  o->scale[0]=o->scale[1]=1.0f;
  for(unsigned k=0;k<3;k++)o->rotation[k]=end[j][k+2]*3.14f/180.0f;
  float original[4][4],quad[4][4];
  if(!ssx3_ui_sprite_positions(&sprite,0,0,original))return __LINE__;
  for(unsigned i=0;i<sizeof widths/sizeof *widths;i++){
   float margin=ssx3_widescreen_margin(widths[i],1080);
   memcpy(quad,original,sizeof quad);ssx3_ui_sprite_fit_snow(&sprite,margin,quad);
   if(!i&&memcmp(quad,original,sizeof quad))return __LINE__;
   for(unsigned k=0;k<4;k++){
    if(i&&quad[k][0]<=640.0f+margin)return __LINE__;
    if(memcmp(quad[k]+1,original[k]+1,3*sizeof(float))||
       fabsf((quad[k][0]-quad[0][0])-(original[k][0]-original[0][0]))>0.001f)return __LINE__;
   }
  }
  o->screen=NULL;memcpy(quad,original,sizeof quad);ssx3_ui_sprite_fit_snow(&sprite,320,quad);
  if(memcmp(quad,original,sizeof quad))return __LINE__;
 }
 return 0;
}

static int video_layout(void)
{
 struct ssx3_ui_text heading={0};
 ssx3_ui_text_bind_node(&heading);
 heading.object.position[0]=68.0f;heading.object.position[1]=43.0f;
 if(!ssx3_ui_screen_heading(&heading.object))return __LINE__;
 heading.object.position[1]=407.0f;
 if(ssx3_ui_screen_heading(&heading.object))return __LINE__;
 static const uint32_t sizes[][2]={{1280,960},{1920,1200},{1920,1080}};
 float prior=0.0f;
 for(unsigned i=0;i<3;i++){
  uint32_t width=sizes[i][0],height=sizes[i][1];
  struct ssx3_fe_video_layout layout=ssx3_fe_video_layout(width,height);
  float span=layout.right-layout.left;
  if(!i&&(layout.left!=70.0f||span!=522.0f||layout.value_x!=378.0f||layout.help_width!=326.0f))return __LINE__;
  float margin=ssx3_widescreen_margin(width,height);
  if(ssx3_fe_prompt_offset(SSX3_OV_SAVE_REPLAY,0x09cbb693,margin)!=0.0f||
     ssx3_fe_prompt_offset(0x5380,0x09cb6f33,margin)!=ssx3_fe_menu_right(margin))return __LINE__;
  float edge=ssx3_fe_message_edge(margin),subject=ssx3_fe_message_column(0x0ebe40d3,margin);
  float from=ssx3_fe_message_column(0x059d35c3,margin);
  if(from!=-edge||from!=ssx3_fe_message_column(0x062b9005,margin)||
     subject!=ssx3_fe_message_column(0x01cc2a45,margin)||
     from!=ssx3_fe_message_column(0x075c9ab3,margin)||from!=ssx3_fe_message_column(0x0902a8d3,margin)||
     from!=ssx3_fe_message_column(0x068986c0,margin)||from!=ssx3_fe_message_column(0x0985bbde,margin)||
     from!=ssx3_fe_menu_offset(SSX3_FE_MESSAGE_LIST,0x03253174,margin)||
     edge!=ssx3_fe_menu_offset(SSX3_FE_MESSAGE_LIST,0x09cbb693,margin)||
     (!i&&(edge!=0||subject!=0))||(i&&(edge<=0||edge>=margin||from>=subject||subject>=0)))return __LINE__;
  float menu=ssx3_fe_menu_offset(0x08065fde,0x53c55,margin);
  float pause=ssx3_fe_menu_offset(0x05a57e05,0x53c55,margin);
  struct ssx3_fe_badge_layout badge=ssx3_fe_menu_badge(margin);
  float title=65.0f+ssx3_fe_menu_heading(margin,1);
  if((!i&&title!=65.0f)||(i&&(badge.x+badge.width>=title||badge.y+badge.height>=78.0f)))return __LINE__;
  float list=ssx3_fe_menu_offset(0x5380,0x00535a23,margin);
  float map=ssx3_fe_menu_offset(0x5380,0x0ba2533b,margin);
  if(map!=ssx3_fe_menu_offset(0x5380,0x0328a1dc,margin)||map!=ssx3_fe_menu_offset(0x5380,0x0a3f5134,margin)||
     (!i&&(map!=0||list!=0))||(i&&(map-list<23.99f||map-list>24.01f)))return __LINE__;
  if(menu!=ssx3_fe_menu_offset(0x08065fde,0x6ec,margin)||pause!=ssx3_fe_menu_offset(0x05a57e05,0x064e4980,margin)||
     (!i&&(menu!=0||pause!=0||ssx3_fe_pause_icon_size(margin)!=37.0f))||
     (i&&(menu<=0||pause>=-margin||pause+margin < -88.0f||ssx3_fe_pause_icon_size(margin)!=30.0f||
     ssx3_fe_menu_offset(0x05a57e05,0x09cbb693,margin)<=0||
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
static int replace_saved_limit(const char *from,const char *rate)
{
 ssx3_host_directory root=SSX3_HOST_CLOSED;
 int e=ssx3_host_preference_directory(&root);if(e)return e;
 unsigned char *data=NULL;size_t size=0;
 e=ssx3_host_user_read(root,"video.conf",2048,&data,&size);
 if(!e){
  static const char prefix[]="\nframe_limit ";
  const char *line=strstr((const char *)data,prefix);
  if(!line||strncmp(line+sizeof prefix-1,from,3))e=EILSEQ;
  else e=ssx3_test_save_write(root,NULL,"video.conf",(uint64_t)(line-(const char *)data)+sizeof prefix-1,rate,3,SSX3_SAVE_OPEN_EXISTING);
 }
 free(data);
 int c=ssx3_host_close_handle(root);return e?e:c;
}
int ssx3_test_video_preferences(void)
{
 int snow=menu_snow();if(snow)return snow;
 int layout=video_layout();if(layout)return layout;
#ifndef _WIN32
 const char *xdg=getenv("XDG_DATA_HOME");if(!xdg||xdg[0]!='/')return __LINE__;
#endif
 struct ssx3_host_video_preferences p,q;ssx3_host_video_preferences_defaults(&p);
 if(p.physics_hz!=60||p.frame_limit!=60||ssx3_host_video_preferences_validate(&p))return __LINE__;
 static const uint32_t rates[]={60,90,120,144,165,180,240};
 if(sizeof rates!=sizeof ssx3_host_video_frame_limits||memcmp(rates,ssx3_host_video_frame_limits,sizeof rates))return __LINE__;
 for(size_t i=0;i<sizeof rates/sizeof rates[0];i++){
  q=p;q.physics_hz=90;q.frame_limit=rates[i];
  const char *mode=getenv("SSX3_UNCAPPED");
  if(ssx3_host_video_uncapped(rates[i])!=(rates[i]==240&&mode&&!strcmp(mode,"1")))return __LINE__;
  if(ssx3_host_video_preferences_validate(&q)||ssx3_host_video_preferences_equal(&p,&q))return __LINE__;
 }
 q=p;q.physics_hz=120;if(ssx3_host_video_preferences_validate(&q)!=ERANGE)return __LINE__;
 q=p;q.frame_limit=75;if(ssx3_host_video_preferences_validate(&q)!=ERANGE)return __LINE__;
#ifdef _WIN32
 const struct ssx3_host_install *host=ssx3_host_install_current();
 if(!host||!host->portable)return __LINE__;
#else
 char *dir=SDL_GetPrefPath("ssx3-recomp","ssx3");if(!dir)return __LINE__;
 size_t rootlen=strlen(xdg);while(rootlen>1&&xdg[rootlen-1]=='/')--rootlen;
 if(strncmp(dir,xdg,rootlen)||dir[rootlen]!='/'){SDL_free(dir);return __LINE__;}
 SDL_free(dir);
#endif
 static const char legacy[]="SSX3_VIDEO 10\nwidth 1280\nheight 960\nmode 0\npresentation 0\nrender_width 1280\nrender_height 960\naspect 0\nanisotropy 0\nmip_bias_quarters 0\nbrightness 100\nterrain_detail 0\nantialiasing 0\nrefresh 0\nformat 0\nhash 0\nname \nx 0\ny 0\nbounds_width 0\nbounds_height 0\nordinal 0\nwindow_x 0\nwindow_y 0\nwindow_width 1280\nwindow_height 960\nwindow_positioned 0\n";
 ssx3_host_directory root=SSX3_HOST_CLOSED;
 if(ssx3_host_preference_directory(&root))return __LINE__;
 int e=ssx3_test_save_write(root,NULL,"video.conf",0,legacy,sizeof legacy-1,SSX3_SAVE_CREATE_NEW);
 if(ssx3_host_close_handle(root)||e)return __LINE__;
 unsigned loaded=0;if(ssx3_host_video_preferences_load(&q,&loaded)||!loaded||q.physics_hz!=60||q.frame_limit!=60||!ssx3_host_video_preferences_equal(&p,&q))return __LINE__;
 q.quality.terrain_detail=SSX3_HOST_TERRAIN_MAXIMUM;
 q.physics_hz=90;
 static const uint32_t sizes[][2]={{640,480},{1280,960},{1920,1200},{1920,1080},{2560,1440},{3840,2160}};
 for(size_t i=0;i<sizeof sizes/sizeof sizes[0];i++){
  q.render_width=sizes[i][0];q.render_height=sizes[i][1];
  q.aspect=ssx3_host_video_aspect_extent(q.render_width,q.render_height);
  q.frame_limit=240;
  if(ssx3_host_video_preferences_validate(&q))return __LINE__;
  const uint32_t invalid[]={241,300,400};
  for(size_t j=0;j<sizeof invalid/sizeof invalid[0];j++){
   p=q;p.frame_limit=invalid[j];
   if(ssx3_host_video_preferences_validate(&p)!=ERANGE)return __LINE__;
  }
 }
 unsigned committed=0;
 if(ssx3_host_video_preferences_save(&q,&committed)||!committed)return __LINE__;
 for(unsigned i=0;i<2;i++){
  if(replace_saved_limit("240",i?"400":"300"))return __LINE__;
  loaded=0;if(ssx3_host_video_preferences_load(&p,&loaded)||!loaded||!ssx3_host_video_preferences_equal(&p,&q))return __LINE__;
  committed=0;if(ssx3_host_video_preferences_save(&p,&committed)||!committed)return __LINE__;
 }
 if(replace_saved_limit("240","241"))return __LINE__;
 loaded=0;if(ssx3_host_video_preferences_load(&p,&loaded)!=ERANGE||loaded)return __LINE__;
 if(replace_saved_limit("241","240"))return __LINE__;
 return 0;
}
