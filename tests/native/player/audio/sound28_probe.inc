#include "audio/world/group.h"
#include "audio/gameplay/sound_player_special.h"
#include "physics/sound/player_queue.h"
#include "gameplay/states/state_transition.h"
#include "physics/triggers/proximity.h"
#include "player/speech/speech_identity.h"
#include "player/speech/speech_listener.h"
#include "player/speech/speech_parameters.h"

static int sound28_threshold_observe(struct player_speech_fixture *f)
{
 if(!getenv("SSX3_NATIVE_TEST_SOUND28"))return 0;
 int mapping=0,queued=0;
 for(unsigned i=0;i<10;i++){
  const struct ssx3_sound_speech_mapping *m=&f->sound->speech.timers[i];
  if(m->active&&m->voice==0&&m->event==0x20a9&&m->category==12&&!m->entity)mapping=1;
 }
 for(unsigned i=0;i<16;i++){
  const struct ssx3_speech_pending_event *p=&f->sound->process->speech_schedule.pending[i];
  if(p->active&&p->request.event_id==UINT32_C(0x010020a9)&&p->request.parameter_count==1&&p->request.parameters[0]==1)queued=1;
 }
 if(!mapping||!queued){fprintf(stderr,"SOUND28_THRESHOLD_STOP mapping=%d queued=%d gain=%g elapsed=%g actor=%d\n",mapping,queued,
  (double)f->sound->settings.values[10].requested,(double)f->game.players->humans[0]->contact_elapsed_4d0,
  ssx3_process_callbacks_is_actor(f->sound->process->callbacks));return EIO;}
 fprintf(stderr,"SOUND28_THRESHOLD_PASS actual_ASS1_crossing_20A9_mapping_parameter1_queue_source_actor\n");return 0;
}

