#include "gameplay/gameplay_replay_save.h"
#include "audio/sound_cancel_outcome.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_screen9.h"
#include "gameplay/gameplay_viewport_effect.h"
#include "services/game_process_context.h"
#include "frontend/first_state_owner.h"
#include "services/save_context_base.h"
#include "services/save_manager.h"
#include "services/autoload_context.h"
#include "services/autoload_popup.h"
#include "replay/replay_file.h"
#include "services/process_callbacks.h"
#include "replay/replay_owner.h"
#include "replay/replay_timeline.h"
#include "frontend/ui_context_registration.h"
#include "frontend/ui_context_lookup.h"
#include "frontend/ui_engine.h"
#include "frontend/ui_text.h"
#include "frontend/ui_locale.h"
#include "frontend/ui_input.h"
#include "frontend/ui_menu.h"
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

struct replay_save_context {
 struct ssx3_save_context_base base;
 struct ssx3_native_gameplay_state *game;
 unsigned construction,activation,visual_hidden,stack_owned,retirement,aborting,notice_stage,resume_retained,waiting,records;
 struct ssx3_ui_menu *pending_menu;struct ssx3_ui_object *pending_selected,*pending_item;unsigned pending_action,pending_index,pending_window;
 int error,retire_error;struct ssx3_sound_cancel_outcome cancellation;
};
static const struct ssx3_ui_context_ops replay_save_ops;
static const struct ssx3_ui_context_ops records_save_ops;
static int save_capture_wait(struct replay_save_context *s)
 {return ssx3_autoload_context_replay_capture_pending(&s->base);}
static int save_owner_wait(struct replay_save_context *s)
{
 if(save_capture_wait(s))return 1;struct ssx3_native_save_manager *m=s->base.manager;
 return m&&!m->native_error&&(m->creation_active||m->deletion_pending||ssx3_native_save_device_busy(m->device));
}
static int save_failure(struct replay_save_context *s,int error,int *out)
{if(!s->error)s->error=error?error:EIO;*out=s->error;return 0;}

