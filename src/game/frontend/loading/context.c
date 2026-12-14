#include "frontend/loading/context.h"
#include "frontend/loading/ui.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/first_state_context.h"
#include "services/process/game_loop.h"
#include "services/game/game_services.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct loading_context {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_native_loading_ui *owner;
 struct ssx3_ui_screen *screen;
 unsigned activated;
 enum ssx3_native_loading_context_kind kind;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{
 struct loading_context *c=(void *)base;
 if(!c||owner!=&c->allocation||base->registered)return 0;
 ssx3_ui_context_close(base);free(c);return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct loading_context *c=(void *)base;*error=0;
 if(!c->activated){
  const char *name=c->kind==SSX3_LOADING_FE_IN_LODGE?"117loadinlodge":
   c->kind==SSX3_LOADING_GAME_OUT_LODGE?"118loadoutlodge":"110ctrl_load";
  enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&c->screen,base,
   ssx3_ui_name_id(name),c->owner->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}
  c->activated=1;
 }
 if(c->activated==1){if(ssx3_ui_event_enqueue(&c->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}c->activated=2;}
 if(c->activated==2&&c->kind==SSX3_LOADING_GAME_CONTROLS){
  int rumble;int32_t scheme;if(!ssx3_game_services_controller_options_get(c->owner->process->services,0,&rumble,&scheme,error))return 0;
  static const char *const names[]={"CtrlXBOX_default","default text","CtrlXBOX_pro","pro text"};
  for(unsigned i=0;i<4;i++){struct ssx3_ui_object *v=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(names[i]));
   if(v)ssx3_ui_object_set_visible(v,i<2?scheme==0:scheme!=0);}
 }
 c->activated=3;return 1;
}
/* D7080/D6C80/D6D60 are virtual +18. Each reports false and updates
 * the actual percentage label when its authored screen contains it. */
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{
 (void)requested;struct loading_context *c=(void *)base;*complete=0;*error=0;
 struct ssx3_ui_object *v=c->screen?ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id("%")):NULL;
 if(!v)return 1;
 if(!v->definition||v->definition->node_kind!=7||!c->owner->process->game_loop||!c->owner->process->text_globals){*error=EINVAL;return 0;}
 float progress=atomic_load_explicit(&c->owner->process->game_loop->transition.value,memory_order_relaxed);
 int32_t value=ssx3_float_to_game_int(progress);char text[32];int n=snprintf(text,sizeof text,"%3d%%",value);
 if(n<0||(size_t)n>=sizeof text){*error=EOVERFLOW;return 0;}
 uint16_t wide[32];for(int i=0;i<=n;i++)wide[i]=(unsigned char)text[i];
 ((struct ssx3_ui_text *)v)->text_key=0;return ssx3_ui_text_set_wide((void *)v,wide,(size_t)n,&c->owner->process->text_globals->separator,error);
}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{(void)active;*error=0;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *base,int arg){(void)base;(void)arg;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{*error=0;ssx3_ui_context_close_screens(base);((struct loading_context *)base)->screen=NULL;return 1;}
static int parent(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;*error=0;return 1;}
static int command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t value)
{(void)base;(void)screen;(void)value;return 0;}
/*292DC0 inherits7A280's empty notice and73600/10/20's101 queries. */
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{(void)base;(void)v;(void)code;*error=0;return 1;}
static int menu_query(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)base;(void)v;(void)code;(void)index;*answer=0x101;*error=0;return 1;}
static int pair_query(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{return menu_query(base,v,code,0,answer,error);}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,
 .update_input=ssx3_native_ui_input_fe_update,.draw=ssx3_native_loading_draw_screens,.handle_command=command,
 .menu_notify=notice,.menu_query=menu_query,.pair_query=pair_query,.selector_query=pair_query};
int ssx3_native_loading_context_construct(struct ssx3_native_loading_ui *ui,enum ssx3_native_loading_context_kind kind,struct ssx3_ui_context **out,int *error)
{
 if(!error)return 0;*error=0;
 if(!ui||!ui->process||!ui->engine.lui_bytes||!ui->process->ui_object_initial||!ui->process->game_loop||!out||*out||
  kind<SSX3_LOADING_FE_IN_LODGE||kind>SSX3_LOADING_GAME_CONTROLS||
  ((kind==SSX3_LOADING_FE_IN_LODGE)!=(ui->kind==SSX3_NATIVE_LOADING_FRONTEND))){*error=EINVAL;return 0;}
 struct loading_context *c=calloc(1,sizeof *c);if(!c){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&c->context,&ui->engine);c->owner=ui;c->kind=kind;c->context.base.ops=&ops;
 c->context.base.allocation_owner=&c->allocation;c->context.base.destroy_allocation=destroy;*out=&c->context.base;return 1;
}
