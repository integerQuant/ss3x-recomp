#include "platform/common/install.h"
#include "frontend/alternate/state.h"
#include "services/process/game_process_context.h"
#include "services/startup/startup_states.h"
#include "services/game/game_start_services.h"
#include "services/process/process_startup.h"
#include "frontend/startup/owner.h"
#include "rendering/frames/drain.h"
#include "rendering/frames/frame.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/actor.h"
#include "rendering/frames/source.h"
#include "services/game/game_services.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>

struct loading_state {
 struct ssx3_native_game_state base;
 struct ssx3_native_startup_state_context *context;
 /* D7B00's saved successor is borrowed after loop.next publication. The
  * destructor must not consume a second state owned by the actual loop. */
 struct ssx3_native_game_state *queued;
 unsigned char fade_out;
};
static const struct ssx3_native_game_state_ops prestart_ops,successor_ops;
static struct loading_state *concrete(struct ssx3_native_game_state *base)
{return (struct loading_state *)base;}
static struct ssx3_native_game_state_result admit(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result={0};
 if(!ssx3_native_actor_is_current(base->source_actor))result.native_error=EPERM;
 return result;
}
/* Source6EDD0/6EDE0 are actual RET bodies. D7AD0 is the actual empty
 * PreStart worker; it performs no substitute completion or startup work. */
static struct ssx3_native_game_state_result no_operation(struct ssx3_native_game_state *base)
{return admit(base);}
static struct ssx3_native_game_state_result stop_no_operation(struct ssx3_native_game_state *base)
{struct ssx3_native_game_state_result r=admit(base);if(!r.native_error)r.stopped=1;return r;}
static void prestart_load(struct ssx3_native_execution_task *task)
{(void)task;}
static struct ssx3_native_game_state_result destroy(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result=admit(base);
 if(result.native_error)return result;
 free(concrete(base));result.consumed=1;return result;
}
static struct ssx3_native_game_state_result prestart_ready(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result=admit(base);
 if(!result.native_error)result.value=1;return result;
}
static void successor_load(struct ssx3_native_execution_task *task)
{
 struct loading_state *state=(void *)((char *)task-
  offsetof(struct loading_state,base)-offsetof(struct ssx3_native_game_state,task));
 int error=0;
 if(!ssx3_native_game_start_services_load(state->context->services,task,&error))
  task->native_error=error?error:EIO;
}
static struct ssx3_native_game_state_result prestart_update(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result=admit(base);
 if(result.native_error)return result;
 struct loading_state *state=concrete(base);
 struct ssx3_native_startup_state_context *context=state->context;
 struct ssx3_native_startup_screen *screen=context->startup->screen;
 ssx3_native_startup_screen_advance(screen);
 ssx3_native_startup_screen_fade_in(screen);
 struct ssx3_native_game_loop *loop=&context->startup->input->loop;
 if(!loop->next){
  struct loading_state *next=calloc(1,sizeof *next);
  if(next){next->context=context;next->base.ops=&successor_ops;
   next->base.task.run=successor_load;next->base.source_actor=base->source_actor;}
  /* Original allocation failure publishes NULL and a later update retries. */
  state->queued=next?&next->base:NULL;loop->next=state->queued;
 }
 return result;
}
static struct ssx3_native_game_state_result successor_update(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result=admit(base);
 if(result.native_error)return result;
 struct loading_state *state=concrete(base);
 struct ssx3_native_startup_state_context *context=state->context;
 struct ssx3_native_startup_screen *screen=context->startup->screen;
 ssx3_native_startup_screen_advance(screen);
 if(state->fade_out)ssx3_native_startup_screen_fade_out(screen);
 else ssx3_native_startup_screen_fade_in(screen);
 if(!context->startup->input->loop.next&&
    !ssx3_native_startup_frontend_publish(context,&result.native_error)&&!result.native_error)
  result.native_error=EIO;
 return result;
}
/* E1A40: the actual process flag selects the concrete frontend owner. */
int ssx3_native_startup_frontend_publish(struct ssx3_native_startup_state_context *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!context->startup||!context->startup->input||!context->frontend){*error=EINVAL;return 0;}
 if(context->startup->arguments.real_frontend)
  return ssx3_native_first_state_publish(context->frontend,1,error);
 struct ssx3_native_first_state_process *p=context->frontend;
 if(!p->process_context||ssx3_native_game_process_current()!=p->process_context||
    !p->process_context->state_slots_initialized||!p->startup_flag||p->published_frontend||
    p->constructing_frontend||p->published_next_frontend||p->game_loop!=&context->startup->input->loop||
    p->game_loop->next){*error=EINVAL;return 0;}
 *p->startup_flag=0;
 struct ssx3_native_game_state *next=NULL;
 if(!ssx3_native_alt_frontend_construct(&next,context,error)){if(!*error)*error=EIO;return 0;}
 p->published_next_frontend=next;p->game_loop->next=next;return 1;
}
static struct ssx3_native_game_state_result successor_ready(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result=admit(base);
 if(result.native_error)return result;
 struct loading_state *state=concrete(base);state->fade_out=1;
 result.value=ssx3_native_float_equal(state->context->startup->screen->opacity,0.0f);
 return result;
}
/* D7BB0/D7CB0 use1BD160, then store the RGB words, draw D7730 and
 * invoke1C5AE0 exactly once. A healthy busy bank declines this draw. */
