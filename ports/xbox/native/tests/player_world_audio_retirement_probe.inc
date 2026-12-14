#include "gameplay/gameplay_sound_view.h"
static int active_draw_pump(struct player_speech_fixture *);
static int audio46_effect_pcm_visible(const struct ssx3_audio_voice_pool *pool,const struct ssx3_audio_voice_group *v)
{
 if(!pool||!v||!v->mixer_ready||v->stopped||!v->component[0].active||v->component[0].gain_dirty||
    v->source_amplitude<=0.0f||!v->rate[0].source_position||!isfinite(v->component[0].last_sample)||v->component[0].last_sample==0.0f)return 0;
 for(unsigned i=0;i<pool->mixer_channels&&i<6;i++)if(isfinite(v->component[0].bus_gain[i])&&
    isfinite(v->component[0].previous_bus_gain[i])&&v->component[0].bus_gain[i]!=0.0f&&v->component[0].previous_bus_gain[i]!=0.0f)return 1;
 return 0;
}
static int audio46_pause_sample(struct ssx3_audio_voice_pool *pool,int32_t handle,uint32_t *position,int *audible)
{
 int e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
 struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle);
 if(!v)e=ENODATA;
 else {*position=v->rate[0].source_position;*audible=audio46_effect_pcm_visible(pool,v);}
 int unlock=ssx3_native_audio_actor_unlock(pool->actor);return e?e:unlock;
}
static int audio46_effect_soundframe(struct player_speech_fixture *f,uint32_t *tick)
{
 struct ssx3_native_sound_context *s=f->sound;int e=active_draw_pump(f);if(e)return e;
 e=atomic_load(&s->process->device.tick.error);if(e)return e;
 uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
 if(now==*tick&&!s->source_update_active)return 0;*tick=now;
 e=ssx3_native_sound_context_update_initial(s);return e==EBUSY||e==EAGAIN?0:e;
}
static void audio46_effect_diagnostic(struct player_speech_fixture *f,int32_t handle,const char *stage,int error)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_audio_voice_pool *pool=s->process->device.tick.pool;
 fprintf(stderr,"AUDIO46_PAUSE_EFFECT_STOP stage=%s error=%d callback_error=%d tick_error=%d elapsed=%u frame=%u/%u pause=%u\n",
  stage,error,atomic_load(&s->process->callbacks->error),atomic_load(&s->process->device.tick.error),
  (unsigned)atomic_load(&s->process->callbacks->elapsed_ticks),s->source_update_phase,s->source_update_active,s->music_pause_active);
 if(!pool||!pool->actor)return;int e=ssx3_native_audio_actor_lock(pool->actor);if(e)return;
 struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle);
 if(v)fprintf(stderr,"AUDIO46_PAUSE_EFFECT_VOICE handle=%d bank=%d ready=%u stopped=%u hardware=%u active=%u position=%u step=%u sample=%g amplitude=%g mono_send=%g gain_dirty=%u bus=%g,%g,%g,%g,%g,%g\n",
  handle,v->bank_slot,v->mixer_ready,v->stopped,v->hardware_family,v->component[0].active,v->rate[0].source_position,v->rate[0].step,
  v->component[0].last_sample,v->source_amplitude,v->component[0].mono_gain,v->component[0].gain_dirty,
  v->component[0].bus_gain[0],v->component[0].bus_gain[1],v->component[0].bus_gain[2],v->component[0].bus_gain[3],v->component[0].bus_gain[4],v->component[0].bus_gain[5]);
 else fprintf(stderr,"AUDIO46_PAUSE_EFFECT_VOICE handle=%d absent=1\n",handle);
 ssx3_native_audio_actor_unlock(pool->actor);
}
static int audio46_pause_effect(struct player_speech_fixture *f,struct ssx3_world_audio_instance *v,int32_t handle)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_audio_voice_pool *pool=s->process->device.tick.pool;
 int e=0,done=0,audible=0,paused=0;uint32_t position=0,before=0;
 uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);const char *stage="initial audible World effect";double deadline=active_draw_time()+10.0;
 while(active_draw_time()<deadline){e=audio46_pause_sample(pool,handle,&position,&audible);if(e)goto out;if(position&&audible&&!s->source_update_active)break;
  e=audio46_effect_soundframe(f,&tick);if(e)goto out;}
 if(!position||!audible||s->source_update_active){e=ETIMEDOUT;goto out;}
 for(unsigned cycle=0;cycle<2;cycle++){
  stage="World effect pause and resume";e=ssx3_world_audio_group_tick(s,s->process->world_audio,0);if(e)goto out;if(v->property_refreshed){e=EIO;goto out;}
  done=0;e=ssx3_sound_gameplay_pause(s,1,&done);if(e||!done){if(!e)e=EBUSY;goto out;}paused=1;
  done=0;e=ssx3_sound_gameplay_pause(s,1,&done);if(e||!done){if(!e)e=EBUSY;goto out;}
  if(ssx3_world_audio_unbind_sound(s->process->world_audio,s->process)!=EBUSY){e=EIO;goto out;}
  e=audio46_pause_sample(pool,handle,&before,&audible);if(e)goto out;
  deadline=active_draw_time()+0.25;while(active_draw_time()<deadline){struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){e=errno;goto out;}}
  e=audio46_pause_sample(pool,handle,&position,&audible);if(e)goto out;if(position!=before){e=EIO;goto out;}
  done=0;e=ssx3_sound_gameplay_pause(s,0,&done);if(e||!done){if(!e)e=EBUSY;goto out;}paused=0;
  if(!v->property_refreshed){e=EIO;goto out;}
  done=0;e=ssx3_sound_gameplay_pause(s,0,&done);if(e||!done){if(!e)e=EBUSY;goto out;}
  stage="resumed audible World effect";deadline=active_draw_time()+5.0;do {e=audio46_effect_soundframe(f,&tick);if(e)goto out;e=audio46_pause_sample(pool,handle,&position,&audible);if(e)goto out;
   if(position!=before&&audible&&!s->source_update_active)break;struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){e=errno;goto out;}}while(active_draw_time()<deadline);
  if(position==before||!audible||s->source_update_active){e=ETIMEDOUT;goto out;}
 }
 fprintf(stderr,"AUDIO46_PAUSE_EFFECT_PASS real_voice_pcm position_hold resume duplicate world_refresh reuse\n");