static int sound28_passing_probe(struct player_speech_fixture *f,const struct ssx3_player_track_path *path,
 const struct ssx3_player_track_data *data,struct ssx3_player_reset_services *reset)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_native_sound_context *s=f->sound;
 struct ssx3_native_game_process_context *g=f->game.process;int e=0,native=0,temporary=0,locked=0,impulsed=0;
 uint32_t flags=g->camera.frame_flags;int32_t initial_ranking=m->ranking_kind;float impulse[4]={0},baseline[2][4]={{0}};unsigned adjusted=0;
 struct ssx3_player *winner=NULL,*other=NULL;
 if(g->script_runtime&&g->script_runtime!=f->script_owner)return EBUSY;
 if(!g->script_runtime){e=ssx3_native_game_process_script_publish(g,f->script_owner);if(e)return e;temporary=1;}
 int32_t phase=0;e=ssx3_native_game_process_script_phase(g,&phase);if(e||phase!=2){if(!e)e=ENODATA;goto out;}
 for(unsigned i=0;i<2;i++){
  unsigned index=f->inputs.characters->active_selections[i];if(index>=6){e=ERANGE;goto out;}
  e=color27_selection(s->process->services,i,f->inputs.service_data->current_selections[index].character,0);if(e)goto out;
 }
 if(!ssx3_game_services_restore_active_selection_snapshot(s->process->services,&native)){e=native?native:EIO;goto out;}
 e=ssx3_player_manager_set_ranking(m,0);if(e)goto out;
 g->camera.frame_flags=flags|1u;
 for(unsigned i=0;i<606||m->tick%6;i++){
  int done=0;e=manager28_pump_frame(f,&done);if(e||!done){if(!e)e=EBUSY;goto out;}
 }
 if((int32_t)(m->tick-s->gameplay_start_tick_5404)<600){e=ENODATA;goto out;}
 for(unsigned i=0;i<2;i++){struct ssx3_player *p=m->humans[i];float reverse[4];
  if(!p||!p->player_class||!p->player_class->apply_impulse){e=ENODATA;goto out;}
  for(unsigned j=0;j<4;j++){baseline[i][j]=p->velocity[j];reverse[j]=-baseline[i][j];}
  e=p->player_class->apply_impulse(p,reset,reverse);if(e)goto out;++adjusted;}
 e=ssx3_player_manager_set_ranking(m,1);if(!e)e=ssx3_player_manager_update_proximity(m,reset);if(e)goto out;
 if(m->player_count!=2){e=ENODATA;goto out;}
 int increasing=m->humans[0]->course_rank_164==0;
 for(unsigned pass=0;pass<2;pass++){
 if(m->humans[0]->course_rank_164==1){winner=m->humans[0];other=m->humans[1];}
 else if(m->humans[1]->course_rank_164==1){winner=m->humans[1];other=m->humans[0];}
 else {e=ENODATA;goto out;}
 for(unsigned i=0;i<2;i++){
  struct ssx3_player *p=i?other:winner;float sample[4],delta[4];
  float at=(i==0)==increasing?2100.0f:2000.0f;
  e=ssx3_player_track_point(path,at,sample,NULL);if(e)goto out;
  for(unsigned j=0;j<4;j++)delta[j]=ssx3_native_original_sub_f32(sample[j],p->motion.position[j]);
  e=ssx3_player_motion_displace(&p->motion,delta);if(e)goto out;
  e=ssx3_player_reset_track(p,data,&g->player,0);if(e)goto out;
 }
 if(!f->game.views||!f->game.views->controllers[0]||!f->game.views->owned_views[0]){e=ENODATA;goto out;}
 e=ssx3_game_view_controller_reset(f->game.views->controllers[0],m->tick);if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);if(e)goto out;
 int32_t la=-1,lb=-1;float range=g->player.script_listener_range;
 f->stage="Sound28 passing actual shared listener";
 e=ssx3_player_speech_listener(f->game.views,winner->motion.position,range,&la);
 if(!e)e=ssx3_player_speech_listener(f->game.views,other->motion.position,range,&lb);
 if(e||la<0||la!=lb){if(!e)e=ENODATA;goto out;}
 float c,si;if(!ssx3_native_original_sincos_f32(other->track.other_heading,&c,&si)){e=EDOM;goto out;}
 float current=(winner->velocity[0]-other->velocity[0])*c+(winner->velocity[1]-other->velocity[1])*si;
 float scale=(pass?1500.0f:1000.0f)-current;impulse[0]=c*scale;impulse[1]=si*scale;
 if(!winner->player_class||!winner->player_class->apply_impulse){e=ENODATA;goto out;}
 e=winner->player_class->apply_impulse(winner,reset,impulse);if(e)goto out;impulsed=1;
 int32_t ac,av,bc,bv;
 e=ssx3_player_speech_identity(s->process->services,reset->service_data,winner,0,&ac);
 if(!e)e=ssx3_player_speech_identity(s->process->services,reset->service_data,winner,1,&av);
 if(!e)e=ssx3_player_speech_identity(s->process->services,reset->service_data,other,0,&bc);
 if(!e)e=ssx3_player_speech_identity(s->process->services,reset->service_data,other,1,&bv);
 if(e||av||bv){if(!e)e=ENODATA;goto out;}
 e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)goto out;locked=1;
 f->stage="Sound28 passing actual voice readiness";
 int ready=0;e=ssx3_sound_speech_voice_ready(&s->speech,0,&ready);if(e||!ready){if(!e)e=ENODATA;goto out;}
 for(unsigned i=0;i<10;i++)if(s->speech.timers[i].active&&(s->speech.timers[i].event==0x2081||s->speech.timers[i].event==0x207f)){e=EBUSY;goto out;}
 f->stage="Sound28 passing actual rank swap and speech";
 e=ssx3_player_manager_update_proximity(m,reset);if(e)goto out;
 if(winner->course_rank_164!=0){e=EIO;goto out;}
 uint32_t masks[2]={ssx3_player_speech_character_mask(ac,av),ssx3_player_speech_character_mask(bc,bv)};
 uint32_t ids[2]={0x2081,0x207f};struct ssx3_player *players[2]={winner,other};
 for(unsigned j=0;j<2;j++){
  int mapping=0,queued=0;
  for(unsigned i=0;i<10;i++){struct ssx3_sound_speech_mapping *v=&s->speech.timers[i];
   if(v->active&&v->voice==0&&v->event==(int32_t)ids[j]&&v->entity==players[j]->speech_entity)mapping=1;}
  for(unsigned i=0;i<16;i++){struct ssx3_speech_pending_event *v=&s->process->speech_schedule.pending[i];uint32_t mask=0;
   memcpy(&mask,&v->request.parameters[0],4);
   if(v->active&&v->request.event_id==(0x01000000u|ids[j])&&v->request.parameter_count==2&&mask==masks[j]&&v->request.parameters[1]==(pass?2:1))queued=1;}
  if(!mapping||!queued){e=EIO;goto out;}
 }
 for(unsigned j=0;j<2;j++){int done=0;e=ssx3_sound_speech_clear_mapping(&s->speech,0,(int32_t)ids[j],&done);if(e||!done){if(!e)e=EBUSY;goto out;}}
 {int x=ssx3_native_audio_actor_unlock(s->settings.actor);locked=0;if(x){e=x;goto out;}}
 for(unsigned i=0;i<4;i++)impulse[i]=-impulse[i];
 e=winner->player_class->apply_impulse(winner,reset,impulse);impulsed=0;if(e)goto out;
 if(!pass)for(unsigned i=0;i<6;i++){int done=0;e=manager28_pump_frame(f,&done);if(e||!done){if(!e)e=EBUSY;goto out;}}
 }
 fprintf(stderr,"SOUND28_PASSING_PASS real_600_frames_state4_rank_swaps_2081_207f_types1_2_actual_entities_masks\n");
out:
 if(locked){int x=ssx3_native_audio_actor_unlock(s->settings.actor);if(!e)e=x;}
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(!e)e=x;}
 if(m->proximity_failure){int done=0;int x=ssx3_player_manager_proximity_abort(m,&done);if(!e)e=x?x:done?0:EBUSY;}
 if(impulsed){for(unsigned i=0;i<4;i++)impulse[i]=-impulse[i];int x=winner->player_class->apply_impulse(winner,reset,impulse);if(!e)e=x;}
 for(unsigned i=0;i<adjusted;i++){int x=m->humans[i]->player_class->apply_impulse(m->humans[i],reset,baseline[i]);if(!e)e=x;}
 g->camera.frame_flags=flags;
 {int x=ssx3_player_manager_set_ranking(m,initial_ranking);if(!e)e=x;}
 if(temporary){int x=ssx3_native_game_process_script_begin_retire(g,f->script_owner);if(!x)x=ssx3_native_game_process_script_unpublish(g,f->script_owner);if(!e)e=x;}
 return e;
}

