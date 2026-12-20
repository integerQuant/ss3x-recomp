#include "services/errors/diagnostics.h"
#include "scripts/runtime/script_runtime.h"
#include "audio/process/sound_cancel_outcome.h"
#include "gameplay/session/owner.h"
#include "scripts/runtime/script_archive_slots.h"
#include "scripts/runtime/script_embedded.h"
#include "player/manager/manager.h"
#include "player/manager/selection.h"
#include "player/state/owner.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/game_random.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "services/numeric/renderer_numeric.h"
int ssx3_native_script_context_attach_task(struct ssx3_native_script_context *context,struct ssx3_native_script_task *task)
{
 if(!context||!task||context->task||task->context)return EINVAL;
 if(task->retiring||context->cleanup_pending||context->retire_phase)return EBUSY;
 context->task=task;task->context=context;return 0;
}
static int context_detach_task(struct ssx3_native_script_context *context)
{
 if(!context)return EINVAL;
 if(context->task){if(context->task->context!=context)return EINVAL;context->task->context=NULL;context->task=NULL;}
 return 0;
}
int ssx3_native_script_context_detach_task(struct ssx3_native_script_context *context)
{
 if(!context)return EINVAL;
 if(context->cleanup_pending||(context->task&&context->task->retiring))return EBUSY;
 return context_detach_task(context);
}
void ssx3_native_script_runtime_construct(struct ssx3_native_script_runtime *r)
{
 memset(r,0,sizeof *r);atomic_init(&r->execution_phase,2);atomic_init(&r->input_gate,0);
 /* F3020 initializes sixteen context ordinals and -1 control selectors. */
 for(unsigned i=0;i<16;i++){r->contexts[i].ordinal=i;r->contexts[i].source_slot=r->contexts[i].pending_source_slot=-1;}
 ssx3_native_script_observer_registry_init(&r->observers);
}
int ssx3_native_script_runtime_open(struct ssx3_native_script_runtime *r,
 struct ssx3_native_file_channel *channel,const int *live_priority,int *error)
{
 if(!r||!channel||!live_priority||!error||r->channel||r->initialized)return 0;
 *error=0;r->channel=channel;
 if(!ssx3_native_startup_script_index_open(&r->index,channel,live_priority)){
  *error=r->index.debug.result.native_error?r->index.debug.result.native_error:
         r->index.master.result.native_error?r->index.master.result.native_error:EIO;return 0;
 }
 if(!ssx3_native_script_arena_open(&r->arena,error))return 0;
 /* F0B30 allocates ten 80-byte source cells, a four-byte array count and
  * the F1010 four-byte owner prefix. Native task objects have real separate
  * aligned backing, but their admission consumes the original pool budget. */
 if(!ssx3_native_script_arena_allocate_native(&r->arena,808u,10u*sizeof *r->tasks,&r->task_pool_lease,error))return 0;
 r->tasks=r->task_pool_lease.bytes;memset(r->tasks,0,10u*sizeof *r->tasks);
 for(unsigned i=0;i<10;i++){
  struct ssx3_native_script_task *task=&r->tasks[i];task->index=i;task->script_id=-1;
  task->control_a=-1;task->control_b=-1;task->time_scale=1.0f;
  task->previous=i?&r->tasks[i-1]:NULL;task->next=i<9?&r->tasks[i+1]:NULL;
 }
 r->free_tasks=&r->tasks[0];
 if(!ssx3_native_script_slots_open(&r->index,error))return 0;
 r->slots_open=1;r->initialized=1;return 1;
}
int ssx3_native_script_task_acquire(struct ssx3_native_script_runtime *r,const struct ssx3_native_script_program *program,
 struct ssx3_native_script_task **out,int *error)
{
 if(!r||!r->initialized||!program||(!program->scopes&&program->scope_count)||!out||*out||!error)return 0;
 *error=0;if(r->closing||r->pending_task){*error=EBUSY;return 0;}
 struct ssx3_native_script_task *task=r->free_tasks;if(!task){*error=ENOSPC;return 0;}
 /* F0A80 unlinks before F2510; a native failure retains the real detached
  * task as pending so cleanup never loses an acquired owner. */
 r->free_tasks=task->next;if(r->free_tasks)r->free_tasks->previous=NULL;
 task->next=task->previous=NULL;r->pending_task=task;
 task->program=program;task->script_id=(int32_t)task->index;task->control_b=-1;
 task->scope_count=program->scope_count;
 if(task->scope_count){
  uint32_t charge=(uint32_t)task->scope_count*56u+8u;
  if(!ssx3_native_script_arena_allocate_native(&r->arena,charge,
      (size_t)task->scope_count*sizeof *task->scopes,&task->scope_lease,error))return 0;
  task->scopes=task->scope_lease.bytes;memset(task->scopes,0,(size_t)task->scope_count*sizeof *task->scopes);
  for(unsigned i=0;i<task->scope_count;i++)task->scopes[i].definition=&program->scopes[i];
 }
 task->next=r->active_tasks;if(r->active_tasks)r->active_tasks->previous=task;
 r->active_tasks=task;r->pending_task=NULL;*out=task;return 1;
}
int ssx3_native_script_task_acquire_object(struct ssx3_native_script_runtime *r,struct ssx3_native_script_object *object,struct ssx3_native_script_task **out,int *error)
{
 if(!r||!r->initialized||!object||!out||*out||!error)return 0;*error=0;
 if(r->closing||r->pending_task){*error=EBUSY;return 0;}
 struct ssx3_native_script_task *task=r->free_tasks;if(!task){*error=ENOSPC;return 0;}
 if(object->asset.scope_count>UINT8_MAX||(!object->asset.scopes&&object->asset.scope_count)){*error=EINVAL;return 0;}
 for(size_t i=0;i<object->asset.scope_count;i++){
  const struct ssx3_script_program_scope *scope=&object->asset.scopes[i];
  if(!scope->commands||!scope->command_count||
     scope->command_count!=(scope->source_command_count?scope->source_command_count:1u)){*error=EINVAL;return 0;}
 }
 if(!ssx3_native_script_object_task_retain(object)){*error=EOVERFLOW;return 0;}
 r->free_tasks=task->next;if(r->free_tasks)r->free_tasks->previous=NULL;
 task->next=task->previous=NULL;r->pending_task=task;task->program_owner=object;
 task->script_id=(int32_t)task->index;task->control_b=-1;task->scope_count=(uint8_t)object->asset.scope_count;
 if(task->scope_count){
  uint32_t charge=(uint32_t)task->scope_count*56u+8u;
  if(!ssx3_native_script_arena_allocate_native(&r->arena,charge,(size_t)task->scope_count*sizeof *task->scopes,&task->scope_lease,error))return 0;
  task->scopes=task->scope_lease.bytes;memset(task->scopes,0,(size_t)task->scope_count*sizeof *task->scopes);
  for(unsigned i=0;i<task->scope_count;i++){
   task->scopes[i].native_definition=&object->asset.scopes[i];
   task->scopes[i].current_command=&object->asset.scopes[i].commands[0];
  }
 }
 task->next=r->active_tasks;if(r->active_tasks)r->active_tasks->previous=task;
 r->active_tasks=task;r->pending_task=NULL;*out=task;return 1;
}
int ssx3_native_script_task_scope_begin(struct ssx3_native_script_runtime *r,struct ssx3_native_script_task *task,size_t scope_index,size_t command_index,int *error)
{
 if(!r||!task||!error)return 0;*error=0;
 int owned=0;for(struct ssx3_native_script_task *p=r->active_tasks;p;p=p->next)if(p==task){owned=1;break;}
 if(!owned){*error=EINVAL;return 0;}
 if(task->retiring){*error=EBUSY;return 0;}
 if(task->context&&!task->context->started){*error=EBUSY;return 0;}
 if(!task->program_owner||scope_index>=task->scope_count){*error=EINVAL;return 0;}
 struct ssx3_native_script_task_scope *scope=&task->scopes[scope_index];
 if(!scope->native_definition||command_index>=scope->native_definition->command_count||scope->values.arena){*error=EINVAL;return 0;}
 struct ssx3_script_program_command *command=&scope->native_definition->commands[command_index];
 scope->current_command=command;scope->command_index=command_index;
 scope->values.task=task;
 if(!ssx3_native_script_scope_open_program(&scope->values,&r->arena,command,0,error))return 0;
 scope->values.script_id=task->script_id;
  /* F1F00 sets active before F2700/F3810. Select the actual registered
   * concrete handler; an empty candidate set has no virtual effects. A failed
   * attachment retains this task's real partial scope for release/leave. */
 struct ssx3_native_script_handler *handler=NULL;
 if(!ssx3_native_script_observer_select(&r->observers,task->script_id,&scope->values,command->observer_key,&handler,error))return 0;
 if(handler&&!ssx3_native_script_observer_attach(&r->observers,handler,&scope->values,task->script_id,error))return 0;
 scope->values.pending_notification=1;
 scope->ready=1;
 return 1;
}
int ssx3_native_script_task_scope_update(struct ssx3_native_script_task *task,size_t scope_index,float time,float elapsed,unsigned char *animated,uint32_t *changed,int *error)
{
 if(!task||!animated||!changed||!error)return 0;*error=0;
 if(task->retiring){*error=EBUSY;return 0;}
 if(scope_index>=task->scope_count||!task->scopes||!task->scopes[scope_index].ready){*error=EINVAL;return 0;}
 return ssx3_native_script_scope_update_values(&task->scopes[scope_index].values,time,elapsed,animated,changed,error);
}

