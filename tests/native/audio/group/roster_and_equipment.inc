/* The same execution task owns the prefix and the entire roster continuation.
 * Source only observes mutable loader fields at explicit parked checkpoints or
 * after the execution manager has actually released the task. */
#include "../../player/scripts/script_f3310_pending_probe.inc"
struct roster_worker_probe {
 struct ssx3_native_execution_task task;
 struct ssx3_gameplay_loader *loader;
 atomic_int parked,proceed,cancel;
 int pass,ready,application_error,apc_delivered;
};
static void roster_worker_apc(void *context)
{int *delivered=context;++*delivered;}
static void roster_worker_run(struct ssx3_native_execution_task *base)
{
 struct roster_worker_probe *w=(void *)((char *)base - offsetof(struct roster_worker_probe,task));
 struct ssx3_native_execution_manager *manager=w->loader->prefix.worker_manager;
 struct ssx3_native_actor *actor=ssx3_native_execution_manager_task_actor(manager,base);int native=0;
 if(!actor||!ssx3_native_actor_is_current(actor)||
    !ssx3_native_actor_queue_apc(actor,roster_worker_apc,&w->apc_delivered,&native)||
    !ssx3_native_actor_delay_zero(actor,&native)||w->apc_delivered!=1){base->native_error=native?native:EIO;return;}
 atomic_store_explicit(&w->parked,1,memory_order_release);
 while(!atomic_load_explicit(&w->proceed,memory_order_acquire)){
  if(atomic_load_explicit(&w->cancel,memory_order_acquire))return;
  struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
 }
 while(!w->ready&&!atomic_load_explicit(&w->cancel,memory_order_acquire)){
  int error=w->pass>=3?ssx3_gameplay_loader_step(w->loader,&w->ready):
   ssx3_gameplay_loader_step_roster(w->loader,&w->ready);
  if(error){
   if(w->pass==0&&error==ERANGE){
    int again=1,latched=ssx3_gameplay_loader_step_roster(w->loader,&again);
    struct ssx3_player_manager *m=w->loader->prefix.game->players;
    if(latched==ERANGE&&!again&&!w->ready&&w->loader->error==ERANGE&&m&&m->owned_humans[0]&&
       m->players[0]==&m->owned_humans[0]->player&&!m->player_count&&!m->human_count){
     w->application_error=error;return;
    }
    base->native_error=EIO;return;
   }
   base->native_error=error;return;
  }
  if(w->pass==1&&w->loader->prefix.game->players&&
     w->loader->prefix.game->players->owned_humans[0]){
   struct ssx3_player_manager *m=w->loader->prefix.game->players;
   struct ssx3_player *p=&m->owned_humans[0]->player;
   if(w->ready||p->load_state>=7||m->players[0]!=p||m->humans[0]||m->player_count||m->human_count){base->native_error=EIO;return;}
   atomic_store_explicit(&w->parked,2,memory_order_release);
   while(!atomic_load_explicit(&w->cancel,memory_order_acquire)){
    struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
   }
   return;
  }
  if(w->pass==3&&w->loader->stage==5){
   if(w->ready){base->native_error=EIO;return;}
   atomic_store_explicit(&w->parked,3,memory_order_release);
   while(!atomic_load_explicit(&w->cancel,memory_order_acquire)){
    struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
   }
   return;
  }
  if(!w->ready){struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);}
 }
}
static int player_roster_worker_probe(struct player_speech_fixture *f,
 struct ssx3_native_game_action_owner *actions)
{
 struct ssx3_native_game_process_context *process=f->game.process;
 struct ssx3_native_execution_manager *manager=process->frontend->game_loop->execution;
 struct ssx3_game_services_owner *services=f->inputs.services;
 struct ssx3_frontend_rules *rules=&process->frontend->frontend_rules,previous_rules=*rules;
 const uint32_t counts[3]={0,2,53},sizes[3]={0x4000,0x8000,0x20000};
 int error=0,native=0,controller_changed=0;
 if(!manager||ssx3_native_execution_manager_pending(manager))return EBUSY;
 ssx3_frontend_rules_clear(rules);
 ssx3_frontend_rules_set(rules,2,750);ssx3_frontend_rules_set(rules,3,1);
 ssx3_frontend_rules_set(rules,6,1);ssx3_frontend_rules_set(rules,7,1);ssx3_frontend_rules_set(rules,8,1);
 for(int pass=0;pass<5&&!error;pass++){
  if(pass==0){if(!ssx3_game_services_character_controller(services,0,-1,&native)){error=native?native:EIO;break;}controller_changed=1;}
  error=ssx3_gameplay_loader_begin(&f->loader,&f->game,&f->world,&f->settings,&f->inputs,&f->animation,actions,f->live_priority,counts,sizes);
  if(error)break;
  struct roster_worker_probe worker={.task={.run=roster_worker_run},.loader=&f->loader,.pass=pass};
  atomic_init(&worker.parked,0);atomic_init(&worker.proceed,0);atomic_init(&worker.cancel,0);
  error=ssx3_gameplay_loader_bind_worker(&f->loader,&worker.task);
  if(!error&&!ssx3_native_execution_manager_submit(manager,&worker.task,&native))error=native?native:EIO;
  int submitted=!error,checked=0,cancelled=0;
  double deadline=active_draw_time()+180.0;
  while(submitted&&ssx3_native_execution_manager_pending(manager)){
   int parked=atomic_load_explicit(&worker.parked,memory_order_acquire);
   if(parked==1&&!checked){
    struct ssx3_gameplay_loader before=f->loader;int ready=1;
    if(ssx3_native_execution_manager_task_actor(manager,&worker.task)||worker.apc_delivered!=1||
       ssx3_gameplay_loader_close(&f->loader)!=EBUSY||memcmp(&before,&f->loader,sizeof before)||
       (pass>=3?ssx3_gameplay_loader_step(&f->loader,&ready):
        ssx3_gameplay_loader_step_roster(&f->loader,&ready))!=EPERM||ready||
       (pass>=3?ssx3_gameplay_loader_join_worker(&f->loader):
        ssx3_gameplay_loader_join_roster_worker(&f->loader))!=EBUSY)error=EIO;
    checked=1;atomic_store_explicit(&worker.proceed,1,memory_order_release);
   }
   if(parked==2&&!cancelled){cancelled=1;atomic_store_explicit(&worker.cancel,1,memory_order_release);}
   if(parked==3&&!cancelled){
    struct ssx3_gameplay_loader before=f->loader;int32_t texture=-1;
    if(f->loader.stage!=5||f->loader.post_menu.stage||f->game.post_menu||
       !f->game.views||!ssx3_native_gameplay_menu_ready(&f->game)||
       ssx3_native_gameplay_menu_texture(&f->game,&texture)||texture<0||
       !ssx3_renderer_texture_selector_present(f->world.render->renderer,texture)||
       !f->world.render->renderer->textures.entry[texture]->source_name||
       strcmp(f->world.render->renderer->textures.entry[texture]->source_name,"menu")||
       ssx3_gameplay_loader_close(&f->loader)!=EBUSY||memcmp(&before,&f->loader,sizeof before)||
       ssx3_gameplay_loader_join_worker(&f->loader)!=EBUSY)error=EIO;
    cancelled=1;atomic_store_explicit(&worker.cancel,1,memory_order_release);
   }
   if(!ssx3_native_execution_manager_service_callback(manager,&native)&&!error)error=native?native:EIO;
   int pump=active_draw_pump(f);if(pump&&!error)error=pump;
   if(active_draw_time()>deadline&&!error)error=ETIMEDOUT;
   if(error)atomic_store_explicit(&worker.cancel,1,memory_order_release);
   if(error&&active_draw_time()>deadline+10.0){fprintf(stderr,"Roster worker retained after failure %d\n",error);_Exit(1);}
  }
  if(!error&&worker.task.native_error)error=worker.task.native_error;
  if(!error&&(!checked||(pass==0&&(worker.application_error!=ERANGE||worker.ready))||
     ((pass==1||pass==3)&&(!cancelled||worker.ready))||
     ((pass==2||pass==4)&&!worker.ready)))error=EIO;
  if(!error&&pass==2){
   struct ssx3_player_manager *m=f->game.players;
   if(f->loader.stage!=4||f->loader.roster.stage!=10||f->game.roster!=&f->loader.roster||
      f->game.menu||f->game.post_menu||f->loader.post_menu.stage||
      !m||m->player_count!=2||m->human_count!=2||!f->game.replay||
      !f->game.replay->recording_initialized||f->game.replay->frames.frame_count!=10||
      !ssx3_native_gameplay_course_input_ready(&f->game)||
      f->world.parent.grid.world.track_manager!=m||process->ai_paths.manager!=m)error=EIO;
   for(unsigned i=0;!error&&i<2;i++){
    struct ssx3_player *p=m->players[i];
    if(!p||!m->owned_humans[i]||p!=&m->owned_humans[i]->player||m->humans[i]!=p||
       p->load_state!=7||p->load_error||p->selection_index!=(int)i||p->local_human_index!=(int)i||
       !p->input||!p->focus_box||!p->metrics||p->effect_value_ad0!=2||p->start_delay_ad8!=750||
       p->effect_value_ad4!=(i?1u:0u)||(!i&&p->reset.scalar_acc!=1.0f))error=EIO;
   }
   if(!error)error=ssx3_gameplay_loader_join_roster_worker(&f->loader);
  }
  if(!error&&pass==4){
   struct ssx3_player_manager *m=f->game.players;
   struct ssx3_native_script_runtime *script=f->script_owner;
   struct ssx3_script_channel *ch=&script->course.channels[0];
   if(f->loader.stage!=7||f->loader.post_menu.stage!=15||f->loader.post_menu.initial_phase_stage!=4||
      f->game.loading_prefix!=&f->loader.prefix||f->game.roster!=&f->loader.roster||
      f->game.post_menu!=&f->loader.post_menu||process->published_game_module!=&f->game||
      f->game.state_service.current_present||f->game.state_service.phase_pending||
      !f->game.state_service.phase_present||f->game.state_service.phase!=10||
      f->game.state_service.pending!=10||f->game.state_service.pending_argument||
      f->sound->world_start.load_stage!=11||!f->game.ui||!f->loader.post_menu.ui_owner||
      !f->loader.post_menu.ui_owner->hud.hud||
      f->game.ui->textures!=&f->loader.post_menu.ui_owner->textures||
      !ssx3_final_managers_owned(&f->loader.post_menu)||
      !m||m->player_count!=2||m->human_count!=2||!f->game.replay||
      !f->game.replay->recording_initialized||f->game.replay->frames.frame_count!=10||
      f->game.replay->state!=10||!ssx3_native_gameplay_course_input_ready(&f->game)||
      f->world.parent.grid.world.track_manager!=m||process->ai_paths.manager!=m||
      f->game.course_phase.script!=script||f->game.course_phase.state!=5||
      f->game.course_phase.entry_stage!=6||f->game.course_phase.ticks<5||script->phase_borrowers!=1||
      strcmp(script->course.section,"ARA1")||ch->state!=2||ch->field_b4!=1||ch->queue_read>=5)error=EIO;
   for(unsigned i=0;!error&&i<2;i++){
    struct ssx3_player *p=m->players[i];
    if(!p||!m->owned_humans[i]||p!=&m->owned_humans[i]->player||m->humans[i]!=p||
       p->load_state!=7||p->load_error||p->selection_index!=(int)i||p->local_human_index!=(int)i||
       !p->input||!p->focus_box||!p->metrics)error=EIO;
   }
   if(!error){
    struct ssx3_script_channel_item *first=&ch->queue[ch->queue_read];
    struct ssx3_script_channel_item *next=&ch->queue[(ch->queue_read+1)%5];
    if(first->filter_group!=4||next->filter_group!=5||first->handle<0||first->handle>=16||
       next->handle<0||next->handle>=16)error=EIO;
    else{
     struct ssx3_native_script_context *a=&script->contexts[first->handle],*b=&script->contexts[next->handle];
     if(a->source_state!=2||b->source_state!=2||!a->task||!b->task||a->started||b->started||
        (a->source_slot!=89&&a->source_slot!=96)||b->source_slot!=73||
        !a->task->program_owner||!b->task->program_owner||
        a->task->program_owner->asset.resource_id!=(uint32_t)a->source_slot||
        b->task->program_owner->asset.resource_id!=73)error=EIO;
     else{unsigned found=0;for(unsigned i=2;i<10;i++)
      if(script->archives->slots[i].number==a->source_slot&&script->archives->slots[i].publication)++found;
      if(found!=1)error=EIO;}
    }
   }
   if(!error)error=ssx3_gameplay_loader_join_worker(&f->loader);
   if(!error){f->stage="F3310 real asynchronous context pass";error=player_script_f3310_pending(f);}
  }
  if(controller_changed){if(!ssx3_game_services_character_controller(services,0,0,&native)&&!error)error=native?native:EIO;controller_changed=0;}
  if(error){struct ssx3_player_manager *m=f->game.players;
   fprintf(stderr,"ROSTER_WORKER_FAIL pass=%d error=%d task=%d app=%d loader=%u prefix=%u course=%u roster=%u populated=%u human_load=%d post_menu=%u initial_phase=%u sound_load=%u manager=%d\n",
    pass,error,worker.task.native_error,worker.application_error,f->loader.stage,f->loader.prefix.stage,
    f->loader.prefix.course.stage,f->loader.roster.stage,m?m->populated_init.stage:0,
    m&&m->owned_humans[0]?m->owned_humans[0]->player.load_state:-1,
    f->loader.post_menu.stage,f->loader.post_menu.initial_phase_stage,f->sound->world_start.load_stage,
    ssx3_native_execution_manager_status(manager));}
  int close=player_cc370_close(f);
  if(f->loader.prefix.game){fprintf(stderr,"Roster loader retained after close failure %d\n",close);_Exit(1);}
  if(!error&&close)error=close;
  if(error){fprintf(stderr,"ROSTER_WORKER_FAIL pass=%d error=%d task=%d app=%d stage=%u manager=%d\n",pass,error,worker.task.native_error,worker.application_error,f->loader.stage,ssx3_native_execution_manager_status(manager));break;}
  error=ssx3_native_gameplay_owner_close(&f->game);
  if(!error)error=ssx3_native_gameplay_owner_construct(&f->game);
  if(!error)error=ssx3_native_gameplay_owner_publish(&f->game,process);
 }
 if(controller_changed&&!ssx3_game_services_character_controller(services,0,0,&native)&&!error)error=native?native:EIO;
 *rules=previous_rules;
 if(!error)fprintf(stderr,"ROSTER_EXECUTION_WORKER_PASS expected_error partial_Human_cancel two_loaded_Humans replay course_input MenuSys_cancel full_CD2CE fresh_lifetimes\n");
 return error;
}
/* Exercise the real kind-9 operation before CC370. Snapshot the full
 * Source ID and reverse tables, not only the selected Player's records. */