static int sound28_rank_probe(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_game_services_owner *provider=f->sound->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_character_selection selections[6];
 for(unsigned i=0;i<6;i++){unsigned k=f->inputs.characters->active_selections[i];if(k>=6)return ERANGE;selections[i]=f->inputs.service_data->current_selections[k];}
 int e=0,native=0,accepted=0,paths=0;int32_t ranking=m->ranking_kind;uint32_t write=0;
 f->stage="Sound28 actual Race selection and state4 rank caller";
 if(!ssx3_game_services_mode_session(provider,1,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_category(provider,0,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_mode_event(provider,0,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_mode_course(provider,5,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_variant(provider,0,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
 e=threshold28_paths(f);if(e)goto out;paths=1;
 e=ssx3_gameplay_state_request_four(&f->game,0);if(e)goto out;
 struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)goto out;
 for(unsigned i=0;i<2;i++){e=ssx3_player_reset(m->humans[i],&reset);if(e)goto out;}
 e=ssx3_player_manager_set_ranking(m,1);if(e)goto out;
 const struct ssx3_player_track_data *data=&f->game.process->ai_paths.data;
 if(!data->secondary_count||m->tick%6){e=ENODATA;goto out;}
 const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(data,1,0);
 if(!spawn||!spawn->course_path){e=ENODATA;goto out;}
 const struct ssx3_player_track_path *path=spawn->course_path;
 for(unsigned pass=0;pass<3;pass++){
  for(unsigned i=0;i<2;i++){
   float at=(i==(pass%2)?4000.0f:2000.0f),sample[4],delta[4];
   e=ssx3_player_track_point(path,at,sample,NULL);if(e)goto out;
   for(unsigned j=0;j<4;j++)delta[j]=ssx3_native_original_sub_f32(sample[j],m->humans[i]->motion.position[j]);
   e=ssx3_player_motion_displace(&m->humans[i]->motion,delta);if(e)goto out;
   e=ssx3_player_reset_track(m->humans[i],data,&f->game.process->player,0);if(e)goto out;
  }
  f->stage="Sound28 real 141E0 sorting and state4 rank cue";
  if(pass==1){
   int32_t depth=f->sound->inherited.context.depth;
   while(f->sound->inherited.context.depth<3){e=ssx3_sound_context_push(&f->sound->inherited.context);if(e)goto out;}
   e=ssx3_player_manager_update_proximity(m,&reset);
   if(e!=EINVAL||m->proximity_failure!=EINVAL||!m->proximity_rank_launch){e=EIO;goto out;}
   struct ssx3_game_random random=*f->sound->process->random;
   if(ssx3_player_manager_update_proximity(m,&reset)!=EINVAL||memcmp(&random,f->sound->process->random,sizeof random)){e=EIO;goto out;}
   int consumed=0;e=ssx3_player_manager_proximity_abort(m,&consumed);
   if(e!=EINVAL||!consumed||m->proximity_failure||m->proximity_rank_launch||f->sound->player_special.launch_active){e=EIO;goto out;}
   while(f->sound->inherited.context.depth>depth){e=ssx3_sound_context_pop(&f->sound->inherited.context);if(e)goto out;}
  }
  e=ssx3_player_manager_update_proximity(m,&reset);if(e)goto out;
  if(pass){int found=0;e=ssx3_sound_player_queue_contains(f->sound,1,0,&found);if(e)goto out;
   if(!found){e=EIO;goto out;}
   if(pass==1)write=f->sound->sound_handle_ring.write;
   else if(f->sound->sound_handle_ring.write!=write){e=EIO;goto out;}
  }
 }
 {
  int found=0;
  for(unsigned i=0;i<64;i++){
   const struct ssx3_sound_bank_monitor *v=&f->sound->inherited.monitors[i];
   if(v->mode==1&&v->instrument==0x6d&&v->handle>=0)found=1;
  }
  if(!found){e=EIO;goto out;}
 }
 e=sound28_passing_probe(f,path,data,&reset);if(e)goto out;
 fprintf(stderr,"SOUND28_RANK_PASS actual_state4_Race_sort_adjacent_roster_bank0_6D_monitor_queue_repeat_suppression\n");
out:
 if(e)fprintf(stderr,"SOUND28_RANK_STOP error=%d tick=%u state=%d ranks=%d/%d remain=%g/%g failure=%d launch=%u ring=%u/%u depth=%d\n",e,m->tick,
  f->game.state_service.current,m->humans[0]->course_rank_164,m->humans[1]->course_rank_164,
  (double)m->humans[0]->track.course_remaining,(double)m->humans[1]->track.course_remaining,m->proximity_failure,
  f->sound->player_special.launch_active,f->sound->sound_handle_ring.read,f->sound->sound_handle_ring.write,f->sound->inherited.context.depth);
 {int x=ssx3_player_manager_set_ranking(m,ranking);if(!e)e=x;}
 if(!ssx3_game_services_mode_session(provider,saved.session,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_category(provider,saved.category,&accepted,&native)&&!e)e=native?native:EIO;
 for(unsigned i=0;i<6;i++){int x=color27_selection(provider,i,selections[i].character,selections[i].variant);if(!e)e=x;}
 if(!ssx3_game_services_mode_event(provider,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_course(provider,saved.course,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_variant(provider,saved.variant,&accepted,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native)&&!e)e=native?native:EIO;
 if(paths){int x=finish28_paths(f,1);if(!e)e=x;}
 return e;
}

static int sound28_finish_partial(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_player_reset_services reset={0};int e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)return e;
 int32_t depth=s->inherited.context.depth;unsigned loans=m->sound_start_borrowers;
 while(s->inherited.context.depth<3){e=ssx3_sound_context_push(&s->inherited.context);if(e)return e;}
 f->stage="Sound28 finish full-context real MIDI failure and retained loan";
 int done=0;e=ssx3_sound_player_finish_step(s,m->humans[0],&reset,&done);
 if(e!=EINVAL||done||s->finish_operation.stage!=1||!s->finish_operation.group_owned||
    m->sound_start_borrowers!=loans+1u){
  fprintf(stderr,"SOUND28_FINISH_PARTIAL_STOP error=%d completed=%d stage=%u owns=%u loans=%u/%u group=%u count=%d cues=%zu depth=%d\n",e,done,
   s->finish_operation.stage,s->finish_operation.group_owned,m->sound_start_borrowers,loans,s->events.event_groups->groups[0].midi_phase,
   s->events.event_groups->groups[0].count,s->events.crowd.profiles[2].cue_count[0],s->inherited.context.depth);return EIO;}
 if(ssx3_player_reset(m->humans[0],&reset)!=EBUSY)return EIO;
 struct ssx3_game_random random=*s->process->random;
 if(ssx3_sound_player_finish_step(s,m->humans[0],&reset,&done)!=EINVAL||done||memcmp(&random,s->process->random,sizeof random))return EIO;
 e=ssx3_sound_player_finish_abort(s);
 if(e!=EINVAL||s->finish_operation.stage||m->sound_start_borrowers!=loans||
    s->events.event_groups->active_kind||s->events.event_groups->groups[0].midi_phase)return EIO;
 while(s->inherited.context.depth>depth){e=ssx3_sound_context_pop(&s->inherited.context);if(e)return e;}
 fprintf(stderr,"SOUND28_FINISH_ABORT_PASS actual_group_prefix_context_capacity_failure_retained_Manager_Player_loan_cached_error_abort_no_RNG_replay\n");return 0;
}

static int sound28_pause_tick(struct player_speech_fixture *f,uint32_t *tick,int paused)
{
 struct ssx3_native_sound_context *s=f->sound;int e=active_draw_pump(f);if(e)return e;
 e=atomic_load(&s->process->device.tick.error);if(e)return e;
 uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
 if(now==*tick&&(!s->source_update_active||paused))return 0;*tick=now;
 if(paused){if(!s->music_pause_active||!s->monitor_pause_selector)return EIO;
  e=ssx3_sound_inherited_update_monitors(&s->inherited,0.0f);
 }else e=ssx3_native_sound_context_update_initial(s);
 return e==EBUSY||e==EAGAIN?0:e;
}
static void sound28_pause_diagnostic(struct player_speech_fixture *f,const char *stage,int error)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_sound_midi_tick *m=&s->events.midi_tick;
 struct ssx3_audio_voice_pool *pool=s->process->device.tick.pool;struct ssx3_world_audio_group_owner *owner=s->events.event_groups;
 fprintf(stderr,"AUDIO46_PAUSE_MIDI_STOP stage=%s error=%d callback_error=%d tick_error=%d elapsed=%u music_pause=%u monitor_pause=%u frame=%u/%u bank5=%d/%d groups=%zu\n",
  stage,error,atomic_load(&s->process->callbacks->error),atomic_load(&s->process->device.tick.error),
  (unsigned)atomic_load(&s->process->callbacks->elapsed_ticks),s->music_pause_active,s->monitor_pause_selector,
  s->source_update_phase,s->source_update_active,s->inherited.effects.states[5].state,s->inherited.effects.states[5].bank_slot,owner?owner->count:0);
 if(!pool||!pool->actor)return;int e=ssx3_native_audio_actor_lock(pool->actor);if(e){fprintf(stderr,"AUDIO46_PAUSE_MIDI_LOCK error=%d\n",e);return;}
 if(owner)for(size_t i=0;i<owner->count;i++){struct ssx3_world_audio_group *g=&owner->groups[i];
  fprintf(stderr,"AUDIO46_PAUSE_MIDI_GROUP index=%zu handle=%d profile=%d action=%d count=%d volume=%d monitor=%p factor=%u monitor_volume=%d distance=%g radius=%d viewport=%d position=%g,%g,%g\n",
   i,g->midi_handle,g->profile,g->action,g->count,g->volume,(void *)g->midi_monitor,
   g->midi_monitor?g->midi_monitor->center_scale:0,g->midi_monitor?g->midi_monitor->last_volume:-1,
   g->midi_monitor?g->midi_monitor->previous_distance:-1.0,g->midi_monitor?g->midi_monitor->radius:-1,
   g->midi_monitor?g->midi_monitor->viewport:-1,g->position.values[0],g->position.values[1],g->position.values[2]);}
 for(unsigned i=0;i<16;i++){struct ssx3_sound_midi_player *p=&m->players[i];if(p->handle<0)continue;
  fprintf(stderr,"AUDIO46_PAUSE_MIDI_PLAYER index=%u handle=%d state=%u clock=%u processed=%u cursor=%zu events=%zu delay=%u tempo=%u pitch=%u volume=%d step=%d bank=%d cue=%p\n",
   i,p->handle,p->state,p->clock,p->processed,p->cursor,p->cue?p->cue->event_count:0,p->delay,p->tempo,p->pitch_scale,p->volume_q16,p->volume_step,p->bank,(void *)p->cue);
  if(p->cue&&owner&&owner->count&&p->handle==owner->groups[0].midi_handle)
   for(size_t j=0;j<p->cue->event_count;j++){const struct ssx3_world_crowd_event *v=&p->cue->events[j];
    fprintf(stderr,"AUDIO46_PAUSE_MIDI_CUE event=%zu delay=%u kind=%u channel=%u data=%u extra=%u\n",j,v->delay,v->kind,v->channel,v->data,v->extra);}}
 for(unsigned i=0;i<24;i++){struct ssx3_sound_midi_channel *c=&m->channels[i];if(c->handle<0)continue;
  struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(pool,(uint32_t)c->handle);
  fprintf(stderr,"AUDIO46_PAUSE_MIDI_CHANNEL index=%u player=%d lane=%d note=%d handle=%d voice=%d ready=%u stopped=%u hardware=%u bank=%d position=%u step=%u sample=%g amplitude=%g mono_send=%g gain_dirty=%u bus=%g,%g,%g,%g,%g,%g\n",
   i,c->player,c->channel,c->note,c->handle,v!=NULL,v?v->mixer_ready:0,v?v->stopped:0,v?v->hardware_family:0,v?v->bank_slot:-1,
   v?v->rate[0].source_position:0,v?v->rate[0].step:0,v?v->component[0].last_sample:0.0,v?v->source_amplitude:0.0,v?v->component[0].mono_gain:0.0,v?v->component[0].gain_dirty:0,
   v?v->component[0].bus_gain[0]:0.0,v?v->component[0].bus_gain[1]:0.0,v?v->component[0].bus_gain[2]:0.0,
   v?v->component[0].bus_gain[3]:0.0,v?v->component[0].bus_gain[4]:0.0,v?v->component[0].bus_gain[5]:0.0);}
 ssx3_native_audio_actor_unlock(pool->actor);
}
static int sound28_pause_midi(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_world_audio_group *g=&s->events.event_groups->groups[0];
 struct ssx3_sound_midi_tick *m=g->midi_monitor->group.receiver;struct ssx3_audio_voice_pool *pool=s->process->device.tick.pool;
 if(!m||!pool||!pool->actor)return ENODATA;
 int e=0,index=-1,handle=-1,done=0,paused=0;const char *stage="initial audible MIDI";
 uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);double deadline=active_draw_time()+15.0;
 sound28_pause_diagnostic(f,"initial admission",0);
 while(active_draw_time()<deadline){e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto out;
  index=-1;for(unsigned i=0;i<16;i++)if(m->players[i].handle==g->midi_handle&&m->players[i].state==3){index=(int)i;break;}
  if(index>=0)for(unsigned i=0;i<24;i++)if(m->channels[i].player==index&&m->channels[i].handle>=0){
   struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(pool,(uint32_t)m->channels[i].handle);
   if(audio46_effect_pcm_visible(pool,v)){handle=m->channels[i].handle;break;}}
  e=ssx3_native_audio_actor_unlock(pool->actor);if(e)goto out;if(handle>=0&&!s->source_update_active)break;
  if(handle>=0)handle=-1;e=sound28_pause_tick(f,&tick,0);if(e)goto out;}
 if(handle<0){e=ETIMEDOUT;goto out;}
 stage="pause physical MIDI";e=ssx3_sound_gameplay_pause(s,1,&done);if(e||!done){if(!e)e=EBUSY;goto out;}paused=1;
 e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto out;
 if(m->players[index].state!=5||ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle))e=EIO;
 {int x=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=x;}if(e)goto out;
 fprintf(stderr,"AUDIO46_PAUSE_MIDI_PREPASS real_finish_note_pcm old_physical_note_stopped old_player_paused\n");
 struct ssx3_player_manager *manager=f->game.players;struct ssx3_player_reset_services reset={0};
 e=ssx3_player_manager_course_reset_inputs(manager,&reset);if(e)goto out;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
 e=ssx3_native_gameplay_sound_view(&f->game,&views,&replay);if(e)goto out;
 if(replay&&*replay>0&&*replay<10){e=ENODATA;goto out;}
 struct ssx3_sound_context *context=&s->inherited.context;int32_t member=-1;
 e=ssx3_sound_context_push(context);if(e)goto out;
 context->volume_control[context->depth]=&s->settings.values[5].effective;context->viewport[context->depth]=1;
 e=ssx3_world_audio_group_add(s->events.event_groups,1,&manager->humans[1]->speech_entity->position,100,0,&member);
 if(e){int consumed=0;int x=ssx3_world_audio_group_abort_add(s->events.event_groups,1,&consumed);if(!e)e=x?x:consumed?0:EBUSY;}
 {int x=ssx3_sound_context_pop(context);if(!e)e=x;}if(e)goto out;
 e=ssx3_world_audio_group_update(s->events.event_groups,1);if(e)goto out;
 int32_t prior_handles[24];e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto out;
 for(unsigned i=0;i<24;i++)prior_handles[i]=m->channels[i].handle;
 e=ssx3_native_audio_actor_unlock(pool->actor);if(e)goto out;
 done=0;e=ssx3_sound_player_finish_step(s,manager->humans[1],&reset,&done);if(e||!done){if(!e)e=EBUSY;goto out;}
 struct ssx3_world_audio_group *created=&s->events.event_groups->groups[1];
 if(created->midi_handle<0||!created->midi_monitor||!s->music_pause_active){e=EIO;goto out;}
 int new_index=-1,progress=0,seen_note=0;uint32_t old_clock=0,new_clock=0;
 stage="post-scan Source-muted MIDI";deadline=active_draw_time()+10.0;
 e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto out;
 old_clock=m->players[index].clock;
 for(unsigned i=0;i<16;i++)if(m->players[i].handle==created->midi_handle&&m->players[i].state==3){new_index=(int)i;new_clock=m->players[i].clock;break;}
 e=ssx3_native_audio_actor_unlock(pool->actor);if(e)goto out;if(new_index<0){e=ENODATA;goto out;}
 while(active_draw_time()<deadline){e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto out;
  struct ssx3_sound_midi_player *fresh=&m->players[new_index],*old=&m->players[index];
  if(fresh->handle!=created->midi_handle||fresh->state!=3||fresh->pitch_scale!=4096||fresh->volume_q16!=0||
     old->state!=5||old->clock!=old_clock||created->midi_monitor->last_volume!=-1||
     created->midi_monitor->center_scale!=0x8000){e=EIO;}
  if(!e)for(unsigned i=0;i<24;i++)if(m->channels[i].player==new_index&&m->channels[i].handle>=0&&
    m->channels[i].handle!=prior_handles[i]&&m->channels[i].pressed>0){
   struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)m->channels[i].handle);
   seen_note=1;if(audio46_effect_pcm_visible(pool,voice)){e=EIO;break;}}
  if(!e&&fresh->clock>new_clock&&fresh->processed>0&&seen_note)progress=1;
  {int x=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=x;}if(e||progress)break;
  e=sound28_pause_tick(f,&tick,1);if(e)goto out;}
 if(e)goto out;if(!progress){e=ETIMEDOUT;goto out;}
 fprintf(stderr,"AUDIO46_PAUSE_MIDI_POSTSCAN_PASS real_new_player_note_and_clock_progress zero_elapsed_monitor_muted old_player_clock_held\n");
 done=0;e=ssx3_sound_gameplay_pause(s,0,&done);if(e||!done){if(!e)e=EBUSY;goto out;}paused=0;
 int advanced=0;int32_t old_player=g->midi_handle;deadline=active_draw_time()+5.0;
 stage="resumed original MIDI clock";
 while(active_draw_time()<deadline){e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto out;
  struct ssx3_sound_midi_player *old=&m->players[index];
  if(old->handle!=old_player||old->state!=3||old->pitch_scale!=4096)e=EIO;
  else if(old->clock>old_clock)advanced=1;
  {int x=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=x;}if(e||(advanced&&!s->source_update_active))break;
  e=sound28_pause_tick(f,&tick,0);if(e)goto out;}
 if(e)goto out;if(!advanced){e=ETIMEDOUT;goto out;}
 fprintf(stderr,"AUDIO46_PAUSE_MIDI_RESUME_PASS old_player_clock_advanced pitch_restored source_note_stop_preserved\n");
 stage="real finish MIDI reentry after resume";
 done=0;e=ssx3_sound_player_finish_step(s,manager->humans[0],&reset,&done);if(e||!done){if(!e)e=EBUSY;goto out;}
 if(g->midi_handle<0||g->midi_handle==old_player||!g->midi_monitor){e=EIO;goto out;}
 int32_t replacement=g->midi_handle;int replacement_index=-1,resumed=0;
 stage="reentered finish MIDI audible";deadline=active_draw_time()+15.0;
 while(active_draw_time()<deadline){e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto out;
  for(unsigned i=0;i<16;i++)if(m->players[i].handle==replacement&&m->players[i].state==3){replacement_index=(int)i;break;}
  if(replacement_index>=0)for(unsigned i=0;i<24;i++)if(m->channels[i].player==replacement_index&&m->channels[i].handle>=0&&m->channels[i].handle!=handle){
   struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)m->channels[i].handle);
   if(audio46_effect_pcm_visible(pool,voice)){resumed=1;break;}}
  e=ssx3_native_audio_actor_unlock(pool->actor);if(e||(resumed&&!s->source_update_active))break;
  resumed=0;e=sound28_pause_tick(f,&tick,0);if(e)goto out;}
 if(e)goto out;if(!resumed){e=ETIMEDOUT;goto out;}
 fprintf(stderr,"AUDIO46_PAUSE_MIDI_REENTRY_PASS real_finish_producer fresh_note_pcm_after_resume\n");
 fprintf(stderr,"AUDIO46_PAUSE_MIDI_PASS real_finish_note_pcm physical_stop postscan_muted_progress player_resume finish_reentry_new_note_pcm\n");
out:
 if(e){f->stage=stage;sound28_pause_diagnostic(f,stage,e);}
 if(s->finish_operation.stage){int x=ssx3_sound_player_finish_abort(s);if(!e)e=x;}
 if(paused||s->sound_pause.stage){int complete=0,x=0;double limit=active_draw_time()+10.0;
  do{x=ssx3_sound_gameplay_pause_abort(s,&complete);if(complete)break;
   struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){x=errno;break;}}
  while(active_draw_time()<limit);if(!e)e=x?x:complete?0:EBUSY;}
 return e;
}

