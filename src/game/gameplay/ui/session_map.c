#include "gameplay/ui/session_map.h"
#include "gameplay/ui/map_markers.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/states/state_transition.h"
#include "gameplay/ui/screen9.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "gameplay/views/view.h"
#include "services/game/game_music.h"
#include "rendering/textures/map_textures.h"
#include "frontend/mountain/map.h"
#include "frontend/mountain/map_ui.h"
#include "audio/process/sound_process.h"
#include "audio/music/script_music.h"
#include "audio/process/sound_cancel_outcome.h"
#include "services/process/process_callbacks.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/input.h"
#include "frontend/ui/controller_overlay.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct session_map {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation;
 struct ssx3_ui_menu *pending_menu;
 struct ssx3_ui_object *pending_item,*pending_selected;
 unsigned pending_action,pending_index,pending_window;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_ui_screen *screen;
 struct ssx3_frontend_map_image image;
 struct ssx3_gameplay_map_markers markers;
 uint8_t allowed[8],confirming,viewport_resume,hud_inhibited,closing,ready,transition_owned,abort_closed,aborting;
 int32_t selected,menu_count;
 unsigned stage,close_stage,action_stage;
 int failure,close_error;struct ssx3_sound_cancel_outcome retirement;
 float opacity;
};
static const struct ssx3_ui_context_ops ops;
static struct ssx3_ui_object *node(struct session_map *s,const char *name)
{return s->screen?ssx3_ui_graph_find(&s->screen->graph,ssx3_ui_name_id(name)):NULL;}
static void visible(struct session_map *s,const char *name,int value)
{struct ssx3_ui_object *v=node(s,name);if(v)ssx3_ui_object_set_visible(v,value);}
static int text_key(struct session_map *s,const char *name,const char *key,int *error)
{struct ssx3_ui_object *v=node(s,name);if(!v)return 1;if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}
 ((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(key);v->flags&=~UINT32_C(4);return 1;}
static int literal(struct session_map *s,struct ssx3_ui_object *v,const uint16_t *text,size_t length,int *error)
{if(!v||!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=0;
 return ssx3_ui_text_set_wide((struct ssx3_ui_text *)v,text,length,&s->context.base.engine->text_globals->separator,error);}
static int composed(struct session_map *s,struct ssx3_ui_object *v,const char *key,const char *separator,unsigned index,int *error)
{
 if(!s->context.base.engine->locale||!s->context.base.engine->text_globals){*error=ENODATA;return 0;}
 const uint16_t *source=NULL;if(!ssx3_ui_locale_lookup(s->context.base.engine->locale,ssx3_ui_name_id(key),&source,error))return 0;
 if(!source)return 1;uint16_t out[256];size_t n=0;while(*source){if(n>=240){*error=EOVERFLOW;return 0;}out[n++]=*source++;}
 while(*separator){if(n>=255){*error=EOVERFLOW;return 0;}out[n++]=(uint8_t)*separator++;}
 char number[16];snprintf(number,sizeof number,"%u",index);for(size_t i=0;number[i];i++){if(n>=255){*error=EOVERFLOW;return 0;}out[n++]=(uint8_t)number[i];}
 out[n]=0;return literal(s,v,out,n,error);
}
static int hud(struct session_map *s,uint32_t action,int *error)
{struct ssx3_ui_context *h=ssx3_ui_context_find_identity(s->context.base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(!h)return 1;if(!h->ops||!h->ops->context_event){*error=ENOTSUP;return 0;}int32_t result=0;return h->ops->context_event(h,action,0,&result,error);}
static int popup(struct session_map *s,int *error)
{
 struct ssx3_ui_object *choices=node(s,"SessionViewPoints"),*confirm=node(s,"ConfirmMenu");
 visible(s,"ConfirmPopup",s->confirming);
 if(!s->confirming){if(choices&&!ssx3_ui_node_set_active(choices,1,error))return 0;if(confirm&&!ssx3_ui_node_set_active(confirm,0,error))return 0;return 1;}
 if(confirm){if(!confirm->definition||confirm->definition->node_kind!=3){*error=EINVAL;return 0;}if(!ssx3_ui_menu_select_index((void *)confirm,0,error))return 0;}
 visible(s,"Popup1",1);visible(s,"Popup2",0);unsigned selected=0;
 if(choices){if(!choices->definition||choices->definition->node_kind!=3){*error=EINVAL;return 0;}if(!ssx3_ui_node_set_active(choices,0,error))return 0;selected=((struct ssx3_ui_menu *)choices)->selected_index;}
 if(confirm){if(!ssx3_ui_node_set_active(confirm,1,error))return 0;ssx3_ui_object_set_visible(confirm,1);}
 struct ssx3_ui_object *title=node(s,"PopupTitle");if(title&&!composed(s,title,"kT_MAPSessionPt",": ",selected+1,error))return 0;
 struct ssx3_game_services_owner *services=s->game->process->frontend->services;int present=0,e=ssx3_game_services_kind_access(services,11,&present);
 if(e||!present){*error=e?e:ENODATA;return 0;}int32_t character=-1;
 if(!ssx3_game_services_current_character(services,0,&character,error))return 0;
 if(character<0||character>=10){*error=ERANGE;return 0;}struct ssx3_game_song_profile profile;
 if(!ssx3_game_services_song_profile(services,0,(unsigned)character,&profile,error))return 0;
 char amount[32];snprintf(amount,sizeof amount,"$%d",profile.credit);
 uint16_t wide[32];size_t n=0;while(amount[n]){wide[n]=(uint8_t)amount[n];n++;}
 wide[n]=0;struct ssx3_ui_object *cash=node(s,"P1_CashAvailable");if(cash&&!literal(s,cash,wide,n,error))return 0;
 const char cost[]="$500";for(n=0;cost[n];n++)wide[n]=(uint8_t)cost[n];wide[n]=0;struct ssx3_ui_object *price=node(s,"P1_SessionCost");if(price&&!literal(s,price,wide,n,error))return 0;
 if(!text_key(s,"P1_ExtraText","kT_OVRCMNSessArea",error)||!text_key(s,"ConfirmMenu_Yes","kT_CMNYes",error))return 0;
 visible(s,"ConfirmMenu_No_x",0);struct ssx3_ui_object *no=node(s,"ConfirmMenu_No");if(no){ssx3_ui_object_set_visible(no,1);no->flags&=~UINT32_C(0x20);}return 1;
}
static int populate(struct session_map *s,int *error)
{
 int32_t count=0;int e=ssx3_game_services_course_count(s->game->process->frontend->services,s->markers.course,&count);
 if(e){*error=e;return 0;}if(count<0||count>8){*error=ERANGE;return 0;}s->menu_count=count;for(unsigned i=0;i<8;i++){char name[32];snprintf(name,sizeof name,"SessionPoint%u",i);struct ssx3_ui_object *v=node(s,name);
  if((int32_t)i>=count){s->allowed[i]=0;if(v){ssx3_ui_object_set_visible(v,0);v->flags|=UINT32_C(0x20);}continue;}
  s->allowed[i]=1;const uint16_t *prefix=NULL;if(!s->context.base.engine->locale){*error=ENODATA;return 0;}
  if(!ssx3_ui_locale_lookup(s->context.base.engine->locale,ssx3_ui_name_id("kT_MAPSessionPt"),&prefix,error))return 0;
  if(!prefix||!v)continue;
  if(i==0){if(!text_key(s,name,"kT_CMNTopOfRun",error))return 0;}
  else if((int32_t)i==count-1&&count!=2){if(!text_key(s,name,"kT_CMNBottomOfRun",error))return 0;}
  else if(!composed(s,v,"kT_MAPSessionPt"," ",i+1,error))return 0;v->command=i+1;
 }
 struct ssx3_ui_object *menu=node(s,"SessionViewPoints");int32_t selected=1;
 if(menu){if(!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}int32_t nearest=-1;
  int e=ssx3_gameplay_map_markers_nearest(&s->markers,s->game,&nearest);if(e){*error=e;return 0;}
  if(nearest==0)nearest=1;if(!ssx3_ui_menu_select_index((void *)menu,(uint8_t)((uint32_t)nearest-1u),error))return 0;
  struct ssx3_ui_object *item=((struct ssx3_ui_menu *)menu)->selected;if(item)selected=(int32_t)item->command;}
 if(count&&ssx3_gameplay_map_markers_select(&s->markers,selected)){*error=ERANGE;return 0;}
 struct ssx3_ui_object *yes=node(s,"ConfirmMenu_Yes"),*no=node(s,"ConfirmMenu_No");if(yes){yes->command=0;ssx3_frontend_map_goal_style(yes,1);}if(no){no->command=1;ssx3_frontend_map_goal_style(no,1);}return 1;
}
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct session_map *s=(void *)base;struct ssx3_native_gameplay_state *g=s->game;*error=0;if(s->failure){*error=s->failure;return 0;}
 const float *initial=g->process->frontend->ui_object_initial;if(!initial){*error=ENODATA;return 0;}
 if(!s->stage){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&s->screen,base,ssx3_ui_name_id("38session"),initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:EIO;return 0;}s->stage=1;}
 if(s->stage==1){if(ssx3_ui_event_enqueue(&s->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}s->stage=2;}
 if(s->stage==2){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(g,&state);if(e){*error=e;return 0;}if(state){e=ssx3_native_gameplay_viewport_reset(g);if(e){*error=e;return 0;}s->viewport_resume=state==1||state==3;}s->stage=3;}
 if(s->stage==3){if(!hud(s,3,error))return 0;s->hud_inhibited=1;s->stage=4;}
 if(s->stage==4){if(!g->process->map_textures){*error=ENODEV;return 0;}int e=ssx3_frontend_map_image_open(&s->image,g->process->map_textures);if(e){*error=e;return 0;}s->stage=5;}
 if(s->stage==5){int32_t course=g->process->game_mode.selection.course;if(course<0||course>=23||!g->process->game_mode.prepared){*error=ERANGE;return 0;}
  int e=ssx3_map_texture_release_owned(g->process->map_textures,&s->image,(unsigned)s->image.slot);if(e){*error=e;return 0;}s->stage=6;}
 if(s->stage==6){int32_t course=g->process->game_mode.selection.course;int e=ssx3_map_texture_queue_map_owned(g->process->map_textures,&s->image,g->process->game_mode.map_catalog.course_id[course],(unsigned)s->image.slot,1);if(e){*error=e;return 0;}s->stage=7;}
 if(s->stage==7){if(!popup(s,error))return 0;s->stage=8;}
 if(s->stage==8){int e=ssx3_gameplay_map_markers_open(&s->markers,g,s->screen,initial);if(e){*error=e;return 0;}s->stage=9;}
 return 1;
}
static int transition(struct ssx3_ui_context *base,int requested,int *done,int *error)
{struct session_map *s=(void *)base;*done=0;*error=0;if(requested&&!populate(s,error))return 0;return 1;}
static int apply(struct ssx3_ui_context *base,int value,int *error)
{(void)value;return !base->first_screen||ssx3_ui_screen_set_active(base->first_screen,1,error);}
static int poll(struct ssx3_ui_context *base,int *done,int *error)
{(void)base;*done=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *base,int value){(void)base;(void)value;}
static int close_screens(struct ssx3_ui_context *base,int *error)
{
 struct session_map *s=(void *)base;*error=0;
 if(!s->close_stage){if(s->image.owned){int e=ssx3_frontend_map_image_close(&s->image,s->game->process->map_textures);if(e){*error=e;return 0;}}s->close_stage=1;}
 if(s->close_stage==1){int e=ssx3_gameplay_map_markers_close(&s->markers);if(e){*error=e;return 0;}s->close_stage=2;}
 if(s->close_stage==2){struct ssx3_native_sound_context *sound=s->game->process->frontend->audio?s->game->process->frontend->audio->owner:NULL;
  if(s->transition_owned){if(!sound){*error=ENODATA;return 0;}{struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_gameplay_transition_music_abort_continue(sound,&child);
   if(child.operation_error&&!s->failure)s->failure=child.operation_error;
   if(child.cleanup_error&&!s->close_error)s->close_error=child.cleanup_error;
   if(!child.completed){*error=e?e:EBUSY;return 0;}}s->transition_owned=0;}s->close_stage=3;}
 if(s->close_stage==3){if(s->viewport_resume){int e=ssx3_native_gameplay_viewport_enable(s->game);if(e){*error=e;return 0;}s->viewport_resume=0;}s->close_stage=4;}
 if(s->close_stage==4){if(s->hud_inhibited&&!hud(s,4,error))return 0;s->hud_inhibited=0;s->close_stage=5;}
 ssx3_ui_context_close_screens(base);s->screen=NULL;s->stage=s->close_stage=0;if(s->close_error&&!base->engine->native_error)base->engine->native_error=s->close_error;*error=s->close_error;return 1;
}
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct session_map *s=(void *)((char *)owner - offsetof(struct session_map,allocation));if(&s->context.base!=base)return 0;
 ssx3_ui_context_close(base);int e=ssx3_native_gameplay_viewport_release_child(s->game);if(e){if(!s->retirement.cleanup_error)s->retirement.cleanup_error=e;return 0;}free(s);return 1;}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct session_map *s=(void *)base;if(s->aborting){base->engine->native_error=EBUSY;return 0;}int requested=0,e=ssx3_gameplay_controller_request(s->game,1,&requested);
 if(e){base->engine->native_error=e;return 0;}if(!s->game->state_service.state_block_214&&!ssx3_native_ui_input_fe_update(input,base))return 0;if(s->closing)return 1;
 struct ssx3_ui_object *object=node(s,"MapPic");if(!object||!object->definition||object->definition->node_kind!=1){base->engine->native_error=ENODATA;return 0;}
 if(s->ready){if(ssx3_native_original_compare_f32(s->opacity,1.0f)==SSX3_NUM_LESS)s->opacity=ssx3_native_original_add_f32(s->opacity,0.1f);
  object->color[0]=s->opacity;ssx3_ui_object_set_visible(object,1);}else{s->opacity=0.0f;ssx3_ui_object_set_visible(object,0);}
 struct ssx3_map_textures *textures=s->game->process->map_textures;
 if(!s->ready&&ssx3_map_texture_state(textures,(unsigned)s->image.slot)==3){int32_t selector=textures->slots[s->image.slot].texture;
  if(selector<0){base->engine->native_error=EIO;return 0;}struct ssx3_ui_sprite *sprite=(void *)object;sprite->texture=NULL;sprite->fallback_texture_selector=selector;s->ready=1;s->opacity=0.0f;}
 e=ssx3_gameplay_map_markers_advance(&s->markers);if(e){base->engine->native_error=e;return 0;}return 1;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{struct session_map *s=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);
 if(s->game->state_service.state_block_214){int e=0;if(!ssx3_native_ui_controller_overlay_draw_engine(s->game->process,base->engine,renderer,banks,(uint32_t)s->game->state_service.state_block_214,&e)&&!base->engine->native_error)base->engine->native_error=e?e:EIO;}}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *object,uint32_t code,uint32_t value,uint32_t *answer,int *error)
{(void)base;(void)object;(void)value;*error=0;*answer=(code==8||code==9)?0:0x101;return 1;}
static int pop_stack(struct session_map *s)
{struct ssx3_game_view_process *camera=&s->game->process->camera;if(camera->frame_stack_index<=0||camera->frame_stack_index>=8)return ERANGE;
 if(s->game->pause_frame.stack_owned&&camera->frame_stack[camera->frame_stack_index]!=2)return EBUSY;
 int32_t prior=camera->frame_stack[camera->frame_stack_index-1];if(prior<0||prior>=13)return ERANGE;
 --camera->frame_stack_index;camera->frame_flags=camera->frame_flag_table[prior];s->game->pause_frame.stack_owned=0;return 0;}
