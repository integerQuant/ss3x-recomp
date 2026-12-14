#include "frontend/menus/bonus.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/input.h"
#include "frontend/ui/screen.h"
#include "audio/movie/owner.h"
#include "audio/sequence/frontend_sequence.h"
#include "audio/process/sound_process.h"
#include "rendering/startup/process.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/renderer.h"
#include "services/process/process_startup.h"
#include "services/process/game_process_context.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_fe_video {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_first_state *frontend;
 struct ssx3_native_movie *movie;
 char path[256];
 unsigned activate_phase,finish_phase;
 int retirement_error;
 unsigned skip_allowed,updated,drawn,skip_requested;
};
static int music(struct ssx3_fe_video *v,int pause,int *error)
{
 struct ssx3_native_game_audio *a=v->frontend->process->audio;
 if(!a||!a->owner){*error=ENODEV;return 0;}
 struct ssx3_sound_sequence *sequence=a->owner->music.current_sequence;
 return !sequence||ssx3_frontend_sequence_pause(sequence,(uint8_t)pause,error);
}
/* 965B0 -> 93FD0 allocates, pauses music, opens the retained source, then
 * starts playback. The common native controller performs the real open. */
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_video *v=(struct ssx3_fe_video *)base;
 struct ssx3_native_first_state_process *p=v->frontend->process;
 struct ssx3_native_sound_context *sound=p->audio?p->audio->owner:NULL;
 if(!sound||!sound->process||!sound->process->scheduler||!p->renderer||!p->files){*error=ENODEV;return 0;}
 if(!v->activate_phase){
  *error=ssx3_native_movie_allocate(&v->movie,sound->process->scheduler,p->files,p->renderer);
  if(*error)return 0;v->activate_phase=1;
 }
 if(v->activate_phase==1){if(!music(v,1,error))return 0;v->activate_phase=2;}
 if(v->activate_phase==2){
  *error=ssx3_native_movie_open(v->movie,sound->process->scheduler,sound->process->device.stream_registry,
   p->files,p->renderer,v->path,NULL,0,32);
  if(*error)return 0;v->drawn=v->updated=0;v->activate_phase=3;
 }
 return 1;
}
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;(void)error;*complete=1;return 1;} /*96560*/
static int apply(struct ssx3_ui_context *base,int active,int *error)
{(void)active;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;(void)error;*complete=1;return 1;} /*96570*/
static void end(struct ssx3_ui_context *base,int argument){(void)base;(void)argument;} /*73590*/
static int parent_notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;*error=0;return 1;} /*735E0*/
static int close_movie(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_video *v=(struct ssx3_fe_video *)base;
 *error=0;
 if(v->movie){int native=0,consumed=ssx3_native_movie_close(&v->movie,&native);
  if(native&&(consumed||(native!=EAGAIN&&native!=EBUSY))&&!v->retirement_error)v->retirement_error=native;
  if(!consumed){*error=native?native:EBUSY;return 0;}
 }
 /* An already-consumed child must not be replayed or lose its late error.
  * The root/allocation owner can still retire this context after UI stop. */
 *error=v->retirement_error;return !*error;
}
/* 965F0 is the pre-screen input virtual, not a native error result. Preserve
 * its successful false decline when neither original button is active. */
static int pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *consumed,int *error)
{
 struct ssx3_fe_video *v=(struct ssx3_fe_video *)base;*consumed=0;*error=0;
 if(!v->skip_allowed)return 1;
 int pressed=0;
 if(!ssx3_native_ui_input_action(input,0x7a,&pressed)){*error=EIO;return 0;}
 if(!pressed&&!ssx3_native_ui_input_action(input,0x7b,&pressed)){*error=EIO;return 0;}
 if(pressed)return ssx3_fe_video_request_skip(v,consumed);return 1;
}
/* 986A0 updates before input; 96630 resumes music and requests the actual
 * primary-list retirement. No end or skip is synthesized. */
static int update(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_video *v=(struct ssx3_fe_video *)base;int error=0;
 if(v->movie){
  v->updated=1;int completed=0;error=ssx3_native_movie_update(v->movie,&completed);if(error)goto failed;
  if((v->skip_requested&&v->drawn)||completed){
   if(!v->finish_phase){if(!music(v,0,&error))goto failed;v->skip_requested=0;v->finish_phase=1;}
   if(v->finish_phase==1){
    if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto failed;}
    v->finish_phase=2;
   }
  }
 }
 return ssx3_native_ui_input_fe_update(input,base);
