#include "scene/settings/setting_actor.h"
#include "scene/settings/setting_map.h"
#include "audio/world/sound_spatial.h"

static int sound28_summary_leaf(const struct ssx3_scene_setting_map_node *node,int32_t record,
 uint32_t x,uint32_t y,uint32_t width,unsigned depth,uint32_t point[2])
{
 if(!node||depth>15)return 0;
 if(!node->branch){if(node->value.index!=record)return 0;point[0]=x+width/2;point[1]=y+width/2;return 1;}
 if(width<2)return 0;
 width/=2;
 for(unsigned i=0;i<4;i++)if(sound28_summary_leaf(node->value.child[i],record,
  x+((i>>1)&1u)*width,y+(i&1u)*width,width,depth+1,point))return 1;
 return 0;
}
static int sound28_summary_move(struct player_speech_fixture *f,struct ssx3_player *p,int32_t value)
{
 struct ssx3_scene_setting_world *world=f->world.light_settings;
 if(!world||world->current_layer>=world->layer_count)return ENODATA;
 struct ssx3_scene_setting_world_layer *layer=&world->layers[world->current_layer];
 if(layer->kind!=3||!layer->channels||layer->channel_capacity<2||!layer->channels[0])return ENODATA;
 struct ssx3_scene_setting_asset *asset=layer->channels[0];
 const struct ssx3_scene_setting_map *map=asset->layer.map;
 if(!map||!map->root||map->scale<=0.0f)return ENODATA;
 for(size_t i=0;i<asset->record_count;i++){
  const struct ssx3_scene_setting_record *record=&asset->records[i];uint32_t point[2];
  if(record->kind||!record->valid||record->sound_pair[0]||record->sound_pair[1]!=value)continue;
  if(!sound28_summary_leaf(map->root,(int32_t)i,0,0,32768,0,point))continue;
  float target[2],delta[4]={0};
  for(unsigned j=0;j<2;j++){
   target[j]=ssx3_native_original_add_f32(map->origin[j],ssx3_native_original_div_f32((float)point[j],map->scale));
   delta[j]=ssx3_native_original_sub_f32(target[j],p->motion.position[j]);
  }
  if(ssx3_scene_setting_map_lookup(map,target[0],target[1])!=(int32_t)i)return EDOM;
  int e=ssx3_player_motion_displace(&p->motion,delta);if(e)return e;
  ssx3_scene_setting_world_invalidate_queries(world);
  int consumed=0;e=ssx3_sound_gameplay_query_player(f->sound,p,&consumed);
  if(e||!consumed){fprintf(stderr,"SOUND28_SCENE_QUERY_STOP value=%d error=%d consumed=%d marker=%d tuple=%d/%d loans=%u\n",
   value,e,consumed,f->sound->gameplay_marker_5e4c,f->sound->spatial_music_kind_5e20,f->sound->spatial_music_value_5e24,f->game.players->sound_start_borrowers);return e?e:EBUSY;}
  return 0;
 }
 return ENODATA;
}
static int sound28_summary_mapping(struct ssx3_native_sound_context *s,int32_t event)
{
 for(unsigned i=0;i<10;i++)if(s->speech.timers[i].active&&s->speech.timers[i].event==event)return 1;
 return 0;
}
static int sound28_summary_clear_cues(struct ssx3_native_sound_context *s)
{
 const int32_t events[2]={0x20cc,0x20e6};
 for(unsigned i=0;i<2;i++){
  int done=0;int e=ssx3_sound_speech_clear_mapping(&s->speech,0,events[i],&done);
  if(e||!done){fprintf(stderr,"SOUND28_SUMMARY_CLEAR_STOP event=%x error=%d done=%d\n",events[i],e,done);return e?e:EBUSY;}
 }
 return 0;
}
static int sound28_summary_wait(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;double deadline=active_draw_time()+8.0;
 for(;;){
  int e=atomic_load(&s->process->device.tick.error);if(e)return e;
  e=ssx3_sound_speech_update_initial(&s->speech,&s->process->speech_schedule,
   &s->process->speech_banks,&ssx3_process_speech_selection_flag);if(e)return e;
  int pending=0;for(unsigned i=0;i<13;i++)pending|=s->speech.pending_actions[i];
  if(!pending&&!s->startgate_speech_sent)return 0;
  e=active_draw_pump(f);if(e)return e;
  if(active_draw_time()>deadline){
   int ready=0;int check=ssx3_sound_speech_voice_ready(&s->speech,0,&ready);
   fprintf(stderr,"SOUND28_SUMMARY_WAIT_STOP ready=%d/%d pending=",ready,check);
   for(unsigned i=0;i<13;i++)fprintf(stderr,"%u",s->speech.pending_actions[i]);
   fprintf(stderr," sed=%u selected=%u requests=%u\n",s->startgate_speech_sent,
    s->process->speech_schedule.dispatch.selected_count,s->process->speech_schedule.dispatch.request_count);return ETIMEDOUT;
  }
 }
}
static int sound28_summary_reload(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_game_configuration *config=NULL;int native=0;
 if(!ssx3_game_services_configuration(s->process->services,&config,&native)||!config)return native?native:ENODATA;
 uint32_t flags=config->current.flags;unsigned language=(flags>>22)&7u;int e=0;
 double deadline=active_draw_time()+8.0;
 for(unsigned pass=0;pass<2;pass++){
  config->current.flags=pass?flags:(flags&~(7u<<22))|((language==1?0u:1u)<<22);
  do{e=ssx3_native_sound_context_reload_language(s);if(e!=EBUSY&&e!=EAGAIN)break;
   int pump=active_draw_pump(f);if(pump){e=pump;break;}if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
  }while(1);
  if(e){fprintf(stderr,"SOUND28_SUMMARY_RELOAD_STOP pass=%u error=%d phase=%u active=%u language=%d flags=%08x actor=%d audio=%d depth=%d\n",
   pass,e,s->speech_reload_phase,s->speech_reload_active,s->language,config->current.flags,
   atomic_load(&s->process->callbacks->error),atomic_load(&s->process->device.tick.error),s->inherited.context.depth);break;}
 }
 config->current.flags=flags;return e;
}
static int sound28_summary_drain(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_speech_schedule *schedule=&s->process->speech_schedule;
 for(unsigned i=0;i<17;i++){
  int32_t count=0;int e=ssx3_sound_speech_process_group_zero(&s->speech,schedule,&s->process->speech_banks,
   &ssx3_process_speech_selection_flag,&count);if(e)return e;
  int done=0;double deadline=active_draw_time()+3.0;
  do{e=ssx3_sound_speech_reset_voice_zero(&s->speech,&done);if(done||(e!=EBUSY&&e!=EAGAIN))break;
   e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
  }while(!done);
  if(e||!done){fprintf(stderr,"SOUND28_SUMMARY_RESET_STOP error=%d done=%d\n",e,done);return e?e:EBUSY;}
  int slot=-1;e=ssx3_speech_schedule_select(schedule,0,&slot);if(e)return e;
  if(slot<0&&!schedule->dispatch.selected_count)return 0;
 }
 return EBUSY;
}
static int sound28_summary_dispatch_failure(struct player_speech_fixture *f,struct ssx3_player *player)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player_manager *m=f->game.players;
 struct ssx3_speech_schedule *schedule=&s->process->speech_schedule;
 unsigned loans=m->sound_start_borrowers;int32_t depth=s->inherited.context.depth;
 f->stage="Sound28 summary real scene cue prefetch before context capacity failure";
 int e=sound28_summary_move(f,player,14);if(e)return e;
 e=ssx3_sound_finish_dispatch_pending(s);if(e)return e;
 struct ssx3_speech_request queued_request={0};
 for(unsigned i=0;i<16;i++)if(schedule->pending[i].active&&schedule->pending[i].request.event_id==UINT32_C(0x010020cc))queued_request=schedule->pending[i].request;
 int selected=0;e=ssx3_speech_prefetch_initial(schedule,&s->process->speech_banks,0,&selected);if(e)return e;
 if(!selected||!schedule->dispatch.request_count){
  fprintf(stderr,"SOUND28_SUMMARY_ELIGIBILITY_STOP selected=%d requests=%u group=%d course=%d event=%08x parameters=%d/%d/%d banks=%zu\n",
   selected,schedule->dispatch.request_count,schedule->dispatch.group,f->game.process->game_mode.selection.course,queued_request.event_id,
   queued_request.parameters[0],queued_request.parameters[1],queued_request.parameters[2],s->process->speech_banks.count);return ENODATA;
 }
 f->stage="Sound28 summary actual full context and DJ nested voice failure";
 while(s->inherited.context.depth<3){e=ssx3_sound_context_push(&s->inherited.context);if(e)return e;}
 e=sound28_summary_move(f,player,13);if(e)goto out;
 e=ssx3_sound_finish_dispatch_pending(s);
 if(e!=EINVAL||s->finish_dispatch.error!=EINVAL||m->sound_start_borrowers!=loans+1||!s->speech.play_in_progress){
  fprintf(stderr,"SOUND28_SUMMARY_FAILURE_STOP error=%d cached=%d loans=%u/%u play=%u requests=%u\n",e,s->finish_dispatch.error,
   m->sound_start_borrowers,loans,s->speech.play_in_progress,schedule->dispatch.request_count);e=EIO;goto out;
 }
 fprintf(stderr,"SOUND28_SUMMARY_CAPACITY_STATE actor=%d audio=%d bank=%d record=%u\n",
  atomic_load(&s->process->callbacks->error),atomic_load(&s->process->device.tick.error),schedule->dispatch.requests[0].bank_slot,schedule->dispatch.requests[0].record);
 struct ssx3_game_random random=*s->process->random;
 int cached=ssx3_sound_finish_dispatch_pending(s),reset=ssx3_player_reset(player,&f->reset),views=ssx3_native_gameplay_close_views(&f->game);
 if(cached!=EINVAL||memcmp(&random,s->process->random,sizeof random)||reset!=EBUSY||views!=EBUSY){
  fprintf(stderr,"SOUND28_SUMMARY_OWNERSHIP_STOP cached=%d reset=%d views=%d RNG=%d loans=%u\n",
   cached,reset,views,memcmp(&random,s->process->random,sizeof random),m->sound_start_borrowers);e=EIO;goto out;}
 while(s->inherited.context.depth>depth){int x=ssx3_sound_context_pop(&s->inherited.context);if(x)return x;}
 int done=0;e=ssx3_sound_finish_dispatch_cancel(s,&done);
 if(e!=EBUSY||done||schedule->dispatch.held_bank||m->sound_start_borrowers!=loans+1){
  fprintf(stderr,"SOUND28_SUMMARY_CANCEL_STOP error=%d done=%d bank=%d loans=%u/%u\n",e,done,
   schedule->dispatch.held_bank!=NULL,m->sound_start_borrowers,loans);e=EIO;goto out;}
 f->stage="Sound28 summary failed voice actual retirement and language reload";
 e=sound28_summary_reload(f);if(e)goto out;
 done=0;e=ssx3_sound_finish_dispatch_cancel(s,&done);
 if(e!=EINVAL||!done||s->finish_dispatch.error||m->sound_start_borrowers!=loans){e=EIO;goto out;}
 e=0;
 fprintf(stderr,"SOUND28_SUMMARY_ABORT_PASS authentic_scene_DJ_real_voice_capacity_failure_cached_RNG_Manager_loan_bank_release_voice_join_abort\n");
