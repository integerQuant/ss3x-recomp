#include "frontend/ui/update.h"
#include <errno.h>
#include <stdio.h>

/* 1AAD80: state entry marks the real primary context list in order. */
int ssx3_native_ui_mark_primary_for_state(struct ssx3_ui_engine *engine)
{
 if(!engine)return EINVAL;
 if(engine->pending_primary&&engine->pending_primary->input_pending)return EBUSY;
 for(struct ssx3_ui_context *c=engine->first_primary_context;c;c=c->next)
  c->state_flags=(uint16_t)((c->state_flags&0xc7ffu)|0x7a0u);
 return 0;
}

/* 1AA910/1AA8B0 inspect the live primary list in source order. */
static struct ssx3_ui_context *find_phase(struct ssx3_ui_engine *engine,unsigned phase)
{
 for(struct ssx3_ui_context *c=engine->first_primary_context;c;c=c->next)
  if(((c->state_flags>>8)&0x3fu)==phase && !(c->state_flags&0x40u))return c;
 return NULL;
}
static int start_phase(struct ssx3_ui_engine *engine,unsigned phase)
{
 struct ssx3_ui_context *c=find_phase(engine,phase);if(!c)return 0;
 c->state_flags=(uint16_t)((c->state_flags&0xc2ffu)|0x238u);return 1;
}
static int any_active(struct ssx3_ui_engine *engine)
{
 for(struct ssx3_ui_context *c=engine->first_primary_context;c;c=c->next)
  if(c->state_flags&0x20u)return 1;
 return 0;
}
/* 1AAD00 visits the parent's original contiguous chain through its real
 * null-parent terminal. Owner admission must keep that chain alive. */
static int set_parent_chain(struct ssx3_ui_context *c,int visible)
{
 /* Admit a live real terminal before changing any flags. No callbacks occur
  * between admission and the source traversal on the UI actor. */
 struct ssx3_ui_context *terminal=c;
 while(terminal->parent){terminal=terminal->next;if(!terminal)return 0;}
 for(;;){
  if(((c->state_flags>>8)&0x3fu)<=5u)
   c->state_flags=(uint16_t)((c->state_flags&~8u)|(visible?8u:0u));
  if(c==terminal)return 1;
  c=c->next;
 }
}
/* The child remains engine-owned through this actual notification. A native
 * resource wait may span updates, but the original depth/list effects execute
 * once, and neither actor may destroy the retained child or its live parent. */