static int perform(struct session_map *s)
{
 struct ssx3_native_gameplay_state *g=s->game;struct ssx3_native_sound_context *sound=g->process->frontend->audio?g->process->frontend->audio->owner:NULL;
 if(!sound)return ENODATA;int e=0;
 if(!s->action_stage)s->action_stage=1;
 if(s->action_stage==1){e=ssx3_game_services_kind10_set_flag8(g->process->frontend->services,s->selected);if(e)return e;s->action_stage=2;}
 if(s->action_stage==2){if(!s->transition_owned&&sound->transition_music.stage)return EBUSY;int done=0;e=ssx3_sound_gameplay_transition_music(sound,&done);if(sound->transition_music.stage)s->transition_owned=1;if(done){s->transition_owned=0;s->action_stage=3;}if(e)return e;if(!done)return EBUSY;}
 if(s->action_stage==3){g->process->hud.screen_selection=3;s->action_stage=4;}
 if(s->action_stage==4){e=pop_stack(s);if(e)return e;s->action_stage=5;}
 if(s->action_stage==5){e=ssx3_gameplay_state_request_deferred(g,15,0);if(e)return e;s->action_stage=6;}
 if(s->action_stage==6){e=ssx3_gameplay_map_markers_close(&s->markers);if(e)return e;s->closing=1;struct ssx3_ui_object *v=node(s,"MapPic");if(v)ssx3_ui_object_set_visible(v,0);s->action_stage=7;}
 return 0;
}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *item,uint32_t event,int *error)
{
 struct session_map *s=(void *)base;*error=0;if(!item)return 1;if(s->failure){*error=s->failure;return 0;}
 if(event==5){if(s->action_stage){int e=perform(s);if(e){if(!((e==EBUSY||e==EAGAIN)&&ssx3_gameplay_session_map_pending(base)))s->failure=e;*error=e==EAGAIN?EBUSY:e;return 0;}return 1;}
  if(s->confirming){if(item->command){s->confirming=0;return popup(s,error);}int e=perform(s);if(e){if(!((e==EBUSY||e==EAGAIN)&&ssx3_gameplay_session_map_pending(base)))s->failure=e;*error=e==EAGAIN?EBUSY:e;return 0;}return 1;}
  if(item->command<1||item->command>8||!s->allowed[item->command-1]){*error=ERANGE;return 0;}s->selected=(int32_t)item->command;s->confirming=1;
  if(!popup(s,error))return 0;struct ssx3_ui_object *no=node(s,"ConfirmMenu_No");if(no){static const float color[4]={1,0,0,0};memcpy(no->color,color,sizeof color);}return 1;}
 if(event==6){if(s->confirming){s->confirming=0;return popup(s,error);}s->closing=1;int e=ssx3_gameplay_map_markers_close(&s->markers);if(e){*error=e;return 0;}
  if(ssx3_ui_engine_request_close_primary(base->engine,1)!=SSX3_UI_ENGINE_OK){*error=EINVAL;return 0;}
  base->state_flags=(uint16_t)((base->state_flags&0xc7ffu)|0x700u);return 1;}
 if((event==1||event==2)&&s->confirming){static const float selected[4]={1,1,1,1};
  if(event==1){memcpy(item->color,selected,sizeof selected);int yes=item->command==0;
   visible(s,"ConfirmMenu_Yes_x",yes);visible(s,"ConfirmMenu_No_x",!yes);
   visible(s,"ConfirmMenu_Yes_a",yes);visible(s,"ConfirmMenu_No_a",!yes);
   visible(s,"ConfirmMenu_Yes_na",yes);visible(s,"ConfirmMenu_No_na",!yes);
  }else ssx3_frontend_map_goal_style(item,1);return 1;}
 return 1;
}
static int post_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base,int *error)
{
 struct session_map *s=(void *)base;*error=0;int pressed=0;
 if(!ssx3_native_ui_input_action(input,0x72,&pressed)){*error=EIO;return 0;}
 if(!pressed&&!ssx3_native_ui_input_action(input,0x73,&pressed)){*error=EIO;return 0;}
 if(!pressed)return 1;struct ssx3_ui_object *menu=node(s,"SessionViewPoints");if(!menu||!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_object *selected=((struct ssx3_ui_menu *)menu)->selected;int32_t choice=selected?(int32_t)selected->command:1;
 int e=ssx3_gameplay_map_markers_select(&s->markers,choice);if(e){*error=e;return 0;}return 1;
}
static int defer_menu(struct ssx3_ui_context *base,struct ssx3_ui_menu *menu,struct ssx3_ui_object *item,unsigned action,int *error)
{
 struct session_map *s=(void *)base;if(action>1||base->input_pending||s->pending_menu||!menu||!menu->selected||!item||!ssx3_gameplay_session_map_pending(base))return 0;
 s->pending_menu=menu;s->pending_item=item;s->pending_selected=menu->selected;s->pending_action=action;s->pending_index=menu->selected_index;s->pending_window=menu->window_start;base->input_pending=1;*error=0;return 1;
}
static int resume_menu(struct ssx3_ui_context *base,int *done,int *error)
{
 struct session_map *s=(void *)base;*done=0;*error=0;if(!s->pending_menu||s->pending_menu->selected!=s->pending_selected||s->pending_menu->selected_index!=s->pending_index||s->pending_menu->window_start!=s->pending_window||s->pending_index<s->pending_window){*error=EINVAL;return 0;}
 struct ssx3_ui_object *item=s->pending_menu->group.first;for(unsigned i=s->pending_index-s->pending_window;i&&item;i--)item=item->next;if(item!=s->pending_item){*error=EINVAL;return 0;}
 if(!ssx3_ui_menu_action(s->pending_menu,s->pending_action,error)){if((*error==EBUSY||*error==EAGAIN)&&ssx3_gameplay_session_map_pending(base)){*error=0;return 1;}return 0;}
 s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;*done=1;return 1;
}
static const struct ssx3_ui_context_ops ops={.pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=activate,.transition=transition,.apply_activation=apply,
 .poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.update_input=input,.defer_menu_action=defer_menu,.resume_menu_action=resume_menu,.post_screen_input=post_input,.draw=draw,.menu_query=query,.menu_notify=notice};
int ssx3_gameplay_session_map_is_context(const struct ssx3_ui_context *base){return base&&base->ops==&ops;}
int ssx3_gameplay_session_map_pending(const struct ssx3_ui_context *base)
{
 if(!ssx3_gameplay_session_map_is_context(base))return 0;const struct session_map *s=(const void *)base;
 struct ssx3_native_game_audio *audio=s->game->process->frontend->audio;if(s->failure||!audio||!audio->owner||s->action_stage!=2)return 0;
 return s->transition_owned&&audio->owner->transition_music.pending&&!audio->owner->transition_music.error&&!audio->owner->transition_music.cleanup.cleanup_error;
}
int ssx3_gameplay_session_map_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out)
{
 if(!g||!g->constructed||!g->process||!g->process->callbacks||!g->ui||!out)return EINVAL;if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;*out=NULL;
 int e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;struct session_map *s=calloc(1,sizeof *s);if(!s){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
 ssx3_fe_ui_context_construct(&s->context,g->ui);s->game=g;s->image.slot=-1;s->context.base.ops=&ops;s->context.base.allocation_owner=&s->allocation;
 s->context.base.destroy_allocation=destroy;s->context.base.state_flags=(uint16_t)((s->context.base.state_flags&0xc1ffu)|0x100u);
 if(ssx3_ui_engine_register_ordinary(g->ui,&s->context.base,0,0)!=SSX3_UI_ENGINE_OK){ssx3_native_gameplay_viewport_release_child(g);free(s);return EIO;}
 *out=&s->context.base;return 0;
}
int ssx3_gameplay_session_map_retire(struct ssx3_ui_context *base)
{if(!ssx3_gameplay_session_map_is_context(base))return EINVAL;if(base->input_pending||base->activation_pending)return EBUSY;
 int error=0;if(!close_screens(base,&error))return error?error:EIO;return ssx3_ui_context_retire(base)?0:EBUSY;}

int ssx3_gameplay_session_map_abort_continue(struct ssx3_ui_context *base,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!ssx3_gameplay_session_map_is_context(base)||!base->engine)return EINVAL;
 struct session_map *s=(void *)base;if(!s->game||!s->game->process||!s->game->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(s->game->process->callbacks))return EPERM;
 if(base->retirement_deactivate_pending||base->retirement_notify_pending)return EBUSY;
 if((base->input_pending||base->activation_pending)&&base->engine->pending_primary!=base)return EINVAL;
 if(base->engine->pending_primary==base&&!base->input_pending&&!base->activation_pending)return EBUSY;
 s->aborting=1;if(s->failure&&!s->retirement.operation_error)s->retirement.operation_error=s->failure;
 int error=0;
 if(!s->abort_closed){int complete=close_screens(base,&error);
  if(s->failure&&!s->retirement.operation_error)s->retirement.operation_error=s->failure;
  if(s->close_error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=s->close_error;
  if(!complete){if(error!=EBUSY&&error!=EAGAIN&&error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=error;
   *out=s->retirement;return error?error:EBUSY;}
  if(error&&!s->retirement.cleanup_error)s->retirement.cleanup_error=error;s->abort_closed=1;
 }
 s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;
 if(base->input_pending||base->activation_pending){base->input_pending=0;base->activation_pending=0;base->input_controller=0xff;base->current_controller=0xff;base->engine->pending_primary=NULL;}
 struct ssx3_sound_cancel_outcome result=s->retirement;
 if(!ssx3_ui_context_retire(base)){*out=s->retirement;return out->cleanup_error?out->cleanup_error:EBUSY;}
 *out=result;out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_session_map_abort(struct ssx3_ui_context *base,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome result={0};
 int e=ssx3_gameplay_session_map_abort_continue(base,&result);*consumed=result.completed;
 return result.completed?(result.operation_error?result.operation_error:result.cleanup_error):e;
}
