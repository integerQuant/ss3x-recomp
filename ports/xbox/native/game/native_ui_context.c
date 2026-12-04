#include "native_ui_context.h"
#include "native_ui_screen.h"

int ssx3_ui_context_tick_screens(struct ssx3_ui_context *context)
{
 struct ssx3_ui_screen *screen=context->first_screen;
 while(screen){
  if(ssx3_ui_screen_tick(screen)!=SSX3_UI_ACTION_OK)return 0;
  /* 1A83E0 reloads the link after the real tick and its callbacks. */
  screen=screen->next_screen;
 }
 return 1;
}

void ssx3_fe_ui_context_draw_screens(struct ssx3_ui_context *context,
                                     struct ssx3_renderer *renderer,
                                     struct ssx3_command_banks *banks)
{
 struct ssx3_ui_screen *screen=context->first_screen;
 while(screen){
  if(screen->root.flags&0x40u)
   ssx3_ui_screen_draw(screen,renderer,banks,0.0f,0.0f);
  screen=screen->next_screen;
 }
}

#include <errno.h>
/*A19E0 must call the actual context selected by1AAE60. */
int ssx3_rider_notice_hud_event(struct ssx3_ui_context *context,uint32_t event,uint32_t argument)
{
 if(!context||!context->ops)return EINVAL;
 if(!context->ops->context_event)return ENOTSUP;
 int32_t result=0;int error=0;
 if(!context->ops->context_event(context,event,argument,&result,&error))return error?error:EIO;
 return error;
}

int ssx3_ui_context_text_event(struct ssx3_ui_context *context,uint32_t event,
 const uint16_t *text,size_t units)
{
 if(!context||!context->ops)return EINVAL;
 if(!context->ops->context_text_event)return ENOTSUP;
 int32_t result=0;int error=0;
 if(!context->ops->context_text_event(context,event,text,units,&result,&error))return error?error:EIO;
 return error;
}

struct ssx3_ui_object *ssx3_ui_context_find(const struct ssx3_ui_context *context,uint32_t identifier)
{
 if(!context)return NULL;
 for(struct ssx3_ui_screen *screen=context->first_screen;screen;screen=screen->next_screen){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&screen->graph,identifier);
  if(object)return object;
 }
 return NULL;
}
