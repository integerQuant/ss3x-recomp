#include "player/manager/manager.h"
#include "scripts/world/process.h"
#include "scripts/world/missions.h"
#include "scripts/world/vm.h"
#include "scripts/world/mission_asset.h"
#include "gameplay/world/game_world_parent.h"
#include "grid/resources/metadata_parent.h"
#include "grid/resources/metadata.h"
#include "services/process/game_process_context.h"
#include "grid/avalanche/owner.h"
#include "gameplay/session/owner.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/course/course_input.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "frontend/startup/owner.h"
#include "frontend/mountain/map.h"
#include "gameplay/world/world_section_map.h"
#include "scripts/world/vm.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_embedded.h"
#include "grid/actors/script_actor_ops.h"
#include "services/process/process_callbacks.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

static void destroy_nodes(struct ssx3_wscript_mission_node **head)
{
 while(*head){struct ssx3_wscript_mission_node *node=*head;*head=node->next;ssx3_wscript_mission_destroy(&node);}
}
static uint32_t read_u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int terminal(struct ssx3_wscript_process *p,int error)
{if(error&&!p->course_reset_error)p->course_reset_error=error;return error;}

/* 167F50: destroy lists, 167D30 resets actual process/section maps,
 * then 167DE0 constructs standby missions for each active section. 166D80
 * retires live avalanches, resets its challenge selector, and runs each real
 * 1A2C10 selected script against the freshly owned section map. */
