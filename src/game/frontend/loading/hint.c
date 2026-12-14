#include "frontend/loading/hint.h"
#include "frontend/loading/ui.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/first_state_context.h"
#include "services/process/game_loop.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/text.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/input.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
struct loading_hint {struct ssx3_fe_ui_context context;struct ssx3_ui_context_owner allocation;
 struct ssx3_native_loading_ui *owner;struct ssx3_ui_screen *screen;uint8_t *cursor;const int32_t *image;
 unsigned phase,number;};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct loading_hint *c=(void *)base;if(!c||owner!=&c->allocation||base->registered)return 0;ssx3_ui_context_close(base);free(c);return 1;}
static int label(struct loading_hint *c,const char *node,const char *prefix,int *error)
{struct ssx3_ui_object *v=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id(node));if(!v)return 1;
 if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}char key[40];int n=snprintf(key,sizeof key,"%s%u",prefix,c->number);
 if(n<0||(size_t)n>=sizeof key){*error=EOVERFLOW;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(key);v->flags&=~UINT32_C(4);return 1;}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct loading_hint *c=(void *)base;*error=0;
 if(c->phase==0){enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&c->screen,base,
  ssx3_ui_name_id("101QPMPHints"),c->owner->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;return 0;}c->phase=1;}
 if(c->phase==1){if(ssx3_ui_event_enqueue(&c->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}c->phase=2;}
 if(c->phase==2){unsigned value=*c->cursor;if(value>=15){*error=EINVAL;return 0;}
  c->number=value+1;if(c->number==12){++value;c->number=value+1;}*c->cursor=(uint8_t)((value+1)%15);c->phase=3;}
 if(c->phase==3){if(!label(c,"hint title","kT_FEHINTTitle",error)||!label(c,"hint body","kT_FEHINTDES",error))return 0;c->phase=4;}
 if(c->phase==4){struct ssx3_ui_object *v=ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id("Bitmap0000"));
  if(v&&*c->image>=0){if(!v->definition||v->definition->node_kind!=1){*error=EINVAL;return 0;}
   ((struct ssx3_ui_sprite *)v)->texture=NULL;((struct ssx3_ui_sprite *)v)->fallback_texture_selector=*c->image;}c->phase=5;}
 return 1;
}
/* D6EB0 keeps the source false return while updating the displayed integer. */
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{
 (void)requested;struct loading_hint *c=(void *)base;*error=0;*complete=0;
 struct ssx3_ui_object *v=c->screen?ssx3_ui_graph_find(&c->screen->graph,ssx3_ui_name_id("%")):NULL;if(!v)return 1;
 if(!v->definition||v->definition->node_kind!=7||!c->owner->process->game_loop||!c->owner->process->text_globals){*error=EINVAL;return 0;}
 float progress=atomic_load_explicit(&c->owner->process->game_loop->transition.value,memory_order_relaxed);
 int32_t value=ssx3_float_to_game_int(progress);char text[32];int n=snprintf(text,sizeof text,"%3d%%",value);
 if(n<0||(size_t)n>=sizeof text){*error=EOVERFLOW;return 0;}uint16_t wide[32];for(int i=0;i<=n;i++)wide[i]=(unsigned char)text[i];
 ((struct ssx3_ui_text *)v)->text_key=0;return ssx3_ui_text_set_wide((void *)v,wide,(size_t)n,&c->owner->process->text_globals->separator,error);
}
static int apply(struct ssx3_ui_context *b,int active,int *error){(void)active;*error=0;return !b->first_screen||ssx3_ui_screen_set_active(b->first_screen,1,error);}
static int poll(struct ssx3_ui_context *b,int *complete,int *error){(void)b;*error=0;*complete=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int arg){(void)b;(void)arg;}
static int close_screens(struct ssx3_ui_context *b,int *error){*error=0;ssx3_ui_context_close_screens(b);((struct loading_hint *)b)->screen=NULL;return 1;}
static int parent(struct ssx3_ui_context *b,struct ssx3_ui_context *child,uint32_t event,int *error){(void)b;(void)child;(void)event;*error=0;return 1;}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t value){(void)b;(void)s;(void)value;return 0;}
/* 292D00 inherits 7A280 and 73600/10/20. */
static int notice(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,int *error)
{(void)b;(void)v;(void)code;*error=0;return 1;}
static int menu_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)code;(void)index;*answer=0x101;*error=0;return 1;}
static int pair_query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{return menu_query(b,v,code,0,answer,error);}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,
 .deactivate=deactivate,.close_screens=close_screens,.parent_notify=parent,.update_input=ssx3_native_ui_input_fe_update,
 .draw=ssx3_native_loading_draw_screens,.handle_command=command,
 .menu_notify=notice,.menu_query=menu_query,.pair_query=pair_query,.selector_query=pair_query};
int ssx3_native_loading_hint_construct(struct ssx3_native_loading_ui *ui,uint8_t *cursor,const int32_t *image,struct ssx3_ui_context **out,int *error)
{
 if(!error)return 0;*error=0;
 if(!ui||!ui->process||ui->kind!=SSX3_NATIVE_LOADING_FRONTEND||!ui->engine.lui_bytes||!ui->process->ui_object_initial||
    !ui->process->game_loop||!cursor||!image||*cursor>=15||!out||*out){*error=EINVAL;return 0;}
 struct loading_hint *c=calloc(1,sizeof *c);if(!c){*error=ENOMEM;return 0;}ssx3_fe_ui_context_construct(&c->context,&ui->engine);
 c->owner=ui;c->cursor=cursor;c->image=image;c->context.base.ops=&ops;c->context.base.allocation_owner=&c->allocation;c->context.base.destroy_allocation=destroy;
 *out=&c->context.base;return 1;
}