static int sound28_pause_transition(struct player_speech_fixture *f)
{
 f->stage="Sound46 real transition, pause and voice reset";
 struct ssx3_native_sound_context *s=f->sound;int e=0,native=0,done=0,paused=0;double deadline=active_draw_time()+30.0;
 while(!ssx3_native_game_audio_stop_music(&s->game_audio,&native)){
  if(native!=EBUSY&&native!=EAGAIN){e=native?native:EIO;goto out;}
  e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}}
 if(s->music.playlist_enabled){e=EIO;goto out;}
 e=ssx3_native_sound_context_prepare_world_buffers(s);if(e)goto out;
 do{done=0;e=ssx3_sound_gameplay_transition_music(s,&done);if(done)break;
  if(e!=EBUSY&&e!=EAGAIN)goto out;e=active_draw_pump(f);if(e)goto out;
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}}while(1);
 if(e||!s->music.playlist_enabled||!s->music.current_sequence||!s->sound_pause_speech_pending||s->gameplay_marker_5e4c!=18){if(!e)e=EIO;goto out;}
 done=0;e=ssx3_sound_gameplay_pause(s,1,&done);if(e||!done){if(!e)e=EBUSY;goto out;}paused=1;
 done=0;e=ssx3_sound_gameplay_pause(s,0,&done);if(e||!done){if(!e)e=EBUSY;goto out;}paused=0;
 if(s->sound_pause_speech_pending||s->startgate_speech_sent){e=EIO;goto out;}
 for(unsigned i=0;i<sizeof s->speech.pending_actions;i++)if(s->speech.pending_actions[i]){e=EIO;goto out;}
 fprintf(stderr,"AUDIO46_PAUSE_TRANSITION_PASS real_10F180_marker18_pending_voice_reset_actions_clear\n");
