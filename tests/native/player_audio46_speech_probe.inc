#include "player_audio46_context_probe.inc"
#include "player_audio46_music_probe.inc"
#include "player_audio46_career_probe.inc"
#include "player_audio46_producer107_probe.inc"
static int audio46_speech_program(struct player_speech_fixture *f,struct ssx3_player_human *human,
 struct ssx3_command_banks *banks,unsigned id,int course_index)
{
 struct ssx3_native_script_runtime *r=f->script_owner;
 struct ssx3_native_script_archive_slot *slot=NULL;
 struct ssx3_native_file_result result={0};
 struct ssx3_renderer *renderer=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_game_view *view=f->game.views->owned_views[0];
 struct ssx3_native_sound_context *sound=f->sound;
 struct ssx3_native_sound_process *audio=sound->process;
 const char *lifetime_context=getenv("SSX3_NATIVE_TEST_AUDIO46_CONTEXT");
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&(!lifetime_context||strcmp(lifetime_context,"1")||!audio46_first_lifetime_closed||atomic_load(&audio->device.tick.error)))return ENODATA;
 if(id!=29)return EINVAL;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int native=0,error=0,course_changed=0,pushed=0,script_course_owned=0,phase_owned=0,viewport_owned=0;
 int32_t saved=f->game.process->game_mode.selection.course,saved_load_course=f->load_mode.course;
 struct ssx3_player_script *player_script=NULL;
 struct ssx3_native_file_channel *player_files=NULL;const struct ssx3_player_reset_services *player_reset=NULL;
 const int32_t roles[3]={0,-1,-1};
 struct ssx3_player *player=human?&human->player:NULL;
 const char *producer107_scope=getenv("SSX3_NATIVE_TEST_AUDIO46_PRODUCER107");
 if(producer107_scope&&!strcmp(producer107_scope,"only")){
  for(unsigned cycle=0;cycle<2;cycle++){
   f->stage="audio46 real 113810 Player producer";
   error=audio46_producer107_probe(f,player,banks,cycle+1);if(error)return error;
  }
  return 0;
 }
 const char *music_scope=getenv("SSX3_NATIVE_TEST_AUDIO46_MUSIC_LOOP");
 if(music_scope&&!strcmp(music_scope,"only")){
  if(getenv("SSX3_NATIVE_TEST_AUDIO46_GATES")){f->stage="audio46 constructed positive delay";error=audio46_positive_delay_probe(f);if(error)return error;}
  f->stage="audio46 isolated Deep music loop";error=audio46_music_loop_probe(f,player);
  if(!error)fprintf(stderr,"AUDIO46_MUSIC_ONLY_PASS real_loaded_Human_Sound_music_and_parent_scope\n");
  return error;
 }
 const char *career_scope=getenv("SSX3_NATIVE_TEST_AUDIO46_CAREER");
 if(career_scope&&!strcmp(career_scope,"only")){
  for(unsigned cycle=0;cycle<2;cycle++){
   f->stage="audio46 isolated career speech";error=audio46_career_speech_probe(f,banks);if(error)return error;
   fprintf(stderr,"AUDIO46_20C0_CYCLE cycle=%u real_mapping_voice_retirement_reuse=1\n",cycle);
  }
  return 0;
 }
 struct ssx3_native_script_handler *rider=human?ssx3_player_human_script_handler(human):NULL;
 struct ssx3_menu_mesh_scene *scene=player?ssx3_menu_scene_lifetime_scene(player->scene_lifetime):NULL;
 int32_t board=player?player->load_prefix.binding.board_root:-1;
 if(!r->archives||!r->course.channels_constructed||!r->course.animations||!r->course.sounds||
    id>=r->index.count||f->transition_context)return EBUSY;
 if(r->course.frame_error)return r->course.frame_error;
 if(f->game.players->course_reset_stage||f->game.players->transition_reset_stage||
    f->game.players->phase_construct.kind||f->game.players->phase_rebuild_stage||f->game.players->phase_append_stage)return EBUSY;
 for(unsigned i=0;i<16;i++)if(r->contexts[i].active||r->contexts[i].cleanup_pending)return EBUSY;
 for(unsigned i=0;i<4;i++){const struct ssx3_script_channel *ch=&r->course.channels[i];
  if(ch->state||ch->playing||ch->queue_full||ch->queue_read!=ch->queue_write)return EBUSY;}
 if(!f->game.transition[0]||!f->game.effect_settings||!f->game.player_world)return ENODATA;
 if(!player||!rider||player->load_state!=7||f->game.players->human_count<1||
    f->game.players->humans[0]!=player||!scene||!scene->bone_transforms||board<0||(size_t)board>=scene->pose_count)return ENODATA;
 error=ssx3_game_services_player_state_borrow_marshaled(f->inputs.services,&characters,&data);if(error)goto done;
 error=ssx3_player_script_owned(player,&player_script);if(error||!player_script||player_script->lifecycle||player_script->motion){if(!error)error=EBUSY;goto done;}
 error=ssx3_player_human_load_inputs_borrow(human,&player_files,&player_reset);if(error)goto done;
 if(player_files!=f->sound->files||!player_reset||player_reset->mode!=&f->load_mode||
    player_reset->track!=&f->game.process->ai_paths.data||player_reset->world!=f->game.player_world||
    !player_reset->animations||!player_reset->catalog||!player_reset->effects||!player_reset->settings){error=ENODATA;goto done;}
 f->stage="audio46 real Sound admission";error=ssx3_sound_source_context_enter(f->sound);if(error)goto done;
 error=ssx3_native_audio_actor_unlock(f->sound->inherited.clock.actor);if(error)goto done;
 struct ssx3_script_selection_services services={.players=f->game.players,.characters=characters,
  .service_data=data,.render=f->world.render,.sound=f->sound};
 if(!ssx3_game_services_mode_course(f->sound->process->services,course_index,&native)){error=native?native:EIO;goto done;}course_changed=1;f->load_mode.course=f->game.process->game_mode.selection.course;
 if(!f->game.viewport_effect){
  f->stage="audio46 actual viewport effect";error=ssx3_native_gameplay_open_viewport_effect(&f->game,renderer);
  if(f->game.viewport_effect)viewport_owned=1;if(error)goto done;
 }
 if(course_index<0||course_index>=22){error=ERANGE;goto done;}
 const char *section=f->game.process->game_mode.map_catalog.course_section[course_index];
 if(!section){error=ENODATA;goto done;}
 if(!f->game.course_phase.script){
  if(r->course.entry_stage||f->game.process->script_runtime!=r){error=EBUSY;goto done;}
  f->stage="audio46 acquire actual course-phase Script loan";
  error=ssx3_gameplay_course_phase_acquire(&f->game,&f->game.course_phase);
  phase_owned=f->game.course_phase.script!=NULL;if(error)goto done;
 }else if(f->game.course_phase.script!=r||!r->phase_borrowers){error=EBUSY;goto done;}
 if(!r->course.entry_stage){
  f->stage="audio46 real Script course entry";
  if(!ssx3_script_course_entry(r,section,&result,&native)){script_course_owned=r->course.entry_stage!=0;error=native?native:EIO;goto done;}
  script_course_owned=1;
 }else if(r->course.entry_stage!=4||strcmp(r->course.section,section)){error=EBUSY;goto done;}
 f->stage="audio46 real Script course readiness";
 {double deadline=active_draw_time()+30.0;int ready=0;
  while(!ready){
   if(!ssx3_script_course_ready(r,&ready,&result,&native)){error=native?native:EIO;goto done;}
   if(!ready){error=active_draw_pump(f);if(error)goto done;
    if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
    struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL)){error=errno;goto done;}}
  }
 }
 if(atomic_load(&r->execution_phase)!=2){error=EBUSY;goto done;}
 for(unsigned cycle=0;cycle<2;cycle++){
  f->stage="audio46 Script context prepare";
  int borrowed=r->index.slots[id].object!=NULL;
  if(!ssx3_native_script_prepare(r,f->game.players,id,roles,&f->transition_context,&native)){error=native?native:EIO;goto done;}
  if(!borrowed){
   for(unsigned i=2;i<10;i++)if(r->archives->slots[i].number==(int32_t)id){slot=&r->archives->slots[i];break;}
   if(!slot){error=ENODATA;goto done;}
  }
  double deadline=active_draw_time()+30.0;
  while(f->transition_context->source_state==1){
   int ready=0;
   f->stage="audio46 numbered archive readiness";
   if(!ssx3_script_course_ready(r,&ready,&result,&native)){error=native?native:EIO;goto done;}
   f->stage="audio46 Script context poll";
   if(!ssx3_native_script_context_poll(r,f->transition_context,&native)){error=native?native:EIO;goto done;}
   if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
   if(f->transition_context->source_state==1){error=active_draw_pump(f);if(error)goto done;struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL)){error=errno;goto done;}}
  }
  struct ssx3_native_script_task *task=f->transition_context->task;
  if(!task||task->scope_count!=6||!task->scopes[0].current_command||
     task->scopes[0].current_command->observer_key!=1||!task->scopes[1].current_command||
     task->scopes[1].current_command->observer_key!=4||!task->scopes[5].current_command||
     task->scopes[5].current_command->observer_key!=7||!task->program_owner){error=ENODATA;goto done;}
  int32_t key=task->program_owner->asset.source_key;int animation=0;
  error=ssx3_animation_registry_enter(r->course.animations->registry);if(error)goto done;
  for(size_t i=0;i<r->course.animations->count;i++)if(r->course.animations->entries[i].source_key==key&&r->course.animations->entries[i].bank)animation=1;
  error=ssx3_animation_registry_leave(r->course.animations->registry);if(error)goto done;
  if(!animation){error=ENODATA;goto done;}
  {uint32_t masks[21];if(!ssx3_native_script_selection_masks(&services,f->transition_context->descriptor,masks,&native)){error=native?native:EIO;goto done;}}
  if(!ssx3_native_script_start_loaded(r,f->transition_context,0,0,0,&native)){error=native?native:EIO;goto done;}
  unsigned target_before=human->player.camera_borrowers,frames=0,speech_frames=0,mapping_seen=0,queued_seen=0,mesh_seen=0;
  uint32_t tick=atomic_load(&audio->callbacks->elapsed_ticks);
  int selected=0,playing=0,finished=0,voice_slot=-1,cue_done=0;int32_t voice_handle=-1,old_handles[64];uint8_t old_modes[64];
  for(unsigned i=0;i<64;i++){old_handles[i]=sound->inherited.monitors[i].handle;old_modes[i]=sound->inherited.monitors[i].mode;}
  deadline=active_draw_time()+30.0;
  while(f->transition_context->started||!finished){
   f->stage="audio46 authentic DJ7 selection and playback";
   if((audio->speech_schedule.previous_event[0]&0xffffu)==0x20c7u)selected=1;
   if(voice_slot>=0){struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[voice_slot];
    if(playing&&(m->mode!=3||m->handle!=voice_handle))finished=1;}
   for(unsigned i=0;i<64;i++){
    struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[i];
    if(!selected||m->mode!=3||!m->stream||m->attachment||m->subject.kind!=SSX3_SOUND_SUBJECT_CATEGORY||
       m->subject.value.category!=11||(m->mode==old_modes[i]&&m->handle==old_handles[i]))continue;
    struct ssx3_audio_track_query_result status={0};error=ssx3_sound_stream_track_query(m->stream,m->handle,&status);if(error)goto done;
    if(voice_slot<0){voice_slot=(int)i;voice_handle=m->handle;}
    if((int)i!=voice_slot||m->handle!=voice_handle)continue;
    if(status.state==2&&status.elapsed_ms>0)playing=1;
    if(status.state==3&&playing)finished=1;
   }
   const char *context_option=getenv("SSX3_NATIVE_TEST_AUDIO46_CONTEXT");
   if(context_option&&!strcmp(context_option,"1")&&playing&&!finished&&f->transition_context->started&&!cue_done){
    f->stage="audio46 FF810 during live authored speech";
    error=player_audio46_speech_cue(f,player,cycle+1,voice_slot,voice_handle);if(error)goto done;cue_done=1;
   }
   if(!f->transition_context->started&&selected&&playing&&finished&&speech_frames)break;
   error=active_draw_pump(f);if(error)goto done;
   error=atomic_load(&audio->device.tick.error);if(error)goto done;
   if(active_draw_time()>deadline){
    fprintf(stderr,"AUDIO46_20C7_STOP selected=%d playing=%d finished=%d mapping=%u queued=%u frames=%u speech_frames=%u slot=%d handle=%d previous=0x%08x\n",
     selected,playing,finished,mapping_seen,queued_seen,frames,speech_frames,voice_slot,voice_handle,audio->speech_schedule.previous_event[0]);error=ETIMEDOUT;goto done;}
   uint32_t now=atomic_load(&audio->callbacks->elapsed_ticks);if(now==tick)continue;tick=now;
   if(f->transition_context->started){
    error=ssx3_script_course_frame(r,&services);if(error)goto done;++frames;
    error=ssx3_native_gameplay_viewport_frame(&f->game);if(error)goto done;
    if(f->game.transition[0]){error=ssx3_transition_manager_update_plain(f->game.transition[0],f->game.process);if(error)goto done;}
    for(unsigned i=0;i<10;i++){struct ssx3_sound_speech_mapping *m=&sound->speech.timers[i];
     if(m->active&&m->voice==0&&m->event==0x20c7&&m->category==11&&!m->entity&&!m->completion)mapping_seen=1;}
    for(unsigned i=0;i<16;i++)if(audio->speech_schedule.pending[i].active&&audio->speech_schedule.pending[i].request.event_id==UINT32_C(0x010020c7))queued_seen=1;
    if(view->script->active){error=ssx3_game_view_update(view);if(error)goto done;}
    if(view->script->active&&(frames==1||frames%120u==0)){
     if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}pushed=1;
     error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
     unsigned bank=(unsigned)(renderer->frame_number%2);size_t before=banks->bank[bank].used;
     ssx3_menu_scene_draw(human->player.scene_lifetime,renderer,banks,0,1,1);
     if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;goto done;}
     if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}pushed=0;++mesh_seen;
    }
   }
   error=ssx3_sound_inherited_update_monitors(&sound->inherited,0.02f);if(error)goto done;
   error=ssx3_sound_speech_update_initial(&sound->speech,&audio->speech_schedule,&audio->speech_banks,&ssx3_process_speech_selection_flag);if(error)goto done;
   error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)goto done;
   error=ssx3_sound_streams_update(&sound->streams);
   {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(!error)error=unlock;}
   if(error)goto done;++speech_frames;
   ssx3_native_renderer_frame(renderer,banks);if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
  }
  {const char *context_option=getenv("SSX3_NATIVE_TEST_AUDIO46_CONTEXT");
   if(context_option&&!strcmp(context_option,"1")&&!cue_done){error=ENODATA;goto done;}}
  if(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&!audio46_first_lifetime_closed){error=ENODATA;goto done;}
  if(!selected||!playing||!finished||!mapping_seen||!queued_seen||!mesh_seen||!speech_frames){error=ENODATA;goto done;}
  fprintf(stderr,"AUDIO46_20C7_CYCLE_PASS cycle=%u actual_29_DJ7_selection_voice_elapsed_completion frames=%u speech_frames=%u\n",cycle,frames,speech_frames);
  if(!ssx3_native_script_stop_loaded(r,f->transition_context,&native)){
   fprintf(stderr,"AUDIO46_20C7_RETAINED program=%u error=%d state=%u retire=%u cleanup=%u\n",id,native?native:EIO,
    f->transition_context->source_state,f->transition_context->retire_phase,f->transition_context->cleanup_pending);_Exit(1);
  }f->transition_context=NULL;
  if(human->player.camera_borrowers!=target_before||view->script->active||view->script->algorithms->count||
     r->observers.embedded->composite[0].selectors[0]!=-1||r->observers.embedded->composite[0].selectors[1]!=-1){error=EIO;goto done;}
  if(slot){if(!ssx3_native_script_archive_close(r->archives,slot,&result,&native)){
   error=native?native:EIO;if(slot->number!=-1){fprintf(stderr,"AUDIO46_20C7_ARCHIVE_RETAINED program=%u error=%d\n",id,error);_Exit(1);}
   slot=NULL;goto done;
  }slot=NULL;}
 }
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_MUSIC_LOOP")){
  f->stage="audio46 actual Deep music loop";error=audio46_music_loop_probe(f,player);if(error)goto done;
 }
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_CAREER"))for(unsigned cycle=0;cycle<2;cycle++){
  f->stage="audio46 actual career speech method";error=audio46_career_speech_probe(f,banks);if(error)goto done;
  fprintf(stderr,"AUDIO46_20C0_CYCLE cycle=%u real_mapping_voice_retirement_reuse=1\n",cycle);
 }
 fprintf(stderr,"AUDIO46_20C7_PASS program=%u actual_29_all_scopes_real_Speech_completion_view_mesh_reuse\n",id);