out:
 if(e)audio46_effect_diagnostic(f,handle,stage,e);
 if(paused||s->sound_pause.stage){int complete=0,x=0;double limit=active_draw_time()+10.0;
  do{x=ssx3_sound_gameplay_pause_abort(s,&complete);if(complete)break;
   struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){x=errno;break;}}
  while(active_draw_time()<limit);if(!e)e=x?x:complete?0:EBUSY;}
 return e;
}
/* BAM4 objects and watrig entries are real decoded assets; WORLD/MOUNTAIN
 * is already loaded by the caller. All Sound work stays on the Source actor. */
static int player_world_audio_retirement_probe(struct player_speech_fixture *f,struct ssx3_grid_object *object)
{
 struct ssx3_native_sound_context *sound=f->sound;
 struct ssx3_world_audio_process *process=sound->process->world_audio;
 struct ssx3_grid_property_caches *source=f->game.property_caches;
 if(!process||!process->published||!source||!object)return ENODATA;
 struct ssx3_world_audio_triggers *owner=process->published;
 if(!owner->definitions_available)return ENODATA;
 struct ssx3_world_resource_collection *collection=f->world.parent.grid.world.categories[4];
 if(!collection)return ENODATA;
 int32_t shape=-1,id=-1;
 for(size_t n=0;n<collection->count[3]&&shape<0;n++){
  struct ssx3_grid_object *candidate=collection->slots[3][n].object;
  if(!candidate||!candidate->property||!candidate->property->body)continue;
  for(int32_t i=0;i<candidate->property->body->shape_count;i++){
   uint32_t key=candidate->property->body->shapes[i].id;
   if(key>=owner->definition_count)continue;
   const struct ssx3_world_audio_definition *d=&owner->definitions[key];
   if(candidate->property->body->shapes[i].kind==0&&candidate->property->body->shapes[i].radius>0.0f&&key==55&&d->kind==3&&d->name[0]&&d->primary_condition!=1&&d->first_condition!=1){object=candidate;shape=i;id=(int32_t)key;break;}
  }
 }
 if(shape<0)return ENODATA;
 const struct ssx3_native_game_view_layout *views=NULL;const int32_t *replay=NULL;
 int select_error=ssx3_native_gameplay_sound_view(&f->game,&views,&replay);if(select_error)return select_error;
 (void)views;struct ssx3_player *selected=NULL;
 select_error=ssx3_sound_select_player(f->game.players,replay?*replay:15,-1,&selected);if(select_error)return select_error;
 if(!selected||selected->local_human_index<0||selected->local_human_index>1)return ENODATA;
 unsigned listener=(unsigned)selected->local_human_index;
 const char *stage="property admission";unsigned probe_pass=0;
 int error=0,consumed=0,queried=0,pushed=0,moved=0;int32_t handle=-1;
 float original[4]={0},delta[4]={0};
 size_t baseline=source->audio_borrows;int depth=sound->inherited.context.depth;
 if(baseline)return EBUSY;
 float point[4]={0,0,0,1};
 for(unsigned i=0;i<3;i++)point[i]=ssx3_native_original_add_f32(object->draw.lighting_subject.transform[12+i],object->property->body->shapes[shape].center[i]);
 struct ssx3_world_audio_instance *v=NULL;const float *query_point=point;
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")){
  stage="actual Human placement and listener refresh";
  if(!f->game.views||!f->game.views->controllers[listener]||!f->game.views->owned_views[listener]||
     !views||listener>=views->camera_count||!views->cameras[listener]||
     !f->game.views->controllers[listener]->chase||
     f->game.views->controllers[listener]->chase->calculation.target.player!=selected||
     views->cameras[listener]!=&f->game.views->owned_views[listener]->camera){error=ENODATA;goto cleanup;}
  memcpy(original,selected->motion.position_990,sizeof original);
  for(unsigned i=0;i<3;i++)delta[i]=ssx3_native_original_sub_f32(point[i],selected->motion.position[i]);
  delta[3]=0;error=ssx3_player_motion_displace(&selected->motion,delta);if(error)goto cleanup;moved=1;
  error=ssx3_player_frame_pose(selected,&f->reset);if(error)goto cleanup;
  ssx3_player_update_bounds(&selected->motion,selected->bounds_center,selected->transform,selected->transform+4,selected->transform+8,NULL);
  error=ssx3_game_view_controller_reset(f->game.views->controllers[listener],ssx3_player_manager_tick(f->game.players));if(error)goto cleanup;
  error=ssx3_game_view_update(f->game.views->owned_views[listener]);if(error)goto cleanup;
  query_point=selected->motion.position;
 }
 for(unsigned pass=0;pass<3;pass++){
  probe_pass=pass;stage="property admission";
  queried=1;error=ssx3_grid_property_query(source,listener,&f->world.spatial,query_point,process);if(error)goto cleanup;
  for(unsigned i=0;i<40;i++)if(owner->instances[i].active&&owner->instances[i].property_object==object&&owner->instances[i].property_source==source&&owner->instances[i].property_shape_index==shape&&owner->instances[i].property_id==id){v=&owner->instances[i];break;}
  stage="property instance";
  if(!v||source->audio_borrows<baseline+1){error=EIO;goto cleanup;}
  if(pass==0){
   /* Admit the authored named-bank request, then cancel its actual file
    * child before the Source loader publishes a bank. Reentry must reuse
    * the original fixed allocation after that real child has retired. */
   stage="fixed request admission";
   error=ssx3_world_audio_group_instance_update(sound,process,v);if(error)goto cleanup;
   struct ssx3_sound_loader *loader=&sound->inherited.loader;
   struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[3];
   if(!loader->request||effect->mode!=1||!effect->mode1_buffer||effect->bank_slot!=-1){error=EIO;goto cleanup;}
   stage="fixed request cancellation";
   error=ssx3_sound_loader_remove_effect(loader,&sound->inherited.effects,3);if(error)goto cleanup;
   if(loader->request||loader->active||effect->state||
      atomic_load_explicit(&effect->mode1_buffer->references,memory_order_acquire)!=1){error=EIO;goto cleanup;}
  }
  if(pass==1){stage="context capacity refusal";
   while(sound->inherited.context.depth<3){
    error=ssx3_sound_context_push(&sound->inherited.context);if(error)goto cleanup;++pushed;
   }
   error=ssx3_world_audio_group_instance_update(sound,process,v);
   if(error!=EINVAL||v->launch_phase||v->context_pushed||v->sound_handle!=-1){if(!error)error=EIO;goto cleanup;}
   error=0;consumed=0;
   error=ssx3_world_audio_event_abort(sound,v,&consumed);
   if(error||!consumed){if(!error)error=EBUSY;goto cleanup;}
   consumed=0;
   error=ssx3_world_audio_group_retire_all(sound,process,&consumed);
   if(error||!consumed){if(!error)error=EBUSY;goto cleanup;}
   while(pushed){error=ssx3_sound_context_pop(&sound->inherited.context);if(error)goto cleanup;--pushed;}
   if(sound->inherited.context.depth!=depth||source->audio_borrows!=baseline){error=EIO;goto cleanup;}
   /* Remove the actual bank after the first launch and aborted capacity
    * attempt, so the final pass must load into the same fixed buffer again. */
   struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[3];
   stage="bank reset for buffer reuse";
   int reset_error=0;
   if(!ssx3_script_sound_effects_reset(&sound->inherited.effects,3,&reset_error)){error=reset_error?reset_error:EIO;goto cleanup;}
   if(!effect->mode1_buffer||atomic_load_explicit(&effect->mode1_buffer->references,memory_order_acquire)!=1){error=EIO;goto cleanup;}
   v=NULL;continue;
  }
  /* 114230 requests the actual authored named slot-3 bank. Pump its
   * real asynchronous file owner until the original producer can launch. */
  stage="named bank load and voice start";
  double deadline=active_draw_time()+30.0;
  do {
   error=ssx3_world_audio_group_instance_update(sound,process,v);if(error)goto cleanup;
   if(v->sound_handle!=-1)break;
   if(!v->active){error=ENODATA;goto cleanup;}
   error=ssx3_sound_loader_update(&sound->inherited.loader);if(error)goto cleanup;
   if(active_draw_time()>deadline){error=ETIMEDOUT;goto cleanup;}
   struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){error=errno;goto cleanup;}
  } while(1);
  stage="real voice and monitor";
  if(v->sound_handle<0||!v->monitor||v->monitor->attachment!=&v->position||sound->inherited.context.depth!=depth){error=EIO;goto cleanup;}
  struct ssx3_script_sound_effect *effect=&sound->inherited.effects.states[3];
  if(effect->bank_slot<0){error=EIO;goto cleanup;}
  struct ssx3_script_sound_bank *bank=sound->process->device.banks.slots[effect->bank_slot].bank;
  if(!bank||bank->borrowed_buffer!=effect->mode1_buffer||
     atomic_load_explicit(&effect->mode1_buffer->references,memory_order_acquire)<2){error=EIO;goto cleanup;}
  handle=v->sound_handle;struct ssx3_sound_bank_monitor *monitor=v->monitor;
  if(pass==2){
   struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
   error=ssx3_native_audio_actor_lock(pool->actor);if(error)goto cleanup;
   int live=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle)!=NULL;
   error=ssx3_native_audio_actor_unlock(pool->actor);if(error)goto cleanup;
   if(!live){error=EIO;goto cleanup;}
   if(getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")){
    stage="real positional listener eligibility";
    if(!isfinite(monitor->previous_distance)||v->property_strength<=0.0f||!monitor->enabled||
       !monitor->external_volume||monitor->viewport!=(int32_t)listener||monitor->attachment!=&v->position||
       monitor->volume<=0||!monitor->volume_control||*monitor->volume_control<=0.0f){error=ENODATA;goto cleanup;}
    fprintf(stderr,"AUDIO46_PAUSE_WORLD_ELIGIBLE listener=%u shape_radius=%g distance=%g strength=%g volume=%d gain=%g\n",
     listener,object->property->body->shapes[shape].radius,monitor->previous_distance,v->property_strength,monitor->volume,*monitor->volume_control);
    stage="real pause and resume";error=audio46_pause_effect(f,v,handle);if(error)goto cleanup;
   }
  }
  if(pass==0){stage="completed launch abort";
   /* Cancel a genuinely started event through its owned abort path, then let
    * 11DEF0 retire the still-active property cell. */
   error=ssx3_world_audio_event_abort(sound,v,&consumed);if(error||!consumed){if(!error)error=EBUSY;goto cleanup;}
  }
  stage="property retirement";
  consumed=0;error=ssx3_world_audio_group_retire_all(sound,process,&consumed);
  if(error||!consumed){if(!error)error=EBUSY;goto cleanup;}
  if(v->active||v->group_retiring||v->property_object||v->property_source||source->audio_borrows!=baseline){error=EIO;goto cleanup;}
  if(pass==2){stage="fade and attachment lifetime";
   /* Source accepted the fade. The attachment loan survives both Source
    * retirement and the actual audio worker's physical voice retirement. */
   size_t refs=atomic_load_explicit(&owner->attachment_owner.references,memory_order_acquire);
   if(refs<2||monitor->mode!=1||monitor->handle!=handle||monitor->attachment_owner!=&owner->attachment_owner){error=EIO;goto cleanup;}
   error=ssx3_test_group_wait_effect_retired(sound,handle);if(error)goto cleanup;
   if(monitor->mode!=1||monitor->handle!=handle||monitor->attachment_owner!=&owner->attachment_owner||
      atomic_load_explicit(&owner->attachment_owner.references,memory_order_acquire)!=refs){error=EIO;goto cleanup;}
   struct ssx3_sound_monitor_outcome outcome={0};
   error=ssx3_sound_monitor_reset(&sound->inherited,monitor,&outcome);
   if(error||!outcome.backend_completed){if(!error)error=EIO;goto cleanup;}
   if(monitor->attachment_owner||atomic_load_explicit(&owner->attachment_owner.references,memory_order_acquire)!=refs-1){error=EIO;goto cleanup;}
  }
  v=NULL;handle=-1;
 }
 fprintf(stderr,"PLAYER_WORLD_AUDIO_RETIRE_PASS actual_BAM4_event55_named_bank_voice fixed_buffer_cancel_reload_capacity_abort_025fade_real_worker_monitor_reset_reentry\n");
