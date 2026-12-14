#include "frontend/ui/input.h"
#include "frontend/ui/first_state_context.h"
/* FE vtable +3C is 735B0: it returns a false byte and has no other effect. */
static int handle_command(struct ssx3_ui_context *context,struct ssx3_ui_screen *screen,uint32_t command)
{(void)context;(void)screen;(void)command;return 0;}
/* 73590 and 735E0 are the FE context's actual immediate-return virtuals. */
static void end(struct ssx3_ui_context *base,int argument){(void)base;(void)argument;}
static int notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;*error=0;return 1;}
static const struct ssx3_ui_context_ops fe_ops= {.deactivate=end,.close_screens=ssx3_ui_context_close_screens_callback,.parent_notify=notify,.update_input=ssx3_native_ui_input_fe_update,.handle_command=handle_command,.draw=ssx3_fe_ui_context_draw_screens};
void ssx3_fe_ui_context_construct(struct ssx3_fe_ui_context *context,struct ssx3_ui_engine *engine)
{context->base.next=context->base.previous=context->base.parent=NULL;context->base.first_screen=context->base.last_screen=NULL;context->base.registered=0;context->base.primary_registered=0;context->base.ops=&fe_ops;context->base.engine=engine;context->base.identity=0;context->base.state_flags=0x218;context->base.retirement_phase=0;context->base.retirement_deactivate_pending=context->base.activation_pending=0;context->base.input_pending=0;context->base.input_controller=0xff;context->base.retirement_notify_pending=context->base.retirement_parented=context->base.retirement_found=0;context->base.retirement_next=context->base.retiring_next=NULL;context->base.retirement_owned=context->base.retirement_executing=0;context->base.current_controller=0xff;context->base.controller_mask=0x0f;context->base.pause_allowed_49=0;context->base.equipment_category=-1;}
/* 202CD0/202D10, preserving signed input-byte promotion and 32-bit wrap. */
uint32_t ssx3_ui_name_id(const char *name)
{
 uint32_t h=0;
 while(*name){int32_t c=(unsigned char)*name++;if(c>=128)c-=256;h=(h<<4)+(uint32_t)c;
  uint32_t upper=h&UINT32_C(0xf0000000);if(upper)h^=upper^(upper>>23);}
 return h;
}
enum ssx3_ui_engine_status ssx3_fe_ui_context_open_snow(struct ssx3_fe_ui_context *context,
 struct ssx3_ui_screen **partial,const float initial[3])
{
 enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(context->base.engine,partial,&context->base,
  ssx3_ui_name_id("snowanim"),initial);
 if(status!=SSX3_UI_ENGINE_OK)return status;
 if(ssx3_ui_event_enqueue(&(*partial)->events,0,0)!=SSX3_UI_ACTION_OK)return SSX3_UI_ENGINE_NOMEM;
 return SSX3_UI_ENGINE_OK;
}

enum ssx3_ui_engine_status ssx3_fe_ui_context_start(struct ssx3_fe_ui_context *c,
 const float initial[3])
{
 if(!c||!c->base.engine||!initial||c->base.retirement_owned||c->base.retirement_executing)return SSX3_UI_ENGINE_INVALID;
 struct ssx3_ui_screen *screen=NULL;
 enum ssx3_ui_engine_status status=ssx3_fe_ui_context_open_snow(c,&screen,initial);
 if(status!=SSX3_UI_ENGINE_OK)return status;
 c->base.state_flags|=0x60u;
 screen=NULL;status=ssx3_fe_ui_context_open_snow(c,&screen,initial);
 if(status!=SSX3_UI_ENGINE_OK)return status;
 struct ssx3_ui_engine *e=c->base.engine;c->base.previous=e->last_context;
 if(e->last_context)e->last_context->next=&c->base;else e->first_context=&c->base;
 e->last_context=&c->base;c->base.registered=1;return SSX3_UI_ENGINE_OK;
}