/* F2250: when a frame crosses an integer, visit authored value boundaries in
 * order, allowing each value to advance once per call. */
static int scheduled_scope_step(struct ssx3_native_script_scope *scope,float start,float end,float delta,int split,int *error)
{
 float cursor=start;unsigned char animated=0;uint32_t changed=0;
 if(!split)return ssx3_native_script_scope_update_values(scope,end,delta,&animated,&changed,error);
 for(;;){
  int32_t boundary=ssx3_native_script_scope_next_boundary(scope);
  float next=end;
  if(boundary>=0&&(float)boundary<end)next=(float)boundary;
  if(next<cursor){*error=ENOTSUP;return 0;}
  if(!ssx3_native_script_scope_update_values(scope,next,
     ssx3_native_original_sub_f32(next,cursor),&animated,&changed,error))return 0;
  if(next==end||!animated)return 1;
  if(next==cursor&&ssx3_native_script_scope_next_boundary(scope)==boundary){*error=ENOTSUP;return 0;}
  cursor=next;
 }
}
/* F94D0 resolves direct arrays, not the Player handler's combined AI target
 * ordering. The caller holds all owners for this synchronous frame. */
int ssx3_native_script_selection_masks(const struct ssx3_script_selection_services *services,
 const struct ssx3_native_script_descriptor *descriptor,uint32_t masks[21],int *error)
{
 if(!services||!services->players||!services->characters||!services->service_data||!services->render||!descriptor){*error=ENODATA;return 0;}
 const struct ssx3_player_manager *m=services->players;
 if(!m->constructed||m->player_count<0||m->player_count>6||m->human_count<0||m->human_count>2||
    m->computer_count<0||m->computer_count>5||m->computer_actor_count<0||m->computer_actor_count>5){*error=ERANGE;return 0;}
 for(unsigned i=0;i<21;i++){
  const struct ssx3_player *player=NULL; masks[i]=0;
  if(i<3){int32_t n=descriptor->roles[i];if(n>=0){if(n>=m->player_count){*error=ERANGE;return 0;}player=m->players[n];}}
  else if(i<5){if((int)(i-3)<m->human_count)player=m->humans[i-3];}
  else if(i<10){if((int)(i-5)<m->computer_count)player=m->computers[i-5];}
  else if(i<15){if((int)(i-10)<m->computer_actor_count)player=m->computer_actors[i-10];}
  else if((int)(i-15)<m->player_count)player=m->players[i-15];
  int expected=(i<3?descriptor->roles[i]>=0:i<5?(int)(i-3)<m->human_count:
   i<10?(int)(i-5)<m->computer_count:i<15?(int)(i-10)<m->computer_actor_count:(int)(i-15)<m->player_count);
  if(expected&&!player){*error=ENODATA;return 0;}
  if(player){int32_t character;if(player->selection_index<0){*error=ERANGE;return 0;}
   int e=ssx3_player_manager_character(services->characters,services->service_data,(unsigned)player->selection_index,&character);
   if(e){*error=e;return 0;}if(character<0||character>=10){*error=ERANGE;return 0;}
   masks[i]=UINT32_C(1)<<(unsigned)character;
  }
 }
 return 1;
}
/* FA410: 2D99C0 maps target 0 to -1 and 1..15 to 0..14. */
static int select_commands(struct ssx3_native_script_task *task,const struct ssx3_script_selection_services *services,int *error)
{
 uint32_t masks[21],aggregate=0;
 if(!ssx3_native_script_selection_masks(services,task->context->descriptor,masks,error))return 0;
 for(unsigned i=0;i<21;i++)aggregate|=masks[i];
 for(unsigned i=0;i<task->scope_count;i++){
  struct ssx3_native_script_task_scope *scope=&task->scopes[i];
  struct ssx3_script_program_scope *definition=scope->native_definition;
  size_t n=definition->source_command_count,chosen=scope->command_index;
  if(n>1){
   if(definition->commands[0].observer_key!=5)chosen=ssx3_game_random_next(&services->render->random)%n;
   else{
    size_t candidates[25],count=0;
    for(size_t j=0;j<n;j++){
     struct ssx3_script_rider_metadata *r=&definition->commands[j].rider;
     int target=r->target;uint32_t mask=(uint32_t)(int32_t)r->player_mask;
     uint32_t available=target?masks[target-1]:aggregate;
     if(!mask||(mask&available))candidates[count++]=j;
    }
    if(count){chosen=candidates[ssx3_game_random_next(&services->render->random)%count];
     int target=definition->commands[chosen].rider.target;
     if(target){aggregate&=~masks[target-1];masks[target-1]=0;}
    }
   }
  }
  scope->command_index=chosen;scope->current_command=&definition->commands[chosen];
 }
 return 1;
}
/* F2710: commit before callbacks, with Source's split decision. */
static int scheduled_step(struct ssx3_native_script_task *task,float old,float end,float delta,int *error)
{
 int split=ssx3_native_original_compare_f32(delta,1.0f)==SSX3_NUM_GREATER;
 if(!split){int32_t whole=ssx3_float_to_game_int(end);
  if((float)whole!=end)split=ssx3_float_to_game_int(old)!=whole;
 }
 task->scheduled_time=end;
 for(size_t i=0;i<task->scope_count;i++)
  if(!scheduled_scope_step(&task->scopes[i].values,old,end,delta,split,error))return 0;
 return 1;
}
/* F26B0 caches the signed maximum scope duration while the Source task
 * is active. A native pending task is already Source state1 (c->started). */
static int32_t scheduled_duration(struct ssx3_native_script_task *task)
{
 if(task->control_a>=0)return task->control_a;
 int32_t duration=0;
 for(size_t i=0;i<task->scope_count;i++){
  int32_t n=(int32_t)task->scopes[i].current_command->time;
  if(n>duration)duration=n;
 }
 if(task->context&&task->context->started)task->control_a=duration;
 return duration;
}
/* FCOMP/test AH,1 branches away for both LESS and UNORDERED. */
static int source_reaches_end(enum ssx3_numeric_order order)
{return order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER;}
/* F3500 can retain a NaN or +infinity. This bit test performs no extra
 * floating comparison before the Source instruction that consumes it. */
