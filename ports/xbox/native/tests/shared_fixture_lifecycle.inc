static int shared_fixture_error(struct shared_fixture *s,int e)
{
 if(e&&e!=EBUSY&&!s->first_error){s->first_error=e;s->first_stage=s->stage;}
 if(e==EBUSY&&(s->pending_stage!=s->stage||s->pending_error!=e)){
  fprintf(stderr,"FIXTURE_LIFECYCLE_PENDING stage=%s error=%d first=%d\n",s->stage?s->stage:"?",e,s->first_error);
  s->pending_stage=s->stage;s->pending_error=e;
 }
 if(!e){s->pending_stage=NULL;s->pending_error=0;}
 if(e&&e!=EBUSY&&!s->reported){fprintf(stderr,"FIXTURE_LIFECYCLE_STOP stage=%s error=%d first=%d\n",s->stage?s->stage:"?",e,s->first_error);s->reported=1;}
 return e;
}
static void shared_fixture_fail(struct shared_fixture *s,int e)
{
 if(!e)return;
 if(!s->first_error){s->first_error=e;s->first_stage=s->stage;}
 if(!s->reported){fprintf(stderr,"FIXTURE_LIFECYCLE_STOP stage=%s error=%d first=%d\n",s->stage?s->stage:"?",e,s->first_error);s->reported=1;}
}
static int shared_fixture_map_open(struct shared_fixture *s)
{
 struct ssx3_wscript_process *p=&s->f->world_scripts;
 if(p->map_process)return p->map_process==&s->f->world.maps?0:EBUSY;
 int e=ssx3_wscript_bind_map(p,&s->f->world.maps);if(!e)s->map_owned=1;return e;
}
static int shared_fixture_map_close(struct shared_fixture *s)
{
 if(!s->map_owned)return 0;
 int e=ssx3_wscript_unbind_map(&s->f->world_scripts);if(!e)s->map_owned=0;return e;
}
static int shared_fixture_pump(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 ssx3_native_renderer_frame(f->reset.renderer,banks);
 if(ssx3_renderer_has_error(f->reset.renderer))return EIO;
 int e=active_draw_pump(f);
 if(e)return e;
 uint32_t elapsed=atomic_load_explicit(&f->game.process->callbacks->elapsed_ticks,memory_order_relaxed);
 int32_t clock;memcpy(&clock,&elapsed,4);
 e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),clock);
 return e;
}

static int shared_fixture_pump_requests(struct player_speech_fixture *f,struct ssx3_command_banks *banks,double deadline)
{
 int e=ssx3_course_requests_tick(&f->game.course->requests);
 if(!e)e=shared_fixture_pump(f,banks);
 if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;
 return e;
}

static int shared_fixture_wait_ready(struct player_speech_fixture *f,struct ssx3_command_banks *banks,unsigned course,double deadline)
{
 int ready=0,e=0;
 while(!e&&!ready){
  e=ssx3_course_requests_ready(&f->game.course->requests,course,&ready);
  if(e==EBUSY){struct ssx3_course_requests *r=&f->game.course->requests;
   if(r->select_phase||!(r->active_pass||r->completion_stage||r->release_pending))return e;
   e=shared_fixture_pump_requests(f,banks,deadline);continue;}
  if(!e&&!ready)e=shared_fixture_pump_requests(f,banks,deadline);
 }
 return e;
}

static int shared_fixture_select(struct player_speech_fixture *f,struct ssx3_command_banks *banks,unsigned course,int activate,double deadline)
{
 struct ssx3_course_requests *r=&f->game.course->requests;
 int e=0;
 while(r->active_pass||r->budget_pending||r->release_pending||r->completion_stage){
  e=shared_fixture_pump_requests(f,banks,deadline);if(e)return e;
 }
 e=ssx3_course_requests_select(r,course,activate,0);
 return e;
}

