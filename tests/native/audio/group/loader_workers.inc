/* Exercise the live selected BIG before any extracted resource provider. */
static int player_cc370_close(struct player_speech_fixture *f)
{
 double deadline=active_draw_time()+90.0;
 while(f->loader.prefix.game){
  int e=ssx3_gameplay_loader_close(&f->loader);
  if(!f->loader.prefix.game)return e;
  if(e!=EAGAIN&&e!=EBUSY)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  e=active_draw_pump(f);if(e)return e;
 }
 return 0;
}
/* Replace the existing LoadingScreen effect using real file and archive
 * owners from the actual execution task, then retire and restore it. */
struct sound_worker_probe {
 struct ssx3_native_execution_task task;
 struct ssx3_native_sound_context *sound;
 struct ssx3_script_sound_resources resources;
 struct ssx3_native_owned_archive *archive;
 struct ssx3_ui_file file;
 int priority,error,id;
};
static void sound_worker_run(struct ssx3_native_execution_task *task)
{
 struct sound_worker_probe *w=(void *)((char *)task - offsetof(struct sound_worker_probe,task));
 const char *path="data/audio/audio.big|data\\audio\\LoadingScreen.bnk";
 if(!ssx3_ui_lui_file_load(&w->file,w->sound->files,path,w->priority)){
  w->error=w->file.result.native_error?w->file.result.native_error:EIO;goto done;
 }
 w->error=ssx3_native_owned_archive_open(&w->archive,&w->file.bytes,w->file.size);
 if(!ssx3_ui_file_close(&w->file,w->sound->files,w->priority)&&!w->error)
  w->error=w->file.result.native_error?w->file.result.native_error:EIO;
 if(w->error)goto done;
 const struct ssx3_native_archive_node *node=ssx3_native_owned_archive_root(w->archive);
 if(!node||node->collection){w->error=EINVAL;goto done;}
 int native=0;
 if(!ssx3_script_sound_resources_publish(&w->resources,0x21330,w->archive,node,&w->id,&native))
  w->error=native?native:EIO;
done:
 task->native_error=w->error;
}
static int player_sound_worker_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_execution_manager *m=f->game.process->frontend->game_loop->execution;
 struct ssx3_script_sound_effects *effects=&f->sound->inherited.effects;
 if(!m||ssx3_native_execution_manager_pending(m)||effects->count<=13)return EBUSY;
 struct ssx3_script_sound_effect *effect=&effects->states[13];
 if(!effect->file||!effect->file_name||!strstr(effect->file_name,"LoadingScreen.bnk")||effect->state!=1)return ENODATA;
 struct sound_worker_probe w={.task={.run=sound_worker_run},.sound=f->sound,.priority=*f->live_priority,.id=-1};
 int native=0,error=0,submitted=0;
 if(!ssx3_script_sound_resources_open(&w.resources,f->sound->process,13,1,&native))return native?native:EIO;
 if(!ssx3_native_execution_manager_submit(m,&w.task,&native)){error=native?native:EIO;goto done;}
 submitted=1;double deadline=active_draw_time()+180.0;
 while(ssx3_native_execution_manager_pending(m)){
  if(!ssx3_native_execution_manager_service_callback(m,&native)&&!error)error=native?native:EIO;
  int e=active_draw_pump(f);if(e&&!error)error=e;
  if(active_draw_time()>deadline){fprintf(stderr,"Sound worker retained after timeout\n");_Exit(1);}
 }
 if(!error)error=w.error;
 if(!error&&(w.id!=13||!w.resources.entries[0].ready||effect->file||effect->source_archive!=w.archive||effect->state!=1))error=EIO;