static int needs_finite_seek_override(const struct ssx3_native_script_task *task,
 const struct ssx3_native_script_context *context)
{
 uint32_t bits;memcpy(&bits,&task->time_scale,sizeof bits);
 return (bits&UINT32_C(0x7fffffff))>UINT32_C(0x7f800000)||
  (bits==UINT32_C(0x7f800000)&&context->task_option);
}
/* F28E0 start/update/end and nested task pause. */
static int scheduled_task_frame(struct ssx3_native_script_runtime *r,struct ssx3_native_script_task *task,const struct ssx3_script_selection_services *services,int *error)
{
 struct ssx3_native_script_context *c=task->context;
 if(!c||!c->started||task->pause_count>0||(task->retiring&&task->scheduled_state!=5))return 1;
 if(task->scheduled_error){*error=task->scheduled_error;return 0;}
 if(!task->scheduled_state){
  if(!task->program_owner){*error=ENOTSUP;return 0;}
  for(size_t i=0;i<task->scope_count;i++){
   struct ssx3_native_script_task_scope *s=&task->scopes[i];
   if(!s->native_definition||s->values.arena){*error=ENOTSUP;return 0;}
  }
  /* F9160/F3790/FA410 selects in scope order, then increments the real
   * retained master-index record for this source slot. */
  if(!select_commands(task,services,error))return 0;
  ++r->index.entries[c->source_slot].key;
  c->source_state=4;task->scheduled_state=1;
  *error=ssx3_script_course_task_callback(r,task,1);if(*error)goto failed;
 }
 if(task->scheduled_state==1){
  int32_t duration=scheduled_duration(task);
  task->updating=1;
  for(size_t i=0;i<task->scope_count;i++)
   if(!ssx3_native_script_task_scope_begin(r,task,i,task->scopes[i].command_index,error))goto failed;
  for(size_t i=0;i<task->scope_count;i++){
   unsigned char animated;
   if(!ssx3_native_script_scope_flush(&task->scopes[i].values,&animated,error))goto failed;
  }
  task->updating=0;task->scheduled_state=3;
  if(task->stop_requested){task->scheduled_state=5;goto close;}
  /* F2B87 anticipates the next increment even on the initialization pass. */
  enum ssx3_numeric_order anticipated=ssx3_native_original_add_compare(0.0f,task->time_scale,(float)duration);
  task->scheduled_state=!c->task_option&&source_reaches_end(anticipated)?4:3;return 1;
 }
 if(task->scheduled_state!=5){
  int32_t duration=scheduled_duration(task);
  if(task->scheduled_state==4&&
     source_reaches_end(ssx3_native_original_compare_f32(task->scheduled_time,(float)duration))){
   task->scheduled_state=5;
  }else{
  float old=task->scheduled_time;
  float end=ssx3_native_original_add_f32(old,task->time_scale);
  if(task->scheduled_state==4)end=(float)duration;
  float delta=task->time_scale;
  int reached=source_reaches_end(ssx3_native_original_compare_f32(end,(float)duration));
  if(reached){delta=ssx3_native_original_sub_f32(end,old);end=(float)duration;}
  float remaining=0.0f;
  if(reached)remaining=ssx3_native_original_sub_f32(task->time_scale,delta);
  task->updating=1;
  if(!scheduled_step(task,old,end,delta,error))goto failed;
  task->updating=0;
  if(task->stop_requested){task->scheduled_state=5;goto close;}
  if(reached&&c->task_option&&task->scheduled_state!=4){
   /* F2180 resets values and delivers zero-time observer callbacks in scope
    * order. F2B03 commits zero only after those callbacks. */
   task->resetting=1;
   for(size_t i=0;i<task->scope_count;i++){
    unsigned char animated;
    if(!ssx3_native_script_scope_reset(&task->scopes[i].values,&animated,error))goto failed;
   }
   task->resetting=0;task->scheduled_time=0.0f;
   while(ssx3_native_original_compare_f32(remaining,(float)duration)==SSX3_NUM_GREATER)
    remaining=ssx3_native_original_sub_f32(remaining,(float)duration);
   if(!ssx3_native_float_equal(remaining,0.0f)){
    float target=ssx3_native_original_add_f32(0.0f,remaining);
    task->updating=1;
    if(!scheduled_step(task,0.0f,target,remaining,error))goto failed;
    task->updating=0;
   }
   if(task->stop_requested){task->scheduled_state=5;goto close;}
   return 1;
  }
  if(task->scheduled_state==4)task->scheduled_state=5;
  else {enum ssx3_numeric_order anticipated=ssx3_native_original_add_compare(end,task->time_scale,(float)duration);
   if(!c->task_option&&source_reaches_end(anticipated))task->scheduled_state=4;
  }
  }
 }
close:
 if(task->scheduled_state==5){
  /* F2810 closes all scopes before F91B0/F37C0 returns the context to
   * loaded state. Keep task retirement admission closed across failures. */
  task->retiring=1;
  for(size_t i=0;i<task->scope_count;i++)if(task->scopes[i].values.arena){
   struct ssx3_sound_cancel_outcome child={0};*error=ssx3_native_script_scope_close_retiring_continue(&task->scopes[i].values,&child);
   if(child.operation_error&&!task->retire_operation_error)task->retire_operation_error=child.operation_error;
   if(child.cleanup_error&&!task->retire_cleanup_error)task->retire_cleanup_error=child.cleanup_error;
   if(!child.completed)return 0;task->scopes[i].ready=0;
   if(child.operation_error||child.cleanup_error){*error=child.operation_error?child.operation_error:child.cleanup_error;goto failed;}
  }
  task->retiring=0;task->scheduled_state=0;task->scheduled_time=0.0f;
  task->pause_count=0;task->control_a=task->control_b=-1;task->pending_steps=0;
  *error=ssx3_script_course_task_callback(r,task,0);if(*error)goto failed;
  c->started=0;c->source_state=2;
  if(c->context_option){
   c->automatic_retirement=1;
   if(!ssx3_native_script_stop_loaded(r,c,error))return 0;
  }
 }
 return 1;
failed:
 task->updating=task->resetting=0;
 if(!*error)*error=EIO;
 ssx3_diagnostic("script task=%d state=%u time=%.2f context=%u error=%d",task->script_id,
  task->scheduled_state,task->scheduled_time,c->ordinal,*error);
 task->scheduled_error=*error;task->retiring=1;return 0;
}
/* F2CB0 consumes the queued frame index before the optional step queue. */
static int scheduled_seek(struct ssx3_native_script_runtime *r,struct ssx3_native_script_task *task,
 const struct ssx3_script_selection_services *services,int *error)
{
 struct ssx3_native_script_context *c=task->context;
 int32_t target=task->control_b;task->control_b=-1;
 int32_t duration=scheduled_duration(task);
 if(c->task_option){if(!duration){*error=ENOTSUP;return 0;}target%=duration;}
 int32_t paused=task->pause_count;task->pause_count=0;
 float target_time=ssx3_native_original_i32_f32(target);
 if(!task->scheduled_state&&c->started)
  if(!scheduled_task_frame(r,task,services,error))goto failed;
 if(c->task!=task||!c->started)return 1;
 if(!ssx3_native_float_equal(task->scheduled_time,target_time)){
  if(ssx3_native_original_compare_f32(target_time,task->scheduled_time)==SSX3_NUM_LESS){
   /* F2810 closes in order, then F2800 starts the retained task again. */
   task->retiring=1;
   for(size_t i=0;i<task->scope_count;i++)if(task->scopes[i].values.arena){
    struct ssx3_sound_cancel_outcome child={0};*error=ssx3_native_script_scope_close_retiring_continue(&task->scopes[i].values,&child);
    if(child.operation_error&&!task->retire_operation_error)task->retire_operation_error=child.operation_error;
    if(child.cleanup_error&&!task->retire_cleanup_error)task->retire_cleanup_error=child.cleanup_error;
    if(!child.completed)goto failed;task->scopes[i].ready=0;
    if(child.operation_error||child.cleanup_error){*error=child.operation_error?child.operation_error:child.cleanup_error;goto failed;}
   }
   task->retiring=0;task->scheduled_state=0;task->scheduled_time=0.0f;
   task->pause_count=0;task->control_a=task->control_b=-1;task->pending_steps=0;
   *error=ssx3_script_course_task_callback(r,task,0);if(*error)goto failed;
   c->started=0;c->source_state=2;
   c->started=1;c->source_state=3;
   if(!scheduled_task_frame(r,task,services,error))goto failed;
   if(c->task!=task||!c->started)return 1;
  }
  uint32_t saved_rate;memcpy(&saved_rate,&task->time_scale,sizeof saved_rate);
  int32_t whole=ssx3_float_to_game_int(task->scheduled_time);
  uint32_t next_bits;memcpy(&next_bits,&whole,4);++next_bits;memcpy(&whole,&next_bits,4);
  float next=ssx3_native_original_i32_f32(whole);
  float fraction=ssx3_native_original_sub_f32(next,task->scheduled_time);
  if(ssx3_native_original_compare_f32(fraction,1.0f)==SSX3_NUM_LESS){
   task->time_scale=fraction;
   if(!scheduled_task_frame(r,task,services,error)){memcpy(&task->time_scale,&saved_rate,sizeof saved_rate);goto failed;}
  }
  if(c->task!=task||!c->started){memcpy(&task->time_scale,&saved_rate,sizeof saved_rate);return 1;}
  task->time_scale=1.0f;
  while(c->task==task&&c->started&&
        ssx3_native_original_compare_f32(task->scheduled_time,target_time)==SSX3_NUM_LESS){
   if(!scheduled_task_frame(r,task,services,error)){memcpy(&task->time_scale,&saved_rate,sizeof saved_rate);goto failed;}
  }
  if(c->task!=task||!c->started){memcpy(&task->time_scale,&saved_rate,sizeof saved_rate);return 1;}
  memcpy(&task->time_scale,&saved_rate,sizeof saved_rate);
 }
 task->pause_count=paused;return 1;
failed:
 if(c->task==task)task->pause_count=paused;
 return 0;
}
static int scheduled_controls(struct ssx3_native_script_runtime *r,struct ssx3_native_script_task *task,
 const struct ssx3_script_selection_services *services,int *error)
{
  int sought=task->control_b>=0;
  if(sought){if(!task->context||!scheduled_seek(r,task,services,error))return 0;}
  /* F2CB0 consumes the complete queued step count before callbacks and
   * temporarily releases the nested pause. Ordinary frames stay paused. */
  if(task->pending_steps){
   /* A callback during seek may enqueue a step after admission. Source
    * consumes it at the restored rate; keep the real queue at that join. */
   if(task->context&&needs_finite_seek_override(task,task->context)){*error=ENOTSUP;return 0;}
   uint32_t steps=task->pending_steps;task->pending_steps=0;
   int32_t paused=task->pause_count;task->pause_count=0;
   struct ssx3_native_script_context *context=task->context;
   while(steps--&&context&&context->task==task&&context->started){
    if(!scheduled_task_frame(r,task,services,error)){
     if(context->task==task)task->pause_count=paused;
     return 0;
    }
   }
   if(context&&context->task==task&&context->started){
    task->pause_count=paused;
    if(task->pause_count<=0){uint32_t bits;memcpy(&bits,&task->pause_count,4);++bits;memcpy(&task->pause_count,&bits,4);}
   }
  }else if(!sought&&!scheduled_task_frame(r,task,services,error))return 0;
 return 1;
}
static int admit_task(struct ssx3_native_script_runtime *r,struct ssx3_native_script_task *task,
 const struct ssx3_script_selection_services *services,int *error)
{
  struct ssx3_native_script_context *c=task->context;
  if(!c||!c->started||(task->pause_count>0&&!task->pending_steps&&task->control_b<0))return 1;
  /* Backward auto-release calls F2810, whose F37C0 callback destroys the
   * task. F2800 then restarts that free cell; F28E0/F26B0 dereferences its
   * cleared program pointer. Pending scopes already point to command zero,
   * as in F2510/F1C20, so F26B0 can cache duration before F28E0.
   * Forward finite seeks have a persistent post-retirement pool cell.
   * Channel phases use the matched F8330 palette callback, whose real
   * receiver and program stay owned through initialization. */
  if(task->control_b>=0&&c->context_option){
   uint32_t bits;memcpy(&bits,&task->time_scale,sizeof bits);
   float target=ssx3_native_original_i32_f32(task->control_b);
   if(c->task_option||
      (bits&UINT32_C(0x7f800000))==UINT32_C(0x7f800000)||
      ssx3_native_original_compare_f32(target,task->scheduled_time)==SSX3_NUM_LESS){*error=ENOTSUP;return 0;}
  }
  if(task->scheduled_error){*error=task->scheduled_error;return 0;}
  if(task->retiring&&task->scheduled_state!=5){*error=EBUSY;return 0;}
  /* F2CB0 initializes with the stored rate, then drives a queued seek with
   * finite fraction/unit rates and restores the exact stored word. A queued
   * single-step would run afterward at the nonfinite rate, so keep that
   * domain closed. Automatic-retirement seek remains separately guarded. */
  uint32_t rate_bits;memcpy(&rate_bits,&task->time_scale,sizeof rate_bits);
  int seek_override=task->control_b>=0&&!c->context_option&&!task->pending_steps&&
                    needs_finite_seek_override(task,c);
  int finite=(rate_bits&UINT32_C(0x7f800000))!=UINT32_C(0x7f800000);
  int positive_inf=rate_bits==UINT32_C(0x7f800000);
  if((!finite&&!seek_override&&!(positive_inf&&!c->task_option))||
     (finite&&task->time_scale<=0.0f)||!task->program_owner||
     c->source_slot<0||(size_t)c->source_slot>=r->index.count||!r->index.entries){*error=ENOTSUP;return 0;}
  uint32_t duration=0;int positive_scope=0;
  if(!task->scheduled_state){
   uint32_t masks[21];
   if(!ssx3_native_script_selection_masks(services,c->descriptor,masks,error))return 0;
   if(task->scope_count&&!task->scopes){*error=EINVAL;return 0;}
  }
  if(!task->scheduled_state)for(size_t i=0;i<task->scope_count;i++){
   struct ssx3_native_script_task_scope *s=&task->scopes[i];
   if(!s->native_definition||s->values.arena||!s->native_definition->commands||
      !s->native_definition->command_count||s->native_definition->command_count>25||
      s->native_definition->command_count!=(s->native_definition->source_command_count?s->native_definition->source_command_count:1u)||
      s->command_index>=s->native_definition->command_count){*error=ENOTSUP;return 0;}
   int all_positive=1;
   for(size_t j=0;j<s->native_definition->command_count;j++){
    struct ssx3_script_program_command *command=&s->native_definition->commands[j];
    if(!command->time)all_positive=0;
    if(command->time>INT32_MAX){*error=ENOTSUP;return 0;}
    if(s->native_definition->commands[0].observer_key==5&&s->native_definition->source_command_count>1&&
       (command->observer_key!=5||command->rider.target<0||command->rider.target>15)){*error=ENOTSUP;return 0;}
    if(command->time>duration)duration=command->time;
   }
   positive_scope|=all_positive;
  }
  if(!task->scheduled_state&&(!positive_scope||!duration||duration>16777216u)){*error=ENOTSUP;return 0;}
 return 1;
}
static int runtime_phase_admitted(struct ssx3_native_script_runtime *r)
{
 int32_t phase=atomic_load(&r->execution_phase);if(phase==2)return 1;
 struct ssx3_native_gameplay_state *g=r->channel_owner;
 return phase>=0&&phase<2&&r->course.channels_constructed&&g&&g->constructed&&
  g->script_channels==r&&r->phase_borrowers;
}
static int runtime_frame(struct ssx3_native_script_runtime *r,const struct ssx3_script_selection_services *services,int *error)
{
 if(!r||!error||!r->initialized)return 0;*error=0;
 if(!runtime_phase_admitted(r)){*error=ENOTSUP;return 0;}
 for(struct ssx3_native_script_task *task=r->active_tasks;task;task=task->next)
  if(!admit_task(r,task,services,error))return 0;
 /* A failed automatic F3590 remains reachable even after detachment. */
 for(unsigned i=0;i<16;i++)if(r->contexts[i].automatic_retirement)
  if(!ssx3_native_script_stop_loaded(r,&r->contexts[i],error))return 0;
 /* F0A60 reads the current pool cell's +48 link after F2CB0 returns.
  * Automatic F3590 retirement may have linked that same cell into the free
  * list, so this pass then visits free cells instead of the former active
  * successor. Pool cells remain allocated until the enclosing runtime closes. */
 for(struct ssx3_native_script_task *task=r->active_tasks;task;task=task->next)
  if(!scheduled_controls(r,task,services,error))return 0;
 /* F3310 calls F0A60 above before walking all sixteen physical context
  * slots. F3070 only observes an already-published program; F8A10 owns
  * publication separately. A newly acquired task therefore cannot run in
  * the F0A60 pass that preceded its acquisition. A native stop may pump
  * Source callbacks while joining a file request, so a context whose stop
  * has begun is not eligible for adoption. */
 for(unsigned i=0;i<16;i++){
  struct ssx3_native_script_context *c=&r->contexts[i];
  if(c->active&&c->source_state==1&&!c->cleanup_pending&&!c->retire_phase)
   if(!ssx3_native_script_context_poll(r,c,error))return 0;
 }
 return 1;
}

