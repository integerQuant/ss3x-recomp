#include "scripts/world/process.h"
#include "scripts/world/missions.h"
#include "scripts/world/challenge_sound.h"
#include "scripts/world/vm.h"
#include "gameplay/world/game_world_parent.h"
#include "grid/resources/metadata_parent.h"
#include "grid/actors/script_actor_ops.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "gameplay/course/course_input.h"
#include "frontend/startup/owner.h"
#include "services/game/game_music.h"
#include "audio/gameplay/sound_player_special.h"
#include "audio/process/sound_process.h"
#include "grid/world/world.h"
#include "scene/assets/world_resource_slots.h"
#include "services/process/actor.h"
#include "services/process/process_callbacks.h"
#include "grid/objects/object.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "gameplay/metrics/number.h"
#include <errno.h>
#include <limits.h>
#include <string.h>
void ssx3_wscript_process_initialize_queue(struct ssx3_wscript_process *p)
{
 p->frame_cancel=(struct ssx3_runtime_cancel){0};p->challenge_failure_cancel=(struct ssx3_runtime_cancel){0};
 memset(p->events,0,sizeof p->events);p->event_count=0;
 p->frame_transition=0;p->frame_transition_subject=-1;p->frame_transition_error=0;p->frame_transition_stage=0;p->challenge_ui_error=0;p->challenge_ui_stage=0;p->challenge_ui_stack_pending=0;
 memset(&p->challenge_failure,0,sizeof p->challenge_failure);memset(&p->cancel_sound,0,sizeof p->cancel_sound);
 p->frame_transition_section=p->frame_transition_record=0;p->frame_transition_player_owned=0;
 memset(&p->challenge_messages,0,sizeof p->challenge_messages);
 memset(p->frame_flags,0,sizeof p->frame_flags);p->frame_flag_arguments[0][0]=0;p->frame_flag_arguments[0][1]=-1;p->frame_flag_arguments[1][0]=p->frame_flag_arguments[1][1]=0;p->frame_flag_arguments[3][0]=-1;p->frame_flag_arguments[3][1]=0;p->frame_flag_arguments[4][0]=p->frame_flag_arguments[4][1]=0;p->frame_constructed=1;
}
static int frame_object(struct ssx3_grid_world *world,uint32_t selector,struct ssx3_grid_object **out)
{
 unsigned category=selector&255u;size_t index=selector>>8;
 struct ssx3_world_resource_collection *c;
 *out=NULL;
 if(category==255u)c=world->shared;
 else {if(!world->categories||category>=world->category_count)return ENODATA;c=world->categories[category];}
 if(!c)return 0;
 if(!c->slots[3]||index>=c->count[3]||c->slots[3][index].empty)return ENODATA;
 *out=c->slots[3][index].object;return 0;
}
struct hud_height_call {struct ssx3_wscript_process *p;struct ssx3_native_gameplay_state *g;float value;int error;};
static void hud_height_on_source(void *arg)
{
 struct hud_height_call *c=arg;struct ssx3_wscript_process *p=c->p;struct ssx3_native_gameplay_state *g=c->g;
 if(g->wscript_queue!=p||!p->frame_constructed){c->error=ENODATA;return;}
 if(!p->frame_flags[3]){c->value=0.0f;return;}
 if(!p->actor_services||!p->actor_services->world||!g->players){c->error=ENODATA;return;}
 uint32_t key;memcpy(&key,&p->frame_flag_arguments[3][0],4);struct ssx3_grid_object *object=NULL;
 c->error=frame_object(p->actor_services->world,key,&object);if(c->error)return;
 int32_t n=p->frame_flag_arguments[3][1];struct ssx3_player_manager *m=g->players;
 if(!object||object->retired||n<0||n>=m->player_count||n>=6||!m->players[n]){c->error=ENODATA;return;}
 struct ssx3_player *player=m->players[n];if(player->manager_owner!=m){c->error=EINVAL;return;}
 float height=ssx3_native_original_sub_f32(player->motion.position[2],object->draw.lighting_subject.transform[14]);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(height,0.0f);
 c->value=(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER)?height:0.0f;
}
int ssx3_wscript_hud_height(struct ssx3_wscript_process *p,struct ssx3_native_gameplay_state *g,float *out)
{
 if(!p||!g||!out||!g->process||!g->process->callbacks||!g->process->callbacks->actor)return EINVAL;
 struct hud_height_call c={p,g,0.0f,0};int native_error=0;
 int ok=ssx3_native_actor_call(g->process->callbacks->actor,hud_height_on_source,&c,&native_error);
 if(!ok)return native_error?native_error:EIO;if(c.error)return c.error;*out=c.value;return 0;
}
int ssx3_wscript_process_frame(struct ssx3_wscript_process *p,struct ssx3_grid_world *world)
{
 if(p&&p->frame_cancel.active)return EBUSY;
 if(!p||!world||!world->world||world->closing||!p->frame_constructed||p->event_count<0||p->event_count>32)return EINVAL;
 if(p->challenge_failure.stage&&p->frame_transition!=4)return p->challenge_failure.error?p->challenge_failure.error:EBUSY;
 if(p->cancel_sound.stage&&!((p->frame_transition==3||p->frame_transition==4)&&p->frame_transition_stage==2)&&!(p->frame_transition==4&&p->challenge_failure.stage))return p->cancel_sound.error?p->cancel_sound.error:EBUSY;
 if(p->mission_frame.error)return p->mission_frame.error;
 if(p->frame_transition_error)return p->frame_transition_error;
 if(p->vm_continuation){
  if(!p->mission_frame.active||(p->mission_frame.stage!=1&&p->mission_frame.stage!=2&&p->mission_frame.stage!=3)||!p->mission_frame.node)return EINVAL;
  unsigned resumed_stage=p->mission_frame.stage;struct ssx3_wscript_mission_node *resumed_node=p->mission_frame.node;
  struct ssx3_wscript_mission_node *saved_current=p->mission_current;p->mission_current=resumed_node;
  int resumed=ssx3_wscript_vm_resume(p);p->mission_current=saved_current;if(resumed==EBUSY&&p->vm_continuation)return EBUSY;
  if(resumed){p->mission_frame.error=resumed;return resumed;}
  if(resumed_stage==2&&resumed_node->state==2){
   /* 168800 continues after the completed child update; never replay its
    * VM prefix. The parent update runs only if that child left it active. */
   p->mission_current=resumed_node;
   int parent=ssx3_wscript_execute_mission_program(p,resumed_node,&resumed_node->definition.handlers[1]);
   if(parent){p->mission_frame.error=parent;return parent;}
  }
  if(resumed_stage==3){
   if(resumed_node->activation_stage==1)resumed_node->activation_stage=2;
   else if(resumed_node->activation_stage==3){resumed_node->activation_stage=0;p->mission_frame.node=NULL;p->mission_frame.index=0;}
   else {p->mission_frame.error=EINVAL;return EINVAL;}
  }else {p->mission_current=NULL;p->mission_frame.node=p->mission_frame.next;
   if(resumed_stage==1&&!p->mission_frame.node){p->current_object=NULL;++p->mission_frame.index;}}
 }

 if(p->mission_current||p->mission_child_current||p->vm_depth||
    (p->current_object&&!p->mission_frame.active))return ENOTSUP;
 if(!p->mission_frame.active){
  if(p->frame_transition){if(p->frame_transition<1||p->frame_transition>6){p->frame_transition_error=ENOTSUP;return ENOTSUP;}
   int transition_error=p->frame_transition==1?ssx3_wscript_challenge_start_frame(p):ssx3_wscript_challenge_resume_frame(p);
   if(transition_error){
    struct ssx3_native_game_process_context *transition_process=p->actor_services?p->actor_services->process:NULL;
    if((transition_error==EBUSY||transition_error==EAGAIN)&&p->frame_transition==5&&
       transition_process&&ssx3_native_gameplay_course_input_operation_pending(transition_process->gameplay))return transition_error;
    /* 167FE0 case1 Sound is outside the VM; only its real retained child
     * can be resumed without replaying an authored VM prefix. */
    if(transition_error==EBUSY&&((p->frame_transition==1&&p->frame_transition_stage==2)||(p->frame_transition==2&&p->frame_transition_stage==2))){
     struct ssx3_native_game_process_context *pc=p->actor_services?p->actor_services->process:NULL;
     struct ssx3_native_sound_context *sound=pc&&pc->frontend&&pc->frontend->audio?pc->frontend->audio->owner:NULL;
     if(sound&&sound->challenge_sound.stage&&!sound->challenge_sound.error)return EBUSY;
    }
    if(transition_error==EBUSY&&p->frame_transition==4&&p->challenge_failure.stage&&!p->challenge_failure.error)return EBUSY;
    if(transition_error==EBUSY&&(p->frame_transition==3||p->frame_transition==4)&&p->frame_transition_stage==2&&!p->cancel_sound.error)return EBUSY;
    p->frame_transition_error=transition_error;return transition_error;
   }
   p->frame_transition=0;p->frame_transition_subject=-1;}
  p->frame_transition=0;p->frame_transition_subject=-1;memset(p->frame_flags,0,sizeof p->frame_flags);
  p->mission_frame.active=1;p->mission_frame.stage=3;
 }
 int e=0;
 while(p->mission_frame.stage==3&&(p->mission_frame.node||p->mission_pending)){
  if(!p->mission_frame.node){
   struct ssx3_wscript_mission_node *node=p->mission_pending;p->mission_pending=node->next;
   node->next=p->mission_standby;p->mission_standby=node;p->mission_frame.node=node;p->mission_frame.index=0;
  }
  struct ssx3_wscript_mission_node *node=p->mission_frame.node;
  struct ssx3_wscript_mission_node *saved=p->mission_current;p->mission_current=node;
  if(!p->mission_frame.index){
   if(node->is_challenge){
    struct ssx3_native_game_process_context *pc=p->actor_services?p->actor_services->process:NULL;
    struct ssx3_player_manager *players=pc&&pc->gameplay?pc->gameplay->players:NULL;
    int selected=p->selected_player;
    if(!players||selected<0||selected>=players->player_count||selected>=6||!players->players[selected]||!players->players[selected]->metrics)e=ENODATA;
    else {int32_t slot;e=ssx3_rider_metrics_hud_number(players->players[selected]->metrics,0x1a,0,1.0f,0,&slot);}
   }
   if(!e)p->mission_frame.index=1;
  }
  if(!e)e=ssx3_wscript_mission_activate(p,node);
  p->mission_current=saved;if(e)goto fail;
  p->mission_frame.node=NULL;p->mission_frame.index=0;
 }
 if(p->mission_frame.stage==3){
  for(int i=0;i<p->event_count;i++)if(!((unsigned)p->events[i].kind&0xffffu)){
   struct ssx3_grid_object *object;e=frame_object(world,p->events[i].value.object_handle,&object);if(e)goto fail;}
  memcpy(p->mission_frame.events,p->events,sizeof p->events);p->mission_frame.count=p->event_count;p->event_count=0;
  p->mission_frame.index=0;p->mission_frame.stage=1;
 }
 while(p->mission_frame.stage==1&&p->mission_frame.index<p->mission_frame.count){
  const struct ssx3_wscript_event *event=&p->mission_frame.events[p->mission_frame.index];
  if(!p->mission_frame.node){
   if(!((unsigned)event->kind&0xffffu)){e=frame_object(world,event->value.object_handle,&p->current_object);if(e)goto fail;}
   p->mission_frame.node=p->mission_active;
   if(!p->mission_frame.node){p->current_object=NULL;++p->mission_frame.index;continue;}
  }
  struct ssx3_wscript_mission_node *node=p->mission_frame.node;
  p->mission_frame.next=node->next;p->mission_current=node;
  if((unsigned)event->kind&0x20000u){e=ssx3_wscript_mission_dispatch_event(p,node,event,0);if(e)goto fail;}
  if((unsigned)event->kind&0x10000u){e=ssx3_wscript_mission_dispatch_event(p,node,event,1);if(e)goto fail;}
  p->mission_current=NULL;p->mission_frame.node=p->mission_frame.next;
  if(!p->mission_frame.node){p->current_object=NULL;++p->mission_frame.index;}
 }
 if(p->mission_frame.stage==1){p->mission_frame.stage=2;p->mission_frame.node=p->mission_active;}
 while(p->mission_frame.stage==2&&p->mission_frame.node){
  struct ssx3_wscript_mission_node *node=p->mission_frame.node;p->mission_frame.next=node->next;p->mission_current=node;
  e=ssx3_wscript_mission_update(p,node);if(e)goto fail;
  p->mission_current=NULL;p->mission_frame.node=p->mission_frame.next;
 }
 memset(&p->mission_frame,0,sizeof p->mission_frame);p->current_trick=NULL;p->current_object=NULL;p->mission_current=NULL;return 0;
fail:if(e==EBUSY&&p->vm_continuation)return EBUSY;p->mission_frame.error=e;return e;
}
/* Abort abandons only the already-snapshotted VM continuation. Its actual
 * effects and queued-after-snapshot events remain with their real owners. */