static int course_initialize_abort_continue(struct ssx3_wscript_process *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||!p->map_process||!p->map_process->parent)return EINVAL;
 if(p->course_reset_error&&p->course_reset_stage&&p->course_reset_stage!=6&&p->actor_services&&
    p->actor_services->process&&p->actor_services->process->gameplay&&
    p->actor_services->process->gameplay->module_stop_active&&
    p->actor_services->process->callbacks&&ssx3_process_callbacks_is_actor(p->actor_services->process->callbacks)&&
    !p->paired_scope_borrowers&&!p->object_stop_borrowers&&!p->vm_depth&&!p->vm_continuation&&!p->vm_native_owner&&
    !p->mission_frame.active&&!p->mission_current&&!p->mission_child_current&&!p->current_impact&&!p->current_contact&&!p->current_trick)
  p->current_object=NULL;
 if(p->paired_scope_borrowers||p->object_stop_borrowers||p->vm_depth||p->vm_continuation||p->vm_native_owner||
    p->mission_frame.active||p->mission_current||p->mission_child_current||p->current_object||
    p->frame_transition||p->frame_transition_error||p->frame_transition_stage||p->challenge_ui_error||
    p->challenge_ui_stage||p->challenge_ui_stack_pending||p->challenge_failure.stage||p->cancel_sound.stage||p->challenge_enter_stage)return EBUSY;
 struct ssx3_runtime_cancel *c=&p->course_initialize_cancel;ssx3_runtime_cancel_begin(c,p->course_reset_error);
 ssx3_runtime_cancel_join(c,&p->course_reset_out);
 if(p->course_reset_clear_owned){if(!p->course_reset_process)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_avalanche_clear_definitions_join_owned_continue(&p->course_reset_process->avalanche,&p->course_reset_owner,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);p->course_reset_clear_owned=0;
 }
 if(p->course_reset_stage==5)p->selected_player=p->course_reset_saved_player;
 p->course_reset_stage=0;p->course_reset_section=p->course_reset_record=0;p->course_reset_error=0;
 p->course_reset_owner=NULL;p->course_reset_process=NULL;p->course_reset_kind=p->course_reset_pending=0;p->course_reset_out=(struct ssx3_sound_cancel_outcome){0};
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_wscript_course_initialize_owned_abort_continue(struct ssx3_wscript_process *p,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||!caller)return EINVAL;
 if(p->course_reset_owner!=caller){out->completed=1;return 0;}if(p->course_reset_running)return EBUSY;return course_initialize_abort_continue(p,out);
}
int ssx3_wscript_course_initialize_abort_continue(struct ssx3_wscript_process *p,struct ssx3_sound_cancel_outcome *out)
{return ssx3_wscript_course_initialize_owned_abort_continue(p,p,out);}
int ssx3_wscript_course_initialize_abort(struct ssx3_wscript_process *p)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_wscript_course_initialize_abort_continue(p,&out);return out.operation_error?out.operation_error:e;}
static int transport_reset_owner(struct ssx3_wscript_process *p,struct ssx3_native_game_process_context *process)
{
 if(!process||!p->actor_borrowers||!p->actor_services||p->actor_services->process!=process||
    !process->gameplay||!process->callbacks||!ssx3_process_callbacks_is_actor(process->callbacks))return 0;
 struct ssx3_native_gameplay_state *g=process->gameplay;
 return g->actor_registry&&g->actor_registry->script_loan==p&&g->state_service.current_present&&
  g->state_service.current==10&&g->state_service.entry_incomplete&&g->course_phase.state10_entry_stage==7;
}
static int transport_pairs_retained(struct ssx3_wscript_process *p,struct ssx3_native_game_process_context *process)
{
 if(!p->paired_scope_borrowers)return 1;
 if(p->paired_scope_borrowers!=1||!transport_reset_owner(p,process))return 0;
 struct ssx3_native_gameplay_state *g=process->gameplay;
 if(!g->state_service.current_present||g->state_service.current!=10||!g->state_service.entry_incomplete||
    g->course_phase.state10_entry_stage!=7||!g->script_channels||!g->script_channels->observers.embedded)return 0;
 struct ssx3_native_script_four_channel *four=&g->script_channels->observers.embedded->four_channel;
 if(four->runtime!=g->script_channels||four->world_script!=p||!four->world_pair_count||four->world_pair_count>20||four->world_pair_cursor||four->world_error)return 0;
 unsigned counts[50]={0};
 for(unsigned i=0;i<four->world_pair_count;i++){
  unsigned section=four->world_pairs[i].section;struct ssx3_world_section_map *map=four->world_pairs[i].map;
  if(section>=50||!map||!map->references)return 0;
  if(!p->course_reset_stage){struct ssx3_world_section_map_owner *slot=p->map_process->sections.slots[section];
   if(!slot||slot->map!=map)return 0;}
  ++counts[section];
 }
 for(unsigned i=0;i<50;i++)if(counts[i]!=p->paired_section_borrowers[i])return 0;
 return 1;
}
static int course_initialize(struct ssx3_wscript_process *p,struct ssx3_native_game_process_context *process,int lists_only)
{
 if(!p||!process||!p->map_process||!p->map_process->parent)return EINVAL;
 if(!transport_pairs_retained(p,process)||p->object_stop_borrowers||p->mission_frame.active)return EBUSY;
 struct ssx3_game_world_parent *world=p->map_process->parent;
 struct ssx3_grid_metadata_parent *metadata=&world->metadata;
 if(!metadata->slots||metadata->count>50||metadata->maps!=&p->map_process->sections)return ENODATA;
 if(p->course_reset_error)return p->course_reset_error;
 if(!p->course_reset_stage){
  if(process->avalanche.clear_active||process->avalanche.install)return EBUSY;
  if(p->vm_depth||p->vm_continuation||p->vm_native_owner||p->mission_current||p->mission_child_current||p->current_impact||p->current_contact||p->current_trick||
     (p->current_object&&!transport_reset_owner(p,process)))return EBUSY;
  destroy_nodes(&p->mission_active);destroy_nodes(&p->mission_pending);destroy_nodes(&p->mission_standby);
  p->current_object=NULL;p->mission_selector=-1;p->selected_player=0;
  ssx3_wscript_process_initialize_queue(p);
  /* 165500 retires all 50 actual section-map owners before recreation. */
  ssx3_world_section_maps_close(&p->map_process->sections);
  p->course_reset_section=0;p->course_reset_record=0;p->course_reset_stage=1;
 }
 if(p->course_reset_stage==1){
  while(p->course_reset_section<metadata->count){
   size_t i=p->course_reset_section;struct ssx3_grid_metadata_slot *slot=&metadata->slots[i];
   if(slot->failure)return terminal(p,slot->failure);
   if(slot->state>=2&&slot->value){int e=ssx3_world_section_maps_reset(&p->map_process->sections,(unsigned)i);if(e)return terminal(p,e);}
   ++p->course_reset_section;
  }
  p->course_reset_section=0;p->course_reset_stage=2;
 }
 if(p->course_reset_stage==2){
  while(p->course_reset_section<metadata->count){
   size_t i=p->course_reset_section;struct ssx3_grid_metadata_slot *slot=&metadata->slots[i];
   if(slot->failure)return terminal(p,slot->failure);
   if(slot->state>=2&&slot->value){
    struct ssx3_wscript_mission_asset asset={0};int e=ssx3_wscript_mission_asset_open(&asset,world,(unsigned)i);
    if(e){ssx3_wscript_mission_asset_close(&asset);return terminal(p,e);}
    for(size_t j=0;j<asset.count;j++){
     struct ssx3_wscript_mission_node *node=NULL;
     e=ssx3_wscript_mission_construct(p,&asset.records[j],(int32_t)i,-1,0,0,&node);
     if(e){ssx3_wscript_mission_asset_close(&asset);return terminal(p,e);}
    }
    ssx3_wscript_mission_asset_close(&asset);
   }
   ++p->course_reset_section;
  }
  p->course_reset_section=0;p->course_reset_stage=3;
 }
 if(lists_only&&p->course_reset_stage==3)return 0;
 if(p->course_reset_stage==3){struct ssx3_sound_cancel_outcome child={0};int retained=0;
  int e=ssx3_avalanche_clear_definitions_owned_continue(&process->avalanche,&p->course_reset_owner,&retained,&child);p->course_reset_clear_owned=retained;
  if(child.operation_error&&!p->course_reset_out.operation_error)p->course_reset_out.operation_error=child.operation_error;
  if(child.cleanup_error&&!p->course_reset_out.cleanup_error)p->course_reset_out.cleanup_error=child.cleanup_error;
  p->course_reset_pending=child.pending&&!p->course_reset_out.operation_error&&!p->course_reset_out.cleanup_error;
  if(child.completed)p->course_reset_stage=4;
  if(e||child.operation_error||child.cleanup_error)return e?e:child.operation_error?child.operation_error:child.cleanup_error;
  if(!child.completed)return EBUSY;}
 if(p->course_reset_stage==4){
  p->challenge_reset_selector=-1;p->challenge_reset_value=p->challenge_reset_count=0;p->collectible_error=0;p->native67_error=0;
  p->course_reset_saved_player=p->selected_player;p->selected_player=-1;
  for(unsigned i=0;i<64;i++)p->challenge_reset_values[i]=-1;
  p->current_object=NULL;p->current_impact=NULL;p->current_contact=NULL;
  p->course_reset_section=0;p->course_reset_record=0;p->course_reset_stage=5;
 }
 if(p->course_reset_stage==5){
  while(p->course_reset_section<metadata->count){
   struct ssx3_grid_metadata_slot *slot=&metadata->slots[p->course_reset_section];
   if(slot->failure)return terminal(p,slot->failure);
   if(slot->state==3&&slot->value){
    const struct ssx3_grid_metadata *m=slot->value;
    if(m->table14_count&&!m->table14)return terminal(p,ENODATA);
    if(m->table14){uintptr_t base=(uintptr_t)m->bytes,table=(uintptr_t)m->table14;
     if(table<base||table-base>m->size||m->table14_count>(m->size-(table-base))/4)return terminal(p,ERANGE);}
    while(p->course_reset_record<m->table14_count){
     uint32_t selector=read_u32(m->table14+4*p->course_reset_record);
     int e=ssx3_wscript_execute_selected(p,selector);if(e)return terminal(p,e);
     ++p->course_reset_record;
    }
   }
   p->course_reset_record=0;++p->course_reset_section;
  }
  p->selected_player=p->course_reset_saved_player;p->course_reset_stage=6;
 }
 return 0;
}

