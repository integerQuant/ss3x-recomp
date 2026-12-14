#include "frontend/loading/ui.h"
#include "frontend/startup/owner.h"
#include "rendering/renderer/renderer.h"
#include "rendering/startup/graphics_owner.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
#include "rendering/display/widescreen.h"
#include <errno.h>
#include <string.h>
void ssx3_native_loading_draw_screens(struct ssx3_ui_context *context,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 float margin=0;
 if(r->graphics&&r->graphics->color_target==r->default_color_target)
  margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
 if(margin<=0){ssx3_fe_ui_context_draw_screens(context,r,banks);return;}
 if(r->camera&&r->camera->projection==0&&r->camera->vector[2]>0)margin*=r->camera->vector[2]/640.0f;
 static const uint32_t ids[]={0x25,0x0efd5af4,0x08f97494,0x08f9746e,0x76a1,0x07ac4687};
 for(struct ssx3_ui_screen *s=context->first_screen;s;s=s->next_screen){
  if(!(s->root.flags&0x40u))continue;
  struct ssx3_ui_object *moved[sizeof ids/sizeof *ids];
  float original[sizeof ids/sizeof *ids];unsigned count=0;
  for(unsigned i=0;i<sizeof ids/sizeof *ids;i++){
   struct ssx3_ui_object *o=ssx3_ui_graph_find(&s->graph,ids[i]);if(!o)continue;
   float delta=margin;
   if(o->identifier==0x07ac4687){
    if(o->position[0]!=1.0f||!o->parent||o->parent->identifier!=0x687)continue;
    delta=-1.0f;
   }
   original[count]=o->position[0];moved[count++]=o;
   o->position[0]=ssx3_native_original_add_f32(o->position[0],delta);
  }
  ssx3_ui_screen_draw(s,r,banks,0.0f,0.0f);
  for(unsigned i=0;i<count;i++)moved[i]->position[0]=original[i];
  if(ssx3_renderer_has_error(r))return;
 }
}
static void retain_cleanup(struct ssx3_native_loading_ui *o)
{
 int error=o->assets.lui.cleanup_error;
 if(!error)error=o->assets.temporary_xsh.cleanup_error;
 if(error&&!o->cleanup_error)o->cleanup_error=error;
}
int ssx3_native_loading_ui_construct(struct ssx3_native_loading_ui *o,struct ssx3_native_first_state_process *p,int *error)
{
 if(!error)return 0;*error=0;
 if(!o||o->process||!p||!p->files||!p->renderer||!p->file_priority||!p->text_globals){*error=EINVAL;return 0;}
 memset(o,0,sizeof *o);ssx3_ui_engine_construct(&o->engine);o->process=p;return 1;
}
int ssx3_native_loading_ui_load(struct ssx3_native_loading_ui *o,enum ssx3_native_loading_ui_kind kind,int *error)
{
 if(!error)return 0;*error=0;
 if(!o||!o->process||o->attempted||(kind!=SSX3_NATIVE_LOADING_GAME&&kind!=SSX3_NATIVE_LOADING_FRONTEND)){*error=EINVAL;return 0;}
 struct ssx3_native_first_state_process *p=o->process;o->attempted=1;o->kind=kind;
 /* D9950/DA5B0 invoke 1A8010 with these separate authored bases, before
  * publishing the actual process locale/font owners. */
 const char *base=kind==SSX3_NATIVE_LOADING_GAME?"data/ui/gl":"data/ui/fl";
 o->engine.text_globals=p->text_globals;
 if(!ssx3_ui_assets_load(&o->assets,&o->engine,p->renderer,p->files,base,p->file_priority)){
  int e=o->assets.texture_error.service.native_error;
  if(!e)e=o->assets.temporary_xsh.result.native_error;
  if(!e)e=o->assets.lui.result.native_error;
  if(!e)e=p->renderer->native_error;
  o->load_error=e?e:EIO;retain_cleanup(o);*error=o->load_error;return 0;
 }
 o->engine.locale=p->locale;o->engine.fonts=p->fonts;return 1;
}
int ssx3_native_loading_ui_close(struct ssx3_native_loading_ui *o,int *error)
{
 if(!error)return 0;*error=0;if(!o||!o->process){*error=EINVAL;return 0;}
 struct ssx3_native_first_state_process *p=o->process;
 retain_cleanup(o);
 if(o->engine.pending_primary){*error=EBUSY;return 0;}
 if(o->close_phase==0){
  for(;;){struct ssx3_native_file *prior=o->assets.lui.file;
   if(ssx3_ui_assets_release_lui(&o->assets,&o->engine,p->files,*p->file_priority))break;
   retain_cleanup(o);
   if(!prior||o->assets.lui.file){*error=o->assets.lui.result.native_error?o->assets.lui.result.native_error:EIO;return 0;}
  }
  o->close_phase=1;
 }
 if(o->close_phase==1){
  for(;;){struct ssx3_native_file *prior=o->assets.temporary_xsh.file;
   if(ssx3_ui_textures_close(&o->assets,p->renderer,p->files,*p->file_priority))break;
   retain_cleanup(o);
   if(!prior||o->assets.temporary_xsh.file){*error=o->assets.temporary_xsh.result.native_error?o->assets.temporary_xsh.result.native_error:
     p->renderer->native_error?p->renderer->native_error:EBUSY;return 0;}
  }
  o->close_phase=2;
 }
 if(o->close_phase==2){
  while(o->engine.first_primary_context){if(!ssx3_ui_context_retire(o->engine.first_primary_context)){*error=EBUSY;return 0;}}
  while(o->engine.first_context){if(!ssx3_ui_context_retire(o->engine.first_context)){*error=EBUSY;return 0;}}
  if(!ssx3_ui_engine_retire_pending(&o->engine)){*error=EBUSY;return 0;}
  if(!ssx3_ui_engine_close_animations(&o->engine)){*error=EBUSY;return 0;}o->close_phase=3;
 }
 int result=o->cleanup_error;memset(o,0,sizeof *o);*error=result;return !result;
}
