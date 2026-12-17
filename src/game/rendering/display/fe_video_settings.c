#define _POSIX_C_SOURCE 200809L
#include "platform/common/time.h"
#include "platform/common/frame_profile.h"
#include "rendering/display/fe_video_settings.h"
#include "frontend/options/video_layout.h"
#include "frontend/menus/main_menu.h"
#include "frontend/startup/owner.h"
#include "platform/common/video_settings.h"
#include "platform/common/video_capabilities.h"
#include "platform/common/menu_input.h"
#include "frontend/ui/render.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/input.h"
#include "frontend/ui/text.h"
#include "frontend/ui/group.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/fonts.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { VIDEO_ROWS=9, VIDEO_VALUES=7, VIDEO_TEXTS=21 };
enum video_page {VIDEO_OVERVIEW,VIDEO_DISPLAY,VIDEO_QUALITY,VIDEO_WORLD,VIDEO_PERFORMANCE};
struct video_context {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_fe_main_menu *parent;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_group *rows;
 struct ssx3_ui_text *lines[VIDEO_TEXTS];
 struct ssx3_fe_video_layout layout;
 struct ssx3_ui_sprite *icons[2];
 unsigned icon_count;
 struct ssx3_host_video_capabilities capabilities;
 uint64_t capabilities_generation,normalized_generation,last_refresh;
 uint64_t generation;
 unsigned selected,closing,desktop_used,notice_dismissed;
 uint64_t dismissed_generation;
 enum video_page page;
 uint32_t aspect_height_hint;
 unsigned activate_stage,activate_count;
 int activate_error;
 enum ssx3_host_video_phase previous_phase;
 int error;
 char cached[VIDEO_TEXTS][128];
};
static const struct ssx3_ui_context_ops ops;
enum { RENDER_SIZE_COUNT=7 };
static const uint32_t render_sizes[SSX3_HOST_VIDEO_ASPECT_COUNT][RENDER_SIZE_COUNT][2]={
 {{640,480},{960,720},{1280,960},{1600,1200},{1920,1440},{2560,1920},{2880,2160}},
 {{768,480},{1152,720},{1536,960},{1920,1200},{2304,1440},{3072,1920},{3456,2160}},
 {{960,540},{1280,720},{1600,900},{1920,1080},{2560,1440},{3200,1800},{3840,2160}}
};
static const uint32_t sizes[][2]={{640,480},{1280,720},{1280,960},{1600,900},{1920,1080},{2560,1440},{3840,2160}};
enum video_string {VIDEO_TITLE,VIDEO_KEEP,VIDEO_REVERT,VIDEO_APPLY,VIDEO_BACK,VIDEO_HELP,VIDEO_APPLYING,VIDEO_CONFIRM,VIDEO_ROW,VIDEO_RESTORING,VIDEO_RESTORED,VIDEO_RECOVERY,VIDEO_SAVE_ERROR,VIDEO_ERROR,VIDEO_UNAVAILABLE,VIDEO_FALLBACK_WAIT,VIDEO_FALLBACK,VIDEO_COUNT};
static const char *const strings[VIDEO_COUNT]={"Settings","Keep","Revert","Apply","Back","Select a value to change it.","Applying...","Keep changes? %llu","%s %s","Could not apply. Restoring previous mode...","Could not apply. Previous mode restored.","Could not restore the previous mode.","Changes kept, but could not be saved.","Could not change video settings.","Display mode unavailable.","Restoring a supported display mode...","A supported display mode was restored."};
static const uint16_t settings_label[]={'S','e','t','t','i','n','g','s',0};
const uint16_t *ssx3_fe_video_settings_label(void){return settings_label;}
static int set_text(struct ssx3_ui_text *text,const char *value)
{
 uint16_t wide[128];size_t n=strlen(value);if(n>=128)return EOVERFLOW;
 for(size_t i=0;i<n;i++)wide[i]=(unsigned char)value[i];wide[n]=0;int error=0;
 return ssx3_ui_text_set_wide(text,wide,n,&ssx3_native_process_ui_text.separator,&error)?0:error?error:ENOMEM;
}
static struct ssx3_host_video_settings *backend(struct video_context *v)
{return v->parent->frontend->process->video_settings;}
static int capability_refresh(struct video_context *v,const struct ssx3_host_video_snapshot *s)
{
 struct timespec now;int clock_error=ssx3_host_monotonic(&now);if(clock_error)return clock_error;
 uint64_t sec=(uint64_t)now.tv_sec;
 if(!v->last_refresh||sec-v->last_refresh>=1){int e=ssx3_host_video_settings_refresh_capabilities(backend(v));if(e&&e!=EBUSY)return e;v->last_refresh=sec;}
 if(s->capabilities_generation&&s->capabilities_generation!=v->capabilities_generation){
  struct ssx3_host_video_capabilities next={0};uint64_t generation=0;
  int e=ssx3_host_video_settings_capabilities(backend(v),&next,&generation);if(e)return e;
  ssx3_host_video_capabilities_clear(&v->capabilities);v->capabilities=next;v->capabilities_generation=generation;
 }
 return 0;
}
static int mode_select(const struct ssx3_host_video_capabilities *caps,struct ssx3_host_video_preferences *p)
{
 size_t index;int e=ssx3_host_video_capabilities_resolve_display(caps,&p->display,&index);if(e)return e;
 if(p->mode!=SSX3_HOST_VIDEO_FULLSCREEN)return ssx3_host_video_capabilities_validate_request(caps,p);
 const struct ssx3_host_video_display *d=&caps->displays[index];
 for(size_t i=0;i<d->mode_count;i++){const struct ssx3_host_video_mode *m=&d->modes[i];if(m->width<=0||m->height<=0||m->refresh<=0)continue;
  struct ssx3_host_video_preferences q=*p;q.width=(uint32_t)m->width;q.height=(uint32_t)m->height;q.refresh=(uint32_t)m->refresh;q.format=m->format;
  if(!ssx3_host_video_capabilities_validate_request(caps,&q)){*p=q;return 0;}}
 return ENOTSUP;
}
static int normalize(struct video_context *v,struct ssx3_host_video_preferences *p)
{
 struct ssx3_host_video_preferences q=*p;int e=ssx3_host_video_capabilities_validate_request(&v->capabilities,&q);if(!e){*p=q;return 0;}
 if(!v->capabilities.display_count)return ENODATA;
 size_t index=0;e=ssx3_host_video_capabilities_resolve_display(&v->capabilities,&p->display,&index);
 if(e){e=ssx3_host_video_capabilities_bind_display(p,&v->capabilities,0);if(e)return e;p->window_positioned=0;}
 e=mode_select(&v->capabilities,p);if(!e)return 0;
 p->mode=SSX3_HOST_VIDEO_WINDOWED;p->width=p->window_width;p->height=p->window_height;p->format=p->refresh=0;
 return mode_select(&v->capabilities,p);
}
static void display_name(char *out,size_t capacity,const char *name)
{
 size_t n=0;const unsigned char *p=(const unsigned char *)name;
 while(*p&&n+1<capacity&&n<32){unsigned char c=*p++;if(c>=0x20&&c<0x7f)out[n++]=(char)c;
  else {if((c&0xe0)==0xc0){if((*p&0xc0)==0x80)p++;}else if((c&0xf0)==0xe0){for(unsigned k=0;k<2&&(*p&0xc0)==0x80;k++)p++;}else if((c&0xf8)==0xf0){for(unsigned k=0;k<3&&(*p&0xc0)==0x80;k++)p++;}out[n++]='?';}}
 out[n]=0;
}
static int editable(const struct video_context *v,const struct ssx3_host_video_preferences *p,unsigned row)
{
 if(!v->capabilities_generation)return 0;
 if(v->page==VIDEO_OVERVIEW)return 0;
 if(v->page==VIDEO_WORLD)return row==0;
 if(v->page==VIDEO_PERFORMANCE)return row<2;
 if(v->page==VIDEO_QUALITY){
  if(row==0)return v->capabilities.max_anisotropy>=2;
  if(row==1)return v->capabilities.max_mip_bias_quarters!=0;
  return row==2||row==3;
 }
 if(row==0)return v->capabilities.display_count>1;
 if(row==2)return p->mode!=SSX3_HOST_VIDEO_BORDERLESS;
 if(row==3)return p->mode==SSX3_HOST_VIDEO_FULLSCREEN;
 if(row==4){uint32_t mask=v->capabilities.presentation_mask;return mask&&(mask&(mask-1u));}
 return row<7;
}
static unsigned page_rows(const struct video_context *v)
{return v->page==VIDEO_DISPLAY?9u:v->page==VIDEO_QUALITY?7u:v->page==VIDEO_WORLD||v->page==VIDEO_PERFORMANCE?4u:6u;}
static unsigned page_values(const struct video_context *v)
{return v->page==VIDEO_DISPLAY?7u:v->page==VIDEO_QUALITY?4u:v->page==VIDEO_WORLD?1u:v->page==VIDEO_PERFORMANCE?2u:4u;}
static unsigned apply_row(const struct video_context *v)
{return v->page==VIDEO_DISPLAY?7u:v->page==VIDEO_QUALITY?5u:v->page==VIDEO_WORLD||v->page==VIDEO_PERFORMANCE?2u:4u;}
static unsigned overview_row(const struct video_context *v)
{return v->page==VIDEO_DISPLAY?0u:v->page==VIDEO_QUALITY?1u:v->page==VIDEO_WORLD?2u:3u;}
int ssx3_fe_video_settings_help(struct ssx3_ui_text *line,const char *value,float width)
{
 struct ssx3_ui_engine *engine=line->object.screen->context->engine;
 struct ssx3_native_font_resource *font=engine->fonts?engine->fonts->entries[line->text_flags&3u].font:NULL;
 if(!font)return EAGAIN;
 float base=font->style.base_scale_x;
 line->object.parameters[0]=base>0.0f?width/base:width;
 line->text_flags&=~UINT32_C(0x40);
 uint16_t wide[128];size_t n=strlen(value);if(n>=128)return EOVERFLOW;
 for(size_t i=0;i<n;i++)wide[i]=(unsigned char)value[i];wide[n]=0;
 int e=0;
 return ssx3_ui_text_set_wrapped(line,wide,n,&ssx3_native_process_ui_text.separator,&e)?0:e?e:EIO;
}
static int line_update(struct video_context *v,unsigned index,const char *value,float x,float y,float size,float width,int white,int wrapped)
{
 struct ssx3_ui_text *line=v->lines[index];struct ssx3_ui_object *o=&line->object;
 o->position[0]=x;o->position[1]=y;o->scale[0]=o->scale[1]=size;
 o->color[0]=1.0f;o->color[1]=o->color[2]=o->color[3]=white?1.0f:0.0f;
 if(!wrapped)o->parameters[0]=width;
 if(strcmp(v->cached[index],value)){
  int e=0;
  if(wrapped){
   e=ssx3_fe_video_settings_help(line,value,width);if(e==EAGAIN)return 0;if(e)return e;
  }else {e=set_text(line,value);if(e)return e;}
  memcpy(v->cached[index],value,strlen(value)+1);
 }
 if(!wrapped&&line->text_buffer){struct ssx3_ui_engine *engine=v->context.base.engine;
  struct ssx3_native_font_resource *font=engine->fonts?engine->fonts->entries[line->text_flags&3u].font:NULL;
  if(font&&engine->text_globals){struct ssx3_native_font_instance style=font->style;
   ssx3_ui_text_prepare_font(line,&style,style.base_scale_x,style.base_scale_y,engine->text_globals);
   float bounds[4];ssx3_native_font_measure16(&style,style.scale_x,style.scale_y,line->text_buffer,bounds,0);
   float shadow=style.shadow_x<0.0f?-style.shadow_x:style.shadow_x;
   if(bounds[2]>width&&bounds[2]>shadow&&width>shadow)o->scale[0]=o->scale[1]=size*(width-shadow)/(bounds[2]-shadow);
  }
 }
 return 0;
}
static int refresh(struct video_context *v,struct ssx3_host_video_snapshot *s)
{
 int e=ssx3_host_video_settings_snapshot(backend(v),s);if(e)return e;
 e=capability_refresh(v,s);if(e)v->error=e;
 if(s->phase==SSX3_HOST_VIDEO_IDLE&&v->capabilities_generation&&v->normalized_generation!=v->capabilities_generation){
  struct ssx3_host_video_preferences q=s->edited;e=normalize(v,&q);
  if(!e&&!ssx3_host_video_preferences_equal(&q,&s->edited)){e=ssx3_host_video_settings_edit(backend(v),&q);if(!e)s->edited=q;}
  if(e)v->error=e;else {v->error=0;v->normalized_generation=v->capabilities_generation;}
 }
 int confirming=s->phase==SSX3_HOST_VIDEO_CONFIRM;
 struct ssx3_fe_video_layout layout=ssx3_fe_video_layout(s->applied.render_width,s->applied.render_height);
 if(layout.help_width!=v->layout.help_width)v->cached[17][0]=0;
 int wide=layout.left<70.0f;
 if(wide&&page_rows(v)<9)layout.pitch=28.0f;
 v->layout=layout;
 if(!v->aspect_height_hint||(s->phase==SSX3_HOST_VIDEO_IDLE&&v->previous_phase!=SSX3_HOST_VIDEO_IDLE))v->aspect_height_hint=s->edited.render_height;
 if((confirming&&v->previous_phase!=SSX3_HOST_VIDEO_CONFIRM)||(!confirming&&v->previous_phase==SSX3_HOST_VIDEO_CONFIRM))v->selected=0;
 v->previous_phase=s->phase;
 char values[VIDEO_VALUES][128]={{0}},section[128],pacing[128];
 const char *labels[VIDEO_ROWS];for(unsigned i=0;i<VIDEO_ROWS;i++)labels[i]="";
 static const char *const display_labels[]={"Display","Window mode","Display resolution","Refresh rate","VSync","Render resolution","Aspect ratio","Apply","Back"};
 static const char *const display_help[]={"Choose the display used by the game.","Choose windowed, borderless or fullscreen display.","Choose the size of the game window or fullscreen display.","Choose the refresh rate used in fullscreen mode.","Synchronize presentation with the display.","Choose the resolution used to render the game.","Choose the shape of the game view.","Try these settings before saving them.","Back to Settings. Changes stay pending."};
 static const char *const quality_labels[]={"Texture filtering","Texture mip bias","Brightness","Anti-aliasing","Restore defaults","Apply","Back"};
 static const char *const quality_help[]={"Anisotropic filtering improves texture clarity at shallow angles.","Negative is sharper but may shimmer. Positive is softer. Original keeps the game's bias.","Adjust brightness while preserving the game's color curve. 100% is Original.","Choose an available edge smoothing method.","Restore Original image quality. Select Apply to use it.","Try these settings before saving them.","Back to Settings. Changes stay pending."};
 static const char *const world_labels[]={"Terrain detail","Restore defaults","Apply","Back"};
 static const char *const world_help[]={"Maximum keeps full detail on all visible terrain. High extends the detail range.","Restore the original terrain detail policy. Select Apply to use it.","Try these settings before saving them.","Back to Settings. Changes stay pending."};
 static const char *const performance_labels[]={"Physics rate","Frame limit","Apply","Back"};
 static const char *const performance_help[]={"60 Hz is the original rate. Changes start on the next course.","Choose up to 240 FPS. VSync can limit output to the display refresh rate.","Try these settings before saving them.","Back to Settings. Changes stay pending."};
 static const char *const overview_labels[]={"Display","Image quality","World detail","Performance","Apply","Back"};
 static const char *const overview_help[]={"Display, resolution, aspect ratio and VSync settings.","Texture filtering, mip bias, brightness and anti-aliasing settings.","Choose terrain geometry detail.","Set the physics rate and gameplay FPS limit.","Try these settings before saving them.","Return without applying changes."};
 const char *const *page_labels=v->page==VIDEO_DISPLAY?display_labels:v->page==VIDEO_QUALITY?quality_labels:v->page==VIDEO_WORLD?world_labels:v->page==VIDEO_PERFORMANCE?performance_labels:overview_labels;
 const char *const *page_help=v->page==VIDEO_DISPLAY?display_help:v->page==VIDEO_QUALITY?quality_help:v->page==VIDEO_WORLD?world_help:v->page==VIDEO_PERFORMANCE?performance_help:overview_help;
 unsigned rows=page_rows(v),value_count=page_values(v);
 if(v->selected>=rows)v->selected=0;
 for(unsigned i=0;i<rows;i++)labels[i]=page_labels[i];
 static const char *const terrain[]={"Original","Low","High","Maximum"};
 static const char *const aa[]={"Off","SSAA 2x (4 samples)","FXAA","SMAA","MSAA 2x","MSAA 4x"};
 unsigned preset=(unsigned)s->edited.quality.terrain_detail,aa_index=(unsigned)s->edited.quality.antialiasing;
 const char *detail=page_help[v->selected];
 if(confirming){
  for(unsigned i=0;i<VIDEO_ROWS;i++)labels[i]="";labels[0]="Keep changes";labels[1]="Revert";
  snprintf(section,sizeof section,"Reverting in %llu seconds",(unsigned long long)((s->remaining_ms+999)/1000));
  detail="Keep these settings, or restore the previous settings.";
 }else if(v->page==VIDEO_DISPLAY){
  size_t display=0;snprintf(values[0],sizeof values[0],"Unavailable");
  if(!ssx3_host_video_capabilities_resolve_display(&v->capabilities,&s->edited.display,&display))display_name(values[0],sizeof values[0],v->capabilities.displays[display].name);
  snprintf(values[1],sizeof values[1],"%s",s->edited.mode==SSX3_HOST_VIDEO_WINDOWED?"Windowed":s->edited.mode==SSX3_HOST_VIDEO_BORDERLESS?"Borderless":"Fullscreen");
  snprintf(values[2],sizeof values[2],"%u x %u",s->edited.width,s->edited.height);
  if(s->edited.mode==SSX3_HOST_VIDEO_FULLSCREEN)snprintf(values[3],sizeof values[3],"%u Hz",s->edited.refresh);
  else {int hz=0;if(!ssx3_host_video_capabilities_resolve_display(&v->capabilities,&s->edited.display,&display))hz=v->capabilities.displays[display].desktop.refresh;
   if(hz>0)snprintf(values[3],sizeof values[3],"Desktop (%d Hz)",hz);else snprintf(values[3],sizeof values[3],"Desktop");}
  static const char *const presentation[]={"On","Off","On (latest frame)","Adaptive"};
  unsigned present=(unsigned)s->edited.presentation;
  snprintf(values[4],sizeof values[4],"%s",present<SSX3_HOST_VIDEO_PRESENT_COUNT?presentation[present]:"Unavailable");
  snprintf(values[5],sizeof values[5],"%u x %u",s->edited.render_width,s->edited.render_height);
  static const char *const aspects[]={"4:3","16:10","16:9"};
  snprintf(values[6],sizeof values[6],"%s",(unsigned)s->edited.aspect<SSX3_HOST_VIDEO_ASPECT_COUNT?aspects[s->edited.aspect]:"Unavailable");
  snprintf(section,sizeof section,"Display");
  if(v->selected==0&&v->capabilities.display_count==1)detail="Only one display is connected.";
  if(v->selected==2&&s->edited.mode==SSX3_HOST_VIDEO_BORDERLESS)detail="Borderless uses the display's desktop resolution.";
  if(v->selected==3&&s->edited.mode!=SSX3_HOST_VIDEO_FULLSCREEN)detail="Windowed and borderless use the desktop refresh rate.";
 }else if(v->page==VIDEO_QUALITY){
  if(s->edited.quality.anisotropy)snprintf(values[0],sizeof values[0],"%u x",s->edited.quality.anisotropy);
  else snprintf(values[0],sizeof values[0],"Original");
  int32_t bias=s->edited.quality.mip_bias_quarters;unsigned magnitude=(unsigned)(bias<0?-bias:bias);
  if(bias)snprintf(values[1],sizeof values[1],"%s%u.%02u",bias<0?"-":"+",magnitude/4u,(magnitude%4u)*25u);
  else snprintf(values[1],sizeof values[1],"Original");
  if(s->edited.quality.brightness==100)snprintf(values[2],sizeof values[2],"Original (100%%)");
  else snprintf(values[2],sizeof values[2],"%u%%",s->edited.quality.brightness);
  snprintf(values[3],sizeof values[3],"%s",aa_index<SSX3_HOST_AA_COUNT?aa[aa_index]:"Unavailable");
  snprintf(section,sizeof section,"Image quality");
  if(v->selected==0&&v->capabilities.max_anisotropy<2)detail="Anisotropic filtering is unavailable on this device.";
  if(v->selected==1&&!v->capabilities.max_mip_bias_quarters)detail="Texture mip bias adjustment is unavailable on this device.";
  if(v->selected==3&&!v->capabilities.antialiasing_mask)detail="Anti-aliasing choices are unavailable.";
 }else if(v->page==VIDEO_WORLD){
  snprintf(values[0],sizeof values[0],"%s",preset<SSX3_HOST_TERRAIN_COUNT?terrain[preset]:"Unavailable");
  snprintf(section,sizeof section,"World detail");
 }else if(v->page==VIDEO_PERFORMANCE){
  snprintf(values[0],sizeof values[0],"%u Hz",s->edited.physics_hz);
  snprintf(values[1],sizeof values[1],"%u FPS",s->edited.frame_limit);
  if(v->selected==1&&s->edited.presentation==SSX3_HOST_VIDEO_PRESENT_FIFO){
   size_t display=0;
   int hz=0;
   if(s->edited.mode==SSX3_HOST_VIDEO_FULLSCREEN)hz=(int)s->edited.refresh;
   else if(!ssx3_host_video_capabilities_resolve_display(&v->capabilities,&s->edited.display,&display))
    hz=v->capabilities.displays[display].desktop.refresh;
   if(hz>0&&s->edited.frame_limit>(uint32_t)hz){
    snprintf(pacing,sizeof pacing,"VSync limits output to %d Hz. Turn it off in Display for higher FPS.",hz);
    detail=pacing;
   }
  }
  snprintf(section,sizeof section,"Performance");
 }else {
  snprintf(section,sizeof section,"Video settings");
  snprintf(values[0],sizeof values[0],"%u x %u",s->edited.render_width,s->edited.render_height);
  if(aa_index==SSX3_HOST_AA_OFF)snprintf(values[1],sizeof values[1],"AA off");
  else snprintf(values[1],sizeof values[1],"%s",aa_index<SSX3_HOST_AA_COUNT?aa[aa_index]:"Unavailable");
  snprintf(values[2],sizeof values[2],"%s",preset<SSX3_HOST_TERRAIN_COUNT?terrain[preset]:"Unavailable");
  snprintf(values[3],sizeof values[3],"%u Hz / %u FPS",s->edited.physics_hz,s->edited.frame_limit);
 }
 if(!confirming){
  int notice=s->phase!=SSX3_HOST_VIDEO_IDLE||!v->notice_dismissed||v->dismissed_generation!=s->generation;
  if(s->dirty)labels[apply_row(v)]="Apply changes";
  if(s->recovery_error)detail=strings[VIDEO_RECOVERY];
  else if(notice&&s->recovery_fallback)detail=strings[s->phase==SSX3_HOST_VIDEO_IDLE?VIDEO_FALLBACK:VIDEO_FALLBACK_WAIT];
  else if(notice&&s->operation_error==ETIMEDOUT)detail=s->phase==SSX3_HOST_VIDEO_IDLE?"Timed out. Previous settings restored.":"Timed out. Restoring previous settings...";
  else if(notice&&s->operation_error)detail=strings[s->phase==SSX3_HOST_VIDEO_IDLE?VIDEO_RESTORED:VIDEO_RESTORING];
  else if(notice&&s->persistence_error)detail=strings[VIDEO_SAVE_ERROR];
  else if(s->capabilities_error)detail=strings[VIDEO_UNAVAILABLE];
  else if(v->error)detail=strings[VIDEO_ERROR];
  else if(s->phase!=SSX3_HOST_VIDEO_IDLE)detail=strings[VIDEO_APPLYING];
 }
 e=line_update(v,0,confirming?"Keep video settings?":"Settings",68.0f,43,0.85f,500,1,0);if(e)return e;
 for(unsigned i=0;i<VIDEO_ROWS;i++){float y=ssx3_fe_video_row_y(&layout,i)+(layout.pitch-24.0f)*0.5f;
  e=line_update(v,1+i,labels[i],layout.label_x,y,layout.row_scale,layout.label_x-layout.left-5.0f,i==v->selected,0);if(e)return e;
  if(i<VIDEO_VALUES){char value[128];
   if(!confirming&&i<value_count&&editable(v,&s->edited,i))snprintf(value,sizeof value,"< %.116s >",values[i]);else snprintf(value,sizeof value,"%s",values[i]);
   e=line_update(v,10+i,value,layout.value_x,y,layout.row_scale,layout.right-layout.value_x-22.0f,i==v->selected,0);if(e)return e;}
 }
 e=line_update(v,17,detail,layout.help_x,wide?407:401,wide?0.54f:0.5f,layout.help_width,1,1);if(e)return e;
 e=line_update(v,18,section,layout.label_x,wide?103:106,wide?0.67f:0.55f,270,0,0);if(e)return e;
 e=line_update(v,19,v->desktop_used?(confirming||!editable(v,&s->edited,v->selected)?"Enter / Click":"Arrows / Click"):(confirming||!editable(v,&s->edited,v->selected)?"Select":"Change"),layout.button_x+28.0f,371,0.5f,115,0,0);if(e)return e;
 for(unsigned i=0;i<v->icon_count;i++)v->icons[i]->object.position[0]=layout.button_x;
 for(unsigned i=0;i<v->icon_count;i++)v->icons[i]->object.flags=(v->icons[i]->object.flags&~UINT32_C(0x60))|(v->desktop_used?UINT32_C(0x20):UINT32_C(0x40));
 return line_update(v,20,v->desktop_used?"Esc / Right click":"Back",layout.button_x+28.0f,397,0.5f,115,0,0);
}
static size_t cycle(size_t current,size_t step,size_t count,int direction)
{return direction<0?(current+count-step%count)%count:(current+step)%count;}
static int render_choice_supported(const struct video_context *v,const struct ssx3_host_video_preferences *p)
{
 uint32_t width=0,height=0;
 int error=v->capabilities.render_max_width&&v->capabilities.render_max_height?ssx3_host_video_render_extent(p,&width,&height):ENOTSUP;
 int supported=!error&&width<=v->capabilities.render_max_width&&height<=v->capabilities.render_max_height;
 if(ssx3_frame_profile_enabled()){
  unsigned scale=p->quality.antialiasing==SSX3_HOST_AA_SSAA_2X?2u:1u;
  ssx3_frame_profile_log("NATIVE_VIDEO_CHOICE monotonic_ns=%llu aa=%u mask=%u width=%u height=%u scale=%u max_width=%u max_height=%u extent_error=%d supported=%d\n",
   (unsigned long long)ssx3_frame_profile_clock(CLOCK_MONOTONIC),(unsigned)p->quality.antialiasing,v->capabilities.antialiasing_mask,
   p->render_width,p->render_height,scale,v->capabilities.render_max_width,v->capabilities.render_max_height,error,supported);
 }
 return supported;
}
static int change_choice(struct video_context *v,struct ssx3_host_video_preferences *p,unsigned row,int direction)
{
 struct ssx3_host_video_preferences q=*p;
 if((unsigned)q.aspect>=SSX3_HOST_VIDEO_ASPECT_COUNT)return EINVAL;
 if(row==6){
  for(unsigned step=1;step<=SSX3_HOST_VIDEO_ASPECT_COUNT;step++){
   enum ssx3_host_video_aspect aspect=(enum ssx3_host_video_aspect)cycle((size_t)q.aspect,step,SSX3_HOST_VIDEO_ASPECT_COUNT,direction);
   size_t selected=RENDER_SIZE_COUNT;uint64_t distance=UINT64_MAX;
   for(size_t i=0;i<RENDER_SIZE_COUNT;i++){uint32_t w=render_sizes[aspect][i][0],h=render_sizes[aspect][i][1];
    struct ssx3_host_video_preferences trial=q;trial.render_width=w;trial.render_height=h;
    if(!render_choice_supported(v,&trial))continue;
    uint32_t height=v->aspect_height_hint?v->aspect_height_hint:q.render_height;
    uint64_t delta=h>height?h-height:height-h;
    if(delta<distance){distance=delta;selected=i;}}
   if(selected<RENDER_SIZE_COUNT){q.aspect=aspect;q.render_width=render_sizes[aspect][selected][0];q.render_height=render_sizes[aspect][selected][1];return ssx3_host_video_settings_edit(backend(v),&q);}
  }return ENOTSUP;
 }
 if(row==5){size_t start=direction<0?0:RENDER_SIZE_COUNT-1;
  for(size_t i=0;i<RENDER_SIZE_COUNT;i++)if(q.render_width==render_sizes[q.aspect][i][0]&&q.render_height==render_sizes[q.aspect][i][1]){start=i;break;}
  for(size_t k=1;k<=RENDER_SIZE_COUNT;k++){size_t i=cycle(start,k,RENDER_SIZE_COUNT,direction);uint32_t w=render_sizes[q.aspect][i][0],h=render_sizes[q.aspect][i][1];
   struct ssx3_host_video_preferences trial=q;trial.render_width=w;trial.render_height=h;
   if(!render_choice_supported(v,&trial))continue;
   q.render_width=w;q.render_height=h;int e=ssx3_host_video_settings_edit(backend(v),&q);if(!e)v->aspect_height_hint=h;return e;}
  return ENOTSUP;
 }
 if(row==4){uint32_t mask=v->capabilities.presentation_mask;unsigned current=(unsigned)q.presentation;if(current>=SSX3_HOST_VIDEO_PRESENT_COUNT)return EINVAL;
  for(unsigned i=1;i<=SSX3_HOST_VIDEO_PRESENT_COUNT;i++){unsigned next=(unsigned)cycle(current,i,SSX3_HOST_VIDEO_PRESENT_COUNT,direction);if(mask&(UINT32_C(1)<<next)){q.presentation=(enum ssx3_host_video_presentation)next;return ssx3_host_video_settings_edit(backend(v),&q);}}return ENOTSUP;}
 size_t index=0;int e=ssx3_host_video_capabilities_resolve_display(&v->capabilities,&q.display,&index);if(e)return e;
 if(row==0){if(v->capabilities.display_count<2)return 0;index=cycle(index,1,v->capabilities.display_count,direction);
  e=ssx3_host_video_capabilities_bind_display(&q,&v->capabilities,index);if(e)return e;q.window_positioned=0;e=normalize(v,&q);}
 else if(row==1){enum ssx3_host_video_mode_kind initial=q.mode;int found=0;
  for(unsigned i=1;i<=3;i++){struct ssx3_host_video_preferences trial=q;trial.mode=(enum ssx3_host_video_mode_kind)cycle((size_t)initial,i,3,direction);
   if(trial.mode==SSX3_HOST_VIDEO_WINDOWED){trial.width=trial.window_width;trial.height=trial.window_height;trial.format=trial.refresh=0;}
   e=mode_select(&v->capabilities,&trial);if(!e){q=trial;found=1;break;}}if(!found)return ENOTSUP;}
 else if(row==2&&q.mode==SSX3_HOST_VIDEO_WINDOWED){unsigned i=0;for(;i<sizeof sizes/sizeof sizes[0];i++)if(q.width==sizes[i][0]&&q.height==sizes[i][1])break;
  for(unsigned k=0;k<sizeof sizes/sizeof sizes[0];k++){i=(unsigned)cycle(i>=sizeof sizes/sizeof sizes[0]?(direction<0?0:sizeof sizes/sizeof sizes[0]-1):i,1,sizeof sizes/sizeof sizes[0],direction);struct ssx3_host_video_preferences trial=q;trial.width=sizes[i][0];trial.height=sizes[i][1];
   e=ssx3_host_video_capabilities_validate_request(&v->capabilities,&trial);if(!e){q=trial;break;}}}
 else if((row==2||row==3)&&q.mode==SSX3_HOST_VIDEO_FULLSCREEN){
  const struct ssx3_host_video_display *d=&v->capabilities.displays[index];
  uint64_t current=row==2?((uint64_t)q.width<<32)|q.height:q.refresh;
  uint64_t chosen=0,wrapped=0;int have_chosen=0,have_wrapped=0;
  for(size_t i=0;i<d->mode_count;i++){const struct ssx3_host_video_mode *m=&d->modes[i];
   if(m->width<=0||m->height<=0||m->refresh<=0)continue;
   if(row==3&&(m->width!=(int)q.width||m->height!=(int)q.height||m->format!=q.format))continue;
   struct ssx3_host_video_preferences trial=q;trial.width=(uint32_t)m->width;trial.height=(uint32_t)m->height;trial.refresh=(uint32_t)m->refresh;trial.format=m->format;
   if(ssx3_host_video_capabilities_validate_request(&v->capabilities,&trial))continue;
   uint64_t key=row==2?((uint64_t)trial.width<<32)|trial.height:trial.refresh;if(key==current)continue;
   if(!have_wrapped||(direction>0?key<wrapped:key>wrapped)){wrapped=key;have_wrapped=1;}
   if((direction>0?key>current:key<current)&&(!have_chosen||(direction>0?key<chosen:key>chosen))){chosen=key;have_chosen=1;}
  }
  if(!have_chosen){if(!have_wrapped)return 0;chosen=wrapped;}
  int found=0,best_format=0;uint64_t best_distance=0;struct ssx3_host_video_preferences best=q;
  for(size_t i=0;i<d->mode_count;i++){const struct ssx3_host_video_mode *m=&d->modes[i];
   if(m->width<=0||m->height<=0||m->refresh<=0)continue;
   uint64_t key=row==2?((uint64_t)(uint32_t)m->width<<32)|(uint32_t)m->height:(uint32_t)m->refresh;if(key!=chosen)continue;
   if(row==3&&(m->width!=(int)q.width||m->height!=(int)q.height||m->format!=q.format))continue;
   struct ssx3_host_video_preferences trial=q;trial.width=(uint32_t)m->width;trial.height=(uint32_t)m->height;trial.refresh=(uint32_t)m->refresh;trial.format=m->format;
   if(ssx3_host_video_capabilities_validate_request(&v->capabilities,&trial))continue;
   int same_format=trial.format==q.format;uint64_t distance=trial.refresh>q.refresh?trial.refresh-q.refresh:q.refresh-trial.refresh;
   if(!found||same_format>best_format||(same_format==best_format&&(distance<best_distance||
      (distance==best_distance&&(trial.refresh>best.refresh||(trial.refresh==best.refresh&&trial.format<best.format)))))){
    found=1;best=trial;best_format=same_format;best_distance=distance;}
  }
  if(!found)return ENOTSUP;q=best;
 }
 else return 0;
 if(e)return e;return ssx3_host_video_settings_edit(backend(v),&q);
}
static int desktop_reset(struct video_context *v)
{
 struct ssx3_native_ui_input *in=v->parent->frontend->ui_input;
 return in&&in->desktop?ssx3_host_menu_input_reset(in->desktop):0;
}
static int close_request(struct video_context *v,const struct ssx3_host_video_snapshot *s)
{
 if(!v->closing){int e=desktop_reset(v);if(e)v->error=e;}
 v->closing=1;if(s->phase==SSX3_HOST_VIDEO_CLOSING)return 0;
 if(s->phase==SSX3_HOST_VIDEO_SAVING)return 0;
 int e=ssx3_host_video_settings_revert(backend(v),s->generation);if(e)v->error=e;return 0;
}
static int poll_context(struct video_context *v)
{
 struct ssx3_host_video_snapshot s;int e=ssx3_host_video_settings_snapshot(backend(v),&s);if(e){v->error=e;return 0;}
 if(v->closing&&s.phase==SSX3_HOST_VIDEO_IDLE){
  e=ssx3_host_video_settings_revert(backend(v),s.generation);if(e){v->error=e;return 0;}
  if(v->context.base.engine->first_primary_context==&v->context.base){v->closing=0;
   if(ssx3_ui_engine_request_close_primary(v->context.base.engine,1)!=SSX3_UI_ENGINE_OK)v->error=EIO;
   return 1;}}
 else if(v->closing&&s.phase!=SSX3_HOST_VIDEO_CLOSING)close_request(v,&s);
 return 0;
}
static void dismiss_notice(struct video_context *v,const struct ssx3_host_video_snapshot *s)
{
 if(s->phase==SSX3_HOST_VIDEO_IDLE&&(s->operation_error||s->recovery_fallback||s->persistence_error)){
  v->notice_dismissed=1;v->dismissed_generation=s->generation;
 }
}
static int video_actions(struct video_context *v,const struct ssx3_host_video_snapshot *snapshot,
 int up,int down,int left,int right,int yes,int back,int *error)
{
 struct ssx3_ui_context *base=&v->context.base;struct ssx3_host_video_snapshot s=*snapshot;int e=0;*error=0;
 if((up||down||left||right||yes||back)&&base->engine->sound){struct ssx3_ui_sound *sound=base->engine->sound;
  if(!sound->play||!sound->play(sound,(up||down||left||right)?1u:back?4u:6u,error))return 0;}
 if(v->closing)return 1;
 if(up||down||left||right||yes||back)dismiss_notice(v,&s);
 if(back){
  if(s.phase==SSX3_HOST_VIDEO_CONFIRM)e=ssx3_host_video_settings_revert(backend(v),s.generation);
  else if(s.phase==SSX3_HOST_VIDEO_IDLE&&v->page!=VIDEO_OVERVIEW){v->selected=overview_row(v);v->page=VIDEO_OVERVIEW;}
  else close_request(v,&s);
  if(e)v->error=e;return 1;
 }
 unsigned count=s.phase==SSX3_HOST_VIDEO_CONFIRM?2:page_rows(v);
 if(up)v->selected=(v->selected+count-1)%count;else if(down)v->selected=(v->selected+1)%count;
 if(s.phase==SSX3_HOST_VIDEO_CONFIRM){if(yes)e=v->selected==0?ssx3_host_video_settings_keep(backend(v),s.generation):ssx3_host_video_settings_revert(backend(v),s.generation);}
 else if(s.phase==SSX3_HOST_VIDEO_IDLE&&(yes||left||right)){
  if(v->selected==page_rows(v)-1u){if(yes){if(v->page==VIDEO_OVERVIEW)return close_request(v,&s),1;v->selected=overview_row(v);v->page=VIDEO_OVERVIEW;}}
  else if(v->selected==apply_row(v)){if(yes){struct ssx3_host_video_preferences q=s.edited;
   e=s.capabilities_error?s.capabilities_error:ssx3_host_video_capabilities_validate_request(&v->capabilities,&q);
   if(!e&&((unsigned)q.presentation>=SSX3_HOST_VIDEO_PRESENT_COUNT||!(v->capabilities.presentation_mask&(UINT32_C(1)<<(unsigned)q.presentation))))e=ENOTSUP;
   if(!e&&((unsigned)q.quality.antialiasing>=SSX3_HOST_AA_COUNT||!(v->capabilities.antialiasing_mask&(UINT32_C(1)<<(unsigned)q.quality.antialiasing))))e=ENOTSUP;
   if(!e&&!render_choice_supported(v,&q))e=ERANGE;
   if(!e)e=ssx3_host_video_settings_edit(backend(v),&q);
   if(!e)e=ssx3_host_video_settings_apply(backend(v),&v->generation);}}
  else if(v->page==VIDEO_OVERVIEW){if(yes){v->page=v->selected==0?VIDEO_DISPLAY:v->selected==1?VIDEO_QUALITY:v->selected==2?VIDEO_WORLD:VIDEO_PERFORMANCE;v->selected=0;}}
  else if(v->page==VIDEO_QUALITY&&v->selected==4){if(yes){struct ssx3_host_video_preferences q=s.edited;enum ssx3_host_terrain_detail terrain=q.quality.terrain_detail;q.quality=ssx3_host_video_quality_defaults();q.quality.terrain_detail=terrain;e=ssx3_host_video_settings_edit(backend(v),&q);}}
  else if(v->page==VIDEO_WORLD&&v->selected==1){if(yes){struct ssx3_host_video_preferences q=s.edited;q.quality.terrain_detail=SSX3_HOST_TERRAIN_ORIGINAL;e=ssx3_host_video_settings_edit(backend(v),&q);}}
  else if(editable(v,&s.edited,v->selected)){
   int direction=left&&!right&&!yes?-1:1;
   if(v->page==VIDEO_DISPLAY)e=change_choice(v,&s.edited,v->selected,direction);
   else if(v->page==VIDEO_PERFORMANCE){struct ssx3_host_video_preferences q=s.edited;
    const uint32_t *rates=ssx3_host_video_frame_limits;
    if(v->selected==0)q.physics_hz=q.physics_hz==60?90:60;
    else {size_t current=0;for(size_t i=0;i<SSX3_FRAME_LIMIT_COUNT;i++)if(rates[i]==q.frame_limit)current=i;q.frame_limit=rates[cycle(current,1,SSX3_FRAME_LIMIT_COUNT,direction)];}
    e=ssx3_host_video_settings_edit(backend(v),&q);}
   else if(v->page==VIDEO_WORLD){struct ssx3_host_video_preferences q=s.edited;
    static const enum ssx3_host_terrain_detail levels[]={SSX3_HOST_TERRAIN_LOW,SSX3_HOST_TERRAIN_ORIGINAL,SSX3_HOST_TERRAIN_HIGH,SSX3_HOST_TERRAIN_MAXIMUM};size_t current=0;
    for(size_t i=0;i<SSX3_HOST_TERRAIN_COUNT;i++)if(levels[i]==q.quality.terrain_detail)current=i;
    q.quality.terrain_detail=levels[cycle(current,1,SSX3_HOST_TERRAIN_COUNT,direction)];e=ssx3_host_video_settings_edit(backend(v),&q);}
   else {struct ssx3_host_video_preferences q=s.edited;
    if(v->selected==0){static const uint32_t levels[]={0,2,4,8,16};size_t start=0;
     for(size_t i=0;i<5;i++)if(q.quality.anisotropy==levels[i])start=i;
     for(size_t k=1;k<=5;k++){size_t next=cycle(start,k,5,direction);if(levels[next]<=v->capabilities.max_anisotropy){q.quality.anisotropy=levels[next];break;}}}
    else if(v->selected==1){int32_t limit=(int32_t)v->capabilities.max_mip_bias_quarters;if(limit>8)limit=8;
     int32_t bias=q.quality.mip_bias_quarters+direction;if(bias>limit)bias=limit;if(bias< -limit)bias= -limit;q.quality.mip_bias_quarters=bias;}
    else if(v->selected==2){int32_t value=(int32_t)q.quality.brightness+direction*5;if(value>150)value=150;if(value<50)value=50;q.quality.brightness=(uint32_t)value;}
    else {static const enum ssx3_host_antialiasing modes[]={SSX3_HOST_AA_OFF,SSX3_HOST_AA_FXAA,SSX3_HOST_AA_SMAA,SSX3_HOST_AA_MSAA_2X,SSX3_HOST_AA_MSAA_4X,SSX3_HOST_AA_SSAA_2X};size_t current=0;int found=0;
     for(size_t i=0;i<SSX3_HOST_AA_COUNT;i++)if(modes[i]==q.quality.antialiasing)current=i;
     for(size_t k=1;k<=SSX3_HOST_AA_COUNT;k++){enum ssx3_host_antialiasing next=modes[cycle(current,k,SSX3_HOST_AA_COUNT,direction)];
      if(!(v->capabilities.antialiasing_mask&(UINT32_C(1)<<(unsigned)next)))continue;
      q.quality.antialiasing=next;if(!render_choice_supported(v,&q))continue;found=1;break;}
     if(!found)e=ENOTSUP;}
    if(!e)e=ssx3_host_video_settings_edit(backend(v),&q);
   }
  }
 }
 if(e)v->error=e;else if(yes||left||right)v->error=0;return 1;
}
static int pre_input(struct ssx3_native_ui_input *in,struct ssx3_ui_context *base,int *consumed,int *error)
{
 struct video_context *v=(void *)base;struct ssx3_host_video_snapshot s;*consumed=1;*error=0;
 int e=ssx3_host_video_settings_snapshot(backend(v),&s);if(e){v->error=e;return 1;}
 int up=0,down=0,left=0,right=0,yes=0,back=0;
 if(!ssx3_native_ui_input_navigation(in,0,&up)||!ssx3_native_ui_input_navigation(in,1,&down)||
    !ssx3_native_ui_input_navigation(in,2,&left)||!ssx3_native_ui_input_navigation(in,3,&right)||
    !ssx3_native_ui_input_action(in,0x7a,&yes)||!ssx3_native_ui_input_action(in,0x7b,&back)){*error=EIO;return 0;}
 if(up||down||left||right||yes||back)v->desktop_used=0;
 return video_actions(v,&s,up,down,left,right,yes,back,error);
}
static int hit_text(const struct ssx3_ui_text *text,float x,float y,float bounds[4])
{return ssx3_ui_text_line_bounds(text,bounds)&&x>=bounds[0]-12.0f&&x<=bounds[2]+12.0f&&y>=bounds[1]-3.0f&&y<=bounds[3]+3.0f;}
static int video_hit(struct video_context *v,const struct ssx3_host_video_snapshot *s,float x,float y)
{
 float bounds[4];
 if(hit_text(v->lines[20],x,y,bounds))return -3;
 if(hit_text(v->lines[19],x,y,bounds))return -2;
 unsigned count=s->phase==SSX3_HOST_VIDEO_CONFIRM?2u:page_rows(v);
 return ssx3_fe_video_row_hit(&v->layout,count,x,y);
}
static int desktop_input(struct video_context *v,struct ssx3_native_ui_input *in,const struct ssx3_host_video_snapshot *s,int *used,int *error)
{
 *used=0;*error=0;if(!in->desktop)return 1;
 if(v->closing||v->context.base.engine->first_primary_context!=&v->context.base||!(v->context.base.state_flags&8u)||((v->context.base.state_flags>>8)&63u)!=5u){*error=desktop_reset(v);return !*error;}
 uint64_t consumer=(uint64_t)(uintptr_t)v^((uint64_t)(v->page+1u)<<56)^((uint64_t)s->phase<<52);
 struct ssx3_host_menu_input_event event;unsigned available=0;
 *error=ssx3_host_menu_input_read(in->desktop,consumer,&event,&available);if(*error)return 0;if(!available)return 1;
 *used=1;v->desktop_used=1;
 int up=event.kind==SSX3_MENU_UP,down=event.kind==SSX3_MENU_DOWN;
 int left=event.kind==SSX3_MENU_LEFT,right=event.kind==SSX3_MENU_RIGHT;
 int yes=event.kind==SSX3_MENU_ACCEPT,back=event.kind==SSX3_MENU_BACK;
 if(event.kind>=SSX3_MENU_POINTER){
  float x,y;if(ssx3_ui_pointer_map(v->parent->frontend->process->renderer,&event,event.x,event.y,&x,&y))return 1;
  if(event.kind==SSX3_MENU_POINTER_BACK)back=1;
  else {
   int target=video_hit(v,s,x,y);
   if(event.kind==SSX3_MENU_CLICK){float px,py;
    if(ssx3_ui_pointer_map(v->parent->frontend->process->renderer,&event,event.press_x,event.press_y,&px,&py)||video_hit(v,s,px,py)!=target)return 1;
    if(target==-3)back=1;else if(target==-2)yes=1;
    else if(target>=0){v->selected=(unsigned)target;yes=1;
     float bounds[4];if(s->phase!=SSX3_HOST_VIDEO_CONFIRM&&(unsigned)target<page_values(v)&&editable(v,&s->edited,(unsigned)target)&&
       ssx3_ui_text_line_bounds(v->lines[10+(unsigned)target],bounds)&&x>=bounds[0]-8.0f&&x<bounds[0]+20.0f){yes=0;left=1;}}
   }else if(target>=0){
    if(v->selected!=(unsigned)target)dismiss_notice(v,s);
    v->selected=(unsigned)target;
    if(event.kind==SSX3_MENU_SCROLL&&event.amount){
     if(s->phase==SSX3_HOST_VIDEO_IDLE&&editable(v,&s->edited,(unsigned)target)){right=event.amount>0;left=event.amount<0;}
     else{up=event.amount>0;down=event.amount<0;}
    }
   }
  }
 }
 return video_actions(v,s,up,down,left,right,yes,back,error);
}
static int input(struct ssx3_native_ui_input *in,struct ssx3_ui_context *base)
{
 if(!in||!base)return 0;struct video_context *v=(void *)base;struct ssx3_host_video_snapshot s;int e=refresh(v,&s);if(e){v->error=e;return 0;}
 if(poll_context(v))return 1;
 int used=0,error=0;if(!desktop_input(v,in,&s,&used,&error)){if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;}
 if(used)return 1;
 return ssx3_native_ui_input_fe_update(in,base);
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct video_context *v=(void *)base;if(v->activate_error){*error=v->activate_error;return 0;}
 if(!v->activate_stage){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&v->screen,base,ssx3_ui_name_id("19game_opt"),v->parent->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){v->activate_error=*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}v->activate_stage=1;}
 if(v->activate_stage==1){
  for(unsigned number=0;number<2;number++){const struct ssx3_ui_action *action=ssx3_ui_action_by_number(&v->screen->actions,(uint16_t)number);
   if(!action){*error=ENODATA;return 0;}
   for(size_t i=0;i<action->count;i++)if(action->commands[i].kind!=SSX3_UI_ACTION_SET_PROPERTIES&&action->commands[i].kind!=SSX3_UI_ACTION_BIND_ANIMATION){*error=ENOTSUP;return 0;}}
  if(ssx3_ui_event_enqueue(&v->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
  v->screen->events.last->end=1;v->activate_stage=2;
 }
 if(!v->rows){struct ssx3_ui_group *rows=calloc(1,sizeof *rows);if(!rows){*error=ENOMEM;return 0;}
  const float origin[3]={0};ssx3_ui_group_construct(rows,origin);
  if(!ssx3_ui_screen_append_dynamic(v->screen,&rows->object)){free(rows);*error=EINVAL;return 0;}v->rows=rows;}
 while(v->activate_count<VIDEO_TEXTS){unsigned i=v->activate_count;
  struct ssx3_ui_object *source=ssx3_ui_graph_find(&v->screen->graph,i==0?UINT32_C(0x094dea53):i==17?UINT32_C(0x03417174):i>=19?UINT32_C(0x069acf73):UINT32_C(0x0bb6b1c4));
  if(!source||!ssx3_ui_text_is(source)){*error=ENODATA;return 0;}
  struct ssx3_ui_text *reference=(void *)source,*t=calloc(1,sizeof *t);if(!t){*error=ENOMEM;return 0;}
  const float origin[3]={0};ssx3_ui_text_construct(t,v->screen,origin,reference->default_first);ssx3_ui_text_bind_node(t);
  unsigned priority=(source->flags>>8)&31u;if(priority<31u)++priority;
  t->object.flags=(t->object.flags&~UINT32_C(0x7ff00))|(priority<<8)|((uint32_t)((i>=1&&i<=9)||i==18?33u:9u)<<13);
  memcpy(t->default_second,reference->default_second,sizeof t->default_second);memcpy(t->explicit_color,reference->explicit_color,sizeof t->explicit_color);t->text_flags=reference->text_flags;
  if(i==0){
   if(!ssx3_ui_screen_append_dynamic(v->screen,&t->object)){
    t->object.node_ops->destroy(&t->object);free(t);*error=EINVAL;return 0;
   }
  }else ssx3_ui_group_append(v->rows,&t->object);
  v->lines[i]=t;++v->activate_count;
 }
 while(v->icon_count<2){unsigned i=v->icon_count;
  struct ssx3_ui_object *source=ssx3_ui_graph_find(&v->parent->screen->graph,ssx3_ui_name_id(i?"xbb":"xba"));
  if(!source||!source->definition||source->definition->node_kind!=1||!((struct ssx3_ui_sprite *)source)->texture){*error=ENODATA;return 0;}
  struct ssx3_ui_sprite *reference=(void *)source,*icon=calloc(1,sizeof *icon);if(!icon){*error=ENOMEM;return 0;}
  const float origin[3]={0};ssx3_ui_sprite_construct(icon,origin);icon->object.screen=v->screen;
  icon->texture=reference->texture;icon->rendering_flags=reference->rendering_flags;ssx3_ui_sprite_set_percent(icon,1,1);
  icon->object.position[0]=v->layout.button_x;icon->object.position[1]=370.0f+26.0f*i;icon->object.parameters[0]=icon->object.parameters[1]=20;
  icon->object.flags=(icon->object.flags&~UINT32_C(0x7ff00))|(UINT32_C(13)<<8)|(UINT32_C(9)<<13);
  ssx3_ui_group_append(v->rows,&icon->object);v->icons[i]=icon;++v->icon_count;
 }
 struct ssx3_host_video_snapshot s;int e=refresh(v,&s);if(e){*error=e;return 0;}return 1;
}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active;struct video_context *v=(void *)base;
 if(v->screen)v->screen->root.flags|=0x10u;
 if(v->lines[0]&&!ssx3_ui_node_set_active(&v->lines[0]->object,1,error))return 0;
 return !v->rows||ssx3_ui_node_set_active(&v->rows->object,1,error);
}
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;*error=0;*complete=1;return 1;}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;*error=0;*complete=1;return 1;}
static int deactivate(struct ssx3_ui_context *base,int arg,int *complete,int *error)
{
 (void)arg;struct video_context *v=(void *)base;struct ssx3_host_video_snapshot s;*complete=0;*error=desktop_reset(v);if(*error)return 0;
 int e=ssx3_host_video_settings_snapshot(backend(v),&s);if(e){v->error=e;return 1;}
 if(s.phase==SSX3_HOST_VIDEO_IDLE||s.phase==SSX3_HOST_VIDEO_CLOSING){*complete=1;return 1;}
 close_request(v,&s);return 1;
}
static int close_screens(struct ssx3_ui_context *base,int *error)
{struct video_context *v=(void *)base;*error=desktop_reset(v);if(*error)return 0;ssx3_ui_context_close_screens(base);v->screen=NULL;v->rows=NULL;memset(v->lines,0,sizeof v->lines);memset(v->icons,0,sizeof v->icons);v->icon_count=0;memset(v->cached,0,sizeof v->cached);v->activate_stage=v->activate_count=0;v->activate_error=0;return 1;}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *b)
{
 struct video_context *v=(void *)base;if(!v->screen)return;
 for(size_t i=0;i<v->screen->graph.count;i++){struct ssx3_ui_object *o=v->screen->graph.objects[i];if(!o||!o->definition)continue;
  unsigned kind=o->definition->node_kind;
  if(kind==2||kind==3||kind==5||kind==6||kind==7||o->identifier==UINT32_C(0x09cbb693))o->flags=(o->flags&~UINT32_C(0x40))|0x20u;
 }
 struct ssx3_ui_object *focus=ssx3_ui_graph_find(&v->screen->graph,UINT32_C(0x0c5b56f4));
 struct ssx3_ui_object *bar=ssx3_ui_graph_find(&v->screen->graph,UINT32_C(0x6ec));
 if(!focus||!bar||!bar->definition||bar->definition->node_kind!=8||((struct ssx3_ui_mesh *)bar)->vertex_count!=4||!((struct ssx3_ui_mesh *)bar)->colors){if(!r->native_error)r->native_error=ENODATA;ssx3_renderer_native_fail(r);return;}
 for(unsigned i=0;i<4;i++)bar->property_target.ops->set(&bar->property_target,(uint16_t)(26u+9u*i),255.0f);
 focus->flags|=0x40u;bar->flags|=0x40u;focus->position[0]=v->layout.left;focus->position[1]=ssx3_fe_video_row_y(&v->layout,v->selected);
 bar->scale[0]=(v->layout.right-v->layout.left)/522.0f;bar->scale[1]=v->layout.pitch/20.0f;
 struct ssx3_ui_object *guides[13];float x[13],scale[13];unsigned count=0;
 if(bar->scale[0]>1.0f){
  for(size_t i=0;i<v->screen->graph.count&&count<13;i++){
   struct ssx3_ui_object *o=v->screen->graph.objects[i];
   if(!o||!o->definition||o->definition->node_kind!=1||o->parameters[0]!=38.0f||o->parameters[1]!=3.0f||
      o->position[1]!=8.0f||o->position[0]<5.0f||o->position[0]>485.0f)continue;
   guides[count]=o;x[count]=o->position[0];scale[count]=o->scale[0];++count;
  }
  if(count==13)for(unsigned i=0;i<count;i++){
   guides[i]->position[0]=v->layout.left-70.0f+5.0f+(x[i]-5.0f)*bar->scale[0];
   guides[i]->scale[0]=scale[i]*bar->scale[0];
  }
 }
 ssx3_fe_ui_context_draw_screens(base,r,b);
 for(unsigned i=0;i<count;i++){guides[i]->position[0]=x[i];guides[i]->scale[0]=scale[i];}
}
int ssx3_fe_video_settings_prepare_retire(struct ssx3_ui_context *base)
{
 if(!base||base->ops!=&ops)return EINVAL;struct video_context *v=(void *)base;struct ssx3_host_video_snapshot s;
 int e=ssx3_host_video_settings_snapshot(backend(v),&s);if(e)return e;
 if(s.phase==SSX3_HOST_VIDEO_IDLE||s.phase==SSX3_HOST_VIDEO_CLOSING)return 0;
 if(s.phase!=SSX3_HOST_VIDEO_SAVING){e=ssx3_host_video_settings_revert(backend(v),s.generation);if(e)return e;}
 return EBUSY;
}
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct video_context *v=(void *)base;if(owner!=&v->allocation||base->registered||ssx3_fe_video_settings_prepare_retire(base))return 0;ssx3_ui_context_close(base);ssx3_host_video_capabilities_clear(&v->capabilities);if(v->parent->video_settings_context==base)v->parent->video_settings_context=NULL;free(v);return 1;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate_operation=deactivate,.close_screens=close_screens,.update_input=input,.pre_screen_input=pre_input,.draw=draw};
int ssx3_fe_video_settings_is_context(const struct ssx3_ui_context *base){return base&&base->ops==&ops;}
int ssx3_fe_video_settings_open(struct ssx3_fe_main_menu *parent,int *error)
{
 if(!error)return 0;*error=0;if(!parent||!parent->frontend||!parent->frontend->process||!parent->frontend->process->video_settings||parent->video_settings_context){*error=EBUSY;return 0;}
 struct video_context *v=calloc(1,sizeof *v);if(!v){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&v->context,parent->context.base.engine);v->parent=parent;v->context.base.parent=&parent->context.base;
 v->context.base.identity=INT32_MIN;
 v->context.base.ops=&ops;v->context.base.allocation_owner=&v->allocation;v->context.base.destroy_allocation=destroy;parent->video_settings_context=&v->context.base;
 enum ssx3_ui_engine_status st=ssx3_ui_engine_register_modal(v->context.base.engine,&v->context.base);
 if(st!=SSX3_UI_ENGINE_OK){parent->video_settings_context=NULL;free(v);*error=EIO;return 0;}return 1;
}