static int player_equipment_prepare_probe(struct ssx3_game_services_owner *services,
 struct ssx3_character_process *characters,struct ssx3_gameplay_loader *loader)
{
 if(!services||!characters||!characters->catalog||characters->profiles_initialized!=30)return EINVAL;
 struct snapshot {size_t count,reverse_count;int16_t ids[0x20d];uint16_t flags[0x20d];int16_t *reverse;} before[30]={{0}};
 int error=0,native=0;struct ssx3_bolt_catalog *catalog=characters->catalog;
 size_t original_records=catalog->record_count,auxiliary=catalog->auxiliary_count[1];
 struct source_key {int8_t mode;int16_t id;} *keys=NULL;
 struct ssx3_bolt_auxiliary *relations=NULL;
 if(!original_records||!catalog->strings||!catalog->details||!catalog->records)return ENODATA;
 keys=malloc(original_records*sizeof *keys);relations=auxiliary?malloc(auxiliary*sizeof *relations):NULL;
 if(!keys||(auxiliary&&!relations)){error=ENOMEM;goto done;}
 for(size_t i=0;i<original_records;i++)keys[i]=(struct source_key){catalog->details[i].mode,catalog->records[i].equipment_id};
 if(auxiliary)memcpy(relations,catalog->auxiliary[1],auxiliary*sizeof *relations);
 for(unsigned i=0;i<30;i++){
  struct ssx3_bolt_equipment *equipment=&characters->profiles[i/10][i%10].equipment;
  if(!equipment->admitted||equipment->count>0x20d||!equipment->reverse){error=EINVAL;goto done;}
  before[i].count=equipment->count;before[i].reverse_count=equipment->reverse_count;
  /* entries is a fixed 0x20d array; successful 59700/open initializes
   * every identifier slot. Only the first count flag words participate. */
  for(size_t j=0;j<0x20d;j++)before[i].ids[j]=equipment->entries[j].identifier;
  for(size_t j=0;j<equipment->count;j++)before[i].flags[j]=equipment->entries[j].attributes;
  before[i].reverse=malloc(equipment->reverse_count*sizeof *equipment->reverse);
  if(equipment->reverse_count&&!before[i].reverse){error=ENOMEM;goto done;}
  if(equipment->reverse_count)memcpy(before[i].reverse,equipment->reverse,equipment->reverse_count*sizeof *equipment->reverse);
 }
 if(loader){int ready=0;error=ssx3_gameplay_loader_step(loader,&ready);
  if(error)goto done;if(ready||loader->prefix.stage!=10){error=EIO;goto done;}
 }else if(!ssx3_game_services_prepare_game_equipment(services,&native)){error=native?native:EIO;goto done;}
 if(!catalog->loaded||!catalog->record_count||catalog->record_count>original_records||
    catalog->auxiliary_count[1]!=auxiliary||catalog->auxiliary_count[0]||catalog->auxiliary_count[2]){error=EIO;goto done;}
 for(unsigned i=0;i<30;i++){
  struct ssx3_bolt_equipment *equipment=&characters->profiles[i/10][i%10].equipment;
  if(!equipment->admitted||equipment->catalog!=catalog||equipment->count!=before[i].count||
     equipment->reverse_count!=before[i].reverse_count||
     memcmp(equipment->reverse,before[i].reverse,equipment->reverse_count*sizeof *equipment->reverse)){error=EIO;goto done;}
  for(size_t j=0;j<0x20d;j++)if(equipment->entries[j].identifier!=before[i].ids[j]){error=EIO;goto done;}
  for(size_t j=0;j<equipment->count;j++){
   uint16_t now=equipment->entries[j].attributes,old=before[i].flags[j];
   if(((now^old)&~0x10u)||((old&4u)&&!(now&0x10u))){error=EIO;goto done;}
  }
  if(equipment->reverse_count<=4||equipment->reverse[4]<0||
     !(equipment->entries[equipment->reverse[4]].attributes&0x10u)){error=EIO;goto done;}
  struct ssx3_bolt_span relations=catalog->auxiliary_modes[1][i%10];
  for(size_t j=0;j<relations.count;j++){
   const struct ssx3_bolt_auxiliary *r=&catalog->auxiliary[1][relations.first+j];
   if(r->identifier<0)continue;
   if(r->relation<0||(size_t)r->relation>=equipment->reverse_count||
      (size_t)r->identifier>=equipment->reverse_count){error=EIO;goto done;}
   int from=equipment->reverse[r->relation],to=equipment->reverse[r->identifier];
   if(from<0||to<0||(size_t)from>=equipment->count||(size_t)to>=equipment->count){error=EIO;goto done;}
   if((before[i].flags[from]&4u)&&!(equipment->entries[to].attributes&0x10u)){error=EIO;goto done;}
  }
 }
 if(auxiliary&&memcmp(relations,catalog->auxiliary[1],auxiliary*sizeof *relations)){error=EIO;goto done;}
 size_t cursor=0;
 for(size_t i=0;i<catalog->record_count;i++){
  const struct ssx3_bolt_detail *d=&catalog->details[i];
  while(cursor<original_records&&(keys[cursor].mode!=d->mode||keys[cursor].id!=catalog->records[i].equipment_id))++cursor;
  if(cursor==original_records||d->names[7]||(d->flags&0x80u)){error=EIO;goto done;}
  ++cursor;
 }
 fprintf(stderr,"EQUIPMENT_PREPARE_PASS profiles=30 source_ids=retained records=%zu/%zu auxiliary=%zu\n",
  catalog->record_count,original_records,auxiliary);
done:
 for(unsigned i=0;i<30;i++)free(before[i].reverse);free(keys);free(relations);return error;
}