done:
 if(error)fprintf(stderr,"AUDIO46_20C7 error=%d program=%u stage=%s entry=%u phase=%d retiring=%u pump=%u pending=%u pending_task=%d active=%d source=%u\n",
  error,id,f->stage?f->stage:"unknown",r->course.entry_stage,atomic_load(&r->execution_phase),r->course.retiring,r->course.pump_active,
  r->archives->pending,r->pending_task!=NULL,f->transition_context!=NULL,f->transition_context?f->transition_context->source_state:0u);
 if(error&&f->transition_context&&f->transition_context->task){
  struct ssx3_native_script_task *t=f->transition_context->task;
  fprintf(stderr,"AUDIO46_20C7_TASK frame_error=%d scheduled_state=%u scheduled_error=%d time=%g phase_loans=%u scope_count=%hhu\n",
   r->course.frame_error,t->scheduled_state,t->scheduled_error,(double)t->scheduled_time,r->phase_borrowers,t->scope_count);
  for(size_t i=0;i<t->scope_count;i++){
   struct ssx3_native_script_task_scope *s=&t->scopes[i];
   fprintf(stderr,"AUDIO46_20C7_SCOPE index=%zu key=%d ready=%u error=%d observer=%d\n",i,
    s->current_command?(int)s->current_command->observer_key:-1,s->ready,s->values.native_error,s->values.observer!=NULL);
  }
 }
 if(pushed&&!ssx3_renderer_view_stack_pop(renderer,&render->view)&&!error)error=EIO;
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(r,f->transition_context,&e))f->transition_context=NULL;
  else {fprintf(stderr,"AUDIO46_20C7_RETAINED program=%u error=%d first=%d state=%u retire=%u cleanup=%u\n",id,e?e:EIO,error,
   f->transition_context->source_state,f->transition_context->retire_phase,f->transition_context->cleanup_pending);_Exit(1);}}
 if(slot){int e=0;if(!ssx3_native_script_archive_close(r->archives,slot,&result,&e)){
  if(slot->number!=-1){fprintf(stderr,"AUDIO46_20C7_ARCHIVE_RETAINED program=%u error=%d first=%d\n",id,e?e:EIO,error);_Exit(1);}
  if(!error)error=e?e:EIO;}}
 if(phase_owned){int e=ssx3_gameplay_course_phase_leave(&f->game,&f->game.course_phase);
  if(f->game.course_phase.script){fprintf(stderr,"AUDIO46_20C7_PHASE_RETAINED program=%u error=%d first=%d\n",id,e?e:EBUSY,error);_Exit(1);}
  script_course_owned=0;if(e&&!error)error=e;}
 if(script_course_owned){int e=0;if(!ssx3_script_course_close(r,&result,&e)){
  fprintf(stderr,"AUDIO46_20C7_COURSE_RETAINED program=%u error=%d first=%d stage=%u\n",id,e?e:EIO,error,r->course.entry_stage);_Exit(1);}}
 if(viewport_owned){int e=ssx3_native_gameplay_close_viewport_effect(&f->game);
  if(f->game.viewport_effect){fprintf(stderr,"AUDIO46_20C7_VIEWPORT_RETAINED program=%u error=%d first=%d\n",id,e?e:EBUSY,error);_Exit(1);}
  if(e&&!error)error=e;}
 if(course_changed){int e=0;if(!ssx3_game_services_mode_course(f->sound->process->services,saved,&e)){if(!error)error=e?e:EIO;}else f->load_mode.course=saved_load_course;}
 return error;
}
