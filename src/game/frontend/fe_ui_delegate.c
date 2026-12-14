#include "frontend/ui_input.h"
#include "frontend/fe_ui_delegate.h"
#include "frontend/ui_sound_owner.h"
#include <errno.h>
#include <stdlib.h>
int ssx3_fe_transition_show(struct ssx3_fe_transition_context *context,
 struct ssx3_native_game_audio *audio,unsigned *phase,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!phase||*phase>3){*error=EINVAL;return 0;}
 struct ssx3_ui_screen *screen=context->transition;
 if(!screen){*phase=3;return 1;}
 if(*phase==0){screen->root.flags|=UINT32_C(0x40);*phase=1;}
 if(*phase==1){if(ssx3_ui_event_enqueue(&screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}*phase=2;}
 if(*phase==2){if(!ssx3_native_game_audio_submit_ui_event(audio,15,error))return 0;*phase=3;}
 return 1;
}
int ssx3_fe_transition_show_whitefade(struct ssx3_fe_transition_context *context,unsigned *phase,int *error)
{
 if(!error)return 0;*error=0;
 if(!context||!phase||*phase>2){*error=EINVAL;return 0;}
 struct ssx3_ui_screen *screen=context->whitefade;
 if(!screen){*phase=2;return 1;}
 if(*phase==0){screen->root.flags|=UINT32_C(0x40);*phase=1;}
 if(*phase==1){if(ssx3_ui_event_enqueue(&screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}*phase=2;}
 return 1;
}
/* 9C550 handles start/end on the actual screen and deliberately returns
 * false, allowing the original UIEngine fallback to run afterward. */
static int transition_handle(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t command)
{
 if(command==ssx3_ui_name_id("end")){base->state_flags&=(uint16_t)~8u;screen->root.flags&=~UINT32_C(0x40);}
 else if(command==ssx3_ui_name_id("start")){base->state_flags|=8u;screen->root.flags|=UINT32_C(0x40);}
 return 0;
}
/* 73590 and 735E0 are actual immediate-return transition virtuals. */
static void end(struct ssx3_ui_context *base,int argument){(void)base;(void)argument;}
static int notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;*error=0;return 1;}
static const struct ssx3_ui_context_ops transition_ops= {.deactivate=end,.close_screens=ssx3_ui_context_close_screens_callback,.parent_notify=notify,.update_input=ssx3_native_ui_input_fe_update,.handle_command=transition_handle,.draw=ssx3_fe_ui_context_draw_screens};
void ssx3_fe_transition_context_construct(struct ssx3_fe_transition_context *c,struct ssx3_ui_engine *engine)
{c->base.next=c->base.previous=c->base.parent=NULL;c->base.first_screen=c->base.last_screen=NULL;c->base.registered=0;c->base.primary_registered=0;c->base.ops=&transition_ops;c->base.engine=engine;c->base.identity=0;c->base.state_flags=0x218;c->base.retirement_phase=0;c->base.retirement_deactivate_pending=c->base.activation_pending=0;c->base.input_pending=0;c->base.input_controller=0xff;c->base.retirement_notify_pending=c->base.retirement_parented=c->base.retirement_found=0;c->base.retirement_next=c->base.retiring_next=NULL;c->base.retirement_owned=c->base.retirement_executing=0;c->base.current_controller=0xff;c->base.controller_mask=0x0f;c->base.equipment_category=-1;c->transition=c->whitefade=NULL;}
enum ssx3_ui_engine_status ssx3_fe_transition_open_screens(struct ssx3_fe_transition_context *c,
 const float initial[3])
{
 struct ssx3_ui_screen *screen=NULL;
 enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(c->base.engine,&screen,&c->base,
  ssx3_ui_name_id("transition"),initial);
 if(screen)c->transition=screen;if(status!=SSX3_UI_ENGINE_OK)return status;
 screen=NULL;status=ssx3_ui_engine_open_screen(c->base.engine,&screen,&c->base,
  ssx3_ui_name_id("whitefade"),initial);
 if(screen)c->whitefade=screen;return status;
}
/* 7E410 handles only whitefade; 9C5B0(1,0) sets that actual screen's root
 * visible then appends/replaces its primary event 0. */
static int handle(struct ssx3_ui_engine_delegate *base,struct ssx3_ui_screen *source,uint32_t command)
{
 (void)source;struct ssx3_fe_ui_delegate *d=(struct ssx3_fe_ui_delegate *)base;
 if(command!=ssx3_ui_name_id("whitefade")||!d->transition_context)return 1;
 struct ssx3_ui_screen *screen=d->transition_context->whitefade;if(!screen)return 1;
 screen->root.flags|=UINT32_C(0x40);
 return ssx3_ui_event_enqueue(&screen->events,0,0)==SSX3_UI_ACTION_OK;
}
static const struct ssx3_ui_engine_delegate_ops ops={.handle_command=handle};
void ssx3_fe_ui_delegate_construct(struct ssx3_fe_ui_delegate *d,struct ssx3_fe_transition_context *context)
{d->base.ops=&ops;d->transition_context=context;d->return_context_identity=0;d->return_context_identity_set=0;for(unsigned i=0;i<4;i++)d->player_controller_masks[i]=0;}

enum ssx3_ui_engine_status ssx3_fe_ui_delegate_start(struct ssx3_fe_ui_delegate *d,
 struct ssx3_ui_engine *engine,struct ssx3_ui_context_owner *owner,
 struct ssx3_fe_transition_context **owned,const float initial[3])
{
 if(!d||!engine||!owner||!owned||!initial)return SSX3_UI_ENGINE_INVALID;
 struct ssx3_fe_transition_context *c=malloc(sizeof *c);
 /* 7EBE6 retains and publishes the delegate even if its optional context
  * allocation fails; only the context start and registration are skipped. */
 if(!c){ssx3_fe_ui_delegate_construct(d,NULL);return SSX3_UI_ENGINE_OK;}
 ssx3_fe_transition_context_construct(c,engine);c->base.allocation_owner=owner;c->base.destroy_allocation=owner->destroy_transition;
 *owned=c;ssx3_fe_ui_delegate_construct(d,c);
 enum ssx3_ui_engine_status status=ssx3_fe_transition_open_screens(c,initial);
 if(status!=SSX3_UI_ENGINE_OK)return status;
 c->base.state_flags|=0x60u;
 status=ssx3_fe_transition_open_screens(c,initial);
 if(status!=SSX3_UI_ENGINE_OK)return status;
 c->base.previous=engine->last_context;
 if(engine->last_context)engine->last_context->next=&c->base;else engine->first_context=&c->base;
 engine->last_context=&c->base;c->base.registered=1;return SSX3_UI_ENGINE_OK;
}

void ssx3_fe_ui_delegate_publish(struct ssx3_fe_ui_delegate *d,struct ssx3_ui_engine *engine)
{engine->delegate=&d->base;}

int ssx3_fe_ui_delegate_assign_controller(struct ssx3_fe_ui_delegate *delegate,
 unsigned player,uint8_t mask,int *error)
{
 if(!error)return 0;*error=0;if(!delegate||player>=4){*error=EINVAL;return 0;}
 delegate->player_controller_masks[player]=mask;
 return 1;
}
int ssx3_fe_ui_delegate_player_controller(const struct ssx3_fe_ui_delegate *delegate,
 unsigned player,uint8_t *mask,int *error)
{
 if(!error)return 0;*error=0;if(!delegate||!mask||player>=4){*error=EINVAL;return 0;}
 *mask=delegate->player_controller_masks[player];return 1;
}
