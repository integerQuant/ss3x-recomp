#include "frontend/menus/bonus.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/input.h"
#include "frontend/ui/context_registration.h"
#include "frontend/menus/context_factory.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
struct ssx3_fe_bonus {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;
 unsigned activate_phase;
};
/* 9D050 opens the real146Bonusmat screen and queues event0 once. */
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_bonus *b=(struct ssx3_fe_bonus *)base;
 if(!b->activate_phase){
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&b->screen,base,
   ssx3_ui_name_id("146Bonusmat"),b->frontend->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;}
  b->activate_phase=1;
 }
 if(b->activate_phase==1){if(b->screen&&ssx3_ui_event_enqueue(&b->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}b->activate_phase=2;}
 return 1;
}
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{(void)base;(void)requested;(void)error;*complete=0;return 1;} /*76D70*/
static int apply(struct ssx3_ui_context *base,int active,int *error)
{(void)active;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);} /*9C3E0/1A8230*/
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;(void)error;*complete=0;return 1;} /*76D80*/
static void end(struct ssx3_ui_context *base,int argument){(void)base;(void)argument;} /*73590*/
static int parent_notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;*error=0;return 1;} /*735E0*/
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 (void)base;*error=0;if(!object){*error=EINVAL;return 0;}
 static const char *const names[3]={"1","2","3"};
 for(unsigned i=0;i<3;i++)if(object->identifier==ssx3_ui_name_id(names[i]))object->command=i;
 return 1;
}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t argument,uint32_t *answer,int *error)
{(void)base;(void)object;(void)argument;*error=0;*answer=code==8u||code==9u?0x100u:0x101u;return 1;} /*9D0F0*/
static int pair(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t *answer,int *error)
{(void)base;(void)object;(void)code;*error=0;*answer=0x101u;return 1;} /*73610*/
/*9D110 creates a retained movie child for selection, or dispatches the actual
 * delegate back virtual. A native refusal is separate from an original NULL. */
static int notify(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,int *error)
{
 *error=0;if(!object)return 1;struct ssx3_fe_bonus *b=(struct ssx3_fe_bonus *)base;
 struct ssx3_ui_context *next=NULL;enum ssx3_ui_engine_status status;
 if(code==5u){
  static const char *const paths[3]={"data\\movies\\nfsxsell.mad","data\\movies\\nflxsell.mad","data\\movies\\st3xsell.mad"};
  if(object->command>=3){*error=EINVAL;return 0;}
  if(!ssx3_fe_video_construct(&b->frontend->video_context,b->frontend,base,paths[object->command],error))return 0;
  next=ssx3_fe_video_ui(b->frontend->video_context);
  status=ssx3_ui_engine_register_modal(base->engine,next);
 }else if(code==6u){
  if(!ssx3_fe_delegate_create_back(b->frontend,base,object->command,&next,error))return 0;
  if(!next)return 1;status=ssx3_ui_engine_register_primary(base->engine,next);
 }else return 1;
 if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}
 return 1;
}
static int command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t id)
{(void)base;(void)screen;(void)id;return 0;} /*735B0*/
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=poll,.deactivate=end,.close_screens=ssx3_ui_context_close_screens_callback,
 .parent_notify=parent_notify,.update_input=ssx3_native_ui_input_fe_update,.handle_command=command,
 .draw=ssx3_fe_ui_context_draw_screens,.menu_query=query,.menu_notify=notify,.pair_query=pair,.configure_node=configure};
static int destroy(struct ssx3_ui_context_owner *allocation,struct ssx3_ui_context *base)
{
 struct ssx3_fe_bonus *b=(struct ssx3_fe_bonus *)((char *)allocation - offsetof(struct ssx3_fe_bonus,allocation));
 if(base!=&b->context.base||!b->frontend||base->engine!=b->frontend->ui_engine)return 0;
 struct ssx3_fe_bonus *local=b;int error=0;return ssx3_fe_bonus_close(&local,&error);
}
int ssx3_fe_bonus_construct(struct ssx3_fe_bonus **out,struct ssx3_native_first_state *frontend,int *error)
{
 if(!error)return 0;*error=0;
 if(!out||!frontend||out!=&frontend->bonus_context||!frontend->ui_engine||!frontend->process||
    (*out&&!(*out)->context.base.registered)){*error=EINVAL;return 0;}
 struct ssx3_fe_bonus *b=calloc(1,sizeof *b);if(!b){*error=ENOMEM;return 0;}
 b->frontend=frontend;*out=b;ssx3_fe_ui_context_construct(&b->context,frontend->ui_engine);
 b->context.base.identity=5;b->context.base.ops=&ops;
 b->context.base.allocation_owner=&b->allocation;b->context.base.destroy_allocation=destroy;return 1;
}
struct ssx3_ui_context *ssx3_fe_bonus_ui(struct ssx3_fe_bonus *b){return b?&b->context.base:NULL;}
int ssx3_fe_bonus_close(struct ssx3_fe_bonus **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot||!*slot){*error=EINVAL;return 0;}
 struct ssx3_fe_bonus *b=*slot;if(b->context.base.registered){*error=EBUSY;return 0;}
 ssx3_ui_context_close(&b->context.base);
 if(b->frontend->bonus_context==b)b->frontend->bonus_context=NULL;
 free(b);*slot=NULL;return 1;
}
