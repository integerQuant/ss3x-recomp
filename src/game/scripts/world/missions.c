#include "scripts/world/missions.h"
#include "scripts/world/process.h"
#include "gameplay/world/world_section_map.h"
#include "scripts/world/vm.h"
#include "services/process/game_process_context.h"
#include "services/saves/autosave.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course_input.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "frontend/mountain/map.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/state/lifecycle.h"
#include "replay/replay_owner.h"
#include "audio/process/sound_process.h"
#include "audio/gameplay/sound_player_special.h"
#include "gameplay/world/game_world_parent.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/resources/metadata_parent.h"
#include "services/process/process_callbacks.h"
#include "services/errors/diagnostics.h"
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "scripts/world/challenge_sound.h"
void ssx3_wscript_mission_lists_construct(struct ssx3_wscript_process *p)
{if(p)p->mission_standby=p->mission_active=p->mission_pending=NULL;}
int ssx3_wscript_mission_construct(struct ssx3_wscript_process *p,const struct ssx3_wscript_mission_definition *definition,int32_t section,int32_t challenge_id,int challenge,int pending,struct ssx3_wscript_mission_node **out)
{
 if(!p||!definition||!out||*out||definition->child_count>INT32_MAX)return EINVAL;
 if(definition->child_count&&(!definition->children||definition->child_count>SIZE_MAX/sizeof *definition->children))return EINVAL;
 struct ssx3_wscript_mission_node *node=calloc(1,sizeof *node);if(!node)return ENOMEM;
 node->definition=*definition;node->definition.children=NULL;memset(node->definition.handlers,0,sizeof node->definition.handlers);memset(node->definition.challenge_handlers,0,sizeof node->definition.challenge_handlers);
 if(definition->child_count){node->definition.children=calloc(definition->child_count,sizeof *definition->children);if(!node->definition.children){free(node);return ENOMEM;}}
 for(unsigned i=0;i<13;i++){node->definition.handlers[i]=definition->handlers[i];if(ssx3_wscript_mission_program_retain(&node->definition.handlers[i])){node->definition.handlers[i].owner=NULL;goto retain_failed;}}
 for(unsigned i=0;i<4;i++){node->definition.challenge_handlers[i]=definition->challenge_handlers[i];if(ssx3_wscript_mission_program_retain(&node->definition.challenge_handlers[i])){node->definition.challenge_handlers[i].owner=NULL;goto retain_failed;}}
 for(size_t i=0;i<definition->child_count;i++){struct ssx3_wscript_mission_child *c=&node->definition.children[i];*c=definition->children[i];memset(c->handlers,0,sizeof c->handlers);c->state=0;c->parent=node;
  for(unsigned j=0;j<13;j++){c->handlers[j]=definition->children[i].handlers[j];if(ssx3_wscript_mission_program_retain(&c->handlers[j])){c->handlers[j].owner=NULL;goto retain_failed;}}}
 node->section=section;node->current_child=(int32_t)definition->child_count;node->is_challenge=(uint8_t)(challenge!=0);node->challenge_id=challenge_id;
 struct ssx3_wscript_mission_node **head=pending?&p->mission_pending:&p->mission_standby;
 node->next=*head;*head=node;*out=node;return 0;
retain_failed:
 ssx3_wscript_mission_destroy(&node);return EOVERFLOW;
}
static int unlink_node(struct ssx3_wscript_mission_node **head,struct ssx3_wscript_mission_node *node)
{while(*head&&*head!=node)head=&(*head)->next;if(!*head)return 0;*head=node->next;return 1;}
void ssx3_wscript_mission_move_active(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node)
{if(!p||!node)return;unlink_node(&p->mission_standby,node);node->next=p->mission_active;p->mission_active=node;}
void ssx3_wscript_mission_move_standby(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node,int clear_selector)
{if(!p||!node)return;if(unlink_node(&p->mission_active,node)){node->next=p->mission_standby;p->mission_standby=node;}if(clear_selector)p->mission_selector=-1;}
int ssx3_wscript_missions_reset_selection(struct ssx3_wscript_process *p)
{
 if(!p||!p->frame_constructed)return EINVAL;
 if(p->vm_continuation||p->challenge_failure.stage)return EBUSY;
 if(p->mission_frame.active&&p->mission_active)return EBUSY;
 if(p->mission_selector!=-1&&(p->frame_transition_stage||p->frame_transition_error))return EBUSY;
 if(p->mission_selector!=-1){
  struct ssx3_wscript_mission_node *node=p->mission_active;
  while(node&&node->definition.source_kind!=p->mission_selector)node=node->next;
  if(node&&node->is_challenge){node->state=3;
   ssx3_wscript_mission_move_standby(p,node,0);ssx3_world_section_map_release(&node->runtime_values);}
  p->frame_transition=0;p->frame_transition_subject=-1;p->mission_selector=-1;
 }
 while(p->mission_active){struct ssx3_wscript_mission_node *node=p->mission_active;
  p->mission_active=node->next;node->state=0;node->next=p->mission_standby;p->mission_standby=node;}
 memset(&p->challenge_messages,0,sizeof p->challenge_messages);return 0;
}
int ssx3_wscript_mission_has_active_challenge(const struct ssx3_wscript_process *p)
{if(!p)return 0;for(const struct ssx3_wscript_mission_node *n=p->mission_active;n;n=n->next)if(n->is_challenge&&n->definition.challenge_kind==2)return 1;return 0;}
/* 167640/167730: programs borrow their native mission scope and the
 * mission's actual local map, or a real temporary map before activation. */