static int shared_fixture_wait_physical(struct player_speech_fixture *f,struct ssx3_command_banks *banks,struct ssx3_course_requests *r,double deadline)
{
 for(;;){
  int pending=0;
  for(unsigned n=0;n<50;n++)if(r->queued[n]&&(r->state[n]==6||r->state[n]==8)){
   int32_t category=r->course->section_by_name[n];if(category<0)return EINVAL;
   unsigned state=f->world.parent.grid.sections.sections[category].state;
   if(state!=5&&state!=6)pending=1;
  }
  if(!pending)return 0;
  int e=shared_fixture_pump(f,banks);if(e)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
static int shared_fixture_world_open(struct player_speech_fixture *f,struct ssx3_command_banks *banks,struct shared_fixture_loan *loan)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 struct ssx3_grid_world *w=&grid->world;
 if(!w->world||!w->capacity||!w->stream||!grid->scheduler.world||
    !f->world_provider||!f->sound||!f->sound->process||!f->sound->process->services)return ENODATA;
 int e=0;loan->prior_path=g->process->ai_paths.backing;
 if(!g->property_caches||!g->property_caches_bound||w->property_caches!=g->property_caches)return ENODATA;
 if(!w->ai_paths){e=ssx3_grid_world_bind_ai_paths(w,g->process,f->sound->process->services,&f->track_ids,g->players);if(e)return e;loan->track=1;}
 else if(w->ai_paths!=&g->process->ai_paths||w->track_manager!=g->players||w->track_identifiers!=&f->track_ids)return EBUSY;
 if(!w->sound_process){e=ssx3_grid_world_bind_sound(w,f->sound->process);if(w->sound_process==f->sound->process)loan->sound=1;if(e)return e;}
 else if(w->sound_process!=f->sound->process)return EBUSY;
 if(w->course_progress&&w->course_progress!=&g->process->course_progress)return EBUSY;
 if(!w->course_progress&&!ssx3_grid_world_bind_course_progress(w,&g->process->course_progress))return EIO;
 if(!w->script_markers){if(!ssx3_grid_world_bind_script_markers(w,&f->script_owner->markers,&f->track_ids))return EIO;loan->markers=1;}
 else if(w->script_markers!=&f->script_owner->markers||w->script_identifiers!=&f->track_ids)return EBUSY;
 if(!g->occlusion){e=ssx3_native_gameplay_open_occlusion(g);if(e)return e;loan->occlusion=1;}
 double deadline=active_draw_time()+60.0;
 for(unsigned j=0;j<2;j++){
  unsigned group=j?9:3;
  if(grid->scheduler.groups[group].state||grid->scheduler.groups[group].pinned)return EBUSY;
  e=ssx3_grid_scheduler_request(&grid->scheduler,group,1.0f,active_draw_tick());if(e)return e;
  if(j){loan->request9=1;loan->group9=1;}else{loan->request3=1;loan->group3=1;}
  e=ssx3_grid_scheduler_pin(&grid->scheduler,group,1);if(e)return e;
  if(j)loan->group9=1;else loan->group3=1;
  while(grid->scheduler.groups[group].state!=3){
   e=shared_fixture_pump(f,banks);if(e)return e;
   if(active_draw_time()>deadline)return ETIMEDOUT;
  }
 }
 return 0;
}

static void shared_fixture_world_report(struct player_speech_fixture *f,int e)
{
 struct ssx3_grid_world *w=&f->world.parent.grid.world;
 struct ssx3_grid_world_load *l=w->stream_load;
 fprintf(stderr,"SKY_ALIAS_WORLD_STOP error=%d group=%zu kind=%u selector=%08x stream=%d source=%d track=%d sound=%d property=%d record12=%d record16=%d capacity=%p audio=%p ai=%p caches=%p\n",
  e,w->stream_group,(unsigned)w->record_kind,w->record_selector,w->stream_error,w->source_error,
  l?l->track_error:0,l?l->sound_error:0,l?l->property_error:0,l?l->record12_error:0,l?l->record16_error:0,
  (void *)w->capacity,(void *)w->sound_process,(void *)w->ai_paths,(void *)w->property_caches);
}

static int shared_fixture_load_section(struct shared_fixture *s,size_t section)
{
 if(!s||!s->f||!s->setup_complete||!s->profile)return EINVAL;
 struct ssx3_native_grid_actor *grid=&s->f->world.parent.grid;
 if(section>=grid->descriptor.section_count||s->loan.section!=(int)section)return EINVAL;
 if(grid->sections.sections[section].state)return EBUSY;
 int e=ssx3_grid_sections_request(&grid->sections,section,1.0f);if(e)return e;
 double deadline=active_draw_time()+60.0;
 while(grid->sections.sections[section].state!=5&&grid->sections.sections[section].state!=6){
  e=shared_fixture_pump(s->f,s->banks);if(e){shared_fixture_world_report(s->f,e);return e;}
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 return 0;
}

static int shared_fixture_world_close(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 struct shared_fixture_loan *loan,int *actor_open)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 struct ssx3_grid_world *w=&grid->world;
 double deadline=active_draw_time()+60.0;
 int e=0;
 if(loan->sky){e=ssx3_native_gameplay_close_sky(g);if(e)return e;loan->sky=0;}
 if(g->section_release_pending){
  if(g->section_release_state)return EBUSY;
  if(g->category_retirement_category!=loan->section_cursor)return EBUSY;
  int accepted=0;e=ssx3_native_gameplay_release_section(g,(uint32_t)loan->section_cursor,&accepted);
  if(e)return e;if(!accepted||g->section_release_pending)return EBUSY;
  ++loan->section_cursor;
 }
 while(loan->section_cursor<grid->descriptor.section_count){
  size_t i=loan->section_cursor;
  while(grid->sections.sections[i].state==2){
   e=shared_fixture_pump(f,banks);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
  }
  if(grid->sections.sections[i].state==1||grid->sections.sections[i].state==5||grid->sections.sections[i].state==6){
   int accepted=0;
   while(!accepted){
    e=ssx3_native_gameplay_release_section(g,(uint32_t)i,&accepted);if(e)return e;
    if(!accepted){e=shared_fixture_pump(f,banks);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
   }
   if(g->section_release_pending)return EBUSY;
  }
  ++loan->section_cursor;
 }
 if(*actor_open){e=ssx3_native_gameplay_close_actor_registry(g);if(e)return e;*actor_open=0;}
 if(loan->group9){e=ssx3_grid_scheduler_unpin(&grid->scheduler,9,active_draw_tick());if(e)return e;loan->group9=0;}
 if(loan->group3){e=ssx3_grid_scheduler_unpin(&grid->scheduler,3,active_draw_tick());if(e)return e;loan->group3=0;}
 while(active_draw_sections_pending(grid)||(loan->request3&&grid->scheduler.groups[3].state)||(loan->request9&&grid->scheduler.groups[9].state)){
  e=shared_fixture_pump(f,banks);if(e)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 if(loan->section>=0&&(w->categories[loan->section]||w->groups[grid->descriptor.sections[loan->section].group_index].entries))return EBUSY;
 loan->request3=loan->request9=0;
 if(loan->markers){e=ssx3_grid_world_unbind_script_markers(w);if(e)return e;loan->markers=0;}
 if(loan->track){e=ssx3_grid_world_unbind_ai_paths(w);if(e)return e;loan->track=0;}
 if(loan->sound){e=ssx3_grid_world_unbind_sound(w);if(e)return e;loan->sound=0;}
 if(loan->occlusion){e=ssx3_native_gameplay_close_occlusion(g);if(e)return e;loan->occlusion=0;}
 if(g->process->ai_paths.replacing){e=ssx3_ai_paths_continue(&g->process->ai_paths);if(e)return e;}
 if(loan->prior_path&&g->process->ai_paths.backing!=loan->prior_path){e=audio46_countdown_paths(f,1);if(e)return e;}
 return 0;
}

static int shared_fixture_open(struct shared_fixture *s,struct player_speech_fixture *f,struct ssx3_command_banks *banks,int section,int world)
{
 if(!s||!f||!banks||(s->f&&s->f!=f)||s->first_error||s->body_retire||s->body_payload||s->course_owned||s->setup_complete||s->world_started||s->map_owned||s->actor_owned||s->effects_owned||s->registry_owned||s->loan.sky||s->property_owned)return EINVAL;
 memset(&s->loan,0,sizeof s->loan);s->closed=0;s->body_only=0;
 s->f=f;s->banks=banks;s->loan.section=section;s->profile=world;
 struct ssx3_native_gameplay_state *g=&f->game;int e=0;
 s->stage="parent admission";
 if(!g->constructed||g->world!=&f->world||!f->world.constructing||f->world.closing||f->world.cc370_owner||!g->process||!g->players||!g->players->focus||!f->sound||g->course)return shared_fixture_error(s,EINVAL);
 if(world){struct ssx3_native_grid_actor *grid=&f->world.parent.grid;struct ssx3_grid_world *w=&grid->world;
  if(!grid->sections.sections||!grid->descriptor.sections||!grid->scheduler.groups||!grid->scheduler.world||!w->world||!w->capacity||!w->stream||!w->categories||!w->groups||!f->world_provider||!f->sound->process||!f->sound->process->services||!f->script_owner||section<0||(size_t)section>=grid->descriptor.section_count||(size_t)section>=w->category_count)return shared_fixture_error(s,ENODATA);
  int group=grid->descriptor.sections[section].group_index;
  if(group<0||(size_t)group>=w->group_count||grid->descriptor.group_count<=9)return shared_fixture_error(s,ENODATA);
  for(size_t i=0;i<grid->descriptor.section_count;i++)if(grid->sections.sections[i].state)return shared_fixture_error(s,EBUSY);
 }
 s->stage="map loan";e=shared_fixture_map_open(s);if(e)return shared_fixture_error(s,e);
 if(!world){s->setup_complete=1;fprintf(stderr,"FIXTURE_LIFECYCLE_SETUP_PASS profile=map\n");return 0;}
 s->stage="property caches";
 if(!g->property_caches){e=ssx3_native_gameplay_open_property_caches(g,f->world.render);s->property_owned=g->property_caches!=NULL;if(e)return shared_fixture_error(s,e);}
 if(!g->property_caches_bound){e=ssx3_native_gameplay_bind_property_caches(g);if(e)return shared_fixture_error(s,e);}
 s->stage="process registry";
 if(!g->process->effect_buckets.opened){e=ssx3_native_gameplay_open_process_registry(g);s->registry_owned=g->process_registry_owned!=0;if(e)return shared_fixture_error(s,e);}
 s->stage="effect groups";
 if(!g->effect_groups){e=ssx3_native_gameplay_open_effect_groups(g);s->effects_owned=g->effect_groups!=NULL;if(e)return shared_fixture_error(s,e);}
 s->stage="Sky";
 if(!g->sky){e=ssx3_native_gameplay_open_sky(g);s->loan.sky=g->sky!=NULL;if(e)return shared_fixture_error(s,e);}
 s->stage="actor registry";
 if(!g->actor_registry){
  if(g->process->hidden_paths)return shared_fixture_error(s,EBUSY);
  e=ssx3_native_gameplay_open_actor_registry(g);s->actor_owned=g->actor_registry!=NULL;if(e)return shared_fixture_error(s,e);
  e=ssx3_native_gameplay_bind_actor_script(g,&f->world_scripts);if(e)return shared_fixture_error(s,e);
 }
 if(!g->actor_registry->script_loan||g->actor_registry->script_loan->map_process!=&f->world.maps)return shared_fixture_error(s,ENODATA);
 s->stage="World Sound retirement";
 if(f->sound->world_buffer_stage||f->sound->world_start.load_stage||f->sound->world_start.retire_stage||f->sound->world_start.error){e=player_world_sound_retire(f);if(e)return shared_fixture_error(s,e);}
 s->stage="World bindings and shared groups";s->world_started=1;
 e=shared_fixture_world_open(f,banks,&s->loan);if(e)return shared_fixture_error(s,e);
 s->setup_complete=1;fprintf(stderr,"FIXTURE_LIFECYCLE_SETUP_PASS profile=stream\n");return 0;
}
static int shared_fixture_course_open(struct shared_fixture *s)
{
 if(!s||!s->f||s->course_owned||s->f->game.course)return EBUSY;
 int e=ssx3_native_gameplay_open_course(&s->f->game);
 if(s->f->game.course)s->course_owned=1;
 return e;
}
static int shared_fixture_course_close(struct shared_fixture *s)
{
 if(!s||!s->f)return EINVAL;
 if(!s->course_owned)return 0;
 int e=ssx3_native_gameplay_close_course(&s->f->game);
 if(!e)s->course_owned=0;
 return e;
}
static int shared_fixture_admit_body(struct shared_fixture *s,struct player_speech_fixture *f,
 struct ssx3_command_banks *banks,void *payload,int (*retire)(void *))
{
 if(!s||!f||!banks||!payload||!retire||s->f||s->body_retire||s->body_payload||s->first_error)return EINVAL;
 s->f=f;s->banks=banks;s->body_only=1;s->stage="body setup";s->body_payload=payload;s->body_retire=retire;return 0;
}
static int shared_fixture_body_ready(struct shared_fixture *s)
{
 if(!s||!s->f||!s->body_only||s->closed||!s->body_retire||!s->body_payload||s->setup_complete)return EINVAL;
 s->setup_complete=1;fprintf(stderr,"FIXTURE_LIFECYCLE_SETUP_PASS profile=body\n");return 0;
}
static int shared_fixture_close(struct shared_fixture *s)
{
 if(!s)return EINVAL;if(!s->f||s->closed)return 0;
 struct player_speech_fixture *f=s->f;struct ssx3_native_gameplay_state *g=&f->game;int e;
 s->stage="body retirement";
 if(s->body_retire){e=s->body_retire(s->body_payload);
  if(e){if(s->body_only&&(e==EBUSY||e==EAGAIN))return e;return shared_fixture_error(s,e);}
  s->body_retire=NULL;s->body_payload=NULL;}
 else if(s->body_payload)return shared_fixture_error(s,EINVAL);
 if(s->body_only){s->closed=1;
  if(s->setup_complete){fprintf(stderr,"FIXTURE_LIFECYCLE_CLEANUP_PASS profile=body\n");s->setup_complete=0;}
  else fprintf(stderr,"FIXTURE_LIFECYCLE_PARTIAL_CLEANUP_PASS profile=body first=%d\n",s->first_error);
  return 0;}
 s->stage="course retirement";e=shared_fixture_course_close(s);if(e)return shared_fixture_error(s,e);
 s->stage="World retirement";
 if(s->world_started){e=shared_fixture_world_close(f,s->banks,&s->loan,&s->actor_owned);if(e)return shared_fixture_error(s,e);s->world_started=0;}
 s->stage="Sky retirement";
 if(s->loan.sky){e=ssx3_native_gameplay_close_sky(g);if(e)return shared_fixture_error(s,e);s->loan.sky=0;}
 s->stage="actor retirement";
 if(s->actor_owned){e=ssx3_native_gameplay_close_actor_registry(g);if(e)return shared_fixture_error(s,e);s->actor_owned=0;}
 s->stage="map retirement";e=shared_fixture_map_close(s);if(e)return shared_fixture_error(s,e);
 s->stage="effect retirement";
 if(s->effects_owned){e=ssx3_native_gameplay_close_effect_groups(g);if(e)return shared_fixture_error(s,e);s->effects_owned=0;}
 s->stage="process registry retirement";
 if(s->registry_owned){e=ssx3_native_gameplay_close_process_registry(g);if(e)return shared_fixture_error(s,e);s->registry_owned=0;}
 s->closed=1;
 if(s->setup_complete&&!s->profile){fprintf(stderr,"FIXTURE_LIFECYCLE_CLEANUP_PASS profile=map\n");s->setup_complete=0;}
 return 0;
}
static int shared_fixture_qualification_unbind(struct shared_fixture *s)
{
 if(!s->qualification_map_owned)return 0;
 if(!s->f||!s->closed||s->map_owned)return EBUSY;
 int e=ssx3_wscript_unbind_map(&s->f->world_scripts);
 if(!e)s->qualification_map_owned=0;
 return e;
}
static int shared_fixture_qualify_map(struct shared_fixture *s,struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_wscript_process *p=&f->world_scripts;
 struct ssx3_game_world_map_process *map=&f->world.maps;
 unsigned before=map->script_borrowers;int e=shared_fixture_close(s);
 if(e)return e;
 if(s->f||s->closed||p->map_process)return EINVAL;
 fprintf(stderr,"FIXTURE_LIFECYCLE_IDEMPOTENCE_PASS profile=map zero_close\n");
 e=ssx3_wscript_bind_map(p,map);if(e)return e;
 s->f=f;s->qualification_map_owned=1;
 unsigned borrowed=map->script_borrowers;
 if(borrowed!=before+1)e=EIO;
 if(!e)e=shared_fixture_open(s,f,banks,-1,0);
 if(!e&&(s->map_owned||p->map_process!=map||map->script_borrowers!=borrowed))e=EIO;
 if(!e)e=shared_fixture_close(s);
 if(!e&&(s->map_owned||p->map_process!=map||map->script_borrowers!=borrowed))e=EIO;
 if(!e)e=shared_fixture_close(s);
 if(!e&&(s->map_owned||p->map_process!=map||map->script_borrowers!=borrowed))e=EIO;
 if(!e)fprintf(stderr,"FIXTURE_LIFECYCLE_BORROWED_OWNER_PASS profile=map caller_binding_preserved\n");
 if(!e)fprintf(stderr,"FIXTURE_LIFECYCLE_IDEMPOTENCE_PASS profile=map borrowed_close_repeated\n");
 if(e)return e;
 e=shared_fixture_qualification_unbind(s);if(e)return e;
 if(p->map_process||map->script_borrowers!=before)return EIO;
 e=shared_fixture_open(s,f,banks,-1,0);if(e)return e;
 int acquired=0;e=ssx3_wscript_actor_acquire(p);if(!e)acquired=1;
 if(!e){int x=shared_fixture_close(s);if(x!=EBUSY)e=x?x:EIO;
  else if(!s->map_owned||p->map_process!=map||map->script_borrowers!=before+1)e=EIO;}
 if(acquired){int x=ssx3_wscript_actor_release(p);if(!e)e=x;}
 if(!e)e=shared_fixture_close(s);
 if(!e&&(s->map_owned||p->map_process||map->script_borrowers!=before))e=EIO;
 if(!e)e=shared_fixture_close(s);
 if(!e&&(s->map_owned||p->map_process||map->script_borrowers!=before))e=EIO;
 if(!e)fprintf(stderr,"FIXTURE_LIFECYCLE_IDEMPOTENCE_PASS profile=map owned_close_repeated\n");
 if(!e)fprintf(stderr,"FIXTURE_LIFECYCLE_RECOVERY_PASS profile=map real_actor_loan_retained_then_released\n");
 if(!e)e=shared_fixture_open(s,f,banks,-1,0);
 return e;
}
static int shared_fixture_finish(struct shared_fixture *s)
{
 if(!s)return EINVAL;if(!s->f)return 0;
 if(!s->closed||s->body_retire||s->body_payload||s->course_owned||s->qualification_map_owned||s->f->game.world)return EBUSY;
 s->stage="post-World property retirement";
 if(s->property_owned){int e=ssx3_native_gameplay_close_property_caches(&s->f->game);if(e)return shared_fixture_error(s,e);s->property_owned=0;}
 if(s->f->game.property_caches)return EBUSY;
 if(s->setup_complete&&s->profile)fprintf(stderr,"FIXTURE_LIFECYCLE_CLEANUP_PASS profile=stream\n");
 int e=s->first_error;memset(s,0,sizeof *s);return e;
}