int ssx3_native_script_runtime_frame(struct ssx3_native_script_runtime *r,const struct ssx3_script_selection_services *services,int *error)
{
 if(!r||!error)return 0;
 if(!services){*error=EINVAL;return 0;}
 if(r->frame_services){*error=EBUSY;return 0;}
 r->frame_services=services;
 int result=runtime_frame(r,services,error);
 r->frame_services=NULL;
 return result;
}

int ssx3_native_script_runtime_frame_current(struct ssx3_native_script_runtime *r,int *error)
{
 if(!r||!error)return 0;*error=0;
 if(!r->frame_services){*error=EINVAL;return 0;}
 return runtime_frame(r,r->frame_services,error);
}
int ssx3_native_script_context_dispatch(struct ssx3_native_script_runtime *r,unsigned ordinal,int *ran,int *error)
{
 if(!r||!ran||!error)return 0;*error=0;*ran=0;
 if(!r->initialized||ordinal>=16||!r->frame_services){*error=EINVAL;return 0;}
 struct ssx3_native_script_context *c=&r->contexts[ordinal];
 if(!c->active||(c->source_state!=3&&c->source_state!=4))return 1;
 if(!runtime_phase_admitted(r)||!c->task){*error=ENOTSUP;return 0;}
 if(!admit_task(r,c->task,r->frame_services,error)||
    !scheduled_controls(r,c->task,r->frame_services,error))return 0;
 *ran=1;return 1;
}

