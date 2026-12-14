#include "scripts/runtime/script_archive_slots.h"
#include "gameplay/course/course_phase.h"
#include "gameplay/views/viewport_effect.h"
#include "audio/gameplay/sound_gameplay_events.h"

static int sound28_script_prepare(struct player_speech_fixture *f,int32_t target)
{
 int e=0,done=0;double deadline=active_draw_time()+10.0;
 do{
  e=ssx3_sound_gameplay_prepare_course(f->sound,target,&done);
  if(done||(e!=EBUSY&&e!=EAGAIN))break;
  e=active_draw_pump(f);if(e)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(!done);
 return e?e:done?0:EBUSY;
}
static int sound28_script_abort(struct player_speech_fixture *f,struct ssx3_script_transition_operation *op)
{
 int e=0,done=0;double deadline=active_draw_time()+10.0;
 do{
  e=ssx3_script_course_transition_abort(op,&done);
  if(done||(e!=EBUSY&&e!=EAGAIN))break;
  int x=active_draw_pump(f);if(x)return x;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(!done);
 return e?e:done?0:EBUSY;
}
static int sound28_script_cancel(struct player_speech_fixture *f)
{
 struct ssx3_native_script_runtime *r=f->script_owner;int e=0;
 double deadline=active_draw_time()+10.0;
 do{
  e=ssx3_script_course_cancel_channel(r,1);
  if(e!=EBUSY&&e!=EAGAIN)return e;
  int x=active_draw_pump(f);if(x)return x;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(1);
}
static int sound28_script_begin(struct player_speech_fixture *f,struct ssx3_script_transition_operation *op)
{
 int e=0,done=0,native=0;struct ssx3_native_file_result result={0};
 double deadline=active_draw_time()+15.0;
 do{
  e=ssx3_script_course_transition_begin(&f->game,f->script_owner,op,1,0,&done);
  if(done||(e!=EBUSY&&e!=EAGAIN))break;
  int ready=0;
  if(!ssx3_script_course_ready(f->script_owner,&ready,&result,&native))return native?native:EIO;
  int x=active_draw_pump(f);if(x)return x;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(!done);
 return e?e:done?0:EBUSY;
}
static int sound28_script_music(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;int e=0,done=0;
 double deadline=active_draw_time()+10.0;
 for(;;){
  e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
  int pending=s->spatial_music_flag_5e2d;
  e=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)return e;
  if(pending)break;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 do{
  e=ssx3_sound_gameplay_pending_music_update(s,&done);
  if(done||(e!=EBUSY&&e!=EAGAIN))break;
  int x=active_draw_pump(f);if(x)return x;if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(!done);
 if(e||!done)return e?e:EBUSY;
 if(!s->music.current_sequence||!s->music.playlist_enabled||s->music.active_playlist!=12||
    s->music.current_sequence->last_value!=1||s->spatial_music_flag_5e2d||s->countdown_one.stage)return EIO;
 fprintf(stderr,"SOUND28_SCRIPT_MUSIC_PASS actual10ms_clock_pending_consumer_Peak1_sequence_playlist12_range127\n");return 0;
}
static int sound28_script_dj_mapping(struct ssx3_native_sound_context *s,int clear)
{
 const int32_t events[]={0x20ca,0x20e9,0x20c8,0x210b,0x212c,0x20e7,0x20e8,0x20c9};
 int found=0;
 for(unsigned i=0;i<8;i++){
  if(clear){int done=0,e=ssx3_sound_speech_clear_mapping(&s->speech,0,events[i],&done);if(e||!done)return -(e?e:EBUSY);}
  else found|=sound28_summary_mapping(s,events[i]);
 }
 return found;
}
static int sound28_script_section(struct player_speech_fixture *f,struct ssx3_command_banks *banks,int acquire,int *owned)
{
 struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 if(!grid->sections.sections||!dynamic_audio||!dynamic_audio->scheduler)return EINVAL;
 int e=0;double deadline=active_draw_time()+20.0;
 if(acquire){
  unsigned state=grid->sections.sections[0].state;
  if(state==0){e=ssx3_grid_sections_request(&grid->sections,0,1.0f);if(e)return e;*owned=1;}
  else if(state!=2&&state!=5&&state!=6)return EBUSY;
 }else if(!*owned)return 0;
 while(acquire?(grid->sections.sections[0].state!=5&&grid->sections.sections[0].state!=6):grid->sections.sections[0].state==2){
  e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(e){
   fprintf(stderr,"SOUND28_SCRIPT_SECTION_STOP error=%d acquire=%d state=%u group=%zu kind=%u selector=%x remaining=%u stream_error=%d\n",
    e,acquire,grid->sections.sections[0].state,grid->world.stream_group,grid->world.record_kind,
    grid->world.record_selector,grid->world.records_remaining,grid->world.stream_error);return e;
  }
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 if(acquire){
  if(grid->sections.sections[0].state!=5&&grid->sections.sections[0].state!=6)return ENODATA;
  int32_t selector=-1;int present=0;struct ssx3_grid_object *object=NULL;
  e=ssx3_player_script_markers_select(&f->script_owner->markers,43,NULL,6,&selector,&present);
  if(!e&&present)e=ssx3_player_script_grid_object(&grid->world,(uint32_t)selector,&object);
  if(e||!present||selector!=0x100||!object){fprintf(stderr,"SOUND28_SCRIPT_MARKER table=43 element=6 present=%d selector=%x object=%p error=%d\n",present,(unsigned)selector,(void *)object,e);return e?e:ENODATA;}
  return 0;
 }
 int accepted=0;e=ssx3_native_gameplay_release_section(&f->game,0,&accepted);if(e)return e;if(!accepted)return EBUSY;
 uint32_t sound_tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
 while(grid->sections.sections[0].state){
  uint32_t next=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
  if(next!=sound_tick){sound_tick=next;e=ssx3_native_sound_context_update_initial(f->sound);if(e)return e;}
  ssx3_native_renderer_frame(f->world.render->renderer,banks);
  e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(e&&e!=EBUSY)return e;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 *owned=0;return 0;
}
static int sound28_script_events_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_native_script_runtime *r=f->script_owner;
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player_manager *m=g->players;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;
 f->stage="Sound28 Script actual caller prerequisites";
 if(!r||!m||g->script_channels!=r||r->channel_owner!=g||!r->course.channels_constructed||
    r->phase_borrowers||g->course_phase.script||!g->effect_settings||!g->transition[0]||!g->ui||
    !r->archives||!r->archives->slots[0].publication||r->index.count<=150||!r->index.slots[150].object||
    !r->course.source_key||*r->course.source_key!=10||mode->selection.session!=1)return ENODATA;
 if(m->human_count!=2||m->player_count!=2||m->computer_count||m->sound_start_borrowers||g->viewport_effect||s->script_sound_active_5e14)return EBUSY;
 int32_t course17=-1;for(int32_t i=0;i<23;i++)if(mode->map_catalog.course_id[i]==17){course17=i;break;}
 if(course17<0)return ENODATA;
 unsigned preexisting=0;
 for(unsigned i=2;i<10;i++){
  const struct ssx3_native_script_archive_slot *slot=&r->archives->slots[i];
  if(slot->operation||slot->archive||slot->publication||slot->unindexed||slot->borrowed_backing)preexisting|=1u<<i;
 }
 struct ssx3_grid_world *world=&f->world.parent.grid.world;
 int32_t saved_course=mode->selection.course,saved_target=s->gameplay_events.course_5e38;
 float saved_gain=s->settings.values[2].requested;int e=0,native=0,done=0,viewport=0,timer=0,section_owned=0,sound_bound=0,track_bound=0,effects_owned=0,wscript_initialized=0;
 struct ssx3_script_transition_operation op={0};struct ssx3_native_file_result result={0};
 if(!ssx3_game_services_mode_course(s->process->services,course17,&native))return native?native:EIO;
 f->stage="Sound28 Script actual Rider Scene and World bindings";
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(m->humans[0]->scene_lifetime);
 int32_t board=m->humans[0]->load_prefix.binding.board_root;
 if(!scene||!scene->bone_transforms||board<0||(size_t)board>=scene->pose_count){e=ENODATA;goto out;}
 if(!world->ai_paths){e=ssx3_grid_world_bind_ai_paths(world,g->process,s->process->services,&f->track_ids,m);if(e)goto out;track_bound=1;}
 else if(world->ai_paths!=&g->process->ai_paths){e=EBUSY;goto out;}
 if(!world->sound_process){e=ssx3_grid_world_bind_sound(world,s->process);if(world->sound_process==s->process)sound_bound=1;if(e)goto out;}
 else if(world->sound_process!=s->process){e=EBUSY;goto out;}
 f->stage="Sound28 Script actual section0 property-cache owner";
 if(!g->property_caches){e=ssx3_native_gameplay_open_property_caches(g,f->world.render);if(e)goto out;}
 e=ssx3_native_gameplay_bind_property_caches(g);if(e)goto out;
 f->stage="Sound28 Script actual section0 marker owner";
 e=sound28_script_section(f,banks,1,&section_owned);if(e)goto out;
 f->stage="Sound28 Script actual section activation and TRANSP initialization";
 if(!g->effect_groups){e=ssx3_native_gameplay_open_effect_groups(g);if(e)goto out;effects_owned=1;}
 {int accepted=0;e=ssx3_grid_sections_activate(&f->world.parent.grid.sections,0,&accepted);if(e||!accepted){if(!e)e=EBUSY;goto out;}}
 e=finish28_wscript_pending(f);if(e)goto out;
 e=ssx3_wscript_course_initialize(&f->world_scripts,g->process);if(e)goto out;wscript_initialized=1;
 if(!g->viewport_effect){e=ssx3_native_gameplay_open_viewport_effect(g,g->world->render->renderer);if(e)goto out;viewport=1;}
 if(!g->timer){e=ssx3_native_gameplay_open_timer(g);if(e)goto out;timer=1;}
 f->stage="Sound28 Script actual phase loan and authored course archive";
 e=ssx3_gameplay_course_phase_acquire(g,&g->course_phase);if(e)goto out;
 e=ssx3_gameplay_course_phase_enter(g,&g->course_phase);if(e)goto out;
 {int ready=0;double deadline=active_draw_time()+30.0;
  while(!ready){
   if(!ssx3_script_course_ready(r,&ready,&result,&native)){e=native?native:EIO;goto out;}
   if(!ready){e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}}
  }
 }
 if(r->phase_borrowers!=1||!r->course.groups||r->course.group_count<=21||
    r->course.groups[19].count!=1||r->course.groups[19].records[0].script!=150||
    !r->archives->slots[1].publication){e=ENODATA;goto out;}
 ssx3_sound_settings_fade(&s->settings,8,1.0f,0.0f);
 f->stage="Sound28 Script real missing viewport retained start and abort";
 e=ssx3_native_gameplay_close_viewport_effect(g);if(e)goto out;viewport=0;
 e=sound28_script_begin(f,&op);
 if(e!=EINVAL||op.error!=EINVAL||op.stage!=4||!r->course.channels[1].start_error){if(!e)e=EIO;goto out;}
 e=ssx3_native_gameplay_open_viewport_effect(g,g->world->render->renderer);if(e)goto out;viewport=1;
 e=sound28_script_abort(f,&op);
 if(e!=EINVAL||op.stage||r->course.channels[1].state||atomic_load(&r->execution_phase)!=2){if(!e)e=EIO;goto out;}
 e=0;
 for(unsigned pass=0;pass<2;pass++){
  int cleared=sound28_script_dj_mapping(s,1);if(cleared<0){e=-cleared;goto out;}
  f->stage=pass?"Sound28 Script FB830 target23 and real 5390":"Sound28 Script FB830 nondefault target and real 5392";
  e=sound28_script_prepare(f,pass?23:18);if(e)goto out;
  e=sound28_script_begin(f,&op);if(e)goto out;
  struct ssx3_script_channel *ch=&r->course.channels[1];
  if(ch->state!=3||atomic_load(&r->execution_phase)!=1||!s->script_sound_active_5e14||
     ch->queue_read>=5||ch->queue[ch->queue_read].filter_group!=19||ch->queue[ch->queue_read].handle<0){e=EIO;goto out;}
  int handle=ch->queue[ch->queue_read].handle;
  if(handle>=16||!r->contexts[handle].active||r->contexts[handle].source_slot!=150||
     !r->contexts[handle].task||!r->contexts[handle].task->program_owner){e=EIO;goto out;}
  if(!pass){
   f->stage="Sound28 Script actual event20 music clock and consumer";
   e=sound28_script_music(f);if(e)goto out;
   if(!s->speech.pending_actions[4]||!s->finish_dj.blocked){e=EIO;goto out;}
   e=ssx3_sound_finish_dispatch_pending(s);if(e)goto out;
   if(s->speech.pending_actions[4]||!sound28_script_dj_mapping(s,0)){e=EIO;goto out;}
   e=sound28_summary_wait(f);if(e)goto out;
  }else if(s->speech.pending_actions[4]||s->finish_dj.blocked){e=EIO;goto out;}
  f->stage="Sound28 Script actual FAC90 channel cancellation and F7FA0";
  e=sound28_script_cancel(f);if(e)goto out;
  if(atomic_load(&r->execution_phase)!=2||s->script_sound_active_5e14||ch->state||r->course.phase_end_pending){e=EIO;goto out;}
  if(pass){
   if(!s->speech.pending_actions[2]){e=EIO;goto out;}
   e=ssx3_sound_finish_dispatch_pending(s);if(e)goto out;
   if(s->speech.pending_actions[2]||!sound28_script_dj_mapping(s,0)){e=EIO;goto out;}
   e=sound28_summary_wait(f);if(e)goto out;
  }else if(s->speech.pending_actions[2]){e=EIO;goto out;}
  e=sound28_summary_drain(f);if(e)goto out;
  int cleared_after=sound28_script_dj_mapping(s,1);if(cleared_after<0){e=-cleared_after;goto out;}
  if(m->sound_start_borrowers){e=EBUSY;goto out;}
  fprintf(stderr,"SOUND28_SCRIPT_EVENT_PASS pass=%u authentic_main150_filter19_FB830_event20_FAC90_F7FA0_event19\n",pass);
 }
out:
 if(e)fprintf(stderr,"SOUND28_SCRIPT_STOP stage=%s error=%d transition=%u/%d channel=%d start=%u/%d phase=%d Sound=%u/%d callback=%d music=%u/%u/%d loans=%u\n",
  f->stage,e,op.stage,op.error,r->course.channels[1].state,r->course.channels[1].start_stage,r->course.channels[1].start_error,
  atomic_load(&r->execution_phase),s->gameplay_events.stage,s->gameplay_events.error,s->gameplay_events.callback_error,
  s->script_music.consuming,s->countdown_one.stage,s->countdown_one.error,m->sound_start_borrowers);
 if(e){
  for(unsigned h=0;h<16;h++)if(r->contexts[h].active&&r->contexts[h].source_slot==150&&r->contexts[h].task){
   struct ssx3_native_script_task *task=r->contexts[h].task;
   for(size_t i=0;i<task->scope_count;i++){
    struct ssx3_native_script_task_scope *scope=&task->scopes[i];
    fprintf(stderr,"SOUND28_SCRIPT_SCOPE index=%zu key=%d ready=%u active=%u observer=%u error=%d\n",i,
     scope->current_command?(int)scope->current_command->observer_key:-1,scope->ready,
     scope->values.active,scope->values.observer!=NULL,scope->values.native_error);
   }
  }
 }
 if(e&&(s->script_music.consuming||s->countdown_one.stage)){int joined=0,x=ssx3_sound_gameplay_pending_music_abort(s,&joined);if(!joined)return x?x:EBUSY;}
 if(op.stage&&!g->viewport_effect){int x=ssx3_native_gameplay_open_viewport_effect(g,g->world->render->renderer);if(!x)viewport=1;else if(!e)e=x;}
 if(op.stage){int x=sound28_script_abort(f,&op);if(!e)e=x;}
 if(r->course.channels_constructed&&(r->course.channels[1].state||r->course.phase_end_pending||atomic_load(&r->execution_phase)==1)){
  int x=sound28_script_cancel(f);if(!e)e=x;
 }
 if(g->course_phase.script){int x=ssx3_script_course_cancel_channel(r,0);if(!e)e=x;}
 if(g->course_phase.script){int x=ssx3_gameplay_course_phase_leave(g,&g->course_phase);if(!e)e=x;}
 if(g->course_phase.script||r->phase_borrowers)return e?e:EBUSY;
 for(unsigned i=2;i<10;i++)if(!(preexisting&(1u<<i))){
  struct ssx3_native_script_archive_slot *slot=&r->archives->slots[i];
  if(slot->operation||slot->archive||slot->publication||slot->unindexed||slot->borrowed_backing){
   int x=0;if(!ssx3_native_script_archive_close(r->archives,slot,&result,&x)&&!e)e=x?x:EIO;
  }
 }
 if(f->world_scripts.paired_scope_borrowers||f->world_scripts.object_stop_borrowers||
    (f->world_scripts.course_reset_stage&&f->world_scripts.course_reset_stage!=6))return e?e:EBUSY;
 if(wscript_initialized){int x=ssx3_wscript_course_destroy_missions(&f->world_scripts);
  if(!x)x=ssx3_wscript_course_exit_programs(&f->world_scripts);
  if(!x)x=ssx3_wscript_course_finish_exit(&f->world_scripts);
  if(x)return e?e:x;
 }
 if(section_owned){int x=sound28_script_section(f,banks,0,&section_owned);if(!e)e=x;}
 if(section_owned)return e?e:EBUSY;
 if(track_bound){int x=ssx3_grid_world_unbind_ai_paths(world);if(x)return e?e:x;}
 if(sound_bound){int x=ssx3_grid_world_unbind_sound(world);if(x)return e?e:x;}
 if(effects_owned){int x=ssx3_native_gameplay_close_effect_groups(g);if(x)return e?e:x;}
 if(timer){int x=ssx3_native_gameplay_close_timer(g);if(!e)e=x;}
 if(viewport){int x=ssx3_native_gameplay_close_viewport_effect(g);if(!e)e=x;}
 if(!ssx3_game_services_mode_course(s->process->services,saved_course,&native)&&!e)e=native?native:EIO;
 if(!s->gameplay_events.error&&!s->gameplay_events.prepare_error){int x=sound28_script_prepare(f,saved_target);if(!e)e=x;}
 ssx3_sound_settings_fade(&s->settings,8,saved_gain,0.0f);
 if(!e&&(r->phase_borrowers||g->course_phase.script||m->sound_start_borrowers))e=EBUSY;
 if(!e)fprintf(stderr,"SOUND28_SCRIPT_RETIRE_PASS real_phase_loan_release_course_archive_cancellation_and_target_restore\n");
 return e;
}
