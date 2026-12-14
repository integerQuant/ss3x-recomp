#include "frontend/loading/pre_game.h"
#include "frontend/loading/game.h"
#include "services/startup/startup_states.h"
#include "services/process/process_startup.h"
#include "frontend/startup/owner.h"
#include "services/game/game_configuration.h"
#include "services/game/game_services.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
struct pre_game {
 struct ssx3_native_game_state base;
 struct ssx3_native_startup_state_context context;
 unsigned char fade_out;
};
static struct pre_game *owner(struct ssx3_native_game_state *b){return (void *)((char *)b- offsetof(struct pre_game,base));}
static struct ssx3_native_game_state_result admit(struct ssx3_native_game_state *b)
{struct ssx3_native_game_state_result r={0};if(!b||!ssx3_native_actor_is_current(b->source_actor))r.native_error=EPERM;return r;}
/* D6B50 is the real no-effect task. */
static void task(struct ssx3_native_execution_task *t){(void)t;}
static struct ssx3_native_game_state_result noop(struct ssx3_native_game_state *b){return admit(b);}
static struct ssx3_native_game_state_result stop_noop(struct ssx3_native_game_state *b)
{struct ssx3_native_game_state_result r=admit(b);if(!r.native_error)r.stopped=1;return r;}
static struct ssx3_native_game_state_result destroy(struct ssx3_native_game_state *b)
{
 struct ssx3_native_game_state_result r=admit(b);if(r.native_error)return r;
 struct ssx3_native_execution_manager *m=owner(b)->context.frontend->game_loop->execution;
 if(m&&ssx3_native_execution_manager_pending(m)==&b->task){r.native_error=EBUSY;return r;}
 free(owner(b));r.consumed=1;return r;
}
static struct ssx3_native_game_state_result ready(struct ssx3_native_game_state *b)
{struct ssx3_native_game_state_result r=admit(b);if(r.native_error)return r;struct pre_game *s=owner(b);s->fade_out=1;r.value=ssx3_native_float_equal(s->context.startup->screen->opacity,0.0f);return r;}
static struct ssx3_native_game_state_result update(struct ssx3_native_game_state *b)
{
 struct ssx3_native_game_state_result r=admit(b);if(r.native_error)return r;
 struct pre_game *s=owner(b);struct ssx3_native_startup_screen *screen=s->context.startup->screen;
 ssx3_native_startup_screen_advance(screen);if(s->fade_out)ssx3_native_startup_screen_fade_out(screen);else ssx3_native_startup_screen_fade_in(screen);
 struct ssx3_native_game_loop *loop=s->context.frontend->game_loop;
 if(!loop->next){struct ssx3_native_game_state *next=NULL;int error=0;
  if(!ssx3_native_loading_game_construct(&next,&s->context,&error)){
   /* Source's NULL allocation publishes NULL and retries on a later tick. */
   if(error!=ENOMEM)r.native_error=error?error:EIO;
  }else loop->next=next;
 }
 return r;
}
static struct ssx3_native_game_state_result draw(struct ssx3_native_game_state *b)
{struct ssx3_native_game_state_result r=admit(b);if(r.native_error)return r;return ssx3_native_startup_state_draw(&owner(b)->context);}
static const struct ssx3_native_game_state_ops ops={.destroy=destroy,.stop=stop_noop,.ready=ready,.start=noop,.update=update,.draw=draw};
int ssx3_native_loading_pre_game_construct(struct ssx3_native_game_state **out,struct ssx3_native_startup_state_context *context,int *error)
{
 if(!error)return 0;*error=0;
 if(!out||*out||!context||!context->startup||!context->startup->screen||!context->startup->input||!context->startup->input->loop.callbacks||
    !ssx3_process_callbacks_is_actor(context->startup->input->loop.callbacks)||
    !context->frontend||context->frontend->game_loop!=&context->startup->input->loop||!context->frontend->services){*error=EINVAL;return 0;}
 struct pre_game *s=calloc(1,sizeof *s);if(!s){*error=ENOMEM;return 0;}
 s->base.ops=&ops;s->base.task.run=task;s->base.source_actor=context->startup->input->loop.callbacks->actor;s->context=*context;
 struct ssx3_game_configuration *config=NULL;
 if(!ssx3_game_services_configuration(context->frontend->services,&config,error)){free(s);return 0;}
 context->startup->screen->image_mode=(config->current.flags>>22)&7u;*out=&s->base;return 1;
}