int ssx3_wscript_course_initialize_owned_continue(struct ssx3_wscript_process *p,struct ssx3_native_game_process_context *process,const void *caller,unsigned kind,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!retained||!out)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||!process||!caller||kind>2)return EINVAL;
 if(p->course_reset_owner){if(p->course_reset_owner!=caller||p->course_reset_process!=process)return EBUSY;*retained=1;*out=p->course_reset_out;
  if(kind!=p->course_reset_kind&&!(kind==2&&p->course_reset_kind==1&&p->course_reset_stage>=3))return EBUSY;
 }else {if(p->course_reset_running||p->course_reset_stage||p->course_exit_stage||p->challenge_enter_stage||kind==2||p->course_initialize_cancel.active||p->course_restart_cancel.active)return EBUSY;p->course_reset_owner=caller;p->course_reset_process=process;p->course_reset_kind=kind;}
 if(p->course_reset_running)return EBUSY;p->course_reset_pending=0;out->pending=0;
 if(p->course_initialize_cancel.active||p->course_restart_cancel.active)return EBUSY;
 if(p->course_reset_error||p->course_reset_out.operation_error||p->course_reset_out.cleanup_error){*retained=1;*out=p->course_reset_out;
  if(!out->operation_error&&!out->cleanup_error)out->operation_error=p->course_reset_error;return out->operation_error?out->operation_error:out->cleanup_error;}
 p->course_reset_kind=kind;p->course_reset_running=1;int e=course_initialize(p,process,kind==1);p->course_reset_running=0;
 if(!p->course_reset_stage){p->course_reset_owner=NULL;p->course_reset_process=NULL;p->course_reset_kind=0;*retained=0;return e;}
 *retained=1;if(p->course_reset_error&&!p->course_reset_out.operation_error)p->course_reset_out.operation_error=p->course_reset_error;
 if(e&&!p->course_reset_pending&&!p->course_reset_out.operation_error&&!p->course_reset_out.cleanup_error){p->course_reset_error=e;p->course_reset_out.operation_error=e;}
 *out=p->course_reset_out;out->completed=!e&&(kind==1?p->course_reset_stage>=3:p->course_reset_stage==6);
 out->pending=!out->completed&&p->course_reset_pending&&!out->operation_error&&!out->cleanup_error;return e;
}
int ssx3_wscript_course_initialize(struct ssx3_wscript_process *p,struct ssx3_native_game_process_context *process)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_wscript_course_initialize_owned_continue(p,process,p,0,&retained,&out);}
int ssx3_wscript_course_initialize_lists(struct ssx3_wscript_process *p,struct ssx3_native_game_process_context *process)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_wscript_course_initialize_owned_continue(p,process,p,1,&retained,&out);}
int ssx3_wscript_course_initialize_finish(struct ssx3_wscript_process *p,struct ssx3_native_game_process_context *process)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_wscript_course_initialize_owned_continue(p,process,p,2,&retained,&out);}