static enum ssx3_native_ui_update_status finish_retirement_notification(
 struct ssx3_ui_engine *engine,struct ssx3_ui_context *context,int *error,int *revisit,int *pending)
{
 struct ssx3_ui_context *parent=context->parent;int first=0;
 if(context->retirement_notify_pending){
  int complete=0;
  if(!parent||!parent->ops||!parent->ops->parent_notify_operation){*error=EINVAL;return SSX3_NATIVE_UI_UPDATE_ACTION_ERROR;}
  int ok=parent->ops->parent_notify_operation(parent,context,0x16u,&complete,error);
  if(!ok){if(!complete)return SSX3_NATIVE_UI_UPDATE_ACTION_ERROR;first=*error?*error:EIO;}
  if(!complete){*pending=1;return SSX3_NATIVE_UI_UPDATE_OK;}
  context->retirement_notify_pending=0;
 }
 int parented=context->retirement_parented,found=context->retirement_found;
 if(context->state_flags&0x80u){
  if(!ssx3_ui_context_retire(context)){*error=ENOTSUP;return SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED;}
  if(engine->pending_primary==context)engine->pending_primary=NULL;
 }else {context->state_flags&=(uint16_t)~8u;engine->pending_primary=NULL;}
 if((!parented||found)&&!any_active(engine)&&!start_phase(engine,1))start_phase(engine,8);
 *revisit=!parented;if(first){*error=first;return SSX3_NATIVE_UI_UPDATE_ACTION_ERROR;}return SSX3_NATIVE_UI_UPDATE_OK;
}
static enum ssx3_native_ui_update_status ui_primary_failure(struct ssx3_ui_context *context,unsigned phase,int error,enum ssx3_native_ui_update_status status,int line)
{
 static unsigned reports;if(error!=EBUSY&&error!=EAGAIN&&reports++<16)fprintf(stderr,"UI_PRIMARY_FAILURE line=%d status=%d error=%d native=%d identity=%d flags=%u phase=%u first_screen=%d pending=%d input_pending=%u activation_pending=%u retirement=%u\n",line,(int)status,error,context->engine?context->engine->native_error:0,context->identity,(unsigned)context->state_flags,phase,context->first_screen!=NULL,context->engine&&context->engine->pending_primary==context,context->input_pending,context->activation_pending,context->retirement_phase);
 return status;
}
static enum ssx3_native_ui_update_status primary_step(struct ssx3_ui_engine *engine,
 struct ssx3_native_ui_input *input,int *error,int *revisit,int *opened,int *pending,
 struct ssx3_ui_context *context)
{
 while(context){
  /* 1AAF80 captures the next list link before any context callback. */
  struct ssx3_ui_context *next=context->next;
  unsigned phase=(context->state_flags>>8)&0x3fu;
  if(context->state_flags&0x20u){
   const struct ssx3_ui_context_ops *ops=context->ops;int complete=0;
   if(context->input_pending)phase=5;
   switch(phase){
   case 2:
    *opened=1;
    if(!ops||(!ops->activate&&!ops->activate_operation)){*error=ENOTSUP;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
    if(ops->activate_operation){
     if(engine->pending_primary&&engine->pending_primary!=context){*error=EBUSY;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
     context->activation_pending=1;engine->pending_primary=context;
     if(!ops->activate_operation(context,&complete,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
     if(!complete){*pending=1;return SSX3_NATIVE_UI_UPDATE_OK;}
     context->activation_pending=0;engine->pending_primary=NULL;
    }else if(!ops->activate(context,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    context->state_flags=(uint16_t)((context->state_flags&0xc4ffu)|0x400u);
    if(!ssx3_ui_context_tick_screens(context))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    if((context->state_flags&1u)&&context->parent){
     struct ssx3_ui_context *parent=context->parent;
     if(!set_parent_chain(parent,1)){*error=EINVAL;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
     if(!parent->ops||!parent->ops->parent_notify){*error=ENOTSUP;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
     if(!parent->ops->parent_notify(parent,context,0x15u,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    }
    /* Source falls through to its transition callback. */
    /* fall through */
   case 4:
    ops=context->ops;
    if(!ops||!ops->transition){*error=ENOTSUP;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
    if(!ops->transition(context,(context->state_flags>>4)&1u,&complete,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    if(complete)context->state_flags=(uint16_t)((context->state_flags&0xc3ffu)|0x300u);
    context->state_flags&=(uint16_t)~0x10u;
    if(!ssx3_ui_context_tick_screens(context))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    break;
   case 3:
    if(context->state_flags&0x10u){
     if(!ops||!ops->transition){*error=ENOTSUP;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
     if(!ops->transition(context,1,&complete,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
     context->state_flags&=(uint16_t)~0x10u;
    }
    ops=context->ops;
    if(!ops||!ops->apply_activation){*error=ENOTSUP;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
    if(!ops->apply_activation(context,0,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    context->state_flags=(uint16_t)((context->state_flags&0xc5ffu)|0x500u);
    if(!ssx3_ui_context_tick_screens(context))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    break;
   case 5:
    if(!ops||!ops->update_input){*error=ENOTSUP;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
    if(context->input_pending){
     if(engine->pending_primary!=context||!ops->resume_menu_action){*error=EINVAL;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
     if(!ops->resume_menu_action(context,&complete,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
     if(!complete){*pending=1;return SSX3_NATIVE_UI_UPDATE_OK;}
     if(context->input_controller<4){
      if(!input||!input->controllers){*error=EINVAL;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
      input->selected_index=context->input_controller;input->selected=input->controllers[context->input_controller];
      context->current_controller=context->input_controller;
      if(ops->post_screen_input&&!ops->post_screen_input(input,context,error)){context->current_controller=0xff;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
     }else if(context->input_controller!=0xff){*error=EINVAL;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
     context->current_controller=0xff;context->input_pending=0;engine->pending_primary=NULL;
    }else{
     if(!ops->update_input(input,context)){*error=engine->native_error?engine->native_error:EIO;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
     if(context->input_pending){
      if(engine->pending_primary&&engine->pending_primary!=context){*error=EBUSY;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
      engine->pending_primary=context;*pending=1;return SSX3_NATIVE_UI_UPDATE_OK;
     }
    }
    if(!ssx3_ui_context_tick_screens(context))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    break;
   case 6:
    if(!ops||!ops->poll_deactivation){*error=ENOTSUP;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
    if(!ops->poll_deactivation(context,&complete,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    if(complete)context->state_flags=(uint16_t)((context->state_flags&0xc7ffu)|0x700u);
    context->state_flags|=0x10u;
    if(!ssx3_ui_context_tick_screens(context))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    break;
   case 7:{
    /* 1AB0E6: +28, then +10, before ownership/list transitions. */
    if(!ops||(!ops->deactivate&&!ops->deactivate_operation)||!ops->close_screens){*error=ENOTSUP;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
    *revisit=1;
    if(!context->retirement_phase){
     if(ops->deactivate_operation){
      if(engine->pending_primary&&engine->pending_primary!=context){*error=EBUSY;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
      engine->pending_primary=context;context->retirement_deactivate_pending=1;
      if(!ops->deactivate_operation(context,0,&complete,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
      if(!complete){*pending=1;return SSX3_NATIVE_UI_UPDATE_OK;}
      context->retirement_deactivate_pending=0;engine->pending_primary=NULL;
     }else ops->deactivate(context,0);
     context->retirement_phase=1;
    }
    ops=context->ops;
    if(!ops||!ops->close_screens){*error=ENOTSUP;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
    if(!ops->close_screens(context,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
    context->retirement_phase=0;
    context->state_flags=(uint16_t)((context->state_flags&0xc8dfu)|0x800u);
    /* Keep the actual allocation if unlink precedes a failing callback. */
    engine->pending_primary=context;
    if(context->state_flags&0x80u)ssx3_ui_context_unlink(context);
    int parented=(context->state_flags&1u)!=0,found=0;
    if(parented){
     struct ssx3_ui_context *parent=context->parent;*revisit=0;
     if(!(context->state_flags&0x4000u))found=find_phase(engine,1)!=NULL;
     if(!found){
      context->state_flags|=0x80u;
      if(parent){
       unsigned depth=(parent->state_flags>>1)&3u;
       if(depth){--depth;parent->state_flags=(uint16_t)((parent->state_flags&~6u)|(depth<<1));}
       parent->state_flags=(uint16_t)((parent->state_flags&~0x20u)|((depth==0u)?0x20u:0u));
       if(!parent->ops||(!parent->ops->parent_notify&&!parent->ops->parent_notify_operation)){*error=ENOTSUP;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
       if(parent->ops->parent_notify_operation){
        context->retirement_notify_pending=1;
       }else if(!parent->ops->parent_notify(parent,context,0x16u,error))return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);
      }
     }else if(parent&&!set_parent_chain(parent,0)){*error=EINVAL;return ui_primary_failure(context,phase,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
    }
    context->retirement_parented=(uint8_t)parented;context->retirement_found=(uint8_t)found;
    context->retirement_next=next;
    enum ssx3_native_ui_update_status retired=finish_retirement_notification(engine,context,error,revisit,pending);
    if(retired!=SSX3_NATIVE_UI_UPDATE_OK||*pending)return retired;
    break;}
   default:break;
   }
  }
  context=next;
 }
 return SSX3_NATIVE_UI_UPDATE_OK;
}
static enum ssx3_native_ui_update_status update_primary(
 struct ssx3_ui_engine *engine,struct ssx3_native_ui_input *input,int *error,int *waiting)
{
 if(!engine||!input||!error)return SSX3_NATIVE_UI_UPDATE_INVALID;
 *error=0;*waiting=0;
 if(engine->native_error){*error=engine->native_error;return SSX3_NATIVE_UI_UPDATE_ACTION_ERROR;}
 int revisit=0,opened=0,pending=0;
 struct ssx3_ui_context *resume=engine->first_primary_context;
 if(engine->pending_primary&&(engine->pending_primary->retirement_deactivate_pending||engine->pending_primary->input_pending||engine->pending_primary->activation_pending))
  resume=engine->pending_primary;
 if(engine->pending_primary&&engine->pending_primary->retirement_notify_pending){
  struct ssx3_ui_context *child=engine->pending_primary;resume=child->retirement_next;
  enum ssx3_native_ui_update_status retired=finish_retirement_notification(engine,child,error,&revisit,&pending);
  if(retired!=SSX3_NATIVE_UI_UPDATE_OK){if(!*error)*error=EIO;engine->native_error=*error;return retired;}
  if(pending){*waiting=1;return SSX3_NATIVE_UI_UPDATE_OK;}
 }
 enum ssx3_native_ui_update_status status=primary_step(engine,input,error,&revisit,&opened,&pending,resume);
 if(status!=SSX3_NATIVE_UI_UPDATE_OK){if(!*error)*error=engine->native_error?engine->native_error:EIO;
  engine->native_error=*error;return status;}
 if(pending){*waiting=1;return SSX3_NATIVE_UI_UPDATE_OK;}
 if(revisit&&!opened){revisit=opened=0;status=primary_step(engine,input,error,&revisit,&opened,&pending,engine->first_primary_context);
  if(status!=SSX3_NATIVE_UI_UPDATE_OK){if(!*error)*error=engine->native_error?engine->native_error:EIO;
  engine->native_error=*error;return status;}}
 if(pending){*waiting=1;return SSX3_NATIVE_UI_UPDATE_OK;}
 return SSX3_NATIVE_UI_UPDATE_OK;
}

/* Exact 1AAF80/optional 1AAF80 subcall of 1AB230; no secondary
 * HUD A7170 callback is claimed by this component entry. */
enum ssx3_native_ui_update_status ssx3_native_ui_engine_update_primary(
 struct ssx3_ui_engine *engine,struct ssx3_native_ui_input *input,int *error)
{int waiting=0;return update_primary(engine,input,error,&waiting);}

enum ssx3_native_ui_update_status ssx3_native_ui_engine_update(
 struct ssx3_ui_engine *engine,struct ssx3_native_ui_input *input,int *error)
{
 int waiting=0;enum ssx3_native_ui_update_status status=update_primary(engine,input,error,&waiting);
 if(status!=SSX3_NATIVE_UI_UPDATE_OK||waiting)return status;
 struct ssx3_ui_context *context=engine->first_context;
 while(context){
  if(context->state_flags&0x20u){
   if(!context->ops||!context->ops->update_input){*error=ENOTSUP;engine->native_error=*error;return ui_primary_failure(context,99,*error,SSX3_NATIVE_UI_UPDATE_PRIMARY_UNSUPPORTED,__LINE__);}
   if(!context->ops->update_input(input,context)){*error=engine->native_error?engine->native_error:EIO;engine->native_error=*error;return ui_primary_failure(context,99,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
  }
  if(!ssx3_ui_context_tick_screens(context)){*error=engine->native_error?engine->native_error:EIO;engine->native_error=*error;return ui_primary_failure(context,99,*error,SSX3_NATIVE_UI_UPDATE_ACTION_ERROR,__LINE__);}
  context=context->next;
 }
 return SSX3_NATIVE_UI_UPDATE_OK;
}
