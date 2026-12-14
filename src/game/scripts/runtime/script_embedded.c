#include "scripts/runtime/script_embedded.h"
#include "audio/process/sound_cancel_outcome.h"
#include "audio/mixer/voice_pool_actor.h"
#include <string.h>
void ssx3_native_script_embedded_construct(struct ssx3_native_script_embedded *owner)
{
 memset(owner,0,sizeof *owner);
 for(unsigned c=0;c<2;c++){
  struct ssx3_native_script_composite *module=&owner->composite[c];
  module->module.registry_slot=SIZE_MAX;module->selectors[0]=module->selectors[1]=-1;
  module->flags[2]=1;module->vector[3]=1.0f;
  /* F52F0 stores this exact source F32 constant with MOV. */
  const uint32_t limit_bits=0x4e6e6b28u;memcpy(&module->limit,&limit_bits,sizeof limit_bits);
  module->primary.registry_slot=SIZE_MAX;
  module->members[0]=&module->primary;
  module->module.handlers=module->members;module->module.count=10;
  for(unsigned i=0;i<9;i++){
   module->subordinate[i].handler.registry_slot=SIZE_MAX;
   module->subordinate[i].owner=module;
   module->subordinate[i].kind=9;
   module->members[i+1]=&module->subordinate[i].handler;
  }
 }
 ssx3_native_script_handler_six_construct(&owner->six);
 owner->four_channel.module.registry_slot=SIZE_MAX;
 owner->four_channel.handler.registry_slot=SIZE_MAX;
 owner->four_channel.members[0]=&owner->four_channel.handler;
 owner->four_channel.module.handlers=owner->four_channel.members;
 owner->four_channel.module.count=1;owner->four_channel.module.kind=5;
 for(unsigned i=0;i<4;i++)owner->four_channel.selectors[i][0]=owner->four_channel.selectors[i][1]=-1;
}

#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_archive_slots.h"
#include "scripts/runtime/script_program_asset.h"
#include "scripts/runtime/script_event_value.h"
#include "gameplay/states/transition_manager.h"
#include "audio/process/sound_process.h"
#include "audio/speech/speech.h"
#include "audio/process/sound_inherited.h"
#include "scripts/sound/script_sound_resources.h"
#include "audio/mixer/voice_pool.h"
#include "audio/music/voice.h"
#include "audio/music/context.h"
#include "audio/speech/schedule.h"
#include "scripts/runtime/script_pulse_value.h"
#include "services/process/process_callbacks.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/sound_view.h"
#include "player/manager/manager.h"
#include "player/speech/speech_identity.h"
#include "player/speech/speech_parameters.h"
#include "services/numeric/renderer_numeric.h"
#include "gameplay/views/view.h"
#include "gameplay/views/layout.h"
#include <errno.h>
#include <stddef.h>
#include <stdatomic.h>
#include <limits.h>
static struct ssx3_native_script_composite *primary_owner(struct ssx3_native_script_handler *h)
{return (struct ssx3_native_script_composite *)((char *)h - offsetof(struct ssx3_native_script_composite,primary));}
static int composite_accept(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,uint32_t command,unsigned char *accepted,int *error)
{
 struct ssx3_native_script_composite *c=primary_owner(h);*error=0;*accepted=0;
 if(command!=4)return 1;
 if(!scope||!scope->task||!scope->task->context||!scope->task->context->descriptor){*error=ENODATA;return 0;}
 *accepted=(unsigned char)(scope->task->context->descriptor->view==c->selected_index);return 1;
}
/* F4830 accepts commands 0..3 for the owning selected view. F4770 then
 * copies the signed kind from the command's real authored metadata. */
static int subordinate_accept(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,uint32_t command,unsigned char *accepted,int *error)
{struct ssx3_native_script_composite_handler *child=(struct ssx3_native_script_composite_handler *)h;
 *accepted=0;*error=0;if((int32_t)command>3)return 1;
 if(!scope||!scope->task||!scope->task->context||!scope->task->context->descriptor){*error=ENODATA;return 0;}
 if(scope->task->context->descriptor->view!=child->owner->selected_index)return 1;
 size_t offset=command==3?28u:33u;
 if(!scope->command||!scope->command->encoded_metadata||scope->command->metadata_bytes<=offset){*error=ENODATA;return 0;}
 *accepted=1;return 1;}