/* 167F20 destroys the three actual lists in Source order. */
int ssx3_wscript_course_destroy_missions(struct ssx3_wscript_process *p)
{
 if(!p||!p->map_process||!p->map_process->parent)return EINVAL;
 if(p->course_reset_running||(p->course_reset_owner&&p->course_reset_owner!=p))return EBUSY;
 if(p->vm_depth||p->vm_continuation||p->mission_frame.active||p->mission_current||p->mission_child_current||p->current_object||
    p->frame_transition||p->frame_transition_error||p->frame_transition_stage||p->challenge_ui_error||p->challenge_ui_stage||p->challenge_ui_stack_pending||p->challenge_failure.stage||p->cancel_sound.stage||p->challenge_enter_stage)return EBUSY;
 if(p->course_exit_stage==1)return p->course_exit_error;
 if(p->course_exit_stage>2)return EINVAL;
 destroy_nodes(&p->mission_active);destroy_nodes(&p->mission_pending);destroy_nodes(&p->mission_standby);
 p->course_exit_section=p->course_exit_record=0;p->course_exit_error=0;p->course_exit_stage=1;return 0;
}
/* 1667A0: visit real challenge records, execute each +4C handler except
 * the selected identifier, with its own temporary eight-bucket map. */
/* 167E30's category4/single-Human branch: construct real challenge
 * nodes from active metadata, then perform ED960 on the existing +34 owner.
 * The enclosing state10 exit subsequently executes 1667A0 exactly once. */