done:
 if(w.file.file||w.file.bytes){if(!ssx3_ui_file_close(&w.file,f->sound->files,w.priority)&&!error)error=EIO;}
 if(w.resources.sound&&!ssx3_script_sound_resources_close(&w.resources,&native)){
  fprintf(stderr,"Sound worker resource retained after close failure %d\n",native);_Exit(1);}
 ssx3_native_owned_archive_release(&w.archive);
 if(submitted&&!effect->file&&!effect->source_archive){int loaded=0;
  if(!ssx3_script_sound_effects_attach_file(effects,13,"data/audio/audio.big|data\\audio\\LoadingScreen.bnk",f->sound->files,w.priority,&loaded,&native)&&!error)error=native?native:EIO;
  if(!loaded&&!error)error=ENODATA;
 }
 if(!error)fprintf(stderr,"SOUND_EXECUTION_WORKER_REPLACEMENT_PASS file_archive_actor_retire_restore\n");
 return error;
}
/* A submitted execution task drives the real prefix. Source keeps pumping its
 * callbacks while the task owns all constructor state and file waits. */
struct prefix_worker_probe {
 struct ssx3_native_execution_task task;
 struct ssx3_gameplay_cc990_prefix *prefix;
 atomic_int checkpoint,cancel;
 int stop_at_checkpoint,ready;
};
static int prefix_stream_pending(struct ssx3_grid_world *grid)
{
 if(!grid->stream||!grid->stream_request)return 0;
 int e=pthread_mutex_lock(&grid->stream->lock);if(e)return 0;
 int pending=!grid->stream_request->completed;
 pthread_mutex_unlock(&grid->stream->lock);return pending;
}
static void prefix_worker_run(struct ssx3_native_execution_task *base)
{
 struct prefix_worker_probe *w=(void *)((char *)base - offsetof(struct prefix_worker_probe,task));
 while(!w->ready){
  if(atomic_load_explicit(&w->cancel,memory_order_acquire))return;
  int error=ssx3_gameplay_cc990_prefix_step(w->prefix,&w->ready);
  if(error){base->native_error=error;return;}
  if((w->stop_at_checkpoint==1&&w->prefix->stage>=10)||
     (w->stop_at_checkpoint==2&&w->prefix->course.game&&w->prefix->game->world&&
      prefix_stream_pending(&w->prefix->game->world->parent.grid.world))){
   atomic_store_explicit(&w->checkpoint,1,memory_order_release);
   while(!atomic_load_explicit(&w->cancel,memory_order_acquire)){
    struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
   }
   return;
  }
  if(!w->ready){struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);}
 }
}
static int prefix_worker_retire(struct player_speech_fixture *f)
{
 double deadline=active_draw_time()+90.0;
 while(f->loader.prefix.game){
  int error=ssx3_gameplay_cc990_prefix_close(&f->loader.prefix);
  if(!f->loader.prefix.game)return error;
  if(error!=EAGAIN&&error!=EBUSY)return error;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  error=active_draw_pump(f);if(error)return error;
 }
 return 0;
}
static int player_prefix_worker_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_game_process_context *p=f->game.process;
 struct ssx3_native_execution_manager *manager=p->frontend->game_loop->execution;
 if(!manager){fprintf(stderr,"CC990_WORKER_FAIL phase=manager-missing error=%d\n",EBUSY);return EBUSY;}
 if(ssx3_native_execution_manager_pending(manager)){fprintf(stderr,"CC990_WORKER_FAIL phase=manager-pending error=%d manager=%d\n",EBUSY,ssx3_native_execution_manager_status(manager));return EBUSY;}
 const uint32_t counts[3]={0,2,53},sizes[3]={0x4000,0x8000,0x20000};
 for(unsigned pass=0;pass<3;pass++){
  int error=ssx3_gameplay_cc990_prefix_begin(&f->loader.prefix,&f->game,&f->world,&f->settings,
   f->sound->process,f->script_owner,counts,sizes);
  if(error){fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=begin error=%d manager=%d\n",pass,error,ssx3_native_execution_manager_status(manager));return error;}
  struct prefix_worker_probe worker={.task={.run=prefix_worker_run},.prefix=&f->loader.prefix,.stop_at_checkpoint=pass<2?(int)pass+1:0};
  atomic_init(&worker.checkpoint,0);atomic_init(&worker.cancel,0);
  error=ssx3_gameplay_cc990_prefix_bind_worker(&f->loader.prefix,&worker.task);
  if(error){fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=bind error=%d stage=%u module=%u manager=%d\n",pass,error,f->loader.prefix.stage,f->script_owner->module_stage,ssx3_native_execution_manager_status(manager));int close=prefix_worker_retire(f);if(f->loader.prefix.game){fprintf(stderr,"CC990 prefix retained after close failure %d\n",close);_Exit(1);}return error;}
  int native=0;if(!ssx3_native_execution_manager_submit(manager,&worker.task,&native)){
   error=native?native:EIO;fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=submit error=%d stage=%u module=%u manager=%d\n",pass,error,f->loader.prefix.stage,f->script_owner->module_stage,ssx3_native_execution_manager_status(manager));int close=prefix_worker_retire(f);
   if(f->loader.prefix.game){fprintf(stderr,"CC990 prefix retained after close failure %d\n",close);_Exit(1);}return error;
  }
  double deadline=active_draw_time()+180.0;int requested=0;const char *failure_phase=NULL;
  while(ssx3_native_execution_manager_pending(manager)){
   if(pass<2&&!requested&&atomic_load_explicit(&worker.checkpoint,memory_order_acquire)){
    if(ssx3_gameplay_cc990_prefix_close(&f->loader.prefix)!=EBUSY){error=EIO;failure_phase="active-close";}
    atomic_store_explicit(&worker.cancel,1,memory_order_release);requested=1;
   }
   if(!ssx3_native_execution_manager_service_callback(manager,&native)&&!error){error=native?native:EIO;failure_phase="source-callback";}
   int pump_error=active_draw_pump(f);if(!error&&pump_error){error=pump_error;failure_phase="source-pump";}
   if(error)atomic_store_explicit(&worker.cancel,1,memory_order_release);
   if(active_draw_time()>deadline){atomic_store(&worker.cancel,1);if(!error){error=ETIMEDOUT;failure_phase="timeout";}}
   /* A live task retains this stack. Do not release it on a failed join. */
   if(error&&active_draw_time()>deadline+10.0){fprintf(stderr,"CC990 worker retained after failure %d\n",error);_Exit(1);}
  }
  if(!error&&worker.task.native_error){error=worker.task.native_error;failure_phase="task";}
  if(!error&&((pass<2&&(!requested||worker.ready))||(pass==2&&!worker.ready)))error=EIO;
  if(!error&&pass<2&&ssx3_gameplay_cc990_prefix_join_worker(&f->loader.prefix)!=EBUSY)error=EIO;
  if(!error&&pass==2)error=ssx3_gameplay_cc990_prefix_join_worker(&f->loader.prefix);
  if(error)fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=%s error=%d stage=%u course=%u module=%u task=%d manager=%d checkpoint=%d ready=%d\n",
   pass,failure_phase?failure_phase:"join-or-check",error,f->loader.prefix.stage,f->loader.prefix.course.stage,
   f->script_owner->module_stage,worker.task.native_error,ssx3_native_execution_manager_status(manager),
   atomic_load_explicit(&worker.checkpoint,memory_order_acquire),worker.ready);
  int close=prefix_worker_retire(f);
  if(f->loader.prefix.game){fprintf(stderr,"CC990 prefix retained after close failure %d\n",close);_Exit(1);}
  if(!error&&close){error=close;fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=prefix-retire error=%d manager=%d\n",pass,error,ssx3_native_execution_manager_status(manager));}
  if(error)return error;
  error=ssx3_native_gameplay_owner_close(&f->game);if(error){fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=owner-close error=%d\n",pass,error);return error;}
  error=ssx3_native_gameplay_owner_construct(&f->game);if(error){fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=owner-construct error=%d\n",pass,error);return error;}
  error=ssx3_native_gameplay_owner_publish(&f->game,p);if(error){fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=owner-publish error=%d\n",pass,error);return error;}
 }
 fprintf(stderr,"CC990_EXECUTION_WORKER_PREFIX_PASS real_resources early_and_stream_cancel join close fresh_lifetimes through_CC370\n");return 0;
}