static int subordinate_joined(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,int *error)
{
 struct ssx3_native_script_composite_handler *child=(struct ssx3_native_script_composite_handler *)h;
 if(!scope||!scope->command||scope->command->observer_key>3||!scope->command->encoded_metadata){*error=ENODATA;return 0;}
 size_t offset=scope->command->observer_key==3?28u:33u;
 if(scope->command->metadata_bytes<=offset){*error=ENODATA;return 0;}
 int8_t kind;memcpy(&kind,scope->command->encoded_metadata+offset,1);child->kind=kind;*error=0;return 1;
}
static void subordinate_left(struct ssx3_native_script_handler *h)
{((struct ssx3_native_script_composite_handler *)h)->kind=9;}
/* F46E0 and 1FB20 are the actual selected virtual no-op bodies. */
static int subordinate_update(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *s,float t,uint32_t c,int *e)
{(void)h;(void)s;(void)t;(void)c;*e=0;return 1;}
static int subordinate_finish(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *s,float t,float d,uint32_t c,int *e)
{(void)h;(void)s;(void)t;(void)d;(void)c;*e=0;return 1;}
/* F53A0 selects actual owned targets and matching live subordinate handlers. */
static int channel_apply(struct ssx3_native_script_composite *c,unsigned channel,uint32_t kind)
{
 if(channel>=2)return ENOTSUP;
 if(c->pending_target)return EBUSY;
 int32_t selected=c->selectors[channel];
 if(selected<0){
  if(kind==9)return 0;
  for(unsigned i=0;i<2;i++)if(c->channel_targets[i]&&(int32_t)c->channel_targets[i]->module.active_groups<=0){selected=(int32_t)i;break;}
  if(selected<0)return 0;
 }
 if(selected>=2||!c->channel_targets[selected]||c->channel_targets[selected]->composite!=c)return EINVAL;
 struct ssx3_game_view_script_object *target=c->channel_targets[selected];
 if(kind==9){int e=ssx3_game_view_script_bind(target,NULL);if(e)return e;c->selectors[channel]=-1;return 0;}
 if(target->handler){
  for(unsigned i=0;i<9;i++)if(target->handler==&c->subordinate[i].handler&&(uint32_t)c->subordinate[i].kind==kind){c->selectors[channel]=selected;return 0;}
 }
 for(unsigned i=0;i<9;i++)if(c->subordinate[i].handler.scope&&(uint32_t)c->subordinate[i].kind==kind){
  c->pending_target=target;
  int e=ssx3_game_view_script_bind(target,&c->subordinate[i].handler);if(e)return e;
  c->pending_target=NULL;c->selectors[channel]=selected;return 0;
 }
 return 0;
}
static int selectors_empty(const struct ssx3_native_script_composite *c)
{return c->selectors[0]<0&&c->selectors[1]<0;}
static int event_view(struct ssx3_native_script_scope *scope,struct ssx3_native_script_value_view *v,int *error)
{
 if(!scope||!scope->constructed||!scope->command||!scope->command->encoded_metadata||!scope->command->metadata_bytes){*error=ENODATA;return 0;}
 ssx3_native_script_scope_first_value(scope,v);
 if(v->kind!=2){*error=ENOTSUP;return 0;}
 return 1;
}
static int channel_target(struct ssx3_native_script_composite *c,unsigned channel,struct ssx3_game_view_script_object **out)
{
 *out=NULL;if(channel>=2)return ENOTSUP;
 int32_t selected=c->selectors[channel];if(selected<0)return 0;
 if(selected>=2||!c->channel_targets[selected]||c->channel_targets[selected]->composite!=c)return EINVAL;
 *out=c->channel_targets[selected];return 0;
}
static int composite_event(struct ssx3_native_script_composite *c,struct ssx3_native_script_scope *scope,
 const struct ssx3_native_script_event_item *event,float time)
{
 if(!event||!event->extra||!event->extra_bytes)return ENODATA;
 if(event->slot>=2)return ENOTSUP;
 int8_t type;memcpy(&type,event->extra,1);
 if(type>=7){int error=channel_apply(c,1u-event->slot,9);if(error)return error;}
 else {struct ssx3_game_view_script_object *other=NULL;int error=channel_target(c,1u-event->slot,&other);if(error)return error;
  if(other)other->weight=0.0f;}
 int error=channel_apply(c,event->slot,event->kind);if(error)return error;
 c->flags[0]=0;
 if(type!=8&&event->parameter){
  c->flags[0]=1;
  if(type>0&&!c->transition)c->flags[0]=0;
  else if(type>0)return ssx3_transition_script_event(c->transition,scope,event,time);
 }
 return 0;
}
static int composite_update(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,float time,uint32_t changed,int *error)
{
 struct ssx3_native_script_composite *c=primary_owner(h);*error=0;
 if(!(changed&12))return 1;
 struct ssx3_native_script_value_view v;if(!event_view(scope,&v,error))return 0;
 if((changed&4)&&v.current.count){
  if(!v.extra.events||!v.extra.events->extra||!v.extra.events->extra_bytes){*error=ENODATA;return 0;}
  int8_t type;memcpy(&type,v.extra.events->extra,1);
  if(scope->command->encoded_metadata[0]&&v.current.count>1&&v.current.count<=INT32_MAX&&!c->flags[2]&&type==8)c->flags[1]=1;
  else {*error=composite_event(c,scope,v.extra.events,time);if(*error)return 0;}
 }
 if(changed&8){
  if(!v.current.count){
   if(c->transition){*error=ssx3_transition_script_stop(c->transition);if(*error)return 0;}
   *error=channel_apply(c,0,9);if(*error)return 0;
   *error=channel_apply(c,1,9);if(*error)return 0;
   return 1;
  }
  if(c->flags[1]){*error=composite_event(c,scope,v.extra.events,time);if(*error)return 0;c->flags[1]=0;}
  unsigned active=0;
  for(const struct ssx3_native_script_event_item *event=v.extra.events;event;event=event->next){
   if(event->slot>=2){*error=ENOTSUP;return 0;}active|=1u<<event->slot;
  }
  for(unsigned channel=0;channel<2;channel++)if(!(active&(1u<<channel))){*error=channel_apply(c,channel,9);if(*error)return 0;}
 }
 return 1;
}
static int composite_finish(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,float time,float elapsed,uint32_t changed,int *error)
{
 (void)changed;struct ssx3_native_script_composite *c=primary_owner(h);*error=0;
 struct ssx3_native_script_value_view v;if(!event_view(scope,&v,error))return 0;
 if(scope->command->encoded_metadata[0]){
  c->flags[2]=0;
  const struct ssx3_script_selection_services *services=c->runtime?c->runtime->frame_services:NULL;
  if(!services||!services->sound){*error=ENODATA;return 0;}
  struct ssx3_native_music_context *music=&services->sound->music;uint8_t enabled=0;float remaining;
  *error=ssx3_native_music_context_beat_remaining(music,services->sound->inherited.clock.actor,&enabled,&remaining);if(*error)return 0;
  if(enabled){
   if(ssx3_native_original_compare_f32(remaining,c->limit)==SSX3_NUM_GREATER){
    c->flags[2]=1;
    if(c->flags[1]){*error=composite_event(c,scope,v.extra.events,time);if(*error)return 0;c->flags[1]=0;}
   }
   c->limit=remaining;
  }else c->flags[2]=1;
 }
 if(!v.current.count||!c->flags[0])return 1;
 const struct ssx3_native_script_event_item *event=v.extra.events;
 if(!event||!event->extra||!event->extra_bytes){*error=ENODATA;return 0;}
 int8_t type;memcpy(&type,event->extra,1);
 if(type<0||type>7)return 1;
 if(type==7){
  if(!c->transition){*error=ENODATA;return 0;}
  *error=ssx3_transition_script_advance(c->transition,elapsed);if(*error)return 0;
  if((int32_t)c->transition->script.active_groups<=0)c->flags[0]=0;
  return 1;
 }
 if(type==0){
  float end=ssx3_native_original_u32_f32(event->start+event->parameter);
  if(ssx3_native_original_compare_f32(time,end)==SSX3_NUM_GREATER)c->flags[0]=0;
 }
 struct ssx3_game_view_script_object *selected=NULL,*other=NULL;
 *error=channel_target(c,event->slot,&selected);if(*error)return 0;
 *error=channel_target(c,1u-event->slot,&other);if(*error)return 0;
 if(type==0){
  if(!other){c->flags[0]=0;return 1;}
  float end=ssx3_native_original_u32_f32(event->start+event->parameter);
  int expired=ssx3_native_original_compare_f32(time,end)==SSX3_NUM_GREATER;
  if(expired)c->flags[0]=0;
  if(!selected){*error=ENODATA;return 0;}
  float weight=1.0f;
  if(!expired){
   int32_t start;memcpy(&start,&event->start,4);
   double delta=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(time),ssx3_native_original_i32_f32(start));
   weight=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(delta,ssx3_native_original_u32_f32(event->parameter)));
  }
  selected->weight=weight;other->weight=ssx3_native_original_sub_f32(1.0f,weight);return 1;
 }
 if(!c->transition){*error=ENODATA;return 0;}
 *error=ssx3_transition_script_advance(c->transition,elapsed);if(*error)return 0;
 if((int32_t)c->transition->script.active_groups<=0)c->flags[0]=0;
 if(!selected){*error=ENODATA;return 0;}
 if(c->flags[0]&&other){
  float end=ssx3_native_original_u32_f32(event->start+event->parameter);
  if(ssx3_native_original_compare_f32(time,end)==SSX3_NUM_LESS){other->weight=1.0f;selected->weight=0.0f;return 1;}
 }
 if(other)other->weight=0.0f;selected->weight=1.0f;return 1;
}
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/world/world.h"
#include "gameplay/world/game_world_parent.h"
#include "player/effects/effect_course.h"
#include "scripts/world/process.h"
#include "scripts/world/vm.h"
#include "gameplay/world/world_section_map.h"
#include "player/spray/game_splash.h"
#include "audio/world/sound_object_records.h"
#include "physics/sound/player_finish.h"
#include "audio/gameplay/sound_gameplay_events.h"
#include "frontend/ui/first_state_context.h"
#include <limits.h>
/* 166CF0 does not have 166CA0's precheck: absent map/function is an
 * unbacked dereference, not an invented successful call. */
