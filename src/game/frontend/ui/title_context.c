#include "frontend/ui/title_context.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/menus/context_factory.h"
#include "frontend/ui/context_registration.h"
#include "rendering/renderer/renderer.h"
#include "rendering/renderer/internal.h"
#include "frontend/ui/controller_overlay.h"
#include <errno.h>
#include <string.h>

/* 9C680: the real title screen owns its action/animation data, and audio
 * mode follows screen construction and event registration. */
static int title_activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_ui_title_context *title=(struct ssx3_ui_title_context *)base;
 title->inactivity=0;
 struct ssx3_ui_screen *screen=NULL;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(base->engine,&screen,base,
  ssx3_ui_name_id("06title"),title->initial);
 title->title=screen;
 if(status!=SSX3_UI_ENGINE_OK){*error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENOTSUP;return 0;}
 if(ssx3_ui_event_enqueue(&screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 return ssx3_native_game_audio_set_mode(title->audio,0,error);
}
/* 9C6D0: route actual game actions before advancing the process inactivity
 * timer, then inspect live controls in source controller/index order. */
static int title_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_ui_title_context *title=(struct ssx3_ui_title_context *)base;
 if(!ssx3_native_ui_input_fe_update(input,base))return 0;
 uint32_t bits=title->inactivity+1u;title->inactivity=bits;
 int32_t signed_count;memcpy(&signed_count,&bits,sizeof signed_count);
 if(signed_count>1800){title->inactivity=0;*title->movie_requests|=4u;return 1;}
 for(unsigned i=0;i<4;i++){
  const struct ssx3_native_ui_controller *controller=input->controllers[i];
  const struct ssx3_native_game_controls *controls=controller?controller->controls:NULL;
  if(!controls)continue;
  for(int32_t j=0;j<controls->count;j++)if(controls->controls[j].active){title->inactivity=0;break;}
 }
 return 1;
}
/* 9C2B0 has real per-object virtual effects after its countdown. Those
 * object operations are separately admitted by their concrete node owners. */
