#include "physics/sound_player_queue.h"
#include "scripts/wscript_process.h"
#include "audio/world/sound_object_records.h"
#include "scripts/wscript_mission_asset.h"
#include "scripts/wscript_program.h"
#include "scripts/player_script_target.h"

static int audio46_native30_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_wscript_process *script=&f->world_scripts;
 struct ssx3_grid_world *world=&f->world.parent.grid.world;struct ssx3_audio_channel_actor *actor=s->inherited.clock.actor;
 struct ssx3_world_resource_collection *c=world->category_count>8?world->categories[8]:NULL;
 struct ssx3_grid_object *object=c&&c->slots[3]&&c->count[3]>2762?c->slots[3][2762].object:NULL;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_game_services_owner *services=s->process->services;
 int e=0,handles[2]={-1,-1},cue_retained=0,changed=0,native=0,accepted=0;unsigned cycle=0;const char *stage="original object and bank";
 if(!object||c->count[3]<=2889||!c->slots[3][2889].object||!script->actor_services||script->actor_services->world!=world||!actor||s->inherited.effects.count<=9||!s->sound_handle_ring.capacity||!s->sound_handle_ring.entries)return ENODATA;
 struct ssx3_grid_object *predecessor=c->slots[3][2889].object;
 struct ssx3_script_sound_effect *effect=&s->inherited.effects.states[9];
 if(effect->state!=1||effect->bank_slot<0||!s->world_resource_bank[1].loaded||s->world_resource_bank[1].category!=8)return ENODATA;
 uint32_t selector=UINT32_MAX;e=ssx3_grid_metadata_parent_select(&f->world.parent.metadata,object,5,&selector);if(e)return e;
 if(selector!=0x3908u)return ENODATA;
 for(unsigned i=0;i<30;i++)if(s->gameplay_active_sounds[i].active)return EBUSY;
 {int found=0;e=ssx3_sound_player_queue_contains_object(s,object,0,&found);if(e||found)return e?e:EBUSY;}
 if(saved.session!=1||saved.category!=3||saved.event!=1||saved.course!=0||!services)return ENODATA;
 changed=1;stage="original Snow Jam Race selection";
 if(!ssx3_game_services_mode_category(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_mode_event(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto done;}
 e=ssx3_game_mode_select_race(mode,0,f->game.players,services,f->inputs.characters,f->inputs.service_data);if(e)goto done;
 {int32_t handler=-1,current=0,round=0,elapsed=0;uint8_t fb=0,fa=0;
  e=ssx3_game_mode_selected_handler(mode,&handler);if(!e)e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);
  if(e||handler!=1||fa||mode->selection.session!=1||mode->selection.category!=0||mode->selection.event!=0||mode->selection.course!=0){if(!e)e=ENODATA;goto done;}}
 stage="original predecessor object reset";
 {uint32_t collision_selector=UINT32_MAX;
  e=ssx3_grid_metadata_parent_select(&f->world.parent.metadata,predecessor,2,&collision_selector);if(e)goto done;
  if(collision_selector!=0x3808u||predecessor->draw.lighting_subject.handle!=0x000b4908u){e=ENODATA;goto done;}
  if(!f->game.players->humans[0]){e=ENODATA;goto done;}
  e=ssx3_player_reset_to_script_object(f->game.players->humans[0],predecessor);if(e)goto done;
  struct ssx3_player *p=f->game.players->humans[0];
  fprintf(stderr,"AUDIO46_NATIVE30_RESET actual_predecessor=%08x lane2=%08x position=%g,%g,%g bounds=%g,%g,%g,%g,%g,%g Source_Human_reset_method_boundary no_natural_Native64_claim\n",predecessor->draw.lighting_subject.handle,collision_selector,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],(double)predecessor->box.minimum[0],(double)predecessor->box.maximum[0],(double)predecessor->box.minimum[1],(double)predecessor->box.maximum[1],(double)predecessor->box.minimum[2],(double)predecessor->box.maximum[2]);
 }
 fprintf(stderr,"AUDIO46_CUE104_INPUT_READY real_uinput native30_original_BAM8_actor_crossing\n");fflush(stderr);
 {int found=0;double deadline=active_draw_time()+25.0;uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);unsigned frames=0;int actor_logged=0;
  while(!found){stage="actual Manager and actor crossing";e=active_draw_pump(f);if(e)goto done;
   uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);if(now!=tick){tick=now;
    if(!f->game.process->frontend->actions||!f->game.process->frontend->actions->input){e=ENODATA;goto done;}
    if(!ssx3_native_process_input_consume(f->game.process->frontend->actions->input)){if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}continue;}
    e=audio46_countdown_wscript(f,deadline);if(e)goto done;
    int complete=0;do{e=ssx3_player_manager_frame(f->game.players,&complete);if(e==EBUSY&&!f->game.players->frame.error&&!complete)e=active_draw_pump(f);else break;}while(!complete&&active_draw_time()<deadline);
    if(e||!complete){if(!e)e=ETIMEDOUT;goto done;}++frames;
    if(f->game.players->state!=5||f->game.state_service.current!=4){e=ENODATA;goto done;}
    const struct ssx3_grid_script_actor_services *owners=script->actor_services;
    if(!owners||!owners->actors||owners->world!=world||!owners->scene||!owners->render){e=ENODATA;goto done;}
    e=ssx3_grid_actor_process_flush(owners->actors,1);if(e)goto done;
    e=ssx3_grid_actor_process_update(owners->actors,1,world,owners->scene,NULL,owners->render,0.0f);if(e)goto done;
    e=ssx3_grid_actor_process_update_spatial(owners->actors,1);if(e)goto done;
    if(!actor_logged&&object->actor&&object->actor->kind==SSX3_GRID_ACTOR_BASIC&&object->actor->basic){
     struct ssx3_grid_basic_actor *a=object->actor->basic;actor_logged=1;
     fprintf(stderr,"AUDIO46_NATIVE30_ACTOR_REAL frames=%u class=%u mode=%d enabled=%u delay=%d position=%g step=%g upper=%g\n",frames,object->actor->source_class,a->motion.mode,a->motion.enabled,a->motion.delay,(double)a->base.position_28,(double)a->motion.step,(double)a->motion.upper);}
    e=ssx3_sound_player_queue_contains_object(s,object,0,&found);if(e)goto done;
    if(!found){do{e=ssx3_native_sound_context_update_initial(s);if(e==EBUSY&&s->source_update_active)e=active_draw_pump(f);else break;}while(s->source_update_active&&active_draw_time()<deadline);
     if(e||s->source_update_active){if(!e)e=ETIMEDOUT;goto done;}}
    if(frames%30u==0){struct ssx3_player *p=f->game.players->humans[0];
     fprintf(stderr,"AUDIO46_CUE104_PROGRESS frames=%u intensity=%g reserve=%g mode=%d submode=%d score=%g height=%g vertical=%g\n",frames,(double)p->effect_intensity_35c,(double)p->effect_scalar_364,p->physics.mode,p->physics.submode,(double)p->metrics->trick.score,(double)p->motion.position[2],(double)p->velocity[2]);
     int nearby=0,key=0;for(int i=0;i<p->nearby.object_count&&i<64;i++)if(p->nearby.objects[i]==predecessor)nearby=1;
     for(unsigned i=0;i<64&&p->collision_object_keys[i]!=-1;i++)if((uint32_t)p->collision_object_keys[i]==predecessor->draw.lighting_subject.handle)key=1;
     fprintf(stderr,"AUDIO46_NATIVE30_CONTACT frames=%u position=%g,%g,%g nearby=%d collision_key=%d impact=%d actor=%d class=%d events=%d\n",frames,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],nearby,key,p->impact_publication.contact.object==predecessor,object->actor!=NULL,object->actor?object->actor->source_class:-1,script->event_count);}
   }
   if(active_draw_time()>deadline){fprintf(stderr,"AUDIO46_NATIVE30_ACTOR_WAIT frames=%u actor=%d class=%d events=%d\n",frames,object->actor!=NULL,object->actor?object->actor->source_class:-1,script->event_count);e=ETIMEDOUT;goto done;}
  }
  if(!object->actor||object->actor->kind!=SSX3_GRID_ACTOR_BASIC||object->actor->source_class!=1||!object->actor->basic){e=ENODATA;goto done;}
  struct ssx3_grid_class4_actor *base=&object->actor->basic->base;float threshold=ssx3_native_original_mul_f32(1.0f,0x1.111112p-5f);
  float low=base->previous_30,high=base->previous_34;int crossing=low<high?(threshold>=low&&threshold<high):(threshold>=high&&threshold<low);
  unsigned object_sounds=0;for(unsigned i=0;i<30;i++)if(s->gameplay_active_sounds[i].active==1&&s->gameplay_active_sounds[i].sound_id==182)++object_sounds;
  if(!crossing||!object_sounds){e=ENODATA;goto done;}
  fprintf(stderr,"AUDIO46_NATIVE30_AUDIO_TAIL real_actor_crossing_frames=%u previous=%g next=%g threshold=%g native31_records=%u\n",frames,(double)low,(double)high,(double)threshold,object_sounds);fflush(stderr);
 }
 for(cycle=0;cycle<2;cycle++){
  int found=0;if(cycle){stage="replay actual lane5 method at retained crossing";e=ssx3_sound_player_queue_contains_object(s,object,0,&found);if(e||found){if(!e)e=EBUSY;goto done;}
   e=ssx3_wscript_execute_object_lane5(script,object);if(e)goto done;}
  stage="actual object queue publication";e=ssx3_native_audio_actor_lock(actor);if(e)goto done;
  uint32_t count=(s->sound_handle_ring.write+s->sound_handle_ring.capacity-s->sound_handle_ring.read)%s->sound_handle_ring.capacity;
  if(count%5)e=EIO;else for(uint32_t n=0;n<count;n+=5){uint32_t k=(s->sound_handle_ring.read+n)%s->sound_handle_ring.capacity;
   if(s->sound_handle_ring.entries[k].object==object)handles[cycle]=s->sound_handle_ring.entries[(k+1)%s->sound_handle_ring.capacity].value;}
  int unlock=ssx3_native_audio_actor_unlock(actor);if(!e)e=unlock;if(e)goto done;
  if(handles[cycle]<0||(cycle&&handles[cycle]==handles[0])){e=ENODATA;goto done;}
  stage="duplicate object suppression";e=ssx3_sound_player_queue_contains_object(s,object,0,&found);if(e||!found){if(!e)e=ENODATA;goto done;}
  uint32_t before=s->sound_handle_ring.write;e=ssx3_wscript_execute_object_lane5(script,object);if(e)goto done;
  if(s->sound_handle_ring.write!=before){e=EIO;goto done;}
  int live=0,pcm=0,retired=0;uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);double deadline=active_draw_time()+30.0;
  while(!retired||!pcm){stage="actual bank9 voice and queue retirement";e=ssx3_native_audio_actor_lock(actor);if(e)goto done;
   struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(s->process->device.tick.pool,(uint32_t)handles[cycle]);
   if(voice){if(voice->bank_slot!=effect->bank_slot){e=EIO;}else if(voice->mixer_ready&&voice->voice.codec==4&&voice->rate[0].source_position>0){
    live=1;for(unsigned j=0;j<voice->count&&j<2;j++)if(isfinite(voice->component[j].last_sample)&&voice->component[j].last_sample!=0.0f)pcm=1;}}
   else if(live)retired=1;
   unlock=ssx3_native_audio_actor_unlock(actor);if(!e)e=unlock;if(e)goto done;
   e=active_draw_pump(f);if(e)goto done;uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
   if(now!=tick){tick=now;do{e=ssx3_native_sound_context_update_initial(s);if(e==EBUSY&&s->source_update_active)e=active_draw_pump(f);else break;}while(s->source_update_active&&active_draw_time()<deadline);
    if(e||s->source_update_active){if(!e)e=ETIMEDOUT;goto done;}}
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
  }
  e=ssx3_sound_player_queue_contains_object(s,object,0,&found);if(e||found){if(!e)e=EBUSY;goto done;}
  fprintf(stderr,"AUDIO46_NATIVE30_CYCLE cycle=%u handle=%d original_bank9_instrument33 decoded_nonzero_retired duplicate_suppressed\n",cycle,handles[cycle]);
 }
 stage="complete final Manager WScript events";e=audio46_countdown_wscript(f,active_draw_time()+10.0);if(e)goto done;
