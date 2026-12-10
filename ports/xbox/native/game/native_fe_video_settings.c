#define _POSIX_C_SOURCE 200809L
#include "native_fe_video_settings.h"
#include "native_fe_main_menu.h"
#include "native_first_state_owner.h"
#include "host_video_settings.h"
#include "host_video_capabilities.h"
#include "native_ui_context_registration.h"
#include "native_ui_input.h"
#include "native_ui_text.h"
#include "native_ui_group.h"
#include "native_ui_screen.h"
#include "native_ui_fonts.h"
#include "native_font_measure.h"
#include "native_renderer_internal.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct video_context {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_fe_main_menu *parent;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_group *rows;
 struct ssx3_ui_text *lines[11];
 struct ssx3_host_video_capabilities capabilities;
 uint64_t capabilities_generation,normalized_generation,last_refresh;
 uint64_t generation;
 unsigned selected,closing;
 unsigned activate_stage,activate_count;
 int activate_error;
 enum ssx3_host_video_phase previous_phase;
 int error;
 char cached[11][128];
};
static const struct ssx3_ui_context_ops ops;
static const uint32_t render_sizes[SSX3_HOST_VIDEO_ASPECT_COUNT][6][2]={
 {{640,480},{960,720},{1280,960},{1600,1200},{1920,1440},{2560,1920}},
 {{768,480},{1152,720},{1536,960},{1920,1200},{2304,1440},{3072,1920}},
 {{960,540},{1280,720},{1600,900},{1920,1080},{2560,1440},{3200,1800}}
};
static const uint32_t sizes[][2]={{640,480},{1280,720},{1280,960},{1600,900},{1920,1080},{2560,1440},{3840,2160}};
enum video_string {VIDEO_TITLE,VIDEO_KEEP,VIDEO_REVERT,VIDEO_APPLY,VIDEO_BACK,VIDEO_HELP,VIDEO_APPLYING,VIDEO_CONFIRM,VIDEO_ROW,VIDEO_RESTORING,VIDEO_RESTORED,VIDEO_RECOVERY,VIDEO_SAVE_ERROR,VIDEO_ERROR,VIDEO_UNAVAILABLE,VIDEO_FALLBACK_WAIT,VIDEO_FALLBACK,VIDEO_COUNT};
static const char *const strings[VIDEO_COUNT]={"Settings - Video","Keep","Revert","Apply","Back","Confirm changes selected value","Applying...","Keep changes? %llu","%s %s","Could not apply. Restoring previous mode...","Could not apply. Previous mode restored.","Could not restore the previous mode.","Changes kept, but could not be saved.","Could not change video settings.","Display mode unavailable.","Restoring a supported display mode...","A supported display mode was restored."};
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
 struct timespec now;if(clock_gettime(CLOCK_MONOTONIC,&now))return errno;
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
static int refresh(struct video_context *v,struct ssx3_host_video_snapshot *s)
{
 int e=ssx3_host_video_settings_snapshot(backend(v),s);if(e)return e;
 e=capability_refresh(v,s);if(e)v->error=e;
 if(s->phase==SSX3_HOST_VIDEO_IDLE&&v->capabilities_generation&&v->normalized_generation!=v->capabilities_generation){
  struct ssx3_host_video_preferences q=s->edited;e=normalize(v,&q);
  if(!e){if(!ssx3_host_video_preferences_equal(&q,&s->edited)){e=ssx3_host_video_settings_edit(backend(v),&q);if(!e)s->edited=q;}}
  if(e)v->error=e;else {v->error=0;v->normalized_generation=v->capabilities_generation;}
 }
 if(s->phase==SSX3_HOST_VIDEO_CONFIRM&&v->previous_phase!=SSX3_HOST_VIDEO_CONFIRM)v->selected=0;
 if(s->phase!=SSX3_HOST_VIDEO_CONFIRM&&v->previous_phase==SSX3_HOST_VIDEO_CONFIRM)v->selected=0;
 v->previous_phase=s->phase;char text[11][128]={{0}};
 if(s->phase==SSX3_HOST_VIDEO_CONFIRM){
  snprintf(text[0],sizeof text[0],strings[VIDEO_CONFIRM],(unsigned long long)((s->remaining_ms+999)/1000));
  snprintf(text[1],sizeof text[1],strings[VIDEO_ROW],v->selected==0?">":" ",strings[VIDEO_KEEP]);
  snprintf(text[2],sizeof text[2],strings[VIDEO_ROW],v->selected==1?">":" ",strings[VIDEO_REVERT]);
 }else{
  char name[48]="Unavailable";size_t index=0;
  if(!ssx3_host_video_capabilities_resolve_display(&v->capabilities,&s->edited.display,&index))display_name(name,sizeof name,v->capabilities.displays[index].name);
  const char *mode=s->edited.mode==SSX3_HOST_VIDEO_WINDOWED?"Windowed":s->edited.mode==SSX3_HOST_VIDEO_BORDERLESS?"Borderless":"Fullscreen";
  snprintf(text[0],sizeof text[0],"%s",strings[VIDEO_TITLE]);
  snprintf(text[1],sizeof text[1],"%s Display: %s",v->selected==0?">":" ",name);
  snprintf(text[2],sizeof text[2],"%s Window mode: %s",v->selected==1?">":" ",mode);
  snprintf(text[3],sizeof text[3],"%s Resolution: %ux%u",v->selected==2?">":" ",s->edited.width,s->edited.height);
  if(s->edited.mode==SSX3_HOST_VIDEO_FULLSCREEN)snprintf(text[4],sizeof text[4],"%s Refresh: %u Hz",v->selected==3?">":" ",s->edited.refresh);
  else {int hz=0;if(!ssx3_host_video_capabilities_resolve_display(&v->capabilities,&s->edited.display,&index))hz=v->capabilities.displays[index].desktop.refresh;
   if(hz>0)snprintf(text[4],sizeof text[4],"%s Refresh: desktop (%d Hz)",v->selected==3?">":" ",hz);
   else snprintf(text[4],sizeof text[4],"%s Refresh: desktop",v->selected==3?">":" ");}
  static const char *const presentation[]={"On","Off","On (latest frame)","Adaptive"};
  unsigned present=(unsigned)s->edited.presentation;
  const char *label=present<SSX3_HOST_VIDEO_PRESENT_COUNT?presentation[present]:"Unavailable";
  snprintf(text[5],sizeof text[5],"%s VSync: %s",v->selected==4?">":" ",label);
  snprintf(text[6],sizeof text[6],"%s Render resolution: %ux%u",v->selected==5?">":" ",s->edited.render_width,s->edited.render_height);
  static const char *const aspects[]={"4:3","16:10","16:9"};
  snprintf(text[7],sizeof text[7],"%s Aspect ratio: %s",v->selected==6?">":" ",(unsigned)s->edited.aspect<SSX3_HOST_VIDEO_ASPECT_COUNT?aspects[s->edited.aspect]:"Unavailable");
  snprintf(text[8],sizeof text[8],strings[VIDEO_ROW],v->selected==7?">":" ",strings[VIDEO_APPLY]);
  snprintf(text[9],sizeof text[9],strings[VIDEO_ROW],v->selected==8?">":" ",strings[VIDEO_BACK]);
  const char *status=s->recovery_error?strings[VIDEO_RECOVERY]:s->recovery_fallback?(s->phase==SSX3_HOST_VIDEO_IDLE?strings[VIDEO_FALLBACK]:strings[VIDEO_FALLBACK_WAIT]):s->operation_error?(s->phase==SSX3_HOST_VIDEO_IDLE?strings[VIDEO_RESTORED]:strings[VIDEO_RESTORING]):s->persistence_error?strings[VIDEO_SAVE_ERROR]:s->capabilities_error?strings[VIDEO_UNAVAILABLE]:v->error?strings[VIDEO_ERROR]:s->phase!=SSX3_HOST_VIDEO_IDLE?strings[VIDEO_APPLYING]:strings[VIDEO_HELP];
  if(status==strings[VIDEO_HELP]&&(!v->capabilities.presentation_mask||present>=SSX3_HOST_VIDEO_PRESENT_COUNT||!(v->capabilities.presentation_mask&(UINT32_C(1)<<present))))status=strings[VIDEO_UNAVAILABLE];
  snprintf(text[10],sizeof text[10],"%s",status);
 }
 for(unsigned i=0;i<11;i++)if(strcmp(v->cached[i],text[i])){
  struct ssx3_ui_text *line=v->lines[i];e=set_text(line,text[i]);if(e)return e;
  line->object.scale[0]=line->object.scale[1]=0.65f;
  struct ssx3_ui_engine *engine=v->context.base.engine;
  struct ssx3_native_font_resource *font=engine->fonts?engine->fonts->entries[line->text_flags&3u].font:NULL;
  if(font&&engine->text_globals&&line->text_buffer){struct ssx3_native_font_instance style=font->style;
   ssx3_ui_text_prepare_font(line,&style,style.base_scale_x,style.base_scale_y,engine->text_globals);
   float bounds[4];ssx3_native_font_measure16(&style,style.scale_x,style.scale_y,line->text_buffer,bounds,0);
   float shadow_x=style.shadow_x<0.0f?-style.shadow_x:style.shadow_x;
   float shadow_y=style.shadow_y<0.0f?-style.shadow_y:style.shadow_y;
   float width=bounds[2]-shadow_x,available_x=430.0f-shadow_x,available_y=23.0f-shadow_y;
   float factor=1.0f;
   if(available_x<=0.0f||available_y<=0.0f)factor=0.0f;
   else {if(width>available_x)factor=available_x/width;
    float height=(float)font->data.line_height*style.scale_y;
    if(height>available_y&&available_y/height<factor)factor=available_y/height;}
   float scale=0.65f*factor;
   line->object.scale[0]=line->object.scale[1]=scale;}
  memcpy(v->cached[i],text[i],strlen(text[i])+1);
 }
 return 0;
}
static int change_choice(struct video_context *v,struct ssx3_host_video_preferences *p,unsigned row)
{
 struct ssx3_host_video_preferences q=*p;
 if((unsigned)q.aspect>=SSX3_HOST_VIDEO_ASPECT_COUNT)return EINVAL;
 if(row==6){
  for(unsigned step=1;step<=SSX3_HOST_VIDEO_ASPECT_COUNT;step++){
   enum ssx3_host_video_aspect aspect=(enum ssx3_host_video_aspect)((q.aspect+step)%SSX3_HOST_VIDEO_ASPECT_COUNT);
   size_t selected=6;uint64_t distance=UINT64_MAX;
   for(size_t i=0;i<6;i++){uint32_t w=render_sizes[aspect][i][0],h=render_sizes[aspect][i][1];
    if(w>v->capabilities.render_max_width||h>v->capabilities.render_max_height)continue;
    uint64_t delta=h>q.render_height?h-q.render_height:q.render_height-h;
    if(delta<distance){distance=delta;selected=i;}}
   if(selected<6){q.aspect=aspect;q.render_width=render_sizes[aspect][selected][0];q.render_height=render_sizes[aspect][selected][1];return ssx3_host_video_settings_edit(backend(v),&q);}
  }return ENOTSUP;
 }
 if(row==5){size_t start=0;
  for(size_t i=0;i<6;i++)if(q.render_width==render_sizes[q.aspect][i][0]&&q.render_height==render_sizes[q.aspect][i][1]){start=i+1;break;}
  for(size_t k=0;k<6;k++){size_t i=(start+k)%6;uint32_t w=render_sizes[q.aspect][i][0],h=render_sizes[q.aspect][i][1];
   if(w>v->capabilities.render_max_width||h>v->capabilities.render_max_height)continue;
   q.render_width=w;q.render_height=h;return ssx3_host_video_settings_edit(backend(v),&q);}
  return ENOTSUP;
 }
 if(row==4){uint32_t mask=v->capabilities.presentation_mask;unsigned current=(unsigned)q.presentation;if(current>=SSX3_HOST_VIDEO_PRESENT_COUNT)return EINVAL;
  for(unsigned i=1;i<=SSX3_HOST_VIDEO_PRESENT_COUNT;i++){unsigned next=(current+i)%SSX3_HOST_VIDEO_PRESENT_COUNT;if(mask&(UINT32_C(1)<<next)){q.presentation=(enum ssx3_host_video_presentation)next;return ssx3_host_video_settings_edit(backend(v),&q);}}return ENOTSUP;}
 size_t index=0;int e=ssx3_host_video_capabilities_resolve_display(&v->capabilities,&q.display,&index);if(e)return e;
 if(row==0){if(v->capabilities.display_count<2)return 0;index=(index+1)%v->capabilities.display_count;
  e=ssx3_host_video_capabilities_bind_display(&q,&v->capabilities,index);if(e)return e;q.window_positioned=0;e=normalize(v,&q);}
 else if(row==1){enum ssx3_host_video_mode_kind initial=q.mode;int found=0;
  for(unsigned i=1;i<=3;i++){struct ssx3_host_video_preferences trial=q;trial.mode=(enum ssx3_host_video_mode_kind)((initial+i)%3);
   if(trial.mode==SSX3_HOST_VIDEO_WINDOWED){trial.width=trial.window_width;trial.height=trial.window_height;trial.format=trial.refresh=0;}
   e=mode_select(&v->capabilities,&trial);if(!e){q=trial;found=1;break;}}if(!found)return ENOTSUP;}
 else if(row==2&&q.mode==SSX3_HOST_VIDEO_WINDOWED){unsigned i=0;for(;i<sizeof sizes/sizeof sizes[0];i++)if(q.width==sizes[i][0]&&q.height==sizes[i][1])break;
  for(unsigned k=0;k<sizeof sizes/sizeof sizes[0];k++){i=(i>=sizeof sizes/sizeof sizes[0]?0:(i+1)%(sizeof sizes/sizeof sizes[0]));struct ssx3_host_video_preferences trial=q;trial.width=sizes[i][0];trial.height=sizes[i][1];
   e=ssx3_host_video_capabilities_validate_request(&v->capabilities,&trial);if(!e){q=trial;break;}}}
 else if((row==2||row==3)&&q.mode==SSX3_HOST_VIDEO_FULLSCREEN){const struct ssx3_host_video_display *d=&v->capabilities.displays[index];size_t start=0;int found=0;
  for(size_t i=0;i<d->mode_count;i++){const struct ssx3_host_video_mode *m=&d->modes[i];if(m->width==(int)q.width&&m->height==(int)q.height&&m->refresh==(int)q.refresh&&m->format==q.format){start=i+1;break;}}
  for(size_t k=0;k<d->mode_count;k++){const struct ssx3_host_video_mode *m=&d->modes[(start+k)%d->mode_count];if(m->width<=0||m->height<=0||m->refresh<=0)continue;
   if(row==2&&m->width==(int)q.width&&m->height==(int)q.height)continue;
   if(row==3&&(m->width!=(int)q.width||m->height!=(int)q.height||m->refresh==(int)q.refresh))continue;
   struct ssx3_host_video_preferences trial=q;trial.width=(uint32_t)m->width;trial.height=(uint32_t)m->height;trial.refresh=(uint32_t)m->refresh;trial.format=m->format;
   if(!ssx3_host_video_capabilities_validate_request(&v->capabilities,&trial)){q=trial;found=1;break;}}if(!found)return ENOTSUP;}
 else return 0;
 if(e)return e;return ssx3_host_video_settings_edit(backend(v),&q);
}
static int close_request(struct video_context *v,const struct ssx3_host_video_snapshot *s)
{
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
   if(ssx3_ui_engine_request_close_primary(v->context.base.engine,1)!=SSX3_UI_ENGINE_OK)v->error=EIO;}}
 else if(v->closing&&s.phase!=SSX3_HOST_VIDEO_CLOSING)close_request(v,&s);
 return 0;
}
static int input(struct ssx3_native_ui_input *in,struct ssx3_ui_context *base)
{struct video_context *v=(void *)base;struct ssx3_host_video_snapshot s;int e=refresh(v,&s);if(e)v->error=e;poll_context(v);return ssx3_native_ui_input_fe_update(in,base);}
static int pre_input(struct ssx3_native_ui_input *in,struct ssx3_ui_context *base,int *consumed,int *error)
{
 struct video_context *v=(void *)base;struct ssx3_host_video_snapshot s;*consumed=1;*error=0;
 int e=ssx3_host_video_settings_snapshot(backend(v),&s);if(e){v->error=e;return 1;}
 int up=0,down=0,yes=0,back=0;
 if(!ssx3_native_ui_input_navigation(in,2,&up)||!ssx3_native_ui_input_navigation(in,3,&down)||
    !ssx3_native_ui_input_action(in,0x7a,&yes)||!ssx3_native_ui_input_action(in,0x7b,&back)){*error=EIO;return 0;}
 if((up||down||yes||back)&&base->engine->sound){struct ssx3_ui_sound *sound=base->engine->sound;
  if(!sound->play||!sound->play(sound,(up||down)?1u:back?4u:6u,error))return 0;}
 if(back){close_request(v,&s);return 1;}
 unsigned count=s.phase==SSX3_HOST_VIDEO_CONFIRM?2:9;
 if(up)v->selected=(v->selected+count-1)%count;else if(down)v->selected=(v->selected+1)%count;
 if(!yes||v->closing)return 1;
 if(s.phase==SSX3_HOST_VIDEO_CONFIRM){e=v->selected==0?ssx3_host_video_settings_keep(backend(v),s.generation):ssx3_host_video_settings_revert(backend(v),s.generation);}
 else if(s.phase==SSX3_HOST_VIDEO_IDLE){
  if(v->selected==8)return close_request(v,&s),1;
  if(v->selected==7){struct ssx3_host_video_preferences q=s.edited;
   e=s.capabilities_error?s.capabilities_error:ssx3_host_video_capabilities_validate_request(&v->capabilities,&q);
   if(!e&&((unsigned)q.presentation>=SSX3_HOST_VIDEO_PRESENT_COUNT||!(v->capabilities.presentation_mask&(UINT32_C(1)<<(unsigned)q.presentation))))e=ENOTSUP;
   if(!e&&(q.render_width>v->capabilities.render_max_width||q.render_height>v->capabilities.render_max_height))e=ERANGE;
   if(!e)e=ssx3_host_video_settings_edit(backend(v),&q);
   if(!e)e=ssx3_host_video_settings_apply(backend(v),&v->generation);}
  else e=change_choice(v,&s.edited,v->selected);
 }
 if(e)v->error=e;else v->error=0;return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct video_context *v=(void *)base;if(v->activate_error){*error=v->activate_error;return 0;}
 if(!v->activate_stage){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&v->screen,base,ssx3_ui_name_id("111resetopts"),v->parent->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){v->activate_error=*error=EIO;return 0;}v->activate_stage=1;}
 if(v->activate_stage==1){for(size_t i=0;i<v->screen->graph.count;i++){struct ssx3_ui_object *o=v->screen->graph.objects[i];
  if(o&&o->definition&&(o->definition->node_kind==2||o->definition->node_kind==3||o->definition->node_kind==7||o->identifier==UINT32_C(0x0885e124)||o->identifier==UINT32_C(0x7e81)))o->flags=(o->flags&~UINT32_C(0x40))|0x20u;}
  if(ssx3_ui_event_enqueue(&v->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}v->activate_stage=2;}
 if(!v->rows){
  struct ssx3_ui_group *rows=calloc(1,sizeof *rows);if(!rows){*error=ENOMEM;return 0;}
  const float origin[3]={-79.0f,-28.0f,0};ssx3_ui_group_construct(rows,origin);
  struct ssx3_ui_object *panel=ssx3_ui_graph_find(&v->screen->graph,UINT32_C(0x376566));
  if(!panel||!panel->definition||panel->definition->node_kind!=0){free(rows);*error=ENODATA;return 0;}
  rows->object.screen=v->screen;ssx3_ui_group_append((struct ssx3_ui_group *)panel,&rows->object);v->rows=rows;
 }
 while(v->activate_count<11){unsigned i=v->activate_count;
  struct ssx3_ui_object *source=ssx3_ui_graph_find(&v->screen->graph,UINT32_C(0x7fc3));
  if(!source||!ssx3_ui_text_is(source)){*error=ENODATA;return 0;}
  struct ssx3_ui_text *reference=(struct ssx3_ui_text *)source;
  struct ssx3_ui_text *t=calloc(1,sizeof *t);if(!t){*error=ENOMEM;return 0;}
  const float pos[3]={100.0f,72.0f+25.0f*i,0};ssx3_ui_text_construct(t,v->screen,pos,reference->default_first);ssx3_ui_text_bind_node(t);
  memset(t->object.rotation,0,sizeof t->object.rotation);
  unsigned priority=(source->flags>>8)&31u;if(priority<31u)++priority;
  t->object.flags=(t->object.flags&~UINT32_C(0x7ff00))|(source->flags&UINT32_C(0x7e000))|(priority<<8);
  memcpy(t->default_second,reference->default_second,sizeof t->default_second);memcpy(t->explicit_color,reference->explicit_color,sizeof t->explicit_color);t->text_flags=reference->text_flags;
  t->object.scale[0]=t->object.scale[1]=0.65f;
  ssx3_ui_group_append(v->rows,&t->object);v->lines[i]=t;++v->activate_count;
 }
 struct ssx3_host_video_snapshot s;int e=refresh(v,&s);if(e){*error=e;return 0;}return 1;
}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{(void)active;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);}
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;*error=0;*complete=1;return 1;}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;*error=0;*complete=1;return 1;}
static int deactivate(struct ssx3_ui_context *base,int arg,int *complete,int *error)
{
 (void)arg;struct video_context *v=(void *)base;struct ssx3_host_video_snapshot s;*complete=0;*error=0;
 int e=ssx3_host_video_settings_snapshot(backend(v),&s);if(e){v->error=e;return 1;}
 if(s.phase==SSX3_HOST_VIDEO_IDLE||s.phase==SSX3_HOST_VIDEO_CLOSING){*complete=1;return 1;}
 close_request(v,&s);return 1;
}
static int close_screens(struct ssx3_ui_context *base,int *error)
{struct video_context *v=(void *)base;*error=0;ssx3_ui_context_close_screens(base);v->screen=NULL;v->rows=NULL;memset(v->lines,0,sizeof v->lines);memset(v->cached,0,sizeof v->cached);v->activate_stage=v->activate_count=0;v->activate_error=0;return 1;}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *b)
{
 struct video_context *v=(void *)base;
 static const uint32_t ids[]={0x065adea5,0x09797985,0x02bb75c5,0x0ecd9825,0x059e7b67};
 struct ssx3_ui_object *objects[5];float position[5][2],scale[5][2];
 if(!v->screen)return;
 for(unsigned i=0;i<5;i++){objects[i]=ssx3_ui_graph_find(&v->screen->graph,ids[i]);
  if(!objects[i]||!objects[i]->definition||objects[i]->definition->node_kind!=8){if(!r->native_error)r->native_error=ENODATA;ssx3_renderer_native_fail(r);return;}}
 for(unsigned i=0;i<5;i++){struct ssx3_ui_object *o=objects[i];
  memcpy(position[i],o->position,sizeof position[i]);memcpy(scale[i],o->scale,sizeof scale[i]);
  o->position[0]=241.0f+(o->position[0]-248.0f)*1.05f;o->position[1]=177.0f+(o->position[1]-203.0f)*1.35f;
  o->scale[0]*=1.05f;o->scale[1]*=1.35f;}
 ssx3_fe_ui_context_draw_screens(base,r,b);
 for(unsigned i=0;i<5;i++){memcpy(objects[i]->position,position[i],sizeof position[i]);memcpy(objects[i]->scale,scale[i],sizeof scale[i]);}
}
static int skin_notice(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 struct video_context *v=(void *)base;
 if(!object||object->screen!=v->screen||!object->definition||object->definition->node_kind!=7||
    (object->identifier!=UINT32_C(0x7fc3)&&object->identifier!=UINT32_C(0x74f))||(code!=1u&&code!=2u)){
  *error=ENOTSUP;return 0;
 }
 *error=0;return 1;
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
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate_operation=deactivate,.close_screens=close_screens,.update_input=input,.pre_screen_input=pre_input,.draw=draw,.menu_notify=skin_notice};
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