failed:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
/* 93F50 establishes draw admission before drawing the real movie, then
 * traverses any genuine screen children. */
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{
 struct ssx3_fe_video *v=(struct ssx3_fe_video *)base;
 if(v->movie){
  struct ssx3_native_first_state_process *p=v->frontend->process;
  struct ssx3_renderer_process *render=p->process_context&&p->process_context->startup?p->process_context->startup->renderer_process:NULL;
  int error=0;v->drawn=1;
  if(!render||render->renderer!=renderer->owner)error=EINVAL;
  else error=ssx3_native_movie_draw(v->movie,banks,&render->view,0);
  if(error){if(!base->engine->native_error)base->engine->native_error=error;ssx3_renderer_native_fail(renderer);return;}
 }
 ssx3_fe_ui_context_draw_screens(base,renderer,banks);
}
static int command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t id)
{(void)base;(void)screen;(void)id;return 0;} /*735B0*/
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=poll,.deactivate=end,.close_screens=close_movie,.parent_notify=parent_notify,
 .update_input=update,.handle_command=command,.draw=draw,.pre_screen_input=pre_input};
static int destroy(struct ssx3_ui_context_owner *allocation,struct ssx3_ui_context *base)
{
 struct ssx3_fe_video *v=(struct ssx3_fe_video *)((char *)allocation - offsetof(struct ssx3_fe_video,allocation));
 if(base!=&v->context.base||!v->frontend||base->engine!=v->frontend->ui_engine)return 0;
 struct ssx3_ui_engine *engine=base->engine;
 struct ssx3_fe_video *local=v;int error=0,consumed=ssx3_fe_video_close(&local,&error);
 if(error&&!engine->native_error)engine->native_error=error;
 return consumed;
}
int ssx3_fe_video_construct(struct ssx3_fe_video **out,struct ssx3_native_first_state *frontend,
 struct ssx3_ui_context *parent,const char *path,int *error)
{
 if(!error)return 0;*error=0;
 if(!out||!frontend||out!=&frontend->video_context||!parent||parent->engine!=frontend->ui_engine||!path||
    (*out&&!(*out)->context.base.registered)){*error=EINVAL;return 0;}
 size_t n=strlen(path);if(n>=256){*error=ENAMETOOLONG;return 0;}
 struct ssx3_fe_video *v=calloc(1,sizeof *v);if(!v){*error=ENOMEM;return 0;}
 v->frontend=frontend;*out=v;ssx3_fe_ui_context_construct(&v->context,frontend->ui_engine);
 v->context.base.parent=parent;v->context.base.identity=6;v->context.base.equipment_category=parent->equipment_category;
 v->context.base.ops=&ops;v->context.base.allocation_owner=&v->allocation;v->context.base.destroy_allocation=destroy;
 v->skip_allowed=1;memcpy(v->path,path,n+1);return 1;
}
int ssx3_fe_video_request_skip(struct ssx3_fe_video *v,int *consumed)
{if(!v||!consumed)return 0;*consumed=0;if(v->skip_allowed){v->skip_requested=1;*consumed=1;}return 1;}
struct ssx3_ui_context *ssx3_fe_video_ui(struct ssx3_fe_video *v){return v?&v->context.base:NULL;}
int ssx3_fe_video_close(struct ssx3_fe_video **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot||!*slot){*error=EINVAL;return 0;}
 struct ssx3_fe_video *v=*slot;
 if(v->context.base.registered){*error=EBUSY;return 0;}
 if(v->movie){int native=0,consumed=ssx3_native_movie_close(&v->movie,&native);
  if(native&&(consumed||(native!=EAGAIN&&native!=EBUSY))&&!v->retirement_error)v->retirement_error=native;
  if(!consumed||v->movie){*error=native?native:EBUSY;return 0;}
 }
 *error=v->retirement_error;
 /*96580 destroys the movie then1A8550 destroys real screen/list backing. */
 ssx3_ui_context_close(&v->context.base);
 if(v->frontend->video_context==v)v->frontend->video_context=NULL;
 free(v);*slot=NULL;return 1;
}
