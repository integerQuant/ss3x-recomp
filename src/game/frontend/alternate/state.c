#include "frontend/alternate/state.h"
#include "frontend/alternate/menu.h"
#include "frontend/alternate/draw.h"
#include "services/startup/startup_states.h"
#include "services/process/process_startup.h"
#include "services/process/process_callbacks.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/modes/game_state_fade.h"
#include "services/modes/game_state_fade_draw.h"
#include "rendering/renderer/owner.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include "rendering/frames/drain.h"
#include "rendering/textures/texture_table.h"
#include "rendering/scene/camera.h"
#include "scene/spatial/view_matrix_stack.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
struct alt_state {struct ssx3_native_game_state base;struct ssx3_native_startup_state_context context;
 struct ssx3_alt_frontend_menu menu;struct ssx3_native_game_state_fade fade;
 unsigned started,stopped;int stop_error;};
static struct alt_state *owner(struct ssx3_native_game_state *base)
{return (void *)((char *)base - offsetof(struct alt_state,base));}
static struct ssx3_native_game_state_result admit(struct ssx3_native_game_state *base)
{struct ssx3_native_game_state_result result={0};if(!base||!ssx3_native_actor_is_current(base->source_actor))result.native_error=EPERM;return result;}
static void load(struct ssx3_native_execution_task *task)
{
 struct ssx3_native_game_state *base=(void *)((char *)task - offsetof(struct ssx3_native_game_state,task));
 struct alt_state *s=owner(base);int error=ssx3_alt_frontend_menu_construct(&s->menu,s->context.frontend,&s->context);
 if(error)task->native_error=error;
}
static struct ssx3_native_game_state_result start(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result=admit(base);if(result.native_error)return result;
 struct alt_state *s=owner(base);struct ssx3_native_first_state_process *p=s->context.frontend;
 if(s->started)return result;int error=ssx3_renderer_texture_marks_snapshot(p->renderer);if(error){result.native_error=error;return result;}
 p->renderer->owner->world->globals.environment.fog_enabled=0;
 p->renderer->clear_color_rgb[0]=p->renderer->clear_color_rgb[1]=p->renderer->clear_color_rgb[2]=0.0f;s->started=1;return result;
}
static struct ssx3_native_game_state_result ready(struct ssx3_native_game_state *base)
{struct ssx3_native_game_state_result result=admit(base);if(!result.native_error)result.value=ssx3_native_game_state_fade_request_stop(&owner(base)->fade);return result;}
static struct ssx3_native_game_state_result update(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result=admit(base);if(result.native_error)return result;
 struct alt_state *s=owner(base);ssx3_native_game_state_fade_update(&s->fade);
 if(!s->context.frontend->game_loop->next){int error=ssx3_alt_frontend_menu_input(&s->menu);if(error){result.native_error=error;return result;}}
 ssx3_native_alt_frontend_motion_update(&s->menu.motion);return result;
}
static struct ssx3_native_game_state_result draw(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result=admit(base);if(result.native_error)return result;
 struct alt_state *s=owner(base);struct ssx3_renderer_process *rp=s->context.startup->renderer_process;
 struct ssx3_renderer_owner *renderer_owner=rp->renderer;struct ssx3_renderer *r=&renderer_owner->renderer;unsigned char frame_ready=0;
 if(!ssx3_renderer_frame_ready(renderer_owner,&frame_ready)){result.native_error=r->native_error?r->native_error:EIO;return result;}
 if(!frame_ready)return result;int error=0,opaque=0;
 if(!ssx3_native_game_state_fade_draw(&s->fade,r,&renderer_owner->commands,&rp->view,&opaque,&error)){result.native_error=error?error:EIO;return result;}
 if(!opaque){
  r->clear_color_rgb[0]=r->clear_color_rgb[1]=r->clear_color_rgb[2]=0.0f;
  ssx3_renderer_set_orthographic(r,0,0,640,480,-1,1,0,0);ssx3_renderer_view_stack_identity(r,&rp->view);
  /* 7012C's 1FED0(4,3,13) clears the whole raster selector field,
   * including the inherited bit that 6FD50 alone would retain. */
  r->current_draw_state->raster=(r->current_draw_state->raster&~UINT32_C(0x1c0000))|UINT32_C(0x100000);
  error=ssx3_alt_frontend_draw_trail(&s->menu,r,&renderer_owner->commands);
  if(!error){
   r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&UINT32_C(0x03ffffff))|UINT32_C(0x28000000);
   error=ssx3_alt_frontend_draw_menu(&s->menu,r,&renderer_owner->commands);
  }
  if(error){result.native_error=error;return result;}
 }
 ssx3_native_renderer_frame(r,&renderer_owner->commands);
 if(ssx3_renderer_has_error(r)){result.native_error=r->native_error?r->native_error:EIO;return result;}result.value=1;return result;
}
static struct ssx3_native_game_state_result stop(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result=admit(base);if(result.native_error)return result;
 struct alt_state *s=owner(base);struct ssx3_native_first_state_process *p=s->context.frontend;
 if(s->stopped){result.stopped=1;return result;}
 if(s->menu.process){int error=ssx3_alt_frontend_menu_close(&s->menu);if(error&&s->menu.process){result.native_error=error;return result;}if(error&&!s->stop_error)s->stop_error=error;}
 if(p->published_frontend||(p->published_next_frontend&&p->published_next_frontend!=base)){result.native_error=EBUSY;return result;}
 if(p->published_next_frontend==base)p->published_next_frontend=NULL;s->stopped=1;result.native_error=s->stop_error;result.stopped=1;return result;
}
static struct ssx3_native_game_state_result destroy(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result=admit(base);if(result.native_error)return result;
 struct alt_state *s=owner(base);if(!s->stopped){result=stop(base);if(!s->stopped)return result;}
 result.native_error=s->stop_error;free(s);result.consumed=1;return result;
}
static const struct ssx3_native_game_state_ops ops={.destroy=destroy,.stop=stop,.ready=ready,.start=start,.update=update,.draw=draw};
int ssx3_native_alt_frontend_is(const struct ssx3_native_game_state *base,const struct ssx3_native_first_state_process *frontend)
{return base&&base->ops==&ops&&((const struct alt_state *)(const void *)base)->context.frontend==frontend;}
int ssx3_native_alt_frontend_construct(struct ssx3_native_game_state **out,struct ssx3_native_startup_state_context *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!out||*out||!context||!context->startup||!context->frontend||!context->frontend->process_context||!context->frontend->process_context->engine||
    !context->frontend->game_loop||!context->frontend->game_loop->callbacks||
    !context->startup->renderer_process||!context->startup->renderer_process->initialized||!context->startup->renderer_process->renderer||
    !context->startup->renderer_process->view.matrices||!context->frontend->renderer||!context->frontend->renderer_owner||
    context->frontend->renderer_owner!=context->startup->renderer_process->renderer||
    context->frontend->renderer!=&context->startup->renderer_process->renderer->renderer||
    !context->frontend->renderer_owner->world||context->frontend->game_loop!=&context->frontend->process_context->engine->loop){*error=EINVAL;return 0;}
 if(!ssx3_process_callbacks_is_actor(context->frontend->game_loop->callbacks)){*error=EPERM;return 0;}
 struct alt_state *s=calloc(1,sizeof *s);if(!s){*error=ENOMEM;return 0;}
 s->context=*context;s->base.ops=&ops;s->base.task.run=load;s->base.source_actor=context->frontend->game_loop->callbacks->actor;
 ssx3_native_game_state_fade_construct(&s->fade);*out=&s->base;return 1;
}