cleanup:
 if(error)fprintf(stderr,"PLAYER_WORLD_AUDIO_RETIRE_FAILURE stage=%s pass=%u error=%d handle=%d active=%u launch=%u launch_error=%d monitor=%p mode=%d bank=%d loader=%u/%u/%u borrows=%zu\n",stage,probe_pass,error,v?v->sound_handle:-1,v?v->active:0,v?v->launch_phase:0,v?v->launch_error:0,(void *)(v?v->monitor:NULL),sound->inherited.effects.states[3].mode,sound->inherited.effects.states[3].bank_slot,sound->inherited.loader.active,sound->inherited.loader.start_phase,sound->inherited.loader.finish_phase,source->audio_borrows);
 if(queried){int done=0;int e=ssx3_world_audio_group_retire_all(sound,process,&done);if(!error)error=e?e:done?0:EBUSY;}
 if(handle>=0){struct ssx3_sound_monitor_outcome outcome={0};int e=ssx3_sound_inherited_stop_monitor(&sound->inherited,1,handle,0.0f,&outcome);if(!error)error=e;}
 while(pushed){int e=ssx3_sound_context_pop(&sound->inherited.context);if(e){if(!error)error=e;break;}--pushed;}
 if(moved){
  for(unsigned i=0;i<3;i++)delta[i]=ssx3_native_original_sub_f32(original[i],selected->motion.position_990[i]);delta[3]=0;
  int e=ssx3_player_motion_displace(&selected->motion,delta);if(e)fprintf(stderr,"AUDIO46_PAUSE_WORLD_RESTORE motion=%d\n",e);if(!error)error=e;
  e=ssx3_player_frame_pose(selected,&f->reset);if(e)fprintf(stderr,"AUDIO46_PAUSE_WORLD_RESTORE pose=%d\n",e);if(!error)error=e;
  if(!e)ssx3_player_update_bounds(&selected->motion,selected->bounds_center,selected->transform,selected->transform+4,selected->transform+8,NULL);
  e=ssx3_game_view_controller_reset(f->game.views->controllers[listener],ssx3_player_manager_tick(f->game.players));if(e)fprintf(stderr,"AUDIO46_PAUSE_WORLD_RESTORE camera=%d\n",e);if(!error)error=e;
  if(!e){e=ssx3_game_view_update(f->game.views->owned_views[listener]);if(e)fprintf(stderr,"AUDIO46_PAUSE_WORLD_RESTORE view=%d\n",e);if(!error)error=e;}
 }
 return error;
}
