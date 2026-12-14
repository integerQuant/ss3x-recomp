static int sound28_career_clock(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;
 struct ssx3_character_process *c=f->inputs.characters;
 struct ssx3_player_manager *m=f->game.players;
 const int32_t events[]={0x20e5,0x212d,0x20cf};
 for(unsigned i=0;i<3;i++){int done=0,e=ssx3_sound_speech_clear_mapping(&s->speech,0,events[i],&done);if(e||!done)return e?e:EBUSY;}
 f->stage="Sound28 career actual music before startup clock";
 int e=0,music_done=0;double music_deadline=active_draw_time()+10.0;
 do{
  e=ssx3_sound_gameplay_start_music(s,36,&music_done);
  if(music_done||(e!=EBUSY&&e!=EAGAIN))break;
  int x=active_draw_pump(f);if(x)return x;if(active_draw_time()>music_deadline)return ETIMEDOUT;
 }while(!music_done);
 if(e||!music_done)return e?e:EBUSY;
 if(!s->music.current_sequence||!s->music.current_sequence->song||s->music.current_sequence->song->sed_value<0){
  fprintf(stderr,"SOUND28_CLOCK_MUSIC_STOP song=%d sed=%d\n",s->music.current_song,
   s->music.current_sequence&&s->music.current_sequence->song?s->music.current_sequence->song->sed_value:-2);return ENODATA;
 }
 f->stage="Sound28 career actual progress snapshot and startup clock";
 e=ssx3_sound_gameplay_events_snapshot(s,&f->game);if(e)return e;
 int32_t profile;uint32_t slot=c->active_selections[0];int available=0,native=0;
 if(slot>=6||!ssx3_character_selected_category(c,0,&profile)||profile<0||profile>=3)return ENODATA;
 int32_t character=c->selections[slot].character;
 if(character<0||character>=10||!ssx3_game_services_peak_available(s->process->services,(unsigned)profile,(unsigned)character,1,&available,&native))return native?native:ENODATA;
 if(!available||!s->gameplay_events.course_snapshot[0]||s->finish_dj.initial_pending){
  fprintf(stderr,"SOUND28_CLOCK_ELIGIBILITY_STOP available=%d snapshot0=%u initial=%u profile=%d character=%d progress=%x\n",
   available,s->gameplay_events.course_snapshot[0],s->finish_dj.initial_pending,profile,character,c->profiles[profile][character].progress[2]);return ENODATA;
 }
 unsigned loans=m->sound_start_borrowers;int done=0;
 e=ssx3_sound_gameplay_events_begin_tail(s,&done);if(e||!done)return e?e:EBUSY;
 double deadline=active_draw_time()+8.0;
 for(;;){
  e=active_draw_pump(f);if(e)return e;int status=0;e=ssx3_sound_gameplay_events_status(s,&status);if(e||status)return e?e:status;
  e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)return e;
  int pending=s->speech.pending_actions[9]&&s->startgate_speech_sent;
  e=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)return e;
  if(pending)break;if(active_draw_time()>deadline){
   fprintf(stderr,"SOUND28_CLOCK_STOP ticks=%u registered=%u pause=%u publication=%d pending9=%u sent=%u snapshot0=%u sed=%d audio=%d\n",
    s->inherited.clock.ticks,s->inherited.clock.registered,s->inherited.clock.pause_selector,
    s->inherited.clock.publication&&s->inherited.clock.publication->current==&s->inherited.clock,
    s->speech.pending_actions[9],s->startgate_speech_sent,s->gameplay_events.course_snapshot[0],
    s->music.current_sequence->song->sed_value,atomic_load(&s->process->device.tick.error));return ETIMEDOUT;
  }
 }
 if(s->gameplay_events.course_snapshot[0]||!sound28_summary_mapping(s,0x20e5))return EIO;
 f->stage="Sound28 actual startup timer pending9 and53A3 consumers";
 e=ssx3_sound_finish_dispatch_pending(s);if(e)return e;
 if(s->speech.pending_actions[9]||!s->startgate_speech_sent||!sound28_summary_mapping(s,0x212d))return EIO;
 e=sound28_summary_wait(f);if(e)return e;
 if(!sound28_summary_mapping(s,0x20cf)||s->startgate_speech_sent||m->sound_start_borrowers!=loans)return EIO;
 e=sound28_summary_drain(f);if(e)return e;
 for(unsigned i=0;i<3;i++){done=0;e=ssx3_sound_speech_clear_mapping(&s->speech,0,events[i],&done);if(e||!done)return e?e:EBUSY;}
 fprintf(stderr,"SOUND28_CLOCK_PASS real_progress_snapshot_2ms_callback_pending9_212D_53A3_20CF_scheduler_cleanup\n");return 0;
}
static int sound28_career_arrivals(struct player_speech_fixture *f,unsigned round)
{
 struct ssx3_player_manager *m=f->game.players;
 const struct ssx3_player_track_data *d=&f->game.process->ai_paths.data;
 const struct ssx3_player_track_path *path=NULL;const struct ssx3_player_track_region *region=NULL;
 for(size_t i=0;i<d->secondary_count&&!region;i++)for(size_t j=0;j<d->secondary[i].region_count;j++)
  if(d->secondary[i].regions[j].kind==1){path=&d->secondary[i];region=&path->regions[j];break;}
 if(!region||m->player_count!=6||m->human_count!=2||!m->players[0]->metrics)return ENODATA;
 float position[4];int e=ssx3_player_track_point(path,ssx3_native_original_sub_f32(path->length,region->begin),position,NULL);if(e)return e;
 uint32_t a=f->sound->finish_summary.stat120_total,b=f->sound->finish_summary.stat10c_total;
 for(unsigned i=0;i<2;i++){
  f->stage="Sound28 career independent real Human finish and accumulator write";
  for(unsigned step=0;step<63&&m->humans[i]->contact_elapsed_4d0<0.0f;step++){
   e=career_awards28_frame(f,(int)i,position);if(e)return e;
  }
  if(m->humans[i]->contact_elapsed_4d0<0.0f)return EIO;
  struct ssx3_player *selected=NULL;
  e=ssx3_sound_select_player(m,f->game.replay->state,(int32_t)i,&selected);if(e)return e;
  if(selected==m->humans[i]){
   if(round==1)a=b=0;
   a+=m->players[0]->metrics->statistics.wipeout_secondary;
   b+=m->players[0]->metrics->statistics.source_10c;
  }
  if(f->sound->finish_summary.stat120_total!=a||f->sound->finish_summary.stat10c_total!=b){
   fprintf(stderr,"SOUND28_CAREER_ACCUMULATOR_STOP round=%u human=%u actual=%u/%u expected=%u/%u replay=%d\n",round,i,
    f->sound->finish_summary.stat120_total,f->sound->finish_summary.stat10c_total,a,b,f->game.replay->state);return EIO;
  }
 }
 return 0;
}
static int sound28_career_clear(struct ssx3_native_sound_context *s)
{
 const int32_t events[]={0x2102,0x212e,0x212f};
 for(unsigned i=0;i<3;i++){
  int done=0,e=ssx3_sound_speech_clear_mapping(&s->speech,0,events[i],&done);
  if(e||!done)return e?e:EBUSY;
 }
 return 0;
}
static int sound28_career_consume(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player_manager *m=f->game.players;
 struct ssx3_scene_setting_actor *settings=&f->world.parent.settings;
 if(!m||m->player_count!=6||!m->players[0]||!settings->world||!s->finish_dj.initialized||
    !s->finish_summary.active||!s->finish_summary.perfect||s->finish_summary.course!=0||
    s->finish_summary.rank!=f->game.process->game_mode.ranks[0])return ENODATA;
 int32_t a,b;memcpy(&a,&s->finish_summary.stat120_total,4);memcpy(&b,&s->finish_summary.stat10c_total,4);
 if(s->finish_summary.rank!=0&&a<5&&b<27)return ENODATA;
 for(unsigned i=0;i<13;i++)if(s->speech.pending_actions[i])return EBUSY;
 if(s->startgate_speech_sent||s->finish_dispatch.error||s->finish_dispatch.active)return EBUSY;
 struct ssx3_player *p=m->players[0];float position[4];memcpy(position,p->motion.position,sizeof position);
 uint32_t layer=settings->world->current_layer;unsigned loans=m->sound_start_borrowers;int e=0;
 f->stage="Sound28 career actual summary scene14 preparation";
 if(!ssx3_scene_setting_actor_select(settings,1)){e=ENODATA;goto out;}
 e=sound28_career_clear(s);if(e)goto out;
 e=sound28_summary_clear_cues(s);if(e)goto out;
 e=sound28_summary_move(f,p,14);if(e)goto out;
 e=ssx3_sound_finish_dispatch_pending(s);if(e)goto out;
 e=sound28_summary_wait(f);if(e)goto out;
 e=sound28_summary_drain(f);if(e)goto out;
 e=sound28_summary_clear_cues(s);if(e)goto out;
 if(!s->finish_summary.active||!s->finish_summary.perfect){e=EIO;goto out;}
 f->stage="Sound28 career real marker13 summary consumer";
 e=sound28_summary_move(f,p,13);if(e)goto out;
 if(!s->speech.pending_actions[3]){e=EIO;goto out;}
 e=ssx3_sound_finish_dispatch_pending(s);if(e)goto out;
 if(s->finish_summary.active||s->finish_summary.perfect||s->speech.pending_actions[3]||
    m->sound_start_borrowers!=loans||(uint32_t)s->finish_summary.last_type>=3){e=EIO;goto out;}
 const int32_t events[]={0x2102,0x212e,0x212f};
 int32_t event=events[s->finish_summary.last_type];int found=0;
 if(!sound28_summary_mapping(s,event)){e=EIO;goto out;}
 for(unsigned i=0;i<16;i++){
  struct ssx3_speech_pending_event *q=&s->process->speech_schedule.pending[i];
  if(q->active&&q->request.event_id==(UINT32_C(0x01000000)|(uint32_t)event))found=1;
 }
 if(!found){e=ENODATA;goto out;}
 e=sound28_summary_wait(f);if(e)goto out;
 e=sound28_summary_drain(f);if(e)goto out;
 e=sound28_career_clear(s);if(e)goto out;
 fprintf(stderr,"SOUND28_CAREER_CONSUME_PASS actual_three_round_summary rank=%d stats=%d/%d cue=%x authentic_marker13_scheduler\n",
  s->finish_summary.rank,a,b,event);

out:
 if(s->finish_dispatch.error){int done=0,x=ssx3_sound_finish_dispatch_cancel(s,&done);
  if(!done){int y=sound28_summary_reload(f);if(!y)x=ssx3_sound_finish_dispatch_cancel(s,&done);else x=y;}
  if(!done&&!e)e=x?x:EBUSY;
 }
 float delta[4];for(unsigned i=0;i<4;i++)delta[i]=ssx3_native_original_sub_f32(position[i],p->motion.position[i]);
 int x=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=x;
 if(!ssx3_scene_setting_actor_select(settings,layer)&&!e)e=EIO;
 ssx3_scene_setting_world_invalidate_queries(settings->world);
 return e;
}
static int sound28_career_probe(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_game_services_owner *services=f->sound->process->services;struct ssx3_character_process *characters=f->inputs.characters;
 if(!m||!characters||m->human_count!=2||m->player_count!=2||m->computer_count||mode->selection.session!=1)return ENODATA;
 struct ssx3_game_mode_selection saved=mode->selection;struct ssx3_character_selection selected[6];
 for(unsigned i=0;i<6;i++){unsigned k=characters->active_selections[i];if(k>=6)return ERANGE;selected[i]=f->inputs.service_data->current_selections[k];}
 size_t tail=sizeof(struct ssx3_character_settings)-offsetof(struct ssx3_character_settings,enabled);
 unsigned char *profiles=malloc(30*tail);if(!profiles)return ENOMEM;
 struct ssx3_menu_asset_identifier (*equipment)[0x20d]=malloc(30*sizeof *equipment);
 if(!equipment){free(profiles);return ENOMEM;}
 for(unsigned i=0;i<30;i++){
  struct ssx3_character_settings *p=&characters->profiles[i/10][i%10];
  memcpy(profiles+i*tail,(unsigned char *)p+offsetof(struct ssx3_character_settings,enabled),tail);
  memcpy(equipment[i],p->equipment.entries,sizeof equipment[i]);
 }
 int e=0,native=0,accepted=0;unsigned loans=f->game.player_borrowers;
 int32_t old_state=m->state,old_ranking=m->ranking_kind;uint8_t old_selector=m->state_flag_15;
 float gain=f->sound->settings.values[2].requested;
 f->stage="Sound28 career actual Race session category event variant";
 if(!ssx3_game_services_mode_category(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_mode_event(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_mode_variant(services,4,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto out;}
 e=computer28_human_controllers(f);if(e)goto out;
 e=ssx3_game_mode_select_race(mode,0,m,services,characters,f->inputs.service_data);if(e)goto out;
 e=computer28_load_four(f);if(e)goto out;
 e=computer28_course_reset(f);if(e)goto out;
 ssx3_sound_settings_fade(&f->sound->settings,8,1.0f,0.0f);
 e=finish28_race_case(f,0,0,0);
out:
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(m->frame.active&&!e)e=x?x:EBUSY;}
 if(m->course_reset_stage){int x=ssx3_player_manager_cancel_course_reset(m);if(m->course_reset_stage&&!e)e=x?x:EBUSY;}
 if(m->phase_construct.kind){int x=ssx3_player_manager_cancel_phase_construction(m);if(m->phase_construct.kind&&!e)e=x?x:EBUSY;}
 if(m->computer_count){int x=rival28_retire_computers(f);if(!e)e=x;if(m->computer_count&&!e)e=EBUSY;}
 if(m->frame.active||m->course_reset_stage||m->phase_construct.kind||m->computer_count){free(equipment);free(profiles);return e?e:EBUSY;}
 ssx3_player_manager_set_state(m,old_state);m->state_flag_15=old_selector;
 {int x=ssx3_player_manager_set_ranking(m,old_ranking);if(!e)e=x;}
 for(unsigned i=0;i<30;i++){
  struct ssx3_character_settings *p=&characters->profiles[i/10][i%10];
  if(memcmp(p->equipment.entries,equipment[i],sizeof equipment[i])){
   enum ssx3_bolt_result x=ssx3_bolt_equipment_restore_entries(&p->equipment,equipment[i],0x20d);
   if(x!=SSX3_BOLT_OK&&!e)e=EIO;
  }
  memcpy((unsigned char *)p+offsetof(struct ssx3_character_settings,enabled),profiles+i*tail,tail);
 }
 free(equipment);free(profiles);
 for(unsigned i=0;i<6;i++){int x=color27_selection(services,i,selected[i].character,selected[i].variant);if(!e)e=x;}
 if(!ssx3_game_services_mode_session(services,saved.session,&native)&&!e)e=native?native:EIO;
 if((!ssx3_game_services_mode_category(services,saved.category,&accepted,&native)||!accepted)&&!e)e=native?native:ENODATA;
 if(!ssx3_game_services_mode_event(services,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 if(mode->selection.event!=saved.event&&!e)e=EIO;
 if(!ssx3_game_services_mode_course(services,saved.course,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if((!ssx3_game_services_mode_variant(services,saved.variant,&accepted,&native)||!accepted)&&!e)e=native?native:ENODATA;
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)&&!e)e=native?native:EIO;
 if(m->human_count==2){int x=computer28_human_controllers(f);if(!e)e=x;}
 ssx3_sound_settings_fade(&f->sound->settings,8,gain,0.0f);
 if(!e&&(m->player_count!=2||m->computer_count||f->game.player_borrowers!=loans))e=EIO;
 if(!e)fprintf(stderr,"SOUND28_CAREER_RETIRE_PASS real_four_Computer_retirement selection_profile_restore\n");
 return e;
}