static int four_world_call(struct ssx3_native_script_four_channel *o,struct ssx3_wscript_process *p,
 unsigned section,uint32_t name,struct ssx3_world_section_map **borrow)
{
 o->world_failed_generation=0;o->world_call_operation_error=0;
 if(!p||!p->map_process||section>=50)return ENODATA;
 if(borrow&&*borrow&&p->course_reset_error&&p->course_reset_stage&&p->course_reset_stage!=6&&
    o->runtime&&o->runtime->channel_owner&&o->runtime->channel_owner->module_stop_active){o->world_call_operation_error=p->course_reset_error;return p->course_reset_error;}
 struct ssx3_world_section_map_owner *owner=p->map_process->sections.slots[section];
 if(!owner||!owner->map)return ENODATA;
 struct ssx3_world_section_map *map=owner->map;
 if(borrow&&(!*borrow||(p->course_reset_stage&&p->course_reset_stage!=6)))return EBUSY;
 if(!ssx3_world_section_map_retain(map))return EOVERFLOW;
 struct ssx3_world_map_value empty={0},result={0};
 struct ssx3_world_map_value *entry=ssx3_world_section_map_lookup_integer(map,name,&empty);
 int e=0;
 if(!entry||entry->type!=5||!entry->value.program)e=ENODATA;
 else if(o->world_generation==UINT64_MAX)e=EOVERFLOW;
 else {
  /* This cookie identifies the actual VM invocation, including nested VM
   * dispatch; restore any outer loan before returning to its owner. */
  const void *previous_owner=p->vm_native_owner;uint64_t previous_generation=p->vm_native_generation;
  uint64_t generation=++o->world_generation;
  p->vm_native_owner=o;p->vm_native_generation=generation;
  e=ssx3_wscript_vm_execute(p,entry->value.program,entry->auxiliary,map,&result);
  p->vm_native_owner=previous_owner;p->vm_native_generation=previous_generation;
  if(e)o->world_failed_generation=generation;
 }
 ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
 ssx3_world_section_map_release(&map);return e;
}
static int four_world_pulse(struct ssx3_native_script_four_channel *o,struct ssx3_native_script_scope *scope,
 const struct ssx3_native_script_pulse_item *pulse)
{
 if(!scope||!scope->task||!scope->task->program_owner||!pulse||!pulse->extra||pulse->extra_bytes<4)return ENODATA;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 struct ssx3_native_gameplay_state *g=process?process->gameplay:NULL;
 if(!g||!g->course||!g->world||!g->actor_registry||!g->actor_registry->script_loan)return ENODATA;
 struct ssx3_wscript_process *p=g->actor_registry->script_loan;
 if(!p->map_process||p->map_process!=&g->world->maps||!p->actor_services)return ENODATA;
 int32_t section=-1;int e;
 if(scope->task->program_owner->asset.relative_frame_mode)section=g->course->mapping.section_by_name[43];
 else {int32_t course;e=ssx3_native_gameplay_current_course(g,&course);if(e)return e;
  e=ssx3_player_effect_course_section_for(&g->course->mapping,course,&section);if(e)return e;}
 if(section<0||section>=50)return ENODATA;
 uint32_t end;memcpy(&end,pulse->extra,4);
 int pair=end!=ssx3_ui_name_id("NoScript");
 for(unsigned i=0;i<o->world_pair_count;i++)if(o->world_pairs[i].name==end&&o->world_pairs[i].section==(unsigned)section)pair=0;
 struct ssx3_world_section_map_owner *owner=p->map_process->sections.slots[section];
 if(!owner||!owner->map)return ENODATA;
 if(o->world_script&&o->world_script!=p)return EBUSY;
 if(pair){/* Module+10..AF holds exactly twenty physical eight-byte pairs;
           * Source writes past that storage for a 21st distinct pair. */
  if(o->world_pair_count>=20)return ENOTSUP;
  if(p->paired_scope_borrowers==UINT_MAX||p->paired_section_borrowers[section]==UINT_MAX)return EOVERFLOW;
  if(!ssx3_world_section_map_retain(owner->map))return EOVERFLOW;
  if(!o->world_script){e=ssx3_wscript_actor_acquire(p);if(e){struct ssx3_world_section_map *map=owner->map;ssx3_world_section_map_release(&map);return e;}
   o->world_script=p;++p->paired_scope_borrowers;}
  ++p->paired_section_borrowers[section];
 }
 e=four_world_call(o,p,(unsigned)section,pulse->value,NULL);
 if(e){if(pair){--p->paired_section_borrowers[section];struct ssx3_world_section_map *map=owner->map;ssx3_world_section_map_release(&map);
   if(!o->world_pair_count){--p->paired_scope_borrowers;ssx3_wscript_actor_release(p);o->world_script=NULL;}}
  o->world_error=e;return e;}
 if(pair){unsigned i=o->world_pair_count++;o->world_pairs[i].name=end;o->world_pairs[i].section=(unsigned)section;o->world_pairs[i].map=owner->map;}
 return 0;
}
/* A fatal native VM failure can follow irreversible effects. Cancel the
 * unfinished operation and release only the native loans; never replay the
 * VM prefix or report that any unexecuted Source exit completed. */
static int four_world_release(struct ssx3_native_script_four_channel *o,int aborted)
{
 if(aborted&&o->sound&&o->world_failed_generation){
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_object_stop_abort_owned_continue(o->sound,o,o->world_failed_generation,&child);
  if(child.operation_error&&!o->leave_operation_error)o->leave_operation_error=child.operation_error;
  if(child.cleanup_error&&!o->leave_cleanup_error)o->leave_cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;o->world_failed_generation=0;
 }
 while(o->world_pair_cursor<o->world_pair_count){unsigned i=o->world_pair_cursor;
  if(!o->world_script||!o->world_script->paired_section_borrowers[o->world_pairs[i].section])return EINVAL;
  --o->world_script->paired_section_borrowers[o->world_pairs[i].section];
  ssx3_world_section_map_release(&o->world_pairs[i].map);++o->world_pair_cursor;
 }
 if(o->world_script){if(!o->world_script->paired_scope_borrowers)return EINVAL;
  int e=ssx3_wscript_actor_release(o->world_script);if(e)return e;
  --o->world_script->paired_scope_borrowers;o->world_script=NULL;}
 o->world_pair_cursor=o->world_pair_count=0;return 0;
}
static int four_world_leave(struct ssx3_native_script_four_channel *o)
{
 if(o->world_error)return four_world_release(o,1);
 while(o->world_pair_cursor<o->world_pair_count){unsigned i=o->world_pair_cursor;
  int e=four_world_call(o,o->world_script,o->world_pairs[i].section,o->world_pairs[i].name,&o->world_pairs[i].map);
  if(e){if(o->world_call_operation_error){if(!o->leave_operation_error)o->leave_operation_error=o->world_call_operation_error;}
   else if(!o->leave_cleanup_error)o->leave_cleanup_error=e;
   if(!o->world_error)o->world_error=e;return four_world_release(o,1);}
  --o->world_script->paired_section_borrowers[o->world_pairs[i].section];
  ssx3_world_section_map_release(&o->world_pairs[i].map);++o->world_pair_cursor;
 }
 return four_world_release(o,0);
}
/* F5C50 selects command7. F5FC0 visits World, music, DJ and effect locals
 * in that order; a later unsupported local cannot suppress an earlier call. */