out:
 while(s->inherited.context.depth>depth){int x=ssx3_sound_context_pop(&s->inherited.context);if(x)return x;}
 if(e)return e;
 e=sound28_summary_clear_cues(s);if(e)return e;
 f->stage="Sound28 summary fresh authored query after failed-voice retirement";
 e=sound28_summary_move(f,player,15);if(e)return e;
 e=ssx3_sound_finish_dispatch_pending(s);if(e)return e;
 e=sound28_summary_wait(f);if(e)return e;
 if(!sound28_summary_mapping(s,0x20cc)||!sound28_summary_mapping(s,0x20e6)||m->sound_start_borrowers!=loans)return EIO;
 f->stage="Sound28 summary actual scheduler drain and voice stop";
 e=sound28_summary_drain(f);if(e)return e;
 e=sound28_summary_clear_cues(s);if(e)return e;
 fprintf(stderr,"SOUND28_SUMMARY_REUSE_PASS fresh_authored_query_after_actual_voice_retirement\n");return 0;
}
static int player_sound28_summary_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player_manager *m=f->game.players;
 struct ssx3_scene_setting_actor *settings=&f->world.parent.settings;
 if(!settings->world||settings->count<=1||!settings->slots[1].opened||!f->game.replay||!f->game.views)return ENODATA;
 if(s->settings.output_mode!=0&&s->settings.output_mode!=1&&s->settings.output_mode!=3)return ENOTSUP;
 uint32_t old_layer=settings->world->current_layer;unsigned loans=m->sound_start_borrowers;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;int32_t old_course=mode->selection.course,composite=-1;
 for(int32_t i=0;i<23;i++)if(mode->map_catalog.course_id[i]==17){composite=i;break;}
 if(composite<0||(mode->selection.event>=6&&mode->selection.event<=11))return ENODATA;
 struct ssx3_player *player=NULL;int e=ssx3_sound_select_player(m,f->game.replay->state,-1,&player);
 if(e||!player)return e?e:ENODATA;
 float position[4];memcpy(position,player->motion.position,sizeof position);
 float gain=s->settings.values[2].requested;int32_t depth=s->inherited.context.depth;
 f->stage="Sound28 summary actual setting layer and authored scene regions";
 if(!ssx3_scene_setting_actor_select(settings,1))return ENODATA;
 int native=0;
 if(!ssx3_game_services_mode_course(s->process->services,composite,&native)){e=native?native:EIO;goto out;}
 ssx3_sound_settings_fade(&s->settings,8,1.0f,0.0f);
 e=sound28_summary_dispatch_failure(f,player);if(e)goto out;
 const int32_t markers[3]={14,15,16};
 for(unsigned pass=0;pass<3;pass++){
  int32_t marker=markers[pass];e=sound28_summary_move(f,player,marker);if(e)goto out;
  if(s->gameplay_marker_5e4c!=marker||s->spatial_music_kind_5e20||s->spatial_music_value_5e24!=marker||
     !s->speech.pending_actions[5]||!s->speech.pending_actions[0]||s->finish_dj.scene_value!=marker){e=EIO;goto out;}
  f->stage="Sound28 summary real 20CC scene consumer then speech update priority";
  e=ssx3_sound_finish_dispatch_pending(s);if(e)goto out;
  if(s->speech.pending_actions[5]||!s->speech.pending_actions[0]||!sound28_summary_mapping(s,0x20cc)){e=EIO;goto out;}
  int found=0;
  for(unsigned i=0;i<16;i++){
   struct ssx3_speech_pending_event *v=&s->process->speech_schedule.pending[i];
   if(v->active&&v->request.event_id==UINT32_C(0x010020cc)&&v->request.parameter_count==3&&v->request.parameters[2]==3&&
      v->request.parameters[1]==(marker==14?1:marker==15?64:512))found=1;
  }
  if(!found){e=ENODATA;goto out;}
  e=sound28_summary_wait(f);if(e)goto out;
  if(!sound28_summary_mapping(s,0x20e6)||m->sound_start_borrowers!=loans){e=EIO;goto out;}
  e=sound28_summary_drain(f);if(e)goto out;
  e=sound28_summary_clear_cues(s);if(e)goto out;
  fprintf(stderr,"SOUND28_SCENE_PASS marker=%d actual_BAM_setting_World_load_quadtree_Player_query_20CC_20E6_priority\n",marker);
 }
 f->stage="Sound28 summary authored scene17 group47 query and speech";
 int32_t course18=-1;
 for(int32_t i=0;i<23;i++)if(mode->map_catalog.course_id[i]==18){course18=i;break;}
 if(course18<0||settings->count<=12||!settings->slots[12].opened||
    !ssx3_scene_setting_actor_select(settings,12)){e=ENODATA;goto out;}
 if(!ssx3_game_services_mode_course(s->process->services,course18,&native)){e=native?native:EIO;goto out;}
 e=sound28_summary_move(f,player,17);if(e)goto out;
 if(s->gameplay_marker_5e4c!=17||s->spatial_music_kind_5e20||s->spatial_music_value_5e24!=17||
    !s->speech.pending_actions[5]||!s->speech.pending_actions[0]||s->finish_dj.scene_value!=17){e=EIO;goto out;}
 e=ssx3_sound_finish_dispatch_pending(s);if(e)goto out;
 if(s->speech.pending_actions[5]||!s->speech.pending_actions[0]||!sound28_summary_mapping(s,0x20cc)){e=EIO;goto out;}
 int found17=0;
 for(unsigned i=0;i<16;i++){
  struct ssx3_speech_pending_event *v=&s->process->speech_schedule.pending[i];
  if(v->active&&v->request.event_id==UINT32_C(0x010020cc)&&v->request.parameter_count==3&&
     v->request.parameters[1]==4096&&v->request.parameters[2]==3)found17=1;
 }
 if(!found17){e=ENODATA;goto out;}
 e=sound28_summary_wait(f);if(e)goto out;
 if(!sound28_summary_mapping(s,0x20e6)||m->sound_start_borrowers!=loans){e=EIO;goto out;}
 e=sound28_summary_drain(f);if(e)goto out;
 e=sound28_summary_clear_cues(s);if(e)goto out;
 if(!ssx3_scene_setting_actor_select(settings,1)){e=EIO;goto out;}
 if(!ssx3_game_services_mode_course(s->process->services,composite,&native)){e=native?native:EIO;goto out;}
 fprintf(stderr,"SOUND28_SCENE17_PASS authored_group47_category12_leaf_Player_query_20CC_20E6_cleanup\n");
 f->stage="Sound28 summary authored marker13 actual DJ dispatch inside speech update";
 e=sound28_summary_move(f,player,13);if(e)goto out;
 if(!s->speech.pending_actions[3]){e=EIO;goto out;}
 uint32_t played=s->finish_dj.played;
 e=sound28_summary_wait(f);if(e)goto out;
 if(s->speech.pending_actions[3]||s->finish_dj.played==played||m->sound_start_borrowers!=loans){e=EIO;goto out;}
 e=sound28_summary_drain(f);if(e)goto out;
 f->stage="Sound28 summary actual audio tick progression after stream reset";
 e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)goto out;
 int32_t audio_tick=s->process->device.tick.tick;
 e=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)goto out;
 double deadline=active_draw_time()+3.0;
 for(;;){
  e=active_draw_pump(f);if(e)goto out;
  e=ssx3_native_audio_actor_lock(s->settings.actor);if(e)goto out;
  int changed=s->process->device.tick.tick!=audio_tick;
  int audio_error=atomic_load(&s->process->device.tick.error);
  e=ssx3_native_audio_actor_unlock(s->settings.actor);if(e)goto out;
  if(audio_error){e=audio_error;goto out;}if(changed)break;
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }
 fprintf(stderr,"SOUND28_SCENE_DJ_PASS authentic_marker13_real_DJ_selection_nested_scheduler_consumer_actual_audio_tick_progress\n");