int ssx3_native_script_task_queue_seek(struct ssx3_native_script_task *task,int32_t target,int *error)
{
 if(!error)return 0;*error=0;
 if(!task||!task->context||task->context->task!=task){*error=EINVAL;return 0;}
 if(task->retiring||task->context->cleanup_pending){*error=EBUSY;return 0;}
 task->control_b=target;task->pending_steps=0;return 1;
}

int ssx3_native_script_task_queue_step(struct ssx3_native_script_task *task,int *error)
{
 if(!error)return 0;*error=0;
 if(!task||!task->context||task->context->task!=task){*error=EINVAL;return 0;}
 if(task->retiring||task->context->cleanup_pending){*error=EBUSY;return 0;}
 ++task->pending_steps;return 1;
}

/* F2810/F2350 release each local and its charged arena span in order. */
static int close_task_scopes(struct ssx3_native_script_task *task,int *error)
{
 if(task->scope_count&&task->scopes)for(unsigned i=0;i<task->scope_count;i++){
  struct ssx3_native_script_scope *scope=&task->scopes[i].values;
  if(scope->arena){struct ssx3_sound_cancel_outcome child={0};*error=ssx3_native_script_scope_close_retiring_continue(scope,&child);
   if(child.operation_error&&!task->retire_operation_error)task->retire_operation_error=child.operation_error;
   if(child.cleanup_error&&!task->retire_cleanup_error)task->retire_cleanup_error=child.cleanup_error;
   if(!child.completed)return 0;task->scopes[i].ready=0;
  }
 }
 return 1;
}
static int release_task(struct ssx3_native_script_runtime *r,struct ssx3_native_script_task *task,int *error,struct ssx3_sound_cancel_outcome *out)
{
 if(!r||!task||!error)return 0;*error=0;
 /* F35xx clears the real context association before F0E00 releases the task. */
 if(task->context){*error=EBUSY;return 0;}
 int owned=r->pending_task==task;
 for(struct ssx3_native_script_task *node=r->active_tasks;!owned&&node;node=node->next)owned=node==task;
 if(!owned){*error=EINVAL;return 0;}
 task->retiring=1;if(task->scheduled_error&&!task->retire_operation_error)task->retire_operation_error=task->scheduled_error;
  /* F2BE0 invokes F2350 on each scope before releasing the scope array.
   * F2350 calls F20A0: close first detaches the real observer (retaining an
   * interrupted leave), then retires the actual and partially built values. */
 if(!close_task_scopes(task,error))return 0;
 if(task->scope_lease.chunk&&!ssx3_native_script_arena_release(&r->arena,&task->scope_lease)){*error=EBUSY;return 0;}
 task->scopes=NULL;task->scope_count=0;task->program=NULL;
 if(task->program_owner&&!ssx3_native_script_object_task_release(&task->program_owner)){*error=EBUSY;return 0;}
 if(r->pending_task==task)r->pending_task=NULL;
 else{
  if(task->previous)task->previous->next=task->next;else if(r->active_tasks==task)r->active_tasks=task->next;else {*error=EINVAL;return 0;}
  if(task->next)task->next->previous=task->previous;
 }
 task->scheduled_state=0;task->scheduled_time=0.0f;task->scheduled_error=0;task->pause_count=0;task->control_a=task->control_b=-1;task->pending_steps=0;task->updating=task->stop_requested=task->resetting=0;task->time_scale=1.0f;task->retiring=0;task->previous=NULL;task->next=r->free_tasks;if(r->free_tasks)r->free_tasks->previous=task;r->free_tasks=task;
 *out=(struct ssx3_sound_cancel_outcome){1,task->retire_operation_error,task->retire_cleanup_error};task->retire_operation_error=task->retire_cleanup_error=0;return 1;
}
int ssx3_native_script_task_release_continue(struct ssx3_native_script_runtime *r,struct ssx3_native_script_task *task,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);if(!task)return EINVAL;
 out->operation_error=task->retire_operation_error;out->cleanup_error=task->retire_cleanup_error;if(task->retire_running)return EBUSY;
 task->retire_running=1;int e=0,done=release_task(r,task,&e,out);task->retire_running=0;
 if(done)return out->cleanup_error;out->operation_error=task->retire_operation_error;out->cleanup_error=task->retire_cleanup_error;return e?e:EBUSY;
}
int ssx3_native_script_task_release(struct ssx3_native_script_runtime *r,struct ssx3_native_script_task *task,int *error)
{
 if(!error)return 0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_script_task_release_continue(r,task,&out);
 *error=out.completed&&out.operation_error?out.operation_error:e;return out.completed&&!*error;
}
static int close_runtime(struct ssx3_native_script_runtime *r,int *error,struct ssx3_sound_cancel_outcome *out)
{
 if(!r||!error)return 0;*error=0;
 if(!r->channel){if(r->tasks||r->arena.backing||r->active_tasks||r->pending_task||r->initialized){*error=EINVAL;return 0;}
  *out=(struct ssx3_sound_cancel_outcome){1,r->close_operation_error,r->close_cleanup_error};r->close_operation_error=r->close_cleanup_error=0;return 1;}
 if(r->frame_services){*error=EBUSY;return 0;}
 if(r->module_stage||r->descriptors||r->phase_borrowers||r->world_marker_borrowers||r->course.channels_constructed||r->channel_owner){*error=EBUSY;return 0;}
 if(r->course.filter_operation||r->course.filter_bytes||r->course.groups||r->course.entry_stage||r->course.archive_finishing||r->course.pump_active||r->course.retiring){*error=EBUSY;return 0;}
 if(r->observers.embedded)for(unsigned i=0;i<2;i++)
  if(r->observers.embedded->composite[i].pending_target||r->observers.embedded->composite[i].transition||r->observers.embedded->composite[i].channel_targets[0]||r->observers.embedded->composite[i].channel_targets[1]){*error=EBUSY;return 0;}
 for(unsigned i=0;i<50;i++)if(r->markers.groups[i]){*error=EBUSY;return 0;}
 /* F34A0/F3920/F4160 have real active-object effects. Until their concrete
  * owners are joined, reject their actual presence without losing it. */
 for(unsigned i=0;i<16;i++)if(r->contexts[i].active||r->contexts[i].cleanup_pending||r->contexts[i].task){*error=ENOTSUP;return 0;}
 /* F3950 calls F4160 before retiring the task pool. F4160 visits the live
  * twenty module slots in order and invokes each real removal. */
 r->closing=1;
 for(size_t i=0;i<20;i++)if(r->observers.modules[i]){struct ssx3_sound_cancel_outcome child={0};
  *error=ssx3_native_script_observer_module_remove_continue(&r->observers,i,&child);
  if(child.operation_error&&!r->close_operation_error)r->close_operation_error=child.operation_error;
  if(child.cleanup_error&&!r->close_cleanup_error)r->close_cleanup_error=child.cleanup_error;
  if(!child.completed)return 0;
 }
 if(r->pending_task){struct ssx3_sound_cancel_outcome child={0};*error=ssx3_native_script_task_release_continue(r,r->pending_task,&child);
  if(child.operation_error&&!r->close_operation_error)r->close_operation_error=child.operation_error;
  if(child.cleanup_error&&!r->close_cleanup_error)r->close_cleanup_error=child.cleanup_error;
  if(!child.completed)return 0;
 }
 while(r->active_tasks){struct ssx3_sound_cancel_outcome child={0};*error=ssx3_native_script_task_release_continue(r,r->active_tasks,&child);
  if(child.operation_error&&!r->close_operation_error)r->close_operation_error=child.operation_error;
  if(child.cleanup_error&&!r->close_cleanup_error)r->close_cleanup_error=child.cleanup_error;
  if(!child.completed)return 0;
 }
 if(r->slots_open){if(!ssx3_native_script_slots_close(&r->index)){*error=EBUSY;return 0;}r->slots_open=0;}
 if(r->task_pool_lease.chunk){if(!ssx3_native_script_arena_release(&r->arena,&r->task_pool_lease)){*error=EBUSY;return 0;}r->tasks=r->free_tasks=NULL;}
 if(r->arena.backing&&!ssx3_native_script_arena_close(&r->arena)){*error=EBUSY;return 0;}
 /* F3950 tail-calls F3020 after the table/pool are retired. */
 memset(r->contexts,0,sizeof r->contexts);
 for(unsigned i=0;i<16;i++){r->contexts[i].ordinal=i;r->contexts[i].source_slot=r->contexts[i].pending_source_slot=-1;}
 if(!r->close_operation_error){if(r->index.master.read_result.native_error)r->close_operation_error=r->index.master.read_result.native_error;
  else if(r->index.debug.read_result.native_error)r->close_operation_error=r->index.debug.read_result.native_error;}
 int closed=ssx3_native_startup_script_index_close(&r->index,r->channel);
 if(r->index.master.cleanup_error&&!r->close_cleanup_error)r->close_cleanup_error=r->index.master.cleanup_error;
 if(r->index.debug.cleanup_error&&!r->close_cleanup_error)r->close_cleanup_error=r->index.debug.cleanup_error;
 if(!closed){*error=r->index.master.result.native_error?r->index.master.result.native_error:r->index.debug.result.native_error?r->index.debug.result.native_error:EBUSY;return 0;}
 memset(&r->index.master,0,sizeof r->index.master);memset(&r->index.debug,0,sizeof r->index.debug);
 r->channel=NULL;r->initialized=r->closing=0;
 *out=(struct ssx3_sound_cancel_outcome){1,r->close_operation_error,r->close_cleanup_error};r->close_operation_error=r->close_cleanup_error=0;return 1;
}