static int four_accept(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,uint32_t command,unsigned char *accepted,int *error)
{(void)h;(void)scope;*error=0;*accepted=(unsigned char)(command==7);return 1;}
static int four_enter(struct ssx3_native_script_observer_module *module,struct ssx3_native_script_scope *scope,int32_t id,int *error)
{
 (void)id;struct ssx3_native_script_four_channel *o=(void *)((char *)module - offsetof(struct ssx3_native_script_four_channel,module));
 if(!o->runtime||!o->runtime->frame_services||!scope||scope->count!=5){*error=ENOTSUP;return 0;}
 if(o->sound||o->sound_resource||o->launch_active||o->world_script||o->world_pair_count||o->leave_active){*error=EBUSY;return 0;}
 struct ssx3_native_sound_context *sound=o->runtime->frame_services->sound;
 if(!sound){*error=ENODATA;return 0;}
 if(!sound->process||sound->process->published!=sound||sound->source_stopped||sound->process->retiring||sound->process->closing){*error=EBUSY;return 0;}
 if(sound->process->script_operations==UINT_MAX){*error=EOVERFLOW;return 0;}
 ++sound->process->script_operations;o->sound=sound;
 if(scope->task&&scope->task->program_owner&&o->runtime->course.sounds){
  struct ssx3_script_sound_resources *resources=o->runtime->course.sounds;
  int32_t key=(int32_t)scope->task->program_owner->asset.source_key;
  for(size_t i=0;i<resources->count;i++)if(resources->entries[i].archive&&resources->entries[i].source_key==key){
   if(resources->entries[i].scope_users==SIZE_MAX){*error=EOVERFLOW;return 0;}
   ++resources->entries[i].scope_users;o->sound_resource=&resources->entries[i];break;
  }
 }
 for(unsigned i=0;i<4;i++){o->selectors[i][0]=o->selectors[i][1]=-1;o->enabled[i]=0;}
 o->flags[0]=o->flags[1]=0;*error=0;return 1;
}
static int four_leave_owner(struct ssx3_native_script_four_channel *o,struct ssx3_native_script_scope *scope,int *done)
{
 *done=0;if(!o->leave_active){o->leave_active=1;o->leave_operation_error=o->launch_error?o->launch_error:o->world_error;}
 int e=four_world_leave(o);if(e)return e;
 if(o->launch_active){if(!o->sound)return ENODATA;
  if(o->launch_started){struct ssx3_sound_monitor_outcome child={0};
   e=ssx3_sound_inherited_stop_monitor(&o->sound->inherited,1,o->launch_handle,0.0f,&child);
   if(child.consumed_error&&!o->leave_cleanup_error)o->leave_cleanup_error=child.consumed_error;
   if(!child.backend_completed)return e?e:EBUSY;if(e&&!o->leave_cleanup_error)o->leave_cleanup_error=e;
   if(!o->launch_monitor&&o->launch_handle>=0){struct ssx3_audio_voice_pool *pool=o->sound->process->device.tick.pool;
    if(!pool||!pool->actor)return ENODEV;e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
    struct ssx3_audio_voice_group *voice=pool_lookup_locked(pool,(uint32_t)o->launch_handle);
    int released=voice?ssx3_audio_voice_pool_release_locked(pool,voice):0;if(!released)o->launch_handle=-1;
    int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(unlock&&!o->leave_cleanup_error)o->leave_cleanup_error=unlock;
    if(released)return released;
   }
   o->launch_started=0;
  }
  if(o->partial.count||o->partial.cleanup_error){struct ssx3_sound_cancel_outcome child={0};e=ssx3_audio_event_retained_abort_continue(o->sound->process->device.tick.pool,&o->partial,&child);
   if(child.operation_error&&!o->leave_operation_error)o->leave_operation_error=child.operation_error;
   if(child.cleanup_error&&!o->leave_cleanup_error)o->leave_cleanup_error=child.cleanup_error;if(!child.completed)return e?e:EBUSY;
  }
  struct ssx3_sound_context *context=&o->sound->inherited.context;if(context->depth!=o->launch_frame)return EBUSY;
  e=ssx3_sound_context_pop(context);if(e)return e;o->launch_active=0;o->launch_monitor=NULL;
 }
 for(unsigned i=0;i<4;i++)if(o->selectors[i][0]>=0){if(!o->sound)return ENODATA;struct ssx3_sound_monitor_outcome child={0};
  e=ssx3_sound_inherited_stop_monitor(&o->sound->inherited,1,o->selectors[i][0],0.0f,&child);
  if(child.consumed_error&&!o->leave_cleanup_error)o->leave_cleanup_error=child.consumed_error;
  if(!child.backend_completed)return e?e:EBUSY;
  o->selectors[i][0]=o->selectors[i][1]=-1;o->enabled[i]=0;if(e&&!o->leave_cleanup_error)o->leave_cleanup_error=e;
 }
 if(o->sound_resource){if(!o->sound_resource->scope_users)return EINVAL;--o->sound_resource->scope_users;o->sound_resource=NULL;}
 if(o->sound){if(!o->sound->process->script_operations)return EINVAL;--o->sound->process->script_operations;o->sound=NULL;}
 if(scope&&scope->constructed>=5){struct ssx3_native_script_value_view values[5];e=ssx3_native_script_scope_read_values(scope,values,5);
  if(e&&!o->leave_cleanup_error)o->leave_cleanup_error=e;if(!e&&values[4].current.count)ssx3_splash_draw_globals.script_reset=0;}
 o->launch_error=o->world_error=0;o->flags[0]=0;*done=1;return 0;
}
static int four_leave_continue(struct ssx3_native_script_observer_module *module,struct ssx3_native_script_scope *scope,int32_t id,struct ssx3_sound_cancel_outcome *out)
{
 (void)id;memset(out,0,sizeof *out);struct ssx3_native_script_four_channel *o=(void *)((char *)module - offsetof(struct ssx3_native_script_four_channel,module));
 int done=0,e=four_leave_owner(o,scope,&done);*out=(struct ssx3_sound_cancel_outcome){(unsigned)done,o->leave_operation_error,o->leave_cleanup_error};
 if(done){o->leave_active=0;o->leave_operation_error=o->leave_cleanup_error=o->world_call_operation_error=0;return out->cleanup_error;}return e?e:EBUSY;
}
static int four_leave(struct ssx3_native_script_observer_module *module,struct ssx3_native_script_scope *scope,int32_t id,int *error)
{
 struct ssx3_sound_cancel_outcome out={0};int e=four_leave_continue(module,scope,id,&out);
 *error=out.completed&&out.operation_error?out.operation_error:e;return out.completed&&!*error;
}
static int four_dj0(const struct ssx3_script_selection_services *s)
{
 if(!s||!s->sound)return ENODATA;
 int consumed=0,e=ssx3_sound_gameplay_career_speech(s->sound,&consumed);
 if(e||!consumed)return e?e:EBUSY;
 if(s->sound->music.playlist_enabled)return 0;
 struct ssx3_sound_song_choice choice={0};int done=0;
 e=ssx3_sound_gameplay_choose_song(s->sound,&choice,&done);
 if(e||!done)return e?e:EBUSY;
 int committed=0;
 return ssx3_sound_script_music_schedule(s->sound,10,3,1,&committed);
}
static int four_dj_char(const struct ssx3_script_selection_services *s,uint32_t event_id)
{
 if(!s||!s->sound||!s->players||!s->service_data)return ENODATA;
 struct ssx3_native_sound_context *sound=s->sound;
 if(!sound->process||!sound->process->callbacks||!sound->settings.actor)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(ssx3_native_float_equal(sound->settings.values[3].requested,0.0f))return 0;
 int e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,(int32_t)event_id,NULL,11,0,NULL,0,&accepted);
 if(!e&&accepted){
  struct ssx3_game_configuration *config=NULL;int native=0;
  if(!ssx3_game_services_configuration(sound->process->services,&config,&native))e=native?native:EIO;
  else if(!config)e=ENODATA;
  if(!e){
   unsigned language=(config->current.flags>>22)&7u;
   struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event_id,.parameter_count=2};
   request.parameters[0]=language==1?2:language==2?4:language==3?8:1;
   if(s->players->player_count<1||!s->players->players[0])e=ENODATA;
   else{
    int32_t character,variant;
    e=ssx3_player_speech_identity(sound->process->services,s->service_data,s->players->players[0],0,&character);
    if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,s->players->players[0],1,&variant);
    if(!e){request.parameters[1]=(int32_t)ssx3_player_speech_other_character_mask(character,variant);
     int queued=0;e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);}
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}
static int four_dj_course(const struct ssx3_script_selection_services *s,uint32_t pulse)
{
 if(!s||!s->sound)return ENODATA;
 struct ssx3_native_sound_context *sound=s->sound;
 if(!sound->process||!sound->process->callbacks||!sound->settings.actor)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process)return ENODEV;
 if(process->gameplay){
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  int e=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(e)return e;
  (void)views;if(state&&*state!=0&&*state<10)return 0;
 }
 unsigned vol_slot=pulse==3?3u:2u;
 if(ssx3_native_float_equal(sound->settings.values[vol_slot].requested,0.0f))return 0;
 int present=0,e=ssx3_game_services_kind_access(sound->process->services,0,&present);if(e)return e;
 if(!present)return ENODATA;
 uint32_t event_id=pulse==3?0x20c3u:pulse==8?0x20c8u:pulse==10?0x20cau:pulse==12?0x20ccu:0x20bau;
 int32_t channel=pulse==3?11:10;
 e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,(int32_t)event_id,NULL,channel,0,NULL,0,&accepted);
 if(!e&&accepted){
  struct ssx3_game_configuration *config=NULL;int native=0;
  if(!ssx3_game_services_configuration(sound->process->services,&config,&native))e=native?native:EIO;
  else if(!config)e=ENODATA;
  if(!e){
   int32_t ci=process->game_mode.selection.course;
   if((uint32_t)ci>=23u)e=ERANGE;
   else{
    int32_t course=process->game_mode.map_catalog.course_id[ci];
    static const uint32_t course_masks[17]={0x1u,0x2u,0x4u,0x8u,0x10u,0x40u,0x80u,0x100u,0x200u,0x400u,0x800u,0x1000u,0x2000u,0x4000u,0x8000u,0x10000u,0x20000u};
    static const uint8_t peak_masks[22]={1,1,2,2,4,1,2,4,1,2,4,1,2,4,1,2,4,1,1,2,2,4};
    unsigned language=(config->current.flags>>22)&7u;
    struct ssx3_speech_request request={.event_id=UINT32_C(0x01000000)|event_id,.parameter_count=2};
    request.parameters[0]=language==1?2:language==2?4:language==3?8:1;
    if(pulse==3||pulse==12){
     request.parameters[1]=(uint32_t)course<17u?(int32_t)course_masks[course]:0;
     if(pulse==12){request.parameter_count=3;request.parameters[2]=3;}
    }else if(pulse==10){
     if(!s->players||!s->service_data||s->players->player_count<1||!s->players->players[0])e=ENODATA;
     else{
      int32_t character,variant;
      e=ssx3_player_speech_identity(sound->process->services,s->service_data,s->players->players[0],0,&character);
      if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,s->players->players[0],1,&variant);
      if(!e){request.parameter_count=3;request.parameters[1]=(int32_t)ssx3_player_speech_other_character_mask(character,variant);
       request.parameters[2]=(uint32_t)course<22u?(int32_t)peak_masks[course]:0;}
     }
    }else request.parameters[1]=(uint32_t)course<22u?(int32_t)peak_masks[course]:0;
    if(!e){int queued=0;e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);}
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}
/* 118AE0: selected competitor, language and placement are borrowed from the
 * live Source owners. The Speech queue makes its own real RNG decision. */