done:
 if(script->mission_frame.active||script->frame_transition_error||script->frame_transition_stage){int x=ssx3_wscript_process_frame_abort(script);if(!e)e=x;
  if(script->mission_frame.active||script->frame_transition_stage){fprintf(stderr,"AUDIO46_NATIVE30_WSCRIPT_RETAINED abort=%d first=%d\n",x,e);return e?e:EBUSY;}}
 if(f->game.players->frame.active){int x=ssx3_player_manager_frame_abort(f->game.players);if(!e)e=x;
  if(f->game.players->frame.active){fprintf(stderr,"AUDIO46_NATIVE30_MANAGER_RETAINED abort=%d first=%d\n",x,e);return e?e:EBUSY;}}
 if(s->source_update_active){int x=0;double deadline=active_draw_time()+30.0;
  while(s->source_update_active&&active_draw_time()<deadline){x=ssx3_native_sound_context_update_initial(s);if(x&&x!=EBUSY)break;if(s->source_update_active){x=active_draw_pump(f);if(x)break;}}
  if(x||s->source_update_active){fprintf(stderr,"AUDIO46_NATIVE30_SOUND_RETAINED cleanup=%d first=%d phase=%u\n",x,e,s->source_update_phase);return e?e:(x?x:EBUSY);}}
 if(s->challenge_object_cue.active&&s->challenge_object_cue.owner==script){int retired=0;int x=ssx3_sound_challenge_object_cue_abort(s,script,&retired);if(!e)e=x;if(!retired){cue_retained=1;fprintf(stderr,"AUDIO46_NATIVE30_RETAINED abort=%d first=%d\n",x,e);}}
 if(!cue_retained){int x=ssx3_native_audio_actor_lock(actor);if(!x){for(unsigned i=0;i<30;i++)if(s->gameplay_active_sounds[i].active==1){int retired=0;int child=ssx3_sound_object_retire_slot(s,i,&retired);if(!x)x=child;if(!retired){if(!x)x=EBUSY;break;}}
   int unlock=ssx3_native_audio_actor_unlock(actor);if(!x)x=unlock;}
  if(x){fprintf(stderr,"AUDIO46_NATIVE30_OBJECT_RETAINED cleanup=%d first=%d\n",x,e);if(!e)e=x;}}
 if(changed){int x=audio46_scene18_mode(f,&saved,0);if(x){fprintf(stderr,"AUDIO46_NATIVE30_MODE_RETAINED restore=%d first=%d\n",x,e);if(!e)e=x;}}
 if(e)fprintf(stderr,"AUDIO46_NATIVE30_STOP stage=%s error=%d cycle=%u handle=%d active=%u launch=%u\n",stage,e,cycle,cycle<2?handles[cycle]:-1,s->challenge_object_cue.active,s->challenge_object_cue.launch_claimed);
 else fprintf(stderr,"AUDIO46_NATIVE30_PASS actual_BAM8_lane5_112C50_bank9_two_voice_lifetimes real_Manager_actor_crossing_then_lane5_method_reuse\n");
 return e;
}