static int title_transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{
 (void)requested; /* 9C2B0 ignores this source argument. */
 struct ssx3_ui_title_context *title=(struct ssx3_ui_title_context *)base;
 if(*title->transition_delay){
  uint32_t value;memcpy(&value,title->transition_delay,sizeof value);--value;
  memcpy(title->transition_delay,&value,sizeof value);
  if(value){*complete=0;return 1;}
 }
 if(!title->title){*error=EINVAL;return 0;}
 struct ssx3_ui_object *menu=ssx3_ui_graph_find(&title->title->graph,ssx3_ui_name_id("Menu0000"));
 if(menu&&!ssx3_ui_node_set_active(menu,1,error))return 0;
 struct ssx3_ui_object *real=ssx3_ui_graph_find(&title->title->graph,ssx3_ui_name_id("tReal"));
 if(real)real->flags|=0x40u; /* 1A8B30 vtable +20 is B9D00(1). */
 *complete=1;return 1;
}
static int title_apply_activation(struct ssx3_ui_context *base,int active,int *error)
{
 (void)active; /* 8C4E0 ignores the manager argument; 1A8230 sets active. */
 if(base->first_screen){
  struct ssx3_ui_title_context *title=(struct ssx3_ui_title_context *)base;
  struct ssx3_ui_object *menu=ssx3_ui_graph_find(&base->first_screen->graph,ssx3_ui_name_id("Menu"));
  if(menu){
   if(!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}
   if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)menu,title->menu_preferences->values[(int8_t)title->preference_index],error))return 0;
  }
  if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;
 }
 return 1;
}
/* 8C540 reloads the preference owner's backing at the actual callback. */
void ssx3_ui_title_context_deactivate(struct ssx3_ui_title_context *title)
{
 struct ssx3_ui_screen *screen=title->base.first_screen;
 if(!screen)return;
 struct ssx3_ui_object *object=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("Menu"));
 if(!object)return;
 struct ssx3_ui_menu *menu=(struct ssx3_ui_menu *)object;
 title->menu_preferences->values[(int8_t)title->preference_index]=menu->selected_index;
}
void ssx3_ui_title_context_close_screens(struct ssx3_ui_title_context *title)
{ssx3_ui_context_close_screens(&title->base);}
static int title_poll_deactivation(struct ssx3_ui_context *base,int *complete,int *error)
{
 /* Title vtable +24 is 76D80, whose entire body returns false. 8C540
  * is the separate +28 method and must retain its real menu effect. */
 (void)base;(void)error;
 *complete=0;return 1;
}
/* 8C590 draws the screen first, then the selected controller overlay. */
static void title_draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,
                       struct ssx3_command_banks *banks)
{
 struct ssx3_ui_title_context *title=(struct ssx3_ui_title_context *)base;
 ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 if(*title->selected_cursor!=-1){
  int error=0;
  uint32_t mask=UINT32_C(1)<<((uint32_t)*title->selected_cursor&31u);
  if(!ssx3_native_ui_controller_overlay_draw(title->frontend,renderer,banks,mask,&error)){
   if(!renderer->native_error)renderer->native_error=error?error:EIO;
   ssx3_renderer_native_fail(renderer);
  }
 }
}
/* 9C330 returns a real two-byte result, including its significant high byte. */
static int title_menu_query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,
 uint32_t code,uint32_t argument,uint32_t *result,int *error)
{
 (void)base;(void)object;(void)argument;(void)error;*result=0x100u+(code==6u);return 1;
}
/* 9C760 runs in the real post-node pass, before title input is admitted. */
static int title_configure_node(struct ssx3_ui_context *base,struct ssx3_ui_object *object,int *error)
{
 (void)base;if(!error)return 0;*error=0;
 if(!object){*error=EINVAL;return 0;}
 if(object->identifier!=ssx3_ui_name_id("tReal"))return 1;
 if(!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
 object->command=0;
 ((struct ssx3_ui_text *)object)->text_key=ssx3_ui_name_id("kT_FEPressSTARTXBOX");
 object->flags&=~UINT32_C(4);
 /* 1ABF90(0,0) writes the first navigation sound, not animation state. */
 object->navigation_action[0]=0;return 1;
}
static int title_menu_notify(struct ssx3_ui_context *base,struct ssx3_ui_object *object,
 uint32_t code,int *error)
{
 /* 9C7B0 passes the selected object's real command to FE delegate+C,
  * then transfers the returned allocation to the primary UI list. */
 if(code!=5u)return 1;
 struct ssx3_ui_title_context *title=(struct ssx3_ui_title_context *)base;
 if(!object||!title->frontend){*error=EINVAL;return 0;}
 struct ssx3_ui_context *next=NULL;
 if(!ssx3_fe_delegate_create_next(title->frontend,base,object->command,&next,error))return 0;
 if(!next)return 1;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(base->engine,next);
 if(status==SSX3_UI_ENGINE_OK)return 1;
 *error=base->engine->native_error?base->engine->native_error:
  status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return 0;
}
static void title_end(struct ssx3_ui_context *base,int argument)
{(void)argument;ssx3_ui_title_context_deactivate((struct ssx3_ui_title_context *)base);}
/* 9C320 is the actual immediate-return parent notification. */
static int title_parent_notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;*error=0;return 1;}
static const struct ssx3_ui_context_ops title_ops={
 .activate=title_activate,.transition=title_transition,.apply_activation=title_apply_activation,
 .poll_deactivation=title_poll_deactivation,.deactivate=title_end,
 .close_screens=ssx3_ui_context_close_screens_callback,.parent_notify=title_parent_notify,.update_input=title_input,.draw=title_draw,
 .menu_query=title_menu_query,.menu_notify=title_menu_notify,.configure_node=title_configure_node
};
void ssx3_ui_title_context_construct(struct ssx3_ui_title_context *title,struct ssx3_ui_engine *engine,
 struct ssx3_native_game_audio *audio,uint32_t *movie_requests,int32_t *delay,int32_t *selected_cursor,const float initial[3])
{
 memset(title,0,sizeof *title);title->base.engine=engine;title->base.ops=&title_ops;
 title->base.state_flags=0x218;title->base.current_controller=0xff;title->base.controller_mask=0xf;title->base.equipment_category=-1;
 title->audio=audio;title->movie_requests=movie_requests;title->transition_delay=delay;
 title->selected_cursor=selected_cursor;*selected_cursor=-1;
 memcpy(title->initial,initial,sizeof title->initial);
}
