#include "frontend/mountain/mountain.h"
#include "frontend/mountain/mountain_data.h"
#include "frontend/mountain/mountain_room_ui.h"
#include "frontend/mountain/mountain_trophy_images.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "services/game/game_services.h"
#include "services/game/game_action_owner.h"
#include "services/game/game_music.h"
#include "frontend/riders/character_rewards.h"
#include "input/controller.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/text.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "frontend/ui/sound_owner.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_fe_mountain {
 struct ssx3_fe_ui_context context;struct ssx3_fe_mountain **slot;struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;struct ssx3_ui_context *successor;struct ssx3_mountain_room_ui ui;
 struct ssx3_mountain_trophy_images images;unsigned player,peak,character,activation,apply_phase,return_phase;int32_t level;int activation_error;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_mountain *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;int e=0;struct ssx3_fe_mountain *v=o;return ssx3_fe_mountain_close(&v,&e);}
int ssx3_fe_mountain_construct(struct ssx3_fe_mountain **slot,struct ssx3_native_first_state *f,uint8_t player,int *error)
{
 if(!error)return 0;*error=0;
 if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->process->process_context||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor||!f->process->files||!f->process->renderer||!f->process->file_priority||player>=2){*error=EINVAL;return 0;}
 if(!ssx3_process_callbacks_is_actor(f->process->process_context->callbacks)){*error=EPERM;return 0;}
 struct ssx3_fe_mountain *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);ssx3_mountain_trophy_images_init(&o->images);o->slot=slot;o->frontend=f;o->player=player;
 o->context.base.identity=43;o->context.base.equipment_category=(int8_t)player;o->context.base.ops=&ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;
 *slot=o;*f->process->selected_cursor=-1;if(!ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&o->context.base.controller_mask,error))return 0;
 const struct ssx3_character_reward *reward=NULL;
 if(!ssx3_mountain_pass_reward(f->process->services,player,&o->character,&o->peak,&reward,&o->level,error))return 0;
 if(!reward||!reward->text[1]){*error=ENODATA;return 0;}
 return ssx3_mountain_pass_image_start(&o->images,&f->scene_assets,f->process->files,f->process->renderer,o->character,reward->text[1],f->process->file_priority,error);
}
int ssx3_fe_mountain_ready(const struct ssx3_fe_mountain *o){return o&&o->images.manager&&!o->images.pending&&!o->images.first_error;}
struct ssx3_ui_context *ssx3_fe_mountain_ui(struct ssx3_fe_mountain *o){return o?&o->context.base:NULL;}
int ssx3_fe_mountain_close(struct ssx3_fe_mountain **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_mountain *o=*slot;if(!o)return 1;
 if(o->context.base.registered){*error=EBUSY;return 0;}if(o->successor&&(o->successor->registered||!ssx3_ui_context_retire(o->successor))){*error=EBUSY;return 0;}o->successor=NULL;
 if(o->images.manager&&!ssx3_mountain_trophy_images_close(&o->images,error)){if(o->images.manager)return 0;if(!o->context.base.engine->native_error)o->context.base.engine->native_error=*error?*error:EIO;}
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;
}
static const struct ssx3_frontend_map_catalog *catalog(struct ssx3_fe_mountain *o)
{return &o->frontend->process->process_context->game_mode.map_catalog;}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{struct ssx3_fe_mountain *o=(void *)base;return ssx3_mountain_room_configure(&o->ui,base->engine,v,o->level,error);}
static int numbers(struct ssx3_fe_mountain *o,int *error)
{
 for(unsigned i=0;i<3;i++){char name[16];snprintf(name,sizeof name,"Numb %u",i+1);struct ssx3_ui_object *v=ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name));
  if(!v)continue;if(!o->frontend->process->text_globals||!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}uint16_t text[2]={(uint16_t)('1'+i),0};((struct ssx3_ui_text *)v)->text_key=0;
  if(!ssx3_ui_text_set_wide((void *)v,text,1,&o->frontend->process->text_globals->separator,error))return 0;}
 return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_mountain *o=(void *)base;if(o->activation_error){*error=o->activation_error;return 0;}
 if(!o->activation){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("125mountainroom"),o->frontend->process->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;o->activation_error=*error;return 0;}o->activation=1;}
 if(o->activation==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->activation=2;}
 if(o->activation==2){if(!numbers(o,error))return 0;o->activation=3;}
 if(o->activation==3){if(!o->frontend->process->audio){*error=ENODEV;return 0;}if(!ssx3_native_game_audio_set_mode(o->frontend->process->audio,7,error))return 0;o->activation=4;}return 1;
}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error)
{(void)b;(void)request;*complete=0;*error=0;return 1;}
static int poll(struct ssx3_ui_context *b,int *complete,int *error)
{(void)b;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *base,int value,int *error)
{
 (void)value;struct ssx3_fe_mountain *o=(void *)base;
 if(!o->apply_phase){if(!ssx3_mountain_room_refresh(&o->ui,base->engine,o->frontend->process->services,catalog(o),o->player,error))return 0;o->apply_phase=1;}
 if(o->apply_phase==1){struct ssx3_ui_object *v=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
  if(v){uint8_t *p=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,43,&p)){*error=EINVAL;return 0;}if(!ssx3_ui_menu_select_index((void *)v,*p,error))return 0;}o->apply_phase=2;}
 if(o->apply_phase==2){if(base->first_screen&&!ssx3_ui_screen_set_active(base->first_screen,1,error))return 0;o->apply_phase=0;}return 1;
}
static void deactivate(struct ssx3_ui_context *base,int value)
{(void)value;struct ssx3_fe_mountain *o=(void *)base;struct ssx3_ui_object *v=o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(v){uint8_t *p=NULL;if(!v->definition||v->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,43,&p)){if(!base->engine->native_error)base->engine->native_error=EINVAL;return;}*p=((struct ssx3_ui_menu *)v)->selected_index;}}
static int close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_mountain *o=(void *)base;ssx3_ui_context_close_screens(base);o->screen=NULL;memset(&o->ui,0,sizeof o->ui);o->activation=o->apply_phase=0;o->activation_error=0;return 1;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=(code==8||code==9)?0x100:0x101;return 1;}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!v)return 1;struct ssx3_fe_mountain *o=(void *)base;uint32_t command=v->command;
 if(code==1&&o->ui.help){const char *key=command==0?"kT_HELPViewPass":command==1?"kT_HELPViewTrophies":command==2?(o->peak>0?"kT_HELPViewTrophies":"kT_MAPHELPLockedPeak2"):command==3?(o->peak>1?"kT_HELPViewTrophies":"kT_MAPHELPLockedPeak3"):NULL;
  if(!o->ui.help->definition||o->ui.help->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)o->ui.help)->text_key=key?ssx3_ui_name_id(key):0;o->ui.help->flags&=~UINT32_C(4);ssx3_ui_object_set_visible(o->ui.help,1);return 1;}
 if(code==5&&command==0){if(!o->ui.pass_group){*error=EINVAL;return 0;}ssx3_ui_object_set_visible(o->ui.pass_group,1);if(o->images.slot[0].selector>=0&&o->ui.pass_front)ssx3_ui_object_set_visible(o->ui.pass_front,1);return 1;}
 if(code!=5&&code!=6)return 1;
 if(!o->return_phase){int ok=code==5?ssx3_fe_delegate_create_next(o->frontend,base,command-1,&o->successor,error):ssx3_fe_delegate_create_back(o->frontend,base,command,&o->successor,error);if(!ok)return 0;o->return_phase=1;}
 if(o->return_phase==1&&o->successor){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(base->engine,o->successor);if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EINVAL;return 0;}o->successor=NULL;o->return_phase=2;}return 1;
}
/* 96D90 intercepts the visible pass before ordinary screen input. */
int ssx3_fe_mountain_pass_dismiss(struct ssx3_fe_mountain *o,int *error)
{
 if(!error)return 0;*error=0;if(!o||!o->ui.pass_group){*error=EINVAL;return 0;}
 if(!(o->ui.pass_group->flags&0x40u))return 1;
 struct ssx3_ui_sound *sound=o->context.base.engine->sound;
 if(sound&&(!sound->play||!sound->play(sound,3,error)))return 0;
 ssx3_ui_object_set_visible(o->ui.pass_group,0);return 1;
}
static int pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *consumed,int *error)
{
 if(!error||!consumed)return 0;*error=0;*consumed=0;struct ssx3_fe_mountain *o=(void *)base;
 if(!o->ui.pass_group||!(o->ui.pass_group->flags&0x40u))return 1;
 *consumed=1;int pressed=0;if(!ssx3_native_ui_input_action(input,0x7b,&pressed)){*error=EIO;return 0;}
 return !pressed||ssx3_fe_mountain_pass_dismiss(o,error);
}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_mountain *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0,changed=0;int32_t controller=-1;
 if(o->images.pending&&o->ui.pass_image){if(!ssx3_mountain_trophy_images_poll(&o->images,&changed,&error))goto fail;
  if(changed){if(!o->ui.pass_image->definition||o->ui.pass_image->definition->node_kind!=1){error=EINVAL;goto fail;}struct ssx3_ui_sprite *s=(void *)o->ui.pass_image;s->texture=NULL;s->fallback_texture_selector=o->images.slot[0].selector;
   if(o->ui.pass_group&&(o->ui.pass_group->flags&0x40u)&&o->ui.pass_front&&!(o->ui.pass_front->flags&0x40u)){ssx3_ui_object_set_visible(o->ui.pass_group,1);ssx3_ui_object_set_visible(o->ui.pass_front,1);}}}
 *p->selected_cursor=-1;if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{struct ssx3_fe_mountain *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,r,banks);int32_t controller=*o->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,r,banks,1u<<(unsigned)controller,&error)){if(!base->engine->native_error)base->engine->native_error=error?error:EIO;ssx3_renderer_native_fail(r);}}}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t v){(void)b;(void)s;(void)v;return 0;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.configure_node=configure,.update_input=input,.pre_screen_input=pre_input,.draw=draw,.handle_command=command,.menu_query=query,.menu_notify=notice};
