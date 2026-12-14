/* Component F3310 on the real process actor and delivered input timer. F8A10
 * publishes the original numbered archives separately; no channel choice or
 * course transition is synthesized by this probe. */
struct script_f3310_probe {
 struct ssx3_native_script_runtime *runtime;
 struct ssx3_script_selection_services selection;
 struct ssx3_native_script_context *context[2];
 struct ssx3_native_script_task *expected[2];
 float expected_rate[2];
 unsigned count,calls,observed,nan_pending;
 int error,expected_error;
};
static uint32_t script_f3310_tick(void *opaque,uint32_t argument,uint32_t lateness)
{
 (void)argument;(void)lateness;
 struct script_f3310_probe *p=opaque;
 if(p->observed||p->error)return 0;
 ++p->calls;
 for(unsigned i=0;i<p->count;i++){
  struct ssx3_native_script_context *c=p->context[i];
  if(!c||!c->active||c->cleanup_pending||c->source_state!=1||c->task||
     c->pending_source_slot<0||(size_t)c->pending_source_slot>=p->runtime->index.count||
     !p->runtime->index.slots[c->pending_source_slot].object){p->error=EIO;return 0;}
 }
 if(p->nan_pending)feclearexcept(FE_INVALID);
 int native=0,ok=ssx3_native_script_runtime_frame(p->runtime,&p->selection,&native);
 if(p->nan_pending&&!fetestexcept(FE_INVALID))p->error=EIO;
 if(p->expected_error){
  if(ok||native!=p->expected_error||p->context[0]->prepare_error!=native||
     p->context[0]->source_state!=2||p->context[0]->task)p->error=EIO;
 }else if(!ok)p->error=native?native:EIO;
 else for(unsigned i=0;i<p->count;i++){
  struct ssx3_native_script_context *c=p->context[i];
  if(c->source_state!=2||c->pending_source_slot!=-1||c->source_slot<0||
     (size_t)c->source_slot>=p->runtime->index.count||!c->source_ref||c->started||
     c->task!=p->expected[i]||!c->task||c->task->context!=c||
     c->task->scheduled_state||c->task->scheduled_time!=0.0f||
     c->task->time_scale!=p->expected_rate[i]||
     (p->nan_pending?!isnan(c->pending_time_scale):c->pending_time_scale!=0.0f)||
     !c->task->program_owner||c->task->program_owner!=p->runtime->index.slots[c->source_slot].object||
     p->runtime->index.slots[c->source_slot].state!=1||c->task->program_owner->asset.task_uses!=1)p->error=EIO;
 }
 p->observed=1;return 0;
}
static int script_f3310_publish(struct player_speech_fixture *f,struct script_f3310_probe *p)
{
 double deadline=active_draw_time()+90.0;int e=0,native=0,ready=0;
 struct ssx3_native_file_result result={0};
 for(;;){
  if(!ssx3_script_course_ready(p->runtime,&ready,&result,&native))return native?native:EIO;
  unsigned published=0;
  for(unsigned i=0;i<p->count;i++){
   struct ssx3_native_script_context *c=p->context[i];
   if(!c||!c->active||c->source_state!=1||c->task||c->pending_source_slot<0||
      (size_t)c->pending_source_slot>=p->runtime->index.count)return EIO;
   if(p->runtime->index.slots[c->pending_source_slot].object)++published;
  }
  if(published==p->count)return 0;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  e=active_draw_pump(f);if(e)return e;
 }
}
static int script_f3310_dispatch(struct player_speech_fixture *f,struct script_f3310_probe *p)
{
 struct ssx3_process_callbacks *callbacks=f->sound->process->callbacks;
 if(!callbacks||!ssx3_process_callbacks_is_actor(callbacks)||!callbacks->timers)return ENODATA;
 if(!ssx3_process_callbacks_register(callbacks,script_f3310_tick,p,1,1))return ENOSPC;
 double deadline=active_draw_time()+90.0;int error=0;
 while(!p->observed&&!p->error){
  if(active_draw_time()>deadline){error=ETIMEDOUT;break;}
  error=active_draw_pump(f);if(error)break;
 }
 ssx3_process_callbacks_remove(callbacks,script_f3310_tick,p);
 if(!error)error=p->error;
 if(!error&&(!p->calls||!p->observed))error=EIO;
 return error;
}
static int player_script_f3310_pending(struct player_speech_fixture *f)
{
 struct ssx3_native_script_runtime *r=f->script_owner;
 if(!r||!r->initialized||!r->archives||!r->course.source_key||!r->course.animations||
    !r->course.sounds||r->course.entry_stage!=4||!f->game.players||!f->game.world||
    !f->game.world->render||!f->inputs.characters||!f->inputs.service_data)return ENODATA;
 struct script_f3310_probe p={.runtime=r,.selection={f->game.players,f->inputs.characters,
   f->inputs.service_data,f->game.world->render,f->sound}};
 const int32_t roles[3]={0,-1,-1};
 /* Explicit F8D90 resource arguments for the component, selected from known
  * original programs with an empty live index slot. This is not a course
  * filter selection. */
 static const unsigned candidates[]={75,76,65,0};
 unsigned ids[2],found=0;
 for(unsigned i=0;i<sizeof candidates/sizeof candidates[0]&&found<2;i++)
  if(candidates[i]<r->index.count&&!r->index.slots[candidates[i]].object)ids[found++]=candidates[i];
 if(found!=2)return ENODATA;
 int error=0,native=0;unsigned canceled_ordinal=0;
 const char *phase="pending cancellation prepare";
 struct ssx3_native_script_task *held[10]={0};unsigned held_count=0;
 /* Stop a real pending request before F8A10 publishes it, then reuse the
  * actual context/descriptor. The join can dispatch Source callbacks. */
 if(!ssx3_native_script_prepare(r,f->game.players,ids[0],roles,&p.context[0],&native)){
  error=native?native:EIO;goto done;
 }
 if(!p.context[0]||p.context[0]->source_state!=1||p.context[0]->task){error=EIO;goto done;}
 canceled_ordinal=p.context[0]->ordinal;
 /* F3500 compares before lookup, accepts unordered, and leaves the raw
  * pending value until F3160 retirement or a positive F3070 transfer. */
 uint32_t below_bits=UINT32_C(0x3c23d709),nan_bits=UINT32_C(0x7fc12345);float below,nan_rate;
 memcpy(&below,&below_bits,sizeof below);memcpy(&nan_rate,&nan_bits,sizeof nan_rate);
 if(ssx3_native_script_context_set_time_scale(r,canceled_ordinal,below,&native)||native||
    p.context[0]->pending_time_scale!=0.0f){error=EIO;goto done;}
 feclearexcept(FE_INVALID);
 if(!ssx3_native_script_context_set_time_scale(r,canceled_ordinal,nan_rate,&native)||native||
    !fetestexcept(FE_INVALID)||!isnan(p.context[0]->pending_time_scale)){error=EIO;goto done;}
 phase="pending cancellation stop";
 if(!ssx3_native_script_stop_loaded(r,p.context[0],&native)){error=native?native:EIO;goto done;}
 p.context[0]=NULL;
 if(r->index.slots[ids[0]].object){error=EIO;goto done;}
 /* Exhaust only the actual F0A80 task pool, using the already-owned course
  * program. F3070's native ENOSPC is latched in the real context and the
  * publication remains owned for explicit cleanup after that consumed error. */
 phase="course prefetch task pool exhaustion";
 struct ssx3_script_channel *channel=&r->course.channels[0];
 if(!r->course.channels_constructed||channel->queue_read>=5||r->index.count<=73){error=ENODATA;goto done;}
 struct ssx3_script_channel_item *next=&channel->queue[(channel->queue_read+1)%5];
 if(next->filter_group!=5||next->handle<0||next->handle>=16){error=ENODATA;goto done;}
 struct ssx3_native_script_context *prefetch=&r->contexts[next->handle];
 if(!prefetch->active||prefetch->source_state!=2||prefetch->source_slot!=73||
    !prefetch->task||!prefetch->source_ref||!prefetch->task->program_owner||
    prefetch->task->program_owner!=r->index.slots[73].object){error=ENODATA;goto done;}
 struct ssx3_native_script_object *owned=prefetch->task->program_owner;
 while(r->free_tasks){
  if(held_count==10||!ssx3_native_script_task_acquire_object(r,owned,&held[held_count],&native)){
   error=native?native:EIO;goto done;
  }
  ++held_count;
 }
 if(!held_count){error=ENOSPC;goto done;}
 p.count=1;p.expected_error=ENOSPC;
 phase="pool exhaustion pending prepare";
 if(!ssx3_native_script_prepare(r,f->game.players,ids[0],roles,&p.context[0],&native)){
  error=native?native:EIO;goto done;
 }
 if(p.context[0]->ordinal!=canceled_ordinal){error=EIO;goto done;}
 phase="pool exhaustion archive publication";error=script_f3310_publish(f,&p);if(error)goto done;
 phase="pool exhaustion timer frame";error=script_f3310_dispatch(f,&p);if(error)goto done;
 if(ssx3_native_script_context_poll(r,p.context[0],&native)||native!=ENOSPC){error=EIO;goto done;}
 phase="pool exhaustion context retirement";
 if(!ssx3_native_script_stop_loaded(r,p.context[0],&native)){error=native?native:EIO;goto done;}
 p.context[0]=NULL;
 /* No task/reference was acquired. Its actual numbered archive remains an
  * independently owned published root until the original F7BF0 close. */
 phase="pool exhaustion root retirement";
 for(unsigned i=2;i<10;i++)if(r->archives->slots[i].number==(int32_t)ids[0]&&
   r->archives->slots[i].publication){
  struct ssx3_native_file_result result={0};
  if(!ssx3_native_script_archive_close(r->archives,&r->archives->slots[i],&result,&native)){
   error=native?native:EIO;goto done;
  }
  break;
 }
 if(r->index.slots[ids[0]].object){error=EBUSY;goto done;}
 phase="pool exhaustion task retirement";
 while(held_count){
  if(!ssx3_native_script_task_release(r,held[held_count-1],&native)){error=native?native:EIO;goto done;}
  held[--held_count]=NULL;
 }
 /* Two real concurrent pending contexts prove the physical slot order and
  * the task-pool transfer; neither is stepped in the preceding F0A60 pass. */
 p.count=2;p.expected_error=0;p.calls=p.observed=0;
 phase="two pending contexts prepare";
 for(unsigned i=0;i<2;i++){
  if(!ssx3_native_script_prepare(r,f->game.players,ids[i],roles,&p.context[i],&native)){
   error=native?native:EIO;goto done;
  }
 }
 if(p.context[0]->ordinal!=canceled_ordinal||p.context[0]->ordinal>=p.context[1]->ordinal||
    !r->free_tasks||!r->free_tasks->next){error=EIO;goto done;}
 p.expected[0]=r->free_tasks;p.expected[1]=r->free_tasks->next;
 p.expected_rate[0]=0.5f;p.expected_rate[1]=2.0f;
 for(unsigned i=0;i<2;i++)if(!ssx3_native_script_context_set_time_scale(r,p.context[i]->ordinal,p.expected_rate[i],&native)){error=native?native:EIO;goto done;}
 phase="two pending archives publication";error=script_f3310_publish(f,&p);if(error)goto done;
 phase="two pending timer frame";error=script_f3310_dispatch(f,&p);if(error)goto done;
 phase="two pending owner retirement";
 if(ssx3_native_script_archive_slots_close(r->archives,&native)||native!=EBUSY){error=EIO;goto done;}
 if(!ssx3_native_script_stop_loaded(r,p.context[0],&native)){error=native?native:EIO;goto done;}
 p.context[0]=NULL;
 if(!p.context[1]->active||!p.context[1]->source_ref||!p.context[1]->task||
    p.context[1]->task->program_owner!=r->index.slots[ids[1]].object){error=EIO;goto done;}
 if(!ssx3_native_script_stop_loaded(r,p.context[1],&native)){error=native?native:EIO;goto done;}
 p.context[1]=NULL;
 if(r->index.slots[ids[0]].object||r->index.slots[ids[1]].object){error=EBUSY;goto done;}
 /* Reuse the same physical context and numbered archive after retirement. */
 p.count=1;p.calls=p.observed=0;
 phase="fresh pending context prepare";
 if(!ssx3_native_script_prepare(r,f->game.players,ids[0],roles,&p.context[0],&native)){
  error=native?native:EIO;goto done;
 }
 if(p.context[0]->ordinal!=canceled_ordinal||!r->free_tasks){error=EIO;goto done;}
 p.expected[0]=r->free_tasks;p.expected_rate[0]=1.0f;p.nan_pending=1;
 if(p.context[0]->pending_time_scale!=0.0f||
    !ssx3_native_script_context_set_time_scale(r,p.context[0]->ordinal,nan_rate,&native)){error=native?native:EIO;goto done;}
 phase="fresh pending archive publication";error=script_f3310_publish(f,&p);if(error)goto done;
 phase="fresh pending timer frame";error=script_f3310_dispatch(f,&p);if(error)goto done;
 uint32_t retained_nan=0;memcpy(&retained_nan,&p.context[0]->pending_time_scale,sizeof retained_nan);
 if(retained_nan!=nan_bits){error=EIO;goto done;}
 phase="fresh pending context retirement";
 if(!ssx3_native_script_stop_loaded(r,p.context[0],&native)){error=native?native:EIO;goto done;}
 p.context[0]=NULL;
 if(r->index.slots[ids[0]].object){error=EBUSY;goto done;}
 fprintf(stderr,"SCRIPT_F3310_PENDING_PASS actual_numbered_archives=%u,%u Source_actor_timer_callback F0A60_then_16_contexts pending_stop native_ENOSPC_retained_root explicit_F7BF0 two_context_order owner_retirement fresh_reuse half_two_transfer nan_signalling_retained no_FC0C0\n",ids[0],ids[1]);
done:
 if(error){
  fprintf(stderr,"SCRIPT_F3310_PENDING_FAIL phase=%s error=%d native=%d ids=%u,%u count=%u calls=%u observed=%u callback_error=%d expected_error=%d held=%u free=%d pending=%u finishing=%u\n",
   phase,error,native,ids[0],ids[1],p.count,p.calls,p.observed,p.error,p.expected_error,held_count,
   r->free_tasks!=NULL,r->archives->pending,(unsigned)r->course.archive_finishing);
  for(unsigned i=0;i<2;i++)if(p.context[i]){
   const struct ssx3_native_script_context *c=p.context[i];
   fprintf(stderr,"SCRIPT_F3310_CONTEXT index=%u ordinal=%u active=%u state=%u slot=%d pending=%d task=%d ref=%u cleanup=%u retire=%u stop=%u prepare_error=%d\n",
    i,c->ordinal,c->active,c->source_state,c->source_slot,c->pending_source_slot,
    c->task!=NULL,c->source_ref,c->cleanup_pending,c->retire_phase,c->stopping,c->prepare_error);
  }
  for(unsigned i=0;i<10;i++){
   const struct ssx3_native_script_archive_slot *a=&r->archives->slots[i];
   if(a->operation||a->archive||a->publication||a->retiring||a->joining||a->publishing)
    fprintf(stderr,"SCRIPT_F3310_ARCHIVE slot=%u number=%d operation=%d archive=%d publication=%d retiring=%u closing=%u joining=%u publishing=%u partial=%u\n",
     i,a->number,a->operation!=NULL,a->archive!=NULL,a->publication!=NULL,
     a->retiring,a->closing,a->joining,a->publishing,a->publication_incomplete);
  }
 }
 for(unsigned i=0;i<2;i++)if(p.context[i]&&p.context[i]->active){
  int e=0;if(!ssx3_native_script_stop_loaded(r,p.context[i],&e)&&!error)error=e?e:EIO;
 }
 while(held_count){int e=0;if(!ssx3_native_script_task_release(r,held[held_count-1],&e)){if(!error)error=e?e:EIO;break;}--held_count;}
 /* A failed F3070 can leave a published root without a Source reference.
  * Retire only these initially empty numbered slots, and only after every
  * retained context and task using this probe has actually left. */
 int retained=held_count!=0;
 for(unsigned i=0;i<2;i++)if(p.context[i]&&p.context[i]->active)retained=1;
 if(!retained)for(unsigned n=0;n<2;n++)if(!r->index.slots[ids[n]].state){
  for(unsigned i=2;i<10;i++)if(r->archives->slots[i].number==(int32_t)ids[n]&&
     (r->archives->slots[i].operation||r->archives->slots[i].archive||
      r->archives->slots[i].publication||r->archives->slots[i].unindexed||r->archives->slots[i].borrowed_backing)){
   struct ssx3_native_file_result result={0};int e=0;
   if(!ssx3_native_script_archive_close(r->archives,&r->archives->slots[i],&result,&e)&&!error)error=e?e:EIO;
  }
 }
 return error;
}