int ssx3_native_script_runtime_close_continue(struct ssx3_native_script_runtime *r,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);int e=0,done=close_runtime(r,&e,out);
 if(done)return out->cleanup_error;if(r){out->operation_error=r->close_operation_error;out->cleanup_error=r->close_cleanup_error;}return e?e:EBUSY;
}
int ssx3_native_script_runtime_close(struct ssx3_native_script_runtime *r,int *error)
{
 if(!error)return 0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_script_runtime_close_continue(r,&out);
 *error=out.completed&&out.operation_error?out.operation_error:e;return out.completed&&!*error;
}

/* F7F70 returns the real descriptor before task release (F3590). */
static void descriptor_return(struct ssx3_native_script_runtime *r,struct ssx3_native_script_descriptor *d)
{
 for(unsigned i=0;i<3;i++)d->roles[i]=-1;d->view=-1;
 d->next=r->free_descriptors;r->free_descriptors=d;
}
/* source_key is authored metadata, including -1 for the course archive;
 * the asset's retained native archive identifies the real publication owner. */
static int program_parent_busy(const struct ssx3_native_script_runtime *r,const struct ssx3_native_script_object *object)
{
 if(!r->archives||!object||!object->asset.archive)return 0;
 for(unsigned i=0;i<10;i++){
  const struct ssx3_native_script_archive_slot *a=&r->archives->slots[i];
  if(a->archive!=object->asset.archive)continue;
  if(a->retiring||a->joining||a->publishing||a->publication_incomplete||
     (i==1&&r->course.retiring))return 1;
 }
 return 0;
}
/* F8D90 validates against the live Player count, then F3360 retains this
 * descriptor with the preloaded task. Async misses remain unsupported. */
int ssx3_native_script_prepare_loaded(struct ssx3_native_script_runtime *r,const struct ssx3_player_manager *players,
 size_t slot,const int32_t roles[3],struct ssx3_native_script_context **out,int *error)
{
 if(!r||!players||!roles||!out||*out||!error)return 0;*error=0;
 if(!players->constructed||players->player_count<0){*error=ENODATA;return 0;}
 if(!r->initialized||!r->archives||!r->archives->channel||slot>=r->index.count||slot>INT32_MAX||!r->index.slots){*error=ENODATA;return 0;}
 if(!r->free_descriptors){*error=ENOSPC;return 0;}
 struct ssx3_native_script_descriptor *d=r->free_descriptors;r->free_descriptors=d->next;d->next=NULL;
 for(unsigned j=0;j<3;j++)d->roles[j]=roles[j]>=0&&roles[j]<players->player_count?roles[j]:-1;
 if(r->pending_task){*error=EBUSY;descriptor_return(r,d);return 0;}
 if(!r->free_tasks){*error=ENOSPC;descriptor_return(r,d);return 0;}
 struct ssx3_native_script_object *object=r->index.slots[slot].object;
 if(!object){*error=ENOTSUP;descriptor_return(r,d);return 0;}
 if(program_parent_busy(r,object)){*error=EBUSY;descriptor_return(r,d);return 0;}
 unsigned i=0;while(i<16&&r->contexts[i].active)++i;
 if(i==16){*error=ENOSPC;descriptor_return(r,d);return 0;}
 struct ssx3_native_script_context *c=&r->contexts[i];
 if(c->task||c->retiring_task||c->cleanup_pending||c->descriptor){*error=EBUSY;descriptor_return(r,d);return 0;}
 c->active=1;c->source_state=2;c->source_slot=(int32_t)slot;c->descriptor=d;*out=c;
 struct ssx3_native_script_task *task=NULL;
 if(!ssx3_native_script_task_acquire_object(r,object,&task,error)){c->retiring_task=r->pending_task;c->prepare_error=*error?*error:EIO;*error=c->prepare_error;return 0;}
 if((*error=ssx3_native_script_context_attach_task(c,task))!=0){c->retiring_task=task;c->prepare_error=*error;return 0;}
 ++r->index.slots[slot].state;c->source_ref=1;return 1;
}
/* F3360's state1 branch owns the descriptor and pending ID while the
 * real numbered archive request is outstanding. F3070 creates its task only
 * after F8A10 has published the actual script object. */