static int execute_scoped(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node,
 struct ssx3_wscript_mission_child *child,const struct ssx3_wscript_mission_program_ref *ref)
{
 if(!p||!node||!ref)return EINVAL;if(!ref->data)return 0;
 const struct ssx3_wscript_program *program=NULL;int e=ssx3_wscript_program_catalog_get(&p->programs,ref,&program);if(e)return e;
 struct ssx3_world_section_map *temporary=NULL,*map=node->runtime_values;
 if(!map){e=ssx3_world_section_map_open(&temporary,8);if(e)return e;map=temporary;}
 struct ssx3_wscript_mission_node *saved_node=p->mission_current;
 struct ssx3_wscript_mission_child *saved_child=p->mission_child_current;
 struct ssx3_grid_object *saved_object=p->current_object;
 if(child)p->mission_child_current=child;else p->mission_current=node;
 struct ssx3_world_map_value result={0};e=ssx3_wscript_vm_execute(p,program,0,map,&result);
 ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
 p->mission_current=saved_node;p->mission_child_current=saved_child;p->current_object=saved_object;
 ssx3_world_section_map_release(&temporary);return e;
}
int ssx3_wscript_execute_mission_program(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node,const struct ssx3_wscript_mission_program_ref *ref)
{return execute_scoped(p,node,NULL,ref);}
int ssx3_wscript_execute_child_program(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_child *child,const struct ssx3_wscript_mission_program_ref *ref)
{return child?execute_scoped(p,child->parent,child,ref):EINVAL;}
/* 168EA0/168B40: stop executes the authored handler before standby and
 * releases the real local-map loan; failure retains the committed state. */
static int stop_mission(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node)
{
 node->state=3;int e=ssx3_wscript_execute_mission_program(p,node,&node->definition.handlers[2]);if(e)return e;
 ssx3_wscript_mission_move_standby(p,node,0);ssx3_world_section_map_release(&node->runtime_values);return 0;
}
/* 168A90/169260: no event or result is supplied by this caller. */
int ssx3_wscript_mission_activate(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node)
{
 if(!p||!node)return EINVAL;if(node->activation_error)return node->activation_error;
 if(node->completion_error)return node->completion_error;int e=0;
 if(!node->activation_stage){ssx3_world_section_map_release(&node->runtime_values);
  e=ssx3_world_section_map_open(&node->runtime_values,8);if(e)goto fail;
  node->current_child=0;node->state=1;node->activation_stage=1;}
 if(node->activation_stage==1){e=ssx3_wscript_execute_mission_program(p,node,&node->definition.handlers[0]);if(e)goto fail;node->activation_stage=2;}
 if(node->activation_stage==2){ssx3_wscript_mission_move_active(p,node);node->activation_stage=3;}
 if(node->activation_stage==3&&node->current_child>=0&&(size_t)node->current_child<node->definition.child_count){
  struct ssx3_wscript_mission_child *child=&node->definition.children[node->current_child];
  if(child->state!=1){child->state=1;e=ssx3_wscript_execute_child_program(p,child,&child->handlers[0]);if(e)goto fail;}}
 node->activation_stage=0;return 0;
fail:if(e==EBUSY&&p->vm_continuation)return e;node->activation_error=e;return e;
}
int ssx3_wscript_mission_activate_selected(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node)
{
 if(!p||!node)return EINVAL;
 if(node->state==2){int e=stop_mission(p,node);if(e)return e;}
 return ssx3_wscript_mission_activate(p,node);
}
/* 168840/169040: each authored event maps to handler slots3..12. */
int ssx3_wscript_mission_dispatch_event(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node,const struct ssx3_wscript_event *event,int child)
{
 if(!p||!node||!event)return EINVAL;unsigned type=(unsigned)event->kind&0xffffu;if(type>9)return 0;
 const struct ssx3_rider_trick_code *saved=p->current_trick;if(type==3)p->current_trick=&event->value.trick;int e=0;
 if(!child)e=ssx3_wscript_execute_mission_program(p,node,&node->definition.handlers[3+type]);
 else if(node->current_child>=0&&(size_t)node->current_child<node->definition.child_count){
  struct ssx3_wscript_mission_child *c=&node->definition.children[node->current_child];
  if(c->state==2&&type==3&&node->is_challenge&&p->actor_services&&p->actor_services->process){
   struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;
   if(g&&g->players&&g->players->trace_race)fprintf(stderr,"RACE_CHALLENGE_TRICK tick=%u id=%d child=%d first=%08x second=%08x\n",
    g->players->tick,node->definition.source_kind,node->current_child,event->value.trick.first,event->value.trick.second);
  }
  if(c->state==2)e=ssx3_wscript_execute_child_program(p,c,&c->handlers[3+type]);
 }
 p->current_trick=saved;return e;
}
/* 168800/168F80: first actual process frame promotes node and child,
 * executes their authored update programs and observes nested state changes. */