out:
 if(s->transition_music.stage){int complete=0,x=0;double limit=active_draw_time()+10.0;
  do{x=ssx3_sound_gameplay_transition_music_abort(s,&complete);if(complete)break;
   int y=active_draw_pump(f);if(y){if(!x)x=y;break;}}
  while(active_draw_time()<limit);if(!e)e=x?x:complete?0:EBUSY;}
 if(paused||s->sound_pause.stage){int complete=0,x=0;double limit=active_draw_time()+10.0;
  do{x=ssx3_sound_gameplay_pause_abort(s,&complete);if(complete)break;
   struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){x=errno;break;}}
  while(active_draw_time()<limit);if(!e)e=x?x:complete?0:EBUSY;}
 {int complete=0;int x=ssx3_sound_gameplay_transition_clock_cancel(s,&complete);if(!e)e=x?x:complete?0:EBUSY;}
 {int x=0;double limit=active_draw_time()+20.0;
  while(!ssx3_native_game_audio_stop_music(&s->game_audio,&x)){
   if(x!=EBUSY&&x!=EAGAIN)break;x=active_draw_pump(f);if(x)break;
   if(active_draw_time()>limit){x=ETIMEDOUT;break;}
  }
  if(!e)e=x;
 }
 if(e)fprintf(stderr,"AUDIO46_PAUSE_TRANSITION_STOP error=%d transition=%u/%d countdown=%u/%d stop=%u/%d mode=%d song=%d marker=%d pause=%u/%u pending=%u\n",
  e,s->transition_music.stage,s->transition_music.error,s->countdown_one.stage,s->countdown_one.error,
  s->game_audio.stop_phase,s->game_audio.stop_resume_error,s->settings.output_mode,s->music.current_song,
  s->gameplay_marker_5e4c,s->sound_pause.stage,s->music_pause_active,s->sound_pause_speech_pending);
 return e;
}