int ssx3_native_script_prepare(struct ssx3_native_script_runtime *r,const struct ssx3_player_manager *players,
 size_t slot,const int32_t roles[3],struct ssx3_native_script_context **out,int *error)
{
 if(!r||!players||!roles||!out||*out||!error)return 0;*error=0;
 if(!r->initialized||!r->archives||!r->archives->channel||!r->index.slots||slot>=r->index.count||slot>INT32_MAX){*error=ENODATA;return 0;}
 if(r->index.slots[slot].object)return ssx3_native_script_prepare_loaded(r,players,slot,roles,out,error);
 /* F8C30 has excluded the F8A10 publisher while its filter/course root is
  * being retired. Do not admit a new numbered load into that interval. */
 if(r->course.retiring){*error=EBUSY;return 0;}
 if(!players->constructed||players->player_count<0){*error=ENODATA;return 0;}
 if(!r->free_descriptors){*error=ENOSPC;return 0;}
 unsigned i=0;while(i<16&&r->contexts[i].active)++i;
 if(i==16){*error=ENOSPC;return 0;}
 struct ssx3_native_script_context *c=&r->contexts[i];
 if(c->task||c->retiring_task||c->cleanup_pending||c->descriptor){*error=EBUSY;return 0;}
 struct ssx3_native_script_descriptor *d=r->free_descriptors;r->free_descriptors=d->next;d->next=NULL;
 for(unsigned j=0;j<3;j++)d->roles[j]=roles[j]>=0&&roles[j]<players->player_count?roles[j]:-1;
 c->active=1;c->source_state=1;c->pending_source_slot=(int32_t)slot;c->source_slot=-1;c->descriptor=d;*out=c;
 struct ssx3_native_script_archive_slot *archive=NULL;struct ssx3_native_file_result result={0};
 if(!ssx3_native_script_archive_begin(r->archives,(int32_t)slot,&archive,&result)){
  c->prepare_error=result.native_error?result.native_error:EIO;*error=c->prepare_error;return 0;
 }
 return 1;
}
int ssx3_native_script_context_poll(struct ssx3_native_script_runtime *r,struct ssx3_native_script_context *c,int *error)
{
 if(!r||!c||!error)return 0;*error=0;
 if(c<r->contexts||c>=r->contexts+16||!c->active){*error=EINVAL;return 0;}
 if(c->cleanup_pending||c->retire_phase){*error=EBUSY;return 0;}
 if(c->prepare_error){*error=c->prepare_error;return 0;}
 if(c->source_state!=1)return 1;
 int32_t slot=c->pending_source_slot;
 if(slot<0||(size_t)slot>=r->index.count||!r->index.slots){*error=EINVAL;return 0;}
 /* F7BF0 can dispatch callbacks while removing a root. The selected
  * object's actual retained archive, not its Source key or number, owns it. */
 struct ssx3_native_script_object *object=r->index.slots[slot].object;if(!object)return 1;
 if(program_parent_busy(r,object))return 1;
 c->source_slot=slot;c->pending_source_slot=-1;c->source_state=2;
 if(r->pending_task){c->prepare_error=*error=EBUSY;return 0;}
 if(!r->free_tasks){c->prepare_error=*error=ENOSPC;return 0;}
 struct ssx3_native_script_task *task=NULL;
 if(!ssx3_native_script_task_acquire_object(r,object,&task,error)){c->retiring_task=r->pending_task;c->prepare_error=*error?*error:EIO;*error=c->prepare_error;return 0;}
 if((*error=ssx3_native_script_context_attach_task(c,task))!=0){c->retiring_task=task;c->prepare_error=*error;return 0;}
 if(ssx3_native_original_compare_f32(c->pending_time_scale,0.0f)==SSX3_NUM_GREATER){
  task->time_scale=c->pending_time_scale;c->pending_time_scale=0.0f;
 }
 ++r->index.slots[slot].state;c->source_ref=1;return 1;
}
/* F3460/F2810: finish the task while retaining its loaded context. */
int ssx3_native_script_context_stop_task(struct ssx3_native_script_runtime *r,unsigned ordinal,int *error)
{
 if(!error)return 0;*error=0;
 if(!r||!r->initialized||ordinal>=16){*error=EINVAL;return 0;}
 struct ssx3_native_script_context *c=&r->contexts[ordinal];
 if(!c->active||!c->task||c->task->context!=c){*error=EINVAL;return 0;}
 struct ssx3_native_script_task *task=c->task;
 if(task->retiring||c->cleanup_pending){*error=EBUSY;return 0;}
 if(!c->started)return 1;
 /* F2180 runs outside Source's +3C update window; closing the currently
  * dispatched native scope there has no qualified backing yet. */
 if(task->resetting){*error=ENOTSUP;return 0;}
 if(task->updating){task->stop_requested=1;return 1;}
 task->pause_count=0;task->scheduled_state=5;
 return scheduled_task_frame(r,task,r->frame_services,error);
}

/* F3660/F3690 use F2680/F2690 with wrapping 32-bit INC/DEC. */
static int context_pause_change(struct ssx3_native_script_runtime *r,unsigned ordinal,int resume,int *error)
{
 if(!error)return 0;*error=0;
 if(!r||!r->initialized||ordinal>=16){*error=EINVAL;return 0;}
 struct ssx3_native_script_context *c=&r->contexts[ordinal];
 if(!c->active||!c->task||c->task->context!=c){*error=EINVAL;return 0;}
 struct ssx3_native_script_task *task=c->task;
 if(c->cleanup_pending||task->retiring){*error=EBUSY;return 0;}
 /* F2650 starts the Source task immediately; native defers initialization
  * to the next frame, but c->started already represents its pending state. */
 if(c->started){
  uint32_t bits;memcpy(&bits,&task->pause_count,sizeof bits);
  bits=resume?bits-1u:bits+1u;memcpy(&task->pause_count,&bits,sizeof bits);
  if(resume&&task->pause_count<0)task->pause_count=0;
 }
 if(!resume){if(task->pause_count>0)c->source_state=5;}
 else if(c->source_state==5&&task->pause_count<=0)
  c->source_state=(task->scheduled_state==3||task->scheduled_state==4)?4:3;
 return 1;
}
int ssx3_native_script_context_pause(struct ssx3_native_script_runtime *r,unsigned ordinal,int *error)
{return context_pause_change(r,ordinal,0,error);}
int ssx3_native_script_context_resume(struct ssx3_native_script_runtime *r,unsigned ordinal,int *error)
{return context_pause_change(r,ordinal,1,error);}
/* F3500 first performs its signalling FCOMP even for a missing context. */
int ssx3_native_script_context_set_time_scale(struct ssx3_native_script_runtime *r,unsigned ordinal,float rate,int *error)
{
 if(!r||!error)return 0;*error=0;
 if(ssx3_native_original_compare_f32(rate,0.01f)==SSX3_NUM_LESS)return 0;
 if(!r->initialized||ordinal>=16||!r->contexts[ordinal].active)return 0;
 struct ssx3_native_script_context *c=&r->contexts[ordinal];
 if(c->cleanup_pending||c->retire_phase||c->stopping||c->prepare_error||
    (c->task&&c->task->retiring)){*error=EBUSY;return 0;}
 if(c->source_state==1)c->pending_time_scale=rate;
 else if(c->task)c->task->time_scale=rate;
 else {*error=ENODATA;return 0;}
 return 1;
}
/* F8E50 stores the selected view in the retained descriptor before F3400.
 * F2650 starts an idle task; scope scheduling is still a separate operation. */
