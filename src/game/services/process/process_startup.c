#include "services/process/process_startup.h"
#include "services/process/game_process_context.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

void ssx3_native_process_startup_construct(struct ssx3_native_process_startup *p)
{
 *p=(struct ssx3_native_process_startup){0};
 ssx3_native_process_arguments_init(&p->arguments);
 p->constructed=1;
}

int ssx3_native_process_startup_open(struct ssx3_native_process_startup *p,
 struct ssx3_native_game_process_input *input,struct ssx3_renderer_process *renderer,
 int32_t argc,const char *const *argv,const void *executable,size_t bytes)
{
 if(!p||!p->constructed||!p->process_context||p->process_context->engine!=input||
    ssx3_native_game_process_current()!=p->process_context||p->open_attempted||!input||!renderer||
    !input->replay_published||input->controls_prepared||
    input->loop.current||input->loop.next||!input->loop.callbacks||
    !ssx3_process_callbacks_is_actor(input->loop.callbacks)||
    renderer->console.callbacks!=input->loop.callbacks||!renderer->initialized||
    !renderer->renderer||!renderer->world||!executable||!bytes)
  return EINVAL;
 /* These are real process owners, retained even if a later allocation or
  * service request fails. There is no retry that repeats game startup. */
 p->open_attempted=1;p->input=input;p->renderer_process=renderer;
 if(!ssx3_native_game_process_controls_prepare(input,&p->input_result)){
  p->native_error=p->input_result.native_error?p->input_result.native_error:EIO;
  return p->native_error;
 }
 /* E1C62..68, after actual control allocation. The source initializes these
  * slots here, not in E0990 and not at an earlier sound getter. */
 p->native_error=ssx3_native_game_process_context_initialize_states(p->process_context);
 if(p->native_error)return p->native_error;
 if(!ssx3_native_process_arguments_apply(&p->arguments,argc,argv,&p->native_error))
  return p->native_error;
 p->image_result=ssx3_native_startup_images_open(&p->images,
  &renderer->renderer->renderer,executable,bytes);
 if(p->image_result!=SSX3_STARTUP_IMAGES_OK){
  p->native_error=p->image_result==SSX3_STARTUP_IMAGES_TEXTURE&&
   p->images.failure.service.native_error?p->images.failure.service.native_error:
   p->image_result==SSX3_STARTUP_IMAGES_NOMEM?ENOMEM:
   p->image_result==SSX3_STARTUP_IMAGES_FORMAT?EINVAL:EIO;
  return p->native_error;
 }
 /* E1DA1..E1DDA creates the process screen only after the five selectors
  * and the renderer's actual texture-mark snapshot have been published. */
 p->screen=malloc(sizeof *p->screen);
 if(!p->screen){p->native_error=ENOMEM;return p->native_error;}
 ssx3_native_startup_screen_init(p->screen);
 p->complete=1;return 0;
}

int ssx3_native_process_startup_close(struct ssx3_native_process_startup *p)
{
 if(!p||!p->constructed)return EINVAL;
 if(p->process_context&&p->process_context->published)return EBUSY;
 if(p->renderer_process&&p->renderer_process->renderer)return EBUSY;
 if(p->input&&(p->input->loop.current||p->input->loop.next))return EBUSY;
 /* Image backing belongs exclusively to the renderer table. Its real
  * shutdown also owns partial uploads; the process only drops borrows here. */
 memset(&p->images,0,sizeof p->images);
 free(p->screen);p->screen=NULL;
 ssx3_native_process_arguments_close(&p->arguments);
 *p=(struct ssx3_native_process_startup){0};return 0;
}