static int course_enter_challenges(struct ssx3_wscript_process *p,struct ssx3_native_gameplay_state *g)
{
 if(!p||!g||!g->process||!g->process->frontend||!p->map_process||!p->map_process->parent)return EINVAL;
 if(!g->players)return ENODATA;
 if(g->process->game_mode.selection.category!=4||g->players->human_count!=1)return p->challenge_enter_stage?EBUSY:0;
 if(p->challenge_enter_error)return p->challenge_enter_error;int e=0;
 struct ssx3_grid_metadata_parent *metadata=&p->map_process->parent->metadata;
 if(!metadata->slots||metadata->count>50)return ENODATA;
 if(!p->challenge_enter_stage){p->challenge_enter_section=p->challenge_enter_record=0;p->challenge_enter_stage=1;}
 if(p->challenge_enter_stage==1){
  while(p->challenge_enter_section<metadata->count){
   size_t section=p->challenge_enter_section;struct ssx3_wscript_mission_asset asset={0};
   e=ssx3_wscript_challenge_asset_open(&asset,p->map_process->parent,(unsigned)section);
   if(e){ssx3_wscript_mission_asset_close(&asset);goto fail;}
   while(p->challenge_enter_record<asset.count){
    struct ssx3_wscript_mission_definition *definition=&asset.records[p->challenge_enter_record];
    struct ssx3_wscript_mission_node *node=NULL;
    e=ssx3_wscript_mission_construct(p,definition,(int32_t)section,definition->source_kind,1,0,&node);
    if(e){ssx3_wscript_mission_asset_close(&asset);goto fail;}
    ++p->challenge_enter_record;
   }
   ssx3_wscript_mission_asset_close(&asset);p->challenge_enter_record=0;++p->challenge_enter_section;
  }
  p->challenge_enter_stage=2;
 }
 if(p->challenge_enter_stage==2){struct ssx3_game_services_owner *services=g->process->frontend->services;int present=0;
  if(!services){e=ENODATA;goto fail;}e=ssx3_game_services_kind_access(services,0,&present);if(e||!present){if(!e)e=ENODATA;goto fail;}
  struct ssx3_character_process *c=NULL;struct ssx3_game_services_data *data=NULL;
  e=ssx3_game_services_player_state_borrow_marshaled(services,&c,&data);if(e)goto fail;
  int32_t course;memcpy(&course,&c->active_selections[16],4);if(course<0||course>=22){e=ERANGE;goto fail;}
  e=ssx3_native_gameplay_course_input_prepare_challenge(g,g->process->game_mode.map_catalog.course_section[course]);if(e)goto fail;
  p->challenge_enter_stage=3;
 }
 return 0;
fail:p->challenge_enter_error=e;return e;
}
int ssx3_wscript_course_enter_challenges_owned(struct ssx3_wscript_process *p,struct ssx3_native_gameplay_state *g,const void *caller)
{
 if(!p||!caller)return EINVAL;if(p->course_reset_running||((p->course_reset_owner||caller!=p)&&p->course_reset_owner!=caller))return EBUSY;
 p->course_reset_running=1;int e=course_enter_challenges(p,g);p->course_reset_running=0;return e;
}
int ssx3_wscript_course_enter_challenges(struct ssx3_wscript_process *p,struct ssx3_native_gameplay_state *g)
{return ssx3_wscript_course_enter_challenges_owned(p,g,p);}
static int course_exit_programs(struct ssx3_wscript_process *p)
{
 if(!p||!p->map_process||!p->map_process->parent||!p->course_exit_stage)return EINVAL;
 if(p->course_exit_error)return p->course_exit_error;
 struct ssx3_game_world_parent *world=p->map_process->parent;
 struct ssx3_grid_metadata_parent *metadata=&world->metadata;
 if(!metadata->slots||metadata->count>50)return ENODATA;
 while(p->course_exit_section<metadata->count){
  const struct ssx3_grid_metadata_slot *slot=&metadata->slots[p->course_exit_section];
  if(slot->failure){p->course_exit_error=slot->failure;return slot->failure;}
  if(slot->state==3&&slot->value){
   const struct ssx3_grid_metadata *m=slot->value;
   if(!m->bytes||m->size<0x28){p->course_exit_error=ENODATA;return ENODATA;}
   size_t offset=read_u32(m->bytes+0x24);
   if(offset>m->size||m->table24_count>(m->size-offset)/0x54){p->course_exit_error=ERANGE;return ERANGE;}
   while(p->course_exit_record<m->table24_count){
    const unsigned char *record=m->bytes+offset+p->course_exit_record*0x54;
    int32_t identity;uint32_t bits=read_u32(record);memcpy(&identity,&bits,4);
    if(identity!=p->mission_selector){
     struct ssx3_world_section_map *temp=NULL;int e=ssx3_world_section_map_open(&temp,8);if(e){p->course_exit_error=e;return e;}
     struct ssx3_wscript_mission_program_ref ref={0};uint32_t selector=read_u32(record+0x4c);
     e=ssx3_wscript_mission_program_resolve(world,selector,&ref);
     if(!e&&ref.data){const struct ssx3_wscript_program *program=NULL;e=ssx3_wscript_program_catalog_get(&p->programs,&ref,&program);
      if(!e){struct ssx3_world_map_value result={0};e=ssx3_wscript_vm_execute(p,program,0,temp,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}}
     ssx3_wscript_mission_program_release(&ref);ssx3_world_section_map_release(&temp);
     if(e){p->course_exit_error=e;return e;}
    }
    ++p->course_exit_record;
   }
  }
  p->course_exit_record=0;++p->course_exit_section;
 }
 p->current_object=NULL;p->current_impact=NULL;p->current_contact=NULL;
 p->course_exit_stage=2;return 0;
}

int ssx3_wscript_course_exit_programs(struct ssx3_wscript_process *p)
{if(!p)return EINVAL;if(p->course_reset_running||(p->course_reset_owner&&p->course_reset_owner!=p))return EBUSY;p->course_reset_running=1;int e=course_exit_programs(p);p->course_reset_running=0;return e;}

/* Retire native continuation bookkeeping only after the real exit completed.
 * A first-use exit can have no preceding initializer. */
static int course_restart_abort_continue(struct ssx3_wscript_process *p,struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||!g||!p->map_process||!p->map_process->parent)return EINVAL;
 if(p->paired_scope_borrowers||p->object_stop_borrowers||p->vm_depth||p->vm_continuation||p->mission_frame.active||
    p->mission_current||p->mission_child_current||p->current_object||p->frame_transition||p->frame_transition_stage||
    p->challenge_ui_stage||p->challenge_failure.stage||p->cancel_sound.stage)return EBUSY;
 struct ssx3_runtime_cancel *c=&p->course_restart_cancel;ssx3_runtime_cancel_begin(c,p->course_reset_error?p->course_reset_error:p->course_exit_error?p->course_exit_error:p->challenge_enter_error);
 ssx3_runtime_cancel_join(c,&p->course_reset_out);
 if(p->course_reset_clear_owned){if(!p->course_reset_process)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_avalanche_clear_definitions_join_owned_continue(&p->course_reset_process->avalanche,&p->course_reset_owner,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);p->course_reset_clear_owned=0;
 }
 if(p->challenge_enter_stage){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_gameplay_course_input_reset_continue(g,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_wait_child(c,out,e,&child);}
 if(p->course_reset_stage==5)p->selected_player=p->course_reset_saved_player;
 p->course_reset_stage=p->course_exit_stage=p->challenge_enter_stage=0;
 p->course_reset_section=p->course_reset_record=p->course_exit_section=p->course_exit_record=0;
 p->challenge_enter_section=p->challenge_enter_record=0;p->course_reset_error=p->course_exit_error=p->challenge_enter_error=0;
 p->course_reset_owner=NULL;p->course_reset_process=NULL;p->course_reset_kind=p->course_reset_pending=0;p->course_reset_out=(struct ssx3_sound_cancel_outcome){0};
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_wscript_course_restart_owned_abort_continue(struct ssx3_wscript_process *p,struct ssx3_native_gameplay_state *g,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||!g||!caller)return EINVAL;
 if((p->course_reset_owner&&p->course_reset_owner!=caller)||(!p->course_reset_owner&&caller!=p)){out->completed=1;return 0;}
 if(p->course_reset_running)return EBUSY;
 return course_restart_abort_continue(p,g,out);
}
int ssx3_wscript_course_restart_abort_continue(struct ssx3_wscript_process *p,struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{return ssx3_wscript_course_restart_owned_abort_continue(p,g,p,out);}
int ssx3_wscript_course_restart_abort(struct ssx3_wscript_process *p,struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_wscript_course_restart_abort_continue(p,g,&out);return out.operation_error?out.operation_error:e;}
int ssx3_wscript_course_restart_programs_owned(struct ssx3_wscript_process *p,const void *caller)
{
 if(!p||!caller||p->course_reset_stage!=6)return EINVAL;if(p->course_reset_owner!=caller||p->course_reset_running)return EBUSY;
 if(!p->course_exit_stage){p->course_exit_section=p->course_exit_record=0;p->course_exit_stage=1;}
 p->course_reset_running=1;int e=course_exit_programs(p);p->course_reset_running=0;return e;
}
int ssx3_wscript_course_restart_programs(struct ssx3_wscript_process *p)
{return ssx3_wscript_course_restart_programs_owned(p,p);}
int ssx3_wscript_course_finish_exit_owned(struct ssx3_wscript_process *p,const void *caller)
{
 if(!p||!caller||p->course_reset_running||((p->course_reset_owner||caller!=p)&&p->course_reset_owner!=caller)||(p->course_reset_stage!=0&&p->course_reset_stage!=6)||p->course_exit_stage!=2||p->course_reset_error||p->course_exit_error)return EBUSY;
 if(p->paired_scope_borrowers||p->object_stop_borrowers||p->vm_depth)return EBUSY;
 p->course_reset_stage=0;p->course_exit_stage=0;
 p->challenge_enter_stage=0;p->challenge_enter_section=p->challenge_enter_record=0;p->challenge_enter_error=0;
 p->course_reset_owner=NULL;p->course_reset_process=NULL;p->course_reset_kind=p->course_reset_pending=0;p->course_reset_out=(struct ssx3_sound_cancel_outcome){0};return 0;
}

int ssx3_wscript_course_finish_exit(struct ssx3_wscript_process *p)
{return ssx3_wscript_course_finish_exit_owned(p,p);}