out:
 if(e)fprintf(stderr,"SOUND28_SUMMARY_STOP stage=%s error=%d dispatch=%u/%d action=%u voice=%u/%u update=%u layer=%u loans=%u/%u\n",
  f->stage,e,s->finish_dispatch.active,s->finish_dispatch.error,s->finish_dispatch.index,s->speech.play_in_progress,s->speech.play_cursor,
  s->speech.update_in_progress,settings->world->current_layer,m->sound_start_borrowers,loans);
 while(s->inherited.context.depth>depth){int x=ssx3_sound_context_pop(&s->inherited.context);if(x)return x;}
 if(s->finish_dispatch.error){int done=0,x=ssx3_sound_finish_dispatch_cancel(s,&done);
  if(!done){int reload=sound28_summary_reload(f);if(reload)return reload;x=ssx3_sound_finish_dispatch_cancel(s,&done);}
  if(!done)return x?x:EBUSY;
 }
 while(s->inherited.context.depth>depth){int x=ssx3_sound_context_pop(&s->inherited.context);if(x)return x;}
 float delta[4];for(unsigned i=0;i<4;i++)delta[i]=ssx3_native_original_sub_f32(position[i],player->motion.position[i]);
 int x=ssx3_player_motion_displace(&player->motion,delta);if(x)return x;
 if(!ssx3_game_services_mode_course(s->process->services,old_course,&native))return native?native:EIO;
 ssx3_sound_settings_fade(&s->settings,8,gain,0.0f);
 if(!ssx3_scene_setting_actor_select(settings,old_layer))return EIO;
 ssx3_scene_setting_world_invalidate_queries(settings->world);
 return e;
}