int ssx3_wscript_mission_update(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node)
{
 if(!p||!node)return EINVAL;if(node->state==1)node->state=2;if(node->state!=2)return 0;
 if(node->current_child>=0&&(size_t)node->current_child<node->definition.child_count){
  struct ssx3_wscript_mission_child *c=&node->definition.children[node->current_child];
  if(c->state==1)c->state=2;
  if(c->state==2){int e=ssx3_wscript_execute_child_program(p,c,&c->handlers[1]);if(e)return e;}
 }
 if(node->state==2)return ssx3_wscript_execute_mission_program(p,node,&node->definition.handlers[1]);
 return 0;
}
static int challenge_find(const struct ssx3_frontend_map_catalog *catalog,int32_t id)
{for(int i=0;i<88;i++)if(catalog->descriptor_ids[i]==id)return i;return -1;}
static int challenge_raw(struct ssx3_wscript_process *p,struct ssx3_character_process **characters,
 struct ssx3_character_settings **raw,struct ssx3_game_services_owner **services)
{
 if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->frontend)return ENODATA;
 *services=p->actor_services->process->frontend->services;if(!*services)return ENODATA;
 int present=0,e=ssx3_game_services_kind_access(*services,10,&present);if(e)return e;if(!present)return ENODATA;
 struct ssx3_game_services_data *data=NULL;e=ssx3_game_services_player_state_borrow_marshaled(*services,characters,&data);if(e)return e;
 unsigned active=(*characters)->active_selections[0];if(active>=6)return ERANGE;
 int character=(*characters)->selections[active].character;if(character<0||character>=10)return ERANGE;
 *raw=&(*characters)->profiles[0][character];return 0;
}
/* 1667A0, invoked by 168470 rather than by the enclosing course exit.
 * Each real selected setup program gets its own Source temporary map. */
