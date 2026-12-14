/* Bounded 2BCA0 component operation. Both Players, collision spheres,
 * manager clock, Rider event and Sound clock belong to their real owners. */
#include "physics/contacts/pair_response.h"
#include "audio/gameplay/sound_player_special.h"
#include "player/state/service_scale.h"
static int player_peer_probe(struct player_speech_fixture *f,struct ssx3_player *first,struct ssx3_player *second)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_sound_clock *clock=&f->sound->inherited.clock;
 const struct ssx3_player_reset_services *s=&f->reset;int error=0,hit=0,active=0;
 float delta[4],displacement[4],point[4];unsigned frames=0;int queued=0,delivered=0;
 #define PEER_CHECK(x) do { if(!(x)){fprintf(stderr,"PLAYER_PEER line=%d tick=%u mode=%d/%d event_frames=%u\n",__LINE__,m->tick,second->physics.mode,second->physics.submode,frames);error=EIO;goto done;} } while(0)
 f->stage="peer actual sphere overlap and ordinary response";
 PEER_CHECK(m->tick>=4&&m->player_count==2&&first->proximity[second->selection_index].active);
 f->stage="peer real Physics entry";
 error=ssx3_player_physics_change_mode(first,s,0);if(!error)error=ssx3_player_physics_change_submode(first,s,0);
 if(!error)error=ssx3_player_physics_change_mode(second,s,0);if(!error)error=ssx3_player_physics_change_submode(second,s,0);if(error)goto done;
 /* Refresh both actual Rider poses, then place one Human relative to the
  * live first child spheres. 29400 moves the complete owned bodies. */
 error=ssx3_player_frame_pose(first,s);if(!error)error=ssx3_player_frame_pose(second,s);if(error)goto done;
 PEER_CHECK(first->motion.rider&&second->motion.rider&&first->motion.rider->count>0&&second->motion.rider->count>0);
 for(unsigned i=0;i<4;i++)delta[i]=first->motion.rider->parts[0].center[i]+first->transform[i]*25.0f-second->motion.rider->parts[0].center[i];
 error=ssx3_player_motion_displace(&second->motion,delta);if(error)goto done;
 f->stage="peer retained sphere overlap";
 error=ssx3_player_collision_pair(first->motion.rider,second->motion.rider,s->render_world->normalization_refinement,
  s->render_world->normalization_half,displacement,point,&hit);if(error)goto done;PEER_CHECK(hit);
 f->stage="peer real 14400 sensing";
 error=ssx3_player_manager_update_proximity(m,s);if(error)goto done;
 float first_velocity[4],second_velocity[4];
 for(unsigned i=0;i<4;i++){first->velocity[i]=first->transform[i]*500.0f;second->velocity[i]=-first->transform[i]*300.0f;}
 memcpy(first_velocity,first->velocity,16);memcpy(second_velocity,second->velocity,16);
 f->stage="peer ordinary 2BCA0 response";
 error=ssx3_player_pair_frame(first,s);
 if(error){struct ssx3_menu_animation_owner *a=first->load_prefix.animation.animation;
  fprintf(stderr,"PLAYER_PEER_ORDINARY error=%d selection1=%x head=%d modes=%d/%d tick=%u\n",
   error,a?a->current[1]:0u,a&&a->lists&&a->lists[1].head,first->physics.mode,second->physics.mode,m->tick);goto done;}
 PEER_CHECK(player_dynamic_finite(displacement,4)&&player_dynamic_finite(first->velocity,4)&&player_dynamic_finite(second->velocity,4)&&
  memcmp(first_velocity,first->velocity,16)&&memcmp(second_velocity,second->velocity,16));
 PEER_CHECK(first->proximity[second->selection_index].collision_tick==m->tick&&second->proximity[first->selection_index].collision_tick==m->tick);
 f->stage="peer authored category13 event and special response";
 /* First button selects an authored Rider clip and its producer publishes
  * facing; no event mask, phase, intensity, or clock is written here. */
 error=ssx3_player_update_button_animation(first,s,1,0,&active);if(error)goto done;
 double ratio;error=ssx3_player_service_contact(s->characters,s->service_data,(unsigned)first->selection_index,first->speed_stat_override_adc,&ratio);if(error)goto done;
 double scale=ssx3_native_pc24_sub_registers(ssx3_native_pc24_load_extended(s->module->process->player.player_impact_special_scale),1.0);
 float stat=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_registers(ratio,scale),1.0));
 uint64_t seen_events=0;unsigned open_frames=0,held_frames=0;float max_intensity=0.0f,max_open=0.0f,max_impulse=0.0f;
 /* Holding pauses list 1 at the authored event-2 marker while the real
  * base clip charges intensity. Release is the Source operation that
  * restores list-1 playback so its actual strike events can progress. */
 int charged=0;
 while(held_frames++<240){
  error=player_fixture_rider_tick(f,first);if(error)goto done;
  error=ssx3_player_update_button_animation(first,s,1,0,&active);if(error)goto done;
  struct ssx3_menu_animation_node *n=first->load_prefix.animation.animation->lists[1].head;
  double strength=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(first->effect_intensity_3b0),0.5);
  strength=ssx3_native_pc24_mul_extended(strength,s->module->process->player.player_impact_bailout);
  float impulse=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(strength,stat));
  if(first->effect_intensity_3b0>max_intensity)max_intensity=first->effect_intensity_3b0;
  if(impulse>max_impulse)max_impulse=impulse;
  if(n)seen_events|=n->event_active;
  if(n&&(n->event_active&4u)&&ssx3_native_original_compare_f32(impulse,s->module->process->player.player_impact_bailout)==SSX3_NUM_GREATER){charged=1;break;}
 }
 PEER_CHECK(charged&&held_frames<240);
 error=ssx3_player_update_button_animation(first,s,0,0,&active);if(error)goto done;
 int strike=0;
 while(frames++<240){
  error=player_fixture_rider_tick(f,first);if(error)goto done;
  error=ssx3_player_update_button_animation(first,s,0,0,&active);if(error)goto done;
  struct ssx3_menu_animation_node *n=first->load_prefix.animation.animation->lists[1].head;
  if(n){seen_events|=n->event_active;if((n->event_active&1u)&&!(n->event_active&2u)){
   ++open_frames;if(first->effect_intensity_3b0>max_open)max_open=first->effect_intensity_3b0;strike=1;break;}}
 }
 uint32_t category=0;
 if(!strike){struct ssx3_menu_animation_owner *a=first->load_prefix.animation.animation;
  fprintf(stderr,"PLAYER_PEER_EVENT held=%u release=%u selection0=%x selection1=%x observed=%llx open=%u max_intensity=%g max_open=%g ratio=%g stat=%g max_impulse=%g threshold=%g\n",
   held_frames,frames,a->current[0],a->current[1],(unsigned long long)seen_events,open_frames,max_intensity,max_open,ratio,stat,max_impulse,
   s->module->process->player.player_impact_bailout);}
 PEER_CHECK(strike&&frames<240&&active&&ssx3_animation_process_category(s->animations,first->load_prefix.animation.animation,1,&category)&&category==13);
 /* Reposition through the real motion owner after the ordinary separation;
  * the first button's facing is a real producer, not a cached matrix edit. */
 for(unsigned i=0;i<4;i++)delta[i]=first->motion.rider->parts[0].center[i]+first->reset.vector_3a0[i]*25.0f-second->motion.rider->parts[0].center[i];
 error=ssx3_player_motion_displace(&second->motion,delta);if(error)goto done;
 error=ssx3_player_manager_update_proximity(m,s);if(error)goto done;
 /* A separate explicit physical input follows the real button-facing
  * producer; the original velocity blend still runs inside 2BCA0. */
 for(unsigned i=0;i<4;i++)first->velocity[i]=first->reset.vector_3a0[i]*500.0f;
 if(!player_dynamic_finite(first->velocity,4)){error=EIO;goto done;}
 /* The Sound actor is recursive; holding it across the Source call prevents
  * the real audio thread from consuming its new entry before inspection. */
 error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;
 f->stage="peer authored special 2BCA0 response";
 error=ssx3_player_pair_frame(first,s);
 if(error){
  fprintf(stderr,"PLAYER_PEER_SPECIAL error=%d script_events=%d first_input=%d second_input=%d first_nearby=%d/%d/%d second_nearby=%d/%d/%d scene_revision=%u\n",
   error,f->world_scripts.event_count,first->physics.input_failure,second->physics.input_failure,
   first->nearby.object_count,first->nearby.patch_count,first->nearby.other_count,
   second->nearby.object_count,second->nearby.patch_count,second->nearby.other_count,
   first->nearby.scene?first->nearby.scene->revision:0);
 }
 if(!error)for(unsigned i=0;i<48;i++)if(clock->entries[i].active&&clock->entries[i].callback==ssx3_sound_player_delayed_cue&&
  clock->entries[i].target==f->sound&&clock->entries[i].payload[1]==0x72&&clock->entries[i].selector==250)queued=1;
 {int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!error)error=unlock;}
 if(error)goto done;
 PEER_CHECK(queued&&player_dynamic_finite(second->velocity,4)&&second->proximity[first->selection_index].reaction_tick==m->tick&&
  second->physics.mode==2&&second->physics.submode==8);
 /* The actual audio thread advances 102900; the fixture does not execute
  * a tick or callback. */
 f->stage="peer actual 250ms Sound delivery";
 for(unsigned wait=0;wait<3000&&!delivered;wait++){
  error=ssx3_native_audio_actor_lock(clock->actor);if(error)goto done;
  int live=0;for(unsigned i=0;i<48;i++)if(clock->entries[i].active&&clock->entries[i].callback==ssx3_sound_player_delayed_cue&&
   clock->entries[i].target==f->sound&&clock->entries[i].payload[1]==0x72){live=1;queued=1;}
  if(queued&&!live)for(unsigned i=0;i<64;i++)if(f->sound->inherited.monitors[i].mode==1&&f->sound->inherited.monitors[i].instrument==0x72)delivered=1;
  int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(unlock){error=unlock;goto done;}
  if(!delivered){int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native)){error=native?native:EIO;goto done;}
   struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){error=errno;goto done;}}
 }
 PEER_CHECK(queued&&delivered);
 fprintf(stderr,"PLAYER_PEER_RESPONSE ordinary_dual=1 special_bailout=1 authored_hold=%u strike_frames=%u sound_250ms_delivered=1 tick=%u\n",held_frames,frames,m->tick);
 done:
 #undef PEER_CHECK
 return error;
}