static int four_dj7(const struct ssx3_script_selection_services *s)
{
 if(!s||!s->sound)return ENODATA;
 struct ssx3_native_sound_context *sound=s->sound;
 if(!sound->process||!sound->process->callbacks||!sound->settings.actor)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring)return EBUSY;
 if(ssx3_native_float_equal(sound->settings.values[3].requested,0.0f))return 0;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process)return ENODEV;
 if(process->gameplay){
  const struct ssx3_native_game_view_layout *views=NULL;const int32_t *state=NULL;
  int e=ssx3_native_gameplay_sound_view(process->gameplay,&views,&state);if(e)return e;
  (void)views;if(state&&*state!=0&&*state<10)return 0;
 }
 int present=0,e=ssx3_game_services_kind_access(sound->process->services,0,&present);if(e)return e;
 if(!present)return ENODATA;
 struct ssx3_game_mode_process *mode=&process->game_mode;
 unsigned selected=mode->selection.session==2&&mode->ranks[1]<mode->ranks[0]?1:0;
 e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,0x20c7,NULL,11,0,NULL,0,&accepted);
 if(!e&&accepted){
  struct ssx3_game_configuration *config=NULL;int native=0;
  if(!ssx3_game_services_configuration(sound->process->services,&config,&native))e=native?native:EIO;
  else if(!config)e=ENODATA;
  struct ssx3_speech_request request={.event_id=UINT32_C(0x010020c7),.parameter_count=3};
  if(!e){unsigned language=(config->current.flags>>22)&7u;
   request.parameters[0]=language==1?2:language==2?4:language==3?8:1;
   if(!s->players||!s->service_data||s->players->player_count<0||selected>=(unsigned)s->players->player_count||!s->players->players[selected])e=ENODATA;
   else {int32_t character,variant;
    e=ssx3_player_speech_identity(sound->process->services,s->service_data,s->players->players[selected],0,&character);
    if(!e)e=ssx3_player_speech_identity(sound->process->services,s->service_data,s->players->players[selected],1,&variant);
    if(!e)request.parameters[1]=(int32_t)ssx3_player_speech_other_character_mask(character,variant);
   }
  }
  if(!e){
   e=ssx3_game_services_kind_access(sound->process->services,13,&present);
   struct ssx3_mode_award_words *words=NULL;
   if(!e&&mode->selection.session!=2&&!present)e=ENODATA;
   if(!e&&mode->selection.session!=2)e=ssx3_game_services_award_words_borrow_marshaled(sound->process->services,&words);
   if(!e&&mode->selection.session!=2&&!words)e=ENODATA;
   /* 52390 leaves +C uninitialized until 52EC0/54490 writes it; Source
    * skips the read for session 2. */
   if(!e&&mode->selection.session!=2&&!words->initialized)e=ENODATA;
   if(!e){int32_t rank=mode->ranks[selected];
    request.parameters[2]=mode->selection.session!=2&&words->medal==0?8:rank==0?1:rank==1?2:rank==2?4:0;
    int queued=0;e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}
/* 118C00, reached by command7 DJ pulse15. The mapping and request remain
 * real Speech owners; queue admission makes its own selection/RNG decision. */
static int four_dj15(const struct ssx3_script_selection_services *s)
{
 if(!s||!s->sound)return ENODATA;
 struct ssx3_native_sound_context *sound=s->sound;
 if(!sound->process||!sound->process->callbacks||!sound->settings.actor)return ENODATA;
 if(!ssx3_process_callbacks_is_actor(sound->process->callbacks))return EPERM;
 if(sound->process->published!=sound||sound->source_stopped||sound->process->retiring||sound->process->closing)return EBUSY;
 if(ssx3_native_float_equal(sound->settings.values[3].requested,0.0f))return 0;
 int e=ssx3_native_audio_actor_lock(sound->settings.actor);if(e)return e;
 int accepted=0;e=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,0x20bb,NULL,11,0,NULL,0,&accepted);
 if(!e&&accepted){
  struct ssx3_game_configuration *config=NULL;int native=0;
  if(!ssx3_game_services_configuration(sound->process->services,&config,&native))e=native?native:EIO;
  else if(!config)e=ENODATA;
  unsigned language=config?(config->current.flags>>22)&7u:0;
  int present=0;if(!e)e=ssx3_game_services_kind_access(sound->process->services,0,&present);
  struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
  if(!e&&!p)e=ENODATA;
  if(!e){
   int32_t course=p->game_mode.selection.course;
   if(course<0||course>=23)e=ERANGE;
   else {
    static const uint32_t masks[17]={1u,2u,4u,8u,16u,64u,128u,256u,512u,1024u,2048u,4096u,8192u,16384u,32768u,65536u,131072u};
    int32_t id=p->game_mode.map_catalog.course_id[course];
    struct ssx3_speech_request request={.event_id=UINT32_C(0x010020bb),.parameter_count=2};
    request.parameters[0]=language<4?(int32_t)(UINT32_C(1)<<language):1;
    request.parameters[1]=(uint32_t)id<17?(int32_t)masks[id]:0;
    int queued=0;e=ssx3_speech_schedule_enqueue(&sound->process->speech_schedule,&request,&queued);
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(sound->settings.actor);return e?e:unlock;
}
static int four_sound_event_locked(struct ssx3_native_script_four_channel *o,const struct ssx3_native_script_event_item *event)
{
 if(!o->sound||!o->sound_resource||!o->sound_resource->ready||!event->extra||!event->extra_bytes)return ENODATA;
 if(o->launch_active)return o->launch_error?o->launch_error:EBUSY;
 struct ssx3_native_sound_context *s=o->sound;int32_t effect_id=o->sound_resource->effect_id;
 if(effect_id<0||(size_t)effect_id>=s->inherited.effects.count)return ERANGE;
 struct ssx3_sound_context *context=&s->inherited.context;
 int e=ssx3_sound_context_push(context);if(e)return e;
 o->launch_active=1;o->launch_frame=context->depth;o->launch_handle=-1;o->launch_monitor=NULL;
 int32_t frame=context->depth;int8_t byte;memcpy(&byte,event->extra,1);
 int32_t volume=byte<0?0:byte;
 context->base_volume[frame]=volume;context->current[frame].layer.volume=(int8_t)volume;
 /* 108BE0(4,0) selects the independent +5F18 effect gain array. */
 context->volume_control[frame]=&s->settings.effect_gains[0];
 context->frame_flag[frame]=0;
 e=ssx3_sound_context_scale_volume(context,*context->volume_control[frame]);
 if(e)return o->launch_error=e;
 struct ssx3_script_sound_effect *effect=&s->inherited.effects.states[effect_id];
 int32_t bank=effect->state==1?effect->bank_slot:-1;
 struct ssx3_audio_event_result r=ssx3_audio_event_start_owned(&s->process->device.banks,s->process->device.tick.pool,
  &s->process->device.notifications,&s->process->device.random,(int16_t)bank,event->kind,&context->current[frame],&o->partial);
 o->launch_started=1;o->launch_handle=r.game_result;
 e=r.native_error?r.native_error:r.partial?EIO:0;if(e)return o->launch_error=e;
 if(r.game_result>=0||!context->close_on_end[frame]){
  e=ssx3_sound_monitor_open_effect(&s->inherited,r.game_result,-1,(int32_t)event->kind,volume,&o->launch_monitor);
  if(o->launch_monitor)o->launch_monitor->bank_slot=bank;
  if(e)return o->launch_error=e;
 }
 e=ssx3_sound_context_pop(context);if(e)return o->launch_error=e;
 o->launch_active=o->launch_started=0;o->launch_monitor=NULL;
 o->selectors[event->slot][0]=r.game_result;o->selectors[event->slot][1]=(int32_t)event->kind;o->enabled[event->slot]=0;
 return 0;
}
static int four_sound_event(struct ssx3_native_script_four_channel *o,const struct ssx3_native_script_event_item *event)
{
 if(!o->sound)return ENODATA;
 int e=ssx3_sound_source_context_enter(o->sound);if(e)return e;
 e=four_sound_event_locked(o,event);
 int unlock=ssx3_native_audio_actor_unlock(o->sound->inherited.clock.actor);return e?e:unlock;
}
static int four_update(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,float time,uint32_t changed,int *error)
{
 struct ssx3_native_script_four_channel *o=(void *)((char *)h - offsetof(struct ssx3_native_script_four_channel,handler));
 struct ssx3_native_script_value_view v[5];*error=ssx3_native_script_scope_read_values(scope,v,5);if(*error)return 0;
 if(v[0].kind!=3||v[1].kind!=3||v[2].kind!=3||v[3].kind!=1||v[4].kind!=2){*error=ENOTSUP;return 0;}
 const struct ssx3_script_selection_services *s=o->runtime?o->runtime->frame_services:NULL;
 if(!s||s->sound!=o->sound){*error=ENODATA;return 0;}
 for(uint32_t i=0;i<v[0].current.count;i++){
  *error=four_world_pulse(o,scope,&v[0].extra.pulses[i]);if(*error)return 0;
 }
 if(changed&8u)ssx3_splash_draw_globals.script_reset=0;
 if(changed&4u)ssx3_splash_draw_globals.script_reset=1;
 for(uint32_t i=0;i<v[1].current.count;i++){
  uint32_t pulse=v[1].extra.pulses[i].value;if(pulse==255)continue;
  if(!s||!s->sound){*error=ENODATA;return 0;}
  *error=ssx3_sound_script_music_pulse(s->sound,(int32_t)pulse);if(*error)return 0;
 }
 for(uint32_t i=0;i<v[2].current.count;i++)if(v[2].extra.pulses[i].value!=17){
  uint32_t pulse=v[2].extra.pulses[i].value;
  if(pulse==16){o->flags[1]=1;continue;}
  if(pulse==0)*error=four_dj0(s);
  else if(pulse==1)*error=four_dj_char(s,0x20c1u);
  else if(pulse==2)*error=four_dj_char(s,0x20c2u);
  else if(pulse==3||pulse==8||pulse==10||pulse==12||pulse==14)*error=four_dj_course(s,pulse);
  else if(pulse==5){
   if(!s->players||s->players->player_count<1||!s->players->players[0]){*error=ENODATA;return 0;}
   *error=ssx3_sound_finish_rank_speech(s->sound,s->players->players[0],1);
  }
  else if(pulse==7)*error=four_dj7(s);
  else if(pulse==15)*error=four_dj15(s);
  else *error=0;
  if(*error)return 0;o->flags[0]=1;
 }
 if(changed&2u){
  for(unsigned i=0;i<4;i++)if(o->selectors[i][0]>=0)o->enabled[i]=1;
  for(const struct ssx3_native_script_event_item *event=v[3].extra.events;event;event=event->next){
   if(event->slot>=4){*error=ERANGE;return 0;}o->enabled[event->slot]=0;
  }
 }
 if(changed&1u)for(const struct ssx3_native_script_event_item *event=v[3].extra.events;event;event=event->next){
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(ssx3_native_original_i32_f32((int32_t)event->start),time);
  /* F61A1's TEST AH,5 / JNP stops only for start < time. Preserve the
   * original skipped-over-key behavior and unordered comparison. */
  if(order==SSX3_NUM_LESS)break;
  if(event->slot>=4){*error=ERANGE;return 0;}unsigned slot=event->slot;
  if(o->selectors[slot][0]>=0){
   if(o->selectors[slot][1]==(int32_t)event->kind)continue;
   struct ssx3_sound_monitor_outcome out={0};
   *error=ssx3_sound_inherited_stop_monitor(&o->sound->inherited,1,o->selectors[slot][0],0.0f,&out);
   if(out.backend_completed)o->selectors[slot][0]=o->selectors[slot][1]=-1;
   if(*error||!out.backend_completed){if(!*error)*error=EBUSY;return 0;}
  }
  *error=four_sound_event(o,event);if(*error)return 0;
 }
 return 1;
}
/* F5D90 reaps the four real monitor handles; the pulse16 continuation
 * invokes FC260 only after voice0 reports ready, and stays guarded there. */
static int four_finish(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,float time,float elapsed,uint32_t changed,int *error)
{
 (void)scope;(void)time;(void)elapsed;(void)changed;
 struct ssx3_native_script_four_channel *o=(void *)((char *)h - offsetof(struct ssx3_native_script_four_channel,handler));
 const struct ssx3_script_selection_services *s=o->runtime?o->runtime->frame_services:NULL;
 *error=0;
 for(unsigned i=0;i<4;i++)if(o->selectors[i][0]>=0){
  if(!s||!s->sound){*error=ENODATA;return 0;}
  int32_t handle=o->selectors[i][0];
  if(o->enabled[i]){
   struct ssx3_sound_monitor_outcome outcome={0};
   int e=ssx3_sound_inherited_stop_monitor(&s->sound->inherited,1,handle,0.0f,&outcome);
   if(e&&!outcome.backend_completed){*error=e;return 0;}
   o->selectors[i][0]=o->selectors[i][1]=-1;o->enabled[i]=0;
   if(e){*error=e;return 0;}
  }else{
   struct ssx3_sound_bank_monitor *monitor=NULL;
   int e=ssx3_sound_inherited_find_monitor(&s->sound->inherited,1,handle,&monitor);
   if(e){*error=e;return 0;}
   if(!monitor){o->selectors[i][0]=o->selectors[i][1]=-1;o->enabled[i]=0;}
  }
 }
 if(o->flags[1]){
  if(!s||!s->sound||!s->sound->settings.actor){*error=ENODATA;return 0;}
  int e=ssx3_native_audio_actor_lock(s->sound->settings.actor);if(e){*error=e;return 0;}
  int ready=0;e=ssx3_sound_speech_voice_ready(&s->sound->speech,0,&ready);
  int unlock=ssx3_native_audio_actor_unlock(s->sound->settings.actor);
  if(e||unlock){*error=e?e:unlock;return 0;}
  if(ready){
   int32_t phase=atomic_load(&o->runtime->execution_phase);
   /* Source indexes the primary pair. Phase2 is outside that allocation. */
   if(phase<0||phase>=2){*error=ENOTSUP;return 0;}
   o->flags[1]=0;
   *error=ssx3_script_course_pause(o->runtime,(unsigned)phase,1,1);if(*error)return 0;
  }else o->flags[1]=0;
 }
 return 1;
}
static const struct ssx3_native_script_module_ops four_module_ops={four_enter,four_leave,four_leave_continue};
static const struct ssx3_native_script_handler_ops four_ops={.accept=four_accept,.update=four_update,.finish=four_finish};
static const struct ssx3_native_script_handler_ops primary_ops={.accept=composite_accept,.update=composite_update,.finish=composite_finish};
static const struct ssx3_native_script_handler_ops subordinate_ops={.accept=subordinate_accept,.update=subordinate_update,
 .finish=subordinate_finish,.joined=subordinate_joined,.left=subordinate_left};
/* F45E0/F4630 visit every actual registered handler in module order.
 * Validate native ownership before publishing any selector writes. */
static int composite_script_selectors(struct ssx3_native_script_composite *c,int32_t id)
{
 if(!c->runtime)return ENODATA;
 struct ssx3_native_script_observer_registry *r=&c->runtime->observers;
 for(size_t n=0;n<c->module.registered;n++){
  struct ssx3_native_script_handler *h=c->module.handlers[n];
  if(!h||h->registry_slot>=30||r->entries[h->registry_slot].handler!=h||
     r->entries[h->registry_slot].module_slot!=c->module.registry_slot)return EINVAL;
 }
 for(size_t n=0;n<c->module.registered;n++)
  r->entries[c->module.handlers[n]->registry_slot].script_id=id;
 return 0;
}
static int composite_enter(struct ssx3_native_script_observer_module *m,struct ssx3_native_script_scope *scope,int32_t id,int *error)
{
 (void)scope;struct ssx3_native_script_composite *c=(struct ssx3_native_script_composite *)((char *)m - offsetof(struct ssx3_native_script_composite,module));
 c->enter_declined=1;
 if(!c->runtime){*error=ENODATA;return 0;}
 if(atomic_load_explicit(&c->runtime->execution_phase,memory_order_acquire)!=2){
  struct ssx3_native_gameplay_state *g=c->runtime->channel_owner;
  if(!g||!g->constructed||g->script_channels!=c->runtime||!c->runtime->phase_borrowers){*error=ENOTSUP;return 0;}
 }
 if(!selectors_empty(c)||c->leave_selectors_cleared){*error=ENOTSUP;return 0;}
 /* F5730 stamps the script before F52F0 resets the composite. */
 *error=composite_script_selectors(c,id);if(*error)return 0;
 c->enter_declined=0;memset(c->flags,0,sizeof c->flags);c->flags[2]=1;
 /* F5730 calls the complete F52F0 reset before FocusMan snapshots +100. */
 c->vector[0]=c->vector[1]=c->vector[2]=0.0f;c->vector[3]=1.0f;
 c->pending_value=0;c->tail_flag=0;
 const uint32_t limit_bits=UINT32_C(0x4e6e6b28);memcpy(&c->limit,&limit_bits,4);
 if(ssx3_script_course_task_selected(c->runtime,scope->task)){
  struct ssx3_native_gameplay_state *g=c->runtime->channel_owner;
  if(!g||!g->players||!g->players->focus){*error=ENODATA;return 0;}
  *error=ssx3_player_focus_register(g->players->focus,&c->focus_box);if(*error)return 0;
  c->focus_owner=g->players->focus;
 }
 *error=0;return 1;
}
static int composite_leave(struct ssx3_native_script_observer_module *m,struct ssx3_native_script_scope *scope,int32_t id,int *error)
{
 (void)scope;(void)id;struct ssx3_native_script_composite *c=(struct ssx3_native_script_composite *)((char *)m - offsetof(struct ssx3_native_script_composite,module));
 if(c->enter_declined){c->enter_declined=0;*error=0;return 1;}
 /* F57A0 clears selectors first. On native cleanup failure retain this
  * prefix; observer state 3 excludes new attachment until leave completes. */
 if(!c->leave_selectors_cleared){
  *error=composite_script_selectors(c,-1);if(*error)return 0;
  c->leave_selectors_cleared=1;
 }
 if(c->pending_target){*error=ssx3_game_view_script_bind(c->pending_target,NULL);if(*error)return 0;c->pending_target=NULL;}
 *error=channel_apply(c,0,9);if(*error)return 0;
 *error=channel_apply(c,1,9);if(*error)return 0;
 if(c->transition){*error=ssx3_transition_script_stop(c->transition);if(*error)return 0;}
 if(c->focus_owner){*error=ssx3_player_focus_unregister(c->focus_owner,&c->focus_box);if(*error)return 0;c->focus_owner=NULL;}
 memset(c->flags,0,sizeof c->flags);c->flags[2]=1;c->leave_selectors_cleared=0;*error=0;return 1;
}
static int composite_leave_continue(struct ssx3_native_script_observer_module *m,struct ssx3_native_script_scope *scope,int32_t id,struct ssx3_sound_cancel_outcome *out)
{
 memset(out,0,sizeof *out);struct ssx3_native_script_composite *c=(struct ssx3_native_script_composite *)((char *)m - offsetof(struct ssx3_native_script_composite,module));
 if(!c->leave_active){c->leave_active=1;
  if(c->pending_target&&c->pending_target->native_error)c->leave_operation_error=c->pending_target->native_error;
  for(unsigned i=0;i<2;i++)if(c->channel_targets[i]&&c->channel_targets[i]->native_error&&!c->leave_operation_error)c->leave_operation_error=c->channel_targets[i]->native_error;
  if(c->transition&&c->transition->script_error&&!c->leave_operation_error)c->leave_operation_error=c->transition->script_error;
 }
 int e=0,done=composite_leave(m,scope,id,&e);out->operation_error=c->leave_operation_error;
 if(done){out->completed=1;c->leave_active=0;c->leave_operation_error=0;return 0;}return e?e:EBUSY;
}
int ssx3_native_script_composite_frame(struct ssx3_native_script_composite *c)
{
 if(!c||!c->runtime)return EINVAL;
 if((int32_t)c->module.active_groups<=0)return 0;
 struct ssx3_native_gameplay_state *g=c->runtime->channel_owner;
 if(!g||!g->views||c->selected_index<0||c->selected_index>=2)return ENODATA;
 struct ssx3_game_view *view=g->views->owned_views[c->selected_index];
 if(!view||!view->constructed)return ENODATA;
 memcpy(c->vector,view->camera.position,sizeof c->vector);
 return c->primary.scope?0:channel_apply(c,0,0);
}
int ssx3_native_script_embedded_frame(struct ssx3_native_script_embedded *e)
{
 if(!e)return EINVAL;
 for(unsigned i=0;i<2;i++){int error=ssx3_native_script_composite_frame(&e->composite[i]);if(error)return error;}
 int error=0;
 return four_finish(&e->four_channel.handler,e->four_channel.handler.scope,0.0f,0.0f,0,&error)?0:(error?error:EIO);
}
static const struct ssx3_native_script_module_ops composite_module_ops={composite_enter,composite_leave,composite_leave_continue};
int ssx3_native_script_embedded_register(struct ssx3_native_script_embedded *e,struct ssx3_native_script_runtime *r,int *error)
{
 if(!e||!r||!error)return 0;*error=0;if(e->removing){*error=EBUSY;return 0;}
 if(!r->archives||!r->archives->channel){*error=ENODATA;return 0;}
 if(r->observers.embedded&&r->observers.embedded!=e){*error=EBUSY;return 0;}
 r->observers.embedded=e;
 for(int i=0;i<2;i++){
  struct ssx3_native_script_composite *c=&e->composite[i];c->runtime=r;c->selected_index=i;c->primary.ops=&primary_ops;c->module.ops=&composite_module_ops;
  for(unsigned j=0;j<9;j++)c->subordinate[j].handler.ops=&subordinate_ops;
  if(c->module.registered==c->module.count){
   if(c->module.registry_slot>=20||r->observers.modules[c->module.registry_slot]!=&c->module){*error=EBUSY;return 0;}
   continue;
  }
  size_t slot;if(!ssx3_native_script_observer_module_register(&r->observers,&c->module,&slot,error))return 0;
 }
 struct ssx3_native_script_observer_module *six=&e->six.module,*four=&e->four_channel.module;
 size_t slot;
 if(six->registered==six->count){if(six->registry_slot>=20||r->observers.modules[six->registry_slot]!=six){*error=EBUSY;return 0;}}
 else if(!ssx3_native_script_observer_module_register(&r->observers,six,&slot,error))return 0;
 e->four_channel.handler.ops=&four_ops;
 e->four_channel.module.ops=&four_module_ops;e->four_channel.runtime=r;
 if(four->registered==four->count){if(four->registry_slot>=20||r->observers.modules[four->registry_slot]!=four){*error=EBUSY;return 0;}}
 else if(!ssx3_native_script_observer_module_register(&r->observers,four,&slot,error))return 0;
 return 1;
}
int ssx3_native_script_embedded_remove_continue(struct ssx3_native_script_embedded *e,struct ssx3_native_script_runtime *r,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);if(!e||!r)return EINVAL;
 out->operation_error=e->remove_operation_error;out->cleanup_error=e->remove_cleanup_error;
 if(r->observers.embedded!=e)return EINVAL;
 for(int i=0;i<2;i++)if(e->composite[i].pending_target||e->composite[i].transition||e->composite[i].channel_targets[0]||e->composite[i].channel_targets[1])return EBUSY;
 e->removing=1;struct ssx3_native_script_observer_module *modules[4]={&e->composite[0].module,&e->composite[1].module,&e->six.module,&e->four_channel.module};
 for(int i=0;i<4;i++)if(modules[i]->registry_slot!=SIZE_MAX){struct ssx3_sound_cancel_outcome child={0};
  int current=ssx3_native_script_observer_module_remove_continue(&r->observers,modules[i]->registry_slot,&child);
  if(child.operation_error&&!e->remove_operation_error)e->remove_operation_error=child.operation_error;
  if(child.cleanup_error&&!e->remove_cleanup_error)e->remove_cleanup_error=child.cleanup_error;
  out->operation_error=e->remove_operation_error;out->cleanup_error=e->remove_cleanup_error;if(!child.completed)return current?current:EBUSY;
 }
 r->observers.embedded=NULL;e->removing=0;*out=(struct ssx3_sound_cancel_outcome){1,e->remove_operation_error,e->remove_cleanup_error};
 e->remove_operation_error=e->remove_cleanup_error=0;return out->cleanup_error;
}
int ssx3_native_script_embedded_remove(struct ssx3_native_script_embedded *e,struct ssx3_native_script_runtime *r,int *error)
{
 if(!error)return 0;struct ssx3_sound_cancel_outcome out={0};int current=ssx3_native_script_embedded_remove_continue(e,r,&out);
 *error=out.completed&&out.operation_error?out.operation_error:current;return out.completed&&!*error;
}
int ssx3_native_script_embedded_transition(struct ssx3_native_script_embedded *e,int32_t index,struct ssx3_transition_manager *m)
{
 if(!e||index<0||index>=2)return EINVAL;struct ssx3_native_script_composite *c=&e->composite[index];
 if(m){
  if(!c->runtime||c->module.registry_slot>=20||c->runtime->observers.modules[c->module.registry_slot]!=&c->module||c->module.registered!=c->module.count)return ENODATA;
  if(c->transition&&c->transition!=m)return EBUSY;c->transition=m;return 0;
 }
 if(c->transition){
  if((int32_t)c->transition->script.active_groups>0){int error=ssx3_transition_script_stop(c->transition);if(error)return error;c->flags[0]=0;}
  c->transition=NULL;
 }
 return 0;
}

/* F5110 publishes the first free real target, then F49A0 stores its parent.
 * A full Source pair simply declines the additional association. */
int ssx3_native_script_embedded_channel_bind(struct ssx3_native_script_embedded *e,int32_t index,struct ssx3_game_view_script_object *object)
{
 if(!e||!object||index<0||index>=2||object->composite)return EINVAL;
 struct ssx3_native_script_composite *c=&e->composite[index];
 if(!c->runtime||c->module.registry_slot>=20||c->runtime->observers.modules[c->module.registry_slot]!=&c->module||
    object->module.registry_slot>=20||c->runtime->observers.modules[object->module.registry_slot]!=&object->module)return ENODATA;
 for(unsigned i=0;i<2;i++)if(!c->channel_targets[i]){c->channel_targets[i]=object;object->composite=c;return 0;}
 return 0;
}
/* F51B0 retires the object's live F4AA0 binding before clearing its
 * selector and parent; interrupted native retirement keeps both reachable. */
int ssx3_native_script_embedded_channel_unbind(struct ssx3_game_view_script_object *object)
{
 if(!object||!object->composite)return EINVAL;struct ssx3_native_script_composite *c=object->composite;
 /* Live registry IDs are unique in Source; native pointers retain the same
  * identity even if a later partial retirement has cleared an ID. */
 unsigned i=0;while(i<2&&c->channel_targets[i]!=object)++i;
 if(i==2)return EINVAL;
 if(object->handler){int error=ssx3_game_view_script_bind(object,NULL);if(error)return error;}
 if(object->algorithm||object->module.active_groups)return EBUSY;
 if(c->pending_target==object)c->pending_target=NULL;
 /* F51B0 clears only the first selector; guard a second one that would
  * otherwise retain a pointer to the removed target. */
 if(c->selectors[0]==(int32_t)i&&c->selectors[1]==(int32_t)i)return ENOTSUP;
 for(unsigned j=0;j<2;j++)if(c->selectors[j]==(int32_t)i){c->selectors[j]=-1;break;}
 c->channel_targets[i]=NULL;object->composite=NULL;return 0;
}