static int challenge_exit_cursor(struct ssx3_wscript_process *p,size_t *section_cursor,size_t *record_cursor)
{
 struct ssx3_game_world_parent *world=p->map_process?p->map_process->parent:NULL;if(!world)return ENODATA;
 struct ssx3_grid_metadata_parent *metadata=&world->metadata;if(!metadata->slots||metadata->count>50)return ENODATA;
 while(*section_cursor<metadata->count){
  size_t section=*section_cursor;struct ssx3_wscript_mission_asset asset={0};
  int e=ssx3_wscript_challenge_asset_open(&asset,world,(unsigned)section);
  if(e){ssx3_wscript_mission_asset_close(&asset);return e;}
  while(*record_cursor<asset.count){struct ssx3_wscript_mission_definition *d=&asset.records[*record_cursor];
   if(d->source_kind!=p->mission_selector&&d->challenge_handlers[3].data){
    struct ssx3_world_section_map *map=NULL;e=ssx3_world_section_map_open(&map,8);
    const struct ssx3_wscript_program *program=NULL;
    if(!e)e=ssx3_wscript_program_catalog_get(&p->programs,&d->challenge_handlers[3],&program);
    if(!e){struct ssx3_world_map_value result={0};e=ssx3_wscript_vm_execute(p,program,0,map,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
    ssx3_world_section_map_release(&map);if(e){ssx3_wscript_mission_asset_close(&asset);return e;}
   }
   ++*record_cursor;
  }
  ssx3_wscript_mission_asset_close(&asset);*record_cursor=0;++*section_cursor;
 }
 p->current_object=NULL;p->current_trick=NULL;p->mission_current=NULL;p->mission_child_current=NULL;return 0;
}
static int challenge_exit_programs(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node)
{return challenge_exit_cursor(p,&node->completion_section,&node->completion_record);}
static int failure_release(struct ssx3_wscript_process *p)
{
 int e=ssx3_wscript_actor_release(p);if(e)return e;
 if(p->challenge_failure.selection_owned)p->selected_player=p->challenge_failure.previous;
 memset(&p->challenge_failure,0,sizeof p->challenge_failure);return 0;
}
int ssx3_wscript_challenge_failure_request(struct ssx3_wscript_process *p,int32_t id,int32_t selection)
{
 if(p&&(p->frame_cancel.active||p->challenge_failure_cancel.active))return EBUSY;
 if(!p||!p->actor_services||!p->actor_services->process)return EINVAL;
 struct ssx3_native_game_process_context *process=p->actor_services->process;
 struct ssx3_native_gameplay_state *g=process->gameplay;
 if(!process->callbacks||!ssx3_process_callbacks_is_actor(process->callbacks))return EPERM;
 if(!g||!g->players||!process->frontend||!process->frontend->services||!process->frontend->audio||!process->frontend->audio->owner)return ENODATA;
 struct ssx3_native_sound_context *sound=process->frontend->audio->owner;int e=0,present=0;
 if(p->challenge_failure.stage){
  if(p->challenge_failure.id!=id||p->challenge_failure.selection!=selection)return EBUSY;
  if(p->challenge_failure.error)return p->challenge_failure.error;
 }else{
  if(p->vm_continuation||p->mission_frame.active||p->frame_transition_stage)return EBUSY;if(p->vm_depth)return ENOTSUP;
  e=ssx3_game_services_kind_access(process->frontend->services,0,&present);if(e)return e;if(!present)return ENODATA;
  if(process->game_mode.selection.category!=4||g->players->human_count!=1)return 0;
  int32_t previous=p->selected_player;if(selection!=-1)p->selected_player=selection;
  struct ssx3_wscript_mission_node *node=id==-1?p->mission_current:p->mission_active;
  if(id!=-1)while(node&&node->definition.source_kind!=id)node=node->next;
  else if(node&&!node->is_challenge)node=NULL;
  e=ssx3_game_services_kind_access(process->frontend->services,10,&present);
  if(e||!present||!node){p->selected_player=previous;return e?e:!present?ENODATA:0;}
  if(!node->is_challenge){p->selected_player=previous;return ENOTSUP;}
  e=ssx3_wscript_actor_acquire(p);if(e){p->selected_player=previous;return e;}
  p->challenge_failure.stage=1;p->challenge_failure.previous=previous;p->challenge_failure.selection=selection;
  p->challenge_failure.selection_owned=1;
  p->challenge_failure.id=id;p->challenge_failure.node=node;
 }
 struct ssx3_wscript_mission_node *node=p->challenge_failure.node;
 if(!node){e=ENODATA;goto failed;}
 if(p->challenge_failure.stage==1){
  struct ssx3_character_process *characters=NULL;struct ssx3_character_settings *raw=NULL;struct ssx3_game_services_owner *services=NULL;
  e=challenge_raw(p,&characters,&raw,&services);if(e)goto failed;
  int index=challenge_find(&process->game_mode.map_catalog,node->definition.source_kind);if(index<0){e=ERANGE;goto failed;}
  if(!(raw->descriptors[index]&4u))raw->descriptors[index]|=4u;
  p->challenge_failure.stage=2;
 }
 if(p->challenge_failure.stage==2){
  const struct ssx3_wscript_mission_program_ref *ref=&node->definition.challenge_handlers[node->definition.challenge_handlers[2].data?2:3];
  e=ssx3_wscript_execute_mission_program(p,node,ref);if(e)goto failed;
  p->challenge_failure.stage=3;
 }
 if(p->challenge_failure.stage==3){
  if(node->state==2){node->state=3;ssx3_wscript_mission_move_standby(p,node,0);ssx3_world_section_map_release(&node->runtime_values);}
  p->challenge_failure.stage=4;
 }
 if(p->challenge_failure.stage==4){
  e=ssx3_wscript_challenge_cancel_sound(p,0);
  if(e==EBUSY&&!p->vm_depth&&!p->cancel_sound.error)return EBUSY;if(e)goto failed;
  return failure_release(p);
 }
 e=EINVAL;
 failed:p->challenge_failure.error=e;
 if(p->challenge_failure.selection_owned){p->selected_player=p->challenge_failure.previous;p->challenge_failure.selection_owned=0;}return e;
}
int ssx3_wscript_challenge_failure_abort_continue(struct ssx3_wscript_process *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p)return EINVAL;
 struct ssx3_runtime_cancel *c=&p->challenge_failure_cancel;ssx3_runtime_cancel_begin(c,p->challenge_failure.error);
 if(!p->challenge_failure.stage)return ssx3_runtime_cancel_complete(c,out);
 if(p->vm_depth||p->vm_continuation)return ssx3_runtime_cancel_pending(c,out,EBUSY);
 struct ssx3_native_game_process_context *process=p->actor_services?p->actor_services->process:NULL;
 if(!process||!process->frontend||!process->frontend->audio||!process->frontend->audio->owner)return ssx3_runtime_cancel_pending(c,out,ENODATA);
 struct ssx3_native_sound_context *sound=process->frontend->audio->owner;
 if(c->cursor==0){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_wscript_challenge_cancel_sound_abort_continue(p,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=1;}
 if(c->cursor==1){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_challenge_abort_continue(sound,p,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=2;}
 if(c->cursor==2){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_challenge_object_cue_abort_continue(sound,p,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);c->cursor=3;}
 int e=failure_release(p);ssx3_runtime_cancel_cleanup(c,e);if(e)return ssx3_runtime_cancel_pending(c,out,e);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_wscript_challenge_failure_abort(struct ssx3_wscript_process *p)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_wscript_challenge_failure_abort_continue(p,&out);
 return out.operation_error?out.operation_error:e;
}
int ssx3_wscript_challenge_resume_frame(struct ssx3_wscript_process *p)
{
 if(!p||!p->actor_services||!p->actor_services->process)return ENODATA;
 struct ssx3_native_game_process_context *process=p->actor_services->process;
 if(!process->frontend||!process->frontend->audio||!process->frontend->audio->owner)return ENODATA;
 struct ssx3_native_sound_context *sound=process->frontend->audio->owner;int result=0,e=0;
 if(p->frame_transition==5||p->frame_transition==6){
  struct ssx3_native_gameplay_state *g=process->gameplay;if(!g)return ENODATA;
  if(!p->frame_transition_stage){
   if(p->frame_transition==5){int ready=0;e=ssx3_native_gameplay_course_input_start_mode(g,1,&ready);if(e)return e;if(!ready)return EBUSY;}
   p->frame_transition_stage=1;
  }
  if(p->frame_transition_stage==1){int32_t previous=p->selected_player;p->selected_player=p->frame_transition==5?1:0;
   e=ssx3_wscript_challenge_request(p,p->frame_transition==5?1:18,p->frame_transition_subject,&result);p->selected_player=previous;
   if(e)return e;p->frame_transition_stage=2;
  }
  if(p->frame_transition_stage==2){e=challenge_exit_cursor(p,&p->frame_transition_section,&p->frame_transition_record);if(e)return e;
   p->frame_transition_stage=0;p->frame_transition_section=p->frame_transition_record=0;}
  return 0;
 }
 if(p->frame_transition==2){
  if(!p->frame_transition_stage){
   p->frame_transition_saved_player=p->selected_player;p->frame_transition_player_owned=1;p->selected_player=0;p->frame_transition_stage=1;
   e=ssx3_wscript_challenge_request(p,3,p->frame_transition_subject,&result);
   if(e==EBUSY&&sound->challenge_sound.owner==p&&sound->challenge_sound.kind==1&&sound->challenge_sound.stage&&!sound->challenge_sound.error){p->frame_transition_stage=2;return EBUSY;}
   if(e){p->selected_player=p->frame_transition_saved_player;p->frame_transition_player_owned=0;return e;}
  }else if(p->frame_transition_stage==2){e=ssx3_sound_challenge_begin(sound,p,p->frame_transition_subject);if(e){
   if(e!=EBUSY||sound->challenge_sound.error){p->selected_player=p->frame_transition_saved_player;p->frame_transition_player_owned=0;}return e;}}
  else return EBUSY;
  p->selected_player=p->frame_transition_saved_player;p->frame_transition_player_owned=0;p->frame_transition_stage=0;return 0;
 }
 if(p->frame_transition!=3&&p->frame_transition!=4)return ENOTSUP;
 if(!p->frame_transition_stage){
  int32_t previous=p->selected_player;p->selected_player=0;
  e=ssx3_wscript_challenge_request(p,p->frame_transition==3?18:5,p->frame_transition_subject,&result);p->selected_player=previous;if(e)return e;
  p->frame_transition_stage=1;
 }
 if(p->frame_transition_stage==1){e=challenge_exit_cursor(p,&p->frame_transition_section,&p->frame_transition_record);if(e)return e;p->frame_transition_stage=2;}
 if(p->frame_transition_stage==2){e=ssx3_wscript_challenge_cancel_sound(p,1);if(e)return e;
  p->frame_transition_stage=0;p->frame_transition_section=p->frame_transition_record=0;}
 return 0;
}
/* 167FE0 case1: actual selected challenge, 1667A0, 167310(1),
 * Sound 114BA0 and Replay EEA70 in that order. */
int ssx3_wscript_challenge_start_frame(struct ssx3_wscript_process *p)
{
 if(!p||!p->actor_services||!p->actor_services->process)return ENODATA;
 struct ssx3_native_game_process_context *process=p->actor_services->process;
 struct ssx3_native_gameplay_state *g=process->gameplay;
 if(!g||!g->replay||!process->frontend||!process->frontend->audio||!process->frontend->audio->owner)return ENODATA;
 struct ssx3_wscript_mission_node *node=p->mission_standby;
 while(node&&node->definition.source_kind!=p->frame_transition_subject)node=node->next;
 if(!node)for(node=p->mission_active;node&&node->definition.source_kind!=p->frame_transition_subject;node=node->next){}
 if(!node)return ENODATA;int e=0,result=0;
 if(!p->frame_transition_stage){e=challenge_exit_programs(p,node);if(e)return e;
  node->completion_section=node->completion_record=0;p->frame_transition_stage=1;}
 if(p->frame_transition_stage==1){int32_t previous=p->selected_player;p->selected_player=0;
  e=ssx3_wscript_challenge_request(p,1,p->frame_transition_subject,&result);p->selected_player=previous;if(e)return e;p->frame_transition_stage=2;}
 if(p->frame_transition_stage==2){e=ssx3_sound_challenge_begin(process->frontend->audio->owner,p,p->mission_selector);if(e)return e;p->frame_transition_stage=3;}
 if(p->frame_transition_stage==3){e=ssx3_native_replay_start_recording(g->replay);if(e)return e;p->frame_transition_stage=0;}
 return 0;
}
/* 168420 -> 168EA0 -> 168470. Stored stages keep each committed native
 * effect alive on error; Source owns all real Player/Replay/Sound loans. */
static int challenge_complete(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node)
{
 if(!p||!node||!node->is_challenge)return EINVAL;if(node->completion_error)return node->completion_error;
 struct ssx3_native_game_process_context *process=p->actor_services?p->actor_services->process:NULL;
 struct ssx3_native_gameplay_state *g=process?process->gameplay:NULL;
 if(!g||!g->players||!g->replay||!process->frontend||!process->frontend->audio||!process->frontend->audio->owner)return ENODATA;
 int e=0;struct ssx3_character_process *characters=NULL;struct ssx3_character_settings *raw=NULL;struct ssx3_game_services_owner *services=NULL;
 if(!node->completion_stage){
  int active=0;for(struct ssx3_wscript_mission_node *n=p->mission_active;n;n=n->next)if(n->definition.source_kind==node->definition.source_kind){active=1;break;}
  if(!active)return 0;
  e=stop_mission(p,node);if(e)goto fail;node->completion_stage=1;
 }
 if(node->completion_stage==1){
  e=challenge_raw(p,&characters,&raw,&services);if(e)goto fail;
  int index=challenge_find(&process->game_mode.map_catalog,node->definition.source_kind);if(index<0){e=ERANGE;goto fail;}
  e=ssx3_frontend_map_challenge_credit(&process->game_mode.map_catalog,raw,index,&node->completion_amount);if(e)goto fail;
  if(node->completion_amount){
   int present=0;e=ssx3_game_services_kind_access(services,11,&present);if(e||!present){if(!e)e=ENODATA;goto fail;}
  }
  node->completion_stage=2;
 }
 if(node->completion_stage==2){
  services=process->frontend->services;int present=0;e=ssx3_game_services_kind_access(services,0,&present);if(e||!present){if(!e)e=ENODATA;goto fail;}
  struct ssx3_game_services_data *data=NULL;e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)goto fail;
  int32_t course;memcpy(&course,&characters->active_selections[16],4);if(course<0||course>=23){e=ERANGE;goto fail;}
  node->completion_peak=process->game_mode.map_catalog.course_peak[course];
  int selected=p->selected_player;if(selected<0||selected>=g->players->player_count||selected>=6||!g->players->players[selected]){e=ERANGE;goto fail;}
  e=ssx3_player_award_challenge(g->players->players[selected],node->completion_peak,node->completion_amount);if(e)goto fail;
  node->completion_stage=3;
 }
 if(node->completion_stage==3){
  /* Reborrow the live Player-state owner at this continuation boundary;
   * never carry a stack-local raw pointer across entry. */
  services=process->frontend->services;if(!services){e=ENODATA;goto fail;}
  struct ssx3_game_services_data *data=NULL;e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)goto fail;
  unsigned active=characters->active_selections[0];if(active>=6){e=ERANGE;goto fail;}
  int character=characters->selections[active].character;if(character<0||character>=10){e=ERANGE;goto fail;}
  raw=&characters->profiles[0][character];
  int index=challenge_find(&process->game_mode.map_catalog,node->definition.source_kind);if(index<0){e=ERANGE;goto fail;}
  e=ssx3_frontend_map_challenge_retire(&process->game_mode.map_catalog,raw,index,&node->completion_next);if(e)goto fail;
  node->completion_stage=4;
 }
 if(node->completion_stage==4){e=ssx3_wscript_execute_mission_program(p,node,&node->definition.challenge_handlers[1]);if(e)goto fail;node->completion_stage=5;}
 if(node->completion_stage==5){
  if(node->completion_next!=-1){struct ssx3_game_services_data *data=NULL;
   services=process->frontend->services;if(!services){e=ENODATA;goto fail;}
   e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)goto fail;
   unsigned active=characters->active_selections[0];if(active>=6){e=ERANGE;goto fail;}
   int character=characters->selections[active].character;if(character<0||character>=10){e=ERANGE;goto fail;}
   raw=&characters->profiles[0][character];
   int index;
   e=ssx3_frontend_map_challenge_unlock(&process->game_mode.map_catalog,raw,node->completion_next,&index);if(e)goto fail;
   if(g->players->trace_race)fprintf(stderr,"RACE_CHALLENGE_NEXT tick=%u id=%d next=%d flags=%u\n",
    g->players->tick,node->definition.source_kind,node->completion_next,raw->descriptors[index]);
  }
  node->completion_stage=6;
 }
 if(node->completion_stage==6){e=challenge_exit_programs(p,node);if(e)goto fail;node->completion_stage=7;}
 if(node->completion_stage==7){
  ssx3_wscript_mission_move_standby(p,node,1);
  if(g->players->trace_race)fprintf(stderr,"RACE_REWARD tick=%u id=%d amount=%d next=%d\n",
   g->players->tick,node->definition.source_kind,node->completion_amount,node->completion_next);
  if(node->completion_amount)ssx3_autosave_rider_reward(g,p->selected_player);
  node->completion_stage=8;
 }
 if(node->completion_stage==8){e=ssx3_native_replay_reset_challenge_recording(g);if(e)goto fail;node->completion_stage=9;}
 if(node->completion_stage==9){e=ssx3_native_replay_start_recording(g->replay);if(e)goto fail;node->completion_stage=10;}
 if(node->completion_stage==10){e=ssx3_sound_challenge_complete(process->frontend->audio->owner,p);if(e)goto fail;node->completion_stage=0;node->completion_section=node->completion_record=0;return 0;}
 return EINVAL;
fail:
 if(e==EBUSY&&node->completion_stage==10){struct ssx3_native_sound_context *sound=process->frontend->audio->owner;
  if(sound->challenge_sound.stage&&!sound->challenge_sound.error)return EBUSY;}
 ssx3_diagnostic("challenge completion id=%d stage=%u error=%d",node->definition.source_kind,node->completion_stage,e);
 node->completion_error=e;return e;
}
int ssx3_wscript_challenge_complete_resume(struct ssx3_wscript_process *p,struct ssx3_wscript_mission_node *node)
{return challenge_complete(p,node);}
/* Native47 158710 -> 167230(id,2), without 167310's mode gate. */
int ssx3_wscript_mission_next(struct ssx3_wscript_process *p,int32_t id)
{
 if(!p)return EINVAL;struct ssx3_wscript_mission_node *node=id==-1?p->mission_current:p->mission_active;
 if(id!=-1)while(node&&node->definition.source_kind!=id)node=node->next;
 if(!node||node->state==3)return 0;
 if(node->current_child<0||(size_t)node->current_child>=node->definition.child_count)return ENOTSUP;
 if(node->is_challenge&&p->vm_depth&&!p->vm_can_suspend&&
    (size_t)node->current_child+1>=node->definition.child_count)return ENOTSUP;
 struct ssx3_wscript_mission_child *child=&node->definition.children[node->current_child];int e=0;
 if(child->state!=3){child->state=3;e=ssx3_wscript_execute_child_program(p,child,&child->handlers[2]);}
 if(e)return e;int32_t next=node->current_child+1;
 if(node->is_challenge&&p->actor_services&&p->actor_services->process){
  struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;
  if(g&&g->players&&g->players->trace_race)fprintf(stderr,"RACE_OBJECTIVE tick=%u id=%d completed=%d total=%zu\n",
   g->players->tick,node->definition.source_kind,next,node->definition.child_count);
 }
 if((size_t)next<node->definition.child_count){node->current_child=next;child=&node->definition.children[next];
  if(child->state!=1){child->state=1;return ssx3_wscript_execute_child_program(p,child,&child->handlers[0]);}return 0;}
 return node->is_challenge?challenge_complete(p,node):stop_mission(p,node);
}
int ssx3_wscript_mission_command(struct ssx3_wscript_process *p,int32_t id,int32_t op)
{
 if(!p)return EINVAL;
 if(op==2)return ssx3_wscript_mission_next(p,id);
 if(op!=0&&op!=1&&op!=18)return 0;
 struct ssx3_wscript_mission_node *node=id==-1?p->mission_current:(op==1?p->mission_standby:p->mission_active);
 if(id!=-1)while(node&&node->definition.source_kind!=id)node=node->next;
 if(!node)return 0;
 if(op==0){struct ssx3_wscript_mission_node *saved=p->mission_current;p->mission_current=node;int e=stop_mission(p,node);p->mission_current=saved;return e;}
 if(op==1){struct ssx3_wscript_mission_node *saved=p->mission_current;p->mission_current=node;int e=ssx3_wscript_mission_activate(p,node);p->mission_current=saved;return e;}
 node->state=3;ssx3_wscript_mission_move_standby(p,node,0);ssx3_world_section_map_release(&node->runtime_values);
 return 0;
}
int ssx3_wscript_challenge_request(struct ssx3_wscript_process *p,int32_t request,int32_t id,int *result)
{
 if(!p||!result||!p->actor_services||!p->actor_services->process)return EINVAL;*result=0;
 if(request==5)return ssx3_wscript_challenge_failure_request(p,id,-1);
 struct ssx3_native_game_process_context *process=p->actor_services->process;struct ssx3_native_gameplay_state *g=process->gameplay;
 if(!process->frontend||!process->frontend->services)return ENODATA;
 int present=0,e=ssx3_game_services_kind_access(process->frontend->services,0,&present);if(e)return e;if(!present)return ENODATA;
 struct ssx3_character_process *c=NULL;
 if(request!=15&&request!=19){if(!g||!g->players)return ENODATA;
  if(process->game_mode.selection.category!=4||g->players->human_count!=1)return 0;}
 if(request==8||request==9||request==11){
  if(!g->replay)return ENODATA;
  if((g->replay->state==0||g->replay->state>=10)){unsigned i=(unsigned)p->challenge_messages.write;
   if(i>=16)return ERANGE;p->challenge_messages.entries[i].id=id;p->challenge_messages.entries[i].request=request;
   p->challenge_messages.entries[i].selection=p->selected_player;p->challenge_messages.write=(int32_t)((i+1)&15);}
  e=ssx3_game_services_kind_access(process->frontend->services,10,&present);return e?e:present?0:ENODATA;
 }
 if((request>=12&&request<=16)||request==19){
  struct ssx3_character_settings *raw=NULL;struct ssx3_game_services_owner *services=NULL;
  e=challenge_raw(p,&c,&raw,&services);if(e)return e;
  if(id==-1){if(!p->mission_current||!p->mission_current->is_challenge)return 0;id=p->mission_current->definition.source_kind;}
  int index=challenge_find(&process->game_mode.map_catalog,id);if(index<0)return ERANGE;
  if(request==16){if(p->frame_transition==1)return 0;
   if(ssx3_wscript_mission_has_active_challenge(p))return 0;
   *result=(int)((raw->descriptors[index]>>4)&1u);}
  else if(request==19)*result=process->game_mode.map_catalog.descriptor_next[index]==-1;
  else {unsigned bit=request==12?1u:request==13?0u:request==14?2u:3u;*result=(int)((raw->descriptors[index]>>bit)&1u);}
  return 0;
 }
 if(request==6||request==7||request==10){
  e=ssx3_game_services_kind_access(process->frontend->services,10,&present);return e?e:present?0:ENODATA;
 }
 if(request!=0&&request!=1&&request!=2&&request!=3&&request!=4&&request!=17&&request!=18)return ENOTSUP;
 /* Native40 activation/completion inside an authored VM needs a distinct
  * retained caller. The admitted final-child continuation is native47. */
 if(p->vm_depth&&(request==3||request==4))return ENOTSUP;
 struct ssx3_wscript_mission_node *node=NULL;
 if(id==-1)node=p->mission_current;
 else {
  struct ssx3_wscript_mission_node *head=request==1?p->mission_standby:p->mission_active;
  for(node=head;node;node=node->next)if(node->definition.source_kind==id)break;
  if(!node&&(request==3||request==17))for(node=p->mission_standby;node;node=node->next)if(node->definition.source_kind==id)break;
 }
 if(request<=2||request==18){
  if(node){
   if(request==0){struct ssx3_wscript_mission_node *saved=p->mission_current;p->mission_current=node;e=stop_mission(p,node);p->mission_current=saved;}
   else if(request==1){struct ssx3_wscript_mission_node *saved=p->mission_current;p->mission_current=node;e=ssx3_wscript_mission_activate(p,node);p->mission_current=saved;}
   else if(request==18){node->state=3;ssx3_wscript_mission_move_standby(p,node,0);ssx3_world_section_map_release(&node->runtime_values);}
   else if(request==2)e=ssx3_wscript_mission_next(p,id);
   if(e)return e;
  }
  e=ssx3_game_services_kind_access(process->frontend->services,10,&present);return e?e:present?0:ENODATA;
 }
 if(request==17){
  if(node){
   if(!node->is_challenge)return ENOTSUP;
   e=ssx3_wscript_execute_mission_program(p,node,&node->definition.challenge_handlers[3]);
   if(e)return e;
  }
  e=ssx3_game_services_kind_access(process->frontend->services,10,&present);return e?e:present?0:ENODATA;
 }
 if(node&&!node->is_challenge)node=NULL;
 e=ssx3_game_services_kind_access(process->frontend->services,10,&present);if(e)return e;if(!present)return ENODATA;
 if(!node)return 0;
 if(request==4)return challenge_complete(p,node);
 e=ssx3_wscript_mission_activate_selected(p,node);if(e)return e;
 if(!process->frontend->audio||!process->frontend->audio->owner)return ENODATA;
 return ssx3_sound_challenge_begin(process->frontend->audio->owner,p,id);
}
void ssx3_wscript_mission_destroy(struct ssx3_wscript_mission_node **out)
{if(!out||!*out)return;struct ssx3_wscript_mission_node *n=*out;*out=NULL;
 for(unsigned i=0;i<13;i++)ssx3_wscript_mission_program_release(&n->definition.handlers[i]);
 for(unsigned i=0;i<4;i++)ssx3_wscript_mission_program_release(&n->definition.challenge_handlers[i]);
 for(size_t i=0;i<n->definition.child_count;i++)for(unsigned j=0;j<13;j++)ssx3_wscript_mission_program_release(&n->definition.children[i].handlers[j]);
 free(n->definition.children);ssx3_world_section_map_release(&n->runtime_values);free(n);}

