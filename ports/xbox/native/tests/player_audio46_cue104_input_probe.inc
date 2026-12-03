struct audio46_cue104_voice {int count,slot,handle,playing,pcm,retired;};
struct audio46_cue104_input_watch {
 int expected,old_count,count,positive,decays,trick_input,authored_score;
 unsigned voice_count;struct audio46_cue104_voice voice[2];
 unsigned input_samples,trick_frames,tweak_frames,action_mask,control_mask; int last_action,last_tweak,port;
 unsigned channel_masks[4];
 float maximum,last_intensity;
};

static int audio46_cue104_sample(struct player_speech_fixture *f,struct audio46_cue104_input_watch *w)
{
 struct ssx3_native_sound_context *s=f->sound;
 int e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 for(unsigned i=0;i<w->voice_count;i++){
  struct audio46_cue104_voice *seen=&w->voice[i];if(seen->retired)continue;
  struct ssx3_sound_bank_monitor *m=&s->inherited.monitors[seen->slot];
  if(m->mode!=1||m->handle!=seen->handle)seen->retired=1;
  else {
   struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(s->process->device.tick.pool,(uint32_t)seen->handle);
   if(v&&v->mixer_ready&&v->voice.codec==10&&v->source_amplitude>0.0f&&v->rate[0].source_position>0){
    seen->playing=1;
    for(unsigned j=0;j<28;j++)if(isfinite(v->voice.channel[0].pending[j])&&v->voice.channel[0].pending[j]!=0.0f)seen->pcm=1;
   }
  }
 }
 int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);return e?e:unlock;
}

static int audio46_cue104_before_sound(struct player_speech_fixture *f,struct audio46_cue104_input_watch *w)
{
 struct ssx3_player *p=f->game.players->humans[0];struct ssx3_native_sound_context *s=f->sound;
 if(!p||!p->view_icon_class||!p->animation_events_enabled||!p->metrics||!p->metrics->hud||
    p->metrics->hud_count<=6||!p->metrics->hud[6].timing_initialized)return ENODATA;
 if(!p->input||!p->input->actions||!p->input->controls)return ENODATA;
 w->port=-1;
 for(unsigned i=0;i<4;i++)if(f->game.process->frontend->actions->controller_slots[i]==p->input)w->port=(int)i;
 if(w->port<0)return ENODATA;
 for(unsigned port=0;port<4;port++){
  const struct ssx3_native_game_controls *row=ssx3_native_process_input_controls(f->game.process->frontend->actions->input,port);
  if(!row)return ENODATA;
  for(int i=0;i<row->count&&i<24;i++)if(row->controls[i].active)w->channel_masks[port]|=1u<<i;
 }
 for(int i=0;i<p->input->controls->count&&i<16;i++)if(p->input->controls->controls[i].active)w->control_mask|=1u<<i;
 w->last_action=-1;w->last_tweak=0;
 if(p->physics.submode==5){
  if(!ssx3_native_action_test(p->input->actions,p->input->controls,0x15,&w->last_tweak))return EIO;
  if(w->last_tweak)++w->tweak_frames;
  for(unsigned action=0x1f;action<=0x2d;action++){
   int pressed=0;if(!ssx3_native_action_test(p->input->actions,p->input->controls,action,&pressed))return EIO;
   if(pressed){w->action_mask|=1u<<(action-0x1f);if(w->last_action<0)w->last_action=(int)(action-0x1f);}
  }
  if(w->last_action>=0){w->trick_input=1;++w->trick_frames;}
 }
 if(w->trick_input&&ssx3_native_original_compare_f32(p->metrics->trick.score,0.0f)==SSX3_NUM_GREATER)w->authored_score=1;
 float value=p->effect_intensity_35c;
 if(w->authored_score&&!w->positive&&ssx3_native_original_compare_f32(value,0.0f)==SSX3_NUM_GREATER){
  w->positive=1;fprintf(stderr,"AUDIO46_CUE104_CHARGE_READY intensity=%g score=%g\n",(double)value,(double)p->metrics->trick.score);fflush(stderr);
 }
 if(ssx3_native_original_compare_f32(value,w->maximum)==SSX3_NUM_GREATER)w->maximum=value;
 if(w->positive&&ssx3_native_original_compare_f32(value,w->last_intensity)==SSX3_NUM_LESS)++w->decays;
 w->last_intensity=value;
 float doubled=ssx3_native_original_add_f32(value,value);
 w->count=ssx3_native_original_floor_i32_f32(doubled);w->old_count=s->player_metric_count_5bb4[0];
 int32_t replay=f->game.replay->state;
 enum ssx3_numeric_order contact=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 w->expected=(replay==0||replay>=10)&&w->count>0&&(uint32_t)w->count==(uint32_t)w->old_count-1u&&
  w->count<=12&&(!(w->count&1)||w->count<=4)&&
  (contact==SSX3_NUM_LESS||contact==SSX3_NUM_UNORDERED)&&
  !(f->game.process->camera.frame_flags&1u)&&f->game.state_service.current==4;
 return 0;
}

static int audio46_cue104_after_sound(struct player_speech_fixture *f,struct audio46_cue104_input_watch *w)
{
 if(!w->expected||!w->positive||w->voice_count>=2)return 0;
 struct ssx3_native_sound_context *s=f->sound;
 if(s->player_metric_count_5bb4[0]!=w->count)return EIO;
 int e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)return e;
 int found_slot=-1,found_handle=-1;
 for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&s->inherited.monitors[i];
  if(m->mode==1&&m->instrument==104&&m->handle>=0&&
     m->bank_slot==s->inherited.effects.states[0].bank_slot&&
     m->volume_control==&s->settings.values[9].effective){
   int known=0;for(unsigned j=0;j<w->voice_count;j++)if(w->voice[j].handle==m->handle)known=1;
   if(known)continue;if(found_slot>=0){e=EIO;break;}found_slot=(int)i;found_handle=m->handle;
  }
 }
 if(!e&&found_slot<0)e=ENODATA;
 if(!e&&w->voice_count&&w->count>=w->voice[0].count)e=EIO;
 if(!e){struct audio46_cue104_voice *seen=&w->voice[w->voice_count++];
  seen->slot=found_slot;seen->handle=found_handle;seen->count=w->count;
  fprintf(stderr,"AUDIO46_CUE104_VOICE index=%u count=%d slot=%d handle=%d\n",w->voice_count-1,seen->count,seen->slot,seen->handle);
 }
 int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(!e)e=unlock;
 return e;
}