int ssx3_native_script_start_loaded(struct ssx3_native_script_runtime *r,struct ssx3_native_script_context *c,int32_t view,uint8_t context_option,uint8_t task_option,int *error)
{
 if(!r||!c||!error)return 0;*error=0;
 if(c<r->contexts||c>=r->contexts+16||!c->active||!c->descriptor||!c->task||c->retire_phase){*error=EINVAL;return 0;}
 if(c->prepare_error){*error=c->prepare_error;return 0;}
 if(c->cleanup_pending||c->task->retiring){*error=EBUSY;return 0;}
 c->descriptor->view=view;
 if(c->started&&c->task->updating)c->task->stop_requested=0;
 if(!c->started){c->context_option=context_option;c->task_option=task_option;c->started=1;c->source_state=3;}
 return 1;
}
static int stop_loaded(struct ssx3_native_script_runtime *r,struct ssx3_native_script_context *c,int *error,struct ssx3_script_close_outcome *out)
{
 if(!c->retire_phase){
  /* F3590 owns this context across cancellation and the native join. The
   * join can dispatch another Source frame before it returns. Publish the
   * retirement admission first, including across an unconsumed error. */
  c->cleanup_pending=1;
  if(c->task)c->task->retiring=1;
  if(c->retiring_task)c->retiring_task->retiring=1;
  /* F3590 cancels the actual pending operation only while the requested
   * program is still absent; completed published roots remain owned. */
  if(c->source_state==1&&c->pending_source_slot>=0){
   /* FA3D0/F9230 chooses the first matching occupied slot, including a
    * published root. F7C70 cancels only if that slot still has a request. */
   for(unsigned i=2;i<10;i++){struct ssx3_native_script_archive_slot *a=&r->archives->slots[i];
    if(a->number!=c->pending_source_slot||(!a->operation&&!a->archive&&!a->publication&&!a->unindexed&&!a->borrowed_backing))continue;
    if(!a->retiring&&r->index.slots[c->pending_source_slot].object)break;
    if(a->operation||a->retiring){struct ssx3_native_file_result result={0};
     struct ssx3_script_close_outcome child={0};*error=ssx3_native_script_archive_close_continue(r->archives,a,&result,&child);
     if(child.operation_error&&!c->retire_operation_error)c->retire_operation_error=child.operation_error;
     if(child.cleanup_error&&!c->retire_error)c->retire_error=child.cleanup_error;
     int closed=child.completed;
     if(!a->operation&&!a->archive&&!a->publication&&!a->unindexed&&!a->borrowed_backing&&
        (r->course.archive_finishing&(1u<<i))){
      if(r->course.source_key)*r->course.source_key=10;
      r->course.archive_finishing&=(uint16_t)~(1u<<i);
     }
     if(!closed)return 0;*error=0;
    }
    break;
   }
  }
  c->pending_source_slot=-1;
  /* F3460/F2810 closes live scopes before F8E90 returns the descriptor.
   * Keep the context and descriptor reachable if a native leave fails. */
  if(c->started&&c->task){
   int closed=close_task_scopes(c->task,error);
   if(c->task->retire_operation_error&&!c->retire_operation_error)c->retire_operation_error=c->task->retire_operation_error;
   if(c->task->retire_cleanup_error&&!c->retire_error)c->retire_error=c->task->retire_cleanup_error;
   if(!closed)return 0;
   *error=ssx3_script_course_task_callback(r,c->task,0);if(*error)return 0;
  }
  c->started=0;c->source_state=2;
  if(c->descriptor){descriptor_return(r,c->descriptor);c->descriptor=NULL;}
  c->retiring_task=c->retiring_task?c->retiring_task:c->task;
  if(c->task&&(*error=context_detach_task(c))!=0)return 0;
  c->retire_phase=1;
 }
 if(c->retire_phase==1){
  if(c->retiring_task){struct ssx3_sound_cancel_outcome child={0};*error=ssx3_native_script_task_release_continue(r,c->retiring_task,&child);
   if(child.operation_error&&!c->retire_operation_error)c->retire_operation_error=child.operation_error;
   if(child.cleanup_error&&!c->retire_error)c->retire_error=child.cleanup_error;
   if(!child.completed)return 0;*error=0;}
  c->retiring_task=NULL;c->retire_phase=2;
 }
 if(c->retire_phase==2){
  if(c->source_ref){if(c->source_slot<0||(size_t)c->source_slot>=r->index.count||!r->index.slots){*error=EINVAL;return 0;}
   --r->index.slots[c->source_slot].state;c->source_ref=0;}
  else c->source_slot=-1;
  c->retire_phase=3;
 }
 if(c->retire_phase==3&&c->source_slot>=0&&!r->index.slots[c->source_slot].state){
  if(!r->archives||!r->archives->channel){*error=ENODATA;return 0;}
  for(unsigned i=2;i<10;i++){
   struct ssx3_native_script_archive_slot *a=&r->archives->slots[i];
   if((a->operation||a->archive||a->publication||a->unindexed||a->borrowed_backing)&&a->number==c->source_slot){
    struct ssx3_native_file_result result;
    struct ssx3_script_close_outcome child={0};*error=ssx3_native_script_archive_close_continue(r->archives,a,&result,&child);
    if(child.operation_error&&!c->retire_operation_error)c->retire_operation_error=child.operation_error;
    if(child.cleanup_error&&!c->retire_error)c->retire_error=child.cleanup_error;
    if(!child.completed)return 0;*error=0;break;
   }
  }
 }
 out->operation_error=c->prepare_error?c->prepare_error:c->retire_operation_error;out->cleanup_error=c->retire_error;out->completed=1;
 c->retire_error=c->retire_operation_error=0;
 c->active=0;c->source_state=0;c->cleanup_pending=0;c->retire_phase=0;c->automatic_retirement=0;c->source_slot=c->pending_source_slot=-1;c->prepare_error=0;c->started=0;c->pending_time_scale=0.0f;c->context_option=c->task_option=0;return 1;
}
void ssx3_native_script_retain_close_result(struct ssx3_native_script_runtime *r,const struct ssx3_script_close_outcome *out)
{
 if(!r||!out)return;
 if(out->operation_error&&!r->channel_close_operation_error)r->channel_close_operation_error=out->operation_error;
 if(out->cleanup_error&&!r->channel_close_error)r->channel_close_error=out->cleanup_error;
 int error=out->operation_error?out->operation_error:out->cleanup_error;
 if(error&&!r->course.frame_error)r->course.frame_error=error;
}
int ssx3_native_script_stop_loaded_continue(struct ssx3_native_script_runtime *r,struct ssx3_native_script_context *c,
 struct ssx3_script_close_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_script_close_outcome){0};
 if(!r||!c)return EINVAL;
 if(c<r->contexts||c>=r->contexts+16||!c->active)return EINVAL;
 out->operation_error=c->prepare_error?c->prepare_error:c->retire_operation_error;out->cleanup_error=c->retire_error;
 if(c->stopping)return EBUSY;c->stopping=1;int error=0;
 int completed=stop_loaded(r,c,&error,out);c->stopping=0;
 if(!completed){out->operation_error=c->prepare_error?c->prepare_error:c->retire_operation_error;out->cleanup_error=c->retire_error;ssx3_native_script_retain_close_result(r,out);return error?error:EBUSY;}
 ssx3_native_script_retain_close_result(r,out);return out->cleanup_error;
}
int ssx3_native_script_stop_loaded(struct ssx3_native_script_runtime *r,struct ssx3_native_script_context *c,int *error)
{
 if(!error)return 0;struct ssx3_script_close_outcome out={0};int current=ssx3_native_script_stop_loaded_continue(r,c,&out);
 *error=out.operation_error?out.operation_error:current;return out.completed&&!*error;
}