int ssx3_wscript_process_frame_abort_continue(struct ssx3_wscript_process *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p)return EINVAL;
 struct ssx3_runtime_cancel *c=&p->frame_cancel;
 ssx3_runtime_cancel_begin(c,p->mission_frame.error?p->mission_frame.error:p->frame_transition_error);
 if(c->cursor==0&&!p->mission_frame.active&&!p->frame_transition_error&&!p->frame_transition_stage&&!p->challenge_failure.stage&&!p->cancel_sound.stage&&!p->vm_continuation&&!p->challenge_failure_cancel.active&&!p->playback_request.stage&&
    !(p->actor_services&&p->actor_services->process&&ssx3_native_gameplay_course_input_operation_active(p->actor_services->process->gameplay))){
  p->frame_transition=0;p->frame_transition_subject=-1;return ssx3_runtime_cancel_complete(c,out);
 }
 if(p->vm_depth||(p->current_object&&!p->mission_frame.active)||p->current_contact||p->current_impact)return ssx3_runtime_cancel_pending(c,out,EBUSY);
 struct ssx3_native_game_process_context *process=p->actor_services?p->actor_services->process:NULL;
 struct ssx3_native_sound_context *sound=process&&process->frontend&&process->frontend->audio?process->frontend->audio->owner:NULL;
 if(c->cursor==0){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_wscript_challenge_cancel_sound_abort_continue(p,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=1;}
 if(c->cursor==1){if(sound){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_challenge_abort_continue(sound,p,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}c->cursor=2;}
 if(c->cursor==2){if(sound){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_challenge_object_cue_abort_continue(sound,p,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}c->cursor=3;}
 if(c->cursor==3){ssx3_wscript_vm_abort(p);c->cursor=4;}
 if(c->cursor==4){if(p->challenge_failure.stage||p->challenge_failure_cancel.active){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_wscript_challenge_failure_abort_continue(p,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}c->cursor=5;}
 if(c->cursor==5){if(process&&process->gameplay&&process->gameplay->course){struct ssx3_sound_cancel_outcome child={0};
   int e=ssx3_native_gameplay_return_from_challenge_abort_continue(process->gameplay,&child);ssx3_runtime_cancel_join(c,&child);
   if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}c->cursor=6;}
 if(c->cursor==6){if(process&&ssx3_native_gameplay_course_input_operation_active(process->gameplay)){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_gameplay_course_input_abort_continue(process->gameplay,&child);
   ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}c->cursor=7;}
 if(p->mission_frame.stage==3&&p->mission_frame.node&&!p->mission_frame.node->activation_error)p->mission_frame.node->activation_error=ECANCELED;
 if(p->frame_transition_player_owned){p->selected_player=p->frame_transition_saved_player;p->frame_transition_player_owned=0;}
 p->frame_transition_section=p->frame_transition_record=0;memset(&p->playback_request,0,sizeof p->playback_request);
 p->current_trick=NULL;p->current_object=NULL;p->mission_current=NULL;p->mission_child_current=NULL;
 memset(&p->mission_frame,0,sizeof p->mission_frame);p->frame_transition_error=0;p->frame_transition_stage=0;p->frame_transition=0;p->frame_transition_subject=-1;
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_wscript_process_frame_abort(struct ssx3_wscript_process *p)
{
 if(!p||(!p->mission_frame.active&&!p->frame_transition&&!p->frame_transition_error&&!p->frame_transition_stage&&!p->challenge_failure.stage&&!p->cancel_sound.stage&&!p->frame_cancel.active))return EINVAL;
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_wscript_process_frame_abort_continue(p,&out);return out.operation_error?out.operation_error:e;
}

int ssx3_wscript_bind_map(struct ssx3_wscript_process *p,struct ssx3_game_world_map_process *map)
{
 if(!p||!map||!map->parent||p->map_process)return EINVAL;
 if(map->script_borrowers==UINT_MAX)return EOVERFLOW;
 ++map->script_borrowers;p->map_process=map;return 0;
}
int ssx3_wscript_unbind_map(struct ssx3_wscript_process *p)
{
 if(!p||!p->map_process||!p->map_process->script_borrowers)return EINVAL;
 if(p->course_reset_running||(p->course_reset_owner&&p->course_reset_owner!=p)||p->frame_cancel.active||p->challenge_failure_cancel.active||p->actor_services||p->actor_borrowers||p->playback_request.stage||p->vm_depth||p->vm_continuation||p->mission_frame.active||p->frame_transition||p->frame_transition_error||p->frame_transition_stage||p->challenge_ui_error||p->challenge_ui_stage||p->challenge_ui_stack_pending||p->challenge_failure.stage||p->cancel_sound.stage||p->challenge_enter_stage||p->mission_standby||p->mission_active||p->mission_pending||p->mission_current||p->mission_child_current||p->current_object||p->current_impact||p->current_contact)return EBUSY;
 ssx3_wscript_program_catalog_close(&p->programs);
 --p->map_process->script_borrowers;p->map_process=NULL;p->native67_error=0;return 0;
}
int ssx3_wscript_bind_actor_services(struct ssx3_wscript_process *p,const struct ssx3_grid_script_actor_services *s)
{
 if(!p||!p->map_process||!p->map_process->parent||!s||s->script!=p||!s->world||!s->scene||!s->actors||!s->render||!s->process||p->actor_services)return EINVAL;
 struct ssx3_game_world_parent *parent=p->map_process->parent;
 if(s->world!=&parent->grid.world||s->scene!=parent->spatial||s->render!=parent->grid.process)return EINVAL;
 if(s->object_pool&&(!s->process->gameplay||s->process->gameplay->dynamic_objects!=s->object_pool))return EINVAL;
 p->actor_services=s;return 0;
}
int ssx3_wscript_continuation_busy(const struct ssx3_wscript_process *p)
{return p&&(p->course_reset_running||(p->course_reset_owner&&p->course_reset_owner!=p)||p->frame_cancel.active||p->challenge_failure_cancel.active||p->playback_request.stage||p->vm_depth||p->vm_continuation||p->mission_frame.active||p->frame_transition||p->frame_transition_error||
 p->frame_transition_stage||p->challenge_ui_error||p->challenge_ui_stage||p->challenge_ui_stack_pending||p->challenge_failure.stage||p->cancel_sound.stage||p->challenge_enter_stage||p->course_exit_stage||
 (p->course_reset_stage&&p->course_reset_stage!=6));}
int ssx3_wscript_unbind_actor_services(struct ssx3_wscript_process *p)
{
 if(!p||!p->actor_services)return EINVAL;
 struct ssx3_native_game_process_context *process=p->actor_services->process;
 struct ssx3_native_gameplay_state *g=process?process->gameplay:NULL;
 int retiring=g&&g->wscript_queue==p&&g->module_stop_active&&g->retirement_quiesced&&g->loading_prefix&&
  g->loading_prefix->game==g&&g->loading_prefix->closing&&g->loading_prefix->close_stage==2;
 if(p->course_reset_running||(p->course_reset_owner&&p->course_reset_owner!=p)||p->frame_cancel.active||p->challenge_failure_cancel.active||p->paired_scope_borrowers||p->object_stop_borrowers||p->vm_depth||p->current_object||
    p->mission_frame.active||p->vm_continuation||p->frame_transition||p->frame_transition_error||p->frame_transition_stage||p->challenge_ui_error||p->challenge_ui_stage||p->challenge_ui_stack_pending||p->challenge_failure.stage||p->cancel_sound.stage||
    p->challenge_enter_stage||((p->mission_standby||p->mission_active||p->mission_pending)&&!retiring))return EBUSY;
 p->actor_services=NULL;return 0;
}
int ssx3_wscript_actor_acquire(struct ssx3_wscript_process *p)
{
 if(!p||!p->map_process||!p->map_process->parent)return EINVAL;
 if(p->actor_borrowers==UINT_MAX)return EOVERFLOW;++p->actor_borrowers;return 0;
}
int ssx3_wscript_actor_release(struct ssx3_wscript_process *p)
{if(!p||!p->actor_borrowers)return EINVAL;--p->actor_borrowers;return 0;}
int ssx3_wscript_execute_object_lane5(struct ssx3_wscript_process *p,struct ssx3_grid_object *object)
{
 if(!p||!object||!p->map_process||!p->map_process->parent)return EINVAL;
 p->current_object=object;uint32_t selector;
 int e=ssx3_grid_metadata_parent_select(&p->map_process->parent->metadata,object,5,&selector);
 if(!e&&selector!=UINT32_MAX)e=ssx3_wscript_execute_selected(p,selector);
 p->current_object=NULL;return e;
}
int ssx3_wscript_process_enqueue_trick(struct ssx3_wscript_process *p,const struct ssx3_rider_trick_code *code)
{
 if(!p||!code||p->event_count<0)return EINVAL;if(p->event_count>=32)return EOVERFLOW;
 struct ssx3_wscript_event *e=&p->events[p->event_count];
 e->kind=SSX3_WSCRIPT_TRICK;e->value.trick=*code;++p->event_count;return 0;
}
int ssx3_wscript_process_enqueue_player_reset(struct ssx3_wscript_process *p)
{
 if(!p||p->event_count<0)return EINVAL;if(p->event_count>=32)return EOVERFLOW;
 /*168840/169040 case5 does not expose the two stale Source stack words. */
 p->events[p->event_count++].kind=SSX3_WSCRIPT_PLAYER_RESET;return 0;
}
int ssx3_wscript_process_enqueue_jump(struct ssx3_wscript_process *p)
{
 if(!p||p->event_count<0)return EINVAL;if(p->event_count>=32)return EOVERFLOW;
 p->events[p->event_count++].kind=SSX3_WSCRIPT_JUMP;return 0;
}
int ssx3_wscript_process_enqueue_land(struct ssx3_wscript_process *p)
{
 if(!p||p->event_count<0)return EINVAL;if(p->event_count>=32)return EOVERFLOW;
 p->events[p->event_count++].kind=SSX3_WSCRIPT_LAND;return 0;
}

int ssx3_wscript_process_enqueue_wipeout(struct ssx3_wscript_process *o)
{
 if(!o||o->event_count<0)return EINVAL;if(o->event_count>=32)return EOVERFLOW;
 o->events[o->event_count++].kind=SSX3_WSCRIPT_WIPEOUT;return 0;
}

int ssx3_wscript_process_enqueue_object(struct ssx3_wscript_process *p,uint32_t handle)
{
 if(!p||p->event_count<0)return EINVAL;if(p->event_count>=32)return EOVERFLOW;
 struct ssx3_wscript_event *event=&p->events[p->event_count++];event->kind=SSX3_WSCRIPT_OBJECT;event->value.object_handle=handle;return 0;
}
/* 165840/1670F0 and 1658D0/167140: a present handler is selected again
 * with the actual object context before executing its retained program. */
static int object_event(struct ssx3_wscript_process *p,struct ssx3_grid_object *object,unsigned lane,int *handled)
{
 if(!p||!object||!handled||!p->map_process||!p->map_process->parent)return EINVAL;
 *handled=0;uint32_t selector;int e=ssx3_grid_metadata_parent_select(&p->map_process->parent->metadata,object,lane,&selector);
 if(e||selector==UINT32_MAX)return e;
 if(p->current_object)return EBUSY;
 p->current_object=object;e=ssx3_grid_metadata_parent_select(&p->map_process->parent->metadata,object,lane,&selector);
 if(!e&&selector!=UINT32_MAX)e=ssx3_wscript_execute_selected(p,selector);
 p->current_object=NULL;if(!e)*handled=1;return e;
}
int ssx3_wscript_object_exit(struct ssx3_wscript_process *p,struct ssx3_grid_object *object,int *handled)
{return object_event(p,object,3,handled);}
int ssx3_wscript_object_controller_finish(struct ssx3_wscript_process *p,struct ssx3_grid_object *object,int *handled)
{return object_event(p,object,4,handled);}

static void retire_category_run(struct ssx3_wscript_mission_node **head,uint32_t category)
{
 while(*head&&(uint32_t)(*head)->section==category){
  struct ssx3_wscript_mission_node *n=*head;*head=n->next;
  ssx3_wscript_mission_destroy(&n);
 }
 if(!*head)return;
 struct ssx3_wscript_mission_node **link=&(*head)->next;
 while(*link&&(uint32_t)(*link)->section==category){
  struct ssx3_wscript_mission_node *n=*link;*link=n->next;
  ssx3_wscript_mission_destroy(&n);
 }
}
int ssx3_wscript_retire_category(struct ssx3_wscript_process *p,uint32_t category)
{
 if(!p||!p->map_process||!p->map_process->parent)return EINVAL;
 struct ssx3_grid_metadata_parent *metadata=&p->map_process->parent->metadata;
 if(category>=50||!metadata->slots||category>=metadata->count)return ERANGE;
 if(p->vm_depth||p->mission_current||p->mission_child_current||p->current_object||p->object_stop_borrowers||p->paired_section_borrowers[category]||
    p->mission_frame.active||p->vm_continuation||p->frame_transition||p->frame_transition_error||p->frame_transition_stage||p->challenge_ui_error||p->challenge_ui_stage||p->challenge_ui_stack_pending||p->challenge_failure.stage||p->cancel_sound.stage||
    p->challenge_enter_stage||p->course_exit_stage||(p->course_reset_stage&&p->course_reset_stage!=6))return EBUSY;
 retire_category_run(&p->mission_standby,category);
 retire_category_run(&p->mission_active,category);
 retire_category_run(&p->mission_pending,category);
 int e=ssx3_world_section_maps_remove(&p->map_process->sections,category);if(e)return e;
 struct ssx3_grid_metadata *body=metadata->slots[category].value;
 if(body){e=ssx3_wscript_program_catalog_evict_metadata(&p->programs,body);if(e)return e;}
 return ssx3_grid_metadata_parent_remove(metadata,category);
}
