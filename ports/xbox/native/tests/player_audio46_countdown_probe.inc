#include "player_audio46_cue104_input_probe.inc"
#include "native_player_manager_frame.h"
#include "native_sound_player_special.h"

struct audio46_countdown_watch {
 int pending,slot,handle,playing,pcm,retired,timer_slot;uint32_t due;
};

static int audio46_countdown_observe(struct player_speech_fixture *f,struct audio46_countdown_watch *w)
{
 struct ssx3_native_sound_context *s=f->sound;
 struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;
 int e=ssx3_native_audio_actor_lock(actor);if(e)return e;
 int pending=0;
 for(unsigned i=0;i<48;i++){
  struct ssx3_sound_clock_entry *entry=&s->inherited.clock.entries[i];
  if(entry->active&&entry->callback==ssx3_sound_player_delayed_cue&&entry->target==s&&
     entry->selector==450&&entry->payload[0]==0&&entry->payload[1]==78&&
     entry->payload[2]==127&&entry->payload[3]==0&&entry->payload_owner==&s->settings.values[9].effective){
   uint32_t due=s->inherited.clock.ticks*10u+(uint32_t)entry->remaining;
   if(w->timer_slot<0){w->timer_slot=(int)i;w->due=due;}
   else if(w->timer_slot!=(int)i||w->due!=due){e=EIO;break;}
   ++pending;
  }
 }
 if(pending>1)e=EIO;
 w->pending=pending;
 if(w->slot>=0){
  struct ssx3_sound_bank_monitor *m=&s->inherited.monitors[w->slot];
  if(m->mode!=1||m->handle!=w->handle)w->retired=1;
 }
 if(!w->retired)for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&s->inherited.monitors[i];
  if(m->mode!=1||m->instrument!=78||m->handle<0||m->bank_slot!=s->inherited.effects.states[0].bank_slot||
     m->volume_control!=&s->settings.values[9].effective)continue;
  if(w->slot<0){w->slot=(int)i;w->handle=m->handle;}
  if(w->slot!=(int)i||w->handle!=m->handle){e=EIO;break;}
  struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(s->process->device.tick.pool,(uint32_t)m->handle);
  if(voice&&voice->mixer_ready&&voice->voice.codec==10&&voice->source_amplitude>0.0f&&voice->rate[0].source_position>0){
   w->playing=1;
   for(unsigned j=0;j<28;j++)if(isfinite(voice->voice.channel[0].pending[j])&&voice->voice.channel[0].pending[j]!=0.0f)w->pcm=1;
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(actor);return e?e:unlock;
}

struct audio46_contact_watch {
 unsigned active,entered,exited,pcm,gain_changed,music_on,music_off;
 float last_gain,backend_gain;int32_t handle,backend_handle;unsigned backend_seen,backend_gain_changes;
};
static int audio46_contact_observe(struct player_speech_fixture *f,struct audio46_contact_watch *w,int frame)
{
 struct ssx3_native_sound_context *s=f->sound;
 int e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 unsigned active=f->game.process->gameplay_sound_active==1,steady=frame&&active&&w->active;
 if(frame){
  if(active&&!w->active){++w->entered;
   if(!s->gameplay_monitor_enabled_540c)e=EIO;
   if(s->music.current_sequence&&s->music.current_sequence->flag_4c)++w->music_on;
  }
  if(!active&&w->active){++w->exited;
   if(s->gameplay_monitor_enabled_540c)e=EIO;
   if(!s->music.current_sequence||!s->music.current_sequence->flag_4c)++w->music_off;
  }
  if(active&&w->active&&ssx3_native_original_compare_f32(s->gameplay_monitor_counter_5408,w->last_gain)!=SSX3_NUM_EQUAL)++w->gain_changed;
  w->active=active;w->last_gain=s->gameplay_monitor_counter_5408;
 }
 for(unsigned i=0;!e&&i<64;i++){
  struct ssx3_sound_bank_monitor *m=&s->inherited.monitors[i];
  if(m->mode!=1||m->instrument!=32||m->volume_control!=&s->gameplay_monitor_counter_5408)continue;
  if(!active||m->close_on_end||m->bank_slot!=s->inherited.effects.states[0].bank_slot){e=EIO;break;}
  if(m->handle<0)continue;
  struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(s->process->device.tick.pool,(uint32_t)m->handle);
  if(voice&&voice->mixer_ready&&voice->voice.codec==10&&voice->source_amplitude>0.0f&&voice->rate[0].source_position>0){
   if(steady&&w->backend_seen&&w->backend_handle==m->handle&&ssx3_native_original_compare_f32(voice->source_amplitude,w->backend_gain)!=SSX3_NUM_EQUAL)++w->backend_gain_changes;
   w->backend_seen=1;w->backend_handle=m->handle;w->backend_gain=voice->source_amplitude;
   for(unsigned j=0;j<28;j++)if(isfinite(voice->voice.channel[0].pending[j])&&voice->voice.channel[0].pending[j]!=0.0f){w->pcm=1;w->handle=m->handle;}
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return e?e:unlock;
}

static int audio46_countdown_paths(struct player_speech_fixture *f,int restore)
{
 unsigned char *bytes=NULL;size_t size=0;int e=0;FILE *file=NULL;
 if(restore){
  if(!f->original_track||!f->original_track_size)return ENODATA;
  size=f->original_track_size;bytes=malloc(size);if(!bytes)return ENOMEM;
  memcpy(bytes,f->original_track,size);
 }else{
  const char *name=getenv("SSX3_NATIVE_TEST_THRESHOLD28_PATH");if(!name||!*name)return ENODATA;
  file=fopen(name,"rb");if(!file)return errno?errno:EIO;
  if(fseek(file,0,SEEK_END)){e=EIO;goto done;}
  long n=ftell(file);if(n<=0||fseek(file,0,SEEK_SET)){e=EIO;goto done;}
  size=(size_t)n;bytes=malloc(size);if(!bytes){e=ENOMEM;goto done;}
  if(fread(bytes,1,size,file)!=size){e=EIO;goto done;}
 }
 e=ssx3_ai_paths_replace(&f->game.process->ai_paths,f->game.players,&f->game.process->player,&bytes,size);
done:
 free(bytes);if(file&&fclose(file)&&!e)e=EIO;
 return e;
}

static int audio46_countdown_wscript(struct player_speech_fixture *f,double deadline)
{
 struct ssx3_wscript_process *w=&f->world_scripts;
 if(w->event_count<0)return EINVAL;
 if(!w->event_count&&!w->mission_frame.active&&!w->frame_transition&&!w->frame_transition_stage)return 0;
 for(;;){
  int e=ssx3_wscript_process_frame(w,&f->world.parent.grid.world);
  if(e!=EBUSY||(!w->vm_continuation&&
     !(w->frame_transition==1&&w->frame_transition_stage==2&&f->sound->challenge_sound.stage&&!f->sound->challenge_sound.error)))return e;
  e=active_draw_pump(f);if(e)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}

static int audio46_countdown_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_player_manager *m=g->players;
 struct ssx3_native_sound_context *s=f->sound;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;
 struct ssx3_game_services_owner *services=s->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct audio46_countdown_watch watch[2]={{.slot=-1,.handle=-1,.timer_slot=-1},{.slot=-1,.handle=-1,.timer_slot=-1}};
 const char *stage="admission";
 int e=0,native=0,accepted=0,changed=0,completed=0,paths_changed=0;
 int rule_changed=0;uint32_t saved_rule4=0;
 int32_t handler=-1,current=0,round=0,elapsed=0;uint8_t fb=0,fa=0;
 unsigned windows=0,duplicates[2]={0,0},frames=0;
 struct audio46_contact_watch contact_watch={.handle=-1};
 const char *cue104=getenv("SSX3_NATIVE_TEST_AUDIO46_CUE104");
 int cue104_scope=cue104&&!strcmp(cue104,"1");
 struct audio46_cue104_input_watch cue104_watch={0};
 if(!m||m->human_count!=2||!g->actor_registry||!g->course||!g->course_input||!g->ui||
    !g->replay||!f->world_scripts.map_process||!s->inherited.monitors||!s->inherited.effects.count||
    s->inherited.effects.states[0].state!=1||g->state_service.current!=4||m->state!=5||m->frame.active)return ENODATA;
 if(cue104_scope){
  const char *input=getenv("SSX3_NATIVE_TEST_HUD47_INPUT");
  const char *origin=getenv("SSX3_NATIVE_TEST_INPUT_ORIGIN");
  if(!input||strcmp(input,"1")||!origin||strcmp(origin,"uinput"))return EINVAL;
  e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
  for(unsigned i=0;i<64;i++)if(s->inherited.monitors[i].mode==1&&s->inherited.monitors[i].instrument==104)e=EBUSY;
  {int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(!e)e=unlock;}
  if(e)return e;
 }
 if(saved.session!=1||saved.category!=3||saved.event!=1||
    strcmp(mode->map_catalog.course_section[5],"ASS1"))return ENODATA;
 if(!m->humans[0]||!m->humans[0]->metrics||!m->humans[0]->metrics->hud||
    m->humans[0]->metrics->hud_count<=6||!m->humans[0]->metrics->hud[6].timing_initialized)return ENODATA;
 e=ssx3_game_mode_selected_handler(mode,&handler);if(e)return e;if(handler!=0)return ENODATA;
 e=audio46_countdown_observe(f,&watch[0]);if(e)return e;
 if(watch[0].pending||watch[0].slot>=0)return EBUSY;
 if(cue104_scope){
 stage="authored Snow Jam race selection";changed=1;
 if(!ssx3_game_services_mode_category(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_mode_event(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto done;}
 e=ssx3_game_mode_select_race(mode,0,m,services,f->inputs.characters,f->inputs.service_data);if(e)goto done;
 e=ssx3_game_mode_selected_handler(mode,&handler);if(e)goto done;
 e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto done;
 if(handler!=1||fa||mode->selection.session!=1||mode->selection.category!=0||mode->selection.event!=0||mode->selection.course!=0){e=ENODATA;goto done;}
 fprintf(stderr,"AUDIO46_CUE104_RACE_READY handler1 original_SnowJam_race method_boundary no_countdown_timer\n");
 }
 if(!cue104_scope){
 stage="authored ASS1 path rebind";
 unsigned char *prior_path_backing=f->game.process->ai_paths.backing;
 e=audio46_countdown_paths(f,0);paths_changed=f->game.process->ai_paths.replacing||f->game.process->ai_paths.backing!=prior_path_backing;
 if(e)goto done;
 stage="event5 selection";changed=1;
 if(!ssx3_game_services_mode_category(services,6,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_mode_event(services,5,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_mode_course(services,5,&native)){e=native?native:EIO;goto done;}
 if(!ssx3_game_services_mode_variant(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto done;}
 e=ssx3_game_mode_select_challenge(mode,services,f->inputs.characters,f->inputs.service_data);if(e)goto done;
 e=ssx3_game_mode_selected_handler(mode,&handler);if(e)goto done;
 e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto done;
 if(handler!=6||!fa||elapsed!=5400||m->state_ticks!=0){e=ENODATA;goto done;}
 }
 if(cue104_scope){
  struct ssx3_frontend_rules *rules=&g->process->frontend->frontend_rules;
  saved_rule4=ssx3_frontend_rules_get(rules,4);
  if(saved_rule4>1||ssx3_frontend_rules_get(rules,5)){e=ENODATA;goto done;}
  stage="original Unlimited Boost rule4";rule_changed=1;e=audio46_meter_rules(f,1);if(e)goto done;
  for(int32_t i=0;i<m->human_count;i++)if(!m->humans[i]||m->humans[i]->effect_value_370!=0||
     !ssx3_native_float_equal(m->humans[i]->effect_scalar_364,1.0f)||!m->humans[i]->effect_value_ad4){e=ENODATA;goto done;}
  fprintf(stderr,"AUDIO46_CUE104_RULE4_READY original_UnlimitedBoost_human_rules actual_landing_gain_required\n");
 }
 if(g->replay->state!=0&&g->replay->state<10){e=ENODATA;goto done;}
 if(g->process->frontend->frontend_rules.flags&(1u<<9)){e=ENODATA;goto done;}
 uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);
 double deadline=active_draw_time()+120.0;
 if(cue104_scope){for(int i=0;i<m->human_count;i++){struct ssx3_player *p=m->humans[i];
  if(p)fprintf(stderr,"AUDIO46_FINISH_INITIAL player=%d elapsed=%g mode=%d submode=%d effect=%d regions=%u remaining=%g previous=%g\n",i,(double)p->contact_elapsed_4d0,p->physics.mode,p->physics.submode,p->effect_owner_active,p->reset.value_5fc,(double)p->track.course_remaining,(double)p->track.course_remaining_previous);
 }}
 if(cue104_scope){fprintf(stderr,"AUDIO46_CUE104_INPUT_READY real_uinput live_State4 original_mode=%d/%d/%d/%d original_BAM_paths=1 use_game_controls_to_earn_charge\n",saved.session,saved.category,saved.event,saved.course);fflush(stderr);}
 while(cue104_scope?(cue104_watch.voice_count<2||!cue104_watch.voice[0].retired||!cue104_watch.voice[1].retired||(windows&&!watch[windows-1].retired)):(windows<2||!watch[1].retired)){
  stage="pump";e=active_draw_pump(f);if(e)goto done;
  e=atomic_load(&s->process->device.tick.error);if(e)goto done;
  if(cue104_scope&&cue104_watch.voice_count){stage="cue104 voice";e=audio46_cue104_sample(f,&cue104_watch);if(e)goto done;}
  if(contact_watch.entered&&!contact_watch.pcm){stage="contact voice";e=audio46_contact_observe(f,&contact_watch,0);if(e)goto done;}
  if(windows&&(!cue104_scope||!watch[windows-1].retired)){stage="voice";e=audio46_countdown_observe(f,&watch[windows-1]);if(e)goto done;}
  uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
  if(now!=tick){
   tick=now;
   if(!g->process->frontend->actions||!g->process->frontend->actions->input){e=ENODATA;goto done;}
   int input_delivered=ssx3_native_process_input_consume(g->process->frontend->actions->input);
   if(cue104_scope&&!input_delivered){if(active_draw_time()>deadline){stage="fresh input snapshot";e=ETIMEDOUT;goto done;}continue;}
   if(cue104_scope)++cue104_watch.input_samples;
   stage="WScript";e=audio46_countdown_wscript(f,deadline);if(e)goto done;
   stage="Manager frame";
   struct ssx3_player_track_region region_before[2][12];unsigned region_count_before[2]={0,0};
   if(cue104_scope)for(int i=0;i<m->human_count&&i<2;i++){struct ssx3_player *p=m->humans[i];
    if(p&&p->reset.value_5fc<=12){region_count_before[i]=p->reset.value_5fc;memcpy(region_before[i],p->track.course_regions,region_count_before[i]*sizeof region_before[i][0]);}
   }
   float elapsed_before[2]={-1.0f,-1.0f};
   if(cue104_scope)for(int i=0;i<m->human_count&&i<2;i++)if(m->humans[i])elapsed_before[i]=m->humans[i]->contact_elapsed_4d0;
   int32_t before=m->state_ticks;completed=0;
   struct ssx3_player *observed=cue104_scope?m->humans[0]:NULL;
   int old_mode=observed?observed->physics.mode:-1,old_submode=observed?observed->physics.submode:-1;
   struct ssx3_player_contact_physics *old_contact=observed?observed->contact_physics:NULL;
   int old_contact_state=old_contact?old_contact->state:-1;
   float old_depth=old_contact?old_contact->depth:0,old_reference=old_contact?old_contact->depth_reference:0;
   float old_450=observed?observed->reset.value_450:0,old_454=observed?observed->reset.value_454:0;
   do{
    e=ssx3_player_manager_frame(m,&completed);
    if(e==EBUSY&&!m->frame.error&&!completed){e=active_draw_pump(f);if(e)goto done;}
    else break;
    if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
   }while(!completed);
   if(e||!completed){if(!e)e=EIO;goto done;}
   if(cue104_scope)for(int i=0;i<m->human_count&&i<2;i++){struct ssx3_player *p=m->humans[i];
    if(p&&((elapsed_before[i]<0.0f&&p->contact_elapsed_4d0>=0.0f)||m->state!=5))
     fprintf(stderr,"AUDIO46_FINISH_CHANGE frame=%u player=%d before=%g after=%g mode=%d submode=%d recovery_phase=%d effect=%d regions=%u remaining=%g previous=%g manager=%d ticks=%d pending=%d\n",frames+1,i,(double)elapsed_before[i],(double)p->contact_elapsed_4d0,p->physics.mode,p->physics.submode,p->physics.contact_recovery_phase,p->effect_owner_active,p->reset.value_5fc,(double)p->track.course_remaining,(double)p->track.course_remaining_previous,m->state,m->state_ticks,g->state_service.pending);
   }
   if(cue104_scope)for(int i=0;i<m->human_count&&i<2;i++){struct ssx3_player *p=m->humans[i];
    if(p&&elapsed_before[i]<0.0f&&p->contact_elapsed_4d0>=0.0f){int32_t hc=0,hr=0,he=0;uint8_t hb=0,ha=0;
     int herror=ssx3_game_mode_hud_state(mode,&hc,&hr,&hb,&he,&ha);
     fprintf(stderr,"AUDIO46_FINISH_CAUSE player=%d frame=%u disqualified=%u icon=%u hud_error=%d hud_current=%d round=%d flag_a=%u elapsed=%d flag_b=%u rules=%x gain_mode=%u gain_mask=%x gain_enabled=%x reserve=%g old_regions=%u\n",i,frames+1,p->score_disqualified_4e0,p->view_icon_class,herror,hc,hr,ha,he,hb,g->process->frontend->frontend_rules.flags,p->effect_value_370,p->effect_value_ad0,p->effect_value_ad4,(double)p->effect_scalar_364,region_count_before[i]);
     for(unsigned j=0;j<region_count_before[i];j++){const struct ssx3_player_track_region *r=&region_before[i][j];fprintf(stderr,"AUDIO46_FINISH_OLD_REGION player=%d kind=%d value=%d begin=%g end=%g\n",i,r->kind,r->value,(double)r->begin,(double)r->end);}
    }
   }
   if(m->state!=5||m->frame.active||m->state_ticks!=before+1){e=ENODATA;goto done;}
   ++frames;
   if(observed&&observed->physics.mode==3&&observed->physics.submode==9&&(old_mode!=3||old_submode!=9)){
    struct ssx3_player_contact_physics *contact=observed->contact_physics;
    fprintf(stderr,"AUDIO46_CUE104_RECOVERY frames=%u before_mode=%d before_submode=%d before_contact=%d before_depth=%g before_reference=%g before_450=%g before_454=%g after_contact=%d after_depth=%g after_reference=%g after_450=%g after_454=%g triggered=%u position=%g,%g,%g score=%g reserve=%g\n",frames,old_mode,old_submode,old_contact_state,(double)old_depth,(double)old_reference,(double)old_450,(double)old_454,contact?contact->state:-1,contact?(double)contact->depth:0.0,contact?(double)contact->depth_reference:0.0,(double)observed->reset.value_450,(double)observed->reset.value_454,(unsigned)observed->physics.recovery.triggered,(double)observed->motion.position[0],(double)observed->motion.position[1],(double)observed->motion.position[2],(double)observed->metrics->trick.score,(double)observed->effect_scalar_364);
   }
   if(cue104_scope){stage="cue104 real Player intensity";e=audio46_cue104_before_sound(f,&cue104_watch);if(e)goto done;
    if(frames%30u==0||old_mode!=observed->physics.mode||old_submode!=observed->physics.submode){struct ssx3_player *p=m->humans[0];
     struct ssx3_menu_animation_owner *animation=p->load_prefix.animation.animation;
     uint64_t events=animation&&animation->lists&&animation->lists[2].head?animation->lists[2].head->event_active:0;
     unsigned selection=animation?animation->current[2]:UINT32_MAX;
     fprintf(stderr,"AUDIO46_INPUT_CHANNELS monotonic=%.6f frames=%u masks=%x,%x,%x,%x\n",active_draw_time(),frames,cue104_watch.channel_masks[0],cue104_watch.channel_masks[1],cue104_watch.channel_masks[2],cue104_watch.channel_masks[3]);
     for(unsigned channel=0;channel<4;channel++){
      const struct ssx3_native_game_controls *row=ssx3_native_process_input_controls(g->process->frontend->actions->input,channel);
      if(!row){e=ENODATA;stage="cue104 channel query";goto done;}
      fprintf(stderr,"AUDIO46_INPUT_CHANNEL frames=%u port=%u count=%d values=",frames,channel,row->count);
      for(int i=0;i<row->count&&i<24;i++)fprintf(stderr,"%s%g",i?",":"",(double)row->controls[i].value);fprintf(stderr,"\n");
     }
     const struct ssx3_native_game_controls *controls=p->input->controls;
     fprintf(stderr,"AUDIO46_CUE104_CONTROLS port=%d count=%d active_mask=%x action_mask=%x values=",cue104_watch.port,controls->count,cue104_watch.control_mask,cue104_watch.action_mask);
     for(int i=0;i<controls->count&&i<24;i++)fprintf(stderr,"%s%g",i?",":"",(double)controls->controls[i].value);fprintf(stderr,"\n");
     fprintf(stderr,"AUDIO46_CUE104_PROGRESS frames=%u intensity=%g reserve=%g mode=%d submode=%d score=%g height=%g vertical=%g samples=%u action=%d tweak=%d action_frames=%u tweak_frames=%u replay=%d rotation=%d trick_phase=%d animation=%u events=%llx\n",frames,(double)p->effect_intensity_35c,(double)p->effect_scalar_364,p->physics.mode,p->physics.submode,(double)p->metrics->trick.score,(double)p->motion.position[2],(double)p->velocity[2],cue104_watch.input_samples,cue104_watch.last_action,cue104_watch.last_tweak,cue104_watch.trick_frames,cue104_watch.tweak_frames,g->replay->state,p->physics.rotation_pose.selection,p->physics.rotation_pose.trick_phase,selection,(unsigned long long)events);fflush(stderr);}}
   stage="Sound frame";
   do{
    e=ssx3_native_sound_context_update_initial(s);
    if(e==EBUSY&&s->source_update_active){e=active_draw_pump(f);if(e)goto done;}
    else break;
    if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
   }while(1);
   if(e)goto done;
   if(cue104_scope){stage="cue104 Sound observation";e=audio46_cue104_after_sound(f,&cue104_watch);if(e)goto done;}
   stage="contact effects";e=audio46_contact_observe(f,&contact_watch,1);if(e)goto done;
   int32_t remaining=s->race_clock_previous_5c3c;
   if(!cue104_scope&&((remaining==10&&windows==0)||(remaining==8&&windows==1))){
    if(windows&&(!watch[0].playing||!watch[0].pcm||!watch[0].retired||!duplicates[0])){e=EIO;goto done;}
    stage="scheduled 450ms";e=audio46_countdown_observe(f,&watch[windows]);if(e)goto done;
    if(watch[windows].pending!=1||watch[windows].slot>=0){e=EIO;goto done;}
    ++windows;
   }else if(!cue104_scope&&windows&&remaining==(windows==1?10:8)){
    stage="duplicate suppression";e=audio46_countdown_observe(f,&watch[windows-1]);if(e)goto done;
    if(watch[windows-1].pending==1)++duplicates[windows-1];
   }
  }
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
  struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){e=errno;goto done;}
 }
 if(cue104_scope){
  if(!cue104_watch.trick_input||!cue104_watch.authored_score||!cue104_watch.positive||!cue104_watch.decays||cue104_watch.voice_count!=2||!cue104_watch.voice[0].playing||!cue104_watch.voice[0].pcm||!cue104_watch.voice[0].retired||!cue104_watch.voice[1].playing||!cue104_watch.voice[1].pcm||!cue104_watch.voice[1].retired||cue104_watch.voice[0].handle==cue104_watch.voice[1].handle){e=EIO;goto done;}
 }else if(!watch[1].playing||!watch[1].pcm||!duplicates[1]||watch[0].handle==watch[1].handle){e=EIO;goto done;}
 fprintf(stderr,"AUDIO46_CONTACT_OBSERVED entry=%u exit=%u decoded32=%u gain_updates=%u live_gain_updates=%u flag4c_on=%u off=%u last_decoded_handle=%d\n",contact_watch.entered,contact_watch.exited,contact_watch.pcm,contact_watch.gain_changed,contact_watch.backend_gain_changes,contact_watch.music_on,contact_watch.music_off,contact_watch.handle);
done:
 if(e&&cue104_scope)fprintf(stderr,"AUDIO46_CUE104_STOP stage=%s error=%d intensity=%g maximum=%g positive=%d trick_input=%d trick_frames=%u tweak_frames=%u samples=%u port=%d control_mask=%x action_mask=%x authored_score=%d decays=%d prior=%d count=%d expected=%d voice=%d pcm=%d retired=%d\n",stage,e,(double)cue104_watch.last_intensity,(double)cue104_watch.maximum,cue104_watch.positive,cue104_watch.trick_input,cue104_watch.trick_frames,cue104_watch.tweak_frames,cue104_watch.input_samples,cue104_watch.port,cue104_watch.control_mask,cue104_watch.action_mask,cue104_watch.authored_score,cue104_watch.decays,cue104_watch.old_count,cue104_watch.count,cue104_watch.expected,cue104_watch.voice_count?cue104_watch.voice[0].handle:-1,cue104_watch.voice[0].pcm,cue104_watch.voice[0].retired);
 if(e&&cue104_scope&&m->state3_physics_effects.active&&m->state3_physics_effects.phase==0&&
    m->state3_physics_effects.index<m->state3_physics_effects.count){
  unsigned index=m->state3_physics_effects.index;struct ssx3_player *r=m->state3_physics_effects.roster[index];
  if(r){struct ssx3_player_board_trail *trail=&r->physics.effects.board_trail;
   struct ssx3_menu_animation_owner *animation=r->load_prefix.animation.animation;
   struct ssx3_menu_mesh_scene *scene=r->scene_lifetime?ssx3_menu_scene_lifetime_scene(r->scene_lifetime):NULL;
   int cur=trail->cursor,valid=cur>=0&&cur<64;unsigned prev=valid?((unsigned)cur+63u)&63u:0;
   unsigned prior=(prev+63u)&63u,older=(prior+63u)&63u;
   fprintf(stderr,"AUDIO46_TRAIL_CHILD player=%d roster=%u mode=%d submode=%d flags=%u/%u/%u/%u board_state=%d surface=%d pose_override=%u anim=%d lists=%d current2=%u head2=%d scene=%d scaled_pose=%d pose_count=%zu bones=%d/%d/%d/%d/%d\n",
    r->selection_index,index,r->physics.mode,r->physics.submode,r->effect_owner_active,r->effect_flag_a87,r->effect_flag_aac,r->effect_flag_aad,
    r->physics.board.state,r->surface_material_index,(unsigned)r->pose_override,animation!=NULL,animation&&animation->lists,
    animation?animation->current[2]:0,animation&&animation->lists&&animation->lists[2].head!=NULL,
    scene!=NULL,scene&&scene->scaled_pose!=NULL,scene?scene->pose_count:0,r->load_prefix.binding.board_child,
    r->load_prefix.binding.left_hand,r->load_prefix.binding.right_hand,r->load_prefix.binding.left_foot,r->load_prefix.binding.right_foot);
   fprintf(stderr,"AUDIO46_TRAIL_HISTORY allocated=%d/%d/%d mode=%d cursor=%d used=%d cooldown=%d slots=%u/%u/%u/%u lane0=%u/%u/%u/%u lane1=%u/%u/%u/%u\n",
    trail->positions!=NULL,trail->colors!=NULL,trail->coordinates!=NULL,trail->mode,cur,trail->used,trail->distance_cooldown,
    valid?(unsigned)cur:0,prev,prior,older,valid?trail->position_written[0][cur]:0,trail->position_written[0][prev],
    trail->position_written[0][prior],trail->position_written[0][older],valid?trail->position_written[1][cur]:0,
    trail->position_written[1][prev],trail->position_written[1][prior],trail->position_written[1][older]);
  }
 }
 if(e&&cue104_scope&&m->state3_post_effects.query_active){
  unsigned qs=0,qi=0;struct ssx3_sound_spatial_value qv={0};int qe=ssx3_sound_gameplay_query_snapshot(s,&qs,&qi,&qv);
  fprintf(stderr,"AUDIO46_SOUND_QUERY_FAILURE snapshot=%d stage=%u index=%u first=%d/%d second=%d/%d old_kind=%d old_value=%d pending=%u output=%d playlist_enabled=%u playlist=%u sequence=%d countdown=%u/%d music_state=%d\n",qe,qs,qi,qv.first[0],qv.first[1],qv.second[0],qv.second[1],s->spatial_music_kind_5e20,s->spatial_music_value_5e24,s->spatial_music_pending_5e2c,s->settings.output_mode,s->music.playlist_enabled,s->music.active_playlist,s->music.current_sequence!=NULL,s->countdown_one.stage,s->countdown_one.error,s->gameplay_music_state_601c);
 }
 if(e&&cue104_scope){
  unsigned ci=m->state3_course_progress.index;struct ssx3_player *r=ci<m->frame.count?m->frame.roster[ci]:NULL;
  struct ssx3_grid_object *impact=r?r->impact_publication.contact.object:NULL;struct ssx3_grid_actor *actor=impact?impact->actor:NULL;
  fprintf(stderr,"AUDIO46_MANAGER_CHILD top=%u/%d physics=%u/%u/%u/%d spark=%u/%u/%d wake=%u/%u/%d post=%u/%u/%u/%d effect=%u/%u/%d course=%u/%u/%u/%u/%u/%d pose=%u/%u/%d animation=%u/%u/%d control=%u/%u/%d input=%u/%u/%d preframe=%u/%u/%u/%d prefix=%u/%d\n",
   m->state3_through_physics_effects.stage,m->state3_through_physics_effects.error,
   m->state3_physics_effects.active,m->state3_physics_effects.phase,m->state3_physics_effects.index,m->state3_physics_effects.error,
   m->state3_spark_frame.stage,m->state3_spark_frame.index,m->state3_spark_frame.error,
   m->state3_wake_frame.stage,m->state3_wake_frame.index,m->state3_wake_frame.error,
   m->state3_post_effects.stage,m->state3_post_effects.index,m->state3_post_effects.query_active,m->state3_post_effects.error,
   m->state3_effect_frame.stage,m->state3_effect_frame.index,m->state3_effect_frame.error,
   m->state3_course_progress.stage,ci,m->state3_course_progress.region_index,m->state3_course_progress.threshold_index,m->state3_course_progress.finish_stage,m->state3_course_progress.error,
   m->state3_pose_frame.stage,m->state3_pose_frame.index,m->state3_pose_frame.error,
   m->state3_animation.stage,m->state3_animation.index,m->state3_animation.error,
   m->state3_control.stage,m->state3_control.index,m->state3_control.error,
   m->state3_input.stage,m->state3_input.index,m->state3_input.error,
   m->state3_preframe.stage,m->state3_preframe.index,m->state3_preframe.phase,m->state3_preframe.error,m->state3_prefix_stage,m->state3_prefix_error);
  fprintf(stderr,"AUDIO46_MANAGER_CHILD_OWNERS roster_count=%u player=%d path=%d impact=%d impact_handle=%08x actor=%d class=%d actor_bound=%d scripts_event_count=%d selected=%d native67_error=%d current_object=%d current_impact=%d current_contact=%d vm=%zu\n",
   m->frame.count,r?r->selection_index:-1,r&&r->track.course_path!=NULL,impact!=NULL,impact?impact->draw.lighting_subject.handle:0,
   actor?(int)actor->kind:-1,actor?(int)actor->source_class:-1,actor?(int)actor->bound:0,
   f->world_scripts.event_count,f->world_scripts.selected_player,f->world_scripts.native67_error,f->world_scripts.current_object!=NULL,
   f->world_scripts.current_impact!=NULL,f->world_scripts.current_contact!=NULL,f->world_scripts.vm_depth);
 }
 if(e){
  struct ssx3_player *player=m->humans[0];struct ssx3_player_contact_physics *contact=player?player->contact_physics:NULL;
  fprintf(stderr,"AUDIO46_COUNTDOWN_STOP stage=%s error=%d manager=%u/%u/%u/%d state=%d ticks=%d sound=%u/%u/%u/%d player_mode=%d contact=%d depth=%g reference=%g scalar9c=%g windows=%u pending=%d/%d voice=%d/%d pcm=%d/%d retired=%d/%d\n",stage,e,m->frame.stage,m->frame.phase,m->frame.index,m->frame.error,m->state,m->state_ticks,s->source_update_active,s->source_update_phase,s->gameplay_frame_phase,s->gameplay_frame_error,player?player->physics.mode:-1,contact?contact->state:-1,contact?(double)contact->depth:0.0,contact?(double)contact->depth_reference:0.0,contact?(double)contact->scalar_9c:0.0,windows,watch[0].pending,watch[1].pending,watch[0].handle,watch[1].handle,watch[0].pcm,watch[1].pcm,watch[0].retired,watch[1].retired);
 }
 if(f->world_scripts.mission_frame.active||f->world_scripts.frame_transition_error||f->world_scripts.frame_transition_stage){
  int x=ssx3_wscript_process_frame_abort(&f->world_scripts);
  if(f->world_scripts.mission_frame.active||f->world_scripts.frame_transition_stage){fprintf(stderr,"AUDIO46_COUNTDOWN_RETAINED wscript_abort=%d first=%d\n",x,e);_Exit(1);}if(!e)e=x;
 }
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(m->frame.active){fprintf(stderr,"AUDIO46_COUNTDOWN_RETAINED manager_abort=%d first=%d\n",x,e);_Exit(1);}if(!e)e=x;}
 if(changed&&e){
  int other=0,ours=0,x=ssx3_native_audio_actor_lock(s->inherited.clock.actor);
  if(!x){for(unsigned i=0;i<48;i++){struct ssx3_sound_clock_entry *entry=&s->inherited.clock.entries[i];
    if(!entry->active||entry->callback!=ssx3_sound_player_delayed_cue||entry->target!=s)continue;
    if(entry->selector==450&&entry->payload[1]==78&&entry->payload_owner==&s->settings.values[9].effective)++ours;else ++other;
   }
   x=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);
  }
  if(x||(ours&&other)){fprintf(stderr,"AUDIO46_COUNTDOWN_RETAINED cue_ownership=%d/%d error=%d first=%d\n",ours,other,x,e);_Exit(1);}
  if(ours){int canceled=0;x=ssx3_sound_clock_cancel_callback_attempt(&s->inherited.clock,ssx3_sound_player_delayed_cue,s,&canceled);
   if(!canceled){fprintf(stderr,"AUDIO46_COUNTDOWN_RETAINED cue_cancel=%d first=%d\n",x,e);_Exit(1);}}
 }
 if(rule_changed){stage="restore original rule4";int x=audio46_meter_rules(f,saved_rule4);if(!e)e=x;}
 if(changed){
  stage="restore original mode and handler0";int x=0;
  if(!ssx3_game_services_mode_session(services,saved.session,&native))x=native?native:EIO;
  if(!x&&(!ssx3_game_services_mode_category(services,saved.category,&accepted,&native)||!accepted))x=native?native:ENODATA;
  if(!x&&!ssx3_game_services_mode_event(services,saved.event,&accepted,&native))x=native?native:EIO;
  if(!x&&!ssx3_game_services_mode_course(services,saved.course,&native))x=native?native:EIO;
  if(!x&&(!ssx3_game_services_mode_variant(services,saved.variant,&accepted,&native)||!accepted))x=native?native:ENODATA;
  if(!x){ssx3_game_mode_selection_set_base(&mode->selection,saved.base);if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))x=native?native:EIO;}
  if(!x)x=ssx3_game_mode_select_handler0(mode,saved.event,m,services,f->inputs.characters,f->inputs.service_data);
  if(!e)e=x;
 }
 if(paths_changed){
  stage="restore original path graph";int x=0;
  if(f->game.process->ai_paths.replacing)x=ssx3_ai_paths_continue(&f->game.process->ai_paths);
  if(!x)x=audio46_countdown_paths(f,1);
  if(x||f->game.process->ai_paths.replacing){fprintf(stderr,"AUDIO46_COUNTDOWN_RETAINED path_rebind=%d first=%d\n",x,e);_Exit(1);}
 }
 if(f->world_scripts.event_count>0){int x=audio46_countdown_wscript(f,active_draw_time()+10.0);if(!e)e=x;
  if(f->world_scripts.mission_frame.active||f->world_scripts.frame_transition_stage){fprintf(stderr,"AUDIO46_COUNTDOWN_RETAINED wscript_cleanup=%d first=%d\n",x,e);_Exit(1);}}

 if(e)fprintf(stderr,"AUDIO46_COUNTDOWN_CLEANUP_STOP site=%s error=%d changed=%d paths=%d manager_frames=%u\n",stage,e,changed,paths_changed,frames);
 else if(cue104_scope)fprintf(stderr,"AUDIO46_CUE104_PASS real_uinput actual_Player_charge_and_decay counts=%d/%d voices=%d/%d two_nonzero_pcm_retired original_rule4_component method_boundary_state4 original_BAM_path_collision_component\n",cue104_watch.voice[0].count,cue104_watch.voice[1].count,cue104_watch.voice[0].handle,cue104_watch.voice[1].handle);
 else fprintf(stderr,"AUDIO46_COUNTDOWN_PASS handler6 course5 elapsed5400 manager_frames=%u remainder10_8 real450ms_cues two_live_nonzero_pcm_voices retired duplicate_suppression method_boundary_state4 ASS1_path_BAM_collision_component\n",frames);
 return e;
}