int ssx3_wscript_challenge_playback_request(struct ssx3_wscript_process *p,int preview,int *completed,int *accepted)
{
 if(!p||!completed||!accepted||(preview!=0&&preview!=1)||!p->actor_services||!p->actor_services->process)return EINVAL;
 *completed=*accepted=0;struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;
 if(!g||!g->players||!g->replay||p->vm_depth||p->mission_frame.active)return EBUSY;
 if(p->playback_request.error)return p->playback_request.error;
 if(p->playback_request.stage&&p->playback_request.preview!=(unsigned)preview)return EBUSY;
 if(!p->playback_request.stage){p->playback_request.identifier=p->mission_selector;p->playback_request.preview=(unsigned)preview;p->playback_request.stage=1;}
 int e=0;
 if(p->playback_request.stage==1){e=ssx3_native_gameplay_course_input_stop_mode(g);
  if(e){if(e==EBUSY&&ssx3_native_gameplay_course_input_operation_pending(g))return 0;goto failed;}p->playback_request.stage=2;}
 if(p->playback_request.stage==2){
  e=preview?ssx3_native_replay_reset_challenge_recording(g):ssx3_native_gameplay_course_input_stop_recording(g);
  if(e)goto failed;p->playback_request.stage=3;
 }
 if(p->playback_request.stage==3){
  if(preview){int ready=0,loaded=0;e=ssx3_native_gameplay_course_input_prepare_playback(g,p->playback_request.identifier,&ready,&loaded);
   if(e)goto failed;if(!ready)return 0;if(!loaded){memset(&p->playback_request,0,sizeof p->playback_request);*completed=1;return 0;}}
  p->frame_transition=preview?5:6;p->frame_transition_subject=p->playback_request.identifier;
  memset(&p->playback_request,0,sizeof p->playback_request);*completed=*accepted=1;return 0;
 }
 e=EINVAL;
failed:p->playback_request.error=e;return e;
}