static struct ssx3_ui_object *save_node(struct ssx3_save_context_base *b,const char *name,int *error)
{struct ssx3_ui_object *o=b->screen?ssx3_ui_graph_find(&b->screen->graph,ssx3_ui_name_id(name)):NULL;if(!o)*error=ENODATA;return o;}
static int save_visible(struct ssx3_save_context_base *b,const char *name,int visible,int *error)
{struct ssx3_ui_object *o=save_node(b,name,error);if(!o)return 0;ssx3_ui_object_set_visible(o,visible);return 1;}
static int save_text(struct ssx3_save_context_base *b,const char *name,const uint16_t *text,int wrap,int *error)
{
 struct ssx3_ui_object *o=save_node(b,name,error);if(!o)return 0;
 if(!o->definition||o->definition->node_kind!=7||!b->fe.base.engine->text_globals||!text){*error=EINVAL;return 0;}
 size_t n=0;while(text[n])++n;struct ssx3_ui_text *t=(void *)o;t->text_key=0;
 return wrap?ssx3_ui_text_set_wrapped(t,text,n,&b->fe.base.engine->text_globals->separator,error):ssx3_ui_text_set_wide(t,text,n,&b->fe.base.engine->text_globals->separator,error);
}
static int save_visual_busy(struct ssx3_save_context_base *b,uint8_t value,int *error)
{
 struct replay_save_context *s=(void *)b;if(s->visual_hidden==value)return 1;
 int visible=!value;if(!save_visible(b,"xba",visible,error)||!save_visible(b,"x_save",visible,error)||!save_visible(b,"o_delete",visible,error)||!save_visible(b,"xby",visible,error))return 0;
 s->visual_hidden=value;return 1;
}
static int save_visual_actions(struct ssx3_save_context_base *b,uint8_t value,int *error)
{if(!save_visible(b,"o_delete",!value,error)||!save_visible(b,"xby",!value,error))return 0;b->flag_4ac=!value;return 1;}
static int save_visual_selection(struct ssx3_save_context_base *b,uint8_t first,uint8_t second,int *error)
{(void)first;if(!save_visible(b,"x_save",!second,error))return 0;b->flag_4ad=!second;return save_visible(b,"xba",!second,error);}
static int save_finish(struct ssx3_save_context_base *b,int *error)
{
 if(b->flag_46d)return 1;struct ssx3_ui_context *c=b->fe.base.engine->first_primary_context;
 while(c){if(((c->state_flags>>8)&63u)<=5u)c->state_flags=(uint16_t)((c->state_flags&0xc7ffu)|0x780u);
  if(!(c->state_flags&1u))break;c=c->next;}b->flag_46d=1;*error=0;return 1;
}
static int save_status(struct ssx3_save_context_base *b,int *error)
{
 struct replay_save_context *s=(void *)b;
 if(!ssx3_save_context_ensure_manager(b,error))return 0;
 struct ssx3_native_save_manager *m=b->manager;int ready=0;
 if(!ssx3_save_context_is_ready(b,&ready,error))return 0;
 if(ready){if(!m->device||m->selected_device>=9||m->applied_device>=9){*error=EINVAL;return 0;}
  if(!ssx3_native_save_device_mounted(m->device,m->selected_device)){if(!ssx3_save_context_unmounted_page(b,error))return 0;}
  else if(b->status_page!=3&&!ssx3_save_context_show_page(b,3,error))return 0;
 }
 if(!ssx3_save_context_is_ready(b,&ready,error))return 0;
 if(ready){uint16_t value[800];unsigned device=m->selected_device;
  if(!ssx3_save_context_sync_selection(b,error)||!ssx3_save_context_device_message(b,device,value,800,error)||!save_text(b,"Memory card info",value,1,error))return 0;
  if(!ssx3_save_context_device_display(b,m->applied_device,value,800,error)||!save_text(b,"1percentage",value,0,error)||!save_visible(b,"1percentage",1,error))return 0;
  int empty_enabled=0,available=m->device_status[device]!=1&&m->device_status[device]!=4&&m->device_status[device]!=7;
  for(unsigned i=0;i<(s->records?1u:4u);i++){char name[32];snprintf(name,sizeof name,"%umemory card",i+1);
   if(!ssx3_save_context_entry_display(b,i,value,800,error)||!save_text(b,name,value,0,error))return 0;
   struct ssx3_ui_object *row=save_node(b,name,error);if(!row)return 0;struct ssx3_ui_text *t=(void *)row;
   int disabled;
   if(!m->entries[i].name[0]&&!m->entries[i].no_capacity&&m->device_status[m->applied_device]!=7){disabled=empty_enabled;if(!disabled)empty_enabled=1;}
   else disabled=!available||m->entries[i].no_capacity;
   if(disabled){row->flags|=0x20u;t->text_flags|=0x10u;}else{row->flags&=~UINT32_C(0x20);t->text_flags&=(uint8_t)~0x10u;}
  }
  if(!save_visible(b,"arrow left",device>0,error)||!save_visible(b,"arrow right",device<8,error))return 0;
 }
 if(b->status_page!=3)for(unsigned i=0;i<(s->records?1u:4u);i++){char name[32];snprintf(name,sizeof name,"%umemory card",i+1);
  struct ssx3_ui_object *row=save_node(b,name,error);if(!row)return 0;
  if(!row->definition||row->definition->node_kind!=7){*error=EINVAL;return 0;}row->flags|=0x20u;((struct ssx3_ui_text *)row)->text_flags&=(uint8_t)~0x10u;
 }
 return 1;
}
static const struct ssx3_save_context_derived_ops save_derived={
 .scan_complete=ssx3_save_context_common_scan_complete,.restart_scan=ssx3_save_context_common_restart_scan,.reset_scan=ssx3_save_context_common_reset_scan,
 .check_capacity=ssx3_save_context_common_check_capacity,.capacity_dialog=ssx3_save_context_common_capacity_dialog,.close_dialog=ssx3_save_context_common_close_dialog,
 .read_complete=ssx3_save_context_common_read_complete,.status_64=save_status,.return_80=save_finish,.visual_90=save_visual_busy,.visual_94=save_visual_actions,
 .visual_98=save_visual_selection,.context_ac=ssx3_save_context_create_edit_popup
};
static int save_configure(struct ssx3_ui_context *u,struct ssx3_ui_object *o,int *error)
{
 (void)u;*error=0;for(unsigned i=0;i<4;i++){char name[32];snprintf(name,sizeof name,"%umemory card",i+1);if(o->identifier==ssx3_ui_name_id(name)){o->command=i;break;}}return 1;
}
static int save_hud(struct replay_save_context *s,unsigned event,int *error)
{
 struct ssx3_ui_context *h=ssx3_ui_context_find_identity(s->base.fe.base.engine,(int32_t)ssx3_ui_name_id("hud"));
 if(!h)return 1;if(!h->ops||!h->ops->context_event){*error=ENOTSUP;return 0;}int32_t result=0;return h->ops->context_event(h,event,0,&result,error);
}
static int save_activate(struct ssx3_ui_context *u,int *error)
{
 struct replay_save_context *s=(void *)u;struct ssx3_save_context_base *b=&s->base;*error=0;
 if(s->error){*error=s->error;return 0;}
 if(!b->process||s->retirement){*error=EINVAL;return 0;}
 if(!s->activation){enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(u->engine,&b->screen,u,ssx3_ui_name_id("119Save Replay"),b->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=u->engine->native_error?u->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENODATA;goto fail;}s->activation=1;}
 if(s->activation==1){static const uint16_t empty[]={0};
  if(ssx3_ui_event_enqueue(&b->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto fail;}
  if(!save_text(b,"1percentage",empty,0,error)||!save_visible(b,"title_Save Replay",!s->records,error)||!save_visible(b,"title_Save Records",s->records,error)||!save_visible(b,"helptext01",s->records,error)||!save_text(b,"Memory card info",empty,0,error))goto fail;
  if(s->records)for(unsigned i=2;i<=4;i++){char name[32];snprintf(name,sizeof name,"%umemory card",i);
   struct ssx3_ui_object *row=save_node(b,name,error);if(!row)goto fail;row->flags|=0x20u;ssx3_ui_object_set_visible(row,0);
   snprintf(name,sizeof name,"%u",i);if(!save_visible(b,name,0,error))goto fail;}
  s->activation=2;
 }
 if(s->activation==2){struct ssx3_ui_screen *dark=NULL;enum ssx3_ui_engine_status status=ssx3_ui_engine_open_screen(u->engine,&dark,u,ssx3_ui_name_id("OV_darkblue"),b->process->ui_object_initial);
  if(status!=SSX3_UI_ENGINE_OK){*error=u->engine->native_error?u->engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:ENODATA;goto fail;}
  if(ssx3_ui_event_enqueue(&dark->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto fail;}s->activation=3;}
 if(s->activation==3&&s->records)s->activation=4;
 if(s->activation==3){struct ssx3_game_view_process *camera=&s->game->process->camera;
  if(camera->frame_stack_index<0||camera->frame_stack_index>=7){*error=ERANGE;goto fail;}
  ++camera->frame_stack_index;camera->frame_stack[camera->frame_stack_index]=2;camera->frame_flags=camera->frame_flag_table[2];s->stack_owned=1;s->activation=4;}
 if(s->activation==4){int32_t state=0;int e=ssx3_native_gameplay_viewport_state(s->game,&state);if(e){*error=e;goto fail;}
  if(state){e=ssx3_native_gameplay_viewport_reset(s->game);if(e){*error=e;goto fail;}b->game_viewport_resume=state==1||state==3;}s->activation=5;}
 if(s->activation==5){if(!save_hud(s,3,error))goto fail;b->game_hud_inhibited=1;s->activation=6;}return 1;
fail:s->error=*error?*error:EIO;return 0;
}
static int save_pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *u,int *consumed,int *error)
{
 struct replay_save_context *s=(void *)u;struct ssx3_save_context_base *b=&s->base;*consumed=0;*error=0;if(s->error){*error=s->error;return 0;}if(b->flag_46c==1)return 1;int active=0;const char *name;
 if(!ssx3_native_ui_input_action(input,0x74,&active)){*error=EIO;return 0;}
 if(active){b->flag_499=1;name="left arr";}else{if(!ssx3_native_ui_input_action(input,0x75,&active)){*error=EIO;return 0;}if(!active)return 1;b->flag_498=1;name="right arr";}
 *consumed=1;if(b->screen){const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&b->screen->actions,ssx3_ui_name_id(name));
  if(action&&action->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&b->screen->events,action->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}}return 1;
}
static int save_query(struct ssx3_ui_context *u,struct ssx3_ui_object *o,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)u;(void)o;(void)index;*error=0;*answer=code==8||code==9?0x100u:0x101u;return 1;}
static int save_notice(struct ssx3_ui_context *u,struct ssx3_ui_object *o,uint32_t code,int *error)
{
 struct replay_save_context *s=(void *)u;struct ssx3_save_context_base *b=&s->base;*error=0;s->waiting=0;
 if(s->error){*error=s->error;return 0;}
 if(!o||(b->flag_46c&&!s->notice_stage)||code<5||code>7)return 1;if(!ssx3_save_context_ensure_manager(b,error))return 0;
 struct ssx3_native_save_manager *m=b->manager;int e;
 if(code==6){if(b->dialog_phase==6)return 1;b->flag_493=1;
  if(b->dialog_phase<=2){e=ssx3_native_save_manager_dispatch(m,0);if(e){*error=e;return 0;}}b->dialog_phase=6;return 1;}
 if(b->dialog_phase==6)return 1;if(m->selected_device>=9){*error=EINVAL;return 0;}
 unsigned status=m->device_status[m->selected_device];if(status==1||status==4||status==7)return 1;
 if(o->command>=(s->records?1u:4u)){*error=ERANGE;return 0;}b->selected_index=o->command;m->selected=o->command;
 if(code==7){if(b->dialog_phase!=1||!m->entries[o->command].name[0])return 1;
  b->dialog_phase=4;b->flag_46c=1;e=ssx3_native_save_manager_set_mode(m,0);if(e){*error=e;return 0;}e=ssx3_native_save_manager_dispatch(m,0x18);if(e){*error=e;return 0;}return 1;}
 if(!s->notice_stage){b->flag_46c=1;s->notice_stage=1;}
 if(s->notice_stage==1){if(b->replay_session){int done=0,ok=ssx3_autoload_context_replay_capture_retire(b,&done,error);
   if(!done){s->waiting=save_capture_wait(s);if(s->waiting){*error=EBUSY;return 0;}return save_failure(s,*error,error);}
   if(!ok)return save_failure(s,*error,error);}s->notice_stage=2;}
 if(s->notice_stage==2){e=ssx3_native_save_manager_set_save_kind(m,s->records?SSX3_SAVE_MANAGER_SETTINGS:SSX3_SAVE_MANAGER_REPLAY,-1);if(e){*error=e;return 0;}
  b->flag_491=1;b->flag_46c=1;b->dialog_phase=3;s->notice_stage=0;}
 return 1;
}
static int save_parent(struct ssx3_ui_context *u,struct ssx3_ui_context *child,uint32_t event,int *error)
{return ssx3_save_context_parent_notify((void *)u,child,event,error);}
static int save_parent_operation(struct ssx3_ui_context *u,struct ssx3_ui_context *child,uint32_t event,int *complete,int *error)
{
 struct replay_save_context *s=(void *)u;struct ssx3_save_context_base *b=&s->base;
 *complete=0;*error=0;s->waiting=0;int first=0;
 if(!s->records&&event==22&&b->popup_code==5){int done=0,ok=ssx3_autoload_context_replay_capture_retire(b,&done,error);
  if(!done){s->waiting=save_capture_wait(s);if(s->waiting){*error=0;return 1;}return save_failure(s,*error,error);}
  if(!ok){first=*error?*error:EIO;if(!s->error)s->error=first;}}
 if(!ssx3_save_context_parent_notify(b,child,event,error))return save_failure(s,*error,error);
 *complete=1;*error=first;return !first;
}
static int save_defer_menu(struct ssx3_ui_context *u,struct ssx3_ui_menu *menu,struct ssx3_ui_object *item,unsigned action,int *error)
{
 struct replay_save_context *s=(void *)u;if(!s->notice_stage||!s->waiting||s->error||u->input_pending||!menu||!item||!menu->selected)return 0;
 s->pending_menu=menu;s->pending_item=item;s->pending_selected=menu->selected;s->pending_action=action;s->pending_index=menu->selected_index;s->pending_window=menu->window_start;
 u->input_pending=1;*error=0;return 1;
}
static int save_resume_menu(struct ssx3_ui_context *u,int *complete,int *error)
{
 struct replay_save_context *s=(void *)u;*complete=0;*error=0;s->waiting=0;
 if(s->error){*error=s->error;return 0;}
 if(s->pending_menu){struct ssx3_ui_menu *menu=s->pending_menu;
  if(menu->selected!=s->pending_selected||menu->selected_index!=s->pending_index||menu->window_start!=s->pending_window||s->pending_index<s->pending_window)return save_failure(s,EINVAL,error);
  struct ssx3_ui_object *item=menu->group.first;for(unsigned n=s->pending_index-s->pending_window;n&&item;n--)item=item->next;
  if(item!=s->pending_item)return save_failure(s,EINVAL,error);
  if(!ssx3_ui_menu_action(menu,s->pending_action,error)){
   if(s->waiting&&(*error==EBUSY||*error==EAGAIN)){*error=0;return 1;}return save_failure(s,*error,error);}
  s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;
 }
 if(!ssx3_save_context_base_resume_update(&s->base,error)){
  if((*error==EBUSY||*error==EAGAIN)&&save_owner_wait(s)){s->waiting=1;*error=0;return 1;}return save_failure(s,*error,error);}
 *complete=1;return 1;
}
static int save_update_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *u)
{
 struct replay_save_context *s=(void *)u;int error=0;s->waiting=0;
 if(s->error){u->engine->native_error=s->error;return 0;}
 if(ssx3_save_context_base_update(&s->base,input,&error))return 1;
 if((error==EBUSY||error==EAGAIN)&&save_owner_wait(s)){
  s->waiting=1;u->input_pending=1;u->input_controller=0xff;return 1;}
 if(!s->error)s->error=error?error:EIO;u->engine->native_error=s->error;return 0;
}
static void save_retire_child(struct replay_save_context *s,int operation,int cleanup)
{
 if(operation&&!s->cancellation.operation_error)s->cancellation.operation_error=operation;
 if(cleanup&&!s->cancellation.cleanup_error)s->cancellation.cleanup_error=cleanup;
 if(cleanup&&!s->retire_error)s->retire_error=cleanup;
}
static int save_retire_wait(struct replay_save_context *s,int *error,int native,int cleanup)
{
 if(cleanup&&native!=EBUSY&&native!=EAGAIN&&native)save_retire_child(s,0,native);
 *error=native?native:EBUSY;return 0;
}
static int save_deactivate_operation(struct ssx3_ui_context *u,int argument,int *done,int *error)
{
 (void)argument;struct replay_save_context *s=(void *)u;struct ssx3_save_context_base *b=&s->base;*done=0;*error=0;s->waiting=0;
 if(s->error&&!s->cancellation.operation_error)s->cancellation.operation_error=s->error;
 if(s->aborting&&s->resume_retained){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_native_replay_timeline_begin_abort_continue(s->game->replay,s->game,s,&child);save_retire_child(s,child.operation_error,child.cleanup_error);
  if(!child.completed)return save_retire_wait(s,error,e,0);s->resume_retained=0;}
 if(!s->retirement)s->retirement=1;
 if(s->retirement==1){if(b->replay_session){struct ssx3_native_save_retirement child={0};
   int e=ssx3_autoload_context_replay_capture_retire_continue(b,&child);save_retire_child(s,child.operation_error,child.cleanup_error);
   if(!child.completed){s->waiting=save_capture_wait(s);if(s->waiting)return 1;return save_retire_wait(s,error,e,0);}}
  s->retirement=2;}
 if(s->retirement==2){if(s->stack_owned){struct ssx3_game_view_process *camera=&s->game->process->camera;
   if(camera->frame_stack_index<=0||camera->frame_stack_index>=8||camera->frame_stack[camera->frame_stack_index]!=2)return save_retire_wait(s,error,EINVAL,1);
   int32_t next=camera->frame_stack[camera->frame_stack_index-1];if(next<0||next>=13)return save_retire_wait(s,error,ERANGE,1);
   --camera->frame_stack_index;camera->frame_flags=camera->frame_flag_table[next];s->stack_owned=0;}s->retirement=3;}
 if(s->retirement==3){
  if(s->aborting&&b->popup&&!ssx3_autoload_popup_abort_gameplay(&b->popup,error))return save_retire_wait(s,error,*error,1);
  if(b->process){struct ssx3_native_save_retirement child={0};int e=ssx3_save_context_base_close_screens_continue(b,&child);
   save_retire_child(s,child.operation_error,child.cleanup_error);
   if(!child.completed){if((e==EBUSY||e==EAGAIN)&&save_owner_wait(s)){s->waiting=1;return 1;}return save_retire_wait(s,error,e,0);}
  }else {ssx3_ui_context_close_screens(u);b->screen=NULL;b->ui_update_stage=0;}
  s->notice_stage=0;s->pending_menu=NULL;s->pending_item=s->pending_selected=NULL;
  if(u->engine->pending_primary==u)u->engine->pending_primary=NULL;u->input_pending=0;s->retirement=4;
 }
 if(s->retirement==4){if(!s->aborting&&!s->records){int e=ssx3_native_replay_timeline_begin_owned(s->game->replay,s->game,s,NULL,0,0,7);
   s->resume_retained=ssx3_native_replay_timeline_begin_retained(s->game->replay,s->game,s);
   if(e){if((e==EBUSY||e==EAGAIN)&&ssx3_native_replay_timeline_begin_pending(s->game->replay,s->game,s)){s->waiting=1;return 1;}
    if(!s->error)s->error=e;save_retire_child(s,e,0);*error=e;return 0;}}s->retirement=5;}
 *done=1;*error=s->cancellation.operation_error?s->cancellation.operation_error:s->cancellation.cleanup_error;return !*error;
}
static int save_close(struct ssx3_ui_context *u,int *error)
{
 int done=0,ok=save_deactivate_operation(u,0,&done,error);if(done){*error=0;return 1;}return ok&&done;
}
static int save_destroy(struct ssx3_ui_context_owner *allocation,struct ssx3_ui_context *u)
{
 struct replay_save_context *s=(void *)u;struct ssx3_save_context_base *b=&s->base;if(allocation!=&b->allocation_owner||u->registered)return 0;
 int error=0;if(b->process&&(b->manager||b->process->save_context==b)&&!ssx3_save_context_base_close_screens(b,&error))return 0;
 if(b->process&&b->process->save_context==b)b->process->save_context=NULL;
 ssx3_ui_context_close(u);int e=ssx3_native_gameplay_viewport_release_child(s->game);if(e){if(!s->cancellation.cleanup_error)s->cancellation.cleanup_error=e;if(!s->retire_error)s->retire_error=e;return 0;}free(b->prepared_write);free(s);return 1;
}
static const struct ssx3_ui_context_ops replay_save_ops={
 .pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=save_activate,.transition=ssx3_save_context_ui_transition,
 .apply_activation=ssx3_save_context_ui_apply,.poll_deactivation=ssx3_save_context_ui_poll,.deactivate_operation=save_deactivate_operation,.close_screens=save_close,
 .parent_notify=save_parent,.parent_notify_operation=save_parent_operation,.update_input=save_update_input,
 .defer_menu_action=save_defer_menu,.resume_menu_action=save_resume_menu,.handle_command=ssx3_save_context_ui_command,.draw=ssx3_save_context_ui_draw,
 .pre_screen_input=save_pre_input,.menu_query=save_query,.menu_notify=save_notice,.configure_node=save_configure
};
static const struct ssx3_ui_context_ops records_save_ops={
 .pause_allowed=ssx3_gameplay_context_pause_allowed,.activate=save_activate,.transition=ssx3_save_context_ui_transition,
 .apply_activation=ssx3_save_context_ui_apply,.poll_deactivation=ssx3_save_context_ui_poll,.deactivate_operation=save_deactivate_operation,.close_screens=save_close,
 .parent_notify=save_parent,.parent_notify_operation=save_parent_operation,.update_input=save_update_input,
 .defer_menu_action=save_defer_menu,.resume_menu_action=save_resume_menu,.handle_command=ssx3_save_context_ui_command,.draw=ssx3_save_context_ui_draw,
 .pre_screen_input=save_pre_input,.menu_query=save_query,.menu_notify=save_notice,.configure_node=save_configure
};
int ssx3_gameplay_replay_save_is_context(const struct ssx3_ui_context *u)
{return u&&u->ops==&replay_save_ops;}
int ssx3_gameplay_records_save_is_context(const struct ssx3_ui_context *u)
{return u&&u->ops==&records_save_ops;}
static int save_is_context(const struct ssx3_ui_context *u)
{return ssx3_gameplay_replay_save_is_context(u)||ssx3_gameplay_records_save_is_context(u);}
int ssx3_gameplay_replay_save_owns_context(const struct ssx3_native_gameplay_state *g,const struct ssx3_ui_context *u)
{for(;u;u=u->parent)if(ssx3_gameplay_replay_save_is_context(u))return ((const struct replay_save_context *)u)->game==g;return 0;}
int ssx3_gameplay_records_save_owns_context(const struct ssx3_native_gameplay_state *g,const struct ssx3_ui_context *u)
{for(;u;u=u->parent)if(ssx3_gameplay_records_save_is_context(u))return ((const struct replay_save_context *)u)->game==g;return 0;}
static int save_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out,unsigned records)
{
 if(!g||!g->constructed||!g->process||!g->ui||!out)return EINVAL;
 if(!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->replay_restore_scope&&!ssx3_replay_restore_scope_current(g))return EBUSY;
 struct replay_save_context *s=(void *)*out;
 if(s&&(!save_is_context(&s->base.fe.base)||s->game!=g||s->records!=records))return EINVAL;
 if(!s){int e=ssx3_native_gameplay_viewport_retain_child(g);if(e)return e;s=calloc(1,sizeof *s);if(!s){ssx3_native_gameplay_viewport_release_child(g);return ENOMEM;}
  s->game=g;s->records=records;ssx3_fe_ui_context_construct(&s->base.fe,g->ui);s->base.fe.base.ops=records?&records_save_ops:&replay_save_ops;s->base.fe.base.allocation_owner=&s->base.allocation_owner;
  s->base.fe.base.destroy_allocation=save_destroy;*out=&s->base.fe.base;}
 if(s->error)return s->error;if(s->retirement)return EINVAL;
 if(!s->construction){int error=0;if(!ssx3_save_context_base_construct_gameplay(&s->base,g,records?2:1,1,&save_derived,&error)){s->error=error?error:EIO;
  fprintf(stderr,"REPLAY_SAVE_CONSTRUCTION_FAILURE records=%u error=%d admission=%u manager=%u device=%u\n",records,s->error,s->base.admission_phase,s->base.manager!=NULL,g->process->frontend&&g->process->frontend->save_device!=NULL);return s->error;}
  s->base.fe.base.identity=records?19:18;s->base.fe.base.ops=records?&records_save_ops:&replay_save_ops;s->construction=1;}
 if(!s->base.fe.base.registered){s->base.fe.base.state_flags=(uint16_t)((s->base.fe.base.state_flags&0xc1ffu)|0x100u);
  enum ssx3_ui_engine_status status=ssx3_ui_engine_register_ordinary(g->ui,&s->base.fe.base,0,0);if(status!=SSX3_UI_ENGINE_OK){s->error=status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL;return s->error;}}
 return 0;
}
int ssx3_gameplay_replay_save_open(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out)
{return save_open(g,out,0);}
int ssx3_gameplay_records_save_register(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **out)
{return save_open(g,out,1);}
int ssx3_gameplay_replay_save_pending(const struct ssx3_ui_context *u)
{
 if(!save_is_context(u))return 0;const struct replay_save_context *s=(const void *)u;
 return !s->error&&!s->retire_error&&s->waiting;
}
int ssx3_gameplay_replay_save_retire_continue(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *u,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!u||!save_is_context(u)||((struct replay_save_context *)u)->game!=g)return EINVAL;
 if(!g->process||!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 if(g->replay_restore_scope&&!ssx3_replay_restore_scope_current(g))return EBUSY;
 struct replay_save_context *s=(void *)u;s->aborting=1;int error=0,done=0;
 (void)save_deactivate_operation(u,0,&done,&error);*out=s->cancellation;if(!done)return error?error:EBUSY;
 if(u->engine->pending_primary==u)u->engine->pending_primary=NULL;u->retirement_deactivate_pending=0;
 if(!ssx3_ui_context_retire(u)){*out=s->cancellation;return out->cleanup_error?out->cleanup_error:EBUSY;}out->completed=1;return out->cleanup_error;
}
int ssx3_gameplay_replay_save_retire(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *u,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_gameplay_replay_save_retire_continue(g,u,&out);*completed=out.completed;
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}
int ssx3_gameplay_records_save_abort_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->ui||!g->process||!g->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct ssx3_ui_context *c=g->ui_frame.retire_context;
 if(c&&!ssx3_gameplay_records_save_owns_context(g,c))c=NULL;
 if(!c){c=g->ui->first_primary_context;while(c&&!ssx3_gameplay_records_save_owns_context(g,c))c=c->next;}
 if(!c){c=g->ui->pending_primary;if(c&&!ssx3_gameplay_records_save_owns_context(g,c))c=NULL;}
 if(c){while(c&&!ssx3_gameplay_records_save_is_context(c))c=c->parent;}
 else {for(c=g->ui->first_retiring_context;c;c=c->retiring_next)if(ssx3_gameplay_records_save_is_context(c)&&((struct replay_save_context *)c)->game==g)break;}
 if(!c){out->completed=1;return 0;}
 if(g->ui_frame.retire_context&&!ssx3_gameplay_records_save_owns_context(g,g->ui_frame.retire_context))return EBUSY;
 g->ui_frame.retire_context=c;int e=ssx3_gameplay_replay_save_retire_continue(g,c,out);
 if(out->completed)g->ui_frame.retire_context=NULL;return e;
}
