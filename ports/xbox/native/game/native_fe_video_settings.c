#include "native_fe_video_settings.h"
#include "native_fe_main_menu.h"
#include "native_first_state_owner.h"
#include "host_video_settings.h"
#include "native_ui_context_registration.h"
#include "native_ui_input.h"
#include "native_ui_text.h"
#include "native_ui_screen.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct video_context {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_fe_main_menu *parent;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_text *lines[5];
 uint64_t generation;
 unsigned selected,closing;
 unsigned activate_stage,activate_count;
 int activate_error;
 enum ssx3_host_video_phase previous_phase;
 int error;
 char cached[5][128];
};
static const struct ssx3_ui_context_ops ops;
static const uint32_t sizes[][2]={{640,480},{1280,720},{1280,960},{1600,900},{1920,1080}};
enum video_string {VIDEO_TITLE,VIDEO_KEEP,VIDEO_REVERT,VIDEO_APPLY,VIDEO_BACK,VIDEO_HELP,VIDEO_APPLYING,VIDEO_CONFIRM,VIDEO_RESOLUTION,VIDEO_ROW,VIDEO_RESTORING,VIDEO_RESTORED,VIDEO_RECOVERY,VIDEO_SAVE_ERROR,VIDEO_ERROR,VIDEO_COUNT};
static const char *const strings[VIDEO_COUNT]={"Settings - Video (window output)","Keep","Revert","Apply","Back","Confirm to change resolution","Applying...","Keep changes? %llu","%s Resolution: %ux%u","%s %s","Could not apply. Restoring previous mode...","Could not apply. Previous mode restored.","Could not restore the previous mode.","Changes kept, but could not be saved.","Could not change video settings."};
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
static int refresh(struct video_context *v,struct ssx3_host_video_snapshot *s)
{
 int e=ssx3_host_video_settings_snapshot(backend(v),s);if(e)return e;
 if(s->phase==SSX3_HOST_VIDEO_CONFIRM&&v->previous_phase!=SSX3_HOST_VIDEO_CONFIRM)v->selected=0;
 if(s->phase!=SSX3_HOST_VIDEO_CONFIRM&&v->previous_phase==SSX3_HOST_VIDEO_CONFIRM)v->selected=0;
 v->previous_phase=s->phase;
 const char *rows[5];char text[5][128];
 if(s->phase==SSX3_HOST_VIDEO_CONFIRM){
  snprintf(text[0],sizeof text[0],strings[VIDEO_CONFIRM],(unsigned long long)((s->remaining_ms+999)/1000));
  snprintf(text[1],sizeof text[1],strings[VIDEO_ROW],v->selected==0?">":" ",strings[VIDEO_KEEP]);
  snprintf(text[2],sizeof text[2],strings[VIDEO_ROW],v->selected==1?">":" ",strings[VIDEO_REVERT]);text[3][0]=text[4][0]=0;
 }else{
  snprintf(text[0],sizeof text[0],"%s",strings[VIDEO_TITLE]);
  snprintf(text[1],sizeof text[1],strings[VIDEO_RESOLUTION],v->selected==0?">":" ",s->edited.width,s->edited.height);
  snprintf(text[2],sizeof text[2],strings[VIDEO_ROW],v->selected==1?">":" ",strings[VIDEO_APPLY]);
  snprintf(text[3],sizeof text[3],strings[VIDEO_ROW],v->selected==2?">":" ",strings[VIDEO_BACK]);
  const char *status=s->recovery_error?strings[VIDEO_RECOVERY]:
   s->operation_error?(s->phase==SSX3_HOST_VIDEO_IDLE?strings[VIDEO_RESTORED]:strings[VIDEO_RESTORING]):
   s->persistence_error?strings[VIDEO_SAVE_ERROR]:v->error?strings[VIDEO_ERROR]:
   s->phase!=SSX3_HOST_VIDEO_IDLE?strings[VIDEO_APPLYING]:strings[VIDEO_HELP];
  snprintf(text[4],sizeof text[4],"%s",status);
 }
 for(unsigned i=0;i<5;i++){rows[i]=text[i];if(strcmp(v->cached[i],rows[i])){e=set_text(v->lines[i],rows[i]);if(e)return e;memcpy(v->cached[i],rows[i],strlen(rows[i])+1);}}return 0;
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
 unsigned count=s.phase==SSX3_HOST_VIDEO_CONFIRM?2:3;
 if(up)v->selected=(v->selected+count-1)%count;else if(down)v->selected=(v->selected+1)%count;
 if(!yes||v->closing)return 1;
 if(s.phase==SSX3_HOST_VIDEO_CONFIRM){e=v->selected==0?ssx3_host_video_settings_keep(backend(v),s.generation):ssx3_host_video_settings_revert(backend(v),s.generation);}
 else if(s.phase==SSX3_HOST_VIDEO_IDLE){
  if(v->selected==2)return close_request(v,&s),1;
  if(v->selected==1)e=ssx3_host_video_settings_apply(backend(v),&v->generation);
  else {unsigned i=0;for(;i<sizeof sizes/sizeof sizes[0];i++)if(s.edited.width==sizes[i][0]&&s.edited.height==sizes[i][1])break;
   i=i==sizeof sizes/sizeof sizes[0]?0:(i+1)%(sizeof sizes/sizeof sizes[0]);s.edited.width=sizes[i][0];s.edited.height=sizes[i][1];e=ssx3_host_video_settings_edit(backend(v),&s.edited);}
 }
 if(e)v->error=e;else v->error=0;return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct video_context *v=(void *)base;if(v->activate_error){*error=v->activate_error;return 0;}
 if(!v->activate_stage){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&v->screen,base,ssx3_ui_name_id("111resetopts"),v->parent->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){v->activate_error=*error=EIO;return 0;}v->activate_stage=1;}
 if(v->activate_stage==1){for(size_t i=0;i<v->screen->graph.count;i++){struct ssx3_ui_object *o=v->screen->graph.objects[i];
  if(o&&o->definition&&(o->definition->node_kind==2||o->definition->node_kind==3||o->definition->node_kind==7))o->flags=(o->flags&~UINT32_C(0x40))|0x20u;}v->activate_stage=2;}
 while(v->activate_count<5){unsigned i=v->activate_count;
  struct ssx3_ui_text *t=calloc(1,sizeof *t);if(!t){*error=ENOMEM;return 0;}
  const float pos[3]={100.0f,120.0f+35.0f*i,0};ssx3_ui_text_construct(t,v->screen,pos,ssx3_native_process_ui_text.default_vector);ssx3_ui_text_bind_node(t);
  memset(t->object.rotation,0,sizeof t->object.rotation);
  if(!ssx3_ui_screen_append_dynamic(v->screen,&t->object)){free(t);*error=EINVAL;return 0;}v->lines[i]=t;++v->activate_count;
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
{struct video_context *v=(void *)base;*error=0;ssx3_ui_context_close_screens(base);v->screen=NULL;memset(v->lines,0,sizeof v->lines);memset(v->cached,0,sizeof v->cached);v->activate_stage=v->activate_count=0;v->activate_error=0;return 1;}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *b)
{ssx3_fe_ui_context_draw_screens(base,r,b);}
int ssx3_fe_video_settings_prepare_retire(struct ssx3_ui_context *base)
{
 if(!base||base->ops!=&ops)return EINVAL;struct video_context *v=(void *)base;struct ssx3_host_video_snapshot s;
 int e=ssx3_host_video_settings_snapshot(backend(v),&s);if(e)return e;
 if(s.phase==SSX3_HOST_VIDEO_IDLE||s.phase==SSX3_HOST_VIDEO_CLOSING)return 0;
 if(s.phase!=SSX3_HOST_VIDEO_SAVING){e=ssx3_host_video_settings_revert(backend(v),s.generation);if(e)return e;}
 return EBUSY;
}
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct video_context *v=(void *)base;if(owner!=&v->allocation||base->registered||ssx3_fe_video_settings_prepare_retire(base))return 0;ssx3_ui_context_close(base);if(v->parent->video_settings_context==base)v->parent->video_settings_context=NULL;free(v);return 1;}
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
