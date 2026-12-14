#include "frontend/ui_input.h"
#include "frontend/ui_screen.h"
#include "frontend/ui_engine.h"
#include "input/controller.h"
#include <errno.h>

/* 75BF0's source short-circuit order, registered game action IDs. */
static const uint8_t active_actions[]={
 0x72,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x7b,
 0x7d,0x7c,0x90,0x92,0x91,0x71
};

int ssx3_native_ui_input_action(struct ssx3_native_ui_input *input,uint8_t action,int *value)
{
 if(!input||!input->selected||!input->selected->actions||!input->selected->controls||!value)return 0;
 return ssx3_native_action_test(input->selected->actions,input->selected->controls,action,value);
}
int ssx3_native_ui_input_select_active(struct ssx3_native_ui_input *input,unsigned slot,int *active)
{
 if(!input||!input->controllers||!active||slot>=4)return 0;
 input->selected_index=(uint8_t)slot;input->selected=input->controllers[slot];*active=0;
 if(!input->selected)return 1;
 if(!input->selected->actions||!input->selected->controls)return 0;
 for(unsigned i=0;i<sizeof active_actions;i++){int value=0;
  if(!ssx3_native_action_test(input->selected->actions,input->selected->controls,active_actions[i],&value))return 0;
  if(value){*active=1;break;}}
 return 1;
}
int ssx3_native_ui_input_navigation(struct ssx3_native_ui_input *input,int8_t slot,int *value)
{
 uint8_t action=(slot>=0&&slot<8)?(uint8_t)(0x72u+(unsigned)slot):0;
 return ssx3_native_ui_input_action(input,action,value);
}

int ssx3_native_ui_input_fe_update(struct ssx3_native_ui_input *input,
                                   struct ssx3_ui_context *context)
{
 if(!input||!context)return 0;
 uint8_t mask=context->controller_mask;
 for(uint8_t slot=0;slot<4;slot++){
  context->current_controller=slot;
  input->selected_index=slot;
  input->selected=input->controllers[slot];
  struct ssx3_native_ui_controller *selected=input->selected;
  if(selected&&ssx3_native_controller_has_handle(selected->device)&&selected->actions&&selected->controls){
   int active=input->override_active!=0;
   if(!active){
    for(unsigned i=0;i<sizeof active_actions;i++){
     int value=0;
     if(!ssx3_native_action_test(selected->actions,selected->controls,active_actions[i],&value)){
      if(!context->engine->native_error)context->engine->native_error=EIO;
      context->current_controller=0xff;return 0;
     }
     if(value){active=1;break;}
    }
    active=active&&(mask&1u);
   }
   if(active){
    int consumed=0,error=0;
    if(context->ops&&context->ops->pre_screen_input&&
       !context->ops->pre_screen_input(input,context,&consumed,&error)){
     if(!context->engine->native_error)context->engine->native_error=error?error:EIO;
     context->current_controller=0xff;return 0;
    }
    for(struct ssx3_ui_screen *screen=consumed?NULL:context->first_screen;screen;screen=screen->next_screen){
     if(!screen->input_enabled)continue;
     if(!ssx3_ui_screen_handle_input(screen,input,&consumed,&error)){
      if(!context->engine->native_error)context->engine->native_error=error?error:EIO;
      context->current_controller=0xff;return 0;
     }
     if(consumed)break;
    }
    if(context->input_pending){context->input_controller=slot;context->current_controller=0xff;return 1;}
    if(context->ops&&context->ops->post_screen_input&&
       !context->ops->post_screen_input(input,context,&error)){
     if(!context->engine->native_error)context->engine->native_error=error?error:EIO;
     context->current_controller=0xff;return 0;
    }
    break; /* 1A82F6 returns after the first admitted active controller. */
   }
  }
  mask=(uint8_t)((mask>>1)|(mask&0x80u));
 }
 context->current_controller=0xff;
 return 1;
}