static int player_sound28_probe(struct player_speech_fixture *f)
{
 int e=getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")?0:sound28_rank_probe(f),loaded=0,opened=0;int32_t members[2]={-1,-1};
 if(e)return e;
 f->stage="Sound28 real WORLD CROWD and CIRCUIT profiles";
 e=ssx3_native_sound_context_world_crowd(f->sound,&loaded);if(e||!loaded)return e?e:ENODATA;
 f->stage="Sound28 actual CIRCUIT group construction";
 e=ssx3_sound_event_owner_open_groups(&f->sound->events,f->sound,f->sound->files,*f->live_priority,2,5,"CIRCUIT");
 opened=f->sound->events.event_groups!=NULL;if(e)goto out;
 for(unsigned i=0;i<(getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")?1u:2u);i++){
  struct ssx3_player *p=f->game.players->humans[i];
  if(!p||!p->speech_entity){e=ENODATA;goto out;}
  f->stage="Sound28 real caller context and retained group member";
  struct ssx3_sound_context *context=&f->sound->inherited.context;
  e=ssx3_sound_context_push(context);if(e)goto out;
  context->volume_control[context->depth]=&f->sound->settings.values[5].effective;
  context->viewport[context->depth]=(int32_t)i;
  e=ssx3_world_audio_group_add(f->sound->events.event_groups,i,&p->speech_entity->position,100,0,&members[i]);
  if(e){int consumed=0;ssx3_world_audio_group_abort_add(f->sound->events.event_groups,i,&consumed);}
  {int x=ssx3_sound_context_pop(context);if(!e)e=x;}
  if(e)goto out;
  f->stage="Sound28 actual group position and volume update";
  e=ssx3_world_audio_group_update(f->sound->events.event_groups,i);if(e)goto out;
 }
 if(!getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")){e=sound28_finish_partial(f);if(e)goto out;}
 e=player_finish28_case(f,1,2);if(e)goto out;
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")){
  f->stage="Sound28 actual post-finish camera and listener refresh";
  if(!f->game.views){e=ENODATA;goto out;}
  for(unsigned i=0;i<2;i++){
   if(!f->game.views->controllers[i]||!f->game.views->owned_views[i]||!f->game.players->humans[i]){e=ENODATA;goto out;}
   e=ssx3_game_view_controller_reset(f->game.views->controllers[i],f->game.players->tick);if(e)goto out;
   e=ssx3_game_view_update(f->game.views->owned_views[i]);if(e)goto out;
   int32_t listener=-1;e=ssx3_player_speech_listener(f->game.views,f->game.players->humans[i]->motion.position,
    f->game.process->player.script_listener_range,&listener);if(e)goto out;
   if(listener<0){e=ENODATA;goto out;}
  }
  f->stage="Sound28 real finish producer after camera refresh";
  struct ssx3_player_reset_services reset={0};int completed=0;
  e=ssx3_player_manager_course_reset_inputs(f->game.players,&reset);if(e)goto out;
  e=ssx3_sound_player_finish_step(f->sound,f->game.players->humans[0],&reset,&completed);
  if(e||!completed){if(!e)e=EBUSY;if(f->sound->finish_operation.stage){int x=ssx3_sound_player_finish_abort(f->sound);if(!e)e=x;}goto out;}
 }
 f->stage="Sound28 positive finish MIDI current Human listeners";
 for(unsigned i=0;i<(getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")?1u:2u);i++){
  struct ssx3_world_audio_group *g=&f->sound->events.event_groups->groups[i];
  if(g->profile!=2||g->action!=3||g->midi_handle<0||!g->midi_monitor||g->midi_monitor->mode!=2){
   fprintf(stderr,"SOUND28_MIDI_STOP listener=%u profile=%d action=%d handle=%d monitor=%p\n",i,g->profile,g->action,g->midi_handle,(void *)g->midi_monitor);e=EIO;goto out;}
 }
 fprintf(stderr,"SOUND28_FINISH_MIDI_PASS actual_authored_finish_caller_two_live_listeners_profile2_MIDI_handles_monitors\n");
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")){e=sound28_pause_midi(f);if(!e)e=sound28_pause_transition(f);if(e)goto out;}
 if(!getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE"))e=threshold28_case(f);
out:
 if(opened){
  if(!e)f->stage="Sound28 actual group callbacks MIDI readers and position loans retirement";
  int consumed=0;double deadline=active_draw_time()+5.0;
  do{
   int x=ssx3_sound_event_owner_close_groups(&f->sound->events,&consumed);
   if(consumed){if(!e)e=x;break;}
   if(x!=EBUSY&&x!=EAGAIN){if(!e)e=x?x:EIO;break;}
   x=active_draw_pump(f);if(x){if(!e)e=x;break;}
   if(active_draw_time()>deadline){if(!e)e=ETIMEDOUT;break;}
  }while(!consumed);
 }
 if(!e&&!getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE"))fprintf(stderr,"SOUND28_IMMEDIATE_PASS real_rank_finish_MIDI_threshold_speech_partial_errors_abort_reuse_and_enclosing_group_retirement\n");
 return e;
}