struct ssx3_native_game_state_result ssx3_native_startup_state_draw(struct ssx3_native_startup_state_context *context)
{
 struct ssx3_native_game_state_result result={0};
 if(!context||!context->startup){result.native_error=EINVAL;return result;}
 struct ssx3_native_process_startup *startup=context->startup;
 struct ssx3_renderer_process *process=startup->renderer_process;
 struct ssx3_renderer_owner *owner=process->renderer;
 struct ssx3_renderer *renderer=&owner->renderer;
 unsigned char ready=0;
 if(!ssx3_renderer_frame_ready(owner,&ready)){
  result.native_error=renderer->native_error?renderer->native_error:EIO;return result;
 }
 if(!ready)return result;
 renderer->clear_color_rgb[0]=0.0f;renderer->clear_color_rgb[1]=0.0f;
 renderer->clear_color_rgb[2]=0.0f;
 if(!ssx3_native_startup_screen_draw(startup->screen,renderer,&owner->commands,
    &process->view,&startup->images)){
  result.native_error=renderer->native_error?renderer->native_error:EIO;return result;
 }
 ssx3_native_renderer_frame(renderer,&owner->commands);
 if(ssx3_renderer_has_error(renderer)){
  result.native_error=renderer->native_error?renderer->native_error:EIO;return result;
 }
 result.value=1;return result;
}
static struct ssx3_native_game_state_result draw(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result r=admit(base);if(r.native_error)return r;
 return ssx3_native_startup_state_draw(concrete(base)->context);
}
static const struct ssx3_native_game_state_ops prestart_ops={
 .destroy=destroy,.stop=stop_no_operation,.ready=prestart_ready,
 .start=no_operation,.update=prestart_update,.draw=draw};
static const struct ssx3_native_game_state_ops successor_ops={
 .destroy=destroy,.stop=stop_no_operation,.ready=successor_ready,
 .start=no_operation,.update=successor_update,.draw=draw};
int ssx3_native_prestart_construct(struct ssx3_native_game_state **out,
 struct ssx3_native_startup_state_context *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!out||*out||!context||!context->startup||!context->frontend||!context->services){*error=EINVAL;return 0;}
 struct ssx3_native_process_startup *startup=context->startup;
 if(!startup->complete||!startup->screen||!startup->input||!startup->renderer_process||
    !startup->renderer_process->initialized||
    context->frontend->game_loop!=&startup->input->loop||
    !startup->input->loop.callbacks||
    !ssx3_process_callbacks_is_actor(startup->input->loop.callbacks)){*error=EINVAL;return 0;}
 if(!ssx3_renderer_bind_source_execution(&startup->renderer_process->renderer->renderer,
    &startup->input->loop.execution)){*error=EINVAL;return 0;}
 *error=ssx3_game_services_bind_execution(context->frontend->services,&startup->input->loop.execution);
 if(*error)return 0;
 struct loading_state *state=calloc(1,sizeof *state);
 if(!state){*error=ENOMEM;return 0;}
 state->context=context;state->base.ops=&prestart_ops;state->base.task.run=prestart_load;
 state->base.source_actor=startup->input->loop.callbacks->actor;
 startup->screen->image_mode=ssx3_host_install_current()?ssx3_host_install_current()->language:0;*out=&state->base;return 1;
}
