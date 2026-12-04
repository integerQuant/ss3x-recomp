#include "native_gameplay_choice.h"
#include "native_gameplay_replay_ui.h"
#include "native_gameplay_replay_save.h"
#include "native_save_context_base.h"
#include "native_save_manager.h"
#include "native_replay_file.h"
#include "native_game_save_restore.h"
#include "native_first_state_owner.h"
#include "native_process_state_retirement.h"
#include "native_ui_text.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <openssl/hmac.h>
#include <openssl/crypto.h>
#include "native_gameplay_pause_options.h"
#include "native_fe_audio_menus.h"
#include "native_ui_menu.h"
#include "native_ui_screen.h"
#include "shared_fixture_selection.h"
#include "native_game_music.h"
#include "native_graphics_owner.h"
#include "native_movie_owner.h"
#include "native_loading_pre_game.h"
#include "native_loading_game.h"
#include "native_player_speech_identity.h"
#include "native_player_manager_selection.h"
#include "native_renderer_numeric.h"
#include "native_script_embedded.h"
#include "native_script_archive_slots.h"
#include "native_avalanche_snapshot.h"
/* Reused process-fixture component. All process services are the live Source
 * owners; the test positions are held until the group really retires. */
#include "native_sound_process.h"
#include "native_world_audio_group.h"
#include "native_world_audio_triggers.h"
#include "native_grid_property.h"
#include "native_world_audio_event.h"
#include "native_game_start_services.h"
#include "native_world_audio_crowd.h"
#include "native_sound_midi_tick.h"
#include "native_game_scheduler.h"
#include "native_timer_service.h"
#include "native_game_random.h"
#include "native_game_process_context.h"
#include "native_sound_inherited.h"
#include "native_audio_output_owner.h"
#include "native_audio_buffers.h"
#include "native_audio_engine.h"
#include "native_audio_voice_pool.h"
#include "native_audio_stream_registry.h"
#include "native_sound_sequence.h"
#include "native_music_voice.h"
#include "native_process_exit_callbacks.h"
#include "native_player_human.h"
#include "native_player_input.h"
#include "native_player_start_input.h"
#include "native_player_transition.h"
#include "native_player_bailout.h"
#include "native_player_button_animation.h"
#include "native_player_launch.h"
#include "native_player_landing.h"
#include "native_player_ground_contact.h"
#include "native_player_ground_frame.h"
#include "native_player_recovery.h"
#include "native_player_jump_frame.h"
#include "native_player_proximity.h"
#include "native_sound_spatial.h"
#include "native_player_metric_speech.h"
#include "native_player_speech_parameters.h"
#include "native_speech_player_entity.h"
#include "native_sound_player_stop.h"
#include "native_sound_player_queue.h"
#include "native_player_animation_sound.h"
#include "native_player_lifecycle.h"
#include "native_player_script.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_hud_ui.h"
#include "native_process_ui.h"
#include "native_gameplay_state_transition.h"
#include "native_input_consumer.h"
#include "native_gameplay_stream_frame.h"
#include "native_gameplay_simulation_frame.h"
#include "native_gameplay_ui_runtime.h"
#include "native_rider_award_career.h"
#include "native_rider_award_progress.h"
#include "native_gameplay_world.h"
#include "native_player_course_trigger.h"
#include "native_scene_light_palette_file.h"
#include "native_gameplay_course.h"
#include "native_map_textures.h"
#include "native_gameplay_session_map.h"
#include "native_gameplay_world_map.h"
#include "native_ui_sprite.h"
#include "native_ui_textures.h"
#include "native_gameplay_final_managers.h"
#include "native_menu_particles.h"
#include "native_gameplay_snowfall.h"
#include "native_game_loop.h"
#include "native_execution_manager.h"
#include "native_actor.h"
#include "native_gameplay_actor_registry.h"
#include "native_grid_class0_owner.h"
#include "native_strm_owner.h"
#include "native_player_manager.h"
#include "native_replay_owner.h"
#include "native_game_services.h"
#include "native_game_configuration.h"
#include "native_game_services_data.h"
#include "native_character_process.h"
#include "native_player_load_list.h"
#include "native_player_asset_paths.h"
#include "native_game_view_target.h"
#include "native_game_view_chase.h"
#include "native_game_view_layout.h"
#include "native_script_scope.h"
#include "native_script_event_value.h"
#include "native_script_program_asset.h"
#include "native_player_script_lifecycle.h"
#include "native_player_script_target.h"
#include "native_player_script_motion.h"
#include "native_player_load.h"
#include "native_player_world_owner.h"
#include "native_player_manager_animation.h"
#include "native_animation_runtime.h"
#include "native_scene_refpack.h"
#include "native_ui_file.h"
#include "native_grid_descriptor.h"
#include "native_menu_scene_lifetime.h"
#include "native_renderer_frame.h"
#include "native_game_action_owner.h"
#include "native_script_runtime.h"
#include "native_gameplay_loader.h"
#include "native_production_game_module.h"
#include "native_startup_states.h"
#include "native_script_sound_resources.h"
#include "native_menu_animation_owner.h"
#include "native_player_track_regions.h"
#include "native_player_track_data.h"
#include "native_action_map.h"
#include "native_player_channels.h"
#include "native_menu_animation_update.h"
#include "native_game_view.h"
#include "native_transition_manager.h"
#include "native_process_startup.h"
#include "native_renderer_process.h"
#include "native_view_matrix_stack.h"
#include "native_menu_scene_draw.h"
#include "native_wscript_process.h"
#include "native_grid_metadata_parent.h"
#include "native_player_reset_route.h"
#include "native_player_contact_physics.h"
#include "native_rider_metrics.h"
#include "native_rider_metrics_scores.h"
#include "native_speech_selection.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <stddef.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <fenv.h>
#include <xmmintrin.h>
#include "player_audio46_pcm16_probe.inc"

int ssx3_test_crowd_bank_loop(struct ssx3_script_sound_bank *);
int ssx3_test_player_scene_owner(struct ssx3_player *,struct ssx3_game_services_owner *,
 struct ssx3_native_file_channel *,struct ssx3_command_banks *,const struct ssx3_game_mode_selection *,const int *);
int ssx3_test_player_sound_ready(struct ssx3_player *,struct ssx3_animation_runtime *,const struct ssx3_player_reset_services *);

static int group_file_job(struct ssx3_native_file_channel *files,struct ssx3_native_file_request *q)
{
 int error=0;if(!ssx3_native_file_submit(files,q))return EIO;
 int waited=ssx3_native_file_wait(files,q,&error);
 if(!ssx3_native_file_retire(files,q)){fprintf(stderr,"group audio retained file request\n");_Exit(1);}
 if(!waited)return error?error:EIO;
 return q->result.status==SSX3_NATIVE_FILE_OK?0:(q->result.native_error?q->result.native_error:EIO);
}
/* Select an unmodified authored record for the Player component, not a World
 * loader substitute. All I/O still goes through the live native file service.
 * Decode the actual group offset and both CBXS and final CEND payloads. */
static int player_fixture_track(struct ssx3_native_file_channel *files,struct ssx3_ai_paths *track,
 const struct ssx3_player_process *process,unsigned char **original,size_t *original_size,
 struct ssx3_gameplay_world *world,struct ssx3_native_file_provider **retained_provider,
 struct ssx3_game_services_owner *services,const struct ssx3_frontend_map_catalog *catalog,
 struct ssx3_player_track_identifiers *ids,struct ssx3_native_script_runtime *scripts)
{
 struct ssx3_native_file_provider *provider=NULL;struct ssx3_native_file *file=NULL;
 struct ssx3_ui_file descriptor_file={0};struct ssx3_grid_descriptor descriptor={0};
  unsigned char *encoded=NULL,*expanded=NULL;size_t used=0;int error=0;
 struct ssx3_grid_world_load load={0};
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
   .input.mount={"data/worlds/bam.big",""}};
 error=group_file_job(files,&q);provider=q.result.provider;if(error)goto done;
  if(!ssx3_ui_raw_file_load(&descriptor_file,files,"data/worlds/bam.xdb",100)){
  error=descriptor_file.result.native_error?descriptor_file.result.native_error:EIO;goto done;}
 if(!ssx3_grid_descriptor_decode(&descriptor,descriptor_file.bytes,descriptor_file.size)||descriptor.group_count<4){error=EINVAL;goto done;}
 int32_t start=descriptor.groups[2].offset,end=descriptor.groups[3].offset;
 if(start<0||end<=start){error=EINVAL;goto done;}size_t bytes=(size_t)(end-start);
 encoded=malloc(bytes);
 if(!encoded){error=ENOMEM;goto done;}
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_OPEN,.priority=100,
   .input.open={"data/worlds/bam.xsb"}};
 error=group_file_job(files,&q);file=q.result.file;if(error)goto done;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,.priority=100,
  .input.read={file,start,encoded,bytes}};
 error=group_file_job(files,&q);if(error)goto done;if(q.result.transferred!=bytes){error=EIO;goto done;}
 size_t at=0;int ended=0;
 while(at<bytes){
  if(bytes-at<8){error=EINVAL;goto done;}uint32_t size;memcpy(&size,encoded+at+4,4);
  if(size<8||size>bytes-at||(memcmp(encoded+at,"CBXS",4)&&memcmp(encoded+at,"CEND",4))){error=EINVAL;goto done;}
  size_t allocation=0,written=0;
  if(ssx3_scene_refpack_allocation(encoded+at+8,size-8,&allocation)!=SSX3_SCENE_EXPAND_OK||
     allocation>0x14000||allocation>SIZE_MAX-used){error=EINVAL;goto done;}
  unsigned char *next=realloc(expanded,used+allocation);if(!next){error=ENOMEM;goto done;}expanded=next;
  if(ssx3_scene_refpack_decode(encoded+at+8,size-8,expanded+used,allocation,&written)!=SSX3_SCENE_EXPAND_OK||written!=allocation){error=EINVAL;goto done;}
  used+=written;ended=!memcmp(encoded+at,"CEND",4);at+=size;if(ended)break;
 }
 if(!ended){error=EINVAL;goto done;}
 /* Publish only this explicit collision-component input, not a complete BAM
  * group. Every original patch flag and coefficient is preserved. */
 error=ssx3_gameplay_world_load(world,NULL,0,"data/worlds/bam",1000);if(error)goto done;
 struct ssx3_grid_world *grid=&world->parent.grid.world;
 const char *names[50];for(unsigned i=0;i<50;i++)names[i]=catalog->track_section[i];
 error=ssx3_player_track_identifiers_construct(ids,services,&descriptor,names);if(error)goto done;
 if(!ssx3_grid_world_bind_script_markers(grid,&scripts->markers,ids)){error=EBUSY;goto done;}
 if(!ssx3_grid_world_open_category(grid,1,descriptor.sections[1].resource_counts)||
    !ssx3_grid_world_open_group(grid,2,descriptor.groups[2].records)){error=ENOMEM;goto done;}
 at=0;error=ENODATA;int paths_loaded=0,marker_loaded=0;
 int need_setting=getenv("SSX3_NATIVE_TEST_SOUND28_SUMMARY")!=NULL,setting_loaded=0;
 for(unsigned i=0;i<descriptor.groups[2].records;i++){
  if(at>used||used-at<8){error=EINVAL;break;}uint32_t header,selector;
  memcpy(&header,expanded+at,4);memcpy(&selector,expanded+at+4,4);size_t size=header>>8;
  if(size>used-at-8){error=EINVAL;break;}
  if(!paths_loaded&&(uint8_t)header==1&&!ssx3_grid_world_load(grid,&load,2,1,selector,expanded+at+8,size,0)){error=EIO;break;}
  if((uint8_t)header==14&&selector==1&&!paths_loaded){
   unsigned char *copy=malloc(size),*saved=malloc(size);if(!copy||!saved){free(copy);free(saved);error=ENOMEM;break;}
   memcpy(copy,expanded+at+8,size);memcpy(saved,copy,size);
   error=ssx3_ai_paths_replace(track,NULL,process,&copy,size);free(copy);
   if(error){free(saved);break;}*original=saved;*original_size=size;paths_loaded=1;error=ENODATA;
  }
  if(need_setting&&i==1204){
   if((uint8_t)header!=15||selector!=1||size!=4356){error=EINVAL;break;}
   if(!ssx3_grid_world_load(grid,&load,2,15,selector,expanded+at+8,size,0)){error=EIO;break;}
   setting_loaded=1;
  }
  if(i==1212){
   if((uint8_t)header!=18||selector!=1||size!=72){error=EINVAL;break;}
   if(!ssx3_grid_world_load(grid,&load,2,18,selector,expanded+at+8,size,0)){
    error=load.marker.native_error?load.marker.native_error:EIO;break;
   }
   marker_loaded=1;
  }
  if(paths_loaded&&marker_loaded&&(!need_setting||setting_loaded)){error=0;break;}
  at+=8+size;
 }


 if(!error&&need_setting){
  if(descriptor.section_count<=12||descriptor.group_count<=48||
     !ssx3_grid_world_open_category(grid,12,descriptor.sections[12].resource_counts)||
     !ssx3_grid_world_open_group(grid,47,descriptor.groups[47].records)){error=EIO;goto done;}
  start=descriptor.groups[47].offset;end=descriptor.groups[48].offset;
  if(start<0||end<=start){error=EINVAL;goto done;}
  bytes=(size_t)(end-start);
  unsigned char *next_encoded=realloc(encoded,bytes);if(!next_encoded){error=ENOMEM;goto done;}
  encoded=next_encoded;
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,.priority=100,
   .input.read={file,start,encoded,bytes}};
  error=group_file_job(files,&q);if(error)goto done;if(q.result.transferred!=bytes){error=EIO;goto done;}
  free(expanded);expanded=NULL;used=0;at=0;ended=0;
  while(at<bytes){
   if(bytes-at<8){error=EINVAL;goto done;}uint32_t size;memcpy(&size,encoded+at+4,4);
   if(size<8||size>bytes-at||(memcmp(encoded+at,"CBXS",4)&&memcmp(encoded+at,"CEND",4))){error=EINVAL;goto done;}
   size_t allocation=0,written=0;
   if(ssx3_scene_refpack_allocation(encoded+at+8,size-8,&allocation)!=SSX3_SCENE_EXPAND_OK||
      allocation>0x14000||allocation>SIZE_MAX-used){error=EINVAL;goto done;}
   unsigned char *next=realloc(expanded,used+allocation);if(!next){error=ENOMEM;goto done;}expanded=next;
   if(ssx3_scene_refpack_decode(encoded+at+8,size-8,expanded+used,allocation,&written)!=SSX3_SCENE_EXPAND_OK||written!=allocation){error=EINVAL;goto done;}
   used+=written;ended=!memcmp(encoded+at,"CEND",4);at+=size;if(ended)break;
  }
  if(!ended){error=EINVAL;goto done;}
  at=0;error=ENODATA;
  for(unsigned i=0;i<descriptor.groups[47].records;i++){
   if(at>used||used-at<8){error=EINVAL;break;}uint32_t header,selector;
   memcpy(&header,expanded+at,4);memcpy(&selector,expanded+at+4,4);size_t size=header>>8;
   if(size>used-at-8){error=EINVAL;break;}
   if(i==1028){
    if((uint8_t)header!=15||selector!=12||size!=8576){error=EINVAL;break;}
    if(!ssx3_grid_world_load(grid,&load,47,15,selector,expanded+at+8,size,0)){error=EIO;break;}
    error=0;break;
   }
   at+=8+size;
  }
 }

 done:
 if(world->parent.grid.world.world&&!ssx3_grid_world_load_close(&world->parent.grid.world,&load))abort();
 free(encoded);free(expanded);ssx3_grid_descriptor_close(&descriptor);
 if(file){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_CLOSE,.priority=100,.input.close={file}};
  if(group_file_job(files,&q)){fputs("Player track retained file\n",stderr);abort();}}
 if(!ssx3_ui_file_close(&descriptor_file,files,100)){fputs("Player track retained descriptor\n",stderr);abort();}
 if(!error||world->parent.grid.world.world){*retained_provider=provider;provider=NULL;}
  if(provider){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={provider}};
  if(group_file_job(files,&q)){fputs("Player track retained provider\n",stderr);abort();}}
 return error;
}
static int group_ring_nonzero(struct ssx3_sound_device *device,int *nonzero)
{
 ssx3_native_audio_voice_status status={0};
 int error=ssx3_native_audio_voice_status_get(ssx3_audio_output_owner_voice(device->output),&status);
 if(error)return error;
 int16_t pcm[2400*6];if(status.source.size!=sizeof pcm)return EINVAL;
 ssx3_native_audio_backing backing=ssx3_audio_buffers_backing(device->buffers);
 void *loan=NULL,*operation=NULL;size_t actual=0;
 error=backing.retain(backing.owner,status.source,&loan);
 if(!error)error=backing.begin(backing.owner,&operation);
 if(!error)error=backing.read(backing.owner,operation,loan,0,pcm,sizeof pcm,&actual);
 if(operation)backing.end(backing.owner,operation);
 if(loan){int e=backing.release(backing.owner,loan);if(!error)error=e;}
 if(error)return error;if(actual!=sizeof pcm)return EIO;
 for(size_t i=0;i<sizeof pcm/sizeof pcm[0];i++)if(pcm[i]){*nonzero=1;break;}
 return 0;
}
static int group_stop_nonspatial(struct ssx3_native_sound_context *sound,int32_t *handle)
{
 if(*handle<0)return 0;
 struct ssx3_sound_group_monitor_binding binding;
 int error=ssx3_sound_midi_monitor_binding(&sound->events.midi_tick,&binding);if(error)return error;
 struct ssx3_audio_channel_actor *actor=sound->events.midi_tick.ticks->actor;
 error=ssx3_native_audio_actor_lock(actor);if(error)return error;
 int32_t game=0;error=binding.ops->stop_locked(binding.receiver,*handle,&game);
 if(!error)*handle=-1;
 int unlock=ssx3_native_audio_actor_unlock(actor);return error?error:unlock;
}
static int group_wait_effect_retired(struct ssx3_native_sound_context *sound,int32_t handle)
{
 struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
 for(unsigned i=0;i<5000;i++){
  int error=atomic_load(&sound->process->device.tick.error);if(error)return error;
  error=ssx3_native_audio_actor_lock(pool->actor);if(error)return error;
  int retired=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle)==NULL;
  error=ssx3_native_audio_actor_unlock(pool->actor);if(error)return error;if(retired)return 0;
  struct timespec delay={0,1000000};if(nanosleep(&delay,NULL))return errno;
 }
 return ETIMEDOUT;
}
/* A standalone real event uses the cluster's actual bank/instrument; it does
 * not take ownership of, or change, the cluster's monitor cell. */
static int group_check_effect_range(struct ssx3_native_sound_context *sound,int32_t bank,int32_t instrument)
{
 struct ssx3_sound_inherited *inherited=&sound->inherited;
 struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
 struct ssx3_sound_bank_monitor *monitor=NULL,*first_cell=NULL;
 struct ssx3_audio_event_retained partial={0};int32_t unmonitored=-1;
 int error=0,frame=inherited->context.depth;float limit=1.0f;
 if(frame<0||frame>=4)return EINVAL;
 for(unsigned pass=0;pass<2;pass++){
  struct ssx3_audio_event_request request=inherited->context.current[frame];
  request.layer.volume=0;
  struct ssx3_audio_event_result started=ssx3_audio_event_start_owned(inherited->effects.banks,pool,
   inherited->effects.notifications,&sound->process->device.random,(int16_t)bank,(size_t)instrument,&request,&partial);
  unmonitored=started.game_result;
  if(started.native_error||started.partial||unmonitored<0){error=started.native_error?started.native_error:ENODATA;goto cleanup;}
  error=ssx3_sound_monitor_open_effect(inherited,unmonitored,bank,instrument,100,&monitor);
  if(error||!monitor){if(!error)error=ENOSPC;goto cleanup;}
  unmonitored=-1;
  if(!pass)first_cell=monitor;else if(monitor!=first_cell){error=EIO;goto cleanup;}
  monitor->close_on_end=0;monitor->external_volume=0;memcpy(&monitor->vanish,&limit,sizeof limit);
  if(!pass){
   int32_t old=monitor->handle;int in_range=0;
   error=ssx3_sound_monitor_update_range(inherited,monitor,2.0f,&in_range);
   if(error||in_range||monitor->enabled||!monitor->notification_state){if(!error)error=EIO;goto cleanup;}
   error=group_wait_effect_retired(sound,old);if(error)goto cleanup;
   error=ssx3_sound_monitor_update_range(inherited,monitor,0.0f,&in_range);
   if(error||!in_range||monitor->handle<0||monitor->handle==old){if(!error)error=EIO;goto cleanup;}
   error=ssx3_native_audio_actor_lock(pool->actor);if(error)goto cleanup;
   int live=ssx3_audio_voice_pool_lookup(pool,(uint32_t)monitor->handle)!=NULL;
   error=ssx3_native_audio_actor_unlock(pool->actor);if(error)goto cleanup;
   if(!live){error=EIO;goto cleanup;}
  }
  int32_t last=monitor->handle;struct ssx3_sound_monitor_outcome outcome={0};
  error=ssx3_sound_monitor_reset(inherited,monitor,&outcome);
  if(error||!outcome.backend_completed){if(!error)error=EIO;goto cleanup;}
  monitor=NULL;error=group_wait_effect_retired(sound,last);if(error)goto cleanup;
 }
 fprintf(stderr,"GROUP_EFFECT_SPATIAL_RANGE_PASS scalar_distance real_bank_instrument stop_tick_retire_restart_monitor_reset_reuse\n");
 return 0;
cleanup:
 if(partial.count){int completed=0;int e=ssx3_audio_event_retained_abort(pool,&partial,&completed);if(!error)error=e?e:completed?0:EBUSY;}
 if(monitor&&monitor->mode==1){struct ssx3_sound_monitor_outcome outcome={0};int e=ssx3_sound_monitor_reset(inherited,monitor,&outcome);if(!error)error=e;}
 if(unmonitored>=0){int e=ssx3_native_audio_actor_lock(pool->actor);if(!e){
   struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)unmonitored);
   if(voice)e=ssx3_audio_voice_pool_release_locked(pool,voice);
   int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=unlock;
  }if(!error)error=e;}
 return error?error:EIO;
}
/* Wait for the actual audio tick to retire a faded MIDI player. */
static int group_wait_midi_retired(struct ssx3_native_sound_context *sound,int32_t handle)
{
 struct ssx3_audio_channel_actor *actor=sound->events.midi_tick.ticks->actor;
 for(unsigned i=0;i<5000;i++){
  int error=atomic_load(&sound->process->device.tick.error);if(error)return error;
  error=ssx3_native_audio_actor_lock(actor);if(error)return error;
  struct ssx3_sound_midi_player *p=&sound->events.midi_tick.players[(unsigned)handle&15u];
  int retired=p->handle!=handle||p->state==2;
  error=ssx3_native_audio_actor_unlock(actor);if(error)return error;if(retired)return 0;
  struct timespec delay={0,1000000};if(nanosleep(&delay,NULL))return errno;
 }
 return ETIMEDOUT;
}
/* Check the native voice service using real loaded bank bytes and the
 * preceding menu's real mapping. Do not enqueue an event or force the game's
 * chance/selection decision. This is not full Human/camera acceptance. */
static int player_speech_loan(struct ssx3_native_sound_context *sound,
 struct ssx3_player_human *human,struct ssx3_native_speech_entity *entity)
{
 struct ssx3_native_sound_process *process=sound->process;
 int error=0;const char *speech_stage="Sound context admission";
 #define SPEECH_LOAN_FAILURE(code) do {int report_error=(code); \
  fprintf(stderr,"PLAYER_SPEECH_LOAN_STOP stage=%s error=%d sound_ops=%u depth=%d source_phase=%u schedule_busy=%u selected0=%08x selected1=%08x\n", \
   speech_stage,report_error,process->script_operations,sound->inherited.context.depth,sound->source_update_phase, \
   process->speech_schedule.busy,process->speech_schedule.previous_event[0],process->speech_schedule.previous_event[1]); \
  for(unsigned report_i=0;report_i<10;report_i++){const struct ssx3_sound_speech_mapping *report_m=&sound->speech.timers[report_i]; \
   if(report_m->active)fprintf(stderr,"PLAYER_SPEECH_LOAN_MAPPING slot=%u voice=%d event=%04x category=%d remaining=%d entity=%d\n", \
    report_i,report_m->voice,(unsigned)report_m->event,report_m->category,report_m->remaining,report_m->entity!=NULL);} \
  for(unsigned report_i=0;report_i<16;report_i++){const struct ssx3_speech_pending_event *report_p=&process->speech_schedule.pending[report_i]; \
   if(report_p->active)fprintf(stderr,"PLAYER_SPEECH_LOAN_PENDING slot=%u event=%08x category=%u\n", \
    report_i,report_p->request.event_id,report_p->category);} \
  return report_error;}while(0)
 /* A genuinely full nested Sound context declines the launch after the
  * operation has acquired its Player loan. Abort must consume that actual
  * prefix and restore admission, without a fake voice or injected failure. */
 struct ssx3_sound_context *context=&sound->inherited.context;
 int32_t depth=context->depth;
 while(context->depth<3){error=ssx3_sound_context_push(context);if(error)SPEECH_LOAN_FAILURE(error);}
 speech_stage="full Sound context effect launch";
 struct ssx3_player_animation_sound_operation launch={0};int32_t ignored=-1;
 error=ssx3_player_position_sound_start(sound,&human->player,entity,0,81,127,
  &sound->settings.values[5].effective,NULL,&launch,&ignored);
 if(error!=EINVAL||!launch.active||!process->script_operations)SPEECH_LOAN_FAILURE(EIO);
 speech_stage="full Sound context launch abort";
 int launch_consumed=0;error=ssx3_player_animation_sound_abort(&launch,&launch_consumed);
 if(error!=EINVAL||!launch_consumed||launch.active||process->script_operations)SPEECH_LOAN_FAILURE(EIO);
 while(context->depth>depth){error=ssx3_sound_context_pop(context);if(error)SPEECH_LOAN_FAILURE(error);}
 speech_stage="existing voice record and mapping";
 struct ssx3_speech_play_request request={0};int have_record=0;
 for(size_t i=0;i<process->speech_banks.count&&!have_record;i++){
  const struct ssx3_speech_bank *bank=process->speech_banks.slots[i];if(!bank)continue;
  for(unsigned j=0;j<bank->record_count;j++){
   const struct ssx3_speech_bank_record *record=ssx3_speech_bank_record(bank,j);
   if(!record||!record->length)continue;
   request.bank_slot=bank->slot;request.offset=record->start;request.length=record->length;
   request.bank_variant=bank->variant;request.record=(uint8_t)j;have_record=1;break;
  }
 }
 if(!have_record){fprintf(stderr,"Player speech check: no decoded record in %zu bank slots\n",process->speech_banks.count);return ENODATA;}
 int32_t category=0,parameter=0;int found=0;
 for(unsigned i=0;i<10;i++){
  const struct ssx3_sound_speech_mapping *mapping=&sound->speech.timers[i];
  if(mapping->active&&mapping->voice==0&&mapping->event==0x20bc){
   if(mapping->entity||mapping->completion)return EBUSY;
   category=mapping->category;parameter=mapping->parameter;found=1;break;
  }
 }
 if(!found){fprintf(stderr,"Player speech check: original20BC mapping already retired\n");return ENODATA;}
 int completed=0;error=ssx3_sound_speech_clear_mapping(&sound->speech,0,0x20bc,&completed);
 if(error||!completed)SPEECH_LOAN_FAILURE(error?error:EBUSY);
 int accepted=0;error=ssx3_sound_speech_register_mapping_attempt(&sound->speech,0,0x20bc,
  entity,category,parameter,NULL,1,&accepted);
 if(error||!accepted)SPEECH_LOAN_FAILURE(error?error:ENOSPC);
 request.event_id=UINT32_C(0x010020bc); /* Existing menu mapping, not a new scheduled event. */
 speech_stage="existing 20BC voice launch";
 int32_t track=-1;error=ssx3_sound_speech_play_initial(&sound->speech,&request,&track);
 if(error)SPEECH_LOAN_FAILURE(error);if(track<0){fprintf(stderr,"Player speech check: voice declined real bank%d record%u offset%u\n",request.bank_slot,request.record,request.offset);return ENODATA;}
 speech_stage="20BC monitor and entity loan";
 size_t loans=0;error=ssx3_speech_player_entity_outstanding(entity,&loans);
 if(error||loans<2)SPEECH_LOAN_FAILURE(error?error:EIO); /* Mapping and real monitor. */
 struct ssx3_sound_bank_monitor *monitor=NULL;
 /*The same real Player now also owns a Rider effect-position monitor.
  * Select this actual speech stream by its mode AND returned track, not the
  * first position attachment shared by both legitimate Sound consumers. */
 for(unsigned i=0;i<64;i++)if(sound->inherited.monitors[i].mode==3&&sound->inherited.monitors[i].handle==track&&
    sound->inherited.monitors[i].attachment==&entity->position){
  monitor=&sound->inherited.monitors[i];break;
 }
  if(!monitor||monitor->mode!=3||entity->position.vector!=human->player.motion.position)SPEECH_LOAN_FAILURE(EIO);
  /* Queue admission alone does not exercise codec4. Let the actual device
   * thread consume this real record while Source services its real file I/O.
   * Positional launch volume remains source-muted; do not invent a listener
   * update, stop, elapsed sample or stream completion to make audio pass. */
   speech_stage="20BC actual playback";
   int progressed=0;
   for(unsigned i=0;i<4000;i++){
    int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native))SPEECH_LOAN_FAILURE(native?native:EIO);
    /* The actual scheduler advances tick; Source must dispatch its registered
     * stream callback too. File pumping alone cannot parse/start a stream. */
    ssx3_process_callbacks_dispatch(process->callbacks,0);
    error=atomic_load(&process->callbacks->error);if(error)SPEECH_LOAN_FAILURE(error);
   error=atomic_load(&process->device.tick.error);if(error)SPEECH_LOAN_FAILURE(error);
   struct ssx3_audio_track_query_result status={0};
   error=ssx3_sound_stream_track_query(monitor->stream,track,&status);if(error)SPEECH_LOAN_FAILURE(error);
   if(status.state==2&&status.elapsed_ms>0)progressed=1;
   if(status.state==3){if(!progressed)SPEECH_LOAN_FAILURE(EIO);break;}
   if(i==3999)SPEECH_LOAN_FAILURE(ETIMEDOUT);
   struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
  }
 /*Consume the real20B8 queued by balance through the actual speech
  * selector and playback callback. Do not choose its bank/record ourselves. */
 speech_stage="20B8 actual selection";
 int warning_selected=0,warning_category=-1;
 for(unsigned i=0;i<10;i++)if(sound->speech.timers[i].active&&sound->speech.timers[i].event==0x20b8&&
    sound->speech.timers[i].entity==entity)warning_category=sound->speech.timers[i].category;
 /* 11B950 observes voice readiness before prefetch and playback. Drive the
  * real Source Speech component once per observed scheduler tick, with real file
  * and stream callbacks between frames. This lets an earlier 20C2 request
  * use its actual voice and progress before another request is admitted. */
 uint32_t warning_tick=atomic_load(&process->callbacks->elapsed_ticks);
 for(unsigned wait=0;wait<10000;wait++){
  int pending=0;
  for(unsigned i=0;i<16;i++)if(process->speech_schedule.pending[i].active&&
      (process->speech_schedule.pending[i].request.event_id&0xffffu)==0x20b8u)pending=1;
  if((process->speech_schedule.previous_event[0]&0xffffu)==0x20b8u){warning_selected=1;break;}
  if(!pending&&!process->speech_schedule.dispatch.selected_count)break;
  int native=0;speech_stage="20B8 selection file pump";
  if(!ssx3_native_file_pump_actor(sound->files,&native))SPEECH_LOAN_FAILURE(native?native:EIO);
  speech_stage="20B8 selection callback dispatch";
  ssx3_process_callbacks_dispatch(process->callbacks,0);
  error=atomic_load(&process->callbacks->error);if(error)SPEECH_LOAN_FAILURE(error);
  speech_stage="20B8 selection device tick";
  error=atomic_load(&process->device.tick.error);if(error)SPEECH_LOAN_FAILURE(error);
  uint32_t now=atomic_load(&process->callbacks->elapsed_ticks);
  if(now!=warning_tick){
   warning_tick=now;speech_stage="20B8 selection Source Speech frame";
   error=ssx3_sound_speech_update_initial(&sound->speech,&process->speech_schedule,
     &process->speech_banks,&ssx3_process_speech_selection_flag);
   if(error)SPEECH_LOAN_FAILURE(error);
  }
  if(wait==9999)SPEECH_LOAN_FAILURE(ETIMEDOUT);
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }

 if(warning_selected){
  struct ssx3_sound_bank_monitor *warning=NULL;
  for(unsigned i=0;i<64;i++)if(sound->inherited.monitors[i].mode==3&&sound->inherited.monitors[i].handle!=track&&
     sound->inherited.monitors[i].attachment==&entity->position&&
     sound->inherited.monitors[i].subject.kind==SSX3_SOUND_SUBJECT_CATEGORY&&
     sound->inherited.monitors[i].subject.value.category==warning_category)warning=&sound->inherited.monitors[i];
  if(!warning)return ENODATA;
  speech_stage="20B8 actual playback";
  int heard=0,ended=0;
  for(unsigned i=0;i<10000;i++){
   int native=0;speech_stage="20B8 playback file pump";
   if(!ssx3_native_file_pump_actor(sound->files,&native))SPEECH_LOAN_FAILURE(native?native:EIO);
   speech_stage="20B8 playback callback dispatch";ssx3_process_callbacks_dispatch(process->callbacks,0);
   error=atomic_load(&process->callbacks->error);if(error)SPEECH_LOAN_FAILURE(error);
   speech_stage="20B8 playback device tick";error=atomic_load(&process->device.tick.error);if(error)SPEECH_LOAN_FAILURE(error);
   struct ssx3_audio_track_query_result status={0};
   speech_stage="20B8 playback track query";
   error=ssx3_sound_stream_track_query(warning->stream,warning->handle,&status);if(error)SPEECH_LOAN_FAILURE(error);
   if(status.state==2&&status.elapsed_ms>0)heard=1;
   if(status.state==3){ended=1;break;}
   struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
  }
  if(!heard||!ended)SPEECH_LOAN_FAILURE(ETIMEDOUT);
  puts("PLAYER_LEAN_WARNING_PLAYBACK_PASS actual_queued_20B8_source_selection_bank_record positional_voice_real_device_progress_natural_completion no_supplied_speech_choice_or_completion");
 }else puts("PLAYER_LEAN_WARNING_PLAYBACK_DECLINED actual_source_selection_no20B8_start not_playback_qualified");
 speech_stage="existing mapping and subject retirement";
 /* Expiry retires the mapping; the real monitor retains its own position. */
 for(unsigned i=0;i<180;i++)ssx3_sound_speech_tick_timers(&sound->speech);
 error=ssx3_speech_player_entity_outstanding(entity,&loans);
 if(error||loans<1)SPEECH_LOAN_FAILURE(error?error:EIO);
 struct ssx3_sound_player_stop stop={0};completed=0;
 error=ssx3_sound_player_stop(sound,&human->player,&stop,&completed);
 if(error||!completed)SPEECH_LOAN_FAILURE(error?error:EBUSY);
 error=ssx3_speech_player_entity_begin_retire(entity);if(error)SPEECH_LOAN_FAILURE(error);
 if(ssx3_speech_player_entity_retain(entity)!=EBUSY||ssx3_speech_player_entity_close(entity)!=EBUSY)SPEECH_LOAN_FAILURE(EIO);
 #undef SPEECH_LOAN_FAILURE
 return 0;
}
/* One Source-serialized fixture owns backing across nested UI retirement and
 * the real outer Sound close. This storage never enters production. */
struct dynamic_audio_owner {
 struct ssx3_native_sound_process sound;
 struct ssx3_process_exit_callbacks exits;
 struct ssx3_world_audio_process world_audio;
 struct ssx3_native_game_start_services *start;
 struct ssx3_native_file_provider *audio_provider,*speech_provider;
 struct ssx3_native_file_channel *files;
 struct ssx3_game_services_owner *services;
 struct ssx3_native_game_scheduler *scheduler;
};
static struct dynamic_audio_owner *dynamic_audio;
#include "shared_fixture_types.inc"
static struct player_speech_fixture {
  struct shared_fixture shared_fixture;
  struct replay41_restore_probe *replay41_restore;
  struct {struct ssx3_native_game_process_context *process;struct ssx3_native_game_state *module;struct ssx3_native_gameplay_state *game;double deadline;unsigned reported,observed_consumed;} production_retirement;
  struct ssx3_player_human *human;
  struct ssx3_gameplay_hud_ui gameplay_hud;
  struct ssx3_native_gameplay_state game;
  struct ssx3_gameplay_world world;
  struct ssx3_gameplay_loader loader;
  struct ssx3_gameplay_cc990_roster extracted_fx;
  struct ssx3_avalanche_restore avalanche_restore;
  struct ssx3_scene_setting_world settings;
   unsigned opened_effect_buckets,restore_controller,restore_second_controller,sound_loan;
   int32_t final_controller_port,final_second_controller_port;
   unsigned restore_hud47_mode;int32_t hud47_prior_session,hud47_prior_base,hud47_prior_variant,hud47_prior_category,hud47_prior_event,hud47_prior_course;
   struct ssx3_native_script_runtime scripts;
   struct ssx3_native_script_embedded script_embedded;
   struct ssx3_native_script_archive_slots local_script_archives;
   struct ssx3_native_script_runtime *script_owner;
   struct ssx3_native_file_provider *script_provider;
   struct ssx3_animation_assets script_animations;
   struct ssx3_script_sound_resources script_sounds;
   struct ssx3_native_owned_archive *script_archive;
   const struct ssx3_native_archive_node *script_program;
   struct ssx3_native_script_task *script_task;
   struct ssx3_native_script_context *transition_context,*descriptor_contexts[10];
   int32_t script_course_id,saved_script_course;unsigned script_course_changed;
  struct ssx3_player_lifecycle_inputs inputs;
  struct ssx3_native_script_arena arena;
  struct ssx3_native_script_scope scope;
  struct ssx3_script_program_command command;
   struct ssx3_native_sound_context *sound;
    struct ssx3_native_file_provider *world_provider;
    struct ssx3_wscript_process world_scripts;
   struct ssx3_player_track_identifiers track_ids;unsigned char *original_track;size_t original_track_size;
   struct ssx3_animation_runtime animation;
   struct ssx3_player_animation_source source;
   struct ssx3_game_mode_selection load_mode;
   struct ssx3_player_reset_services reset;
  const char *stage;const int *live_priority;
  unsigned checked,score_completed,dynamic_completed,channel_completed,material35_completed,fence36_completed,class37_completed,camera32_completed,camera33_completed,audio46_completed,hud47_completed,loader30_completed,trail25_completed,spark26_completed,effects27_completed,manager28_completed;
} *player_speech_owner;
/* The grid owns marker records and the Script runtime owns their table.
 * Retire the real group before unbinding either borrowed owner. */
static int player_fixture_retire_markers(struct player_speech_fixture *f)
{
 struct ssx3_grid_world *grid=&f->world.parent.grid.world;
 if(!grid->world||!grid->script_markers)return 0;
 if(!f->script_owner||grid->script_markers!=&f->script_owner->markers||grid->script_identifiers!=&f->track_ids)return EINVAL;
 if(grid->groups&&grid->group_count>2&&!ssx3_grid_world_retire_group(grid,2))return EBUSY;
 for(unsigned i=0;i<50;i++)if(f->track_ids.identifier[i]==1){
  if(f->script_owner->markers.groups[i])return EBUSY;break;
 }
 return ssx3_grid_world_unbind_script_markers(grid);
}
static int player_fixture_rider_tick(struct player_speech_fixture *,struct ssx3_player *);
static struct ssx3_player_human *player_fixture_human(struct player_speech_fixture *f)
{return f->human?f->human:(f->game.players?f->game.players->owned_humans[0]:NULL);}
static int player_fixture_close_human(struct player_speech_fixture *f)
{
 if(f->game.players&&f->game.players->owned_humans[0])return ssx3_player_manager_retire_human(f->game.players,0);
 return f->human?ssx3_player_human_close(&f->human):0;
}
static int player_fixture_replay_input(struct player_speech_fixture *f)
{
 f->stage="actual Human input virtual, live binding, two Replay channels and retirement";
 struct ssx3_player_human *human=player_fixture_human(f),*other=NULL;
 struct ssx3_native_replay *replay=f->game.replay;
 struct ssx3_replay_input_channel *a=human->replay_input;
 if(!a||a->count||replay->state!=15||replay->input_gate_601||replay->input_gate_602||replay->input_capacity_stop)return EIO;
 int e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
 struct ssx3_replay_input_channel *b=other->replay_input;
 if(!b||a==b||other->player.physics.submode!=14){e=EIO;goto done;}
 struct ssx3_replay_input_channel *declined=NULL;
 e=ssx3_replay_input_history_acquire(&replay->input,&declined);if(e||declined){e=EIO;goto done;}
 struct ssx3_replay_input_record expected,packet;
 e=ssx3_player_input_encode(human->player.input,human->player.physics.submode,&expected);if(e)goto done;
 e=ssx3_player_read_input(&human->player,&packet);if(e)goto done;
 if(memcmp(&packet,&expected,sizeof packet)||a->count){e=EIO;goto done;}
 /* Explicit inputs to F0060's input-only switch. No Replay state-entry,
  * frame recording/playback, clock tick or gameplay completion is supplied. */
 replay->state=0;
 for(unsigned i=0;i<16;i++){
  e=ssx3_player_read_input(&human->player,&packet);if(e)goto done;
  if(memcmp(&packet,&expected,sizeof packet)){e=EIO;goto done;}
 }
 for(unsigned i=0;i<3;i++){e=ssx3_player_read_input(&other->player,&packet);if(e)goto done;}
 if(a->count!=1||a->records[0].first!=(expected.first|16)||a->records[0].second!=expected.second||
    b->count!=1||b->records[0].first!=3||b->records[0].second){e=EIO;goto done;}
 replay->input_gate_601=1;e=ssx3_player_read_input(&human->player,&packet);replay->input_gate_601=0;if(e)goto done;
 replay->input_gate_602=1;e=ssx3_player_read_input(&human->player,&packet);replay->input_gate_602=0;if(e)goto done;
 replay->input_capacity_stop=1;e=ssx3_player_read_input(&human->player,&packet);replay->input_capacity_stop=0;if(e)goto done;
 if(a->count!=1||(a->records[0].first&0xfffu)!=16){e=EIO;goto done;}
 for(unsigned i=0;i<3;i++){
  replay->state=i==0?1:i==1?2:4;
  e=ssx3_player_read_input(&human->player,&packet);if(e)goto done;
  if(packet.first!=(expected.first|16)||packet.second!=expected.second||a->remaining!=15-(int)i){e=EIO;goto done;}
  e=ssx3_player_read_input(&other->player,&packet);if(e)goto done;
  if(packet.first!=3||packet.second||b->remaining!=2-(int)i){e=EIO;goto done;}
 }
 e=ssx3_player_read_input(&other->player,&packet);if(e||packet.first||packet.second||b->cursor!=1){e=EIO;goto done;}
 int found;e=ssx3_replay_input_seek(a,15,&found);if(e||!found){e=EIO;goto done;}
 e=ssx3_player_read_input(&human->player,&packet);if(e||a->cursor!=1){e=EIO;goto done;}
 e=ssx3_player_read_input(&human->player,&packet);if(e||packet.first||packet.second){e=EIO;goto done;}
 /* Inactive/default switch arms preserve the live packet and all cursors.
  * F0060's original result is not an error or readiness publication. */
 for(int32_t state=-1;state<=16;state++){
  if(state==0||state==1||state==2||state==4)continue;
  replay->state=state;int result;
  packet=expected;e=ssx3_native_replay_input(replay,a,&packet,&result);if(e)goto done;
  int want=state==10||state==11||state==12||state==14?0:1;
  if(result!=want||memcmp(&packet,&expected,sizeof packet)||a->cursor!=1||a->remaining){e=EIO;goto done;}
 }
 ssx3_replay_input_channel_reset(a);
 e=ssx3_player_human_close(&other);if(e)goto done;
 e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
 if(!other->replay_input||other->replay_input->count||other->replay_input->cursor||other->replay_input->remaining){e=EIO;goto done;}
 done:
 replay->state=15;replay->input_gate_601=replay->input_gate_602=replay->input_capacity_stop=0;
 if(other){int close=ssx3_player_human_close(&other);if(close){fprintf(stderr,"Replay input fixture retained Human: %d\n",close);abort();}}
 if(!e)puts("PLAYER_REPLAY_INPUT_PASS actual_Human_virtual live_binding_and_Physics_submode second_real_Human distinct_owned_channels recording_gates input_state_switch seek_exhaustion retirement_slot_reuse no_full_Player_update_139C0_or_Replay_timeline_acceptance");
 return e;
}
static int player_fixture_open_views(struct player_speech_fixture *f,struct ssx3_native_game_action_owner *actions,int failures)
{
 struct ssx3_native_game_process_context *process=f->game.process;
 struct ssx3_player_human *h=player_fixture_human(f);if(!h)return ENODATA;
 unsigned before=actions->player_borrowers;
 struct ssx3_native_ui_controller saved=actions->controllers[0];
 f->stage="GameView constructor partial unsupported factory cleanup";
 if(failures){
  int32_t preferred=process->camera.preferred_camera[0];process->camera.preferred_camera[0]=0x3f;
  int e=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,1);
  process->camera.preferred_camera[0]=preferred;
  if(e!=ENOTSUP||!f->game.views||f->game.views->construction_error!=ENOTSUP||
     !f->world.view_borrowers||!h->player.camera_borrowers)return EIO;
  if(ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,1)!=EBUSY)return EIO;
  e=ssx3_native_gameplay_close_views(&f->game);if(e)return e;
  if(f->world.view_borrowers||h->player.camera_borrowers||actions->player_borrowers!=before)return EIO;
  f->stage="GameView far Chase preferred construction and complete reuse";
  process->camera.preferred_camera[0]=0x3e;
  e=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,1);
  process->camera.preferred_camera[0]=preferred;if(e)return e;
  if(ssx3_game_view_algorithm_selection(f->game.views->owned_views[0]->controller->algorithms->first->algorithm)!=0x3e)return EIO;
  e=ssx3_native_gameplay_close_views(&f->game);if(e)return e;
  if(f->world.view_borrowers||h->player.camera_borrowers||actions->player_borrowers!=before)return EIO;
 }
 f->stage="GameModule GameViewMan real three-controller construction";
 f->stage="GameView effect-settings construction";
 if(!f->game.effect_settings){int e=ssx3_native_gameplay_open_effect_settings(&f->game);if(e)return e;}
 f->stage="GameView live view construction";
 int e=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,1);
 if(e){
  struct ssx3_menu_mesh_scene *scene=h->player.scene_lifetime?ssx3_menu_scene_lifetime_scene(h->player.scene_lifetime):h->player.scene_load.scene;
  fprintf(stderr,"GameView construct error=%d mode=%d submode=%d head=%d scene=%d poses=%d pose_count=%zu contact=%d tick=%u view_error=%d\n",
   e,h->player.physics.mode,h->player.physics.submode,h->player.load_prefix.binding.head,scene!=NULL,
   scene&&scene->bone_transforms,scene?scene->pose_count:0,h->player.contact_physics!=NULL,
   ssx3_player_manager_tick(f->game.players),f->game.views?f->game.views->construction_error:0);
  return e;
 }
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 if(!v||f->game.views->controllers[0]!=v->controller||v->controller->outer_view!=v||
    f->game.views->cameras[0]!=&v->camera||f->game.splash.views[0]!=v||
    f->game.splash.camera_positions[0]!=v->camera.position||v->selected_controller!=2||
    v->manual->algorithms->count!=1||v->controller->algorithms->count!=1||v->script->algorithms->count||
    v->camera.target_projection[1]!=30.0f||v->camera.target_projection[2]!=30000.0f||
    v->controller->input!=&actions->controllers[0]||v->manual->input!=&actions->controllers[0]||
    v->script->input!=&actions->controllers[0]||actions->player_borrowers!=before+3||
    memcmp(&saved,&actions->controllers[0],sizeof saved))return EIO;
 for(unsigned i=0;i<2;i++){
  struct ssx3_game_view_script_object *o=v->script->objects[i];
  if(!o||o->module.kind!=1||o->module.count||o->module.active_groups||
     o->module.registry_slot>=20||f->script_owner->observers.modules[o->module.registry_slot]!=&o->module)return EIO;
 }
 f->stage="GameView manual select";
 uint32_t tick=ssx3_player_manager_tick(f->game.players);
 e=ssx3_game_view_manual_select(v,0x50,tick);if(e)return e;
 e=ssx3_game_view_manual_select(v,0x51,tick);if(e)return e;
 if(v->manual->algorithms->count!=1||ssx3_native_game_actions_close(actions)||
    ssx3_player_manager_retire_human(f->game.players,0)!=EBUSY||!h->player.physics.constructed)return EIO;
 if(!process->effect_buckets.opened){e=ssx3_game_effect_buckets_open(&process->effect_buckets,9);if(e)return e;f->opened_effect_buckets=1;}
 f->stage="GameView transition and Splash construction";
 e=ssx3_native_gameplay_open_view_effects(&f->game,&f->script_owner->observers);if(e)return e;
 return 0;
}
static int player_fixture_camera_reset(struct player_speech_fixture *f)
{
 f->stage="Player placement camera reset versus separate TransitionMan reset";
 struct ssx3_transition_shape_pool *pool=&f->game.process->transition_shapes;
 const float color[4]={0,0,0,1};
 struct ssx3_transition_shape *first=ssx3_transition_shape_solid(pool,color),*other=ssx3_transition_shape_linear(pool,color,0,1);
 if(!first||!other)return ENOMEM;
 int e=ssx3_transition_manager_start_plain(f->game.transition[0],1,first,NULL,1,0,1,NULL);if(e)return e;
 e=ssx3_transition_manager_start_plain(f->game.transition[1],2,other,NULL,1,0,1,NULL);if(e)return e;
 e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));if(e)return e;
 if(!f->game.transition[0]->active||f->game.transition[0]->mode!=1||f->game.transition[0]->first!=first)return EIO;
 e=ssx3_player_reset(&player_fixture_human(f)->player,&f->reset);if(e)return e;
 if(f->game.transition[0]->active||f->game.transition[0]->mode||f->game.transition[0]->first||
    !f->game.transition[1]->active||f->game.transition[1]->mode!=2||f->game.transition[1]->first!=other)return EIO;
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 for(unsigned i=0;i<4;i++)if(!isfinite(v->chase.camera.position[i])||!isfinite(v->chase.camera.orientation[i]))return EDOM;
 return 0;
}
static int player_fixture_manual_frames(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 f->stage="Manual/Editor actual pose/view/projection setting queries and GPU consumer";
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_renderer *r=f->world.render->renderer;
 if(!render||!render->renderer||&render->renderer->renderer!=r)return EINVAL;
  int e=ssx3_game_view_select_controller(v,3);if(e)return e;
  if(ssx3_game_view_update(v)!=ENOTSUP||v->frame_ready)return EIO;
 struct ssx3_player *p=&player_fixture_human(f)->player;
  e=ssx3_game_view_select_controller(v,1);if(e)return e;
 if(!ssx3_renderer_view_stack_push(r,&render->view))return EIO;
 for(unsigned algorithm=0;algorithm<2;algorithm++){
  e=ssx3_game_view_manual_select(v,algorithm?0x50:0x51,ssx3_player_manager_tick(f->game.players));if(e)break;
  struct ssx3_game_view_algorithm *a=algorithm?v->manual->editor:v->manual->manual;
  float position[4];memcpy(position,p->motion.position,sizeof position);
  position[0]-=400.0f;position[2]+=100.0f;
  e=ssx3_game_view_algorithm_manual_input(a,position,algorithm?0.1f:0.0f,algorithm?0.2f:0.0f);if(e)break;
  for(unsigned frame=0;frame<3;frame++){
   e=ssx3_game_view_update(v);if(e)break;
   if(!v->frame_ready||v->camera.projection[0]!=f->game.process->camera.initial_field_of_view||
      v->camera.projection[1]!=30.0f||v->camera.projection[2]!=30000.0f){e=EIO;break;}
   for(unsigned i=0;i<4;i++)if(!isfinite(v->camera.position[i])||!isfinite(v->camera.orientation[i]))e=EDOM;
   if(e)break;
   e=ssx3_game_view_apply(v,&render->view);if(e)break;
   unsigned bank=(unsigned)(r->frame_number%2);size_t before=banks->bank[bank].used;
   ssx3_menu_scene_draw(p->scene_lifetime,r,banks,0,1,1);
   if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
   if(banks->bank[bank].used<=before){e=ENODATA;break;}
   ssx3_native_renderer_frame(r,banks);
   if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
  }
  if(e)break;
 }
 if(!ssx3_renderer_view_stack_pop(r,&render->view)&&!e)e=EIO;
 int restored=ssx3_game_view_select_controller(v,2);if(!e)e=restored;
  if(!e)puts("PLAYER_MANUAL_CAMERA_PASS actual_Manual_Editor_setters matrix_quaternion_outer_pose native_view_projection nine_camera_setting_queries real_absent_layer_defaults loaded_Player_mesh_Vulkan_queue_six_frames active_Script_camera_still_refuses no_visibility_or_gameplay_acceptance");
  return e;
 }
static int player_fixture_chase_frames(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 f->stage="default Chase controller frame, real World collision, shake, outer pose and GPU consumer";
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_renderer *r=f->world.render->renderer;struct ssx3_player *p=&player_fixture_human(f)->player;
 if(v->selected_controller!=2||!f->game.player_world||!render||f->game.replay->state!=15)return EINVAL;
 if(!ssx3_renderer_view_stack_push(r,&render->view))return EIO;
 /* This is a direct real5B3C0 camera operation, not a manufactured gameplay
  * collision/event or a changed Player scalar/velocity/Physics decision. */
 int e=ssx3_game_view_request_shake(v,4,1.0f,0.0f);
 uint32_t draws=f->world.render->random.counter;
 for(unsigned frame=0;!e&&frame<8;frame++){
  e=ssx3_game_view_update(v);if(e)break;
  if(!v->frame_ready||v->controller->update_error||v->camera.projection[1]!=30.0f||
     v->camera.projection[2]!=30000.0f||v->placement_hint.patch){e=EIO;break;}
  if(!frame&&(f->world.render->random.counter-draws!=12u||!v->flag_449||!v->chase.shake.active)){e=EIO;break;}
  if(frame==1&&(v->chase.shake.active||!(v->chase.shake.fade>1.9f&&v->chase.shake.fade<2.0f))){e=EIO;break;}
  for(unsigned i=0;i<4;i++)if(!isfinite(v->camera.position[i])||!isfinite(v->camera.orientation[i]))e=EDOM;
  for(unsigned i=3;i<6;i++)if(v->chase.shake.elapsed[i]!=0.0f)e=EIO;
  if(e)break;
  e=ssx3_game_view_apply(v,&render->view);if(e)break;
  unsigned bank=(unsigned)(r->frame_number%2);size_t before=banks->bank[bank].used;
  ssx3_menu_scene_draw(p->scene_lifetime,r,banks,0,1,1);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
  if(banks->bank[bank].used<=before){e=ENODATA;break;}
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
 }
 if(!ssx3_renderer_view_stack_pop(r,&render->view)&&!e)e=EIO;
 if(!e)e=ssx3_game_view_controller_reset(v->controller,ssx3_player_manager_tick(f->game.players));
 if(!e&&(v->chase.shake.active||v->chase.shake.fade!=0.0f))e=EIO;
 if(!e)puts("PLAYER_CHASE_FRAME_PASS actual_default3_single_node_update stored_pose_and_target persistent_hint_World_query authored_patch_mask_decline real_shake_request_12_RNG_draws_release_fade original_second_bank_frozen_elapsed preserved outer_pose_projection loaded_Player_mesh_Vulkan_eight_frames reset_cleanup no_positive_contact_or_gameplay_acceptance");
 return e;
}
/* Read actual owned algorithm outputs AFTER the production update. These
 * finite-resource references never supply a pose, weight or query result to it. */
static int player_fixture_weighted_pose(struct player_speech_fixture *f,struct ssx3_game_view *v,int *different)
{
 struct ssx3_game_view_algorithm_list *list=v->controller->algorithms;
 struct ssx3_game_view_algorithm_sample actual,first;
 int e=ssx3_game_view_algorithms_pose(list,f->world.render,&actual);if(e)return e;
 e=ssx3_game_view_algorithm_sample(list->first->algorithm,f->world.render,&first);if(e)return e;
 if(actual.blended!=(list->count>1))return EIO;
 __m128 eye=_mm_loadu_ps(f->world.render->zero_vector),target=eye;
 float total=0.0f,raw_total=0.0f,projection[3]={0};
 for(struct ssx3_game_view_algorithm_node *n=list->first;n;n=n->next){
  struct ssx3_game_view_algorithm_sample sample;
  e=ssx3_game_view_algorithm_sample(n->algorithm,f->world.render,&sample);if(e)return e;
  if(memcmp(sample.position,first.position,sizeof sample.position)||memcmp(sample.target,first.target,sizeof sample.target))*different=1;
  if(n->pose_weight>0.0001f){
   total+=n->pose_weight;float incoming=n->pose_weight/total,retained=1.0f-incoming;
   eye=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(sample.position),_mm_set1_ps(incoming)),_mm_mul_ps(eye,_mm_set1_ps(retained)));
   target=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(sample.target),_mm_set1_ps(incoming)),_mm_mul_ps(target,_mm_set1_ps(retained)));
  }
  if(n->weight!=0.0f){
   raw_total+=n->weight;float incoming=n->weight/raw_total,retained=1.0f-incoming;
   for(unsigned i=0;i<3;i++){
    /* For these positive normal F32 inputs, the original PC24 product
     * spill widths equal explicit F32 products; do not contract an FMA. */
    volatile float a=sample.projection[i]*incoming,b=projection[i]*retained;
    projection[i]=a+b;
   }
  }
 }
 float position[4],look[4],native_projection[3];
 if(list->count==1){memcpy(position,first.position,sizeof position);memcpy(look,first.target,sizeof look);}
 else {_mm_storeu_ps(position,eye);_mm_storeu_ps(look,target);position[3]=look[3]=1.0f;}
 if(memcmp(position,actual.position,sizeof position)||memcmp(look,actual.target,sizeof look)||
    memcmp(look,v->chase.calculation.target_position,sizeof look))return EIO;
 e=ssx3_game_view_algorithms_projection(list,native_projection);if(e)return e;
 return memcmp(projection,native_projection,sizeof projection)?EIO:0;
}
static int player_fixture_weighted_frames(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 f->stage="weighted Chase incoming/outgoing update, interruption, owned retirement and native pose consumer";
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 struct ssx3_game_view_algorithm_list *list=v->controller->algorithms;
 struct ssx3_player *p=&player_fixture_human(f)->player;unsigned borrowers=p->camera_borrowers;
 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 uint32_t tick=ssx3_player_manager_tick(f->game.players);
 if(list->count!=1||list->retiring)return EIO;
 /* Direct66DB0/5EA60 selection inputs, not manufactured Physics or Script
  * events. The second request genuinely interrupts the first transition. */
 int e=ssx3_game_view_controller_select(v->controller,0x3d,0,0.25f,tick);if(e)return e;
 if(list->count!=2||p->camera_borrowers!=borrowers+1)return EIO;
 if(!ssx3_renderer_view_stack_push(r,&render->view))return EIO;
 int different=0;
 for(unsigned frame=0;frame<9;frame++){
  if(frame==1){e=ssx3_game_view_controller_select(v->controller,0x3d,0,0.125f,tick);if(e)break;}
  f->stage="weighted Chase production frame update";
  e=ssx3_game_view_update(v);if(e)break;
  f->stage="weighted Chase raw/cubic weights and actual Player loans";
  unsigned count=frame==0||(frame>=2&&frame<6)?2u:frame==1?3u:1u;
  if(list->count!=count||list->retiring||p->camera_borrowers!=borrowers+count-1||!v->frame_ready){e=EIO;break;}
  if(frame==0&&(list->first->weight!=0.25f||list->first->pose_weight!=0.15625f||
     list->first->next->weight!=0.75f||list->first->next->pose_weight!=0.84375f)){e=EIO;break;}
  if(frame==1&&(list->first->weight!=0.125f||list->first->pose_weight!=0.04296875f||
     list->first->next->weight!=0.125f||list->first->next->next->weight!=0.625f)){e=EIO;break;}
  f->stage="weighted Chase finite live eye/target and raw projection reference";
  e=player_fixture_weighted_pose(f,v,&different);if(e)break;
  f->stage="weighted Chase Player mesh Vulkan consumer";
  e=ssx3_game_view_apply(v,&render->view);if(e)break;
  unsigned bank=(unsigned)(r->frame_number%2);size_t before=banks->bank[bank].used;
  ssx3_menu_scene_draw(p->scene_lifetime,r,banks,0,1,1);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
  if(banks->bank[bank].used<=before){e=ENODATA;break;}
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
 }
 if(!ssx3_renderer_view_stack_pop(r,&render->view)&&!e)e=EIO;
 if(!e&&(!different||list->first->weight!=1.0f||list->first->pose_weight!=1.0f||list->first->next))e=EIO;
 if(!e){
  f->stage="weighted Chase active transition retained for real enclosing retirement";
  /* Leave a genuine active transition for the existing enclosing Player
   * reset, Script enter/leave and GameView destruction/retirement checks. */
  e=ssx3_game_view_controller_select(v->controller,0x3d,0,0.25f,tick);
  if(!e)e=ssx3_game_view_update(v);
  if(!e&&(list->count!=2||p->camera_borrowers!=borrowers+1))e=EIO;
 }
 if(!e)puts("PLAYER_WEIGHTED_CAMERA_PASS actual_default3_selection two_then_three_owned_algorithms HEAD_step_decays_all_outgoing raw_and_cubic_weights separate_SSE_eye_target_and_raw_projection_reference nonidentical_live_outputs nine_Player_mesh_Vulkan_queue_frames real_outgoing_retirement active_blend_retained_for_enclosing_teardown no_new_interpolation_or_gameplay_acceptance");
 return e;
}
static int player_fixture_chase_classes(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 f->stage="distinct close/default/far Chase class construction, mixed transitions and retirement";
 struct ssx3_game_view *v=f->game.views->owned_views[0];
 struct ssx3_game_view_algorithm_list *list=v->controller->algorithms;
 struct ssx3_player *p=&player_fixture_human(f)->player;
 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 uint32_t tick=ssx3_player_manager_tick(f->game.players);
 unsigned borrowers=p->camera_borrowers-list->count;
 /*All are actual66DB0 inputs. Do not manufacture a Physics state to choose
  * a class, nor replace an unsupported algorithm with one of these classes. */
 int e=ssx3_game_view_controller_select(v->controller,0x3d,0,1.0f,tick);if(e)return e;
 struct ssx3_game_view_algorithm_sample normal,close,far;
 e=ssx3_game_view_algorithm_sample(list->first->algorithm,f->world.render,&normal);if(e)return e;
 e=ssx3_game_view_controller_select(v->controller,0x3c,0,1.0f,tick);if(e)return e;
 e=ssx3_game_view_algorithm_sample(list->first->algorithm,f->world.render,&close);if(e)return e;
 if(list->count!=1||ssx3_game_view_algorithm_selection(list->first->algorithm)!=0x3c||
    !memcmp(close.position,normal.position,sizeof close.position)||close.projection[0]==normal.projection[0])return EIO;
 e=ssx3_game_view_controller_select(v->controller,0x3e,0,1.0f,tick);if(e)return e;
 e=ssx3_game_view_algorithm_sample(list->first->algorithm,f->world.render,&far);if(e)return e;
 if(list->count!=1||ssx3_game_view_algorithm_selection(list->first->algorithm)!=0x3e||
    !memcmp(far.position,normal.position,sizeof far.position)||!memcmp(far.position,close.position,sizeof far.position)||
    far.projection[0]==normal.projection[0]||far.projection[0]==close.projection[0])return EIO;
 /* Start from a fully weighted far camera, then interrupt close->far with
  * default. This exercises all three distinct virtual calculation routes. */
 e=ssx3_game_view_update(v);if(e)return e;
 e=ssx3_game_view_controller_select(v->controller,0x3c,0,0.25f,tick);if(e)return e;
 if(!ssx3_renderer_view_stack_push(r,&render->view))return EIO;
 int different=0;
 for(unsigned frame=0;frame<9;frame++){
  if(frame==1){e=ssx3_game_view_controller_select(v->controller,0x3d,0,0.125f,tick);if(e)break;}
  e=ssx3_game_view_update(v);if(e)break;
  unsigned count=frame==0||(frame>=2&&frame<6)?2u:frame==1?3u:1u;
  if(list->count!=count||list->retiring||p->camera_borrowers!=borrowers+count){e=EIO;break;}
  if(frame==1&&(ssx3_game_view_algorithm_selection(list->first->algorithm)!=0x3d||
     ssx3_game_view_algorithm_selection(list->first->next->algorithm)!=0x3c||
     ssx3_game_view_algorithm_selection(list->first->next->next->algorithm)!=0x3e)){e=EIO;break;}
  e=player_fixture_weighted_pose(f,v,&different);if(e)break;
  e=ssx3_game_view_apply(v,&render->view);if(e)break;
  unsigned bank=(unsigned)(r->frame_number%2);size_t before=banks->bank[bank].used;
  ssx3_menu_scene_draw(p->scene_lifetime,r,banks,0,1,1);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
  if(banks->bank[bank].used<=before){e=ENODATA;break;}
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;break;}
 }
 if(!ssx3_renderer_view_stack_pop(r,&render->view)&&!e)e=EIO;
 if(!e&&(!different||list->count!=1||p->camera_borrowers!=borrowers+1))e=EIO;
 if(!e){
  e=ssx3_game_view_controller_select(v->controller,0x3e,0,0.25f,tick);
  if(!e)e=ssx3_game_view_update(v);
  if(!e&&(list->count!=2||p->camera_borrowers!=borrowers+2))e=EIO;
 }
 if(!e)puts("PLAYER_CHASE_CLASSES_PASS actual_609E0_60A90_60D60_classes distinct_reset_pose_and_FOV live_shared_keys_and_class_parameters mixed_two_three_one_weights nine_Player_mesh_Vulkan_frames real_Player_loan_retirement active_far_default_blend_for_enclosing_reset_Script_teardown no_mode5_Script_Replay_or_gameplay_acceptance");
 return e;
}
static int player_fixture_script_camera(struct player_speech_fixture *f,struct ssx3_player_human *human,
 struct ssx3_native_script_object *program,const int32_t roles[3],int course_index,struct ssx3_command_banks *banks)
{
 int native=0,error=0;
 struct ssx3_render_world *w=f->world.render;
 const struct ssx3_script_selection_services selection={f->game.players,f->inputs.characters,f->inputs.service_data,w,f->sound};
 struct ssx3_native_script_composite *composite=&f->script_embedded.composite[0];
 struct ssx3_game_view *script_view=f->game.views->owned_views[0];
 /* One real program context owns scope0 kind1, scope4 kind2, scope5 kind3 and the
  * authored scope1 type8 events. Component time is explicit. First cancel
  * with class2 live; then perform the full switch twice for reuse. */
 if(program->asset.scope_count<=5||program->asset.scopes[0].commands[0].observer_key!=2||
    program->asset.scopes[4].commands[0].observer_key!=0||program->asset.scopes[5].commands[0].observer_key!=0){error=ENODATA;goto done;}
 f->saved_script_course=f->game.process->game_mode.selection.course;
 if(!ssx3_game_services_mode_course(f->sound->process->services,course_index,&native)){error=native?native:EIO;goto done;}
 f->script_course_changed=1;
 struct ssx3_renderer *camera_renderer=w->renderer;
 struct ssx3_renderer_process *camera_render=f->game.process->startup->renderer_process;
 unsigned camera_frames=0;float first_script_view[3][16];
 for(unsigned cycle=0;cycle<3;cycle++){
  f->stage="Script camera descriptor and original scopes 0, 4, 5, 1";
  const int32_t camera_roles[3]={cycle==2?-1:0,roles[1],roles[2]};
  if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,camera_roles,&f->transition_context,&native)||
     !ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,cycle==1?1:0,0,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_task *task=f->transition_context->task;
  float camera_rate=cycle==1?0.5f:cycle==2?2.0f:1.0f;
  if(!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,camera_rate,&native)){error=native?native:EIO;goto done;}
  /* F3310 first frame initializes and flushes all six scopes in Source order. */
  uint32_t source_count=f->scripts.index.entries[0].key;
  if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;goto done;}
  if(f->scripts.index.entries[0].key!=source_count+1u||f->transition_context->source_state!=4||
     !task->scopes[2].ready||!task->scopes[3].ready){error=EIO;goto done;}
  struct ssx3_native_script_scope *relative=&task->scopes[0].values,*absolute=&task->scopes[4].values,*third=&task->scopes[5].values,*events=&task->scopes[1].values;
  struct ssx3_native_script_handler *relative_handler=relative->observer,*absolute_handler=absolute->observer,*third_handler=third->observer;
  if(!relative_handler||!absolute_handler||!third_handler||relative->count!=9||absolute->count!=10||third->count!=10||
     composite->subordinate[0].kind!=1||composite->subordinate[1].kind!=2||composite->subordinate[2].kind!=3||composite->module.active_groups!=1){error=EIO;goto done;}
  int8_t role_selector;memcpy(&role_selector,relative->command->encoded_metadata+34,1);
  struct ssx3_player *camera_player=NULL;
  error=ssx3_player_script_target(f->game.players,task->context->descriptor->roles,role_selector,&camera_player);
  if(error)goto done;
  if(role_selector!=0||(cycle==2?camera_player!=NULL:camera_player!=f->game.players->humans[0])){error=EIO;goto done;}
  if(!camera_player)camera_player=f->game.players->humans[0];
  if(!camera_player||!camera_player->scene_lifetime){error=ENODATA;goto done;}
  if(!camera_player->camera_borrowers){error=EIO;goto done;}
  unsigned player_borrowers=camera_player->camera_borrowers-1;
  if(!ssx3_renderer_view_stack_push(camera_renderer,&camera_render->view)){error=EIO;goto done;}
  const float frames[8]={0,30,90,120,180,230,260,320};float previous=0;
  unsigned frame_count=cycle?8:2;
  for(unsigned frame=0;frame<frame_count;frame++){
   f->stage="Script camera authored scope curves and channel switch";
   while(previous<frames[frame]){
    if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;break;}
    previous+=camera_rate;
   }
   if(error)break;
   previous=frames[frame];
   if(frame==7){
    if(script_view->script->active||script_view->script->algorithms->count||script_view->selected_controller!=2||
       composite->selectors[0]!=-1||composite->selectors[1]!=-1||camera_player->camera_borrowers!=player_borrowers){error=EIO;break;}
    continue;
   }
   unsigned class2=frame<2,third_camera=frame>=5,channel=class2||third_camera?0:1;
   struct ssx3_native_script_value_view event;ssx3_native_script_scope_first_value(events,&event);
   if(event.kind!=2||!event.current.count||!event.extra.events||event.extra.events->slot!=channel||
      event.extra.events->kind!=(class2?1u:third_camera?3u:2u)||!event.extra.events->extra||
      !event.extra.events->extra_bytes||*(const int8_t *)event.extra.events->extra!=8){error=EIO;break;}
   if(camera_player->camera_borrowers!=player_borrowers+(class2?1u:0u)){error=EIO;break;}
   struct ssx3_native_script_handler *handler=class2?relative_handler:third_camera?third_handler:absolute_handler;
   int32_t target_index=composite->selectors[channel];
   if(target_index<0||target_index>=2||composite->selectors[1-channel]!=-1){error=EIO;break;}
   struct ssx3_game_view_script_object *target=composite->channel_targets[target_index];
   if(!target||target->handler!=handler||!target->algorithm||!target->algorithm_linked||target->weight!=1.0f||
      target->module.active_groups!=1||handler->view_borrowers!=1||!script_view->script->active||
      script_view->script->algorithms->count!=1||script_view->selected_controller!=3||
      (!class2&&relative_handler->view_borrowers)){error=EIO;break;}
   if(!frame){
    f->stage="Script camera retained view and scope refusal";
    if(ssx3_game_view_close(script_view)!=EBUSY||!script_view->constructed||
       ssx3_native_script_scope_close_curves(relative,&native)||native!=EBUSY||
       relative->observer!=relative_handler||relative_handler->scope!=relative){error=EIO;break;}
    if(!cycle){
     f->stage="Script camera other-task selector arbitration and scope cleanup";
     struct ssx3_native_script_context **other=&f->descriptor_contexts[0];
     struct ssx3_game_view_script_object *old_target=target;
     struct ssx3_game_view_algorithm *old_algorithm=target->algorithm;
     if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,camera_roles,other,&native)||
        !ssx3_native_script_start_loaded(&f->scripts,*other,0,0,0,&native)){error=native?native:EIO;break;}
     if(!ssx3_native_script_task_scope_begin(&f->scripts,(*other)->task,0,0,&native)||
        (*other)->task->scopes[0].values.observer||!(*other)->task->scopes[0].ready||
        composite->enter_declined){error=native?native:EIO;break;}
     for(unsigned n=0;n<10;n++){size_t slot=composite->members[n]->registry_slot;
      if(slot>=30||f->scripts.observers.entries[slot].script_id!=task->script_id){error=EIO;break;}}
     if(error)break;
     if(!ssx3_native_script_stop_loaded(&f->scripts,*other,&native)){error=native?native:EIO;break;}*other=NULL;
     if(relative_handler->view_borrowers!=1||relative_handler->scope!=relative||
        old_target->handler!=relative_handler||old_target->algorithm!=old_algorithm||
        !old_target->algorithm_linked||script_view->script->algorithms->count!=1||
        script_view->selected_controller!=3||camera_player->camera_borrowers!=player_borrowers+1||
        f->transition_context->task!=task||!f->transition_context->started||
        composite->module.active_groups!=1||program->asset.task_uses!=1||f->scripts.index.slots[0].state!=1){error=EIO;break;}
    }
   }
   f->stage="Script camera actual outer pose";
   error=ssx3_game_view_update(script_view);if(error)break;
   if(!script_view->frame_ready){error=EIO;break;}
   if(cycle&&(!frame||frame==2||frame==5)){
    unsigned kind=frame==5?2:frame==2;
    if(cycle==1)memcpy(first_script_view[kind],script_view->camera.view,sizeof first_script_view[kind]);
    else if(memcmp(first_script_view[kind],script_view->camera.view,sizeof first_script_view[kind])){error=EIO;break;}
   }
   f->stage="Script camera Vulkan view and real mesh consumption";
   error=ssx3_game_view_apply(script_view,&camera_render->view);if(error)break;
   unsigned bank=(unsigned)(camera_renderer->frame_number%2);size_t before=banks->bank[bank].used;
   ssx3_menu_scene_draw(human->player.scene_lifetime,camera_renderer,banks,0,1,1);
   if(ssx3_renderer_has_error(camera_renderer)){error=camera_renderer->native_error?camera_renderer->native_error:EIO;break;}
   if(banks->bank[bank].used<=before){error=ENODATA;break;}
   ssx3_native_renderer_frame(camera_renderer,banks);
   if(ssx3_renderer_has_error(camera_renderer)){error=camera_renderer->native_error?camera_renderer->native_error:EIO;break;}
   ++camera_frames;
  }
  if(!ssx3_renderer_view_stack_pop(camera_renderer,&camera_render->view)&&!error)error=EIO;
  if(error)goto done;
  if(cycle==2){
   /* The final F28E0 update has also closed all scopes; the context keeps
    * its actual task, descriptor and index reference until explicit leave. */
   if(f->transition_context->started||task->scheduled_state||
      f->transition_context->source_state!=2||f->transition_context->task!=task||
      !f->transition_context->source_ref||!f->transition_context->descriptor){error=native?native:EIO;goto done;}
  }
  f->stage="Script camera source-ordered whole-context retirement";
  if(cycle==1){
   if(f->transition_context->active||f->transition_context->task||f->transition_context->descriptor||
      f->transition_context->source_ref||f->transition_context->automatic_retirement){error=EIO;goto done;}
  }else if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native)){error=native?native:EIO;goto done;}
  f->transition_context=NULL;
  if(script_view->selected_controller!=2||script_view->script->active||script_view->script->algorithms->count||
     script_view->script->algorithms->retiring||relative_handler->view_borrowers||relative_handler->scope||
     absolute_handler->view_borrowers||absolute_handler->scope||third_handler->view_borrowers||third_handler->scope||composite->selectors[0]!=-1||composite->selectors[1]!=-1||
     composite->module.active_groups||composite->pending_target||program->asset.task_uses||f->scripts.index.slots[0].state||
     camera_player->camera_borrowers!=player_borrowers){error=EIO;goto done;}
  for(unsigned n=0;n<10;n++){size_t slot=composite->members[n]->registry_slot;
   if(slot>=30||f->scripts.observers.entries[slot].script_id!=-1){error=EIO;goto done;}}
  for(unsigned i=0;i<2;i++)if(composite->channel_targets[i]->handler||composite->channel_targets[i]->algorithm||
     composite->channel_targets[i]->module.active_groups){error=EIO;goto done;}
 }
 if(!ssx3_game_services_mode_course(f->sound->process->services,f->saved_script_course,&native)){error=(native?native:EIO);goto done;}
 f->script_course_changed=0;
 if(camera_frames!=16){error=(EIO);goto done;}
 puts("PLAYER_SCRIPT_CAMERA_CLASS2_SWITCH_PASS original_scope0_kind1_scope4_kind2_scope5_kind3_scope1_events_course17_real_marker_FA5B0_curve_pose_projection_sixteen_Vulkan_mesh_frames_other_task_declined_scope_owner_preserved_exact_retirement_reuse component_F3310_six_scope_unit_frame_no_outer_scheduler");
done:
 /* Retire camera borrows before returning to the enclosing live input owner,
  * including a failed fixture assertion or partial native enter. */
 for(unsigned i=0;i<10;i++)if(f->descriptor_contexts[i]){
  int e=0;if(!ssx3_native_script_stop_loaded(&f->scripts,f->descriptor_contexts[i],&e)){if(!error)error=e?e:EIO;}
  else f->descriptor_contexts[i]=NULL;
 }
 if(f->transition_context){
  int e=0;if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&e)){
   fprintf(stderr,"Script camera retained cleanup: %d\n",e);if(!error)error=e?e:EIO;
  }else f->transition_context=NULL;
 }
 if(f->script_course_changed&&!f->transition_context){
  int e=0;if(!ssx3_game_services_mode_course(f->sound->process->services,f->saved_script_course,&e)){if(!error)error=e?e:EIO;}
  else f->script_course_changed=0;
 }
 return error;
}
/* F1AB0 against the real script65 scope8 camera X curve: keys 0, 70,
 * 220. Exercise one retained value before, at and after the real boundary. */
static int player_fixture_script65_curve_boundary(struct player_speech_fixture *f,
 struct ssx3_native_script_task *task,struct ssx3_native_script_object *program)
{
 int error=0;unsigned char animated=0;
 struct ssx3_script_program_command *command=&program->asset.scopes[8].commands[0];
 if(command->local_count<1||command->locals[0].kind!=0)return ENODATA;
 struct ssx3_script_program_local *local=&command->locals[0];
 if(!ssx3_script_program_local_prepare(local,&error))return error?error:EIO;
 struct ssx3_native_script_curve_asset *asset=&local->value.curve;
 if(asset->count<3||asset->keys[0].time!=0||asset->keys[1].time!=70||
    asset->keys[2].time!=220||asset->keys[0].coefficient[3]!=-1300.0f||
    asset->keys[1].coefficient[3]!=-1200.0f)return ENODATA;
 struct ssx3_native_script_curve_value *value=NULL;
 if(!ssx3_native_script_curve_create(&f->scripts.arena,asset,&task->scopes[8].values,&value,&animated,&error))return error?error:EIO;
 if(!animated||!ssx3_native_script_curve_update(value,69.0f)||
    !(*ssx3_native_script_curve_current(value)>-1203.0f&&*ssx3_native_script_curve_current(value)<-1201.0f)||
    !ssx3_native_script_curve_update(value,70.0f)||*ssx3_native_script_curve_current(value)!=-1200.0f||
    !ssx3_native_script_curve_update(value,71.0f)||
    !(*ssx3_native_script_curve_current(value)>-1197.0f&&*ssx3_native_script_curve_current(value)<-1195.0f))error=EIO;
 if(!ssx3_native_script_curve_destroy(&value)&&!error)error=EBUSY;
 return error;
}
/* Unmodified 65 contains two Player alternatives and two command4
 * alternatives. The caller retains the live Human, camera and Sound owners. */
/* F0A60 follows the current pool cell's post-callback link. A real newer
 * handlerless task automatically retires ahead of a live earlier owner;
 * its free-list link skips the earlier active task for that pass. */
static int player_fixture_script_task_retirement_order(struct player_speech_fixture *f,
 struct ssx3_native_script_object *program,const struct ssx3_script_selection_services *selection)
{
 int native=0,error=0;const int32_t roles[3]={0,-1,-1};
 struct ssx3_native_script_runtime *r=&f->scripts;
 struct ssx3_native_script_context **older=&f->descriptor_contexts[0],**reuse=&f->descriptor_contexts[1];
 struct ssx3_native_script_task *older_task=NULL,*head_task=NULL;
 struct ssx3_native_script_context *head_context=NULL;
 struct ssx3_native_script_descriptor *older_descriptor=NULL,*head_descriptor=NULL;
 struct ssx3_native_script_handler *older_handler=NULL;
 if(*older||*reuse||f->transition_context)return EBUSY;
 f->stage="Script 65 original active successor and retiring head";
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,older,&native)||
    !ssx3_native_script_start_loaded(r,*older,0,0,0,&native)||
    !ssx3_native_script_context_set_time_scale(r,(*older)->ordinal,0.01f,&native)){
  error=native?native:EIO;goto done;
 }
 older_task=(*older)->task;older_descriptor=(*older)->descriptor;
 if(!ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
 older_handler=older_task->scopes[0].values.observer;
 if(!older_handler||!(*older)->source_ref||older_task->scheduled_time!=0.0f){error=EIO;goto done;}
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,&f->transition_context,&native)||
    !ssx3_native_script_start_loaded(r,f->transition_context,0,1,0,&native)||
    !ssx3_native_script_context_set_time_scale(r,f->transition_context->ordinal,INFINITY,&native)){
  error=native?native:EIO;goto done;
 }
 head_context=f->transition_context;head_task=head_context->task;head_descriptor=head_context->descriptor;
 if(r->active_tasks!=head_task||head_task->next!=older_task||
    !ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
 if(head_task->scheduled_state!=4||older_task->scheduled_time!=0.01f||
    !f->transition_context->source_ref||program->asset.task_uses!=2||r->index.slots[65].state!=2){error=EIO;goto done;}
 for(size_t i=0;i<head_task->scope_count;i++)
  if(!head_task->scopes[i].ready||head_task->scopes[i].values.observer){error=EIO;goto done;}
 float before=older_task->scheduled_time;
 if(!ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
 if(!head_context->active)f->transition_context=NULL;
 if(head_context->active||head_context->task||head_context->descriptor||
    head_context->source_ref||r->active_tasks!=older_task||r->free_tasks!=head_task||
    older_task->scheduled_time!=before||(*older)->task!=older_task||(*older)->descriptor!=older_descriptor||
    !(*older)->source_ref||older_task->scopes[0].values.observer!=older_handler||
    program->asset.task_uses!=1||r->index.slots[65].state!=1){error=EIO;goto done;}
 f->transition_context=NULL;
 if(!ssx3_native_script_runtime_frame(r,selection,&native)||older_task->scheduled_time!=0.02f||
    older_task->scopes[0].values.observer!=older_handler){error=native?native:EIO;goto done;}
 /* F0A80 reuses the actual returned pool cell and F7F70 descriptor. */
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,reuse,&native)||
    (*reuse)->task!=head_task||(*reuse)->descriptor!=head_descriptor||!(*reuse)->source_ref||
    !ssx3_native_script_stop_loaded(r,*reuse,&native)){error=native?native:EIO;goto done;}
 *reuse=NULL;
 if(!ssx3_native_script_stop_loaded(r,*older,&native)){error=native?native:EIO;goto done;}
 *older=NULL;
 if(program->asset.task_uses||r->index.slots[65].state){error=EIO;goto done;}
 fprintf(stderr,"PLAYER_SCRIPT_TASK_RETIRE_ORDER_PASS original_65_two_real_tasks auto_retired_head_free_list_skips_active_successor next_frame_advances pool_descriptor_and_archive_reuse\n");
done:
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(r,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 if(*reuse){int e=0;if(ssx3_native_script_stop_loaded(r,*reuse,&e))*reuse=NULL;else if(!error)error=e?e:EIO;}
 if(*older){int e=0;if(ssx3_native_script_stop_loaded(r,*older,&e))*older=NULL;else if(!error)error=e?e:EIO;}
 return error;
}
/* F3500 can store an unordered rate, but F2CB0 runs a queued seek at
 * finite rates. These are actual authored scopes and the retained context. */
static int player_fixture_script_nonfinite_seek(struct player_speech_fixture *f,
 struct ssx3_native_script_object *program,const struct ssx3_script_selection_services *selection)
{
 int native=0,error=0;const int32_t roles[3]={0,-1,-1};
 struct ssx3_native_script_runtime *r=&f->scripts;
 if(f->transition_context)return EBUSY;
 for(unsigned cycle=0;cycle<2;cycle++){
  uint32_t wanted=cycle?UINT32_C(0x7f800000):UINT32_C(0x7fc12345),actual=0;
  float rate;memcpy(&rate,&wanted,sizeof rate);
  f->stage=cycle?"Script 65 looping infinity queued seek":"Script 65 NaN queued seek";
  if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,&f->transition_context,&native)||
     !ssx3_native_script_start_loaded(r,f->transition_context,0,0,(uint8_t)cycle,&native)||
     !ssx3_native_script_context_set_time_scale(r,f->transition_context->ordinal,rate,&native)){
   error=native?native:EIO;goto done;
  }
  struct ssx3_native_script_context *c=f->transition_context;
  struct ssx3_native_script_task *task=c->task;
  struct ssx3_native_script_descriptor *descriptor=c->descriptor;
  /* A queued step would run after the seek at the restored unsupported
   * rate: reject before advancing, retain both real queued controls. */
  if(!ssx3_native_script_task_queue_seek(task,0,&native)||
     !ssx3_native_script_task_queue_step(task,&native)||
     ssx3_native_script_runtime_frame(r,selection,&native)||native!=ENOTSUP||
     task->control_b!=0||task->pending_steps!=1||task->scheduled_state){error=EIO;goto done;}
  if(!ssx3_native_script_task_queue_seek(task,0,&native)||task->pending_steps){error=native?native:EIO;goto done;}
  feclearexcept(FE_INVALID);
  if(!ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
  if(!cycle&&!fetestexcept(FE_INVALID)){error=EIO;goto done;}
  memcpy(&actual,&task->time_scale,sizeof actual);
  struct ssx3_native_script_handler *handler=task->scopes[0].values.observer;
  if(actual!=wanted||task->scheduled_time!=0.0f||task->scheduled_state!=3||!handler||
     c->descriptor!=descriptor||!c->source_ref||!c->started){error=EIO;goto done;}
  if(!ssx3_native_script_task_queue_seek(task,3,&native)||
     !ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
  memcpy(&actual,&task->time_scale,sizeof actual);
  if(actual!=wanted||task->scheduled_time!=3.0f||task->scopes[0].values.observer!=handler||
     f->game.views->owned_views[0]->selected_controller!=3){error=EIO;goto done;}
  /* Backward F2CB0 closes and reopens the same real selected owners. */
  if(!ssx3_native_script_task_queue_seek(task,0,&native)||
     !ssx3_native_script_runtime_frame(r,selection,&native)){error=native?native:EIO;goto done;}
  memcpy(&actual,&task->time_scale,sizeof actual);
  if(actual!=wanted||task->scheduled_time!=0.0f||!task->scopes[0].values.observer||
     c->descriptor!=descriptor||!c->source_ref||!c->started){error=EIO;goto done;}
  if(!ssx3_native_script_task_queue_step(task,&native)||
     ssx3_native_script_runtime_frame(r,selection,&native)||native!=ENOTSUP||
     task->pending_steps!=1||task->scheduled_time!=0.0f){error=EIO;goto done;}
  if(!ssx3_native_script_context_set_time_scale(r,c->ordinal,2.0f,&native)||
     !ssx3_native_script_runtime_frame(r,selection,&native)||task->scheduled_time!=2.0f||
     task->pause_count!=1||task->pending_steps){error=native?native:EIO;goto done;}
  if(!ssx3_native_script_stop_loaded(r,c,&native)){error=native?native:EIO;goto done;}
  f->transition_context=NULL;
  if(task->time_scale!=1.0f||program->asset.task_uses||r->index.slots[65].state){error=EIO;goto done;}
 }
 fprintf(stderr,"PLAYER_SCRIPT_NONFINITE_SEEK_PASS original_65_nan_payload_loop_infinity finite_forward_backward_callbacks queued_step_guard owner_retirement_reuse component\n");
done:
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(r,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 return error;
}
/* Exercise F2410 against the real pending Source state1 and nested pause. */
static int player_fixture_script_pending_auto_seek(struct player_speech_fixture *f,
 struct ssx3_native_script_object *program,const struct ssx3_script_selection_services *selection)
{
 int native=0,error=0;const int32_t roles[3]={0,-1,-1};
 struct ssx3_native_script_runtime *r=&f->scripts;
 if(f->transition_context)return EBUSY;
 f->stage="Script 65 pending paused auto-release seek and cell reuse";
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,&f->transition_context,&native)||
    !ssx3_native_script_start_loaded(r,f->transition_context,0,1,0,&native)){
  error=native?native:EIO;goto done;
 }
 struct ssx3_native_script_context *c=f->transition_context;
 struct ssx3_native_script_task *task=c->task;
 uint32_t count=r->index.entries[65].key;
 if(!ssx3_native_script_context_set_time_scale(r,c->ordinal,0.3f,&native)||
    !ssx3_native_script_context_pause(r,c->ordinal,&native)||
    !ssx3_native_script_context_pause(r,c->ordinal,&native)||
    !ssx3_native_script_task_queue_seek(task,0,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    task->scheduled_state!=3||task->scheduled_time!=0.0f||task->pause_count!=2||
    task->control_b!=-1||task->control_a!=337||task->time_scale!=0.3f||
    !task->scopes[0].values.observer||r->index.entries[65].key!=count+1u||
    !c->started||!c->source_ref){error=native?native:EIO;goto done;}
 /* Equal again performs no extra update; forward seek temporarily unpauses. */
 if(!ssx3_native_script_task_queue_seek(task,0,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    task->scheduled_time!=0.0f||task->pause_count!=2||
    !ssx3_native_script_task_queue_seek(task,3,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    task->scheduled_time!=3.0f||task->pause_count!=2||task->time_scale!=0.3f||
    !ssx3_native_script_runtime_frame(r,selection,&native)||task->scheduled_time!=3.0f||
    !ssx3_native_script_task_queue_seek(task,400,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    c->active||c->task||c->descriptor||c->source_ref||task->context||
    task->scheduled_state||task->time_scale!=0.3f||r->free_tasks!=task||
    program->asset.task_uses||r->index.slots[65].state){error=native?native:EIO;goto done;}
 f->transition_context=NULL;
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,&f->transition_context,&native)||
    f->transition_context->task!=task||
    !ssx3_native_script_start_loaded(r,f->transition_context,0,0,0,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    !task->scopes[0].values.observer||!f->transition_context->source_ref||
    !ssx3_native_script_stop_loaded(r,f->transition_context,&native)){
  error=native?native:EIO;goto done;
 }
 f->transition_context=NULL;
 if(program->asset.task_uses||r->index.slots[65].state){error=EIO;goto done;}
 /* The first dispatch can also seek directly beyond the authored end. */
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,65,roles,&f->transition_context,&native)||
    !ssx3_native_script_start_loaded(r,f->transition_context,0,1,0,&native)){
  error=native?native:EIO;goto done;
 }
 c=f->transition_context;task=c->task;
 if(!ssx3_native_script_context_set_time_scale(r,c->ordinal,400.0f,&native)||
    !ssx3_native_script_task_queue_seek(task,400,&native)||
    !ssx3_native_script_runtime_frame(r,selection,&native)||
    c->active||c->task||c->source_ref||task->context||r->free_tasks!=task||
    task->time_scale!=400.0f||program->asset.task_uses||r->index.slots[65].state){
  error=native?native:EIO;goto done;
 }
 f->transition_context=NULL;
 fprintf(stderr,"PLAYER_SCRIPT_PENDING_AUTO_SEEK_PASS original_65 pending_equal_nested_pause forward_retire cell_reuse component\n");
done:
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(r,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 return error;
}
static int player_fixture_script_alternatives(struct player_speech_fixture *f,const int *priority,struct ssx3_command_banks *banks)
{
 int native=0,error=0;struct ssx3_ui_file file={0};struct ssx3_native_owned_archive *archive=NULL;
 const struct ssx3_native_archive_node *program_node=NULL,*animation=NULL;
 struct ssx3_native_script_object *pending=NULL;struct ssx3_animation_asset_installation installed={0};
 unsigned published=0,queued_observed=0,mapping_observed=0,camera_frames=0;
 struct ssx3_renderer *renderer=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_game_view *view=f->game.views->owned_views[0];int view_pushed=0;
 f->stage="Script 65 original archive and animations";
 if(!ssx3_ui_xsh_file_load(&file,f->sound->files,"data/scripts/scdat.big|data/scripts/00000065.big",*priority)){
  error=file.result.native_error?file.result.native_error:EIO;goto done;
 }
 error=ssx3_native_owned_archive_open(&archive,&file.bytes,file.size);if(error)goto done;
 if(!ssx3_ui_file_close(&file,f->sound->files,*priority)){error=EIO;goto done;}
 const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(archive);
 for(size_t i=0;i<root->count;i++){
  if(!strcmp(root->members[i].name,"scr00000065.isb"))program_node=root->members[i].node;
  if(!strcmp(root->members[i].name,"anm00000065.afl"))animation=root->members[i].node;
 }
 if(!program_node||!animation){error=ENODATA;goto done;}
 if(ssx3_animation_assets_install(&f->script_animations,65,animation->bytes,animation->size,&installed)!=SSX3_ANIMATION_DECODE_OK){error=installed.native_error?installed.native_error:EIO;goto done;}
 if(!ssx3_script_program_publish(&f->scripts.index,archive,program_node,65,&native)){error=native?native:EIO;goto done;}
 published=1;
 struct ssx3_native_script_object *program=f->scripts.index.slots[65].object;
 if(!program||program->asset.scope_count!=9||program->asset.scopes[0].source_command_count!=2||
    program->asset.scopes[1].source_command_count!=2){error=ENODATA;goto done;}
 /* 1194B0 mounted this actual selected language provider. Verify both
  * Source's explicit provider lookup and its empty-selector search against
  * the original 20C2 voice file before the authored request starts. */
 f->stage="Script 65 real language archive provider";
 const char *dj_member="data\\speech\\char\\PA_Rider_Race_Intro_eng.dat";
 const char *dj_named="data/audio/english.big|data\\speech\\char\\PA_Rider_Race_Intro_eng.dat";
 char dj_unqualified[128];snprintf(dj_unqualified,sizeof dj_unqualified,"|%s",dj_member);
 uint32_t named_size=0,search_size=0,direct_size=0;struct ssx3_native_file_result named={0},search={0},direct={0};
 if(!ssx3_native_file_path_info(f->sound->files,NULL,dj_named,&named_size,&named)||
    !ssx3_native_file_path_info(f->sound->files,NULL,dj_unqualified,&search_size,&search)||
    !ssx3_native_file_path_info(f->sound->files,NULL,dj_member,&direct_size,&direct)||
    !named_size||named_size!=search_size||named_size!=direct_size){
  error=named.native_error?named.native_error:search.native_error?search.native_error:direct.native_error?direct.native_error:ENODATA;goto done;
 }
 const int32_t roles[3]={0,-1,-1};
 if(!f->game.players||f->game.players->human_count<1||!f->game.players->humans[0]){error=ENODATA;goto done;}
 int32_t character=0;
 error=ssx3_player_manager_character(f->inputs.characters,f->inputs.service_data,
   (unsigned)f->game.players->humans[0]->selection_index,&character);
 if(error||character<0||character>=10){if(!error)error=ERANGE;goto done;}
 for(size_t i=0;i<2;i++){
  const struct ssx3_script_program_command *c=&program->asset.scopes[0].commands[i];
  if(c->observer_key!=5||c->rider.target!=4||
     (c->rider.player_mask&&!((uint32_t)(int32_t)c->rider.player_mask&(UINT32_C(1)<<(unsigned)character)))){error=ENODATA;goto done;}
  if(program->asset.scopes[1].commands[i].observer_key!=4){error=ENODATA;goto done;}
 }
 const struct ssx3_script_selection_services selection={f->game.players,f->inputs.characters,f->inputs.service_data,f->world.render,f->sound};
 struct ssx3_native_script_task *seek_retired_cell=NULL;
 for(unsigned cycle=0;cycle<11;cycle++){
  f->stage="Script 65 real alternatives and RNG";
  if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,65,roles,&f->transition_context,&native)||
     !ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,cycle==3||cycle==9,cycle==4||cycle==5,&native)){error=native?native:EIO;goto done;}
  struct ssx3_native_script_task *task=f->transition_context->task;
  if(cycle==10&&task!=seek_retired_cell){error=EIO;goto done;}
  /* F3500 accepts these explicit Source rates before the first F3310 pass. */
  float rate=cycle==0?0.01f:cycle==2?0.5f:cycle==5?2.1f:cycle==7?INFINITY:2.0f;
  if(!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,rate,&native)){error=native?native:EIO;goto done;}
  if(cycle==1){
   uint32_t nan_bits=UINT32_C(0x7fc12345);float nan_rate;memcpy(&nan_rate,&nan_bits,sizeof nan_rate);
   feclearexcept(FE_INVALID);
   if(!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,nan_rate,&native)||
      !fetestexcept(FE_INVALID)||!isnan(task->time_scale)){error=EIO;goto done;}
   if(ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||native!=ENOTSUP||task->scheduled_state){error=EIO;goto done;}
   if(!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,rate,&native)){error=native?native:EIO;goto done;}
  }
  struct ssx3_game_random expected=f->world.render->random;
  size_t first=ssx3_game_random_next(&expected)%2u,second=ssx3_game_random_next(&expected)%2u;
  uint32_t count=f->scripts.index.entries[65].key;
  struct ssx3_speech_pending_event pending_before[16];
  memcpy(pending_before,f->sound->process->speech_schedule.pending,sizeof pending_before);
  int mapping_before=0,free_before=0;
  for(unsigned i=0;i<10;i++){
   const struct ssx3_sound_speech_mapping *m=&f->sound->speech.timers[i];
   if(!m->active)free_before=1;else if(m->voice==0&&m->event==0x20c2)mapping_before=1;
  }
  int should_accept=!ssx3_native_float_equal(f->sound->settings.values[3].requested,0.0f)&&!mapping_before&&free_before;
  if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){
   error=native?native:EIO;
   fprintf(stderr,"Script65 frame failure cycle=%u error=%d task_state=%u task_error=%d context_state=%u started=%u retiring=%u\n",
    cycle,error,task->scheduled_state,task->scheduled_error,f->transition_context->source_state,
    f->transition_context->started,task->retiring);
   for(size_t i=0;i<task->scope_count;i++){
    const struct ssx3_native_script_task_scope *scope=&task->scopes[i];
    fprintf(stderr,"Script65 scope=%zu command=%zu key=%d ready=%u active=%u observer=%u native_error=%d locals=%zu/%zu\n",
     i,scope->command_index,scope->current_command?(int)scope->current_command->observer_key:-1,
     scope->ready,scope->values.active,scope->values.observer!=NULL,scope->values.native_error,
     scope->values.constructed,scope->values.count);
   }
   goto done;
  }
  if(task->scopes[0].command_index!=first||task->scopes[1].command_index!=second||
     task->scopes[0].values.command!=&program->asset.scopes[0].commands[first]||
     task->scopes[1].values.command!=&program->asset.scopes[1].commands[second]||
     !task->scopes[0].values.observer||!task->scopes[7].values.observer||
     memcmp(&f->world.render->random,&expected,sizeof expected)||f->scripts.index.entries[65].key!=count+1u){error=EIO;goto done;}
  if(cycle==0){f->stage="Script 65 original camera curve boundary";error=player_fixture_script65_curve_boundary(f,task,program);if(error)goto done;}
  if(should_accept){
   f->stage="Script 65 actual DJ mapping and queued event";
   int matched=0;
   for(unsigned i=0;i<10;i++){
    const struct ssx3_sound_speech_mapping *m=&f->sound->speech.timers[i];
    if(m->active&&m->voice==0&&m->event==0x20c2&&m->category==11&&m->remaining==180&&
       !m->entity&&!m->completion&&m->parameter==0)matched=1;
   }
   if(!matched){error=EIO;goto done;}mapping_observed=1;
   struct ssx3_game_configuration *config=NULL;
   if(!ssx3_game_services_configuration(f->sound->process->services,&config,&native)||!config){error=native?native:ENODATA;goto done;}
   int32_t variant=0;
   error=ssx3_player_speech_identity(f->sound->process->services,f->inputs.service_data,
      f->game.players->players[0],1,&variant);if(error)goto done;
   unsigned language=(config->current.flags>>22)&7u;
   int32_t language_mask=language==1?2:language==2?4:language==3?8:1;
   int32_t character_mask=(int32_t)ssx3_player_speech_other_character_mask(character,variant);
   for(unsigned i=0;i<16;i++){
    const struct ssx3_speech_pending_event *e=&f->sound->process->speech_schedule.pending[i];
    if(e->active&&e->request.event_id==UINT32_C(0x010020c2)&&e->request.parameter_count==2&&e->request.parameters[0]==language_mask&&
       e->request.parameters[1]==character_mask&&memcmp(e,&pending_before[i],sizeof *e))queued_observed=1;
   }
  }
  if(cycle>=2&&cycle<4){
   /* Run the real nine scopes to their authored terminal boundary; component
    * Script time advances here, without changing the production counter. */
   uint32_t duration=0;for(size_t i=0;i<task->scope_count;i++)if(task->scopes[i].current_command->time>duration)duration=task->scopes[i].current_command->time;
   if(duration!=337||!renderer||!render||!view||!f->game.players->humans[0]->scene_lifetime){error=ENODATA;goto done;}
   if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}view_pushed=1;
   const uint32_t samples[6]={0,60,120,180,240,336};float time=0;
   for(unsigned frame=0;frame<6;frame++){
    f->stage="Script 65 nine-scope authored traversal";
    while(time<samples[frame]){
     if(!f->transition_context->started||!f->transition_context->task){error=EIO;break;}
     if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;break;}time+=rate;
    }
    if(error)break;
    if(task->scheduled_time!=(float)samples[frame]||view->selected_controller!=3||!view->script->active){error=EIO;break;}
    f->stage="Script 65 actual camera pose and Vulkan mesh";
    error=ssx3_game_view_update(view);if(error)break;
    if(!view->frame_ready){error=EIO;break;}
    error=ssx3_game_view_apply(view,&render->view);if(error)break;
    unsigned bank=(unsigned)renderer->frame_number%2;size_t before=banks->bank[bank].used;
    ssx3_menu_scene_draw(f->game.players->humans[0]->scene_lifetime,renderer,banks,0,1,1);
    if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;break;}
    ssx3_native_renderer_frame(renderer,banks);
    if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;break;}++camera_frames;
   }
   if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}view_pushed=0;
   if(error)goto done;
   f->stage="Script 65 natural terminal frame and context release";
   if(cycle==2){
    if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;goto done;}
    if(task->scheduled_time!=336.5f||!f->transition_context->started){error=EIO;goto done;}
   }
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;goto done;}
   if(view->selected_controller!=2||view->script->active||view->script->algorithms->count||
      f->transition_context->started){error=EIO;goto done;}
   if(cycle==3){
    if(f->transition_context->active||f->transition_context->task||f->transition_context->descriptor||f->transition_context->source_ref||
       f->transition_context->automatic_retirement){error=EIO;goto done;}
   }else if(f->transition_context->source_state!=2||f->transition_context->task!=task||!f->transition_context->descriptor||
      !f->transition_context->source_ref||task->scheduled_state){error=EIO;goto done;}
  }
  if(cycle==4){
   /* Real Source loop option, two complete authored traversals. At rate 2,
    * F2A67 computes (338 - 336) and discards the apparent overshoot; the
    * F2180 callbacks retain every selected scope and its actual handler. */
   struct ssx3_native_script_descriptor *descriptor=f->transition_context->descriptor;
   struct ssx3_native_script_handler *handlers[9];size_t commands[9];
   for(size_t i=0;i<9;i++){handlers[i]=task->scopes[i].values.observer;commands[i]=task->scopes[i].command_index;}
   if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}view_pushed=1;
   for(unsigned repeat=0;repeat<3;repeat++){
    f->stage="Script 65 actual loop traversal and in-place reset";
    if(repeat==2&&!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,0.3f,&native)){error=native?native:EIO;break;}
    unsigned frames=repeat==2?1124:169;
    for(unsigned frame=0;frame<frames;frame++){
     if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;break;}
     if(repeat<2&&frame==167&&task->scheduled_time!=336.0f){error=EIO;break;}
    }
    if(error)break;
    if(task->scheduled_time!=(repeat==2?0x1.9ap-17f:0.0f)||task->scheduled_state!=3||!f->transition_context->started||
       f->transition_context->task!=task||f->transition_context->descriptor!=descriptor||
       !f->transition_context->source_ref||f->scripts.index.entries[65].key!=count+1u){error=EIO;break;}
    for(size_t i=0;i<9;i++)if(!task->scopes[i].ready||!task->scopes[i].values.active||
       task->scopes[i].values.observer!=handlers[i]||task->scopes[i].command_index!=commands[i]){error=EIO;break;}
    if(error)break;
    if(view->selected_controller!=3||!view->script->active){error=EIO;break;}
    error=ssx3_game_view_update(view);if(error)break;
    if(!view->frame_ready){error=EIO;break;}
    error=ssx3_game_view_apply(view,&render->view);if(error)break;
    unsigned bank=(unsigned)renderer->frame_number%2;size_t before=banks->bank[bank].used;
    ssx3_menu_scene_draw(f->game.players->humans[0]->scene_lifetime,renderer,banks,0,1,1);
    if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;break;}
    ssx3_native_renderer_frame(renderer,banks);
    if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;break;}
    ++camera_frames;
   }
   if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}view_pushed=0;
   if(error)goto done;
  }
  if(cycle==5){
   /* A real finite rate produces a negative cancellation remainder after
    * F2180; exercise the real retained Player and animation callbacks. */
   f->stage="Script 65 negative loop remainder callbacks";
   for(unsigned frame=0;frame<160;frame++)
    if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;break;}
   if(error)goto done;
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      task->scheduled_error||task->retiring||!(task->scheduled_time<0.0f)||
      !f->transition_context->started||!f->transition_context->source_ref||
      !task->scopes[0].ready||!task->scopes[0].values.active||!task->scopes[0].values.observer){error=EIO;goto done;}
   /* Consume the actual Player pose and selected view after the negative
    * callback, through the same live scene and Vulkan mesh as traversal. */
   struct ssx3_player *player=f->game.players->humans[0];
   struct ssx3_menu_animation_owner *animation=player->load_prefix.animation.animation;
   if(!animation||!animation->scene||!animation->scene->pose_count||
      !animation->scene->bone_transforms||!player->scene_lifetime||
      view->selected_controller!=3||!view->script->active){error=ENODATA;goto done;}
   if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}view_pushed=1;
   error=ssx3_game_view_update(view);if(error)goto done;
   if(!view->frame_ready){error=EIO;goto done;}
   error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
   unsigned bank=(unsigned)renderer->frame_number%2;size_t before=banks->bank[bank].used;
   ssx3_menu_scene_draw(player->scene_lifetime,renderer,banks,0,1,1);
   if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;goto done;}
   ssx3_native_renderer_frame(renderer,banks);
   if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
   ++camera_frames;
   if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}view_pushed=0;
  }
  if(cycle==8){
   /* F3460 ends the real task but retains its loaded context and program;
    * F3400 starts that same owner again through normal observers. */
   f->stage="Script 65 task stop and loaded-context restart";
   if(!ssx3_native_script_context_stop_task(&f->scripts,f->transition_context->ordinal,&native)||
      f->transition_context->started||f->transition_context->source_state!=2||
      f->transition_context->task!=task||!f->transition_context->source_ref||
      task->scheduled_state||task->scopes[0].values.arena||view->script->active||
      !ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,0,0,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      !task->scopes[0].ready||!task->scopes[0].values.observer||
      f->scripts.index.entries[65].key!=count+2u||!view->script->active){error=native?native:EIO;goto done;}
  }
  if(cycle==7){
   /* F2B87 anticipates +infinity and selects state4; F2A4C then visits
    * all actual authored boundaries at finite elapsed values and closes. */
   f->stage="Script 65 nonlooping positive infinity terminal callbacks";
   if(task->scheduled_state!=4||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      f->transition_context->started||task->scheduled_state||
      view->selected_controller!=2||view->script->active){error=native?native:EIO;goto done;}
  }
  if(cycle==6){
   /* F3500 changes the actual running task after a finite frame. F2A42
    * stores +infinity, F2A6D computes infinite delta, and F2A7D performs
    * infinity-infinity before F2710/F2250 delivers finite boundary steps. */
   f->stage="Script 65 running positive infinity boundary callbacks";
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      task->scheduled_time!=2.0f||task->scheduled_state!=3||
      !ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,INFINITY,&native)){
    error=native?native:EIO;goto done;
   }
   struct ssx3_native_script_context *live=f->transition_context;
   struct ssx3_native_script_descriptor *descriptor=live->descriptor;
   struct ssx3_native_script_handler *rider_handler=task->scopes[0].values.observer;
   struct ssx3_native_script_value_view rider_values[9],camera_values[1];
   uint32_t rate_bits=0;memcpy(&rate_bits,&task->time_scale,sizeof rate_bits);
   if(rate_bits!=UINT32_C(0x7f800000)||!rider_handler||view->selected_controller!=3){error=EIO;goto done;}
   feclearexcept(FE_INVALID);
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)){error=native?native:EIO;goto done;}
   int invalid=fetestexcept(FE_INVALID);memcpy(&rate_bits,&task->time_scale,sizeof rate_bits);
   error=ssx3_native_script_scope_read_values(&task->scopes[0].values,rider_values,9);if(error)goto done;
   error=ssx3_native_script_scope_read_values(&task->scopes[1].values,camera_values,1);if(error)goto done;
   if(!invalid||rate_bits!=UINT32_C(0x7f800000)||task->scheduled_time!=337.0f||
      task->scheduled_state!=4||task->scheduled_error||!live->started||live->task!=task||
      live->descriptor!=descriptor||!live->source_ref||
      task->scopes[0].values.observer!=rider_handler||rider_values[0].kind!=1||
      rider_values[0].current.count||camera_values[0].kind!=2||camera_values[0].current.count||
      view->selected_controller!=2||view->script->active){error=EIO;goto done;}
   /* The Rider finish callback has consumed the real animation scene; draw
    * the resulting live Player through the selected view and Vulkan. */
   struct ssx3_player *player=f->game.players->humans[0];
   struct ssx3_menu_animation_owner *animation=player->load_prefix.animation.animation;
   if(!animation||!animation->scene||!animation->scene->pose_count||
      !animation->scene->bone_transforms||!player->scene_lifetime){error=ENODATA;goto done;}
   if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}view_pushed=1;
   error=ssx3_game_view_update(view);if(error)goto done;
   if(!view->frame_ready){error=EIO;goto done;}
   error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
   unsigned bank=(unsigned)renderer->frame_number%2;size_t before=banks->bank[bank].used;
   ssx3_menu_scene_draw(player->scene_lifetime,renderer,banks,0,1,1);
   if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;goto done;}
   ssx3_native_renderer_frame(renderer,banks);
   if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
   ++camera_frames;
   if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}view_pushed=0;
   /* The next Source pass retires the scopes and returns this context to
    * loaded state; the existing common stop and following cycle test reuse. */
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||live->started||
      live->source_state!=2||live->task!=task||live->descriptor!=descriptor||
      !live->source_ref||task->scheduled_state||task->scopes[0].values.arena){error=native?native:EIO;goto done;}
  }
  if(cycle==1){
   /* F3660/F3690 nest on this real initialized task; a paused F3310 still
    * runs its context pass but must not advance values or observer effects. */
   f->stage="Script 65 nested pause and resume";
   struct ssx3_native_script_handler *handler=task->scopes[0].values.observer;
   if(!ssx3_native_script_context_pause(&f->scripts,f->transition_context->ordinal,&native)||
      !ssx3_native_script_context_pause(&f->scripts,f->transition_context->ordinal,&native)||
      task->pause_count!=2||f->transition_context->source_state!=5||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=0.0f||
      !ssx3_native_script_task_queue_step(task,&native)||
      !ssx3_native_script_task_queue_step(task,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      task->scheduled_time!=4.0f||task->pending_steps||task->pause_count!=2||
      !ssx3_native_script_context_resume(&f->scripts,f->transition_context->ordinal,&native)||
      task->pause_count!=1||f->transition_context->source_state!=5||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=4.0f||
      !ssx3_native_script_context_resume(&f->scripts,f->transition_context->ordinal,&native)||
      task->pause_count||f->transition_context->source_state!=4||
      task->scopes[0].values.observer!=handler){error=native?native:EIO;goto done;}
   /* Change a running task through F3500, then cancel its real scopes. */
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=6.0f||
      !ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,0.5f,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=6.5f||
      !ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,0.3f,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=0x1.b33334p+2f||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=0x1.c66668p+2f||
      !task->scopes[0].ready||!task->scopes[0].values.observer){error=native?native:EIO;goto done;}
   /* F2410/F2CB0 forward seek completes the fractional next frame before
    * unit frames; backward seek really retires and rebuilds the scopes. */
   f->stage="Script 65 forward and backward task seek";
   if(!ssx3_native_script_task_queue_seek(task,12,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      task->scheduled_time!=12.0f||task->time_scale!=0.3f||task->control_a!=337||
      !ssx3_native_script_task_queue_seek(task,3,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      task->scheduled_time!=3.0f||task->time_scale!=0.3f||task->control_a!=337||
      !task->scopes[0].ready||!task->scopes[0].values.observer||
      !f->transition_context->source_ref||f->scripts.index.entries[65].key!=count+2u||
      view->selected_controller!=3||!view->script->active){error=native?native:EIO;goto done;}
  }
  if(cycle==0){
   /* The minimum admitted value advances an actual program and can stop
    * without fabricating ten thousand frames. */
   if(!ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=0.01f){error=native?native:EIO;goto done;}
  }
  if(cycle==9){
   /* F2CB0 fraction/unit seek reaches the real end, whose F37C0 callback
    * automatically releases the context and returns this persistent cell. */
   f->stage="Script 65 auto-release forward seek and pool-cell continuation";
   if(!ssx3_native_script_context_set_time_scale(&f->scripts,f->transition_context->ordinal,0.3f,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||task->scheduled_time!=0.3f||
      !ssx3_native_script_task_queue_seek(task,0,&native)||
      ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||native!=ENOTSUP||
      task->scheduled_time!=0.3f||task->control_b!=0||
      !ssx3_native_script_task_queue_seek(task,400,&native)||
      !ssx3_native_script_runtime_frame(&f->scripts,&selection,&native)||
      f->transition_context->active||f->transition_context->task||f->transition_context->descriptor||
      f->transition_context->source_ref||task->context||task->scheduled_state||
      task->time_scale!=0.3f||f->scripts.free_tasks!=task||program->asset.task_uses||
      f->scripts.index.slots[65].state||view->script->active){error=native?native:EIO;goto done;}
   seek_retired_cell=task;
  }
  f->stage=cycle<2?"Script 65 early cancellation and reference reuse":"Script 65 natural reference retirement and reuse";
  if(cycle!=3&&cycle!=9&&!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native)){error=native?native:EIO;goto done;}
  if(task->time_scale!=(cycle==9?0.3f:1.0f)){error=EIO;goto done;}
  f->transition_context=NULL;
  if(program->asset.task_uses||f->scripts.index.slots[65].state){error=EIO;goto done;}
 }
 if(!mapping_observed||!queued_observed||camera_frames!=17){error=ENODATA;goto done;}
 error=player_fixture_script_task_retirement_order(f,program,&selection);if(error)goto done;
 error=player_fixture_script_nonfinite_seek(f,program,&selection);if(error)goto done;
 error=player_fixture_script_pending_auto_seek(f,program,&selection);if(error)goto done;
done:
 if(view_pushed&&!ssx3_renderer_view_stack_pop(renderer,&render->view)&&!error)error=EIO;
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 if(published&&program_node&&!ssx3_script_program_unpublish(&f->scripts.index,program_node,&pending,&native)&&!error)error=native?native:EIO;
 if(installed.committed){struct ssx3_animation_asset_removal removal={0};if(!ssx3_animation_assets_remove(&f->script_animations,65,&removal)&&!error)error=removal.native_error?removal.native_error:EIO;}
 if((file.file||file.bytes)&&!ssx3_ui_file_close(&file,f->sound->files,*priority)&&!error)error=EIO;
 ssx3_native_owned_archive_release(&archive);
 if(!error)fprintf(stderr,"PLAYER_SCRIPT_65_PASS actual_nine_scope_rates_half_two_traversal_337 minimum_rate_stop authored_mask_eligibility two_render_rng_draws_per_lifetime DJ_20c2_mapping_real_queue early_cancel_and_two_natural_lifetimes option0_retained_option1_auto_release seventeen_Vulkan_mesh_frames three_real_loop_resets nested_pause_single_steps forward_backward_seek cached_duration stop_restart nonloop_infinity task_descriptor_index_reuse no_outer_scheduler\n");
 return error;
}
#include "player_script_camera_remaining_probe.inc"
#include "player_script_camera_shake_probe.inc"
#include "player_script_speech7_probe.inc"
/*00000000.big contains the unmodified scr00000000.isb and anm00000000.afl.
 * Scope2/command0 targets Human0; its animation event and six motion curves
 * run through the actual task/observer/Player callbacks, not copied metadata. */
static int player_fixture_authored_scope(struct player_speech_fixture *f,
 struct ssx3_player_human *human,const int *priority,struct ssx3_command_banks *banks,int qualify_speech7)
{
 int native=0;struct ssx3_ui_file file={0};
 if(!ssx3_ui_xsh_file_load(&file,f->sound->files,
    "data/scripts/scdat.big|data/scripts/00000000.big",*priority)){
  int e=file.result.native_error?file.result.native_error:EIO;
  if(!ssx3_ui_file_close(&file,f->sound->files,*priority))abort();return e;
 }
 int error=ssx3_native_owned_archive_open(&f->script_archive,&file.bytes,file.size);
 if(!ssx3_ui_file_close(&file,f->sound->files,*priority))abort();if(error)return error;
 const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(f->script_archive),*animation=NULL;
 for(size_t i=0;i<root->count;i++){
  if(!strcmp(root->members[i].name,"scr00000000.isb"))f->script_program=root->members[i].node;
  if(!strcmp(root->members[i].name,"anm00000000.afl"))animation=root->members[i].node;
 }
 if(!animation||!f->script_program)return ENODATA;
 struct ssx3_animation_asset_installation installed={0};
 if(ssx3_animation_assets_install(&f->script_animations,0,animation->bytes,animation->size,&installed)!=SSX3_ANIMATION_DECODE_OK)
  return installed.native_error?installed.native_error:EIO;
 if(!ssx3_script_program_publish(&f->scripts.index,f->script_archive,f->script_program,0,&native))return native?native:EIO;
 struct ssx3_native_script_object *program=f->scripts.index.slots[0].object;
 if(!program||program->asset.scope_count<=2||program->asset.scopes[2].commands[0].observer_key!=5)return EINVAL;
 /* Original scope1/command0 is a real command4 with three kind2 type8
  * events. F8D90 retains the role descriptor; F8E50 selects the view. */
 if(program->asset.scope_count<=1||program->asset.scopes[1].commands[0].observer_key!=4)return EINVAL;
 /* Original scope0/command0 is command2 with authored kind1. Exercise the
  * real F4830/F4770 subordinate, its value callbacks and F4800 retirement
  * before the separately authored primary camera-channel events. */
 if(program->asset.scopes[0].commands[0].observer_key!=2)return EINVAL;
 f->stage="Script original subordinate selected";
 if(!f->game.players||f->game.players->player_count<1||f->game.players->players[0]!=&human->player)return ENODATA;
 const int32_t roles[3]={0,-2,f->game.players->player_count};
 struct ssx3_native_script_descriptor *free_before=f->scripts.free_descriptors;
 if(ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,f->scripts.index.count,roles,&f->transition_context,&native)||
    native!=ENODATA||f->transition_context||f->scripts.free_descriptors!=free_before)return EIO;
 /* Exercise the ten real program/task references, including F3360 contexts
  * that are retired without F3400 starting them. The fixture keeps every
  * partially admitted context reachable for its ordinary failure cleanup. */
 size_t uses_before=program->asset.task_uses;
 unsigned refs_before=f->scripts.index.slots[0].state;
 if(uses_before||refs_before)return EBUSY;
 for(unsigned i=0;i<10;i++){
  if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,roles,&f->descriptor_contexts[i],&native))return native?native:EIO;
  struct ssx3_native_script_context *c=f->descriptor_contexts[i];
  if(!c||!c->descriptor||!c->task||c->started||c->task->program_owner!=program||
     c->descriptor->roles[0]!=0||c->descriptor->roles[1]!=-1||c->descriptor->roles[2]!=-1||c->descriptor->view!=-1||
     program->asset.task_uses!=uses_before+i+1||f->scripts.index.slots[0].state!=refs_before+i+1)return EIO;
  for(unsigned j=0;j<i;j++)if(f->descriptor_contexts[j]->descriptor==c->descriptor)return EIO;
 }
 if(f->scripts.free_descriptors||ssx3_script_program_asset_close(&program->asset))return EIO;
 if(ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,roles,&f->transition_context,&native)||
    native!=ENOSPC||f->transition_context||program->asset.task_uses!=uses_before+10||
    f->scripts.index.slots[0].state!=refs_before+10)return EIO;
 struct ssx3_native_script_descriptor *last_descriptor=f->descriptor_contexts[9]->descriptor;
 for(unsigned i=0;i<10;i++){
  if(!ssx3_native_script_stop_loaded(&f->scripts,f->descriptor_contexts[i],&native))return native?native:EIO;
  f->descriptor_contexts[i]=NULL;
  if(program->asset.task_uses!=uses_before+9-i||f->scripts.index.slots[0].state!=refs_before+9-i||
     f->scripts.index.slots[0].object!=program)return EIO;
 }
 unsigned free_count=0;
 for(struct ssx3_native_script_descriptor *d=f->scripts.free_descriptors;d;d=d->next){
  if(++free_count>10||d->roles[0]!=-1||d->roles[1]!=-1||d->roles[2]!=-1||d->view!=-1)return EIO;
 }
 if(free_count!=10||f->scripts.free_descriptors!=last_descriptor)return EIO;
 if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,roles,&f->transition_context,&native))return native?native:EIO;
 struct ssx3_native_script_descriptor *descriptor=f->transition_context->descriptor;
 if(descriptor!=last_descriptor)return EIO;
 if(!descriptor||descriptor->roles[0]!=0||descriptor->roles[1]!=-1||descriptor->roles[2]!=-1||descriptor->view!=-1||
    f->transition_context->started||!f->transition_context->task)return EIO;
 if(ssx3_native_script_task_scope_begin(&f->scripts,f->transition_context->task,0,0,&native)||native!=EBUSY)return EIO;
 if(!ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,0,0,&native))return native?native:EIO;
 if(descriptor->view!=0||!f->transition_context->started)return EIO;
 struct ssx3_native_script_context *sub_context=f->transition_context;
 if(!sub_context||!sub_context->task||!ssx3_native_script_task_scope_begin(&f->scripts,sub_context->task,0,0,&native))return native?native:EIO;
 struct ssx3_native_script_scope *sub_scope=&sub_context->task->scopes[0].values;
 struct ssx3_native_script_composite *sub_composite=&f->script_embedded.composite[0];
 struct ssx3_native_script_composite_handler *child=&sub_composite->subordinate[0];
 if(sub_scope->observer!=&child->handler||child->handler.scope!=sub_scope||child->kind!=1||
    sub_composite->module.active_groups!=1)return EIO;
 unsigned char sub_animated=0;uint32_t sub_changed=0;
 if(!ssx3_native_script_scope_flush(sub_scope,&sub_animated,&native)||
    !ssx3_native_script_task_scope_update(sub_context->task,0,30.0f,30.0f,&sub_animated,&sub_changed,&native))return native?native:EIO;
 f->stage="Script original subordinate retirement";
 if(!ssx3_native_script_stop_loaded(&f->scripts,sub_context,&native))return native?native:EIO;
 f->transition_context=NULL;
 if(child->handler.scope||child->kind!=9||sub_composite->module.active_groups||
    sub_context->active||sub_context->descriptor||descriptor->roles[0]!=-1||descriptor->roles[1]!=-1||
    descriptor->roles[2]!=-1||descriptor->view!=-1||f->scripts.free_descriptors!=descriptor||f->scripts.index.slots[0].state)return EIO;
 puts("PLAYER_SCRIPT_SUBORDINATE original_scope0_command2_selected_kind1_curves_retirement=1");
 f->stage="Transition F3360 loaded context";
 if(!ssx3_native_script_prepare_loaded(&f->scripts,f->game.players,0,roles,&f->transition_context,&native))return native?native:EIO;
 if(f->transition_context->descriptor!=descriptor||descriptor->roles[0]!=0||descriptor->roles[1]!=-1||descriptor->roles[2]!=-1||descriptor->view!=-1)return EIO;
 if(!ssx3_native_script_start_loaded(&f->scripts,f->transition_context,0,0,0,&native))return native?native:EIO;
 struct ssx3_native_script_context *context=f->transition_context;
 f->stage="Transition original scope and view channels";
 if(!context||!context->task||!ssx3_native_script_task_scope_begin(&f->scripts,context->task,1,0,&native))return native?native:EIO;
 struct ssx3_native_script_scope *transition_scope=&context->task->scopes[1].values;
 struct ssx3_native_script_composite *composite=&f->script_embedded.composite[0];
 struct ssx3_game_view *script_view=f->game.views?f->game.views->owned_views[0]:NULL;
 if(transition_scope->observer!=&composite->primary||composite->module.active_groups!=1||!f->game.transition[0]||
    !script_view||!script_view->script||!script_view->script->objects||
    composite->channel_targets[0]!=script_view->script->objects[0]||
    composite->channel_targets[1]!=script_view->script->objects[1]||
    composite->channel_targets[0]->composite!=composite||composite->channel_targets[1]->composite!=composite)return EIO;
 f->stage="Transition original type8 events";
 unsigned char transition_animated=0;uint32_t transition_changed=0;
 if(!ssx3_native_script_scope_flush(transition_scope,&transition_animated,&native))return native?native:EIO;
 /* Explicit frame-domain component inputs exercise the original event
  * boundaries; this is not a scheduled Script-timeline qualification. */
 const float transition_frames[3]={90,230,320},transition_elapsed[3]={90,140,90};
 for(unsigned i=0;i<3;i++)if(!ssx3_native_script_task_scope_update(context->task,1,transition_frames[i],transition_elapsed[i],
     &transition_animated,&transition_changed,&native))return native?native:EIO;
 if(f->game.transition[0]->script.active_groups||f->game.transition[0]->active)return EIO;
 f->stage="Transition scope and context retirement";
 if(!ssx3_native_script_stop_loaded(&f->scripts,context,&native))return native?native:EIO;
 f->transition_context=NULL;
 if(context->active||context->descriptor||program->asset.task_uses||f->scripts.free_descriptors!=descriptor||
    descriptor->roles[0]!=-1||descriptor->roles[1]!=-1||descriptor->roles[2]!=-1||descriptor->view!=-1||
    composite->module.active_groups||f->scripts.index.slots[0].state||
    composite->selectors[0]!=-1||composite->selectors[1]!=-1||
    composite->channel_targets[0]!=script_view->script->objects[0]||
    composite->channel_targets[1]!=script_view->script->objects[1])return EIO;
 puts("PLAYER_SCRIPT_DESCRIPTOR_PASS real_program_ten_prepare_capacity_eleventh_refused_unstarted_retirement_Human0_roles_select_start_stop_reuse_refs_released explicit_time_only");
 puts("PLAYER_TRANSITION_SCRIPT original_scope1_real_view_channels_explicit_time_quiet_retirement=1");
 struct ssx3_render_world *w=f->world.render;
 if(f->load_mode.course<0||f->load_mode.course>=23)return ERANGE;
 f->script_course_id=f->reset.courses->course_id[f->load_mode.course];
 /* Explicit FA5B0 component argument from the real catalog: section A is
  * table17/course17, while this fixture's default course0 maps to table0. */
 unsigned marker_table=0;while(marker_table<50&&f->track_ids.identifier[marker_table]!=1)++marker_table;
 if(marker_table>=22)return ENODATA;
 int course_index=-1;for(int i=0;i<23;i++)if(f->reset.courses->course_id[i]==(int32_t)marker_table){course_index=i;break;}
 if(course_index<0)return ENODATA;
 int32_t marker_course=f->reset.courses->course_id[course_index];
 const struct ssx3_player_script_marker_group *group=f->script_owner->markers.groups[marker_table];
 if(ssx3_grid_world_unbind_script_markers(&f->world.parent.grid.world)!=EBUSY||
    ssx3_grid_world_close_category(&f->world.parent.grid.world,1))return EIO;
 int32_t marker_selector=0;int present=1;float position[4],rotation[3];
 if(!group||group->count!=18||group->selectors[0]!=-1)error=ENODATA;
 else error=ssx3_player_script_markers_select(&f->script_owner->markers,50,&marker_course,0,&marker_selector,&present);
 if(!error&&!present)error=ssx3_player_script_relative_frame(20,program->asset.relative_frame_mode,&marker_course,
  f->game.players,NULL,&f->game.process->ai_paths.data,&f->script_owner->markers,
  &f->world.parent.grid.world,f->game.player_world,position,rotation);
 if(error)return error;
 if(present||position[0]!=0||position[1]!=0||position[2]!=0||position[3]!=1||rotation[0]!=0||rotation[1]!=0||rotation[2]!=0)return EIO;
 puts("PLAYER_SCRIPT_MARKER real_BAM_group2_record1212_kind18_selected_course_absent_selector_FA5B0_explicit_component");
 /* These operation records are intentionally temporary. Human must retain its
  * copies through later task/destructor leave, while the real owners stay live. */
 struct ssx3_player_reset_services reset=f->reset;
 struct ssx3_player_script_lifecycle_inputs lifecycle={.paths=&f->game.process->ai_paths.data,.markers=&f->scripts.markers,
  .world=f->game.player_world,.course_id=&f->script_course_id,.animations=f->animation.mapping,
  .catalog=&f->animation.selection->catalog,.random=f->reset.random,.identity=w->identity_transform,
  .refinement=w->normalization_refinement,.half=w->normalization_half,.zero=w->zero_vector,
  .renderer=w->renderer,.effects=&w->player_effects_tuning,.settings=&f->settings,
  .splash=ssx3_gameplay_module_splash_views(&f->game),.sound=f->sound,.reset=&reset};
 struct ssx3_player_script_motion_inputs motion={.animations=f->animation.mapping,
  .catalog=&f->animation.selection->catalog,.random=f->reset.random,.mode=&f->load_mode,.world=w,
  .identity=w->identity_transform,.origin=w->homogeneous_origin,.zero=w->zero_vector,.axis=w->unit_axes[2],
  .refinement=w->normalization_refinement,.half=w->normalization_half,.sound=f->sound};
 error=ssx3_player_human_bind_script(human,&lifecycle,&motion);if(error)return error;
 error=player_fixture_script_camera(f,human,program,roles,course_index,banks);if(error)return error;
 error=player_fixture_script_camera_class1(f,human,priority,course_index,banks);if(error)return error;
 error=player_fixture_script_camera_shake(f,human,priority,course_index,banks,75);if(error)return error;
 error=player_fixture_script_camera_shake(f,human,priority,course_index,banks,76);if(error)return error;
 error=player_fixture_script_alternatives(f,priority,banks);if(error)return error;
 if(qualify_speech7){error=player_fixture_script_speech7(f,human,priority,course_index,banks);if(error)return error;}
 for(unsigned cycle=0;cycle<2;cycle++){
  f->stage="authored task acquisition and scope enter";
  if(!ssx3_native_script_task_acquire_object(&f->scripts,program,&f->script_task,&native))return native?native:EIO;
  if(!ssx3_native_script_task_scope_begin(&f->scripts,f->script_task,2,0,&native))return native?native:EIO;
  struct ssx3_native_script_scope *scope=&f->script_task->scopes[2].values;
  struct ssx3_player *p=&human->player;
  if(scope->observer!=ssx3_player_human_script_handler(human)||!scope->observer||
     p->physics.mode!=3||p->physics.submode!=13||!p->effect_owner_active||
     ssx3_script_program_asset_close(&program->asset))return EIO;
  struct ssx3_animation_asset_removal busy={0};
  if(ssx3_animation_assets_remove(&f->script_animations,0,&busy)||busy.native_error!=EBUSY||busy.completed||
     !f->animation.registry->bank[installed.bank_id])return EIO;
  unsigned char animated=0;
  f->stage="authored initial animation event/pose";
  if(!ssx3_native_script_scope_flush(scope,&animated,&native))return native?native:EIO;
  struct ssx3_menu_animation_node *node=p->load_prefix.animation.animation->lists[2].head;
  if(!node||node->identifier!=0x1b0u||(node->channel[0].clip_selector&255u)!=installed.bank_id)return EIO;
  if(!cycle){
   f->stage="real positive Script23480 stream position query";
   int course_opened=0;
   int8_t kind;memcpy(&kind,&scope->command->rider.flags[1],1);
   if(kind==3&&!f->game.course){error=ssx3_native_gameplay_open_course(&f->game);if(error)return error;course_opened=1;}
   float source_before[4],stream_position[4];memcpy(source_before,p->motion.position,sizeof source_before);
   error=ssx3_player_course_stream_position(p,stream_position);
   if(course_opened){int close=ssx3_native_gameplay_close_course(&f->game);if(!error)error=close;}
   if(error)return error;
   for(unsigned i=0;i<4;i++)if(!isfinite(stream_position[i]))return EIO;
   if(memcmp(source_before,p->motion.position,sizeof source_before))return EIO;
   fprintf(stderr,"PLAYER_SCRIPT_STREAM_POSITION_PASS real_active_program0_scope2_metadata_kind=%d authored_spawn_or_Player World_swept_query_Source_lift no_Player_motion_mutation\n",kind);
  }

  for(unsigned tick=1;tick<=5;tick++){
   f->stage="authored animation/pose/collision update";
   uint32_t changed=0;
   if(!ssx3_native_script_task_scope_update(f->script_task,2,(float)tick,1.0f,&animated,&changed,&native))return native?native:EIO;
  }
  if(!cycle){
   f->stage="authored task leave/reset/release";
   if(!ssx3_native_script_task_release(&f->scripts,f->script_task,&native))return native?native:EIO;
   f->script_task=NULL;
   if(p->effect_owner_active||p->reset.failure||p->physics.submode!=6||program->asset.task_uses)return EIO;
  }
 }
 return 0;
}
static int player_fixture_script_retire(struct player_speech_fixture *f)
{
 int native=0;
 for(unsigned i=0;i<10;i++)if(f->descriptor_contexts[i]){
  if(!ssx3_native_script_stop_loaded(&f->scripts,f->descriptor_contexts[i],&native))return native?native:EIO;
  f->descriptor_contexts[i]=NULL;
 }
 if(f->transition_context){
  if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native))return native?native:EIO;
  f->transition_context=NULL;
 }
 if(f->script_task){
  if(f->script_task->scopes[2].values.observer)return EBUSY;
  if(!ssx3_native_script_task_release(&f->scripts,f->script_task,&native))return native?native:EIO;
  f->script_task=NULL;
 }
 struct ssx3_native_script_object *pending=NULL;
 if(f->script_program&&!ssx3_script_program_unpublish(&f->scripts.index,f->script_program,&pending,&native))return native?native:EIO;
 f->script_program=NULL;ssx3_native_owned_archive_release(&f->script_archive);return 0;
}
static int player_fixture_load_human_index(struct player_speech_fixture *f,struct ssx3_player_human *human,
 struct ssx3_command_banks *banks,const struct ssx3_player_reset_services *services,int32_t index)
{
 struct ssx3_player *p=&human->player;
 p->selection_index=index;p->local_human_index=index;
 int error=ssx3_player_prepare_focus(p,f->game.players->focus);if(error)return error;
 error=ssx3_player_prepare_metrics(p);if(error)return error;
 for(unsigned i=0;i<5000;i++){
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_native_renderer_frame(f->reset.renderer,banks);
  if(ssx3_renderer_has_error(f->reset.renderer))return f->reset.renderer->native_error?f->reset.renderer->native_error:EIO;
  int before=p->load_state,ready=0;
  error=ssx3_player_human_load(human,f->sound->files,services,&ready);if(error)return error;
  if(ready)return before==6&&p->load_state==7?0:EIO;
  struct timespec pause={0,1000000};nanosleep(&pause,NULL);
 }
 return ETIMEDOUT;
}
static int player_fixture_load_human(struct player_speech_fixture *f,struct ssx3_player_human *human,
 struct ssx3_command_banks *banks,const struct ssx3_player_reset_services *services)
{return player_fixture_load_human_index(f,human,banks,services,0);}
static int player_fixture_load(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 const struct ssx3_player_reset_services *services)
{return player_fixture_load_human(f,f->human,banks,services);}
static int start_packet(struct ssx3_player_human *human,struct ssx3_native_replay *replay,int axis,unsigned count)
{
 /* Explicit serialized input to the real RLE recorder/playback, not a
  * fabricated physical-controller event or Replay timeline advancement. */
 ssx3_replay_input_channel_reset(human->replay_input);
 struct ssx3_replay_input_record packet={((uint32_t)axis&63u)<<12,0};
 for(unsigned i=0;i<count;i++){int e=ssx3_replay_input_record(human->replay_input,replay,&packet);if(e)return e;}
 return 0;
}
static int player_fixture_speed_limit(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_player *q)
{
 f->stage="loaded Humans speed producer and real boost levels";
 struct ssx3_player_process *t=&f->game.process->player;
 float table[2][3][4][2];memcpy(table,t->speed_table,sizeof table);
 float old_p=p->speed_limit_350,old_q=q->speed_limit_350;
 uint32_t value_p=p->reset.value_600,value_q=q->reset.value_600;
 int32_t selection=p->selection_index;
 uint32_t tick=f->game.players->tick;int32_t state_ticks=f->game.players->state_ticks;
 int e=0;
 if(p->physics.mode!=3||q->physics.mode!=3||p->camera_scalar_368!=1||q->camera_scalar_368!=0.625f)return EINVAL;
 p->speed_limit_350=q->speed_limit_350=0;
 e=ssx3_player_update_speed_limit(p);if(!e)e=ssx3_player_update_speed_limit(q);if(e)goto done;
 if(p->speed_limit_350||q->speed_limit_350){e=EIO;goto done;}
 /*The original36520 initializer is a component input, not a fabricated
  * call from the unfinished manager/frame or presumed game startup. */
 ssx3_player_speed_table_initialize(t);
 e=ssx3_player_update_speed_limit(p);if(!e)e=ssx3_player_update_speed_limit(q);if(e)goto done;
 float first=p->speed_limit_350,second=q->speed_limit_350;
 if(!(first>second&&second>0)||fabsf(first-second-27.777786f)>0.001f||
    p->reset.value_600||q->reset.value_600){e=EIO;goto done;}
 /*Both loaded actors read the SAME live table, rather than cached copies. */
 for(unsigned i=0;i<2;i++)for(unsigned j=0;j<3;j++)for(unsigned k=0;k<4;k++)for(unsigned l=0;l<2;l++)
  t->speed_table[i][j][k][l]+=20;
 p->speed_limit_350=q->speed_limit_350=0;
 e=ssx3_player_update_speed_limit(p);if(!e)e=ssx3_player_update_speed_limit(q);if(e)goto done;
 if(fabsf(p->speed_limit_350-first-55.55557f)>0.001f||fabsf(q->speed_limit_350-second-55.55557f)>0.001f){e=EIO;goto done;}
 /*An admission error has consumed no state. Repairing the selection may
  * retry this producer, unlike the effectful input/special operations. */
 float published=p->speed_limit_350;p->selection_index=-1;p->reset.value_600=97;
 e=ssx3_player_update_speed_limit(p);
 if(e!=EINVAL||p->speed_limit_350!=published||p->reset.value_600!=97){e=EIO;goto done;}
 p->selection_index=selection;e=ssx3_player_update_speed_limit(p);if(e)goto done;
 if(p->reset.value_600||f->game.players->tick!=tick||f->game.players->state_ticks!=state_ticks){e=EIO;goto done;}
 done:
 p->selection_index=selection;p->speed_limit_350=old_p;q->speed_limit_350=old_q;
 p->reset.value_600=value_p;q->reset.value_600=value_q;memcpy(t->speed_table,table,sizeof table);
 if(e)fprintf(stderr,"Player speed: error=%d\n",e);
 else puts("PLAYER_SPEED_LIMIT_PASS two_loaded_Humans retained_character_current_stat_and_material_owners actual_distinct_boost_levels zero_BSS_then_explicit_36520_component_input shared_mutable_coefficients real_350_600_publication admission_error_no_clock_advance no_full_frame_or_ground_packet_acceptance");
 return e;
}
static int player_fixture_air_rotation(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="actual submode5 entry, angular stat/rates, live pose consumer and exit";
 const struct ssx3_player_reset_services *s=&f->reset;
 struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 float animation=t->air_rotation_animation_multiplier;t->air_rotation_animation_multiplier=1.0f;
 int e=0;
 #define AIR_CHECK(x) do {if(!(x)){fprintf(stderr,"Air rotation line=%d submode=%d error=%d\n",__LINE__,p->physics.submode,e);e=EIO;goto done;}}while(0)
 static const float input[4][2]={{0,0},{1,0},{-0.25f,0},{0,-1}};
 for(unsigned i=0;i<4;i++){
  e=ssx3_player_physics_change_submode(p,s,13);if(e)goto done;
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,p->load_prefix.character_mask,5,s->render_world->identity_transform);if(e)goto done;
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,p->load_prefix.character_mask,6,s->render_world->identity_transform);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,s,1);if(e)goto done;
  p->channels[SSX3_PLAYER_ANIMATION_314].current=input[i][0];
  p->channels[SSX3_PLAYER_ANIMATION_320].current=input[i][1];
  float rate=3.0f;memcpy(&a->lists[2].head->transform_parameter,&rate,4);
  float gain=a->lists[2].head->gain;
  e=ssx3_player_physics_change_submode(p,s,5);if(e)goto done;
  struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
  AIR_CHECK(p->physics.submode==5&&r->selection==-1&&r->trick_phase==0&&r->next_time==1.0e30f);
  memcpy(&rate,&a->lists[2].head->transform_parameter,4);
  if(!i)AIR_CHECK(!r->phase&&r->state==3&&!p->rotation_348&&!p->rotation_34c&&rate==3.0f);
  else{
   AIR_CHECK(r->phase==1&&!r->state&&rate>0.0f&&a->lists[2].head->gain==gain);
   if(i==1)AIR_CHECK(p->rotation_348==s->render_world->player_rotation_speed_scale&&p->rotation_34c==0.0f&&rate==1.0f&&r->angle_goal[1]==0x1.921fb6p+1f);
   if(i==2)AIR_CHECK(p->rotation_348==t->air_rotation_minimum&&r->angle_goal[1]==-0x1.921fb6p+1f);
   if(i==3)AIR_CHECK(p->rotation_348==0.0f&&p->rotation_34c>0.0f&&r->angle_goal[0]==-0x1.921fb6p+2f);
  }
  /*Explicit intermediate angular inputs to the real3CAB0 pose consumer;
   * this does not claim the still-unconverted airborne frame produced them. */
  r->angle_current[0]=0.25f;r->angle_current[1]=-0.125f;
  e=player_fixture_rider_tick(f,p);if(e)goto done;
  e=ssx3_player_compose_pose(p,a->scene,s->render_world);if(e)goto done;
  float orientation[4];memcpy(orientation,p->orientation,sizeof orientation);
  e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
  AIR_CHECK(p->physics.submode==0&&a->current[1]==0x1b6u&&memcmp(orientation,p->orientation,sizeof orientation)&&
   !p->channels[SSX3_PLAYER_ANIMATION_314].current&&!p->channels[SSX3_PLAYER_ANIMATION_314].target&&!p->channels[SSX3_PLAYER_ANIMATION_314].step&&
   !p->channels[SSX3_PLAYER_ANIMATION_320].current&&!p->channels[SSX3_PLAYER_ANIMATION_320].target&&!p->channels[SSX3_PLAYER_ANIMATION_320].step&&p->rotation_34c==0.0f);
  if(i==1)AIR_CHECK(p->rotation_348==0x1.f6a7a2p+2f);
  if(i==2)AIR_CHECK(p->rotation_348==-0x1.2d97c8p+2f);
  if(i==0||i==3)AIR_CHECK(p->rotation_348==0.0f);
 }
 e=ssx3_player_reset(p,s);
 done:t->air_rotation_animation_multiplier=animation;
 #undef AIR_CHECK
 if(!e)puts("PLAYER_AIR_ROTATION_PASS actual_3C810_571C0_channel_to_rate_goals_Rider_playback_parameter shared_3C700_3CAB0_pose actual_3F1C0_root_publication_quantized_rates_channel_clear exit_reset_reuse intermediate_angle_inputs_not_full_airborne_frame_or_jump_dispatch");
 return e;
}
static int player_fixture_jump_sound(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="actual LAND jump/crash Sound and retained event queue";
 struct ssx3_native_sound_context *o=f->sound;int e,loaded=0;
 e=ssx3_native_sound_context_world_land(o,&loaded);if(e)return e;if(!loaded)return ENODATA;
 int32_t replay=f->game.replay->state,material=p->surface_material_index;
 float vertical=p->vertical_speed;int32_t depth=o->inherited.context.depth;
 f->game.replay->state=15;
 e=ssx3_player_physics_change_mode(p,&f->reset,1);if(e)goto done;
 p->surface_material_index=0;p->vertical_speed=0.0f;
 for(unsigned i=0;i<2;i++){
  e=ssx3_sound_player_jump(o,p,&f->reset);if(e)goto done;
  if(o->player_jump_handle<0||o->inherited.context.depth!=depth||p->rider_sound->active||
    !o->player_sound_enabled[p->selection_index]){e=EIO;goto done;}
  struct ssx3_sound_bank_monitor *m=NULL;
  e=ssx3_sound_inherited_find_monitor(&o->inherited,1,o->player_jump_handle,&m);if(e)goto done;
  if(!m||m->instrument!=2||m->volume!=(i?127:64)||
     m->attachment_owner!=&p->speech_entity->owner||m->bank_slot!=o->inherited.effects.states[10].bank_slot){e=EIO;goto done;}
  if(i){
   e=ssx3_sound_player_queue_add(o,3,o->player_jump_handle,-1,0,0);if(e)goto done;
   int found=0;e=ssx3_sound_player_queue_contains(o,3,0,&found);if(e)goto done;if(!found){e=EIO;goto done;}
   e=ssx3_sound_player_queue_update(o);if(e)goto done;
   e=ssx3_sound_player_queue_contains(o,3,0,&found);if(e)goto done;if(!found){e=EIO;goto done;}
  }
  struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_monitor_reset(&o->inherited,m,&outcome);if(e)goto done;
  p->vertical_speed=1.0f;
 }
 /*Dead native handle is discarded by1115D0 rather than made live by the queue. */
 e=ssx3_sound_player_queue_update(o);if(e)goto done;
 {int found=1;e=ssx3_sound_player_queue_contains(o,3,0,&found);if(e)goto done;if(found){e=EIO;goto done;}}
 p->surface_material_index=2;
 e=ssx3_sound_player_crash(o,p,&f->reset);if(e)goto done;
 {struct ssx3_sound_bank_monitor *m=NULL;
  for(unsigned i=0;i<64;i++)if(o->inherited.monitors[i].mode==1&&o->inherited.monitors[i].instrument==9&&
    o->inherited.monitors[i].attachment_owner==&p->speech_entity->owner)m=&o->inherited.monitors[i];
  if(!m||m->bank_slot!=o->inherited.effects.states[10].bank_slot){e=EIO;goto done;}
  struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_monitor_reset(&o->inherited,m,&outcome);if(e)goto done;
 }
 done:
 p->surface_material_index=material;p->vertical_speed=vertical;f->game.replay->state=replay;
 if(!e)e=ssx3_player_reset(p,&f->reset);
 if(!e)puts("PLAYER_JUMP_SOUND_PASS actual_WORLD_LAND_bank10 positional_jump_and_crash voices_monitor_Player_loans volume_clamp real_event_ring_live_query_retire no_full_jump_or_bailout_dispatch");
 return e;
}
static int player_fixture_jump_scoring(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="complete scoring finalizers and lean jump with retained native parents";
 int e=0,taken=0;struct ssx3_native_replay *r=f->game.replay;
 int32_t saved_state=r->state;struct ssx3_game_mode_selection *mode=&f->game.process->game_mode.selection;
 int32_t category=mode->category,session=mode->session;
 struct ssx3_rider_metrics *m=p->metrics;float result;
 #define JUMP_CHECK(x) do{if(!(x)){fprintf(stderr,"Jump/scoring line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 r->state=15;mode->category=0;mode->session=0;
 /* Real scalar trick inputs, real descriptor/text/queue/history consumers. */
 ssx3_rider_metrics_clear_trick(m);ssx3_rider_metrics_clear_chain(m);
 uint32_t count=m->statistics.source_108,rotation=m->statistics.rotation_degrees[0];
 int32_t score=m->statistics.total_score,events=f->world_scripts.event_count;
 m->trick.score=1.0f;m->trick.multiplier=2.0f;m->trick.rotation_primary=0x1.921fb6p+1f;
 e=ssx3_player_finish_jump_score(p,1,0,&result);if(e)goto done;
 JUMP_CHECK(result==1.0f&&m->statistics.total_score==score+20000&&m->statistics.source_108==count+1&&
  m->statistics.rotation_degrees[0]==rotation+180&&m->chain_count==1&&m->history_cursor==1&&
  m->hud[0].kind==0&&m->hud[0].text[0]&&m->hud[24].kind==24&&
  f->world_scripts.event_count==events+1&&f->world_scripts.events[events].kind==SSX3_WSCRIPT_TRICK&&
  m->trick.flags[0]==1&&!m->trick.flags[1]&&m->trick.score==0.0f);
 /* Exercise the live category4 route through actual kind13/profile owners.
  * BSS next-threshold0 is retained; the separate career initializer is not
  * synthesized in this fixture or in Player construction. */
 mode->category=4;mode->session=0;
 uint32_t awards=f->game.process->rider_awards.progress_total;
 m->trick.score=1.0f;
 e=ssx3_player_finish_lean_score(p,&result);if(e)goto done;
 int notice=0;for(size_t i=0;i<m->hud_count;i++)if(m->hud[i].kind==47)notice=1;
 JUMP_CHECK(result==1.0f&&f->game.process->rider_awards.progress_total==awards+20&&notice);
 mode->category=0;
 /*353B0 clears the nonzero trick owner, preserving the independent chain. */
 ssx3_rider_metrics_clear_trick(m);m->trick.ground_state=2;m->trick.flags[1]=1;
 m->trick.rotation_primary=0x1.921fb6p+0f;m->trick.value_64=7.0f;m->trick.secondary_time=3.0f;
 uint32_t old_chain=m->chain_count,old_history=m->history_cursor;
 e=ssx3_player_finish_wall_score(p,&result);if(e)goto done;
 JUMP_CHECK(m->trick.ground_state==0&&!m->trick.flags[1]&&m->trick.rotation_primary==0.0f&&
  m->trick.value_64==-1.0f&&m->trick.secondary_time==0.0f&&m->chain_count==old_chain&&m->history_cursor==old_history);
 for(unsigned side=0;side<2;side++){
  e=ssx3_player_reset(p,&f->reset);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)goto done;
  e=ssx3_player_physics_change_submode(p,&f->reset,0);if(e)goto done;
  struct ssx3_replay_input_record packet={0,(side?33u:31u)<<6};
  e=ssx3_player_ground_lean(p,&f->reset,&packet,&taken);if(e)goto done;JUMP_CHECK(taken);
  /*37B30 handles either active lean phase; bit17 arms before release. */
  packet.first=0x20000u;struct ssx3_game_random random=*f->reset.random;
  e=ssx3_player_ground_lean_jump(p,&f->reset,&packet,&taken);if(e)goto done;
  JUMP_CHECK(!taken&&p->physics.ground_lean.flag&&!memcmp(f->reset.random,&random,sizeof random));
  p->channels[SSX3_PLAYER_CHANNEL_12].current=side?0.75f:0.25f;
  p->speed_limit_350=2000.0f;p->surface_material_index=0;
  memcpy(p->surface_normal,f->reset.render_world->unit_axes[2],sizeof p->surface_normal);
  memcpy(p->surface_previous_normal,p->surface_normal,sizeof p->surface_previous_normal);
  memcpy(p->surface_tangent,f->reset.render_world->unit_axes[1],sizeof p->surface_tangent);
  p->velocity[0]=0;p->velocity[1]=100;p->velocity[2]=p->velocity[3]=0;
  events=f->world_scripts.event_count;packet.first=0;
  e=ssx3_player_ground_lean_jump(p,&f->reset,&packet,&taken);if(e)goto done;
  JUMP_CHECK(taken&&p->physics.mode==1&&p->physics.submode==5&&
   p->load_prefix.animation.animation->current[2]==(side?0x23u:0x1bu)&&
   f->world_scripts.event_count==events+1&&f->world_scripts.events[events].kind==SSX3_WSCRIPT_JUMP&&
   p->reset.flag_608&&p->velocity[2]>0&&!p->physics.input_failure);
  struct ssx3_sound_bank_monitor *monitor=NULL;
  e=ssx3_sound_inherited_find_monitor(&f->sound->inherited,1,f->sound->player_jump_handle,&monitor);if(e)goto done;
  JUMP_CHECK(monitor&&monitor->attachment_owner==&p->speech_entity->owner);
  struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_monitor_reset(&f->sound->inherited,monitor,&outcome);if(e)goto done;
  if(!side){
   struct ssx3_player_ground_contact contact={.surface_index=0};
   memcpy(contact.point,p->motion.position,sizeof contact.point);
   memcpy(contact.normal,f->reset.render_world->unit_axes[2],sizeof contact.normal);
   m->trick.score=6.0f;m->trick.rotation_primary=0x1.921fb6p+1f;
   int32_t prior=m->statistics.total_score;
   e=ssx3_player_finish_landing(p,&f->reset,&f->game.process->player,0,0,0,&contact,1200.0f);if(e)goto done;
   JUMP_CHECK(m->statistics.total_score==prior+60000&&m->trick.score==0.0f&&
    ((struct ssx3_player_human *)p)->maximum_measurement>=600.0f&&p->air_stream_intensity==0.0f);
   monitor=NULL;e=ssx3_sound_inherited_find_monitor(&f->sound->inherited,1,f->sound->player_landing_handle,&monitor);if(e)goto done;
   JUMP_CHECK(monitor&&monitor->instrument==1&&monitor->volume==10&&monitor->radius==0x41f00000&&
    monitor->attachment_owner==&p->speech_entity->owner);
   e=ssx3_sound_monitor_reset(&f->sound->inherited,monitor,&outcome);if(e)goto done;
  }
  e=ssx3_player_physics_change_mode(p,&f->reset,2);if(e)goto done;
  struct ssx3_player_collision_body *board=p->motion.board;
  JUMP_CHECK(board&&p->physics.board.state==1&&
   !memcmp(p->physics.board.previous_position,p->motion.position,sizeof p->motion.position)&&
   !memcmp(p->physics.board.initial_position,p->motion.position,sizeof p->motion.position)&&
   p->contact_physics->extent==ssx3_native_original_mul_f32(120.0f,0x1.bc71c8p+4f));
  e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)goto done;
  p->velocity[2]=2.0f;p->rotation_348=3.0f;p->rotation_34c=-4.0f;
  e=ssx3_player_physics_change_mode(p,&f->reset,2);if(e)goto done;
  JUMP_CHECK(p->motion.board==board&&!p->physics.board.state&&!p->physics.board.flag&&
   p->velocity[2]==0.0f&&p->rotation_348==0.0f&&p->rotation_34c==0.0f);
 }
 done:
 mode->category=category;mode->session=session;r->state=saved_state;
 if(!e)e=ssx3_player_reset(p,&f->reset);
 if(e)fprintf(stderr,"Complete jump/scoring stage error=%d input=%d\n",e,p->physics.input_failure);
 if(!e)puts("PLAYER_JUMP_SCORING_PASS real_finalizer_descriptor_text_history_statistics_WScript actual_award_services_profile_progress lean_release_both_sides full_2CD00_order Physics1_submode5 full_2F410_explicit_contact_input LAND_voice_Player_loans_retirement_reset no_positive_World_or_full_ground_dispatch");
 #undef JUMP_CHECK
 return e;
}
static int player_fixture_ground_handoffs(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="connected lean-air, contact recovery and bailout root handoffs";
 struct ssx3_native_sound_context *sound=f->sound;const struct ssx3_player_reset_services *r=&f->reset;
 float gain=sound->settings.values[4].requested;int32_t replay=f->game.replay->state;
 sound->settings.values[4].requested=0.0f;f->game.replay->state=15;
 int e=0,taken=0;
 #define HANDOFF_CHECK(x) do{if(!(x)){fprintf(stderr,"Ground handoff line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 /*38690's final selection uses actual loaded Rider nodes. Numeric inputs
  * are explicit component cases, not a simulated Player or injected contact. */
 static const struct {float speed,camera,bend,special;int material;uint32_t selection;} ground_choices[]={
  {1000,0,0,0,0,5},{2000,1,0,0,0,6},{2000,1,0,0,2,7},{2000,1,0,1,0,8},
  {1000,0,0,0,4,14},{1000,1,0,0,4,15},{100,0,0.9f,0,0,13},{100,0,-0.9f,0,0,12}
 };
 for(size_t i=0;i<sizeof ground_choices/sizeof ground_choices[0];i++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,r->animations,r->catalog,r->random,
   p->load_prefix.character_mask,5,r->render_world->identity_transform);if(e)goto done;
  p->rotation_348=0.2f;p->current_stance=0;p->camera_scalar_368=ground_choices[i].special;
  p->channels[SSX3_PLAYER_BEND_260].current=0.0f;p->channels[SSX3_PLAYER_BEND_284].current=ground_choices[i].bend;
  p->channels[SSX3_PLAYER_CAMERA_290].current=ground_choices[i].camera;
  p->velocity[0]=ground_choices[i].speed;p->velocity[1]=p->velocity[2]=p->velocity[3]=0.0f;
  p->surface_material_index=ground_choices[i].material;
  e=ssx3_player_ground_select_animation(p,r,0.0f,0.0f);if(e)goto done;
  HANDOFF_CHECK(p->load_prefix.animation.animation->current[2]==ground_choices[i].selection);
 }
 for(unsigned side=0;side<2;side++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,r,0);if(!e)e=ssx3_player_physics_change_submode(p,r,0);if(e)goto done;
  struct ssx3_replay_input_record packet={0,(side?32u:31u)<<6};
  e=ssx3_player_ground_lean(p,r,&packet,&taken);if(e)goto done;HANDOFF_CHECK(taken);
  p->channels[SSX3_PLAYER_CHANNEL_10].current=1.0f;
  e=ssx3_player_ground_lean_begin(p,r,&packet);if(e)goto done;
  /*Explicit phase/angle component inputs exercise both actual36D30 turn
   *branches; this does not claim a full381B0 packet dispatch. */
  p->physics.ground_lean.phase=2;
  p->channels[SSX3_PLAYER_CHANNEL_12].current=side?0.1f:0.9f;
  e=ssx3_player_initial_animation_select(&p->load_prefix.animation,r->animations,r->catalog,r->random,
   p->load_prefix.character_mask,side?0x25u:0x1du,r->render_world->identity_transform);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,r,1);if(e)goto done;
  e=ssx3_player_ground_lean_air(p,r,&taken);if(e)goto done;
  HANDOFF_CHECK(taken&&p->physics.mode==1&&p->physics.submode==5&&
   p->load_prefix.animation.animation->current[2]==0x11fu);
 }
 for(unsigned branch=0;branch<3;branch++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  p->contact_elapsed_4d0=branch==0?-1.0f:branch==1?NAN:0.0f;
  p->rotation_348=0.0f;p->surface_normal[2]=1.0f;
  e=ssx3_player_contact_recovery(p,r,&taken);if(e)goto done;
  HANDOFF_CHECK(taken==(branch==2));
  if(branch==2)HANDOFF_CHECK(p->physics.submode==10&&p->physics.contact_recovery_phase==1);
 }
 for(unsigned branch=3;branch<=4;branch++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,r,0);if(!e)e=ssx3_player_physics_change_submode(p,r,0);if(e)goto done;
  p->surface_material_index=2;p->reset.value_390=branch;
  struct ssx3_player_bailout_contact contact={.normal={0,0,1,0},.strength=1.0f};
  memcpy(contact.point,p->motion.position,sizeof contact.point);
  int32_t events=f->world_scripts.event_count;
  e=ssx3_player_bailout(p,r,branch==3?0x166u:0x167u,0,2,&contact);if(e)goto done;
  HANDOFF_CHECK(p->physics.mode==2&&p->physics.submode==8&&!p->physics.input_failure&&
   !p->reset.value_390&&!p->animation_state_398&&f->world_scripts.event_count==events+1&&
   f->world_scripts.events[events].kind==SSX3_WSCRIPT_WIPEOUT);
  for(unsigned i=0;i<64;i++){
   struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[i];
   if(m->attachment_owner==&p->speech_entity->owner){struct ssx3_sound_monitor_outcome outcome={0};
    e=ssx3_sound_monitor_reset(&sound->inherited,m,&outcome);if(e)goto done;}
  }
  e=ssx3_player_physics_change_submode(p,r,13);if(e)goto done;
 }
 for(unsigned buttons=1;buttons<=3;buttons++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,r,0);if(!e)e=ssx3_player_physics_change_submode(p,r,0);if(e)goto done;
  uint8_t first=(uint8_t)(buttons&1u),second=(uint8_t)((buttons>>1)&1u);int active=0;
  e=ssx3_player_update_button_animation(p,r,first,second,&active);if(e)goto done;
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
  uint32_t initial=buttons==3?0x142u:first?0x144u-p->current_stance:0x143u+p->current_stance;
  HANDOFF_CHECK(active&&a->current[1]==initial&&a->mask[0]==UINT32_MAX&&a->mask[1]==UINT32_MAX);
  unsigned frame=0;uint32_t wanted=buttons==3?0x145u:initial==0x143u?0x146u:0x147u;
  while(a->current[0]!=wanted&&frame++<180){
   e=player_fixture_rider_tick(f,p);if(e)goto done;
   e=ssx3_player_update_button_animation(p,r,first,second,&active);if(e)goto done;
  }
  HANDOFF_CHECK(frame<180&&active&&a->current[0]==wanted);
  e=ssx3_player_update_button_animation(p,r,0,0,&active);if(e)goto done;
  HANDOFF_CHECK(a->current[0]==0x1b6u);
 }
 /*2E430/3ACD0: exercise the real special-event owner and mutable table
  *through a retained Rider. Inputs here are explicit component inputs. */
 for(unsigned kind=0;kind<5;kind++)for(unsigned side=0;side<2;side++){
  e=ssx3_player_reset(p,r);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,r,0);if(!e)e=ssx3_player_physics_change_submode(p,r,0);if(e)goto done;
  p->reset.value_390=kind;p->current_stance=(uint8_t)side;
  p->channels[SSX3_PLAYER_ANIMATION_314].current=0.0f;
  p->channels[SSX3_PLAYER_ANIMATION_320].current=0.0f;
  p->reset.physics_3c0=0.0f;
  e=ssx3_player_jump_buttons(p,r,1,0,&taken);if(e)goto done;
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
  HANDOFF_CHECK(taken&&p->physics.submode==2&&a->current[2]==f->game.process->player.jump_animation[0][kind]&&
   p->channels[SSX3_PLAYER_CHANNEL_1].target==0.0f&&p->channels[SSX3_PLAYER_CHANNEL_1].step==0x1.111112p-5f);
  struct ssx3_game_random random_before=*r->random;
  e=ssx3_player_select_orientation_animation(p,r,f->game.process->player.jump_animation);if(e)goto done;
  HANDOFF_CHECK(!memcmp(&random_before,r->random,sizeof random_before));
  e=ssx3_player_physics_change_submode(p,r,0);if(e)goto done;
  p->reset.physics_3c0=NAN;
  e=ssx3_player_jump_buttons(p,r,1,0,&taken);if(e)goto done;
  HANDOFF_CHECK(!taken&&p->physics.submode==0&&p->reset.physics_3c0==1.0f);
  e=ssx3_player_jump_buttons(p,r,0,1,&taken);if(e)goto done;
  HANDOFF_CHECK(taken&&p->physics.submode==2&&(p->physics.effects.special.flags&0x20u));
  /*Full3AD00 held and released frames, on the SAME live jump owner. */
  const struct ssx3_replay_input_record held={0x2000u|(31u<<15),31u};
  e=ssx3_player_jump_frame(p,r,&held);if(e)goto done;
  HANDOFF_CHECK(p->physics.submode==2&&!p->physics.input_failure);
  e=player_fixture_rider_tick(f,p);if(e)goto done;
  const struct ssx3_replay_input_record released={0};
  e=ssx3_player_jump_frame(p,r,&released);if(e)goto done;
  HANDOFF_CHECK(p->physics.mode==1&&p->physics.submode==5&&!p->reset.value_390&&!p->physics.input_failure);
  for(unsigned i=0;i<64;i++){
   struct ssx3_sound_bank_monitor *monitor=&sound->inherited.monitors[i];
   if(monitor->attachment_owner==&p->speech_entity->owner){struct ssx3_sound_monitor_outcome outcome={0};
    e=ssx3_sound_monitor_reset(&sound->inherited,monitor,&outcome);if(e)goto done;}
  }
 }
 e=ssx3_player_reset(p,r);
 done:sound->settings.values[4].requested=gain;f->game.replay->state=replay;
 #undef HANDOFF_CHECK
 if(!e)puts("PLAYER_GROUND_HANDOFF_PASS actual_2E430_3ACD0_all5classes_both_stances_special_event_NaN_decline_same_selection_RNG_preserved_2E870_button_pairs_authored_Rider_events_base_transitions_36D30_both_turn_score_handoffs_38E40_elapsed_contact_decline_NaN_recovery_2F5B0_lean3_4_hips_root_real_Rider_crash_Replay_WScript_Board_exit_reset explicit_phase_inputs_no_full_ground_dispatch_or_positive_bailout_speech");
 return e;
}
#include "native_grid_actor_process.h"
#include "native_grid_actor_change_queue.h"
#include "native_grid_class4_owner.h"
#include "native_grid_basic_owner.h"
#include "native_player_rail_owner.h"
#include "native_player_rail_construct.h"
#include "native_grid_class4_controller.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_spline_instance.h"
#include "native_grid_script_actor_ops.h"
#include "native_player_manager_empty.h"
#include "native_gameplay_course_input.h"
#include "native_frontend_rules.h"
#include "native_sound_countdown_music.h"
#include "native_sound_gameplay_begin_tail.h"
#include "native_game_start_services.h"
#include "player_route_probe.inc"
#include "player_avalanche_resource_probe.inc"
#include "native_player_contact_script.h"
#include "player_collision_response_probe.inc"
#include "player_collision_special77_probe.inc"
#include "player_dynamic_probe.inc"
#include "player_active_draw_probe.inc"
#include "player_physics_query_probe.inc"
#include "player_physics_air_probe.inc"
#include "player_physics_ground_probe.inc"
#include "player_physics_board_probe.inc"
#include "player_course_trigger_probe.inc"
#include "player_peer_probe.inc"
#include "player_audio46_meter_probe.inc"
#include "player_state2_runtime_probe.inc"
static int shared_fixture_open(struct shared_fixture *,struct player_speech_fixture *,struct ssx3_command_banks *,int,int);
static int shared_fixture_close(struct shared_fixture *);
static void shared_fixture_fail(struct shared_fixture *,int);
#include "player_hud47_probe.inc"
#include "player_trail25_probe.inc"
#include "player_spark26_probe.inc"
#include "player_mode_results.inc"
static int player_fixture_two_humans(struct player_speech_fixture *f,struct ssx3_native_game_action_owner *actions,struct ssx3_command_banks *banks,int dynamic)
{
 f->stage="two actual Human indices, manager sensing and view lifetimes";
 struct ssx3_player_manager *m=f->game.players;struct ssx3_player_human *other=NULL;
 int e=0,native=0,restore_port=0;int32_t old_port=0;int single_closed=0;
 #define TWO_CHECK(x) do{if(!(x)){fprintf(stderr,"Two Humans line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 TWO_CHECK(m->human_count==1&&m->player_count==1&&m->owned_humans[0]);
 /*Actual139C0 loads both Humans before CCE9F constructs their views.
  *A prior one-view fixture cannot supply Human1's reset callback. */
 e=ssx3_native_gameplay_close_view_effects(&f->game);if(e)goto done;
 e=ssx3_native_gameplay_close_views(&f->game);if(e)goto done;single_closed=1;
 e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
 e=player_fixture_load_human_index(f,other,banks,&f->reset,1);
 if(e){fprintf(stderr,"Human1 load state=%d load=%d prefix=%d pose=%d reset=%d\n",other->player.load_state,other->player.load_error,
  other->player.load_prefix.failure,other->player.load_prefix.pose.failure,other->player.reset.failure);goto done;}
 TWO_CHECK(other->player.selection_index==1&&other->player.local_human_index==1&&other->player.load_state==7);
 if(!ssx3_game_services_active_controller(f->sound->process->services,1,&old_port,&native)){e=native?native:EIO;goto done;}
 if(!ssx3_game_services_character_controller(f->sound->process->services,1,1,&native)){e=native?native:EIO;goto done;}restore_port=1;
 e=ssx3_player_human_bind_input(other,actions);if(e)goto done;
 e=ssx3_player_manager_adopt_human(m,&other);if(e)goto done;
 struct ssx3_player *first=m->players[0],*second=m->players[1];
 TWO_CHECK(!other&&m->human_count==2&&m->player_count==2&&first!=second&&
  first->selection_index==0&&second->selection_index==1&&first->input!=second->input);
 e=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,2);if(e)goto done;
 e=ssx3_native_gameplay_open_view_effects(&f->game,&f->script_owner->observers);if(e)goto done;
 TWO_CHECK(f->game.views->camera_count==2&&first->camera_borrowers&&second->camera_borrowers);
 e=ssx3_player_manager_initialize_proximity(m);if(e)goto done;
 TWO_CHECK(first->proximity[1].active&&second->proximity[0].active&&
  first->proximity[1].other_human&&second->proximity[0].other_human);
 uint32_t tick=m->tick;TWO_CHECK((dynamic||((int32_t)tick%6==0&&!m->ranking_kind)));
 /* Mode2 retains the actual pair for the separate effect component. */
 if(dynamic==2)goto done;
 if(dynamic){
  struct ssx3_game_configuration *config=NULL;
  if(!ssx3_game_services_configuration(f->sound->process->services,&config,&native)){e=native?native:EIO;goto done;}
  e=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(e)goto done;
  e=player_peer_probe(f,first,second);goto done;
 }
 e=ssx3_player_manager_update_proximity(m,&f->reset);if(e)goto done;
 int kind=0;e=ssx3_player_proximity_relationship(&f->reset,0,1,&kind);if(e)goto done;
 TWO_CHECK(m->tick==tick&&first->proximity[1].distance==second->proximity[0].distance&&
  isfinite(first->proximity[1].distance)&&first->proximity[1].contact==(kind>1)&&!second->proximity[0].contact&&
  first->reset.value_154==-50000.0f&&second->reset.value_158==50000.0f);
 e=ssx3_player_update_nearby_reaction(first,&f->reset);if(!e)e=ssx3_player_update_nearby_reaction(second,&f->reset);if(e)goto done;
 TWO_CHECK(ssx3_player_manager_retire_human(m,1)==EBUSY&&m->owned_humans[1]);
 done:
 if(dynamic&&!e)f->stage="peer HUD retirement";
 if(dynamic&&f->gameplay_hud.game){int close=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(!e)e=close;}
 if(dynamic&&!e)f->stage="peer view and transition retirement";
 {int close=ssx3_native_gameplay_close_view_effects(&f->game);if(!e)e=close;
  if(!close){close=ssx3_native_gameplay_close_views(&f->game);if(!e)e=close;}}
 if(dynamic&&!e)f->stage="peer second Human retirement";
 /* In the dynamic lifetime both real Humans remain intact until their
  * positional Sound monitors finish. The earlier view-owned EBUSY check
  * has already exercised the real premature-retirement refusal. */
 if(!dynamic&&m->owned_humans[1]){int close=ssx3_player_manager_retire_human(m,1);if(!e)e=close;}
 if(other){int close=ssx3_player_human_close(&other);if(!e)e=close;}
 if(restore_port&&dynamic&&m->owned_humans[1]&&getenv("SSX3_NATIVE_TEST_HUD47_INPUT")){
  f->final_second_controller_port=old_port;f->restore_second_controller=1;restore_port=0;
  fprintf(stderr,"HUD47_INPUT_ASSIGNMENT_RETAINED player=1 current=1 prior=%d live_Human_and_UI_loan\n",old_port);
 }
 if(restore_port&&!ssx3_game_services_character_controller(f->sound->process->services,1,old_port,&native)&&!e)e=native?native:EIO;
 if(!e&&single_closed&&!dynamic)e=player_fixture_open_views(f,actions,0);
 #undef TWO_CHECK
 if(!e&&!dynamic)puts("PLAYER_TWO_HUMANS_PASS actual_index0_1_load7 input_owners manager_adoption real_two_views_TransitionMan lifetime14030_14400_original_profile_relation_distance_asymmetric_flag_both_reset_limits actual_nearby_Rider_consumer active_view_retirement_refusal close_views_then_last_Human_reuse no_full_manager_frame_or_physical_second_controller_claim");
 return e;
}
#include "player_effects27_probe.inc"
#include "player_color_effects27_probe.inc"
#include "player_manager28_probe.inc"
#include "shared_fixture_lifecycle.inc"
#include "player_row44_sky_probe.inc"
#include "player_row44_mission_probe.inc"
#include "player_mission39_probe.inc"
#include "player_replay41_probe.inc"
#include "player_replay41_surface_probe.inc"
#include "player_replay41_manager_probe.inc"
#include "player_replay41_wscript_probe.inc"
static int player_fixture_loops(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="persistent Player loops and complete113BA0 recovery";
 struct ssx3_native_sound_context *o=f->sound;
 struct ssx3_audio_voice_pool *pool=o->inherited.effects.voices;
 int e=0;int32_t replay=f->game.replay->state,depth=o->inherited.context.depth;
 int32_t handles[2]={-1,-1};struct ssx3_sound_bank_monitor *monitors[2]={0};
 f->game.replay->state=15;
 #define LOOP_CHECK(x) do{if(!(x)){fprintf(stderr,"Player loops line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 LOOP_CHECK(pool&&pool->actor&&p->loop_sound[0]==-1&&p->loop_sound[1]==-1);
 unsigned progressed=0,ticked=0;uint8_t phases[2]={0};uint32_t mod_handles[2]={0};
 for(unsigned slot=0;slot<2;slot++){
  /* 18F130 publishes the real event under this recursive actor. Retain it
   * through this event's own group snapshot: a short earlier layer may retire
   * before a later event has even been launched. */
  e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto done;
  e=ssx3_sound_player_loop_begin(o,p,&f->reset,slot);
  if(!e){
   handles[slot]=p->loop_sound[slot];if(handles[slot]<0)e=EIO;
  }
  if(!e)e=ssx3_sound_inherited_find_monitor(&o->inherited,1,handles[slot],&monitors[slot]);
  if(!e){struct ssx3_sound_bank_monitor *m=monitors[slot];
   if(!m||m->close_on_end||m->subject.kind!=SSX3_SOUND_SUBJECT_PLAYER||m->subject.value.player!=p||
      m->instrument!=(int32_t)(51+slot)||m->attachment_owner!=&p->speech_entity->owner||
      m->volume_control!=&o->settings.values[5].effective||m->bank_slot!=o->inherited.effects.states[0].bank_slot)e=EIO;
  }
  if(!e){struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handles[slot]);
   /* 193940 returns the LAST layer. Its genuine shared event tag selects
    * an earlier modulated group belonging to this same published event. */
   uint8_t tag=v?pool->slots[v->slots[0]].event_tag:0;
   for(struct ssx3_audio_voice_group *q=pool->groups;q;q=q->next)
    if(tag&&pool->slots[q->slots[0]].event_tag==tag&&q->pitch_modulation.entries){
     mod_handles[slot]=q->handle;phases[slot]=q->pitch_phase;break;
    }
  }
  {int unlock=ssx3_native_audio_actor_unlock(pool->actor);if(!e)e=unlock;}
  if(e)goto done;
  e=ssx3_sound_player_loop_begin(o,p,&f->reset,slot);if(e)goto done;
  LOOP_CHECK(p->loop_sound[slot]==handles[slot]&&o->inherited.context.depth==depth&&!p->rider_sound->active);
 }
 LOOP_CHECK(mod_handles[0]&&mod_handles[1]);
 for(unsigned wait=0;wait<3000;wait++){
  e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto done;
  for(unsigned slot=0;slot<2;slot++){
   struct ssx3_audio_voice_group *v=ssx3_audio_voice_pool_lookup(pool,mod_handles[slot]);
   if(v&&v->rate[0].source_position)progressed|=1u<<slot;
   if(v&&v->pitch_phase!=phases[slot])ticked|=1u<<slot;
  }
  e=ssx3_native_audio_actor_unlock(pool->actor);if(e)goto done;
  if(progressed==3&&ticked==3)break;
  int native=0;if(!ssx3_native_file_pump_actor(o->files,&native)){e=native?native:EIO;goto done;}
  ssx3_process_callbacks_dispatch(o->process->callbacks,0);e=atomic_load(&o->process->callbacks->error);if(e)goto done;
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 LOOP_CHECK(progressed==3&&ticked==3);
 {int taken=1;e=ssx3_player_recovery_handoff(p,&f->reset,0,0,&taken);if(e)goto done;
  LOOP_CHECK(!taken&&p->loop_sound[0]==handles[0]&&p->loop_sound[1]==handles[1]);
  e=ssx3_player_recovery_handoff(p,&f->reset,0,1,&taken);if(e)goto done;
  struct ssx3_transition_manager *m=f->game.transition[p->local_human_index];
  LOOP_CHECK(taken&&p->physics.mode==3&&p->physics.submode==9&&p->physics.recovery.triggered&&
   m&&m->active&&m->mode==1&&m->first&&m->second&&m->fade_in==0.5f&&m->fade_out==0.5f);
  unsigned updates=0;
  while(m->active&&updates++<120){e=ssx3_transition_manager_update_plain(m,f->game.process);if(e)goto done;}
  LOOP_CHECK(updates<120&&!m->active&&!m->first&&!m->second&&!m->mode);
  f->stage="complete recovery frame path reselection placement effects camera and exit";
  unsigned frames=0;
  while(p->physics.submode==9&&frames++<120){
   e=ssx3_player_recovery_frame(p,&f->reset);if(e)goto done;
  }
  LOOP_CHECK(frames<120&&p->physics.mode==1&&p->physics.submode==4&&
   p->physics.recovery.phase==1.0f&&!m->active&&p->track.other_path&&
   p->track.other_distance==p->track.other_distance_previous&&
   p->load_prefix.animation.animation->lists[2].head->transform_parameter==UINT32_C(0x3f800000));
  /*Explicit user-requested recovery exercises the other real34BC0 penalty
   * branch, then drives the actual fade and recovery states in frame order. */
  uint32_t resets=p->metrics->statistics.statistic_24;
  e=ssx3_player_recovery_handoff(p,&f->reset,1,0,&taken);if(e)goto done;
  LOOP_CHECK(taken&&!p->physics.recovery.triggered&&m->active);
  frames=0;
  while(p->physics.submode==9&&frames++<120){
   e=ssx3_player_recovery_frame(p,&f->reset);if(e)goto done;
   e=ssx3_transition_manager_update_plain(m,f->game.process);if(e)goto done;
  }
  LOOP_CHECK(frames<120&&p->physics.mode==1&&p->physics.submode==4&&
   p->metrics->statistics.statistic_24==resets+1&&!m->active&&!m->first&&!m->second&&
   p->load_prefix.animation.animation->lists[2].head->transform_parameter==UINT32_C(0x3f800000));
  /*35630 and35DB0 share the actual2F01AC cell. A zero component input
   *must evaluate the actual retained distance instead of a cached796. */
  struct ssx3_player_process *t=&f->game.process->player;float ahead=t->recovery_track_ahead;
  t->recovery_track_ahead=0.0f;
  e=ssx3_player_reset_track(p,f->reset.track,t,0);
  t->recovery_track_ahead=ahead;if(e)goto done;
  float expected[4];e=ssx3_player_track_point(p->track.other_path,p->track.other_distance,expected,NULL);if(e)goto done;
  LOOP_CHECK(!memcmp(p->track.other_ahead,expected,sizeof expected));
  e=ssx3_player_reset_track(p,f->reset.track,t,0);if(e)goto done;
 }
 LOOP_CHECK(p->loop_sound[0]==-1&&p->loop_sound[1]==-1&&o->inherited.context.depth==depth);
 for(unsigned slot=0;slot<2;slot++)LOOP_CHECK(monitors[slot]->close_on_end&&
  monitors[slot]->notification_state==1&&monitors[slot]->fade_ticks==75);
 {struct ssx3_sound_bank_monitor *cue=NULL;
  for(unsigned i=0;i<64;i++)if(o->inherited.monitors[i].mode==1&&o->inherited.monitors[i].instrument==123&&
   o->inherited.monitors[i].bank_slot==o->inherited.effects.states[0].bank_slot)cue=&o->inherited.monitors[i];
  LOOP_CHECK(cue&&cue->volume_control==&o->settings.values[5].effective);
 }
 for(unsigned wait=0;wait<3000;wait++){
  unsigned retired=0;
  for(unsigned slot=0;slot<2;slot++){
   struct ssx3_sound_bank_monitor *m=NULL;
   e=ssx3_sound_inherited_find_monitor(&o->inherited,1,handles[slot],&m);if(e)goto done;
   if(!m)retired|=1u<<slot;
  }
  if(retired==3)break;
  if(wait==2999){e=ETIMEDOUT;goto done;}
  int native=0;if(!ssx3_native_file_pump_actor(o->files,&native)){e=native?native:EIO;goto done;}
  ssx3_process_callbacks_dispatch(o->process->callbacks,0);e=atomic_load(&o->process->callbacks->error);if(e)goto done;
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 e=ssx3_sound_player_recovery(o,p,&f->reset);if(e)goto done;
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 done:
 f->game.replay->state=replay;
 #undef LOOP_CHECK
 if(!e)puts("PLAYER_LOOPS_PASS real_bank0_51_52 authored_gain_pitch_curves actual_device_source_progress native100Hz_phase_updates persistent_Player_subject_entity_loans idempotent_live_handles real2E2D0_3BCC0_existing_view_TransitionMan_white_shapes WrongWay full3BDE0_35DB0_track_reselection_25610_20CE0_real_effects_selected_camera_WScript_penalty_354F0_sub4_mode1 real113BA0_bank123_both75tick_fades natural_voice_and_monitor_retirement reset_reuse no_full_Player_frame");
 return e;
}
static int player_fixture_grunts(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_command_banks *banks)
{
 f->stage="authored117640 grunt banks and actual1195C0 voices";
 struct ssx3_native_sound_context *o=f->sound;int loaded=0,e=ssx3_sound_player_grunt_banks(o,&f->reset,&loaded);
 if(e)return e;if(loaded!=2){fprintf(stderr,"Grunt bank admission loaded=%d\n",loaded);return ENODATA;}
 float gain=o->settings.values[4].requested;int32_t replay=f->game.replay->state;
 struct ssx3_player_human *other=NULL;
 o->settings.values[4].requested=1.0f;f->game.replay->state=15;
 for(unsigned actor=0;actor<2;actor++){
  struct ssx3_player *q=p;
  if(actor){f->stage="grunt second real Human construction/load";e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
   e=player_fixture_load_human(f,other,banks,&f->reset);if(e)goto done;q=&other->player;}
  /*The real second retained Human uses this fixture's admitted load index0.
   *Supply virtual+18 index1 only as an explicit Sound component input, so
   *the actual AI-bank branch is tested without claiming a manager load join. */
  if(actor)q->selection_index=1;
  q->velocity[0]=200.0f;q->velocity[1]=q->velocity[2]=q->velocity[3]=0.0f;
  f->stage=actor?"grunt AI-bank1195C0 launch":"grunt first-Player1195C0 launch";
  e=ssx3_sound_player_wipeout_speech(o,q,&f->reset,0,0);if(e){fprintf(stderr,"Grunt launch actor=%u error=%d positional_fault=%d selection=%d\n",actor,e,q->rider_sound->fault,q->selection_index);goto done;}
  struct ssx3_sound_bank_monitor *m=NULL;
  for(unsigned i=0;i<64;i++)if(o->inherited.monitors[i].mode==1&&
   o->inherited.monitors[i].bank_slot==o->inherited.effects.states[actor?15:14].bank_slot&&
   o->inherited.monitors[i].attachment_owner==&q->speech_entity->owner)m=&o->inherited.monitors[i];
  if(!m){fprintf(stderr,"Grunt monitor absent actor=%u selection=%d contact=%g bank14=%d bank15=%d\n",actor,q->selection_index,q->contact_elapsed_4d0,o->inherited.effects.states[14].bank_slot,o->inherited.effects.states[15].bank_slot);e=ENODATA;goto done;}
  f->stage=actor?"grunt AI-bank device progress/retirement":"grunt Player-bank device progress/retirement";
  int32_t handle=m->handle;int queued=0;e=ssx3_sound_player_queue_contains(o,3,0,&queued);if(e)goto done;
  if(!queued){e=EIO;goto done;}
  int progressed=0,finished=0;
  struct ssx3_audio_voice_pool *pool=o->inherited.effects.voices;
  for(unsigned wait=0;wait<3000;wait++){
   e=ssx3_native_audio_actor_lock(pool->actor);if(e)goto done;
   struct ssx3_audio_voice_group *voice=ssx3_audio_voice_pool_lookup(pool,(uint32_t)handle);
   if(voice&&voice->source_frames)progressed=1;if(!voice)finished=1;
   e=ssx3_native_audio_actor_unlock(pool->actor);if(e)goto done;
   if(finished)break;
   int native=0;if(!ssx3_native_file_pump_actor(o->files,&native)){e=native?native:EIO;goto done;}
   ssx3_process_callbacks_dispatch(o->process->callbacks,0);
   e=atomic_load(&o->process->callbacks->error);if(e)goto done;
   struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
  }
  if(!finished||!progressed){e=finished?EIO:ETIMEDOUT;goto done;}
  struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_monitor_reset(&o->inherited,m,&outcome);if(e)goto done;
  e=ssx3_sound_player_queue_update(o);if(e)goto done;
  e=ssx3_sound_player_queue_contains(o,3,0,&queued);if(e)goto done;if(queued){e=EIO;goto done;}
  if(other){other->player.selection_index=0;e=ssx3_player_human_close(&other);if(e)goto done;}
 }
 e=ssx3_player_reset(p,&f->reset);
 done:o->settings.values[4].requested=gain;f->game.replay->state=replay;
 if(other){other->player.selection_index=0;int close=ssx3_player_human_close(&other);if(!e)e=close;}
 if(!e)puts("PLAYER_GRUNT_PASS actual_117640_first_Player_character_and_AI_authored_banks two_retained_loaded_Humans_explicit_second_Sound_index_1195C0_positional_voices_real_device_source_progress_natural_retirement_handle_queue_Player_loans no_full_bailout_speech_dispatch");
 return e;
}
static int player_fixture_reactions_sound(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="queued reactions and shared crowd/Player Sound ownership";
 struct ssx3_native_sound_context *o=f->sound;int e=0,member=-1,groups_open=0;
 float speech=o->settings.values[4].requested;
 int32_t replay=f->game.replay->state;f->game.replay->state=15;
 #define REACTION_CHECK(x) do{if(!(x)){fprintf(stderr,"Reaction/Sound line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 o->settings.values[4].requested=0.0f;
 for(int kind=1;kind<=6;kind++){
  e=ssx3_player_reset(p,&f->reset);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)goto done;
  e=ssx3_player_physics_change_submode(p,&f->reset,0);if(e)goto done;
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
  struct ssx3_game_random random=*f->reset.random;
  e=ssx3_player_queue_reaction(p,f->game.players,kind,1.0f);if(e)goto done;
  e=ssx3_player_update_reaction(p,&f->reset);if(e)goto done;
  REACTION_CHECK(p->reset.value_3b8==(uint32_t)kind&&!memcmp(&random,f->reset.random,sizeof random));
  e=ssx3_player_queue_reaction(p,f->game.players,kind,-3.0f);if(e)goto done;
  e=ssx3_player_update_reaction(p,&f->reset);if(e)goto done;
  REACTION_CHECK(!p->reset.value_3b8&&!memcmp(&random,f->reset.random,sizeof random));
  if(kind==6)p->channels[SSX3_PLAYER_CHANNEL_1].current=0.75f;
  e=ssx3_player_queue_reaction(p,f->game.players,kind,0.0f);if(e)goto done;
  e=ssx3_player_update_reaction(p,&f->reset);if(e)goto done;
  REACTION_CHECK(!p->reset.value_3b8&&p->reset.value_3b4==-1&&a->mask[0]==UINT32_MAX&&a->mask[1]==UINT32_MAX);
  if(kind==6)REACTION_CHECK(a->current[1]==0x1b6u&&!memcmp(&random,f->reset.random,sizeof random));
  else{
   uint32_t clip=kind==4?0x13au:kind==5?0x13eu:0x13bu;
   REACTION_CHECK(a->current[1]==clip&&a->lists[1].head);
   if(kind<=4){uint64_t mask=p->load_prefix.binding.upper;
    REACTION_CHECK(a->lists[1].head->mask[0]==(uint32_t)mask&&a->lists[1].head->mask[1]==(uint32_t)(mask>>32));}
   /*20DB60 returns category16 here, so the next reaction really waits. */
   e=ssx3_player_queue_reaction(p,f->game.players,3,0.0f);if(e)goto done;
   random=*f->reset.random;e=ssx3_player_update_reaction(p,&f->reset);if(e)goto done;
   REACTION_CHECK(p->reset.value_3b8==3&&!memcmp(&random,f->reset.random,sizeof random));
  }
 }
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 /*Actual source group construction/resources and Player position loan. */
 {int loaded=0;e=ssx3_native_sound_context_world_crowd(o,&loaded);if(e)goto done;REACTION_CHECK(loaded);}
 e=ssx3_sound_event_owner_open_groups(&o->events,o,o->files,*f->live_priority,1,5,"CIRCUIT");
 groups_open=o->events.event_groups!=NULL;if(e)goto done;
 e=ssx3_world_audio_group_add(o->events.event_groups,0,&p->speech_entity->position,100,0,&member);if(e)goto done;
 e=ssx3_world_audio_group_update(o->events.event_groups,0);if(e)goto done;
 struct ssx3_world_audio_group *g=&o->events.event_groups->groups[0];
 p->contact_physics->state=1;p->contact_physics->depth=3.0f;
 e=ssx3_sound_player_contact(o,p,&f->reset);if(e)goto done;
 REACTION_CHECK(g->state==1);
 o->player_state_5e40=7;
 e=ssx3_sound_player_score_reaction(o,p,&f->reset,0.0f);if(e)goto done;
 REACTION_CHECK(!g->state&&!o->player_state_5e40);
 static const float amount[3]={0.1f,0.4f,0.7f};
 for(unsigned tier=0;tier<3;tier++){
  e=ssx3_sound_player_score_reaction(o,p,&f->reset,amount[tier]);if(e)goto done;
  if(o->events.crowd.profiles[tier].cue_count[1])
   REACTION_CHECK(g->midi_handle>=0&&g->midi_monitor&&g->action==-1-(int32_t)tier);
 }
 e=ssx3_world_audio_group_remove(o->events.event_groups,member,0.0f);if(e)goto done;member=-1;
 {int consumed=0;f->stage="real crowd cue/callback retirement";
  for(unsigned i=0;i<5000;i++){
   int close=ssx3_sound_event_owner_close_groups(&o->events,&consumed);
   if(consumed){e=close;break;}
   if(close!=EBUSY&&close!=EAGAIN){e=close?close:EIO;break;}
   int native=0;if(!ssx3_native_file_pump_actor(o->files,&native)){e=native?native:EIO;break;}
  }
  if(!consumed&&!e)e=ETIMEDOUT;if(e)goto done;groups_open=0;}
 done:
 o->settings.values[4].requested=speech;f->game.replay->state=replay;
 if(!e)e=ssx3_player_reset(p,&f->reset);
 if(!e)e=ssx3_sound_player_contact(o,p,&f->reset);
 if(e)fprintf(stderr,"Queued reaction/Sound error=%d input=%d member=%d groups=%d\n",e,p->physics.input_failure,member,groups_open);
 if(!e)puts("PLAYER_REACTIONS_SOUND_PASS due_future_stale_queued_reactions actual_animation_categories_upper_masks real_crowd_group_pulse_and_stop real_MIDI_reaction_cues_stat_reset Player_position_loans_retirement no_full_frame_or_positive_reaction_speech");
 #undef REACTION_CHECK
 return e;
}
static int player_fixture_launch_replay(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_player *q)
{
 f->stage="launch motion, real Replay snapshot owners and Sound Player selection";
 struct ssx3_player_process *t=&f->game.process->player;
 const struct ssx3_render_world *w=f->reset.render_world;
 struct ssx3_native_replay replay={0};int e=ssx3_native_replay_construct(&replay);if(e)return e;
 /*Explicit selection view of two real loaded Humans. This neither adopts
  * the second Human nor substitutes for the manager's production phases. */
 struct ssx3_player_manager view=*f->game.players;
 view.players[0]=p;view.players[1]=q;view.humans[0]=p;view.humans[1]=q;
 view.human_count=view.player_count=2;
 int32_t selections[2]={p->selection_index,q->selection_index},locals[2]={p->local_human_index,q->local_human_index};
 int32_t ranks[2]={p->course_rank_164,q->course_rank_164};
 uint8_t icons[2]={p->view_icon_class,q->view_icon_class},enabled[2]={p->animation_events_enabled,q->animation_events_enabled};
 p->selection_index=7;q->selection_index=9;p->local_human_index=4;q->local_human_index=6;
 p->view_icon_class=q->view_icon_class=p->animation_events_enabled=q->animation_events_enabled=1;
 p->course_rank_164=3;q->course_rank_164=1;
 #define LAUNCH_CHECK(x) do{if(!(x)){fprintf(stderr,"Launch/Replay line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 struct ssx3_player *selected=NULL;
 e=ssx3_sound_select_player(&view,15,-1,&selected);if(e)goto done;LAUNCH_CHECK(selected==q);
 e=ssx3_sound_select_player(&view,15,6,&selected);if(e)goto done;LAUNCH_CHECK(selected==q);
 e=ssx3_sound_select_player(&view,15,1,&selected);if(e)goto done;LAUNCH_CHECK(selected==p);
 p->animation_events_enabled=0;
 e=ssx3_sound_select_player(&view,15,-2,&selected);if(e)goto done;LAUNCH_CHECK(selected==q);
 for(int32_t state=-1;state<17;state++){
  e=ssx3_sound_select_player(&view,state,6,&selected);if(e)goto done;
  LAUNCH_CHECK(selected==((state!=0&&state<10)?p:q));
 }
 p->animation_events_enabled=1;q->course_rank_164=3;
 e=ssx3_sound_select_player(&view,15,-1,&selected);if(e)goto done;LAUNCH_CHECK(selected==p);
 /*EF890 declines before reading manager/value when its actual gates apply. */
 e=ssx3_native_replay_record_statistics(&replay,NULL,7,NULL);if(e)goto done;
 replay.state=0;
 replay.statistics_gate_60c=1;e=ssx3_native_replay_record_statistics(&replay,NULL,7,NULL);replay.statistics_gate_60c=0;if(e)goto done;
 replay.statistics_gate_60d=1;e=ssx3_native_replay_record_statistics(&replay,NULL,7,NULL);replay.statistics_gate_60d=0;if(e)goto done;
 replay.input_gate_602=1;e=ssx3_native_replay_record_statistics(&replay,NULL,7,NULL);replay.input_gate_602=0;if(e)goto done;
 replay.input_capacity_stop=1;e=ssx3_native_replay_record_statistics(&replay,NULL,7,NULL);replay.input_capacity_stop=0;if(e)goto done;
 e=ssx3_native_replay_record_statistics(&replay,&view,99,&p->metrics->statistics);if(e)goto done;
 LAUNCH_CHECK(ssx3_native_replay_record_statistics(&replay,&view,7,&p->metrics->statistics)==ENODATA);
 e=ssx3_native_replay_reset_statistics(&replay);if(e)goto done;
 LAUNCH_CHECK(ssx3_native_replay_record_statistics(&replay,&view,7,&p->metrics->statistics)==ENODATA);
 e=ssx3_replay_frames_allocate(&replay.frames);if(e)goto done;
 e=ssx3_replay_frames_rebuild_available(&replay.frames);if(e)goto done;
 struct ssx3_replay_frame *frame=ssx3_replay_frame_list_pop(&replay.frames.available);
 ssx3_replay_frame_list_append(&replay.frames.recorded,frame);
 frame->flags=0x80000201u;frame->offsets[2]=19;
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&p->metrics->statistics);if(e)goto done;
 e=ssx3_native_replay_record_statistics(&replay,&view,9,&q->metrics->statistics);if(e)goto done;
 LAUNCH_CHECK(replay.statistics[0].frame==frame&&replay.statistics[1].frame==frame&&frame->flags==0x80030201u&&
  !frame->offsets[0]&&!frame->offsets[1]&&frame->offsets[2]==19&&
  !memcmp(&replay.statistics[0].value,&p->metrics->statistics,sizeof replay.statistics[0].value)&&
  !memcmp(&replay.statistics[1].value,&q->metrics->statistics,sizeof replay.statistics[1].value));
 struct ssx3_game_result changed=p->metrics->statistics;changed.wipeouts^=0x13579bdu;
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 LAUNCH_CHECK(replay.statistics[0].value.wipeouts==p->metrics->statistics.wipeouts&&ssx3_native_replay_reset_statistics(&replay)==EBUSY);
 ssx3_native_replay_release_statistics(&replay);LAUNCH_CHECK(frame->flags==0x80000201u&&!replay.statistics[0].frame&&!replay.statistics[1].frame);
 e=ssx3_native_replay_reset_statistics(&replay);if(e)goto done;
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 LAUNCH_CHECK(replay.statistics[0].value.wipeouts==changed.wipeouts&&frame->flags==0x80010201u);
 /*EF8F0/EF940 consume the actual snapshot/frame loans without a codec or
  * timeline advance. Source weights share the two initialized frame words. */
 replay.statistics_limit=2;
 struct ssx3_game_result finished=changed;finished.total_score+=1000;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(!replay.statistics[0].frame&&frame->offsets[0]==1000&&(frame->flags&0x10000u));
 struct ssx3_replay_frame *next=ssx3_replay_frame_list_pop(&replay.frames.available);
 ssx3_replay_frame_list_append(&replay.frames.recorded,next);
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 finished.total_score+=1000;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 /*The protected first frame is counted, but Source1F excludes it from
  * the least-weight search; the new frame loses its own highlight bit. */
 LAUNCH_CHECK(!replay.statistics[0].frame&&next->offsets[0]==2000&&!(next->flags&0x10000u)&&(frame->flags&0x10000u));
 finished=q->metrics->statistics;
 e=ssx3_native_replay_record_statistics(&replay,&view,9,&finished);if(e)goto done;
 finished.wipeout_cost+=55;
 e=ssx3_native_replay_finish_statistics(&replay,&view,9,&finished,0,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(!replay.statistics[1].frame&&next->offsets[1]==-55&&!(next->flags&0x20000u));
 replay.statistics_limit=5;
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 finished=changed;finished.total_score+=100;finished.source_138=6.0f;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(next->offsets[0]==6000&&(next->flags&0x10000u)&&!replay.statistics[0].frame);
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 finished=changed;finished.wipeout_cost+=99;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(!replay.statistics[0].frame&&next->offsets[0]==0&&!(next->flags&0x10000u));
 view.human_count=1;replay.highlight_active=next;replay.highlight_score=changed.total_score;
 finished=changed;finished.total_score+=2000;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(replay.highlight_active&&replay.statistics_request_60e);
 finished.total_score=changed.total_score;
 e=ssx3_native_replay_finish_statistics(&replay,&view,7,&finished,1,&f->game.process->replay_grab_seconds);if(e)goto done;
 LAUNCH_CHECK(!replay.highlight_active&&replay.statistics_request_60e);view.human_count=2;
 view.human_count=1;replay.highlight_active=next;
 e=ssx3_native_replay_record_statistics(&replay,&view,7,&changed);if(e)goto done;
 LAUNCH_CHECK(replay.statistics[0].frame==next&&(next->flags&0x10000u));
 replay.statistics_gate_60c=1;
 e=ssx3_native_replay_cancel_statistics(&replay,&view,7);if(e)goto done;
 LAUNCH_CHECK(replay.statistics[0].frame==next&&replay.highlight_active);
 replay.statistics_gate_60c=0;
 e=ssx3_native_replay_cancel_statistics(&replay,&view,7);if(e)goto done;
 LAUNCH_CHECK(!replay.statistics[0].frame&&!(next->flags&0x10000u)&&!replay.highlight_active&&replay.statistics_request_60e);
 view.human_count=2;
 puts("PLAYER_REPLAY_RESULT_PASS actual_snapshot_frame_weights positive_and_cost_original_limits protected_frame_selection real_float_criterion one_Human_highlight_request actual_EF990_cancel_gates_frame_loan_highlight release_retirement no_full_timeline_or_init_caller");
 for(unsigned side=0;side<2;side++){
  struct ssx3_player *actor=side?q:p;
  struct ssx3_player saved=*actor;struct ssx3_player_process tuning=*t;
  for(unsigned scenario=0;scenario<6;scenario++){
   struct ssx3_player_launch_motion motion;
   actor->physics.mode=scenario==0?4:0;actor->surface_kind=11;actor->speed_limit_350=2000.0f;
   actor->physics.ground.previous_tick=37;
   float velocity[4]={100,0,10,0},normal[4]={0,0,1,0},previous[4]={0,0,1,0},tangent[4]={1,0,-1,0};
   if(scenario==2){normal[0]=0.8f;normal[2]=0.4f;tangent[2]=0.5f;}
   if(scenario==3){normal[2]=0.4f;tangent[2]=0.0f;velocity[2]=0.0f;}
   if(scenario>=4){previous[0]=3.0f;previous[1]=4.0f;previous[2]=0.0f;}
   memcpy(actor->velocity,velocity,16);memcpy(actor->surface_normal,normal,16);
   memcpy(actor->surface_previous_normal,previous,16);memcpy(actor->surface_tangent,tangent,16);
   memcpy(actor->transform+8,w->unit_axes[2],16);memcpy(actor->motion.position,w->homogeneous_origin,16);
   float charge=scenario==1?-1.0f:1.0f;
   int error=ssx3_player_launch_motion_begin(actor,t,w,charge,&motion);
   if(!error&&memcmp(motion.previous_velocity,velocity,16))error=EIO;
   if(!error&&scenario==0&&!(actor->velocity[2]>10.0f&&!motion.redirected))error=EIO;
   if(!error&&scenario==1&&actor->physics.ground.previous_tick!=UINT32_MAX)error=EIO;
   if(!error&&scenario==2&&!(motion.redirected&&isfinite(actor->velocity[0])))error=EIO;
   if(!error&&scenario==3&&!(motion.redirected&&isnan(actor->velocity[0])))error=EIO;
   if(!error)error=ssx3_player_launch_motion_finish(actor,t,w,&view,scenario==5?0x20u:0,&motion);
   if(!error&&scenario>=4&&!(actor->motion.position[0]>2.39f&&actor->motion.position[0]<2.41f&&
     actor->motion.position[1]>3.19f&&actor->motion.position[1]<3.21f&&fabsf(actor->velocity[0]*3.0f+actor->velocity[1]*4.0f)<0.001f))error=EIO;
   if(!error&&actor->reset.flag_608!=(charge>0.0f))error=EIO;
   *actor=saved;*t=tuning;
   if(error){e=error;fprintf(stderr,"Launch motion side=%u scenario=%u error=%d\n",side,scenario,e);goto done;}
  }
 }
 done:
 p->selection_index=selections[0];q->selection_index=selections[1];p->local_human_index=locals[0];q->local_human_index=locals[1];
 p->course_rank_164=ranks[0];q->course_rank_164=ranks[1];p->view_icon_class=icons[0];q->view_icon_class=icons[1];
 p->animation_events_enabled=enabled[0];q->animation_events_enabled=enabled[1];
 {int close=ssx3_native_replay_close(&replay);if(close&&!e)e=close;}
 #undef LAUNCH_CHECK
 if(!e)puts("PLAYER_LAUNCH_REPLAY_PASS two_loaded_Humans actual_impulse_projected_branch_wall_outputs native_Sound_identity_rank_Replay_selection real_frame_snapshot_capture_once_gates_release_reset_reuse_close no_full_2CD00_37B30_scoring_Sound_or_frame_acceptance");
 return e;
}
static int player_fixture_wipeout_impact(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_player *q)
{
 f->stage="bailout Human virtual, real wipeout HUD/score and spray impact backing";
 struct ssx3_rider_metrics *m=p->metrics;
 struct ssx3_game_result statistics=m->statistics;struct ssx3_rider_trick_state trick=m->trick;
 uint32_t count=m->chain_count,bonus=m->chain_bonus;float deadline=m->chain_deadline;
 float reserve=p->effect_scalar_364,intensity=p->effect_intensity_35c;uint32_t type=p->effect_value_370;
 struct ssx3_player_human *human=f->game.players->owned_humans[0];
 float measured=human->maximum_measurement;int e=0,accepted;
 #define WIPE_CHECK(x) do {if(!(x)){fprintf(stderr,"Wipeout/impact line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 ssx3_rider_metrics_clear_hud(m);ssx3_rider_metrics_clear_trick(m);
 ssx3_rider_metrics_begin_ground(m,1);ssx3_rider_metrics_ground_turn(m,1);
 m->chain_bonus=13;m->trick.chain_score=0.25f;m->trick.bonus_score=7;
 m->statistics.wipeouts=UINT32_MAX;m->statistics.wipeout_cost=UINT32_MAX-499;
 p->effect_value_370=1;p->effect_scalar_364=1.0f;p->effect_intensity_35c=3.0f;
 float penalty=123.0f;e=ssx3_player_apply_wipeout_score(p,60.0f,0,&penalty);if(e)goto done;
 WIPE_CHECK(penalty==-0.25f&&p->effect_scalar_364==0.75f&&p->effect_intensity_35c==0.0f&&human->maximum_measurement>=300.0f&&
  m->statistics.wipeouts==0&&m->statistics.wipeout_cost==0&&m->hud[35].kind==37&&m->hud[35].value==500&&
  m->hud[36].kind==39&&m->hud[36].value==13&&m->hud[37].kind==40&&m->hud[37].value==2507&&
  m->trick.score==0.0f&&!m->chain_bonus&&m->chain_deadline==-1.0f);
 ssx3_rider_metrics_clear_hud(m);uint32_t secondary=m->statistics.wipeout_secondary;
 e=ssx3_player_apply_wipeout_score(p,1.0f,257,&penalty);if(e)goto done;
 WIPE_CHECK(penalty==0.0f&&!signbit(penalty)&&p->effect_scalar_364==0.75f&&m->statistics.wipeout_secondary==secondary+1&&m->hud[35].kind==45);
 e=ssx3_player_apply_wipeout_score(p,NAN,0,&penalty);if(e)goto done;WIPE_CHECK(isnan(human->maximum_measurement));
 e=ssx3_player_apply_wipeout_score(p,2.0f,256,&penalty);if(e)goto done;WIPE_CHECK(human->maximum_measurement==10.0f&&m->statistics.wipeout_secondary==secondary+1);
 /*A real full dynamic-HUD owner refuses before score clear/application.
  * The same native operation cannot increment statistics again on retry. */
 struct ssx3_rider_metrics *n=q->metrics;
 for(unsigned i=35;i<n->hud_count;i++){n->hud[i].kind=45;n->hud[i].duration=1.0f;n->hud[i].elapsed=2.0f;}
 secondary=n->statistics.wipeout_secondary;penalty=123.0f;
 e=ssx3_player_apply_wipeout_score(q,3.0f,1,&penalty);
 WIPE_CHECK(e==ERANGE&&n->statistics.wipeout_secondary==secondary+1&&penalty==123.0f);
 e=ssx3_player_apply_wipeout_score(q,5.0f,1,&penalty);
 WIPE_CHECK(e==ERANGE&&n->statistics.wipeout_secondary==secondary+1&&((struct ssx3_player_human *)q)->maximum_measurement==15.0f);e=0;
 ssx3_rider_metrics_clear_hud(n);
 struct ssx3_player_spray *s=&p->physics.effects.spray;
 uint8_t owner=p->effect_owner_active,a87=p->effect_flag_a87,aac=p->effect_flag_aac,aad=p->effect_flag_aad,h=s->human;
 float point[4]={0,0,0,0},normal[4]={0,0,1,0};
 s->maximum=0.0f;memset(s->impact_point,0,sizeof s->impact_point);
 p->effect_owner_active=0;s->human=1;point[3]=100.0f;
 e=ssx3_player_spray_impact(s,p,point,normal,-3.0f,7,0,&accepted);if(e)goto impact_done;WIPE_CHECK(!accepted);
 point[3]=nextafterf(100.0f,INFINITY);
 e=ssx3_player_spray_impact(s,p,point,normal,-3.0f,7,0,&accepted);if(e)goto impact_done;
 WIPE_CHECK(accepted&&s->maximum==6.0f&&s->impact_material==7&&!s->impact_flag&&s->impact_point[3]==point[3]);
 /*Stronger but nearby needs all four live Player flags. */
 p->effect_owner_active=1;p->effect_flag_a87=0;p->effect_flag_aac=p->effect_flag_aad=1;
 e=ssx3_player_spray_impact(s,p,point,normal,7.0f,8,1,&accepted);if(e)goto impact_done;
 WIPE_CHECK(accepted&&s->maximum==7.0f&&s->impact_flag==1&&s->impact_material==8);
 p->effect_flag_a87=1;e=ssx3_player_spray_impact(s,p,point,normal,8.0f,9,1,&accepted);if(e)goto impact_done;WIPE_CHECK(!accepted&&s->maximum==7.0f);
 point[0]=NAN;e=ssx3_player_spray_impact(s,p,point,normal,8.0f,9,1,&accepted);if(e)goto impact_done;WIPE_CHECK(!accepted);
 p->effect_flag_a87=0;e=ssx3_player_spray_impact(s,p,point,normal,8.0f,9,1,&accepted);if(e)goto impact_done;WIPE_CHECK(accepted&&isnan(s->impact_point[0]));
 e=ssx3_player_spray_impact(s,p,point,normal,NAN,9,1,&accepted);if(e)goto impact_done;WIPE_CHECK(!accepted&&s->maximum==8.0f);
 struct ssx3_player_spray *other=&q->physics.effects.spray;uint8_t other_human=other->human;
 other->human=0;other->maximum=0.0f;memset(other->impact_point,0,sizeof other->impact_point);
 point[0]=180.0f;point[3]=0.0f;
 e=ssx3_player_spray_impact(other,q,point,normal,1.0f,3,123,&accepted);other->human=other_human;if(e)goto impact_done;WIPE_CHECK(!accepted);
 other->human=0;point[0]=nextafterf(180.0f,INFINITY);
 e=ssx3_player_spray_impact(other,q,point,normal,1.0f,3,123,&accepted);other->human=other_human;if(e)goto impact_done;
 WIPE_CHECK(accepted&&other->maximum==1.0f&&other->impact_flag==123);
 impact_done:
 p->effect_owner_active=owner;p->effect_flag_a87=a87;p->effect_flag_aac=aac;p->effect_flag_aad=aad;s->human=h;
 if(!e)e=ssx3_player_spray_reset(s,&f->reset.render_world->player_effects_tuning.spray,f->reset.renderer,p);
 done:
 m->statistics=statistics;m->trick=trick;m->chain_count=count;m->chain_bonus=bonus;m->chain_deadline=deadline;
 p->effect_scalar_364=reserve;p->effect_intensity_35c=intensity;p->effect_value_370=type;human->maximum_measurement=measured;
 #undef WIPE_CHECK
 if(!e)puts("PLAYER_WIPEOUT_IMPACT_PASS typed_Human_virtual40 actual_34D00_HUD_statistics_wrap_clear zero_and_negative_2F040_contributions retained_full_HUD_failure 1431B0_owned_spray_four_lane_threshold_flags_NaN reset_reuse no_complete_bailout_or_particle_emission");
 return e;
}
static int player_fixture_score_gain(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_player *q)
{
 f->stage="score contribution, retained stat/Sound owners and pending reaction";
 struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_character_process *c=f->inputs.characters;
 struct ssx3_game_services_data *d=f->inputs.service_data;
 unsigned slot=c->active_selections[p->selection_index];
 float multiplier=t->score_gain_multiplier;uint32_t flags=d->current_selections[slot].flags;
 int32_t replay=f->game.replay->state,other_human=q->local_human_index;
 uint32_t tick=f->game.players->tick;int32_t state_ticks=f->game.players->state_ticks;
 uint16_t pitch[2];memcpy(pitch,f->sound->player_metric_pitch,sizeof pitch);
 int e=0;
 #define GAIN_CHECK(x) do {if(!(x)){fprintf(stderr,"Score gain line=%d reserve=%a mode=%d intensity=%a pending=%u\n",__LINE__,p->effect_scalar_364,p->effect_mode_360,p->effect_intensity_35c,p->reset.value_3b8);e=EIO;goto done;}}while(0)
 #define GAIN(value,mask) do {e=ssx3_player_apply_score_gain(p,value,mask);if(e){fprintf(stderr,"Score gain call line=%d error=%d\n",__LINE__,e);goto done;}}while(0)
 /*Explicit numeric contribution inputs; the enclosing trick finalizer is
  * still open. No PlayerManager clock or completed reaction is supplied. */
 t->score_gain_multiplier=1.0f;p->effect_value_370=3;p->effect_scalar_364=0.25f;
 f->sound->player_metric_pitch[0]=7;GAIN(NAN,1);
 GAIN_CHECK(p->effect_scalar_364==0.25f&&f->sound->player_metric_pitch[0]==7);
 p->effect_value_370=1;GAIN(-0.0f,1);
 GAIN_CHECK(p->effect_scalar_364==0.25f&&f->sound->player_metric_pitch[0]==7);
 GAIN(0.125f,0);GAIN_CHECK(p->effect_scalar_364==0.25f&&f->sound->player_metric_pitch[0]==7);
 /*113D70 has no Replay decline, unlike the boost-loop methods. */
 f->game.replay->state=1;p->effect_mode_360=0;p->effect_intensity_35c=0.0f;
 e=ssx3_player_queue_reaction(p,f->game.players,0,0);if(e)goto done;
 GAIN(0.125f,1);GAIN_CHECK(p->effect_scalar_364==0.375f&&f->sound->player_metric_pitch[0]==0x1000&&
  f->sound->player_metric_pitch[1]==pitch[1]&&!p->reset.value_3b8&&p->reset.value_3b4==-1);
 GAIN(0.75f,1);GAIN_CHECK(p->effect_scalar_364==1.0f&&p->effect_mode_360==1&&p->effect_intensity_35c==20.0f&&
  p->reset.value_3b8==5&&(uint32_t)p->reset.value_3b4==tick);
 /*The real produced reserve is consumed by2CBC0, including actual Sound
  * begin/end. Its shared owner must retire before the surrounding checks. */
 f->game.replay->state=15;
 e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 GAIN_CHECK(p->camera_scalar_368==1.0f&&f->sound->player_special.count==1);
 float after_boost=p->effect_scalar_364;
 e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
 GAIN_CHECK(!p->camera_scalar_368&&!f->sound->player_special.count);
 GAIN(-0.25f,0);GAIN_CHECK(p->effect_scalar_364==ssx3_native_original_sub_f32(after_boost,0.25f)&&!p->effect_intensity_35c&&p->reset.value_3b8==5);
 p->effect_mode_360=10;p->effect_intensity_35c=88.0f;
 GAIN(-20.0f,0);GAIN_CHECK(p->effect_scalar_364==0.0f&&p->effect_intensity_35c==88.0f);
 GAIN(NAN,0);GAIN_CHECK(isnan(p->effect_scalar_364)&&p->effect_intensity_35c==88.0f);
 /*Shared mutable multiplier, independent current-snapshot bit4 and
  * post-stat masking. The saved character/profile is left intact. */
 p->effect_scalar_364=0.0f;t->score_gain_multiplier=3.0f;d->current_selections[slot].flags|=4u;
 GAIN(0.25f,1);GAIN_CHECK(p->effect_scalar_364==0.5f);
 /*2EDC0 wraps the native tick difference and never advances the clock. */
 e=ssx3_player_queue_reaction(p,f->game.players,6,0.5f);if(e)goto done;
 GAIN_CHECK(p->reset.value_3b8==6&&(uint32_t)p->reset.value_3b4==tick+30u&&f->game.players->tick==tick&&f->game.players->state_ticks==state_ticks);
 e=ssx3_player_queue_reaction(p,f->game.players,0,NAN);if(e)goto done;
 GAIN_CHECK(!p->reset.value_3b8&&p->reset.value_3b4==-1);
 /*Explicit native-bound failure on the other actually loaded Human;
  * no fake Sound stop, loan decrement or replayed contribution. */
 q->local_human_index=2;q->effect_value_370=1;q->effect_scalar_364=0.25f;
 int32_t cursor=f->game.players->owned_humans[0]->replay_input->cursor;
 if(ssx3_player_apply_score_gain(q,-0.125f,0)!=ERANGE||q->effect_scalar_364!=0.25f){e=EIO;goto done;}
 q->local_human_index=other_human;
 if(ssx3_player_apply_score_gain(q,-0.125f,0)!=ERANGE||q->effect_scalar_364!=0.25f||
    f->game.players->owned_humans[0]->replay_input->cursor!=cursor){e=EIO;goto done;}
 e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_reset(q,&f->reset);
 done:
 q->local_human_index=other_human;t->score_gain_multiplier=multiplier;d->current_selections[slot].flags=flags;
 f->game.replay->state=replay;memcpy(f->sound->player_metric_pitch,pitch,sizeof pitch);
 #undef GAIN
 #undef GAIN_CHECK
 if(!e)puts("PLAYER_SCORE_GAIN_PASS actual_2F040_stat_mask_boost_publication_113D70_Sound_pitch_real_boost_consumer queued_manager_tick_reaction_no_completion Replay_and_NaN_rules retained_failure_reset_retirement_not_full_trick_finalizer");
 return e;
}
static int player_fixture_boost_control(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_player *q)
{
 f->stage="two loaded Humans boost reserve, actual shared Sound and input stop";
 struct ssx3_native_replay *r=f->game.replay;int32_t replay_state=r->state,manager_state=f->game.players->state;
 struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_sound_player_special *sound=&f->sound->player_special;
 int e=0;struct ssx3_sound_bank_monitor *monitor=NULL;int32_t depth=f->sound->inherited.context.depth;
 if(sound->count||sound->launch_active||sound->pending_stop)return EBUSY;
 /*The surrounding fixture loaded only WORLD/CROWD. Use the actual banks.inf
  * MAIN producer, never install a test instrument or substitute its handle. */
 int loaded=0;e=ssx3_native_sound_context_world_main(f->sound,&loaded);if(e)return e;
 if(!loaded)return ENODATA;
 r->state=15;ssx3_player_manager_set_state(f->game.players,2);
 /* Explicit reserve/control inputs to2CBC0, not produced gameplay scoring. */
 p->effect_scalar_364=1.0f;q->effect_scalar_364=0.5f;
 e=ssx3_player_control_boost(p,t,1,1);if(e)goto done;
 if(p->camera_scalar_368!=1||sound->count!=1||sound->handle<0||
    !(p->physics.effects.special.flags&0x10)||!(p->effect_scalar_364<1.0f)){e=EIO;goto done;}
 int32_t handle=sound->handle;
 e=ssx3_sound_inherited_find_monitor(&f->sound->inherited,1,handle,&monitor);if(e)goto done;
 if(!monitor||monitor->instrument!=122){e=ENODATA;goto done;}
  e=ssx3_player_control_boost(q,t,1,0);if(e)goto done;
  if(q->camera_scalar_368!=0.625f||sound->count!=2||sound->handle!=handle){e=EIO;goto done;}
  e=player_fixture_speed_limit(f,p,q);if(e)goto done;
 float reserve=p->effect_scalar_364;
 e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(sound->count!=2||!(p->effect_scalar_364<reserve)){e=EIO;goto done;}
 /*399D0's real stop is now reached through BOTH concrete Human virtuals.
  * State15 leaves live input unchanged; it is not Replay timeline execution. */
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 if(p->camera_scalar_368!=0||sound->count!=1||q->camera_scalar_368!=0.625f){e=EIO;goto done;}
 e=ssx3_player_update_input(q,&f->reset,t);if(e)goto done;
 e=ssx3_sound_inherited_find_monitor(&f->sound->inherited,1,handle,&monitor);if(e)goto done;
 if(q->camera_scalar_368!=0||sound->count||monitor){e=EIO;goto done;}
 const float levels[4]={0x1.555556p-2f,0x1.555558p-2f,0x1.555556p-1f,0x1.555558p-1f};
 const float outputs[4]={0.25f,0.625f,0.625f,1.0f};
 for(unsigned i=0;i<4;i++){
  p->effect_scalar_364=levels[i];e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
  if(p->camera_scalar_368!=outputs[i]||sound->count!=1){e=EIO;goto done;}
  e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
 }
 /*The original drain may cross below zero; the next press plays108 before
  * ending the shared122 monitor. Do not clamp reserve or fabricate silence. */
 p->effect_scalar_364=0.00001f;e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(!(p->effect_scalar_364<0)||sound->count!=1){e=EIO;goto done;}
 e=ssx3_player_control_boost(p,t,1,1);if(e)goto done;
 if(p->camera_scalar_368!=0||sound->count){e=EIO;goto done;}
 int empty_monitor=0;
 for(unsigned i=0;i<64;i++)if(f->sound->inherited.monitors[i].mode==1&&
    f->sound->inherited.monitors[i].instrument==108)empty_monitor=1;
 if(!empty_monitor){e=ENODATA;goto done;}
 /*All three original drain gates retain reserve and level. */
 p->effect_scalar_364=0.5f;e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 reserve=p->effect_scalar_364;
 p->effect_intensity_354=1.0f;e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(p->effect_scalar_364!=reserve){e=EIO;goto done;}
 p->effect_intensity_354=0;p->effect_value_370=0;e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(p->effect_scalar_364!=reserve){e=EIO;goto done;}
 p->effect_value_370=1;p->effect_mode_360=10;e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(p->effect_scalar_364!=reserve){e=EIO;goto done;}
 p->effect_mode_360=0;e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
 /*The actual Replay Sound gate declines, retaining no shared reference. */
 r->state=1;p->effect_scalar_364=1.0f;
 e=ssx3_player_control_boost(p,t,1,1);if(e)goto done;
 if(sound->count||p->camera_scalar_368!=1){e=EIO;goto done;}
 e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
 if(sound->count||p->camera_scalar_368!=0||f->sound->inherited.context.depth!=depth){e=EIO;goto done;}
 r->state=15;
 /*Genuine native stack-capacity failure after scalar publication. The real
  * shared owner retains its failed launch until explicit reset consumes it. */
 struct ssx3_sound_context *context=&f->sound->inherited.context;
 while(context->depth<3){e=ssx3_sound_context_push(context);if(e)goto done;}
 q->effect_scalar_364=1.0f;
 e=ssx3_player_control_boost(q,t,1,1);
 if(e!=EINVAL||q->camera_scalar_368!=1||sound->count||!sound->launch_active||context->depth!=3){e=EIO;goto done;}
 if(ssx3_sound_player_special_begin(f->sound,sound,q,1)!=EBUSY){e=EIO;goto done;}
 int consumed=0;e=ssx3_sound_player_special_reset_attempt(f->sound,sound,&consumed);
 if(e!=EINVAL||!consumed||sound->launch_active||sound->pending_stop||sound->count){e=EIO;goto done;}
 while(context->depth>depth){e=ssx3_sound_context_pop(context);if(e)goto done;}
 e=ssx3_player_control_boost(q,t,0,0);if(e)goto done;
 e=ssx3_player_control_boost(q,t,1,0);if(e)goto done;
 if(sound->count!=1){e=EIO;goto done;}
 e=ssx3_player_control_boost(q,t,0,0);if(e)goto done;
 /*Actual channel smoothing feeds the loaded Player's full pose consumer. */
 p->velocity[0]=400;p->velocity[1]=p->velocity[2]=p->velocity[3]=0;
 ssx3_player_control_steer_channel(p,t,-0.75f);ssx3_player_control_channel_29c(p,t,0.5f);
 ssx3_player_channels_update(p->channels);
 if(!(p->channels[SSX3_PLAYER_BEND_260].current<0)||!(p->channels[SSX3_PLAYER_CHANNEL_5].current>0)){e=EIO;goto done;}
 e=ssx3_player_compose_pose(p,p->load_prefix.animation.animation->scene,f->reset.render_world);if(e)goto done;
 e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_reset(q,&f->reset);
 done:
 r->state=replay_state;ssx3_player_manager_set_state(f->game.players,manager_state);
 if(e)fprintf(stderr,"Player boost/control: error=%d shared_count=%d handle=%d scalar=%g depth=%d/%d\n",e,sound->count,sound->handle,p->camera_scalar_368,f->sound->inherited.context.depth,depth);
 else puts("PLAYER_BOOST_CONTROL_PASS two_loaded_Humans actual_WORLD_MAIN_shared_bank0_loop122 secondary74 empty108 original_reserve_thresholds_and_drain_gates live_input_stop real_monitor_retirement Replay_Sound_decline genuine_stack_capacity_failure_retained_cleanup_reuse channel_smoothing_loaded_pose reset_reuse no_ground_packet_or_effect_frame_acceptance");
 return e;
}
/*Numeric component inputs to13FC70, NOT positive World-contact qualification.
 * The surrounding loaded Human has actually unlocked the source state machine. */
static int player_fixture_special_vectors(struct ssx3_player *p)
{
 float target=p->effect_scalar_378,steer=p->effect_scalar_37c,gain=p->effect_scalar_380;
 int e=0;float vector[4];
 #define SPECIAL_VECTOR_CHECK(condition) do {e=ssx3_player_update_special_effect(p);if(!e&&!(condition))e=EIO;if(e){fprintf(stderr,"Special vector line=%d error=%d velocity=%g,%g,%g,%g\n",__LINE__,e,p->velocity[0],p->velocity[1],p->velocity[2],p->velocity[3]);goto done;}} while(0)
 memset(p->surface_tangent,0,sizeof p->surface_tangent);p->surface_tangent[1]=1.0f;
 memset(p->velocity,0,sizeof p->velocity);p->velocity[3]=100.0f;
 SPECIAL_VECTOR_CHECK(p->velocity[0]==0&&fabsf(p->velocity[1]-28.53f)<0.001f&&
  p->velocity[2]==0&&fabsf(p->velocity[3]-129.97f)<0.001f);
 memset(p->velocity,0,sizeof p->velocity);
 SPECIAL_VECTOR_CHECK(p->velocity[0]==0&&p->velocity[1]==0&&p->velocity[2]==0&&p->velocity[3]==0);
 p->velocity[0]=-100.0f;p->effect_scalar_37c=0.0f;
 SPECIAL_VECTOR_CHECK(fabsf(p->velocity[0]+158.5f)<0.001f&&p->velocity[1]==0);
 p->velocity[0]=5000.0f;memcpy(vector,p->velocity,sizeof vector);
 SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 p->velocity[0]=4000.0f;memcpy(vector,p->velocity,sizeof vector);
 SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 p->velocity[0]=100.0f;p->effect_scalar_378=NAN;memcpy(vector,p->velocity,sizeof vector);
 SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 p->effect_scalar_378=target;p->effect_scalar_37c=steer;
 p->velocity[0]=NAN;memcpy(vector,p->velocity,sizeof vector);
 SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 p->velocity[0]=100.0f;p->surface_tangent[1]=NAN;
 SPECIAL_VECTOR_CHECK(fabsf(p->velocity[0]-158.5f)<0.001f&&p->velocity[1]==0);
 p->velocity[0]=100.0f;p->surface_tangent[1]=0.001f;
 SPECIAL_VECTOR_CHECK(fabsf(p->velocity[0]-158.5f)<0.001f&&p->velocity[1]==0);
 p->effect_scalar_378=0.0f;p->surface_tangent[1]=1.0f;p->velocity[0]=0.0001f;
 memcpy(vector,p->velocity,sizeof vector);
 SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 p->effect_scalar_378=target;p->velocity[0]=100.0f;p->surface_tangent[1]=INFINITY;
 SPECIAL_VECTOR_CHECK(p->velocity[0]==0&&p->velocity[1]==0&&p->velocity[2]==0&&p->velocity[3]==1);
 /*No introduced clamp on either authored blend coefficient, and the final
  * unordered check must not erase a genuine finite negative velocity. */
 p->effect_scalar_378=0;p->effect_scalar_37c=1.5f;p->velocity[0]=100;p->velocity[3]=0;
 p->surface_tangent[0]=-1;p->surface_tangent[1]=0;
 SPECIAL_VECTOR_CHECK(fabsf(p->velocity[0]+200.0f)<0.001f&&p->velocity[1]==0);
 p->effect_scalar_378=target;p->effect_scalar_37c=0;p->effect_scalar_380=2;p->velocity[0]=100;
 SPECIAL_VECTOR_CHECK(fabsf(p->velocity[0]-7900.0f)<0.002f);
 const float gates[3]={NAN,-0.0f,-1.0f};
 for(unsigned i=0;i<3;i++){
  p->camera_scalar_368=gates[i];p->velocity[0]=100;memcpy(vector,p->velocity,sizeof vector);
  SPECIAL_VECTOR_CHECK(!memcmp(vector,p->velocity,sizeof vector));
 }
 done:
 #undef SPECIAL_VECTOR_CHECK
 p->camera_scalar_368=1;p->effect_scalar_378=target;p->effect_scalar_37c=steer;p->effect_scalar_380=gain;
 return e;
}
static int player_fixture_special_edge(struct ssx3_player *p,unsigned mask)
{
 for(int i=0;i<3;i++)if(mask&(1u<<(unsigned)i))ssx3_player_special_event(&p->physics.effects.special,i);
 int e=ssx3_player_update_special_effect(p);return e?e:ssx3_player_update_special_effect(p);
}
static int player_fixture_special_effect(struct player_speech_fixture *f,struct ssx3_player_human *human,struct ssx3_player_human *other)
{
 f->stage="loaded Humans special input consumer, shared cooldown and actual velocity";
 struct ssx3_player *p=&human->player,*q=&other->player;
 struct ssx3_player_special_mode *s=&p->physics.effects.special,*sq=&q->physics.effects.special;
 struct ssx3_render_world *world=f->game.world->render;
 struct ssx3_player_special_process *shared=&world->player_effects_tuning.special,saved=*shared;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_player_process *t=&f->game.process->player;
 uint8_t replay=mode->replay_active;int e=0;
 int32_t replay_state=f->game.replay->state;
 int32_t cursor=human->replay_input->cursor,remaining=human->replay_input->remaining;
 float tangent[4];memcpy(tangent,p->surface_tangent,sizeof tangent);
 if(s->state||s->index||s->taps||s->flags!=0x10||shared->cooldown||mode->replay_active)return EIO;
 /*Explicit Sound/input-switch selector, not execution of Replay entry. The
  * surrounding start-input check left1 selected; that genuinely declines Sound. */
 f->game.replay->state=15;
 /*Consume the REAL2CBC0 press left by the preceding control test;264E0's
  * effect reset intentionally did not discard this pending special input. */
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 if(s->taps!=1||s->flags!=1||p->effect_mode_360){e=EIO;goto done;}
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 static const uint8_t taps[9]={5,1,0,4,1,0,3,1,0};
 for(unsigned i=0;i<9;i++){
  for(unsigned j=i?0:1;j<taps[i];j++){
   e=ssx3_player_control_boost(p,t,1,1);if(e)goto done;
   e=ssx3_player_update_special_effect(p);if(e)goto done;
   e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
   e=ssx3_player_update_special_effect(p);if(e)goto done;
  }
  /*Commit/reset edges are explicit component inputs; their missing trick/
   * animation producers are NOT claimed as gameplay execution. */
  e=player_fixture_special_edge(p,2);if(e)goto done;
 }
 if(s->state!=1||s->index||s->taps||p->effect_mode_360!=11||p->effect_flag_374||
    p->effect_scalar_364!=1||p->effect_intensity_354!=60||p->air_stream_intensity!=60||
    p->effect_intensity_35c!=60||p->effect_value_370){e=EIO;goto done;}
 /*The actual enclosing264E0 reset calls empty13FA50, not13FA60. */
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 if(s->state!=1||p->effect_mode_360){e=EIO;goto done;}
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 if(p->effect_mode_360!=11||p->effect_scalar_364!=1){e=EIO;goto done;}
 e=ssx3_player_control_boost(p,t,1,0);if(e)goto done;
 if(p->camera_scalar_368!=1||p->effect_scalar_364!=1||f->sound->player_special.count!=1){e=EIO;goto done;}
 f->stage="special effect four-lane velocity, thresholds and nonfinite behavior";
 e=player_fixture_special_vectors(p);if(e)goto done;
 f->stage="special effect independent Human state, shared cooldown and Replay clear";
 /*Both actors share ONLY the process cooldown/table, not unlocked state. */
 e=ssx3_player_update_special_effect(q);if(e)goto done;
 if(sq->state||sq->taps!=1||q->effect_mode_360||q->effect_flag_374!=1){e=EIO;goto done;}
 e=player_fixture_special_edge(p,4);if(e)goto done;
 if(s->state!=1||p->effect_flag_374!=1){e=EIO;goto done;}
 e=player_fixture_special_edge(p,4);if(e)goto done;
 if(p->effect_flag_374){e=EIO;goto done;}
 ssx3_player_special_event(s,1);ssx3_player_special_event(s,2);
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 if(shared->cooldown!=8||s->state!=1||p->effect_mode_360!=11){e=EIO;goto done;}
 e=ssx3_player_update_special_effect(q);if(e)goto done;
 if(shared->cooldown!=7||sq->state||sq->taps||sq->flags){e=EIO;goto done;}
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 if(shared->cooldown!=6||s->state||p->effect_mode_360||p->effect_scalar_364||
    p->effect_intensity_354||p->air_stream_intensity||p->effect_intensity_35c||p->effect_value_370!=1){e=EIO;goto done;}
 e=ssx3_player_control_boost(p,t,0,0);if(e)goto done;
 for(int n=5;n>=1;n--){
  e=ssx3_player_update_special_effect(n&1?q:p);if(e)goto done;
  if(shared->cooldown!=n){e=EIO;goto done;}
 }
 e=ssx3_player_update_special_effect(p);if(e)goto done;
 if(shared->cooldown!=1){e=EIO;goto done;}
 /*Mutating the actual process table is a tuning input, not a shortcut return.
  * Nine real commits still run, and Replay clears state only AFTER consumption. */
 memset(shared->sequence,0,sizeof shared->sequence);
 for(unsigned i=0;i<9;i++){e=player_fixture_special_edge(q,2);if(e)goto done;}
 if(sq->state!=1||q->effect_mode_360!=11){e=EIO;goto done;}
 mode->replay_active=1;e=player_fixture_special_edge(q,4);if(e)goto done;
 if(sq->state||sq->flags!=2||q->effect_mode_360||q->effect_scalar_364||q->effect_value_370!=1){e=EIO;goto done;}
 mode->replay_active=replay;
 /*A native table-bound failure retains the consumed prefix and the bound
  * caller latches it. Repairing backing must NOT replay those input effects. */
 ssx3_player_special_reset(sq);sq->index=-1;ssx3_player_special_event(sq,1);
 if(ssx3_player_update_special_effect(q)!=ERANGE||sq->flags!=1||sq->index!=-1){e=EIO;goto done;}
 sq->index=0;ssx3_player_special_event(sq,0);
 if(ssx3_player_update_special_effect(q)!=ERANGE||sq->flags!=0x11||sq->taps){e=EIO;goto done;}
 if(human->replay_input->cursor!=cursor||human->replay_input->remaining!=remaining){e=EIO;goto done;}
 e=ssx3_player_reset(p,&f->reset);
 done:
 mode->replay_active=replay;f->game.replay->state=replay_state;*shared=saved;memcpy(p->surface_tangent,tangent,sizeof tangent);
 if(e)fprintf(stderr,"Player special: stage=%s error=%d state=%d index=%d taps=%u flags=%x cooldown=%d mode=%d\n",f->stage,e,s->state,s->index,s->taps,s->flags,shared->cooldown,p->effect_mode_360);
 else puts("PLAYER_SPECIAL_EFFECT_PASS actual_boost_press_consumer authored_sequence debounce wrap reset_persistence two_loaded_Humans shared_per_call_cooldown Replay_state_only_clear mutable_table four_lane_velocity original_unclamped_blends thresholds_NaNs finite_negative_and_fallback latched_native_bound_failure retirement_reuse_not_full_effect_frame_or_ground_contact");
 return e;
}
static int player_fixture_ground_lean(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="ground lean signed packet branch, Rider sampling and Physics1-submode exit";
 const struct ssx3_player_reset_services *s=&f->reset;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_player_channel *lean=&p->channels[SSX3_PLAYER_CHANNEL_10];
 struct ssx3_player_channel *wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
 struct ssx3_player_process *t=&f->game.process->player;
 uint32_t initial_selection=a->current[2];
 struct ssx3_replay_input_record packet={0xabc,0x1fu<<6};
 float saved_velocity[4],saved_tangent[4],exit_rate=t->lean_exit_rate;
 memcpy(saved_velocity,p->velocity,sizeof saved_velocity);memcpy(saved_tangent,p->surface_tangent,sizeof saved_tangent);
 int taken=0,e=0;
 #define LEAN_CHECK(condition) do {if(!(condition)){fprintf(stderr,"Ground lean check line=%d selection=%u taken=%d\n",__LINE__,a->current[2],taken);e=EIO;goto done;}} while(0)
 #define LEAN_CALL() do {e=ssx3_player_ground_lean(p,s,&packet,&taken);if(e)goto done;} while(0)
 #define RIDER_SAMPLE(elapsed) do {e=ssx3_player_animation_update(a,s->animations,s->catalog,s->random, \
  p->load_prefix.character_mask,p->animation_filter,elapsed,s->render_world->identity_transform,p); \
  if(e){fprintf(stderr,"Ground lean Rider update line=%d error=%d\n",__LINE__,e); \
   for(unsigned list=0;list<6;list++)for(const struct ssx3_menu_animation_node *live=a->lists[list].head;live;live=live->next) \
    fprintf(stderr,"  list=%u selection=%u mode=%u time=%g fade=%g remap=%u\n",list,live->identifier,live->channel[0].mode, \
     live->channel[0].time,live->transition_remaining,live->transform_enabled);goto done;}} while(0)
 /*Explicit numeric inputs; these do not qualify World contact production.
  * X/Y/Z sum to zero. W alone makes the projection negative. */
 memset(p->surface_tangent,0,sizeof p->surface_tangent);p->surface_tangent[3]=1.0f;
 memset(p->velocity,0,sizeof p->velocity);p->velocity[3]=-1.0f;
 struct ssx3_game_random rng=*s->random;
 LEAN_CALL();LEAN_CHECK(!taken&&p->physics.submode==0&&a->current[2]==initial_selection&&!memcmp(&rng,s->random,sizeof rng));
 p->velocity[3]=1.0f;p->reset.value_390=4;
 LEAN_CALL();LEAN_CHECK(!taken&&p->physics.submode==0);
 p->reset.value_390=3;
 LEAN_CALL();LEAN_CHECK(!taken&&p->physics.submode==0);
 p->reset.value_390=0;packet.second=(31u<<12)|63u;
 LEAN_CALL();LEAN_CHECK(!taken&&p->physics.submode==0);
 packet.second=31u<<6;
 p->physics.ground_lean.phase=3;p->physics.ground_lean.first=1.0f;
 p->physics.ground_lean.second=2.0f;p->physics.ground_lean.third=3.0f;
 p->physics.ground_lean.flag=1;p->reset.physics_3c0=1.0f;
 LEAN_CALL();LEAN_CHECK(taken&&p->physics.mode==0&&p->physics.submode==1&&p->animation_state_398==1&&
  !p->physics.ground_lean.phase&&!p->physics.ground_lean.flag&&!p->physics.ground_lean.first&&
  !p->physics.ground_lean.second&&!p->physics.ground_lean.third&&!p->reset.physics_3c0);
 struct ssx3_menu_animation_node *n=a->lists[2].head;
 LEAN_CHECK(n&&a->current[2]==0x18u&&n->identifier==0x18u&&n->channel[0].enabled);
 lean->current=0.375f;
 RIDER_SAMPLE(1.0f);
 LEAN_CHECK(n->channel[0].time==ssx3_native_original_mul_f32(n->channel[0].end_time,0.375f)&&!n->events_wrapped);
 float sample=n->channel[0].time;
 RIDER_SAMPLE(3.0f);LEAN_CHECK(n->channel[0].time==sample);
 /*An explicit different submode request exercises the genuine exit,
  * not the missing381B0 update or its gameplay transition decision. */
 t->lean_exit_rate=2.0f;wake->current=0.25f;wake->target=1.0f;lean->target=1.0f;
 e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
 LEAN_CHECK(p->physics.submode==0&&!p->animation_state_398&&!wake->target&&wake->current==0.25f&&
  wake->step==0x1.111112p-5f&&!lean->target&&lean->current==0.375f&&lean->step==0x1.111112p-5f);
 /*Signed -32 must select the other authored clip. An unordered projection
  * does not behave as a negative projection in the source branch. */
 p->velocity[3]=NAN;packet.second=32u<<6;
 LEAN_CALL();LEAN_CHECK(taken&&p->physics.submode==1&&p->animation_state_398==2);
 n=a->lists[2].head;LEAN_CHECK(n&&n->identifier==0x20u&&a->current[2]==0x20u);
 lean->current=0.625f;
 RIDER_SAMPLE(1.0f);
 LEAN_CHECK(n->channel[0].time==ssx3_native_original_mul_f32(n->channel[0].end_time,0.625f));
 e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
 done:
 t->lean_exit_rate=exit_rate;
 memcpy(p->velocity,saved_velocity,sizeof saved_velocity);memcpy(p->surface_tangent,saved_tangent,sizeof saved_tangent);
 #undef LEAN_CHECK
 #undef LEAN_CALL
 #undef RIDER_SAMPLE
 if(!e)puts("PLAYER_GROUND_LEAN_PASS signed_packet_branch four_lane_projection_early_gates actual_Rider18_and20 absolute_pose_channel_sampling 36890_entry_36BB0_exit live_exit_tuning no_38690_or_381B0_dispatch");
 return e;
}
static int player_fixture_lean_begin(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="lean phase zero, metric ground entry and authored reversal completion";
 const struct ssx3_player_reset_services *s=&f->reset;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_player_channel *lean=&p->channels[SSX3_PLAYER_CHANNEL_10],*wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
 struct ssx3_player_channel *balance=&p->channels[SSX3_PLAYER_CHANNEL_12];
 float rate=t->lean_exit_rate,scale=p->reset.value_36c;
 float velocity[4],tangent[4];memcpy(velocity,p->velocity,sizeof velocity);memcpy(tangent,p->surface_tangent,sizeof tangent);
 struct ssx3_rider_trick_state trick=p->metrics->trick;float deadline=p->metrics->chain_deadline;
 int e=0,taken;struct ssx3_replay_input_record packet={0};
 #define BEGIN_CHECK(x) do {if(!(x)){fprintf(stderr,"Lean begin line=%d phase=%d selection=%u\n",__LINE__,p->physics.ground_lean.phase,a->current[2]);e=EIO;goto done;}}while(0)
 #define BEGIN_CALL() do {e=ssx3_player_ground_lean_begin(p,s,&packet);if(e){fprintf(stderr,"Lean begin call line=%d error=%d phase=%d selection=%u\n",__LINE__,e,p->physics.ground_lean.phase,a->current[2]);goto done;}}while(0)
 #define BEGIN_TICK() do {e=ssx3_player_animation_update(a,s->animations,s->catalog,s->random,p->load_prefix.character_mask,p->animation_filter,1.0f,s->render_world->identity_transform,p);if(e){fprintf(stderr,"Lean begin Rider line=%d error=%d selection=%u balance=%a lean=%a\n",__LINE__,e,a->current[2],balance->current,lean->current);goto done;}}while(0)
 memset(p->velocity,0,sizeof p->velocity);memset(p->surface_tangent,0,sizeof p->surface_tangent);
 p->velocity[0]=p->surface_tangent[0]=1.0f;t->lean_exit_rate=1.25f;p->reset.value_36c=1.5f;
 for(unsigned side=0;side<2;side++){
  packet.second=(side?32u:31u)<<6;
  e=ssx3_player_ground_lean(p,s,&packet,&taken);if(e)goto done;BEGIN_CHECK(taken);
  /*The six-bit neighbors straddle exactly0.5. Neutral forward with15
   * releases, while16 continues. The low12 repetition bits are irrelevant. */
  packet.first=0xfff;packet.second=16u<<6;lean->current=nextafterf(1.0f,0.0f);
  p->metrics->trick.ground_time=side?2.5f:NAN;p->metrics->chain_deadline=2.0f;
  BEGIN_CALL();BEGIN_CHECK(!p->physics.ground_lean.phase&&lean->target==1.0f&&
   lean->step==0x1.99999cp-5f&&wake->target==0.5f&&wake->step==0x1p-5f&&p->metrics->chain_deadline==2.0f);
  ssx3_player_channels_update(p->channels);BEGIN_CHECK(lean->current==1.0f);
  BEGIN_CALL();BEGIN_CHECK(p->physics.ground_lean.phase==1&&a->current[2]==(side?0x24u:0x1cu)&&
   p->metrics->trick.previous_ground==(side?2:1)&&p->metrics->trick.ground_state==(side?2:1)&&
   p->metrics->trick.ground_time==(side?2.5f:0.0f)&&p->metrics->chain_deadline==-1.0f&&
   balance->current==(side?1.0f:0.0f)&&balance->target==balance->current&&balance->step==0.0f);
  /*The authenticated dispatch is kind15 ->28480 ->27A80. Wake selects
   * three real clips; the primary clock advances and the secondary follows.
   * Balance is a distinct input to kind13 and must not drive this handler. */
  balance->current=-0.375f;wake->current=0.25f;BEGIN_TICK();
  struct ssx3_menu_animation_node *node=a->lists[2].head;
  BEGIN_CHECK(node&&node->identifier==(side?0x24u:0x1cu)&&node->channel[0].clip_selector==s->animations->selector[side?0x3a:0x30]&&
   node->channel[1].clip_selector==s->animations->selector[side?0x3c:0x31]&&node->channel[0].weight==0.5f&&node->channel[1].weight==0.5f&&
   node->channel[0].time>0.0f&&node->channel[1].time==ssx3_native_original_mul_f32(node->channel[1].end_time,
    ssx3_native_original_div_f32(node->channel[0].time,node->channel[0].end_time)));
  float advanced=node->channel[0].time;
  balance->current=-2.0f;wake->current=1.25f;BEGIN_TICK();
  BEGIN_CHECK(node->channel[0].weight==0.0f&&node->channel[1].weight==1.0f&&node->channel[0].time!=advanced&&
   node->channel[1].clip_selector==s->animations->selector[side?0x3b:0x32]);
  balance->current=-0.0f;wake->current=-0.25f;BEGIN_TICK();
  BEGIN_CHECK(node->channel[0].weight==0.0f&&node->channel[1].weight==1.0f&&
   node->channel[1].clip_selector==s->animations->selector[side?0x3c:0x31]);
  /*37790 drives the actual wake fade, then380F0's tail selects the
   * return clip. The loop advances real smoothing/Rider operations only. */
  wake->current=wake->target=0.75f;wake->step=0.0f;packet.second=0;
  unsigned release_ticks=0;taken=0;
  while(!taken&&release_ticks++<60){
   e=ssx3_player_ground_lean_release(p,s,&packet,&taken);if(e)goto done;
   BEGIN_TICK();if(!taken)ssx3_player_channels_update(p->channels);
  }
  BEGIN_CHECK(taken&&release_ticks>20&&release_ticks<60&&p->physics.ground_lean.phase==3&&
   wake->target==0.0f&&wake->current<0.5f&&lean->target==0.0f&&a->current[2]==(side?0x21u:0x19u));
  /*371B0 waits at a real active return and admits only the matching signed
   * direction above0.5. Neither decline performs the scoring finish. */
  int waiting=0,resumed=0;struct ssx3_game_random before_resume=*s->random;
  packet.second=side?49u:15u;
  e=ssx3_player_ground_lean_resume(p,s,&packet,&waiting,&resumed);if(e)goto done;
  BEGIN_CHECK(waiting&&!resumed&&p->physics.ground_lean.phase==3&&!memcmp(&before_resume,s->random,sizeof before_resume));
  packet.second=side?31u:32u;
  e=ssx3_player_ground_lean_resume(p,s,&packet,&waiting,&resumed);if(e)goto done;
  BEGIN_CHECK(waiting&&!resumed&&p->physics.ground_lean.phase==3);
  packet.second=side?48u:16u;
  e=ssx3_player_ground_lean_resume(p,s,&packet,&waiting,&resumed);if(e)goto done;
  BEGIN_CHECK(waiting&&resumed&&!p->physics.ground_lean.phase&&a->current[2]==(side?0x20u:0x18u)&&lean->target==1.0f);
  BEGIN_TICK();packet.second=16u<<6;BEGIN_CALL();
  BEGIN_CHECK(p->physics.ground_lean.phase==1&&a->current[2]==(side?0x24u:0x1cu));
  /*Signed packet neighbors straddle0.8. Exactly0.5 wake still waits;
   * its immediately smaller neighbor allows the real phase transition. */
  wake->current=wake->target=0.5f;wake->step=0.0f;
  packet.second=side?24u:40u;
  e=ssx3_player_ground_lean_release(p,s,&packet,&taken);if(e)goto done;
  BEGIN_CHECK(!taken&&wake->target==0.5f&&!p->physics.ground_lean.third);
  packet.second=side?25u:39u;
  e=ssx3_player_ground_lean_release(p,s,&packet,&taken);if(e)goto done;
  BEGIN_CHECK(!taken&&wake->target==0.0f&&p->physics.ground_lean.phase==1);
  wake->current=nextafterf(0.5f,0.0f);
  e=ssx3_player_ground_lean_release(p,s,&packet,&taken);if(e)goto done;
  BEGIN_CHECK(taken&&p->physics.ground_lean.phase==3);
  packet.second=side?48u:16u;
  e=ssx3_player_ground_lean_resume(p,s,&packet,&waiting,&resumed);if(e)goto done;
  BEGIN_CHECK(waiting&&resumed&&!p->physics.ground_lean.phase);
  packet.second=16u<<6;BEGIN_CALL();BEGIN_TICK();
  BEGIN_CHECK(p->physics.ground_lean.phase==1);
  /*Fresh numeric contact inputs produce a real stance reversal, followed
   * by the unedited recovery clip's natural63 ->27620 ->1C/24 completion. */
  p->velocity[0]=-200.0f;p->channels[SSX3_PLAYER_BEND_284].current=0.0f;p->rotation_348=0.0f;
  e=ssx3_player_ground_lean_reverse(p,s,&taken);if(e)goto done;
  BEGIN_CHECK(taken&&a->current[2]==(side?0x1fu:0x17u)&&p->animation_state_398==(side?1:2));
  struct ssx3_game_random rng=*s->random;
  e=ssx3_player_ground_lean_reverse(p,s,&taken);if(e)goto done;
  BEGIN_CHECK(taken&&!memcmp(&rng,s->random,sizeof rng));
  unsigned ticks=0;
  while((a->current[2]==0x17u||a->current[2]==0x1fu)&&ticks++<180){BEGIN_TICK();}
  BEGIN_CHECK(ticks<180&&a->current[2]==(side?0x1cu:0x24u));
  /*The later phase1 consumer remains guarded. A real exit/reentry checks
   * the phase-zero automatic-release producer and complemented return clip. */
  e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
  p->velocity[0]=p->surface_tangent[0]=1.0f;
  packet.second=(side?32u:31u)<<6;
  e=ssx3_player_ground_lean(p,s,&packet,&taken);if(e)goto done;BEGIN_CHECK(taken);
  packet.second=15u<<6;lean->current=0.375f;wake->target=0.25f;
  BEGIN_CALL();BEGIN_CHECK(p->physics.ground_lean.phase==3&&lean->target==0.0f&&wake->target==0.25f&&a->current[2]==(side?0x21u:0x19u));
  BEGIN_TICK();node=a->lists[2].head;
  BEGIN_CHECK(node&&node->channel[0].time==ssx3_native_original_mul_f32(node->channel[0].end_time,0.625f));
  e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
 }
 done:
 t->lean_exit_rate=rate;p->reset.value_36c=scale;p->metrics->trick=trick;p->metrics->chain_deadline=deadline;
 memcpy(p->velocity,velocity,sizeof velocity);memcpy(p->surface_tangent,tangent,sizeof tangent);
 #undef BEGIN_CHECK
 #undef BEGIN_CALL
 #undef BEGIN_TICK
 if(!e)puts("PLAYER_LEAN_BEGIN_PASS real_36F90_channels_32760_metric_entry both_sides_kind15_28480_wake_three_clip_blend_actual_clocks 37790_timed_directional_release_real_channel_fade 371B0_active_return_wait_and_resume 368C0_stance_reverse_natural_completion9 no_scoring_finish_or_381B0_dispatch");
 return e;
}
static int player_fixture_lean_steer(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="lean steering, future Rider stance, true kind13 and ground rotation score";
 const struct ssx3_player_reset_services *s=&f->reset;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_player_channel *balance=&p->channels[SSX3_PLAYER_CHANNEL_12];
 float velocity[4],tangent[4];memcpy(velocity,p->velocity,sizeof velocity);memcpy(tangent,p->surface_tangent,sizeof tangent);
 struct ssx3_rider_trick_state trick=p->metrics->trick;float deadline=p->metrics->chain_deadline;
 uint32_t state=p->reset.value_390;int e=0,taken;
 #define STEER_CHECK(x) do {if(!(x)){fprintf(stderr,"Lean steer line=%d selection=%u balance=%a stance=%u\n",__LINE__,a->current[2],balance->current,p->current_stance);e=EIO;goto done;}}while(0)
 #define STEER_TICK() do {e=ssx3_player_animation_update(a,s->animations,s->catalog,s->random,p->load_prefix.character_mask,p->animation_filter,1.0f,s->render_world->identity_transform,p);if(e){fprintf(stderr,"Lean steer Rider line=%d error=%d\n",__LINE__,e);goto done;}}while(0)
 memset(p->velocity,0,sizeof p->velocity);memset(p->surface_tangent,0,sizeof p->surface_tangent);
 p->velocity[0]=p->surface_tangent[0]=1.0f;
 for(unsigned side=0;side<2;side++){
  struct ssx3_replay_input_record packet={0,(side?32u:31u)<<6};
  e=ssx3_player_ground_lean(p,s,&packet,&taken);if(e)goto done;STEER_CHECK(taken);
  p->channels[SSX3_PLAYER_CHANNEL_10].current=1.0f;
  e=ssx3_player_ground_lean_begin(p,s,&packet);if(e)goto done;
  STEER_CHECK(p->physics.ground_lean.phase==1&&p->animation_state_398==(side?2:1));
  p->metrics->trick.rotation_primary=p->metrics->trick.score=0.0f;p->reset.value_390=1;
  float orientation[4],old_node[8];memcpy(orientation,p->orientation,sizeof orientation);
  struct ssx3_menu_animation_node *outgoing=a->lists[2].head;memcpy(old_node,outgoing->transform,sizeof old_node);
  uint8_t stance=p->current_stance;
  /*Actual signed packet axes produce a turn clip and36C10's future-only
   * stance change. These contact vectors are explicit component inputs. */
  packet.second=(p->current_stance?33u:31u)<<6;
  e=ssx3_player_ground_lean_steer(p,s,&packet,&taken);if(e)goto done;
  STEER_CHECK(taken&&a->current[2]==(side?0x25u:0x1du)&&p->current_stance==(uint8_t)!stance&&
   p->reset.value_390==2&&!memcmp(orientation,p->orientation,sizeof orientation)&&
   !memcmp(old_node,outgoing->transform,sizeof old_node)&&p->velocity[0]==1.0f&&p->surface_tangent[0]==1.0f);
  STEER_TICK();struct ssx3_menu_animation_node *node=a->lists[2].head;
  STEER_CHECK(node&&node->identifier==(side?0x25u:0x1du)&&s->animations->metadata[node->identifier].update_kind==13&&
   fabsf(node->channel[0].time-ssx3_native_original_mul_f32(node->channel[0].end_time,0.15f))<0.00001f);
  float authored_balance=balance->current;
  balance->current=-2.0f;STEER_TICK();
  STEER_CHECK(node->channel[0].time==(side?0.0f:node->channel[0].end_time));
  balance->current=authored_balance;STEER_TICK();
  /*Drive both halves through actual continuous steering.379A0 must see
   * its real produced clip/balance; no finished balance or score is supplied. */
  packet.second=side?31u:33u;unsigned turn_ticks=0;
  while((a->current[2]==0x1du||a->current[2]==0x1eu||a->current[2]==0x25u||a->current[2]==0x26u)&&turn_ticks++<200){
   e=ssx3_player_ground_lean_steer(p,s,&packet,&taken);if(e)goto done;
   STEER_TICK();ssx3_player_channels_update(p->channels);
  }
  STEER_CHECK(turn_ticks>1&&turn_ticks<200&&!taken&&a->current[2]==(side?0x1cu:0x24u)&&p->animation_state_398==(side?1:2)&&
   p->metrics->trick.ground_state==(side?2:1)&&p->metrics->trick.rotation_primary==0x1.921fb6p+1f&&
   p->metrics->trick.score>0.04999f&&p->metrics->trick.score<0.05001f);
  STEER_TICK();
  e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
 }
 done:
 p->reset.value_390=state;p->metrics->trick=trick;p->metrics->chain_deadline=deadline;
 memcpy(p->velocity,velocity,sizeof velocity);memcpy(p->surface_tangent,tangent,sizeof tangent);
 #undef STEER_CHECK
 #undef STEER_TICK
 if(!e)puts("PLAYER_LEAN_STEER_PASS actual_37C50_packet_driven_both_half_turns_36C10_future_only_stance kind13_absolute_balance_endpoints 379A0_327B0_real_rotation_score no_full_380F0_or_packet_admission");
 return e;
}
static int player_fixture_lean_warning(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="actual lean balance to117AB0 positional speech mapping and queue";
 struct ssx3_native_sound_context *sound=f->sound;struct ssx3_player_process *t=&f->game.process->player;
 float gain=sound->settings.values[4].requested,range=t->script_listener_range;
 float curve_time=t->lean_balance_curve_seconds,bailout_time=t->lean_balance_bailout_seconds;
 int e=0,ready=0,taken=0;
 #define WARNING_CHECK(x) do {if(!(x)){fprintf(stderr,"Lean warning line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 e=ssx3_sound_speech_voice_ready(&sound->speech,1,&ready);if(e)goto done;WARNING_CHECK(!ready);
 e=ssx3_sound_speech_voice_ready(&sound->speech,0,&ready);if(e)goto done;WARNING_CHECK(ready);
 uint16_t sequence=sound->process->speech_schedule.sequence;
 sound->settings.values[4].requested=0.0f;
 e=ssx3_player_lean_warning(sound,p,f->inputs.service_data);if(e)goto done;
 WARNING_CHECK(sequence==sound->process->speech_schedule.sequence);
 sound->settings.values[4].requested=1.0f;t->script_listener_range=0.0f;
 e=ssx3_player_lean_warning(sound,p,f->inputs.service_data);if(e)goto done;
 WARNING_CHECK(sequence==sound->process->speech_schedule.sequence);
 t->script_listener_range=100000.0f;t->lean_balance_curve_seconds=1.0f;t->lean_balance_bailout_seconds=100.0f;
 e=ssx3_player_physics_change_mode(p,&f->reset,0);
 if(!e)e=ssx3_player_physics_change_submode(p,&f->reset,0);if(e)goto done;
 struct ssx3_replay_input_record packet={0,31u<<6};
 e=ssx3_player_ground_lean(p,&f->reset,&packet,&taken);if(e)goto done;WARNING_CHECK(taken);
 for(unsigned i=0;p->physics.ground_lean.phase==0&&i<100;i++){
  e=ssx3_player_ground_lean_begin(p,&f->reset,&packet);if(e)goto done;
  ssx3_player_channels_update(p->channels);e=player_fixture_rider_tick(f,p);if(e)goto done;
 }
 WARNING_CHECK(p->physics.ground_lean.phase==1);
 size_t before=0,after=0;e=ssx3_speech_player_entity_outstanding(p->speech_entity,&before);if(e)goto done;
 packet.second=31u;
 for(unsigned i=0;i<150;i++){
  e=ssx3_player_ground_lean_balance(p,&f->reset,&packet,&taken);if(e)goto done;WARNING_CHECK(!taken);
  ssx3_player_channels_update(p->channels);e=player_fixture_rider_tick(f,p);if(e)goto done;
 }
 struct ssx3_sound_speech_mapping *mapping=NULL;
 for(unsigned i=0;i<10;i++)if(sound->speech.timers[i].active&&sound->speech.timers[i].voice==0&&sound->speech.timers[i].event==0x20b8)mapping=&sound->speech.timers[i];
 unsigned selection=f->inputs.characters->active_selections[p->selection_index];
 const struct ssx3_character_selection *character=&f->inputs.service_data->current_selections[selection];
 WARNING_CHECK(mapping&&mapping->entity==p->speech_entity&&mapping->category==character->character&&mapping->remaining==180);
 e=ssx3_speech_player_entity_outstanding(p->speech_entity,&after);if(e)goto done;WARNING_CHECK(after==before+1);
 unsigned found=0;
 for(unsigned i=0;i<16;i++){
  const struct ssx3_speech_pending_event *event=&sound->process->speech_schedule.pending[i];
  if(event->active&&event->request.event_id==UINT32_C(0x010020b8)){
   WARNING_CHECK(event->request.parameter_count==1&&(uint32_t)event->request.parameters[0]==ssx3_player_speech_character_mask(character->character,character->variant));++found;
  }
 }
 WARNING_CHECK(found==1);
 sequence=sound->process->speech_schedule.sequence;
 e=ssx3_player_lean_warning(sound,p,f->inputs.service_data);if(e)goto done;
 WARNING_CHECK(sequence==sound->process->speech_schedule.sequence&&mapping->remaining==180);
 done:
 sound->settings.values[4].requested=gain;t->script_listener_range=range;
 t->lean_balance_curve_seconds=curve_time;t->lean_balance_bailout_seconds=bailout_time;
 #undef WARNING_CHECK
 if(!e)puts("PLAYER_LEAN_WARNING_PASS actual_balance_to_117AB0 live_speech_stream_readiness muted_and_no_listener_decline real_GameView_distance mapped_character_mask positional_Player_loan duplicate_suppression queue_admission_not_warning_playback");
 return e;
}
static int player_fixture_lean_balance(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_command_banks *banks)
{
 f->stage="lean balance curves, actual wake smoothing and complete bailout";
 const struct ssx3_player_reset_services *s=&f->reset;struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_player_balance_curve curves[2];memcpy(curves,t->lean_balance_curve,sizeof curves);
 float ramp=t->lean_balance_ramp_seconds,blend=t->lean_balance_curve_seconds,bailout=t->lean_balance_bailout_seconds;
 float scale=p->reset.value_36c,gain=f->sound->settings.values[4].requested;
 struct ssx3_rider_trick_state trick=p->metrics->trick;float deadline=p->metrics->chain_deadline;
 struct ssx3_player_human *other=NULL;int e=0,taken=0;
 #define BALANCE_CHECK(x) do {if(!(x)){fprintf(stderr,"Lean balance line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 #define BALANCE_CALL(q) do {e=ssx3_player_ground_lean_balance(q,s,&packet,&taken);if(e)goto done;BALANCE_CHECK(!taken);}while(0)
 p->reset.value_36c=1.0f;t->lean_balance_curve_seconds=1.0f;t->lean_balance_bailout_seconds=100.0f;
 /*Real mutable speech setting declines117AB0 here; this fixture has not
  * constructed views yet. Its positive mapping is checked with real views below. */
 f->sound->settings.values[4].requested=0.0f;
 for(unsigned side=0;side<2;side++){
  struct ssx3_replay_input_record packet={0,(side?32u:31u)<<6};
  e=ssx3_player_ground_lean(p,s,&packet,&taken);if(e)goto done;BALANCE_CHECK(taken);
  p->channels[SSX3_PLAYER_CHANNEL_10].current=1.0f;
  e=ssx3_player_ground_lean_begin(p,s,&packet);if(e)goto done;
  struct ssx3_player_channel *wake=&p->channels[SSX3_PLAYER_WAKE_2E4];
  wake->current=0.5f;packet.second=side?33u:31u;
  BALANCE_CALL(p);
  BALANCE_CHECK(fabsf(wake->target-0.508333325f)<0.0000001f&&fabsf(wake->step-0.00672222255f)<0.00000001f);
  for(unsigned i=0;i<150;i++){
   ssx3_player_channels_update(p->channels);BALANCE_CALL(p);
   e=player_fixture_rider_tick(f,p);if(e)goto done;
  }
  BALANCE_CHECK(wake->current==1.0f&&wake->target==1.0f&&p->physics.ground_lean.first>2.5f&&p->physics.ground_lean.second>0.0f);
  /*Late input uses the dominant magnitude and strict half threshold. */
  packet.second=16u<<6;BALANCE_CALL(p);BALANCE_CHECK(wake->target==1.0f);
  packet.second=15u<<6;BALANCE_CALL(p);BALANCE_CHECK(wake->target==0.0f&&wake->step==ssx3_native_original_mul_f32(t->lean_exit_rate,0x1.111112p-6f));
  wake->current=0.0f;packet.second=0;BALANCE_CALL(p);BALANCE_CHECK(!p->physics.ground_lean.second&&wake->target==0.0f);
  /*At an exactly repeated first X,36A00 takes the interpolation and keeps
   * its original0/0 result. A newly added endpoint clamp would hide this bug. */
  t->lean_balance_curve[0].point[1][0]=0.0f;BALANCE_CALL(p);BALANCE_CHECK(isnan(wake->step));
  memcpy(t->lean_balance_curve,curves,sizeof curves);
  wake->current=NAN;BALANCE_CALL(p);BALANCE_CHECK(isnan(wake->step)&&!p->physics.ground_lean.second);
  wake->current=0.0f;wake->step=0.0f;
  e=ssx3_player_physics_change_submode(p,s,0);if(e)goto done;
 }
 /*A second real loaded Human takes the complete terminal bailout. Its
  * speech gain is deliberately muted, while crash voice, Rider pose, Replay
  * result, WScript and Physics transitions execute on retained owners. */
 e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
 e=player_fixture_load_human(f,other,banks,s);if(e)goto done;
 struct ssx3_player *q=&other->player;
 e=ssx3_player_physics_change_mode(q,s,0);if(!e)e=ssx3_player_physics_change_submode(q,s,0);if(e)goto done;
 struct ssx3_replay_input_record packet={0,31u<<6};
 e=ssx3_player_ground_lean(q,s,&packet,&taken);if(e)goto done;BALANCE_CHECK(taken);
 q->channels[SSX3_PLAYER_CHANNEL_10].current=1.0f;
 e=ssx3_player_ground_lean_begin(q,s,&packet);if(e)goto done;
 q->channels[SSX3_PLAYER_WAKE_2E4].current=1.0f;packet.second=0;t->lean_balance_bailout_seconds=0.025f;
 BALANCE_CALL(q);
 int32_t events=f->world_scripts.event_count;
 e=ssx3_player_ground_lean_balance(q,s,&packet,&taken);if(e)goto done;
 BALANCE_CHECK(taken&&!q->physics.input_failure&&q->physics.mode==2&&q->physics.submode==8&&
  !q->reset.value_390&&!q->animation_state_398&&f->world_scripts.event_count==events+1&&
  f->world_scripts.events[events].kind==SSX3_WSCRIPT_WIPEOUT);
 for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *monitor=&f->sound->inherited.monitors[i];
  if(monitor->attachment_owner==&q->speech_entity->owner){
   struct ssx3_sound_monitor_outcome outcome={0};e=ssx3_sound_monitor_reset(&f->sound->inherited,monitor,&outcome);if(e)goto done;
  }
 }
 e=ssx3_player_physics_change_submode(q,s,13);if(e)goto done;
 BALANCE_CHECK(q->physics.submode==13);

 e=0;
 done:
 memcpy(t->lean_balance_curve,curves,sizeof curves);t->lean_balance_ramp_seconds=ramp;t->lean_balance_curve_seconds=blend;t->lean_balance_bailout_seconds=bailout;
 f->sound->settings.values[4].requested=gain;p->reset.value_36c=scale;p->metrics->trick=trick;p->metrics->chain_deadline=deadline;
 if(other){int close=ssx3_player_human_close(&other);if(!e)e=close;}
 #undef BALANCE_CALL
 #undef BALANCE_CHECK
 if(!e)puts("PLAYER_LEAN_BALANCE_PASS actual_37380_signed_packets_mutable_36A00_curves startup_clamp_dominant_late_axis live_wake_channel_and_Rider_progress both_sides NaN_repeated_coordinate_original_bug actual_second_Human_2F5B0_Rider_root_crash_voice_Replay_WScript_Physics8_Board_entry_and_exit no_full_dispatch_or_positive_wipeout_speech");
 return e;
}
static int player_fixture_reverse_stance(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="ground reverse stance, Rider nodes and live Player orientation";
 const struct ssx3_render_world *w=f->reset.render_world;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 const unsigned channels[]={SSX3_PLAYER_BEND_260,SSX3_PLAYER_CHANNEL_1,SSX3_PLAYER_BEND_278,
  SSX3_PLAYER_BEND_284,SSX3_PLAYER_CHANNEL_12};
 /*Produce a real outgoing fade here: the longer balance operation has
  * already retired earlier nodes through normal Rider updates. */
 int taken,e=ssx3_player_initial_animation_select(&p->load_prefix.animation,f->reset.animations,
  f->reset.catalog,f->reset.random,p->load_prefix.character_mask,a->current[2]==0x1cu?0x24u:0x1cu,w->identity_transform);
 if(e)return e;
 struct ssx3_menu_animation_node *head=a->lists[2].head,*outgoing=head?head->next:NULL;
 if(!outgoing)return ENODATA;
 float original[16];memcpy(original,p->transform,sizeof original);
 float pos[4];memcpy(pos,p->motion.position,sizeof pos);
 uint8_t stance=p->current_stance;
 uint8_t head_enabled=head->transform_enabled,outgoing_enabled=outgoing->transform_enabled;
 uint32_t selection=a->current[2];
 /*Explicit distinct translations check that existing nodes turn too. */
 head->transform[0]=3;head->transform[1]=4;
 outgoing->transform[0]=5;outgoing->transform[1]=6;
 for(unsigned i=0;i<sizeof channels/sizeof *channels;i++){
  struct ssx3_player_channel *c=&p->channels[channels[i]];
  c->current=(float)i+1;c->target=-(float)i-2;c->step=0.125f;
 }
 memcpy(p->surface_tangent,(const float[4]){0,0,0,1},sizeof p->surface_tangent);
 memcpy(p->surface_lateral,(const float[4]){7,8,9,10},sizeof p->surface_lateral);
 memcpy(p->velocity,(const float[4]){0,0,0,-0x1.bc71c8p+6f},sizeof p->velocity);
 e=ssx3_player_reverse_stance(p,w,&taken);if(e)return e;
 if(taken||p->current_stance!=stance||memcmp(original,p->transform,sizeof original))return EIO;
 p->channels[SSX3_PLAYER_BEND_284].current=-0.0f;
 p->velocity[3]=nextafterf(-0x1.bc71c8p+6f,0);
 e=ssx3_player_reverse_stance(p,w,&taken);if(e)return e;
 if(taken||p->current_stance!=stance||memcmp(original,p->transform,sizeof original))return EIO;
 p->velocity[3]=-0x1.bc71c8p+6f;
 e=ssx3_player_reverse_stance(p,w,&taken);if(e)return e;
 if(!taken||p->current_stance==stance||a->transform_enabled!=p->current_stance||
    a->lists[2].head!=head||head->next!=outgoing||a->current[2]!=selection||
    head->transform_enabled!=head_enabled||outgoing->transform_enabled!=outgoing_enabled||
    fabsf(head->transform[0]+3)>0.00002f||fabsf(head->transform[1]+4)>0.00002f||
    fabsf(outgoing->transform[0]+5)>0.00002f||fabsf(outgoing->transform[1]+6)>0.00002f||
    memcmp(pos,p->motion.position,sizeof pos)||p->velocity[3]!=-0x1.bc71c8p+6f)return EIO;
 for(unsigned i=0;i<3;i++){
  if(fabsf(original[i]+p->transform[i])>0.00001f||fabsf(original[4+i]+p->transform[4+i])>0.00001f||
     fabsf(original[8+i]-p->transform[8+i])>0.00001f)return EIO;
 }
 if(p->surface_tangent[3]!=-1||p->surface_lateral[0]!=-7||p->surface_lateral[3]!=-10)return EIO;
 for(unsigned i=0;i<sizeof channels/sizeof *channels;i++){
  const struct ssx3_player_channel *c=&p->channels[channels[i]];
  if(c->current!=(i==3?0.0f:-(float)i-1)||c->target!=(float)i+2||c->step!=0.125f)return EIO;
 }
 /*Unordered takes the real turn, without sanitizing velocity. */
 p->velocity[3]=NAN;
 e=ssx3_player_reverse_stance(p,w,&taken);if(e)return e;
 if(!taken||p->current_stance!=stance||!isnan(p->velocity[3])||
    fabsf(head->transform[0]-3)>0.00003f||fabsf(outgoing->transform[1]-6)>0.00003f)return EIO;
 puts("PLAYER_REVERSE_STANCE_PASS four_lane_gate original_half_turn Player_matrix_and_outgoing_Rider_nodes stance_and_channels explicit_contact_inputs no_ground_packet_dispatch");
 return 0;
}
static int player_fixture_rider_tick(struct player_speech_fixture *f,struct ssx3_player *p)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 const struct ssx3_player_reset_services *s=&f->reset;
 return ssx3_player_animation_update(a,s->animations,s->catalog,s->random,p->load_prefix.character_mask,
  p->animation_filter,1.0f,s->render_world->identity_transform,p);
}
static int player_fixture_start_input(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 struct ssx3_native_game_action_owner *actions)
{
 f->stage="loaded Player start input, actual animation and Physics exits";
 struct ssx3_player_human *human=player_fixture_human(f),*other=NULL;
 struct ssx3_player *p=&human->player;
 struct ssx3_native_replay *r=f->game.replay;
 struct ssx3_player_process *t=&f->game.process->player;
 struct ssx3_player_manager *manager=f->game.players;
 int32_t saved_state=manager->state;uint32_t saved_tick=manager->tick;
 float saved_gain=t->start_pump_gain;int e=0;unsigned pump_steps=0,release_steps=0;
 if(p->physics.submode!=6||p->physics.animation_state.selection_state||p->physics.input_failure)return EIO;
 /* Real state selector inputs; no fabricated manager clock or frame. */
 ssx3_player_manager_set_state(manager,2);r->state=1;
 e=start_packet(human,r,-31,1);if(e)goto done;
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 if(p->physics.animation_state.current!=0.0f||p->physics.submode!=6){e=EIO;goto done;}
 e=start_packet(human,r,0,1);if(e)goto done;
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 if(fabsf(p->physics.animation_state.current-0.02325f)>0.000001f||
    p->channels[SSX3_PLAYER_CHANNEL_18].current==0.0f||
    p->channels[SSX3_PLAYER_CHANNEL_9].current!=1.0f){e=EIO;goto done;}
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 ssx3_player_manager_set_state(manager,5);ssx3_player_set_start_delay(p,1);
 e=start_packet(human,r,31,128);if(e)goto done;
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 if(p->physics.animation_state.selection_state||p->physics.submode!=6){e=EIO;goto done;}
 ssx3_player_set_start_delay(p,0);
 f->stage="Player input real pump and launch velocity";
 /* Mutable original tuning exercises a positive pump result above the
  * genuine minimum, rather than supplying a returned speed or completion. */
 t->start_pump_gain=2000.0f;
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 t->start_pump_gain=saved_gain;
  if(p->physics.animation_state.selection_state!=1||p->physics.animation_state.high<=555.5555f){e=EIO;goto done;}
  struct ssx3_menu_animation_owner *start_anim=p->load_prefix.animation.animation;
  struct ssx3_menu_animation_node *start_node=start_anim->lists[2].head;
  if(!start_node||start_node->identifier!=0||start_node->channel[0].end_time<=0){e=EIO;goto done;}
  /*Kind8 reads the embedded pump value, not the same numbered offset
   * in the Player. Sample the real loaded clip on each pump operation. */
  p->channels[SSX3_PLAYER_ROLL_2C0].current=0.95f;
  float launch=p->physics.animation_state.high;
  while(p->physics.submode==6&&pump_steps<100){
   e=player_fixture_rider_tick(f,p);if(e)goto done;
   if(start_node->channel[0].time!=ssx3_native_original_mul_f32(start_node->channel[0].end_time,
      p->physics.animation_state.current)||start_node->events_wrapped){e=EIO;goto done;}
   e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;++pump_steps;
 }
 if(p->physics.mode!=0||p->physics.submode!=0||p->physics.animation_state.current!=1.0f||
    p->load_prefix.animation.animation->current[2]!=6||!pump_steps||
    manager->tick!=saved_tick||manager->state_ticks){e=EIO;goto done;}
 float factor=*f->reset.ground_min_factor;
 for(unsigned i=0;i<4;i++)if(fabsf(p->velocity[i]-p->transform[4+i]*launch*factor)>0.001f){e=EIO;goto done;}
 int32_t cursor=human->replay_input->cursor,remaining=human->replay_input->remaining;
  e=player_fixture_ground_lean(f,p);if(e)goto done;
  e=player_fixture_lean_begin(f,p);if(e)goto done;
  e=player_fixture_lean_steer(f,p);if(e)goto done;
  e=player_fixture_lean_balance(f,p,banks);if(e)goto done;
  e=player_fixture_reverse_stance(f,p);if(e)goto done;
  e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 /* Explicit alternate subowner selector input to39310; subsequent packet,
  * real Rider time and node completion are produced, never supplied. */
 p->physics.animation_state.selection_state=2;
 f->stage="Player alternate start real animation update and completion4 fade";
 e=ssx3_player_physics_change_submode(p,&f->reset,6);if(e)goto done;
 if(p->load_prefix.animation.animation->current[2]!=1){e=EIO;goto done;}
 e=start_packet(human,r,31,256);if(e)goto done;
 e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
 if(p->physics.animation_state.selection_state!=3||p->load_prefix.animation.animation->current[2]!=2){e=EIO;goto done;}
 unsigned crossed=0;
 while(p->physics.submode==6&&release_steps<200){
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
  e=ssx3_player_animation_update(a,f->reset.animations,f->reset.catalog,f->reset.random,
   p->load_prefix.character_mask,p->animation_filter,1.0f,f->reset.render_world->identity_transform,p);if(e)goto done;
  e=ssx3_player_update_input(p,&f->reset,t);if(e)goto done;
  if(p->physics.mode==0&&p->physics.submode==6)crossed=1;++release_steps;
 }
  if(!crossed||p->physics.submode!=0||p->physics.mode!=0||
     p->physics.animation_state.selection_state||!release_steps){e=EIO;goto done;}
 e=ssx3_player_compose_pose(p,p->load_prefix.animation.animation->scene,f->reset.render_world);if(e)goto done;
 e=ssx3_player_reset(p,&f->reset);if(e)goto done;
 /* Second genuinely constructed, loaded and bound Human. It is not adopted
  * as a second gameplay player/view: its selection0 is an explicit fixture input. */
 f->stage="Second loaded Human start failure, retained Physics and teardown";
 e=ssx3_player_human_create(&other,&f->inputs);if(e)goto done;
 e=player_fixture_load_human(f,other,banks,&f->reset);if(e)goto done;
 e=ssx3_player_human_bind_input(other,actions);if(e)goto done;
  struct ssx3_player *q=&other->player;
  e=player_fixture_launch_replay(f,p,q);if(e)goto done;
  e=player_fixture_air_rotation(f,p);if(e)goto done;
  e=player_fixture_boost_control(f,p,q);if(e)goto done;
  e=player_fixture_wipeout_impact(f,p,q);if(e)goto done;
  e=player_fixture_score_gain(f,p,q);if(e)goto done;
  e=player_fixture_special_effect(f,human,other);if(e)goto done;
 f->stage="Second loaded Human start failure, retained Physics and teardown";
 e=start_packet(other,r,31,128);if(e)goto done;
 struct ssx3_player_reset_services missing=f->reset;missing.surfaces=NULL;
 unsigned attempts=0;
 do{e=ssx3_player_update_input(q,&missing,t);++attempts;}while(!e&&attempts<100);
 if(e!=ENODATA||q->physics.mode!=0||q->physics.submode!=6||q->physics.input_failure!=ENODATA){e=EIO;goto done;}
 cursor=other->replay_input->cursor;remaining=other->replay_input->remaining;
 if(ssx3_player_update_input(q,&f->reset,t)!=ENODATA||other->replay_input->cursor!=cursor||
    other->replay_input->remaining!=remaining){e=EIO;goto done;}
 e=0;
 done:
 if(e)fprintf(stderr,"Player start input: stage=%s error=%d mode=%d submode=%d state=%d pump=%u release=%u\n",
  f->stage,e,p->physics.mode,p->physics.submode,p->physics.animation_state.selection_state,pump_steps,release_steps);
 t->start_pump_gain=saved_gain;r->state=15;ssx3_player_manager_set_state(manager,saved_state);
 ssx3_replay_input_channel_reset(human->replay_input);
 if(other){int close=ssx3_player_human_close(&other);if(close){fprintf(stderr,"Start input retained Human: %d\n",close);abort();}}
 if(!e)printf("PLAYER_START_INPUT_PASS live_Human_virtual RLE_packet_decode signed_axis delay pump_steps=%u release_steps=%u real_animation_progress Physics_ground_exit two_loaded_Humans latched_missing_surface_failure cleanup no_full_Player_frame_or_Replay_timeline_acceptance\n",pump_steps,release_steps);
 return e;
}
static int player_fixture_reset_routes(struct player_speech_fixture *f,struct ssx3_player_human *human)
{
 struct ssx3_player *p=&human->player;
 struct ssx3_game_mode_selection saved=f->load_mode;
 const int32_t ids[3]={0,14,17};int special_course=-1,error=0,special_checked=0;
 const int32_t event_base=f->world_scripts.event_count;
 /* Actual mode inputs exercise 264E0's three authored course-spawn branches.
  * Do not supply a route, contact, Physics state or Script delivery result. */
 for(unsigned i=0;i<3;i++){
  int course=-1;for(int j=0;j<23;j++)if(f->reset.courses->course_id[j]==ids[i]){course=j;break;}
  if(course<0)return ENODATA;if(ids[i]==14)special_course=course;
  f->load_mode.session=1;f->load_mode.category=4;f->load_mode.course=course;
  f->stage="loaded-world course reset/Physics/WScript queue";
  error=ssx3_player_reset(p,&f->reset);if(error)return error;
  if(p->reset.failure||p->physics.mode!=0||p->physics.submode!=0||
     p->surface_material_index!=0||p->physics.ground.entered_tick!=ssx3_player_manager_tick(f->game.players)||
     p->velocity[2]!=0.0f||f->world_scripts.event_count!=event_base+(int32_t)i+1||
     f->world_scripts.events[event_base+i].kind!=SSX3_WSCRIPT_PLAYER_RESET)return EIO;
 }
 f->load_mode.session=0;f->load_mode.category=4;f->load_mode.course=special_course;
 struct ssx3_player_reset_route route;
 error=ssx3_player_select_reset_route(f->reset.characters,f->reset.service_data,&f->load_mode,
  f->reset.courses,(unsigned)p->selection_index,&route);if(error)return error;
 if(route.kind==SSX3_PLAYER_RESET_SPECIAL){
  f->stage="loaded-world special reset/contact Physics/cleared metrics";
  error=ssx3_player_reset(p,&f->reset);if(error)return error;
  if(p->reset.failure||p->physics.mode!=1||p->physics.submode!=4||!p->contact_physics||
     !p->contact_physics->configured||!p->physics.special_motion.active||
     p->metrics->trick.secondary_time!=0.0f||f->world_scripts.event_count!=event_base+3)return EIO;
  special_checked=1;
  f->stage="native mode1 start-input release back to submode4";
  struct ssx3_native_replay *r=f->game.replay;int32_t saved_replay=r->state,saved_manager=f->game.players->state;
  struct ssx3_player_process *t=&f->game.process->player;
  error=ssx3_player_physics_change_submode(p,&f->reset,6);if(error)return error;
  ssx3_player_manager_set_state(f->game.players,5);r->state=1;
  error=start_packet(human,r,31,128);if(error)return error;
  unsigned steps=0;
  while(p->physics.submode==6&&steps<100){error=ssx3_player_update_input(p,&f->reset,t);if(error)return error;++steps;}
  r->state=saved_replay;ssx3_player_manager_set_state(f->game.players,saved_manager);
  ssx3_replay_input_channel_reset(human->replay_input);
  if(p->physics.mode!=1||p->physics.submode!=4||!p->physics.special_motion.active||
     !p->physics.special_motion.phase||p->physics.special_motion.index!=-1||steps<2)return EIO;
 }
 f->load_mode=saved;error=ssx3_player_reset(p,&f->reset);if(error)return error;
 if(p->physics.mode!=3||p->physics.submode!=6)return EIO;
 printf("PLAYER_RESET_ROUTES_PASS real_World_descriptor_collision_subset_patches=%zu original_flag_decline module_material_contact_caches course_ids0_14_17 Physics0 velocity WScript_three_queued_not_delivered special=%s normal_route_reuse no_gameplay_readiness\n",
  f->world.parent.grid.world.groups[2].count,
   special_checked?"contact_Physics1_start_input_release_submode4_cleared_metrics":"profile_declined_not_qualified");
 return 0;
}
/* Exercise original populated Manager construction against the existing
 * real BAM/World, settings, input, renderer, animation and file owners. The
 * enclosing fixture already services real renderer and file work while a
 * Human loads; this probe never assigns load readiness or injects input. */
static int populated_manager_pump(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 int e=active_draw_pump(f);if(e)return e;
 ssx3_native_renderer_frame(f->reset.renderer,banks);
 return ssx3_renderer_has_error(f->reset.renderer)?(f->reset.renderer->native_error?f->reset.renderer->native_error:EIO):0;
}
static int populated_manager_cancel(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_player_manager *m=f->game.players;double deadline=active_draw_time()+90.0;
 while(m->populated_init.stage){int e=ssx3_player_manager_cancel_populated(m);
  if(!m->populated_init.stage)return e;
  int ready=1,latched=m->populated_init.failure;
  if(!m->populated_init.cancelling||!latched||ssx3_player_manager_step_populated(m,&ready)!=latched||ready)return EIO;
  if(e!=EBUSY)return e?e:EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  e=populated_manager_pump(f,banks);if(e)return e;
 }
 return 0;
}
static int player_populated_manager_probe(struct player_speech_fixture *f,
 struct ssx3_native_game_action_owner *actions,struct ssx3_command_banks *banks)
{
 struct ssx3_player_manager *m=f->game.players;int e=0,native=0,ready=0,owned=0;
 const struct ssx3_game_mode_selection *previous_mode=f->reset.mode;
 struct ssx3_frontend_rules *rules=&f->game.process->frontend->frontend_rules;
 struct ssx3_frontend_rules previous_rules=*rules;
 struct ssx3_game_services_owner *services=f->inputs.services;
 f->reset.mode=&f->game.process->game_mode.selection;
 /* Explicit component settings go through the original frontend rule APIs.
  * They exercise live shared Player fields rather than unused offset copies. */
 ssx3_frontend_rules_clear(rules);
 ssx3_frontend_rules_set(rules,2,750);
 ssx3_frontend_rules_set(rules,3,1);
 ssx3_frontend_rules_set(rules,6,1);
 ssx3_frontend_rules_set(rules,7,1);
 ssx3_frontend_rules_set(rules,8,1);
 for(unsigned pass=0;pass<4;pass++){
  f->stage=pass==0?"populated 139C0 native error cancellation":pass==1?"populated 139C0 partial-load cancellation":"populated 13860 real Human load";
  if(pass==0&&!ssx3_game_services_character_controller(services,0,-1,&native)){e=native?native:EIO;goto done;}
  e=ssx3_player_manager_begin_populated(m,&f->reset,&f->inputs,actions,&f->animation,f->sound->files,f->live_priority);
  if(e)goto done;owned=1;
  int completed=1,available=1;
  if(ssx3_native_gameplay_open_course_input(&f->game)!=EBUSY||
     ssx3_player_manager_players_loaded(m,&available)!=EBUSY||
     ssx3_native_sound_context_start_gameplay(f->sound,m,&completed)!=EBUSY||completed||
     ssx3_sound_gameplay_begin_tail(f->sound,&f->game,&completed)!=EBUSY||completed||
     ssx3_sound_countdown_music_one(f->sound,&completed)!=EBUSY||completed||m->sound_start_borrowers){e=EIO;goto done;}
  double deadline=active_draw_time()+90.0;
  while(!ready){
   e=populated_manager_pump(f,banks);if(e)goto done;
   e=ssx3_player_manager_step_populated(m,&ready);
   if(pass==0){
    struct ssx3_player_human *partial=m->owned_humans[0];
    if(e!=ERANGE||!partial||ready||m->players[0]!=&partial->player||m->player_count||m->human_count){e=EIO;goto done;}
    e=ssx3_player_manager_step_populated(m,&ready);
    if(e!=ERANGE||m->owned_humans[0]!=partial||ready){e=EIO;goto done;}
    e=populated_manager_cancel(f,banks);if(e)goto done;
    if(!ssx3_game_services_character_controller(services,0,0,&native)){e=native?native:EIO;goto done;}
    owned=0;break;
   }
   if(e)goto done;
   if(pass==1&&m->owned_humans[0]){
    struct ssx3_player *p=&m->owned_humans[0]->player;
    if(ready||p->load_state>=7||m->players[0]!=p||m->humans[0]||m->player_count||m->human_count){e=EIO;goto done;}
    if(ssx3_player_human_close(&m->owned_humans[0])!=EBUSY||m->players[0]!=&m->owned_humans[0]->player){e=EIO;goto done;}
    e=populated_manager_cancel(f,banks);if(e)goto done;owned=0;break;
   }
   if(!ready&&active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
  }
  if(pass<2){
   if(m->players[0]||m->owned_humans[0]||m->human_count||m->player_count||m->animation.owner.registry){e=EIO;goto done;}
   continue;
  }
  if(m->human_count!=2||m->player_count!=2||m->tick||!m->owned_humans[0]||!m->owned_humans[1]){e=EIO;goto done;}
  for(unsigned i=0;i<2;i++){
   struct ssx3_player *p=m->players[i];
   if(!p||m->humans[i]!=p||p!=&m->owned_humans[i]->player||p->load_state!=7||p->load_error||
      p->selection_index!=(int)i||p->local_human_index!=(int)i||!p->input||!p->focus_box||!p->metrics||
      p->effect_value_ad0!=2||p->start_delay_ad8!=750||p->effect_value_ad4!=(i?1u:0u)||
      (!i&&p->reset.scalar_acc!=1.0f)){e=EIO;goto done;}
  }
  f->stage="populated 13860 real course input ownership";
  e=ssx3_native_gameplay_open_course_input(&f->game);if(e)goto done;
  if(!ssx3_native_gameplay_course_input_ready(&f->game)){e=EIO;goto done;}
  if(ssx3_player_manager_retire_human(m,0)!=EBUSY){e=EIO;goto done;}
  e=ssx3_native_gameplay_close_course_input(&f->game);if(e)goto done;
  f->stage="populated 13860 retirement";
  for(unsigned i=2;i-->0;){
   for(;;){e=ssx3_player_manager_retire_human(m,i);if(e!=EBUSY)break;
    if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
    e=populated_manager_pump(f,banks);if(e)goto done;
   }
   if(e)goto done;
  }
  e=ssx3_player_manager_close_initialization(m,f->sound->files);if(e)goto done;
  owned=0;ready=0;
 }
 fprintf(stderr,"PLAYER_POPULATED_139C0_PASS native_error_cancel partial_async_cancel admission_guards shared_rules two_real_Humans loaded_reset course_input retirement_reentry component_only\n");
 done:
 if(f->game.course_input){int c=ssx3_native_gameplay_close_course_input(&f->game);if(!e)e=c;}
 if(m->populated_init.stage){int c=populated_manager_cancel(f,banks);if(!e)e=c;}
 if(owned&&!m->populated_init.stage){
  double deadline=active_draw_time()+90.0;
  for(unsigned i=2;i-->0;)while(m->owned_humans[i]){
   int c=ssx3_player_manager_retire_human(m,i);
   if(!m->owned_humans[i]){if(!e)e=c;break;}
   if(c!=EBUSY||active_draw_time()>deadline){if(!e)e=c?c:ETIMEDOUT;break;}
   c=populated_manager_pump(f,banks);if(c){if(!e)e=c;break;}
  }
  if(!m->owned_humans[0]&&!m->owned_humans[1]){
   int c=ssx3_player_manager_close_initialization(m,f->sound->files);if(!e)e=c;
  }
 }
 *rules=previous_rules;f->reset.mode=previous_mode;return e;
}
/* Exercise the live selected BIG before any extracted resource provider. */
static int player_cc370_close(struct player_speech_fixture *f)
{
 double deadline=active_draw_time()+90.0;
 while(f->loader.prefix.game){
  int e=ssx3_gameplay_loader_close(&f->loader);
  if(!f->loader.prefix.game)return e;
  if(e!=EAGAIN&&e!=EBUSY)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  e=active_draw_pump(f);if(e)return e;
 }
 return 0;
}
/* Replace the existing LoadingScreen effect using real file and archive
 * owners from the actual execution task, then retire and restore it. */
struct sound_worker_probe {
 struct ssx3_native_execution_task task;
 struct ssx3_native_sound_context *sound;
 struct ssx3_script_sound_resources resources;
 struct ssx3_native_owned_archive *archive;
 struct ssx3_ui_file file;
 int priority,error,id;
};
static void sound_worker_run(struct ssx3_native_execution_task *task)
{
 struct sound_worker_probe *w=(void *)((char *)task - offsetof(struct sound_worker_probe,task));
 const char *path="data/audio/audio.big|data\\audio\\LoadingScreen.bnk";
 if(!ssx3_ui_lui_file_load(&w->file,w->sound->files,path,w->priority)){
  w->error=w->file.result.native_error?w->file.result.native_error:EIO;goto done;
 }
 w->error=ssx3_native_owned_archive_open(&w->archive,&w->file.bytes,w->file.size);
 if(!ssx3_ui_file_close(&w->file,w->sound->files,w->priority)&&!w->error)
  w->error=w->file.result.native_error?w->file.result.native_error:EIO;
 if(w->error)goto done;
 const struct ssx3_native_archive_node *node=ssx3_native_owned_archive_root(w->archive);
 if(!node||node->collection){w->error=EINVAL;goto done;}
 int native=0;
 if(!ssx3_script_sound_resources_publish(&w->resources,0x21330,w->archive,node,&w->id,&native))
  w->error=native?native:EIO;
done:
 task->native_error=w->error;
}
static int player_sound_worker_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_execution_manager *m=f->game.process->frontend->game_loop->execution;
 struct ssx3_script_sound_effects *effects=&f->sound->inherited.effects;
 if(!m||ssx3_native_execution_manager_pending(m)||effects->count<=13)return EBUSY;
 struct ssx3_script_sound_effect *effect=&effects->states[13];
 if(!effect->file||!effect->file_name||!strstr(effect->file_name,"LoadingScreen.bnk")||effect->state!=1)return ENODATA;
 struct sound_worker_probe w={.task={.run=sound_worker_run},.sound=f->sound,.priority=*f->live_priority,.id=-1};
 int native=0,error=0,submitted=0;
 if(!ssx3_script_sound_resources_open(&w.resources,f->sound->process,13,1,&native))return native?native:EIO;
 if(!ssx3_native_execution_manager_submit(m,&w.task,&native)){error=native?native:EIO;goto done;}
 submitted=1;double deadline=active_draw_time()+180.0;
 while(ssx3_native_execution_manager_pending(m)){
  if(!ssx3_native_execution_manager_service_callback(m,&native)&&!error)error=native?native:EIO;
  int e=active_draw_pump(f);if(e&&!error)error=e;
  if(active_draw_time()>deadline){fprintf(stderr,"Sound worker retained after timeout\n");_Exit(1);}
 }
 if(!error)error=w.error;
 if(!error&&(w.id!=13||!w.resources.entries[0].ready||effect->file||effect->source_archive!=w.archive||effect->state!=1))error=EIO;
done:
 if(w.file.file||w.file.bytes){if(!ssx3_ui_file_close(&w.file,f->sound->files,w.priority)&&!error)error=EIO;}
 if(w.resources.sound&&!ssx3_script_sound_resources_close(&w.resources,&native)){
  fprintf(stderr,"Sound worker resource retained after close failure %d\n",native);_Exit(1);}
 ssx3_native_owned_archive_release(&w.archive);
 if(submitted&&!effect->file&&!effect->source_archive){int loaded=0;
  if(!ssx3_script_sound_effects_attach_file(effects,13,"data/audio/audio.big|data\\audio\\LoadingScreen.bnk",f->sound->files,w.priority,&loaded,&native)&&!error)error=native?native:EIO;
  if(!loaded&&!error)error=ENODATA;
 }
 if(!error)fprintf(stderr,"SOUND_EXECUTION_WORKER_REPLACEMENT_PASS file_archive_actor_retire_restore\n");
 return error;
}
/* A submitted execution task drives the real prefix. Source keeps pumping its
 * callbacks while the task owns all constructor state and file waits. */
struct prefix_worker_probe {
 struct ssx3_native_execution_task task;
 struct ssx3_gameplay_cc990_prefix *prefix;
 atomic_int checkpoint,cancel;
 int stop_at_checkpoint,ready;
};
static int prefix_stream_pending(struct ssx3_grid_world *grid)
{
 if(!grid->stream||!grid->stream_request)return 0;
 int e=pthread_mutex_lock(&grid->stream->lock);if(e)return 0;
 int pending=!grid->stream_request->completed;
 pthread_mutex_unlock(&grid->stream->lock);return pending;
}
static void prefix_worker_run(struct ssx3_native_execution_task *base)
{
 struct prefix_worker_probe *w=(void *)((char *)base - offsetof(struct prefix_worker_probe,task));
 while(!w->ready){
  if(atomic_load_explicit(&w->cancel,memory_order_acquire))return;
  int error=ssx3_gameplay_cc990_prefix_step(w->prefix,&w->ready);
  if(error){base->native_error=error;return;}
  if((w->stop_at_checkpoint==1&&w->prefix->stage>=10)||
     (w->stop_at_checkpoint==2&&w->prefix->course.game&&w->prefix->game->world&&
      prefix_stream_pending(&w->prefix->game->world->parent.grid.world))){
   atomic_store_explicit(&w->checkpoint,1,memory_order_release);
   while(!atomic_load_explicit(&w->cancel,memory_order_acquire)){
    struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
   }
   return;
  }
  if(!w->ready){struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);}
 }
}
static int prefix_worker_retire(struct player_speech_fixture *f)
{
 double deadline=active_draw_time()+90.0;
 while(f->loader.prefix.game){
  int error=ssx3_gameplay_cc990_prefix_close(&f->loader.prefix);
  if(!f->loader.prefix.game)return error;
  if(error!=EAGAIN&&error!=EBUSY)return error;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  error=active_draw_pump(f);if(error)return error;
 }
 return 0;
}
static int player_prefix_worker_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_game_process_context *p=f->game.process;
 struct ssx3_native_execution_manager *manager=p->frontend->game_loop->execution;
 if(!manager){fprintf(stderr,"CC990_WORKER_FAIL phase=manager-missing error=%d\n",EBUSY);return EBUSY;}
 if(ssx3_native_execution_manager_pending(manager)){fprintf(stderr,"CC990_WORKER_FAIL phase=manager-pending error=%d manager=%d\n",EBUSY,ssx3_native_execution_manager_status(manager));return EBUSY;}
 const uint32_t counts[3]={0,2,53},sizes[3]={0x4000,0x8000,0x20000};
 for(unsigned pass=0;pass<3;pass++){
  int error=ssx3_gameplay_cc990_prefix_begin(&f->loader.prefix,&f->game,&f->world,&f->settings,
   f->sound->process,f->script_owner,counts,sizes);
  if(error){fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=begin error=%d manager=%d\n",pass,error,ssx3_native_execution_manager_status(manager));return error;}
  struct prefix_worker_probe worker={.task={.run=prefix_worker_run},.prefix=&f->loader.prefix,.stop_at_checkpoint=pass<2?(int)pass+1:0};
  atomic_init(&worker.checkpoint,0);atomic_init(&worker.cancel,0);
  error=ssx3_gameplay_cc990_prefix_bind_worker(&f->loader.prefix,&worker.task);
  if(error){fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=bind error=%d stage=%u module=%u manager=%d\n",pass,error,f->loader.prefix.stage,f->script_owner->module_stage,ssx3_native_execution_manager_status(manager));int close=prefix_worker_retire(f);if(f->loader.prefix.game){fprintf(stderr,"CC990 prefix retained after close failure %d\n",close);_Exit(1);}return error;}
  int native=0;if(!ssx3_native_execution_manager_submit(manager,&worker.task,&native)){
   error=native?native:EIO;fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=submit error=%d stage=%u module=%u manager=%d\n",pass,error,f->loader.prefix.stage,f->script_owner->module_stage,ssx3_native_execution_manager_status(manager));int close=prefix_worker_retire(f);
   if(f->loader.prefix.game){fprintf(stderr,"CC990 prefix retained after close failure %d\n",close);_Exit(1);}return error;
  }
  double deadline=active_draw_time()+180.0;int requested=0;const char *failure_phase=NULL;
  while(ssx3_native_execution_manager_pending(manager)){
   if(pass<2&&!requested&&atomic_load_explicit(&worker.checkpoint,memory_order_acquire)){
    if(ssx3_gameplay_cc990_prefix_close(&f->loader.prefix)!=EBUSY){error=EIO;failure_phase="active-close";}
    atomic_store_explicit(&worker.cancel,1,memory_order_release);requested=1;
   }
   if(!ssx3_native_execution_manager_service_callback(manager,&native)&&!error){error=native?native:EIO;failure_phase="source-callback";}
   int pump_error=active_draw_pump(f);if(!error&&pump_error){error=pump_error;failure_phase="source-pump";}
   if(error)atomic_store_explicit(&worker.cancel,1,memory_order_release);
   if(active_draw_time()>deadline){atomic_store(&worker.cancel,1);if(!error){error=ETIMEDOUT;failure_phase="timeout";}}
   /* A live task retains this stack. Do not release it on a failed join. */
   if(error&&active_draw_time()>deadline+10.0){fprintf(stderr,"CC990 worker retained after failure %d\n",error);_Exit(1);}
  }
  if(!error&&worker.task.native_error){error=worker.task.native_error;failure_phase="task";}
  if(!error&&((pass<2&&(!requested||worker.ready))||(pass==2&&!worker.ready)))error=EIO;
  if(!error&&pass<2&&ssx3_gameplay_cc990_prefix_join_worker(&f->loader.prefix)!=EBUSY)error=EIO;
  if(!error&&pass==2)error=ssx3_gameplay_cc990_prefix_join_worker(&f->loader.prefix);
  if(error)fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=%s error=%d stage=%u course=%u module=%u task=%d manager=%d checkpoint=%d ready=%d\n",
   pass,failure_phase?failure_phase:"join-or-check",error,f->loader.prefix.stage,f->loader.prefix.course.stage,
   f->script_owner->module_stage,worker.task.native_error,ssx3_native_execution_manager_status(manager),
   atomic_load_explicit(&worker.checkpoint,memory_order_acquire),worker.ready);
  int close=prefix_worker_retire(f);
  if(f->loader.prefix.game){fprintf(stderr,"CC990 prefix retained after close failure %d\n",close);_Exit(1);}
  if(!error&&close){error=close;fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=prefix-retire error=%d manager=%d\n",pass,error,ssx3_native_execution_manager_status(manager));}
  if(error)return error;
  error=ssx3_native_gameplay_owner_close(&f->game);if(error){fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=owner-close error=%d\n",pass,error);return error;}
  error=ssx3_native_gameplay_owner_construct(&f->game);if(error){fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=owner-construct error=%d\n",pass,error);return error;}
  error=ssx3_native_gameplay_owner_publish(&f->game,p);if(error){fprintf(stderr,"CC990_WORKER_FAIL pass=%u phase=owner-publish error=%d\n",pass,error);return error;}
 }
 fprintf(stderr,"CC990_EXECUTION_WORKER_PREFIX_PASS real_resources early_and_stream_cancel join close fresh_lifetimes through_CC370\n");return 0;
}
/* The same execution task owns the prefix and the entire roster continuation.
 * Source only observes mutable loader fields at explicit parked checkpoints or
 * after the execution manager has actually released the task. */
#include "player_script_f3310_pending_probe.inc"
struct roster_worker_probe {
 struct ssx3_native_execution_task task;
 struct ssx3_gameplay_loader *loader;
 atomic_int parked,proceed,cancel;
 int pass,ready,application_error,apc_delivered;
};
static void roster_worker_apc(void *context)
{int *delivered=context;++*delivered;}
static void roster_worker_run(struct ssx3_native_execution_task *base)
{
 struct roster_worker_probe *w=(void *)((char *)base - offsetof(struct roster_worker_probe,task));
 struct ssx3_native_execution_manager *manager=w->loader->prefix.worker_manager;
 struct ssx3_native_actor *actor=ssx3_native_execution_manager_task_actor(manager,base);int native=0;
 if(!actor||!ssx3_native_actor_is_current(actor)||
    !ssx3_native_actor_queue_apc(actor,roster_worker_apc,&w->apc_delivered,&native)||
    !ssx3_native_actor_delay_zero(actor,&native)||w->apc_delivered!=1){base->native_error=native?native:EIO;return;}
 atomic_store_explicit(&w->parked,1,memory_order_release);
 while(!atomic_load_explicit(&w->proceed,memory_order_acquire)){
  if(atomic_load_explicit(&w->cancel,memory_order_acquire))return;
  struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
 }
 while(!w->ready&&!atomic_load_explicit(&w->cancel,memory_order_acquire)){
  int error=w->pass>=3?ssx3_gameplay_loader_step(w->loader,&w->ready):
   ssx3_gameplay_loader_step_roster(w->loader,&w->ready);
  if(error){
   if(w->pass==0&&error==ERANGE){
    int again=1,latched=ssx3_gameplay_loader_step_roster(w->loader,&again);
    struct ssx3_player_manager *m=w->loader->prefix.game->players;
    if(latched==ERANGE&&!again&&!w->ready&&w->loader->error==ERANGE&&m&&m->owned_humans[0]&&
       m->players[0]==&m->owned_humans[0]->player&&!m->player_count&&!m->human_count){
     w->application_error=error;return;
    }
    base->native_error=EIO;return;
   }
   base->native_error=error;return;
  }
  if(w->pass==1&&w->loader->prefix.game->players&&
     w->loader->prefix.game->players->owned_humans[0]){
   struct ssx3_player_manager *m=w->loader->prefix.game->players;
   struct ssx3_player *p=&m->owned_humans[0]->player;
   if(w->ready||p->load_state>=7||m->players[0]!=p||m->humans[0]||m->player_count||m->human_count){base->native_error=EIO;return;}
   atomic_store_explicit(&w->parked,2,memory_order_release);
   while(!atomic_load_explicit(&w->cancel,memory_order_acquire)){
    struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
   }
   return;
  }
  if(w->pass==3&&w->loader->stage==5){
   if(w->ready){base->native_error=EIO;return;}
   atomic_store_explicit(&w->parked,3,memory_order_release);
   while(!atomic_load_explicit(&w->cancel,memory_order_acquire)){
    struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
   }
   return;
  }
  if(!w->ready){struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);}
 }
}
static int player_roster_worker_probe(struct player_speech_fixture *f,
 struct ssx3_native_game_action_owner *actions)
{
 struct ssx3_native_game_process_context *process=f->game.process;
 struct ssx3_native_execution_manager *manager=process->frontend->game_loop->execution;
 struct ssx3_game_services_owner *services=f->inputs.services;
 struct ssx3_frontend_rules *rules=&process->frontend->frontend_rules,previous_rules=*rules;
 const uint32_t counts[3]={0,2,53},sizes[3]={0x4000,0x8000,0x20000};
 int error=0,native=0,controller_changed=0;
 if(!manager||ssx3_native_execution_manager_pending(manager))return EBUSY;
 ssx3_frontend_rules_clear(rules);
 ssx3_frontend_rules_set(rules,2,750);ssx3_frontend_rules_set(rules,3,1);
 ssx3_frontend_rules_set(rules,6,1);ssx3_frontend_rules_set(rules,7,1);ssx3_frontend_rules_set(rules,8,1);
 for(int pass=0;pass<5&&!error;pass++){
  if(pass==0){if(!ssx3_game_services_character_controller(services,0,-1,&native)){error=native?native:EIO;break;}controller_changed=1;}
  error=ssx3_gameplay_loader_begin(&f->loader,&f->game,&f->world,&f->settings,&f->inputs,&f->animation,actions,f->live_priority,counts,sizes);
  if(error)break;
  struct roster_worker_probe worker={.task={.run=roster_worker_run},.loader=&f->loader,.pass=pass};
  atomic_init(&worker.parked,0);atomic_init(&worker.proceed,0);atomic_init(&worker.cancel,0);
  error=ssx3_gameplay_loader_bind_worker(&f->loader,&worker.task);
  if(!error&&!ssx3_native_execution_manager_submit(manager,&worker.task,&native))error=native?native:EIO;
  int submitted=!error,checked=0,cancelled=0;
  double deadline=active_draw_time()+180.0;
  while(submitted&&ssx3_native_execution_manager_pending(manager)){
   int parked=atomic_load_explicit(&worker.parked,memory_order_acquire);
   if(parked==1&&!checked){
    struct ssx3_gameplay_loader before=f->loader;int ready=1;
    if(ssx3_native_execution_manager_task_actor(manager,&worker.task)||worker.apc_delivered!=1||
       ssx3_gameplay_loader_close(&f->loader)!=EBUSY||memcmp(&before,&f->loader,sizeof before)||
       (pass>=3?ssx3_gameplay_loader_step(&f->loader,&ready):
        ssx3_gameplay_loader_step_roster(&f->loader,&ready))!=EPERM||ready||
       (pass>=3?ssx3_gameplay_loader_join_worker(&f->loader):
        ssx3_gameplay_loader_join_roster_worker(&f->loader))!=EBUSY)error=EIO;
    checked=1;atomic_store_explicit(&worker.proceed,1,memory_order_release);
   }
   if(parked==2&&!cancelled){cancelled=1;atomic_store_explicit(&worker.cancel,1,memory_order_release);}
   if(parked==3&&!cancelled){
    struct ssx3_gameplay_loader before=f->loader;int32_t texture=-1;
    if(f->loader.stage!=5||f->loader.post_menu.stage||f->game.post_menu||
       !f->game.views||!ssx3_native_gameplay_menu_ready(&f->game)||
       ssx3_native_gameplay_menu_texture(&f->game,&texture)||texture<0||
       !ssx3_renderer_texture_selector_present(f->world.render->renderer,texture)||
       !f->world.render->renderer->textures.entry[texture]->source_name||
       strcmp(f->world.render->renderer->textures.entry[texture]->source_name,"menu")||
       ssx3_gameplay_loader_close(&f->loader)!=EBUSY||memcmp(&before,&f->loader,sizeof before)||
       ssx3_gameplay_loader_join_worker(&f->loader)!=EBUSY)error=EIO;
    cancelled=1;atomic_store_explicit(&worker.cancel,1,memory_order_release);
   }
   if(!ssx3_native_execution_manager_service_callback(manager,&native)&&!error)error=native?native:EIO;
   int pump=active_draw_pump(f);if(pump&&!error)error=pump;
   if(active_draw_time()>deadline&&!error)error=ETIMEDOUT;
   if(error)atomic_store_explicit(&worker.cancel,1,memory_order_release);
   if(error&&active_draw_time()>deadline+10.0){fprintf(stderr,"Roster worker retained after failure %d\n",error);_Exit(1);}
  }
  if(!error&&worker.task.native_error)error=worker.task.native_error;
  if(!error&&(!checked||(pass==0&&(worker.application_error!=ERANGE||worker.ready))||
     ((pass==1||pass==3)&&(!cancelled||worker.ready))||
     ((pass==2||pass==4)&&!worker.ready)))error=EIO;
  if(!error&&pass==2){
   struct ssx3_player_manager *m=f->game.players;
   if(f->loader.stage!=4||f->loader.roster.stage!=10||f->game.roster!=&f->loader.roster||
      f->game.menu||f->game.post_menu||f->loader.post_menu.stage||
      !m||m->player_count!=2||m->human_count!=2||!f->game.replay||
      !f->game.replay->recording_initialized||f->game.replay->frames.frame_count!=10||
      !ssx3_native_gameplay_course_input_ready(&f->game)||
      f->world.parent.grid.world.track_manager!=m||process->ai_paths.manager!=m)error=EIO;
   for(unsigned i=0;!error&&i<2;i++){
    struct ssx3_player *p=m->players[i];
    if(!p||!m->owned_humans[i]||p!=&m->owned_humans[i]->player||m->humans[i]!=p||
       p->load_state!=7||p->load_error||p->selection_index!=(int)i||p->local_human_index!=(int)i||
       !p->input||!p->focus_box||!p->metrics||p->effect_value_ad0!=2||p->start_delay_ad8!=750||
       p->effect_value_ad4!=(i?1u:0u)||(!i&&p->reset.scalar_acc!=1.0f))error=EIO;
   }
   if(!error)error=ssx3_gameplay_loader_join_roster_worker(&f->loader);
  }
  if(!error&&pass==4){
   struct ssx3_player_manager *m=f->game.players;
   struct ssx3_native_script_runtime *script=f->script_owner;
   struct ssx3_script_channel *ch=&script->course.channels[0];
   if(f->loader.stage!=7||f->loader.post_menu.stage!=15||f->loader.post_menu.initial_phase_stage!=4||
      f->game.loading_prefix!=&f->loader.prefix||f->game.roster!=&f->loader.roster||
      f->game.post_menu!=&f->loader.post_menu||process->published_game_module!=&f->game||
      f->game.state_service.current_present||f->game.state_service.phase_pending||
      !f->game.state_service.phase_present||f->game.state_service.phase!=10||
      f->game.state_service.pending!=10||f->game.state_service.pending_argument||
      f->sound->world_start.load_stage!=11||!f->game.ui||!f->loader.post_menu.ui_owner||
      !f->loader.post_menu.ui_owner->hud.hud||
      f->game.ui->textures!=&f->loader.post_menu.ui_owner->textures||
      !ssx3_final_managers_owned(&f->loader.post_menu)||
      !m||m->player_count!=2||m->human_count!=2||!f->game.replay||
      !f->game.replay->recording_initialized||f->game.replay->frames.frame_count!=10||
      f->game.replay->state!=10||!ssx3_native_gameplay_course_input_ready(&f->game)||
      f->world.parent.grid.world.track_manager!=m||process->ai_paths.manager!=m||
      f->game.course_phase.script!=script||f->game.course_phase.state!=5||
      f->game.course_phase.entry_stage!=6||f->game.course_phase.ticks<5||script->phase_borrowers!=1||
      strcmp(script->course.section,"ARA1")||ch->state!=2||ch->field_b4!=1||ch->queue_read>=5)error=EIO;
   for(unsigned i=0;!error&&i<2;i++){
    struct ssx3_player *p=m->players[i];
    if(!p||!m->owned_humans[i]||p!=&m->owned_humans[i]->player||m->humans[i]!=p||
       p->load_state!=7||p->load_error||p->selection_index!=(int)i||p->local_human_index!=(int)i||
       !p->input||!p->focus_box||!p->metrics)error=EIO;
   }
   if(!error){
    struct ssx3_script_channel_item *first=&ch->queue[ch->queue_read];
    struct ssx3_script_channel_item *next=&ch->queue[(ch->queue_read+1)%5];
    if(first->filter_group!=4||next->filter_group!=5||first->handle<0||first->handle>=16||
       next->handle<0||next->handle>=16)error=EIO;
    else{
     struct ssx3_native_script_context *a=&script->contexts[first->handle],*b=&script->contexts[next->handle];
     if(a->source_state!=2||b->source_state!=2||!a->task||!b->task||a->started||b->started||
        (a->source_slot!=89&&a->source_slot!=96)||b->source_slot!=73||
        !a->task->program_owner||!b->task->program_owner||
        a->task->program_owner->asset.resource_id!=(uint32_t)a->source_slot||
        b->task->program_owner->asset.resource_id!=73)error=EIO;
     else{unsigned found=0;for(unsigned i=2;i<10;i++)
      if(script->archives->slots[i].number==a->source_slot&&script->archives->slots[i].publication)++found;
      if(found!=1)error=EIO;}
    }
   }
   if(!error)error=ssx3_gameplay_loader_join_worker(&f->loader);
   if(!error){f->stage="F3310 real asynchronous context pass";error=player_script_f3310_pending(f);}
  }
  if(controller_changed){if(!ssx3_game_services_character_controller(services,0,0,&native)&&!error)error=native?native:EIO;controller_changed=0;}
  if(error){struct ssx3_player_manager *m=f->game.players;
   fprintf(stderr,"ROSTER_WORKER_FAIL pass=%d error=%d task=%d app=%d loader=%u prefix=%u course=%u roster=%u populated=%u human_load=%d post_menu=%u initial_phase=%u sound_load=%u manager=%d\n",
    pass,error,worker.task.native_error,worker.application_error,f->loader.stage,f->loader.prefix.stage,
    f->loader.prefix.course.stage,f->loader.roster.stage,m?m->populated_init.stage:0,
    m&&m->owned_humans[0]?m->owned_humans[0]->player.load_state:-1,
    f->loader.post_menu.stage,f->loader.post_menu.initial_phase_stage,f->sound->world_start.load_stage,
    ssx3_native_execution_manager_status(manager));}
  int close=player_cc370_close(f);
  if(f->loader.prefix.game){fprintf(stderr,"Roster loader retained after close failure %d\n",close);_Exit(1);}
  if(!error&&close)error=close;
  if(error){fprintf(stderr,"ROSTER_WORKER_FAIL pass=%d error=%d task=%d app=%d stage=%u manager=%d\n",pass,error,worker.task.native_error,worker.application_error,f->loader.stage,ssx3_native_execution_manager_status(manager));break;}
  error=ssx3_native_gameplay_owner_close(&f->game);
  if(!error)error=ssx3_native_gameplay_owner_construct(&f->game);
  if(!error)error=ssx3_native_gameplay_owner_publish(&f->game,process);
 }
 if(controller_changed&&!ssx3_game_services_character_controller(services,0,0,&native)&&!error)error=native?native:EIO;
 *rules=previous_rules;
 if(!error)fprintf(stderr,"ROSTER_EXECUTION_WORKER_PASS expected_error partial_Human_cancel two_loaded_Humans replay course_input MenuSys_cancel full_CD2CE fresh_lifetimes\n");
 return error;
}
/* Exercise the real kind-9 operation before CC370. Snapshot the full
 * Source ID and reverse tables, not only the selected Player's records. */
static int player_equipment_prepare_probe(struct ssx3_game_services_owner *services,
 struct ssx3_character_process *characters,struct ssx3_gameplay_loader *loader)
{
 if(!services||!characters||!characters->catalog||characters->profiles_initialized!=30)return EINVAL;
 struct snapshot {size_t count,reverse_count;int16_t ids[0x20d];uint16_t flags[0x20d];int16_t *reverse;} before[30]={{0}};
 int error=0,native=0;struct ssx3_bolt_catalog *catalog=characters->catalog;
 size_t original_records=catalog->record_count,auxiliary=catalog->auxiliary_count[1];
 struct source_key {int8_t mode;int16_t id;} *keys=NULL;
 struct ssx3_bolt_auxiliary *relations=NULL;
 if(!original_records||!catalog->strings||!catalog->details||!catalog->records)return ENODATA;
 keys=malloc(original_records*sizeof *keys);relations=auxiliary?malloc(auxiliary*sizeof *relations):NULL;
 if(!keys||(auxiliary&&!relations)){error=ENOMEM;goto done;}
 for(size_t i=0;i<original_records;i++)keys[i]=(struct source_key){catalog->details[i].mode,catalog->records[i].equipment_id};
 if(auxiliary)memcpy(relations,catalog->auxiliary[1],auxiliary*sizeof *relations);
 for(unsigned i=0;i<30;i++){
  struct ssx3_bolt_equipment *equipment=&characters->profiles[i/10][i%10].equipment;
  if(!equipment->admitted||equipment->count>0x20d||!equipment->reverse){error=EINVAL;goto done;}
  before[i].count=equipment->count;before[i].reverse_count=equipment->reverse_count;
  /* entries is a fixed 0x20d array; successful 59700/open initializes
   * every identifier slot. Only the first count flag words participate. */
  for(size_t j=0;j<0x20d;j++)before[i].ids[j]=equipment->entries[j].identifier;
  for(size_t j=0;j<equipment->count;j++)before[i].flags[j]=equipment->entries[j].attributes;
  before[i].reverse=malloc(equipment->reverse_count*sizeof *equipment->reverse);
  if(equipment->reverse_count&&!before[i].reverse){error=ENOMEM;goto done;}
  if(equipment->reverse_count)memcpy(before[i].reverse,equipment->reverse,equipment->reverse_count*sizeof *equipment->reverse);
 }
 if(loader){int ready=0;error=ssx3_gameplay_loader_step(loader,&ready);
  if(error)goto done;if(ready||loader->prefix.stage!=10){error=EIO;goto done;}
 }else if(!ssx3_game_services_prepare_game_equipment(services,&native)){error=native?native:EIO;goto done;}
 if(!catalog->loaded||!catalog->record_count||catalog->record_count>original_records||
    catalog->auxiliary_count[1]!=auxiliary||catalog->auxiliary_count[0]||catalog->auxiliary_count[2]){error=EIO;goto done;}
 for(unsigned i=0;i<30;i++){
  struct ssx3_bolt_equipment *equipment=&characters->profiles[i/10][i%10].equipment;
  if(!equipment->admitted||equipment->catalog!=catalog||equipment->count!=before[i].count||
     equipment->reverse_count!=before[i].reverse_count||
     memcmp(equipment->reverse,before[i].reverse,equipment->reverse_count*sizeof *equipment->reverse)){error=EIO;goto done;}
  for(size_t j=0;j<0x20d;j++)if(equipment->entries[j].identifier!=before[i].ids[j]){error=EIO;goto done;}
  for(size_t j=0;j<equipment->count;j++){
   uint16_t now=equipment->entries[j].attributes,old=before[i].flags[j];
   if(((now^old)&~0x10u)||((old&4u)&&!(now&0x10u))){error=EIO;goto done;}
  }
  if(equipment->reverse_count<=4||equipment->reverse[4]<0||
     !(equipment->entries[equipment->reverse[4]].attributes&0x10u)){error=EIO;goto done;}
  struct ssx3_bolt_span relations=catalog->auxiliary_modes[1][i%10];
  for(size_t j=0;j<relations.count;j++){
   const struct ssx3_bolt_auxiliary *r=&catalog->auxiliary[1][relations.first+j];
   if(r->identifier<0)continue;
   if(r->relation<0||(size_t)r->relation>=equipment->reverse_count||
      (size_t)r->identifier>=equipment->reverse_count){error=EIO;goto done;}
   int from=equipment->reverse[r->relation],to=equipment->reverse[r->identifier];
   if(from<0||to<0||(size_t)from>=equipment->count||(size_t)to>=equipment->count){error=EIO;goto done;}
   if((before[i].flags[from]&4u)&&!(equipment->entries[to].attributes&0x10u)){error=EIO;goto done;}
  }
 }
 if(auxiliary&&memcmp(relations,catalog->auxiliary[1],auxiliary*sizeof *relations)){error=EIO;goto done;}
 size_t cursor=0;
 for(size_t i=0;i<catalog->record_count;i++){
  const struct ssx3_bolt_detail *d=&catalog->details[i];
  while(cursor<original_records&&(keys[cursor].mode!=d->mode||keys[cursor].id!=catalog->records[i].equipment_id))++cursor;
  if(cursor==original_records||d->names[7]||(d->flags&0x80u)){error=EIO;goto done;}
  ++cursor;
 }
 fprintf(stderr,"EQUIPMENT_PREPARE_PASS profiles=30 source_ids=retained records=%zu/%zu auxiliary=%zu\n",
  catalog->record_count,original_records,auxiliary);
done:
 for(unsigned i=0;i<30;i++)free(before[i].reverse);free(keys);free(relations);return error;
}

/* Exercise the real D4CF0/FB930 ARA1 queue and its authored durations.
 * All queue selections, callbacks, effects and retirement come from the port.
 * Real renderer/file/audio pumping continues at the existing process rate. */
static int player_script_channel_frames(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_script_runtime *r=f->script_owner;struct ssx3_script_channel *ch=&r->course.channels[0];
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow_marshaled(f->inputs.services,&characters,&data);if(e)return e;
 struct ssx3_script_selection_services services={.players=f->game.players,.characters=characters,
  .service_data=data,.render=f->world.render,.sound=f->sound};
 size_t focus=f->game.players->focus->count;
 struct hud47_ready_observation hud_ready={.previous=-1};
 const int observe_hud=getenv("SSX3_NATIVE_TEST_HUD47_READY")!=NULL;
 for(unsigned cycle=0;cycle<2;cycle++){
  hud_ready=(struct hud47_ready_observation){.previous=-1};
  f->stage="real channel FC0C0 prepared-context frame";
  e=ssx3_script_course_frame(r,&services);if(e)return e;
  if(ch->state!=2||ch->field_b4!=1||atomic_load(&r->execution_phase)!=2)return EIO;
  struct ssx3_script_channel_item *head=&ch->queue[ch->queue_read];
  struct ssx3_native_script_context *first=&r->contexts[head->handle];
  int32_t original=first->source_slot;
  if(original!=89&&original!=96)return EIO;
  uint32_t used=r->index.entries[original].key,next_used=r->index.entries[73].key;
  f->stage="real channel FA1A0 start and natural FC0C0 progression";
  e=ssx3_script_course_play(r,0,0,0,&services);if(e)return e;
  if(ch->state!=3||!first->started||first->source_state!=3||atomic_load(&r->execution_phase)!=0)return EIO;
  unsigned frames=0;double deadline=active_draw_time()+30.0,next_frame=active_draw_time();
  while(ch->state){
   e=ssx3_script_course_frame(r,&services);++frames;
   if(!e)e=ssx3_native_gameplay_viewport_frame(&f->game);
   if(!e&&f->game.transition[0])e=ssx3_transition_manager_update_plain(f->game.transition[0],f->game.process);
   if(e){
    struct ssx3_script_channel_item *item=&ch->queue[ch->queue_read];
    struct ssx3_native_script_context *c=item->handle>=0&&item->handle<16?&r->contexts[item->handle]:NULL;
    fprintf(stderr,"SCRIPT_CHANNEL_STOP error=%d cycle=%u frames=%u head=%d state=%d pause=%d next=%d transition=%u resume=%u count=%d\n",e,cycle,frames,c?c->source_slot:-1,ch->state,ch->field_bc,ch->field_b4,ch->flag_b,ch->playing,ch->field_b0);
    if(c&&c->task)for(size_t i=0;i<c->task->scope_count;i++)fprintf(stderr,"SCRIPT_CHANNEL_SCOPE index=%zu key=%u ready=%u error=%d\n",i,
     c->task->scopes[i].current_command->observer_key,c->task->scopes[i].ready,c->task->scopes[i].values.native_error);
    int close=ssx3_script_course_cancel_channel(r,0);if(close)fprintf(stderr,"SCRIPT_CHANNEL_CANCEL error=%d\n",close);
    return e;
   }
   if(observe_hud){e=hud47_ready_observe(f,banks,&hud_ready);if(e)return e;}
   e=populated_manager_pump(f,banks);if(e)return e;
   if(active_draw_time()>deadline||frames>1200)return ETIMEDOUT;
   next_frame+=1.0/60.0;
   while(active_draw_time()<next_frame){
    e=active_draw_pump(f);if(e)return e;
    struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL))return errno;
   }
  }
  if(observe_hud){
   fprintf(stderr,"HUD47_READY_OBSERVED cycle=%u positive=%u resets=%u rollovers=%u phase=%d channel=%d timer=%g\n",
    cycle,hud_ready.positive,hud_ready.resets,hud_ready.rollovers,atomic_load(&r->execution_phase),ch->state,(double)hud_ready.previous);
   if(!hud_ready.positive||!hud_ready.rollovers||!hud_ready.resets||
      (getenv("SSX3_NATIVE_TEST_HUD47_READY_GPU")&&!hud_ready.drawn))return ENODATA;
  }
  if(frames<420||r->index.entries[original].key!=used+1u||r->index.entries[73].key!=next_used+1u||
     ch->queue_read!=ch->queue_write||ch->queue_full||r->course.frame_error||
     atomic_load(&r->execution_phase)!=2||atomic_load(&r->input_gate)||
     f->game.players->focus->count!=focus)return EIO;
  for(unsigned i=0;i<16;i++)if(r->contexts[i].active)return EBUSY;
  fprintf(stderr,"SCRIPT_CHANNEL_NATURAL_PASS cycle=%u original=%d successor=73 frames=%u Focus_retired=1\n",cycle,original,frames);
  f->stage="real channel FB930 reload and reuse";
  e=ssx3_script_course_enqueue_session(r,f->game.process->game_mode.selection.session);if(e)return e;
  e=ssx3_script_course_activate(r,0,&services);if(e)return e;
  deadline=active_draw_time()+30.0;
  for(;;){struct ssx3_native_file_result result={0};int32_t state=0;int native=0;
   if(!ssx3_script_course_channel_state(r,0,&state,&result,&native))return native?native:EIO;
   int ready=state==2;
   for(unsigned i=0;i<16;i++)if(r->contexts[i].active&&r->contexts[i].source_state==1)ready=0;
   if(ready)break;
   if(active_draw_time()>deadline)return ETIMEDOUT;
   e=populated_manager_pump(f,banks);if(e)return e;
  }
 }
 if(observe_hud)fprintf(stderr,"HUD47_READY_NATURAL_PASS genuine_ARA1_channel_original_89_or_96_to73 F8D10_A7170_UI_real_clock positive_reset_rollover_two_channel_cycles_one_HUD_lifetime_no_physical_input_claim\n");
 fprintf(stderr,"SCRIPT_CHANNEL_LIFECYCLE_PASS actual_ARA1_producer FA1A0_FC0C0 natural_89_or_96_to_73 callbacks Focus_HUD_viewport retirement_reload_reuse no_physical_skip_claim\n");
 return 0;
}
static int player_script_channel_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 if(!getenv("SSX3_NATIVE_TEST_HUD47_READY"))return player_script_channel_frames(f,banks);
 struct ssx3_native_gameplay_state *g=&f->game;
 int e=0,map_owned=0,actor_owned=0;
 if(!f->world_scripts.map_process){e=ssx3_wscript_bind_map(&f->world_scripts,&f->world.maps);if(e)return e;map_owned=1;}
 if(!g->actor_registry){e=ssx3_native_gameplay_open_actor_registry(g);actor_owned=g->actor_registry!=NULL;if(e)goto done;}
 if(!g->actor_registry->script_loan){if(!actor_owned){e=ENODATA;goto done;}e=ssx3_native_gameplay_bind_actor_script(g,&f->world_scripts);if(e)goto done;}
 else if(g->actor_registry->script_loan!=&f->world_scripts){e=EBUSY;goto done;}
 e=player_script_channel_frames(f,banks);
done:
 if(e){double deadline=active_draw_time()+15;
  for(;;){int x=ssx3_script_course_cancel_channel(f->script_owner,0);
   if(!x||(x!=EBUSY&&x!=EAGAIN))break;
   if(active_draw_time()>deadline)break;x=active_draw_pump(f);if(x)break;
  }
 }
 if(actor_owned){int x=ssx3_native_gameplay_close_actor_registry(g);if(!e)e=x;}
 if(map_owned){int x=ssx3_wscript_unbind_map(&f->world_scripts);if(!e)e=x;}
 return e;
}
static int production_rejection_abort_error;
static int production_rejection_verify(struct ssx3_native_game_process_context *p,unsigned cycle,int failure)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;struct ssx3_native_sound_context *sound=p->frontend->audio?p->frontend->audio->owner:NULL;
 if(failure!=EINVAL||!g||!sound||!sound->process||!sound->process->world_audio||!sound->events.event_groups)return failure?failure:ENODATA;
 if(p->game_mode.selection.session!=1||p->game_mode.selection.category!=3||p->game_mode.selection.event!=2||p->game_mode.selection.base!=2||
    !g->players||g->players->human_count!=2||!g->views||g->views->camera_count!=2)return ENODATA;
 struct ssx3_world_audio_process *w=sound->process->world_audio;if(atomic_exchange_explicit(&w->operation_active,1,memory_order_acquire))return EBUSY;
 int found=0;struct ssx3_world_audio_triggers *owner=w->published;
 if(owner&&owner->instances&&sound->events.event_groups->count==1&&sound->world_frame_error==EINVAL&&sound->inherited.context.depth>=0){
  for(unsigned i=0;i<40;i++){struct ssx3_world_audio_instance *v=&owner->instances[i];
   if(v->active&&v->grouped&&v->property_listener==1&&v->group_launch_phase==1&&v->group_launch_error==EINVAL&&v->group_context_pushed&&
      v->sound_handle<0&&v->property_object&&v->property_source&&v->property_source==g->property_caches&&v->property_source->audio_borrows){found=1;break;}}
 }
 atomic_store_explicit(&w->operation_active,0,memory_order_release);
 if(!found)return ENODATA;
 fprintf(stderr,"HUD47_GROUP_REJECTION_SEEN cycle=%u actual_group_add_EINVAL_one_group_listener1_pushed_context\n",cycle);fflush(stderr);return 0;
}
static int production_rejection_reselect(struct ssx3_native_game_process_context *p)
{
 struct ssx3_game_services_owner *services=p->frontend->services;int native=0,matched=0;
 if(!ssx3_game_services_mode_session(services,1,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_category(services,3,&matched,&native)||!matched)return native?native:ENODATA;
 if(!ssx3_game_services_mode_event(services,2,&matched,&native)||!matched)return native?native:ENODATA;
 ssx3_game_mode_selection_set_base(&p->game_mode.selection,2);
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;return 0;
}
static int production_rejection_retired(struct ssx3_native_game_process_context *p,unsigned cycle,int result)
{
 struct ssx3_native_sound_context *sound=p->frontend->audio?p->frontend->audio->owner:NULL;
 if(result!=EINVAL||production_rejection_abort_error!=EINVAL||p->gameplay||p->published_game_module||p->frontend->game_loop->current||!sound||!sound->process||!sound->process->world_audio)return EIO;
 if(sound->world_frame_error||sound->inherited.context.depth!=-1)return EBUSY;
 struct ssx3_world_audio_process *w=sound->process->world_audio;if(atomic_exchange_explicit(&w->operation_active,1,memory_order_acquire))return EBUSY;
 int error=0;struct ssx3_world_audio_triggers *owner=w->published;
 if(w->tick_active||w->retirement_error)error=EBUSY;
 if(owner&&owner->instances)for(unsigned i=0;i<40;i++){struct ssx3_world_audio_instance *v=&owner->instances[i];
  if(v->property_source||v->property_object||v->group_context_pushed||v->group_launch_phase||v->group_launch_error||v->group_retiring){error=EBUSY;break;}}
 atomic_store_explicit(&w->operation_active,0,memory_order_release);if(error)return error;
 fprintf(stderr,"HUD47_GROUP_REJECTION_ABORT_PASS cycle=%u actual_consumed_module_error=%d context_depth=%d World_cache_and_audio_loans_retired\n",cycle,result,sound->inherited.context.depth);return 0;
}
static int production_module_constructor_probe(struct player_speech_fixture *);
static int player_script_publication_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_native_script_runtime *r=f->script_owner;
 struct ssx3_gameplay_course_phase *phase=&g->course_phase;
 struct ssx3_native_file_result result={0};
 const char *stage="owner admission";
 int e=0,native=0,acquired=0;unsigned polls=0;
 if(!g->process||!g->process->frontend||!g->process->frontend->services||!g->course||!g->players||!g->replay||
    !r||r!=g->script_channels||!r->archives||!r->archives->channel||!r->course.channels_constructed||
    !r->course.animations||!r->course.sounds||!r->course.source_key||
    phase->script||r->phase_borrowers||r->index.count<=148||!r->index.slots||r->index.slots[148].object||r->index.slots[73].object||
    r->course.filter_operation||r->course.filter_bytes||r->course.archive_finishing||r->archives->pending||*r->course.source_key!=10){e=ENODATA;goto report;}
 stage="idle publication";
 if(!ssx3_script_course_publish_frame(r,&result,&native)){e=native?native:EIO;goto report;}
 if(r->archives->pending||r->course.filter_operation||*r->course.source_key!=10){e=EIO;goto report;}
 fprintf(stderr,"SCRIPT_PUBLICATION_IDLE_PASS actual_zero_pending_before_course_entry no_publication_or_key_mutation\n");
 stage="phase acquire";e=ssx3_gameplay_course_phase_acquire(g,phase);if(e)goto report;acquired=1;
 stage="phase entry";e=ssx3_gameplay_course_phase_enter(g,phase);if(e)goto report;
 stage="pending request admission";
 if(!r->course.filter_operation||!r->archives->slots[1].operation||!r->archives->pending){e=ENODATA;goto report;}
 stage="parent retirement refusal";
 if(ssx3_native_script_runtime_close(r,&native)||native!=EBUSY){e=EIO;goto report;}
 stage="pending request retention";
 if(!r->course.filter_operation||!r->archives->slots[1].operation||!r->archives->pending||phase->script!=r){e=EIO;goto report;}
 stage="worker publication";double deadline=active_draw_time()+30.0;
 while(!e&&(r->course.filter_operation||r->course.filter_bytes||r->course.archive_finishing||r->archives->pending)){
  ++polls;if(!ssx3_script_course_publish_frame(r,&result,&native))e=native?native:EIO;
  if(!e&&(r->course.filter_operation||r->archives->pending))e=active_draw_pump(f);
  if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;
 }
 if(e)goto report;
 stage="ARA1 published owners";
 if(strcmp(r->course.section,"ARA1")||r->course.group_count!=28||!r->course.groups||r->course.groups[4].count!=2||r->course.groups[5].count!=1||
    !r->archives->slots[1].archive||!r->archives->slots[1].publication||!r->index.slots[73].object||
    r->index.slots[73].object->asset.resource_id!=73||r->index.slots[73].object->asset.source_key!=1||
    r->index.slots[73].object->asset.archive!=r->archives->slots[1].archive||*r->course.source_key!=10){e=EIO;goto report;}
 stage="published idle";
 if(!ssx3_script_course_publish_frame(r,&result,&native)){e=native?native:EIO;goto report;}
 fprintf(stderr,"SCRIPT_PUBLICATION_FRAME_PASS pending_parent_retire_ebusy real_filter_and_archive publication_idle_noop source_key_restored\n");
 report:
 if(e){
  struct ssx3_native_script_archive_slot *slot=r&&r->archives?&r->archives->slots[1]:NULL;
  struct ssx3_native_script_object *program=r&&r->index.slots&&r->index.count>73?r->index.slots[73].object:NULL;
  fprintf(stderr,"SCRIPT_PUBLICATION_STOP stage=%s error=%d native=%d file_status=%d file_error=%d polls=%u phase_entry=%u phase_loan=%d borrowers=%u section=%s filter=%d filter_bytes=%zu groups=%zu group4=%zu group5=%zu slot_op=%d slot_archive=%d slot_publication=%d pending=%u finishing=%u source=%d program73=%d program73_id=%u program73_key=%u program73_archive_match=%d\n",
   stage,e,native,result.status,result.native_error,polls,phase->entry_stage,phase->script!=NULL,r?r->phase_borrowers:0,
   r?r->course.section:"",r&&r->course.filter_operation!=NULL,r?r->course.filter_size:0,r?r->course.group_count:0,
   r&&r->course.groups&&r->course.group_count>4?r->course.groups[4].count:0,
   r&&r->course.groups&&r->course.group_count>5?r->course.groups[5].count:0,
   slot&&slot->operation!=NULL,slot&&slot->archive!=NULL,slot&&slot->publication!=NULL,r&&r->archives?r->archives->pending:0,
   r?r->course.archive_finishing:0,r&&r->course.source_key?*r->course.source_key:-1,program!=NULL,
   program?program->asset.resource_id:0,program?program->asset.source_key:0,program&&slot&&program->asset.archive==slot->archive);
 }
 if(acquired&&phase->script){
  double close_deadline=active_draw_time()+30.0;
  while(phase->script){
   int close=ssx3_gameplay_course_phase_leave(g,phase);
   if(!close)break;
   if(close!=EBUSY&&close!=EAGAIN){if(!e)e=close;break;}
   if(active_draw_time()>close_deadline){if(!e)e=ETIMEDOUT;break;}
   int pump=active_draw_pump(f);if(pump){if(!e)e=pump;break;}
  }
  if(phase->script)fprintf(stderr,"SCRIPT_PUBLICATION_RETAINED error=%d stage=%u leaving=%u pending=%u finishing=%u\n",e,phase->entry_stage,phase->leaving,r->archives->pending,r->course.archive_finishing);
 }
 if(!e&&(phase->script||r->phase_borrowers||r->course.filter_operation||r->archives->slots[1].operation||
    r->archives->slots[1].publication||r->index.slots[73].object||*r->course.source_key!=10)){
  fprintf(stderr,"SCRIPT_PUBLICATION_RETIRE_STOP loan=%d borrowers=%u filter=%d slot_op=%d publication=%d program73=%d source=%d\n",
   phase->script!=NULL,r->phase_borrowers,r->course.filter_operation!=NULL,r->archives->slots[1].operation!=NULL,
   r->archives->slots[1].publication!=NULL,r->index.slots[73].object!=NULL,*r->course.source_key);e=EIO;
 }
 if(!e)fprintf(stderr,"SCRIPT_PUBLICATION_RETIRE_PASS real_D4090_course_archive_and_phase_loan_released next_loader_entry_reuses_owner\n");
 return e;
}
static int player_cc370_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 struct ssx3_native_game_action_owner *actions)
{
 struct ssx3_native_game_process_context *process=f->game.process;
 struct ssx3_game_services_owner *services=process->frontend->services;
 const uint32_t counts[3]={0,2,53},sizes[3]={0x4000,0x8000,0x20000};
 struct ssx3_game_mode_selection *selection=&process->game_mode.selection;
 int32_t saved=selection->course,saved_session=selection->session,saved_category=selection->category,saved_event=selection->event;
 int32_t saved_base=selection->base,saved_variant=selection->variant,ports[2]={0,0};
 int e=0,native=0,changed=0,mode_changed=0,ports_saved=0,selected=0;
 /* The earlier extracted component has already retired its real Players
  * and World, but its process singleton is still loaded. Perform CC705's
  * actual retirement before entering a fresh CC370 lifetime. */
 e=ssx3_ai_paths_close(&process->ai_paths);
 if(e){fprintf(stderr,"CC370_FAILURE error=%d stage=previous-track-retirement manager=%d borrowers=%u replacing=%u\n",e,process->ai_paths.manager!=NULL,process->ai_paths.world_borrowers,process->ai_paths.replacing);return e;}
 if(!process->game_mode.event_selected){fprintf(stderr,"CC370_FAILURE error=%d stage=normal-map-selection\n",ENOTSUP);return ENOTSUP;}
 const struct ssx3_frontend_map_event *trick_event=NULL;
 if(getenv("SSX3_NATIVE_TEST_HUD47_TRICK_OBSERVE")||getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")){
  if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION")||getenv("SSX3_NATIVE_TEST_HUD47_GROUP_REJECT"))return EINVAL;
  trick_event=&process->game_mode.map_catalog.second[2];
  if(trick_event->id!=11||trick_event->mode!=3||trick_event->argument!=2||
     strcmp(process->game_mode.map_catalog.course_section[trick_event->id],"BHP1"))return ENODATA;
 }
 if(!ssx3_game_services_mode_course(services,trick_event?trick_event->id:0,&native))return native?native:EIO;changed=1;
 /* Mode and controller producers run before CC370, so World and roster
  * consume one live selection for the entire original caller sequence. */
 int map_fixture=getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION")!=NULL;
 int two_human_fixture=!map_fixture&&getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")!=NULL;
 if(two_human_fixture&&!getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10"))fprintf(stderr,"HUD47_PRODUCTION_MODE_SETUP prior_session=%d prior_category=%d prior_variant=%d prepared=%u target_session=2 category_enabled=%u\n",selection->session,selection->category,selection->variant,process->game_mode.prepared,selection->title?selection->title->category_enabled[2][3]:0);
 mode_changed=1;
 if(!ssx3_game_services_mode_session(services,getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")?0:two_human_fixture?2:1,&native)){e=native?native:EIO;goto done;}
 if(!ssx3_game_services_mode_category(services,getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")?4:trick_event?trick_event->mode:map_fixture?4:3,&selected,&native)||!selected){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_mode_event(services,getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")?12:trick_event?trick_event->argument:map_fixture?12:2,&selected,&native)||!selected){
  e=native?native:ENODATA;
  fprintf(stderr,"CC370_FAILURE error=%d stage=mode-event category=%d event=%d catalog=%d matched=%d\n",
   e,selection->category,selection->event,selection->title->event_category[map_fixture?12:2],selected);goto done;
 }
 if(!process->game_mode.manager){e=ssx3_native_game_process_open_game_modes(process);if(e)goto done;}
 if(!map_fixture){e=ssx3_game_mode_selection_set_variant(selection,0);if(e)goto done;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10"))ssx3_game_mode_selection_set_base(selection,1);
  else if(!two_human_fixture)ssx3_game_mode_selection_set_base(selection,2);}
 if(getenv("SSX3_NATIVE_TEST_HUD47_GROUP_REJECT")){
  if(map_fixture){e=EINVAL;goto done;}
  if(!ssx3_game_services_mode_session(services,1,&native)||!ssx3_game_services_mode_category(services,3,&selected,&native)||!selected||
     !ssx3_game_services_mode_event(services,2,&selected,&native)||!selected){e=native?native:ENODATA;goto done;}
  ssx3_game_mode_selection_set_base(selection,2);
 }
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto done;}
 if(trick_event)fprintf(stderr,"HUD47_TRICK_VENUE course=%d category=%d event=%d section=%s descriptor_second2\n",selection->course,selection->category,selection->event,process->game_mode.map_catalog.course_section[selection->course]);
 if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10"))fprintf(stderr,"REPLAY41_RESULTS_SETUP session=%d category=%d event=%d humans=%d\n",selection->session,selection->category,selection->event,selection->base);
 unsigned fixture_humans=(unsigned)selection->base;
 if(fixture_humans<1||fixture_humans>2){e=ENOTSUP;goto done;}
 for(unsigned i=0;i<fixture_humans;i++){
  if(!ssx3_game_services_active_controller(services,i,&ports[i],&native)){e=native?native:EIO;goto done;}
  ++ports_saved;if(!ssx3_game_services_character_controller(services,i,(int32_t)i,&native)){e=native?native:EIO;goto done;}
 }
 for(unsigned i=0;i<fixture_humans;i++){
  struct ssx3_player_load_list list={0};struct ssx3_player_asset_paths paths={0};
  e=ssx3_player_load_list_open(&list,f->inputs.characters,i);if(e)goto done;
  e=ssx3_player_asset_paths_prepare(&paths,&list);
  if(!e&&(!list.count||!paths.model_count))e=ENODATA;
  ssx3_player_load_list_close(&list);if(e)goto done;
 }
 if((getenv("SSX3_NATIVE_TEST_LOADER30")||(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")||getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")))){
  e=production_module_constructor_probe(f);goto done;
 }
 if(!getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")){
  e=player_prefix_worker_probe(f);
  if(!e)e=player_roster_worker_probe(f,actions);
  if(!e)e=production_module_constructor_probe(f);
 }
 if(!e)e=ssx3_gameplay_loader_begin(&f->loader,&f->game,&f->world,&f->settings,&f->inputs,&f->animation,actions,f->live_priority,counts,sizes);
 if(!e&&ssx3_gameplay_loader_begin(&f->loader,&f->game,&f->world,&f->settings,&f->inputs,&f->animation,actions,f->live_priority,counts,sizes)!=EBUSY)e=EIO;
 if(!e)e=player_equipment_prepare_probe(services,f->inputs.characters,&f->loader);
 if(!e&&(f->loader.prefix.stage!=10||!f->game.player_world||!f->game.debug_font||!f->game.script_channels||
    f->game.world||f->game.process_registry_owned||f->game.stream_pause))e=EIO;
 {int close=player_cc370_close(f);if(!e)e=close;}
 if(!e&&(f->loader.prefix.game||f->game.player_world||f->game.script_channels||f->game.debug_font||process->effect_buckets.opened))e=EIO;
 if(!e)e=ssx3_native_gameplay_owner_close(&f->game);
 if(!e)e=ssx3_native_gameplay_owner_construct(&f->game);
 if(!e)e=ssx3_native_gameplay_owner_publish(&f->game,process);
 if(!e)fprintf(stderr,"CC990_PARTIAL_PREFIX_CANCEL_PASS actual_Script_Nash_DebugFont_equipment_retired fresh_GameModule\n");
 for(unsigned pass=getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")?3u:0u;pass<4&&!e;pass++){
  int ready=0,saw_request=0;double deadline=active_draw_time()+180.0;
  e=ssx3_gameplay_loader_begin(&f->loader,&f->game,&f->world,&f->settings,&f->inputs,&f->animation,actions,f->live_priority,counts,sizes);
  if(!e)e=player_equipment_prepare_probe(services,f->inputs.characters,&f->loader);
  if(e){fprintf(stderr,"CC990_PREFIX_FAILURE error=%d stage=%u pass=%u\n",e,f->loader.prefix.stage,pass);break;}
  while(!e&&!ready){
   e=ssx3_gameplay_loader_step(&f->loader,&ready);
   if(f->world.parent.grid.world.stream_request)saw_request=1;
   if(e||(pass==0&&saw_request))break;
   if(f->loader.stage==2)break;
   if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
   if(!ready)e=active_draw_pump(f);
  }
  if(!e&&(!saw_request||(pass>0&&(f->loader.stage!=2||!f->game.course||
    f->game.course->mapping.selection!=0||!f->world.parent.grid.world.stream_pacing->enabled||
    !f->game.fog||!f->game.lens||!f->game.effect_settings||
    !f->world.render->lens_enabled||!f->world.render->renderer->frame_tail_callback))))e=EIO;
  if(!e&&pass>0){
   struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
   int32_t category=f->game.course->mapping.section_by_name[0];
   if(category<0||(size_t)category>=grid->descriptor.section_count)e=ENODATA;
   else{size_t group=grid->descriptor.sections[category].group_index;
    if(group>=grid->descriptor.group_count||grid->scheduler.groups[group].state!=3||
       !grid->world.groups[group].count)e=ENODATA;}
  }
  if(!e&&pass>0){
   /* Consume the installed constructor-default LensFX hook through the real
    * renderer frame. This is no claim of an active gameplay/effect frame. */
   ssx3_native_renderer_frame(f->world.render->renderer,banks);
   if(ssx3_renderer_has_error(f->world.render->renderer))e=f->world.render->renderer->native_error?f->world.render->renderer->native_error:EIO;
  }
  if(!e&&pass>0){
   if(!e&&pass==1&&!ssx3_game_services_character_controller(services,0,-1,&native))e=native?native:EIO;
   int roster_ready=0;
   if(!e)e=ssx3_gameplay_loader_step(&f->loader,&roster_ready);
   if(!e&&(roster_ready||f->loader.stage!=3))e=EIO;
   if(!e)f->reset=f->loader.reset; /* Existing pumps use the live renderer. */
   int observed_cancel=0;double roster_deadline=active_draw_time()+180.0;
   while(!e&&f->loader.stage!=4){
    e=ssx3_gameplay_loader_step(&f->loader,&roster_ready);
    if(pass==1&&e){
     int again=0;int latched=ssx3_gameplay_loader_step(&f->loader,&again);
     if(e!=ERANGE||latched!=ERANGE||again||!f->game.players||!f->game.players->owned_humans[0])e=EIO;
     else {e=0;observed_cancel=1;}break;
    }
    if(!e&&pass==2&&f->game.players&&f->game.players->owned_humans[0]){
     if(roster_ready||f->game.players->owned_humans[0]->player.load_state>=7)e=EIO;
     else observed_cancel=1;break;
    }
    if(!e&&f->loader.stage!=4){if(active_draw_time()>roster_deadline){e=ETIMEDOUT;break;}e=populated_manager_pump(f,banks);}
   }
   if(!e&&pass<3&&!observed_cancel)e=EIO;
   if(!e&&pass==3&&(!f->game.replay||!f->game.replay->recording_initialized||f->game.replay->frames.frame_count!=10||
      !f->game.players||f->game.players->human_count!=2||!ssx3_native_gameplay_course_input_ready(&f->game)||
      f->world.parent.grid.world.track_manager!=f->game.players||process->ai_paths.manager!=f->game.players))e=EIO;
   if(!e&&pass==3){
    int again=0;if(ssx3_gameplay_cc990_roster_step(&f->loader.roster,&again)||!again||
      ssx3_gameplay_cc370_close(&f->loader.prefix.course)!=EBUSY||ssx3_gameplay_cc990_roster_retire_effects(&f->loader.roster)!=EBUSY||
      ssx3_native_gameplay_close_players(&f->game)!=EBUSY||
      ssx3_native_gameplay_close_replay(&f->game)!=EBUSY)e=EIO;
   }
   if(!e&&pass==3){
    {int pending=0;e=ssx3_gameplay_loader_step(&f->loader,&pending);if(!e&&(pending||f->loader.stage!=5))e=EIO;}
    if(!e){float action=0.0f;int32_t texture=-1;
     e=ssx3_native_gameplay_menu_input(&f->game,62,&action);
     if(!e)e=ssx3_native_gameplay_menu_texture(&f->game,&texture);
     if(!e&&(!f->game.views||!f->game.menu||texture<0||
        !ssx3_renderer_texture_selector_present(f->world.render->renderer,texture)||
        !f->world.render->renderer->textures.entry[texture]->source_name||
        strcmp(f->world.render->renderer->textures.entry[texture]->source_name,"menu")||
        ssx3_native_gameplay_open_menu_component(&f->game,&f->script_owner->observers,actions)!=EBUSY||
        ssx3_native_gameplay_close_views(&f->game)!=EBUSY||
        ssx3_native_gameplay_close_debug_font(&f->game)!=EBUSY))e=EIO;
    }
   }
   if(!e&&pass==3&&!f->game.timer)e=ENODATA;
   if(!e&&pass==3&&getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")&&getenv("SSX3_NATIVE_TEST_SCRIPT_PUBLICATION")){
    f->stage="real course filter and archive publication before post-menu phase";e=player_script_publication_probe(f);
   }
   if(!e&&pass==3){
    int ready=0;e=ssx3_gameplay_loader_step(&f->loader,&ready);
    if(!e&&(ready||f->loader.stage!=6))e=EIO;
    double phase_deadline=active_draw_time()+180.0;
    while(!e&&!ready){
     e=ssx3_gameplay_loader_step(&f->loader,&ready);
     if(!e&&!ready){if(active_draw_time()>phase_deadline)e=ETIMEDOUT;
      else e=populated_manager_pump(f,banks);}
    }
    int font_error=0,locale_error=0;
    if(!e){int again=0;
     if(!ready||f->loader.stage!=7||ssx3_gameplay_loader_step(&f->loader,&again)||!again||
        f->game.loading_prefix!=&f->loader.prefix||f->game.roster!=&f->loader.roster||
        f->game.post_menu!=&f->loader.post_menu)e=EIO;
    }
    if(!e){
     struct ssx3_native_script_runtime *script=f->script_owner;
     struct ssx3_script_channel *ch=&script->course.channels[0];
     if(strcmp(script->course.section,"ARA1")||ch->state!=2||ch->field_b4!=1||ch->queue_read>=5)e=EIO;
     if(!e){
      struct ssx3_script_channel_item *first=&ch->queue[ch->queue_read];
      struct ssx3_script_channel_item *next=&ch->queue[(ch->queue_read+1)%5];
      if(first->filter_group!=4||next->filter_group!=5||first->handle<0||first->handle>=16||next->handle<0||next->handle>=16)e=EIO;
      else{
       struct ssx3_native_script_context *a=&script->contexts[first->handle],*b=&script->contexts[next->handle];
       if(a->source_state!=2||b->source_state!=2||!a->task||!b->task||a->started||b->started||
          (a->source_slot!=89&&a->source_slot!=96)||b->source_slot!=73||
          !a->task->program_owner||!b->task->program_owner||
          a->task->program_owner->asset.resource_id!=(uint32_t)a->source_slot||
          b->task->program_owner->asset.resource_id!=73)e=EIO;
       else{
        unsigned found=0;for(unsigned i=2;i<10;i++)if(script->archives->slots[i].number==a->source_slot&&script->archives->slots[i].publication)++found;
        if(found!=1)e=EIO;
       }
      }
     }
     if(!e)fprintf(stderr,"SCRIPT_ARA1_PREFETCH_PASS actual_group4_89_or_96_numbered_archive group5_73_course_archive two_loaded_contexts no_frames\n");
     if(!e&&getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME"))e=player_script_channel_probe(f,banks);
    }
    if(!e){
     struct ssx3_final_effect_process *effects=&process->final_effects;
     if(!ssx3_final_managers_owned(&f->loader.post_menu)||!effects->path_initialized||
        effects->detail_current!=effects->detail_storage||process->avalanche.definition_count||
        ssx3_final_ai_close(&f->loader.post_menu)!=EBUSY||ssx3_final_visual_close(&f->loader.post_menu)!=EBUSY||
        ssx3_final_stats_close(&f->loader.post_menu)!=EBUSY)e=EIO;
     for(unsigned i=0;!e&&i<256;i++)if(process->avalanche.definition_lookup[i])e=EIO;
     for(unsigned i=0;!e&&i<2080;i++){
      const struct ssx3_final_effect_record *r=&effects->ai_records[i];
      uint32_t red=i<2048?((i&1u)?255u:0u):255u;
      uint32_t blue=i<2048?red:0u;
      if(r->field_00||r->field_04||r->field_08!=1.0f||r->field_0c||
         r->field_10!=red||r->field_14!=red||r->field_18!=blue||r->field_1c!=255)e=EIO;
     }
     for(unsigned i=0;!e&&i<8;i++){
      const struct ssx3_final_effect_record *r=&effects->path_records[i];
      if(r->field_00||r->field_04||r->field_08!=1.0f||r->field_0c||
         r->field_10!=effects->path_source_0||r->field_14!=effects->path_source_1||
         r->field_18!=effects->path_color_0||r->field_1c!=effects->path_color_1)e=EIO;
     }
     struct ssx3_game_effect_draw_context draw={.gameplay=&f->game,
      .renderer=f->world.render->renderer,.banks=banks};
     if(!e&&(ssx3_game_effect_bucket_draw(&process->effect_buckets,3,&draw)!=ENOTSUP||
        ssx3_game_effect_bucket_draw(&process->effect_buckets,6,&draw)!=ENOTSUP))e=EIO;
    }
    if(!e&&(!ready||process->published_game_module!=&f->game||
       f->game.state_service.current_present||f->game.state_service.phase_pending||
       !f->game.state_service.phase_present||f->game.state_service.phase!=10||
       f->game.state_service.pending!=10||f->game.state_service.pending_argument||
       f->game.course_phase.script!=f->script_owner||f->game.course_phase.state!=5||
       f->game.course_phase.entry_stage!=6||f->game.course_phase.ticks<5||
       f->script_owner->phase_borrowers!=1||f->game.replay->state!=10||
       !f->game.snowfall||!f->game.surface_effects||!f->game.viewport_effect||
       !f->game.transition[0]||!f->game.transition[1]||!f->game.splash.splash[0]||!f->game.splash.splash[1]||
       f->game.field_a8||atomic_load(&process->frontend->game_loop->transition.target)!=99.0f||
       !f->game.ui||!f->loader.post_menu.ui_owner||!f->loader.post_menu.ui_owner->hud.hud||
       f->game.ui->textures!=&f->loader.post_menu.ui_owner->textures||!f->game.ui->sound||
       f->game.ui->input!=f->loader.post_menu.ui_owner->input||
       f->game.ui->locale!=process->frontend->locale||f->game.ui->fonts!=process->frontend->fonts||
       !f->sound->events.event_groups||!f->sound->events.crowd.complete||f->sound->world_buffer_stage!=2||
       ssx3_gameplay_hud_ui_close(f->loader.post_menu.ui_owner)!=EBUSY||
       ssx3_native_process_fonts_close(process->frontend,&font_error)||font_error!=EBUSY||
       ssx3_native_process_locale_close(process->frontend,&locale_error)||locale_error!=EBUSY||
       !f->loader.post_menu.ui_owner->game||f->game.ui!=f->loader.post_menu.ui_owner->hud.hud->context.engine||
       ssx3_native_gameplay_close_menu_component(&f->game)!=EBUSY||
       ssx3_gameplay_cc990_roster_retire_children(&f->loader.roster)!=EBUSY||
       ssx3_gameplay_post_menu_begin(&f->loader.post_menu,&f->loader.roster,f->sound,&f->script_owner->observers)!=EBUSY))e=EIO;
   }
   if(!e&&pass==3){
    /* Component CA830 call after the real CD20C prefix; final manager
     * constructors and the outer virtual dispatch remain independently open. */
    struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
    struct ssx3_grid_object *sample=NULL;uint32_t before=0;
    for(size_t i=0;!sample&&i<grid->descriptor.section_count;i++){
     if(grid->sections.sections[i].state!=5&&grid->sections.sections[i].state!=6)continue;
     struct ssx3_world_resource_collection *c=grid->world.categories[i];if(!c)continue;
     int count=grid->descriptor.sections[i].resource_counts[3];
     for(int j=0;j<count;j++)if(c->slots[3][j].object){sample=c->slots[3][j].object;before=sample->draw.lighting_subject.flags;break;}
    }
    int ready=0,script_ready=0,canceled=0,cancel_pending=0;if(!sample)e=ENODATA;
    double activation_deadline=active_draw_time()+180.0;
    while(!e&&!ready){
     if(cancel_pending){
      e=ssx3_native_gameplay_abort_activation(&f->game);
      if(e==EBUSY&&f->game.activation.stage)e=0;
      else if(!e){cancel_pending=0;canceled=1;}
     }else{
      e=ssx3_native_gameplay_activate(&f->game,&ready);
      if(e==EBUSY&&!f->game.activation.error){
       e=0;
       /* Cancel only a genuinely outstanding 10C110 operation. */
       if(!canceled&&f->sound->gameplay_query_start.stage)cancel_pending=1;
      }
     }
     if(!e&&!ready){if(active_draw_time()>activation_deadline)e=ETIMEDOUT;
      else e=populated_manager_pump(f,banks);}
    }
    if(!e){uint32_t high=before&0xffff0000u,bits=high|0x20000u;
     uint32_t expected=high|(bits>>16)|((bits&0x80000000u)?0xffff0000u:0u);
     const uint16_t *actual_text=NULL;int text_error=0;
     struct ssx3_ui_locale *locale=process->frontend->locale;
     if(!locale||locale->language!=0||locale->disabled||!locale->slots[0]||
        !ssx3_ui_locale_lookup(locale,ssx3_ui_name_id("kT_ovrcmnloading"),&actual_text,&text_error)||
        actual_text!=f->game.timer->text.text||f->game.timer->text.slot!=locale->slots[0]||
        sample->draw.lighting_subject.flags!=expected||sample->spatial.kind!=expected||
        !f->game.timer->text.locale||!f->game.timer->text.text||
        !f->game.timer->font.entry||!f->game.timer->font.font||
        f->game.timer->flags||f->game.timer->elapsed!=0.0f||
        atomic_load(&f->script_owner->input_gate)||
        ssx3_script_course_input_ready(f->script_owner,&script_ready)||!script_ready||
        !f->sound->gameplay_queries||!f->world.render->globals.environment.fog_enabled||
        process->debug_enable_30a5ec!=1||process->debug_enable_30a674!=1)e=EIO;
    }
    if(!e)fprintf(stderr,"GAMEPLAY_CA830_COMPONENT_PASS real_locale_font_World_objects_Sound_10C110 cancellation=%d initial_phase_and_final_managers outer_dispatch_open\n",canceled);
    int first=e;
    while(f->game.activation.stage){int x=ssx3_native_gameplay_abort_activation(&f->game);
     if(!f->game.activation.stage){if(!first)first=x;break;}
     if(x!=EBUSY&&x!=EAGAIN){if(!first)first=x?x:EIO;break;}
     if(active_draw_time()>activation_deadline){if(!first)first=ETIMEDOUT;break;}
     x=populated_manager_pump(f,banks);if(x){if(!first)first=x;break;}
    }
    if(!f->game.activation.stage&&!f->sound->gameplay_query_start.stage&&f->sound->gameplay_queries){
     int x=player_state3_sound_retire(f);if(!first)first=x;
     x=ssx3_sound_gameplay_queries_close(f->sound);if(!first)first=x;
    }
    e=first;
   }
   if(e&&f->loader.post_menu.game)fprintf(stderr,
    "CC990_JOIN_STOP error=%d post=%u/%d initial=%u phase=%d entry=%u update=%u ticks=%u script_entry=%u activation=%u/%d Sound=%u/%d\n",
    e,f->loader.post_menu.stage,f->loader.post_menu.error,f->loader.post_menu.initial_phase_stage,
    f->game.course_phase.state,f->game.course_phase.entry_stage,f->game.course_phase.update_stage,
    f->game.course_phase.ticks,f->script_owner->course.entry_stage,
    f->game.activation.stage,f->game.activation.error,
    f->sound->gameplay_query_start.stage,f->sound->gameplay_query_start.error);
   if(pass==1&&!ssx3_game_services_character_controller(services,0,0,&native)&&!e)e=native?native:EIO;
  }
  /* Failure-only capture before retirement consumes the real Script owners. */
  if(e&&f->script_owner){
   struct ssx3_native_script_runtime *r=f->script_owner;struct ssx3_script_course *c=&r->course;
   struct ssx3_script_channel *ch=&c->channels[0];
   fprintf(stderr,"CC370_SCRIPT_FAILURE error=%d section=%s path=%s groups=%zu group4=%zu group5=%zu entry=%u finishing=%u channel_state=%d read=%u write=%u full=%u slot1_op=%d slot1_archive=%d slot1_publication=%d pending=%u source_key=%d\n",
    e,c->section,c->filter_path,c->group_count,c->group_count>4?c->groups[4].count:0,
    c->group_count>5?c->groups[5].count:0,c->entry_stage,(unsigned)c->archive_finishing,
    ch->state,ch->queue_read,ch->queue_write,ch->queue_full,
    r->archives&&r->archives->slots[1].operation!=NULL,r->archives&&r->archives->slots[1].archive!=NULL,
    r->archives&&r->archives->slots[1].publication!=NULL,r->archives?r->archives->pending:0,
    c->source_key?*c->source_key:-1);
   if(ch->queue_read<5&&ch->queue_write<5){
    uint32_t q=ch->queue_read;unsigned full=ch->queue_full;
    while(q!=ch->queue_write||full){struct ssx3_script_channel_item *item=&ch->queue[q];
     fprintf(stderr,"CC370_SCRIPT_QUEUE slot=%u group=%d task=%d control=%d handle=%d\n",q,item->filter_group,item->task,item->control,item->handle);
     q=(q+1)%5;full=0;
    }
   }
  }
  /* Capture the actual in-flight record before real retirement clears it. */
  struct ssx3_grid_world *stream=&f->world.parent.grid.world;
  unsigned failed_stage=f->loader.prefix.course.stage,failed_kind=stream->record_kind;
  unsigned failed_header=stream->header_used,failed_admitted=stream->record_admitted;
  size_t failed_group=stream->stream_group,failed_read=stream->record_read,failed_size=stream->record_size;
  uint32_t failed_selector=stream->record_selector,failed_remaining=stream->records_remaining;
  int failed_stream_error=stream->stream_error,failed_request=stream->stream_request!=NULL,failed_world=stream->world!=NULL;
  {int close=player_cc370_close(f);if(!e)e=close;}
  if(!e&&pass==3&&!f->loader.prefix.course.game){
   for(unsigned i=0;i<16;i++)if(f->script_owner->contexts[i].active)e=EBUSY;
   for(unsigned i=2;i<10;i++)if(f->script_owner->archives->slots[i].operation||
      f->script_owner->archives->slots[i].archive||f->script_owner->archives->slots[i].publication)e=EBUSY;
   if(!e)fprintf(stderr,"SCRIPT_ARA1_RETIRE_PASS both_contexts_and_numbered_archive_retired\n");
  }
  if(!e&&pass==3&&(f->loader.post_menu.game||f->sound->world_start.load_stage||
     f->sound->world_start.retire_stage||f->sound->events.event_groups||f->sound->world_buffer_stage||
     f->script_owner->phase_borrowers||f->script_owner->course.groups||
     f->script_owner->archives->slots[1].publication))e=EIO;
  if(!e&&pass==3)fprintf(stderr,"CC990_POST_MENU_PASS real_OV_UI_and_initial_course_phase_loop pending_state10 Script_retained_through_World Sound_retired_after_World three_real_bucket_managers_constructed_and_retired active_frames_unsupported\n");
  if(e&&failed_world)fprintf(stderr,"CC370_FAILURE error=%d stage=%u pass=%u group=%zu kind=%u selector=%u pending=%d header=%u admitted=%u read=%zu size=%zu remaining=%u stream_error=%d\n",
   e,failed_stage,pass,failed_group,failed_kind,failed_selector,failed_request,
   failed_header,failed_admitted,failed_read,failed_size,failed_remaining,failed_stream_error);
  else if(e)fprintf(stderr,"CC370_FAILURE error=%d stage=%u pass=%u stream=not-created\n",e,failed_stage,pass);
  if(f->loader.prefix.course.game)break;
  if(!e&&pass>0&&(f->sound->process->world->lens_enabled||
    f->sound->process->world->renderer->frame_tail_callback||
    f->sound->process->world->player_effects.constructed))e=EBUSY;
  if(!e&&pass==3)fprintf(stderr,"CC370_CCD60_PASS selected_BAM full_World real_Replay_FX_two_Humans_input_recording split_retirement no_outer_dispatch\n");
  if(!e&&pass<3){
   e=ssx3_native_gameplay_owner_close(&f->game);
   if(!e)e=ssx3_native_gameplay_owner_construct(&f->game);
   if(!e)e=ssx3_native_gameplay_owner_publish(&f->game,process);
  }
 }
 done:
 if(f->loader.prefix.game){int close=player_cc370_close(f);if(!e)e=close;}
 if(mode_changed){int accepted=0;
  if(!ssx3_game_services_mode_session(services,saved_session,&native)&&!e)e=native?native:EIO;
  if(!ssx3_game_services_mode_category(services,saved_category,&accepted,&native)&&!e)e=native?native:EIO;
  if(!accepted&&!e)e=ENODATA;
  if(!ssx3_game_services_mode_event(services,saved_event,&accepted,&native)&&!e)e=native?native:EIO;
  ssx3_game_mode_selection_set_base(selection,saved_base);
  int c=ssx3_game_mode_selection_set_variant(selection,saved_variant);if(c!=ERANGE&&c&&!e)e=c;
  if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)&&!e)e=native?native:EIO;
 }
 for(int i=ports_saved;i-->0;)if(!ssx3_game_services_character_controller(services,(unsigned)i,ports[i],&native)&&!e)e=native?native:EIO;
 if(changed&&!ssx3_game_services_mode_course(services,saved,&native)&&!e)e=native?native:EIO;
 return e;
}
/* The retained input timer, renderer, GameStart and Source owners drive the
 * actual D7D40 -> UI -> production module sequence. No completion or fade
 * value is supplied by this fixture. */
/* Exercise real CAC00/CC650 virtuals after the actual loop reaches its
 * first unfinished frame. There is no game-clock or Source-counter injection. */
static int production_module_normal_stop(struct ssx3_native_game_process_context *p)
{
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_native_game_state *state=loop->current;
 struct ssx3_native_gameplay_state *g=p->gameplay;
 if(!ssx3_native_production_game_module_is(state)||!g||!g->post_menu||!g->timer||
    !g->post_menu->sound||!g->post_menu->sound->gameplay_queries||g->activation.stage||
    !g->activation_texture_marks||loop->mode!=0||!g->timer->text.text||!g->timer->font.font||
    !g->world||!g->world->render||!g->world->render->globals.environment.fog_enabled||
    p->debug_enable_30a5ec!=1||p->debug_enable_30a674!=1)return EIO;
 struct ssx3_native_sound_context *sound=g->post_menu->sound;
 unsigned module_loans=sound->process->module_borrowers;
 struct ssx3_deferred_owner *deferred=&p->frontend->renderer_owner->world->deferred;
 unsigned deferred_index=deferred->current;
 if(!module_loans)return EIO;
 struct ssx3_native_game_state_result r=state->ops->ready(state);
 if(r.native_error||!r.value||g->timer->text.text||g->timer->font.font||g->timer->flags||
    g->timer->elapsed!=0.0f||p->debug_enable_30a5c4||p->debug_enable_30a5ec||p->debug_enable_30a674){
  fprintf(stderr,"PRODUCTION_MODULE_READY_FAIL error=%d value=%u stream=%d timer=%d script=%d renderer=%d font=%d text=%d debug=%d/%d/%d\n",
   r.native_error,r.value,g->stream_pause!=NULL,g->timer!=NULL,g->script_channels!=NULL,
   p->frontend->renderer!=NULL,g->timer->font.font!=NULL,g->timer->text.text!=NULL,
   p->debug_enable_30a5c4,p->debug_enable_30a5ec,p->debug_enable_30a674);
  return r.native_error?r.native_error:EIO;
 }
 /* The actual void virtual owns its native wait. Every returned native
  * error, including EBUSY/EAGAIN, is a failure rather than fixture progress. */
 r=state->ops->stop(state);if(r.native_error){
  struct ssx3_gameplay_cc990_prefix *prefix=g->loading_prefix;
  fprintf(stderr,"PRODUCTION_MODULE_STOP_FAIL error=%d close=%u early=%u course=%u post=%u parents=factory%d/renderer%d/map%d map_ready=%u views=%d/%d/%d world=%d players=%d runtime=%u pin=%d sound=%u/%d reset=%u/%d bank=%u/%d deferred=%u/%u\n",
   r.native_error,prefix?prefix->close_stage:0,prefix?prefix->early_stage:0,prefix?prefix->course.stage:0,
   g->post_menu?g->post_menu->retire_stage:0,p->frontend->services!=NULL,p->frontend->renderer_owner!=NULL,
   p->map_textures!=NULL,p->map_textures?p->map_textures->initialized:0,g->views!=NULL,
   g->views&&g->views->controllers[0],g->views&&g->views->controllers[1],g->world!=NULL,g->players!=NULL,
   g->module_runtime_unpublished,p->module_owner==state,sound->gameplay_retire.stage,sound->gameplay_retire.error,
   sound->gameplay_reset.stage,sound->gameplay_reset.error,sound->world_start.retire_stage,sound->world_start.retire_error,
   deferred->current,deferred->draining);
  return r.native_error;
 }
 if(p->module_owner!=state||g->loading_prefix||g->world||g->players||g->post_menu||g->script_channels||
    g->activation_texture_marks||p->gameplay||!g->module_runtime_unpublished||
    sound->gameplay_queries||sound->gameplay_retire.stage||sound->gameplay_reset.stage||
    sound->world_start.load_stage||sound->world_start.retire_stage||
    sound->process->module_borrowers!=module_loans||p->camera.frame_stack_index||loop->draw_policy||
    deferred->draining||deferred->current!=deferred_index||
    p->scene_settings.layers||p->scene_settings.queries)return EIO;
 for(unsigned i=0;i<64;i++)if(sound->inherited.monitors[i].mode)return EIO;
 for(unsigned i=0;i<4;i++)if(deferred->bucket[i])return EIO;
 /* A consumed stop does not replay the Source prelude or release the module's
  * independent parent loan; its real destructor performs that last transfer. */
 r=state->ops->stop(state);if(r.native_error)return r.native_error;
 r=state->ops->ready(state);if(r.native_error!=EBUSY||r.value)return EIO;
 int native=0;struct ssx3_game_services_owner *factory=p->frontend->services;
 if(ssx3_game_services_close(&p->frontend->services,&native)||native!=EBUSY||p->frontend->services!=factory)return EIO;
 struct ssx3_map_textures *maps=p->map_textures;
 if(!maps||ssx3_native_game_process_close_map_textures(p)!=EBUSY||p->map_textures!=maps)return EIO;
 r=state->ops->destroy(state);if(!r.consumed)return r.native_error?r.native_error:EIO;
 loop->current=NULL;
 if(r.native_error)return r.native_error;
 if(p->module_owner||p->published_game_module||p->gameplay||sound->process->module_borrowers!=module_loans-1)return EIO;
 return 0;
}
struct production_activation_cancel {
 struct ssx3_native_game_process_context *process;
 struct ssx3_native_game_state *requested_module;
 unsigned requested,observed_pending,observed_binding,during_sound,sound_stage,query_stage,child_stage,constructing,manager_loans,callbacks,activation_callbacks,stop_refused;uint32_t observed_tick;
 int error;
};
static uint32_t production_activation_cancel_tick(void *context,uint32_t argument,uint32_t lateness)
{
 (void)argument;(void)lateness;struct production_activation_cancel *c=context;
 ++c->callbacks;
 if(c->requested||c->error)return 0;
 struct ssx3_native_game_loop *loop=c->process->frontend->game_loop;
 struct ssx3_native_game_state *state=c->process->module_owner;
 struct ssx3_native_gameplay_state *g=c->process->gameplay;
 if(!ssx3_native_production_game_module_is(state)||!g||g->module_parent!=state)return 0;
 if(c->during_sound){
  if(ssx3_native_execution_manager_pending(loop->execution)||!g->loading_prefix||
     g->loading_prefix->worker_task||g->loading_prefix->worker_manager||g->activation.stage!=10||
     !g->activation.sound||!g->activation.sound->gameplay_query_start.stage)return 0;
  struct ssx3_native_sound_context *sound=g->activation.sound;
  ++c->activation_callbacks;
  if(!sound->countdown_one.stage&&!sound->gameplay_begin_tail.stage)return 0;
  c->sound_stage=g->activation.stage;c->query_stage=sound->gameplay_query_start.stage;
  c->child_stage=sound->countdown_one.stage?sound->countdown_one.stage:sound->gameplay_begin_tail.stage;
  c->constructing=sound->countdown_one.constructing!=NULL;
  c->manager_loans=g->players?g->players->sound_start_borrowers:0;
  for(unsigned i=0;i<2;i++){
   struct ssx3_native_game_state_result r=state->ops->stop(state);
   if(r.native_error!=EBUSY||r.consumed){c->error=EIO;return 0;}
  }
  c->stop_refused=1;
 }else{
  if(ssx3_native_execution_manager_pending(loop->execution)!=&state->task||
     !g->loading_prefix||g->loading_prefix->worker_task!=&state->task)return 0;
  c->observed_pending=1;
 }
 c->observed_binding=1;c->requested_module=state;
 c->observed_tick=atomic_load_explicit(&c->process->callbacks->tick,memory_order_relaxed);
 c->error=ssx3_native_production_game_module_cancel_activation(state);
 if(!c->error)c->requested=1;
 return 0;
}
static int production_loop_begin(struct ssx3_native_game_process_context *,struct ssx3_native_game_state *);
static int production_module_fresh_reuse(struct player_speech_fixture *f,struct ssx3_native_startup_state_context *context,int active_sound)
{
 struct ssx3_native_game_process_context *p=context->frontend->process_context;
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct production_activation_cancel cancel={.process=p,.during_sound=active_sound!=0};
 int e=0,native=0,registered=0;
 if(active_sound){
  struct ssx3_native_sound_context *sound=f->sound;double deadline=active_draw_time()+12.0;
  for(;;){
   native=0;if(ssx3_native_game_audio_stop_music(&sound->game_audio,&native))break;
   if(native!=EBUSY&&native!=EAGAIN)return native?native:EIO;
   e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
  }
  if(sound->music.playlist_enabled||sound->music.current_sequence||sound->game_audio.stop_phase)return EIO;
 }
 if(active_sound){struct ssx3_native_game_state *first=NULL;
  if(!ssx3_native_loading_pre_game_construct(&first,context,&native))e=native?native:EIO;
  else loop->next=first;
 }else e=ssx3_native_production_game_module_publish(context);
 if(!e){registered=ssx3_process_callbacks_register(p->callbacks,production_activation_cancel_tick,&cancel,active_sound?UINT32_MAX:1,active_sound?0:1);
  if(!registered)e=ENOSPC;
 }
 if(!e){
  if(ssx3_native_game_loop_run(loop,loop->next,&native)||native!=ECANCELED||!cancel.requested||cancel.error||
     (!active_sound&&!cancel.observed_pending)||!cancel.observed_binding||cancel.requested_module!=loop->current||
     (active_sound&&(cancel.sound_stage!=10||!cancel.query_stage||!cancel.child_stage||!cancel.stop_refused))||
     !ssx3_native_production_game_module_is(loop->current)||loop->next||
     ssx3_native_execution_manager_pending(loop->execution)||ssx3_native_execution_manager_status(loop->execution)||
     atomic_load_explicit(&p->callbacks->error,memory_order_relaxed)||loop->current->task.native_error||!p->gameplay||!p->gameplay->post_menu||
     (!active_sound&&(p->gameplay->activation.stage||p->gameplay->activation_texture_marks))||
     !p->gameplay->post_menu->sound||(!active_sound&&p->gameplay->post_menu->sound->gameplay_queries))e=native?native:EIO;
 }
 if(registered)ssx3_process_callbacks_remove(p->callbacks,production_activation_cancel_tick,&cancel);
 if(e)fprintf(stderr,"PRODUCTION_MODULE_CANCEL_FAIL error=%d native=%d requested=%u callback_error=%d pending_seen=%u binding_seen=%u request_tick=%u mode=%u manager=%d activation=%u queries=%d\n",
  e,native,cancel.requested,cancel.error,cancel.observed_pending,cancel.observed_binding,cancel.observed_tick,loop->mode,
  ssx3_native_execution_manager_status(loop->execution),p->gameplay?p->gameplay->activation.stage:0,
  p->gameplay&&p->gameplay->post_menu&&p->gameplay->post_menu->sound&&p->gameplay->post_menu->sound->gameplay_queries);
 unsigned retained_activation=0,retained_query=0,retained_child=0;
 if(active_sound&&p->gameplay&&p->gameplay->post_menu&&p->gameplay->post_menu->sound){
  struct ssx3_native_sound_context *sound=p->gameplay->post_menu->sound;
  retained_activation=p->gameplay->activation.stage;retained_query=sound->gameplay_query_start.stage;
  retained_child=sound->countdown_one.stage?sound->countdown_one.stage:sound->gameplay_begin_tail.stage;
  if(!e&&!cancel.manager_loans)e=ENODATA;
  if(!e&&retained_activation){
   if(retained_activation!=10||!retained_query||!retained_child||!p->gameplay->players||
      !p->gameplay->players->sound_start_borrowers||ssx3_native_gameplay_close_players(p->gameplay)!=EBUSY)e=EIO;
  }else if(!e&&(retained_query||retained_child||!sound->gameplay_queries||!p->gameplay->activation_texture_marks||
     !p->gameplay->players||p->gameplay->players->sound_start_borrowers||p->published_game_module!=p->gameplay))e=EIO;
 }
 if(active_sound)fprintf(stderr,"LOADER30_SOUND_CANCEL_OBSERVED requested=%u activation=%u query=%u child=%u constructing=%u manager_loans=%u retained=%u/%u/%u native=%d error=%d callbacks=%u activation_callbacks=%u\n",
  cancel.requested,cancel.sound_stage,cancel.query_stage,cancel.child_stage,cancel.constructing,cancel.manager_loans,
  retained_activation,retained_query,retained_child,native,e,cancel.callbacks,cancel.activation_callbacks);
 if(!e){struct ssx3_native_game_state_result r=loop->current->ops->start(loop->current);
  if(r.native_error!=ECANCELED)e=EIO;
 }
 if(!e&&active_sound){struct ssx3_native_game_state_result r=loop->current->ops->stop(loop->current);
  if(r.native_error!=EBUSY||r.consumed)e=EIO;
 }
 /* Join before retiring any backing, including a real native failure path. */
 double deadline=active_draw_time()+180.0;
 while(ssx3_native_execution_manager_pending(loop->execution)){
  if(!ssx3_native_execution_manager_service_callback(loop->execution,&native)&&!e)e=native?native:EIO;
  int pump=active_draw_pump(f);if(pump&&!e)e=pump;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 for(unsigned i=0;i<2;i++){
  struct ssx3_native_game_state **slot=i?&loop->next:&loop->current;
  if(!*slot)continue;deadline=active_draw_time()+90.0;
  for(;;){struct ssx3_native_game_state_result r=ssx3_native_production_game_module_is(*slot)?
   ssx3_native_production_game_module_abort(*slot):(*slot)->ops->destroy(*slot);
   if(r.consumed){*slot=NULL;
    if(r.native_error&&r.native_error!=ECANCELED&&!(active_sound&&cancel.stop_refused&&r.native_error==EBUSY)&&!e)e=r.native_error;
    if(!e&&active_sound&&cancel.stop_refused&&r.native_error!=EBUSY)e=EIO;
    break;
   }
   if(r.native_error!=EBUSY&&r.native_error!=EAGAIN)return r.native_error?r.native_error:EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;
   int pump=active_draw_pump(f);if(pump)return pump;
  }
 }
 if(e)return e;
 if(p->module_owner||p->gameplay||p->published_game_module||p->scene_settings.layers||p->scene_settings.queries)return EIO;
 e=ssx3_native_production_game_module_publish(context);if(e)return e;
 e=production_loop_begin(p,loop->next);if(e)return e;
 e=production_module_normal_stop(p);if(e)return e;
 if(active_sound)fprintf(stderr,"LOADER30_ACTIVE_SOUND_CANCEL_PASS real_music_retirement Source_callback_activation10_query%u_child%u worker_joined latched_ECANCELED %s public_stop_EBUSY_latched consumed_abort_EBUSY actual_parent_retirement same_parent_fresh_CA830_CAC00_CC650 activation_only_component tick=%u\n",
  cancel.query_stage,cancel.child_stage,retained_activation?"retained_child_abort":"child_completed_before_cancel_status",cancel.observed_tick);
 else fprintf(stderr,"PRODUCTION_MODULE_ACTIVATION_PASS CA830_real_effects CAC00_predicates CC650_World_first_10C2F0_10A590 normal_stop actual_Source_timer_request_at_observed_pending_CC990 tick=%u actual_worker_finish_join pre_activation_latched_cancel fresh_same_parent_CA830_and_normal_stop activation_only_component no_active_Sound_cancellation_claim\n",
  cancel.observed_tick);
 return 0;
}
static int loader30_fatal_verified;
int ssx3_test_loader30_fatal_verified(void)
{return loader30_fatal_verified;}
static int production_module_fatal_loader(struct player_speech_fixture *f,struct ssx3_native_startup_state_context *context)
{
 struct ssx3_native_game_process_context *p=context->frontend->process_context;
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_game_services_owner *services=f->inputs.services;
 int32_t port=0;int native=0,e=0;
 if(!ssx3_game_services_selection_controller(services,0,&port,&native))return native?native:EIO;
 if(!ssx3_game_services_character_controller(services,0,-1,&native))return native?native:EIO;
 e=ssx3_native_production_game_module_publish(context);
 struct ssx3_native_game_state *failed=loop->next;
 if(!e&&(ssx3_native_game_loop_run(loop,failed,&native)||native!=ERANGE||loop->current||loop->next!=failed||
    ssx3_native_execution_manager_pending(loop->execution)||ssx3_native_execution_manager_status(loop->execution)!=ERANGE||
    failed->task.native_error!=ERANGE||!p->gameplay||p->published_game_module))e=native?native:EIO;
 if(!e){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  struct ssx3_gameplay_loader *loader=(void *)g->loading_prefix;
  if(!loader||loader->error!=ERANGE||!g->players||!g->players->owned_humans[0]||g->players->player_count||g->players->human_count)e=EIO;
  for(unsigned i=0;i<2&&!e;i++){
   struct ssx3_native_game_state_result r=failed->ops->start(failed);
   if(r.native_error!=ERANGE)e=EIO;
  }
  if(!e){struct ssx3_native_game_state_result r=failed->ops->ready(failed);
   if(r.native_error!=EBUSY||r.value)e=EIO;
  }
 }
 double deadline=active_draw_time()+180.0;
 while(ssx3_native_execution_manager_pending(loop->execution)){
  if(!ssx3_native_execution_manager_service_callback(loop->execution,&native)&&!e)e=native?native:EIO;
  int pump=active_draw_pump(f);if(pump&&!e)e=pump;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 if(failed){deadline=active_draw_time()+90.0;
  for(;;){struct ssx3_native_game_state_result r=ssx3_native_production_game_module_abort(failed);
   if(r.consumed){if(loop->next==failed)loop->next=NULL;if(loop->current==failed)loop->current=NULL;
    if(r.native_error&&!e)e=r.native_error;break;
   }
   if(r.native_error!=EBUSY&&r.native_error!=EAGAIN)return r.native_error?r.native_error:EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;
   int pump=active_draw_pump(f);if(pump)return pump;
  }
 }
 if(!ssx3_game_services_character_controller(services,0,port,&native)&&!e)e=native?native:EIO;
 if(!e&&(loop->current||loop->next||p->module_owner||p->gameplay||p->published_game_module||
    p->scene_settings.layers||p->scene_settings.queries||ssx3_native_execution_manager_status(loop->execution)!=ERANGE))e=EIO;
 if(!e){loader30_fatal_verified=1;fprintf(stderr,"LOADER30_FATAL_MODULE_PASS real_controller_ERANGE task_manager_latched start_cached ready_refused partial_Human_and_parents_retired\n");}
 return e;
}
static int loader30_backend_verified;
int ssx3_test_loader30_backend_verified(void)
{return loader30_backend_verified;}
static void backend_movie_retained(int error)
{fprintf(stderr,"LOADER30_BACKEND_MOVIE_RETAINED error=%d\n",error);_Exit(1);}
static int production_module_backend_error(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_native_game_state *state=loop->current;
 struct ssx3_renderer_process *render=p->startup->renderer_process;
 if(!ssx3_native_production_game_module_is(state)||!p->gameplay||!render||!render->renderer||!render->renderer->renderer.graphics)return EINVAL;
 struct ssx3_renderer *r=&render->renderer->renderer;
 struct ssx3_graphics *graphics=r->graphics;
 struct ssx3_native_game_state_result result=state->ops->ready(state);
 if(result.native_error||!result.value)return result.native_error?result.native_error:EIO;
 struct ssx3_native_movie *movie=NULL;int e=ssx3_native_movie_create(&movie,f->sound->process->scheduler,NULL,f->sound->files,r,"data/movies/eabig.mad",NULL,0,0);
 if(e){if(movie)backend_movie_retained(e);return e;}
 e=ssx3_native_movie_draw(movie,&render->renderer->commands,&render->view,0);
 if(e)backend_movie_retained(e);
 if(!render->renderer->commands.bank[0].used&&!render->renderer->commands.bank[1].used)backend_movie_retained(EIO);
 uint32_t frame=r->frame_number;
 const struct ssx3_vk_runtime_draw_request unsupported={.vertex_layout=(enum ssx3_vk_vertex_layout)~0u};
 const struct ssx3_graphics_material_inputs no_textures={0};
 if(ssx3_graphics_draw_begin_material(graphics,&unsupported,&no_textures)||!graphics->failed)backend_movie_retained(EIO);
 result=state->ops->stop(state);int first=result.native_error;
 if(!first||!p->gameplay||!p->module_owner)backend_movie_retained(EIO);
 result=state->ops->stop(state);if(result.native_error!=first)backend_movie_retained(EIO);
 result=ssx3_native_production_game_module_abort(state);
 if(result.consumed||result.native_error!=first)backend_movie_retained(EIO);
 do {e=ssx3_renderer_process_quiesce_failure(render);}while(e==EAGAIN);
 if(e||!render->renderer->fatal_quiesced||!graphics->failed||r->frame_number!=frame||
    render->renderer->commands.bank[0].used||render->renderer->commands.bank[1].used||
    render->renderer->commands.bank[0].root||render->renderer->commands.bank[1].root)backend_movie_retained(e?e:EIO);
 if(!ssx3_native_movie_close(&movie,&e))backend_movie_retained(e?e:EIO);
 double deadline=active_draw_time()+90.0;
 for(;;){result=ssx3_native_production_game_module_abort(state);
  if(result.consumed){loop->current=NULL;if(result.native_error!=first)return EIO;break;}
  if(result.native_error!=EBUSY&&result.native_error!=EAGAIN)return result.native_error?result.native_error:EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  e=active_draw_pump(f);if(e)return e;
 }
 if(p->module_owner||p->gameplay||p->published_game_module||p->scene_settings.layers||p->scene_settings.queries||r->frame_number!=frame)return EIO;
 loader30_backend_verified=1;
 fprintf(stderr,"LOADER30_BACKEND_MODULE_PASS actual_queued_movie_backend_refusal cached_stop fatal_quiesce actual_abort_parent_retirement error=%d\n",first);
 return 0;
}
static int production_frame_input(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 double deadline=active_draw_time()+5.0;
 for(;;){
  if(ssx3_native_process_input_consume(p->frontend->actions->input))return 0;
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(p->callbacks,0);
  int e=atomic_load(&p->callbacks->error);if(e)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
 }
}
static int production_frame_attach(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 if(!p||!p->frontend||!p->frontend->actions||!p->frontend->actions->input)return ENODATA;
 fprintf(stderr,"HUD47_PRODUCTION_ATTACH_READY before_actual_game_loop_begin\n");fflush(stderr);
 double deadline=active_draw_time()+30.0;
 for(;;){
  int e=production_frame_input(f,p);if(e)return e;
  struct ssx3_native_ui_controller *controller=p->frontend->actions->controller_slots[0];
  if(controller&&ssx3_native_controller_has_handle(controller->device))return 0;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
#include "replay41_live_module_probe.inc"
static struct player_speech_fixture *replay41_live_fixture;
static int replay41_live_target,replay41_live_seen,replay41_live_left;
static int replay41_saved_seen,replay41_saved_playback,replay41_saved_return,replay41_result10_seen,replay41_camera_seen;
static struct ssx3_native_script_runtime *replay41_saved_script;
static struct ssx3_replay_frame *replay41_saved_frame;
static int32_t replay41_saved_current,replay41_saved_phase,replay41_saved_countdown;
static int replay41_observer_error,replay41_auto_initial;
static void replay41_timeline_observe(void *payload,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *frame,unsigned event)
{
 (void)payload;if(replay41_observer_error||!g||!g->replay)return;
 if(event==1){
  if(!g->replay->saved_frame||!frame){replay41_observer_error=ENODATA;return;}
  if(!replay41_saved_seen){replay41_saved_frame=g->replay->saved_frame;replay41_saved_script=g->script_channels;
   int e=replay41_saved_five_fields(g,replay41_saved_frame,&replay41_saved_current,&replay41_saved_phase,&replay41_saved_countdown);
   if(e||replay41_saved_current!=7||!replay41_saved_script){replay41_observer_error=e?e:EIO;return;}replay41_saved_seen=1;}
  int32_t selected,phase,countdown;int e=replay41_saved_five_fields(g,frame,&selected,&phase,&countdown);
  if(e){replay41_observer_error=e;return;}
  if(!replay41_auto_initial){if(selected!=3&&selected!=4){replay41_observer_error=ENOTSUP;return;}
   replay41_auto_initial=1;fprintf(stderr,"REPLAY41_AUTOMATIC_INITIAL_COMMIT tick=%d selector=%d\n",frame->tick,selected);}
 }else if(event==2){int32_t saved,phase,countdown;int e=frame?replay41_saved_five_fields(g,frame,&saved,&phase,&countdown):ENODATA;
  if(e||frame!=replay41_saved_frame||g->replay->saved_frame!=frame||!g->replay->saved_restore||saved!=7||
     !g->state_service.current_present||g->state_service.current!=7||!g->state_seven.active||g->state_five.snapshot_bound){replay41_observer_error=e?e:EIO;return;}
  replay41_saved_return=1;fprintf(stderr,"REPLAY41_SAVED_SEVEN_COMMIT saved_frame_identity=matched selector=7 before_recycle\n");}
}

static int production_map_watch_target,production_map_watch_seen,production_map_preloaded,production_map_fifteen_exit;
static int production_map_destination=-1,production_map_activated,production_map_destination_live,production_map_abort_retained;
static int production_map_last_current,production_map_last_pending,production_map_last_phase14,production_map_last_active14,production_map_last_active15;
static unsigned production_map_observation_count;
static int production_map_course5_archive_ready(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->course||!g->world)return 0;
 int ready=0;if(ssx3_course_requests_ready(&g->course->requests,5,&ready)||!ready)return 0;
 struct ssx3_grid_sections *sections=&g->world->parent.grid.sections;
 struct ssx3_grid_scheduler *scheduler=sections->scheduler;
 if(!sections->sections||!scheduler||!scheduler->descriptor||!scheduler->groups||!scheduler->world||!scheduler->world->categories)return 0;
 static const unsigned members[]={5,38,44,43};
 for(unsigned i=0;i<4;i++){
  int32_t category=g->course->mapping.section_by_name[members[i]];
  if(category<0){if(i<2)return 0;continue;}
  if((size_t)category>=scheduler->descriptor->section_count||(size_t)category>=scheduler->world->category_count)return 0;
  struct ssx3_grid_section_state *section=&sections->sections[category];
  int32_t group=scheduler->descriptor->sections[category].group_index;
  if((section->state!=5&&section->state!=6)||section->retirement_phase||section->activation_error||
     group<0||(size_t)group>=scheduler->descriptor->group_count||scheduler->groups[group].state!=3||!scheduler->world->categories[category])return 0;
 }
 return 1;
}
static int production_map_course5_load_pending(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->course||!g->state_service.current_present||g->state_fourteen.target!=5||
    !g->course->requests.transition_caller_active||g->course->mapping.selection!=5)return 0;
 int owned=(g->state_service.current==14&&g->state_fourteen.active&&g->state_fourteen.preload_owned)||
  (g->state_service.current==11&&g->course_phase.transport_loan&&g->course_phase.script&&
   g->state_service.previous_present&&g->state_service.previous==14);
 if(!owned)return 0;
 const struct ssx3_course_requests *r=&g->course->requests;
 return r->state[5]==3||r->state[5]==4||r->state[5]==6||r->state[5]==8||
        r->state[38]==3||r->state[38]==4||r->state[38]==6||r->state[38]==8;
}
struct production_map_observer {
 struct ssx3_native_game_process_context *process;
 void (*previous)(void *);
 void *previous_context;
};
static void production_map_observe(void *context)
{
 struct production_map_observer *o=context;
 if(o->previous)o->previous(o->previous_context);
 struct ssx3_native_gameplay_state *g=o->process->gameplay;
 if(!production_map_watch_target||!g)return;
 if(production_map_observation_count<48&&(production_map_last_current!=g->state_service.current||production_map_last_pending!=g->state_service.pending||production_map_last_phase14!=(int)g->state_fourteen.phase||production_map_last_active14!=(int)g->state_fourteen.active||production_map_last_active15!=(int)g->state_fifteen.active)){
  production_map_last_current=g->state_service.current;production_map_last_pending=g->state_service.pending;production_map_last_phase14=(int)g->state_fourteen.phase;production_map_last_active14=(int)g->state_fourteen.active;production_map_last_active15=(int)g->state_fifteen.active;++production_map_observation_count;
  fprintf(stderr,"HUD47_MAP_STATE_OBS current=%d previous=%d pending=%d argument=%d entry=%d active14=%u phase14=%u target14=%d stage14=%u update14=%u active15=%u stage15=%u replay=%d restore=%u snapshot=%u event=%d course=%d\n",g->state_service.current,g->state_service.previous,g->state_service.pending,g->state_service.pending_argument,g->state_service.entry_incomplete,g->state_fourteen.active,g->state_fourteen.phase,g->state_fourteen.target,g->state_fourteen.stage,g->state_fourteen.update_stage,g->state_fifteen.active,g->state_fifteen.entry_stage,g->replay?g->replay->state:-1,g->replay_restore_active,g->state_service.module_snapshot_active,o->process->game_mode.selected_event,o->process->game_mode.selection.course);
 }
 if((g->state_service.current_present&&g->state_service.current==production_map_watch_target&&!g->state_service.entry_incomplete)||
    (g->state_service.previous_present&&g->state_service.previous==production_map_watch_target))production_map_watch_seen=1;
 if(g->state_service.current_present&&g->state_service.current==14&&g->state_fourteen.active&&g->state_fourteen.phase==3&&g->state_fourteen.preload_owned&&!g->state_fourteen.preload_started)production_map_preloaded=1;
 if(production_map_destination>=0&&g->course&&g->state_service.course_state==2&&!g->course->requests.transition_caller_active&&!g->state_service.course_caller_stage&&g->course->mapping.selection==production_map_destination)production_map_activated=1;
 if(production_map_activated&&g->course&&g->course->mapping.selection==production_map_destination&&o->process->game_mode.selection.course==production_map_destination&&g->state_service.current_present&&g->state_service.current==4&&!g->state_service.entry_incomplete&&production_map_course5_archive_ready(g))production_map_destination_live=1;
 if(g->state_service.current_present&&g->state_service.current==1&&g->state_service.previous_present&&g->state_service.previous==15&&!g->state_service.entry_incomplete&&!g->state_fifteen.active)production_map_fifteen_exit=1;
}
static int production_loop_frame(struct ssx3_native_game_process_context *p)
{
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;int native=0,running=0;
 struct production_map_observer watch={p,loop->input_observer,loop->input_observer_context};
 if(production_map_watch_target){loop->input_observer=production_map_observe;loop->input_observer_context=&watch;}
 int frame_ok=ssx3_native_game_loop_frame(loop,&running,&native);
 if(production_map_watch_target){loop->input_observer=watch.previous;loop->input_observer_context=watch.previous_context;}
 if(!frame_ok){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  fprintf(stderr,"HUD47_PRODUCTION_LOOP_STOP error=%d mode=%u published=%d update=%u/%d stream=%u/%d ui=%u/%d sim=%u/%d draw=%d current=%d/%d pending=%d replay=%d\n",native,loop->mode,p->published_game_module!=NULL,
   g?g->update_frame.stage:0,g?g->update_frame.error:0,g?g->stream_frame.stage:0,g?g->stream_frame.error:0,
   g?g->ui_frame.stage:0,g?g->ui_frame.error:0,g?g->simulation_frame.stage:0,g?g->simulation_frame.error:0,
   g?g->production_draw_error:0,g?g->state_service.current_present:0,g?g->state_service.current:0,g?g->state_service.pending:0,g&&g->replay?g->replay->state:-1);
  if(g){struct ssx3_native_sound_context *sound=p->frontend->audio?p->frontend->audio->owner:NULL;
   fprintf(stderr,"HUD47_PRODUCTION_ACTIVATION_STOP stage=%u error=%d sound_owned=%d sound_query=%u/%d sound_start=%u/%d scene18=%u session=%d category=%d humans=%d groups=%zu\n",g->activation.stage,g->activation.error,g->activation.sound!=NULL,sound?sound->gameplay_query_start.stage:0,sound?sound->gameplay_query_start.error:0,sound?sound->gameplay_start.stage:0,sound?sound->gameplay_start.first_error:0,sound?sound->scene18.stage:0,p->game_mode.selection.session,p->game_mode.selection.category,g->players?g->players->human_count:-1,sound&&sound->events.event_groups?sound->events.event_groups->count:0);
   struct ssx3_native_script_runtime *script=g->script_channels;
   struct ssx3_wscript_process *w=g->actor_registry?g->actor_registry->script_loan:NULL;
   if(w)fprintf(stderr,"HUD47_WSCRIPT_RESET_OBS paired=%u object_stop=%u vm_depth=%zu continuation=%u vm_owner=%u mission_frame=%u mission=%u child=%u object=%u impact=%u contact=%u trick=%u reset=%u/%d section=%zu record=%zu\n",w->paired_scope_borrowers,w->object_stop_borrowers,w->vm_depth,w->vm_continuation!=NULL,w->vm_native_owner!=NULL,w->mission_frame.active,w->mission_current!=NULL,w->mission_child_current!=NULL,w->current_object!=NULL,w->current_impact!=NULL,w->current_contact!=NULL,w->current_trick!=NULL,w->course_reset_stage,w->course_reset_error,w->course_reset_section,w->course_reset_record);
   fprintf(stderr,"HUD47_PRODUCTION_PHASE_STOP ten_select=%u ten_entry=%u/%d ten_exit=%u one=%u entry_incomplete=%d script_phase=%d ch0=%d/%u/%d ch1=%d/%u/%d wreset=%u/%d section=%zu record=%zu\n",
    g->course_phase.state10_select_stage,g->course_phase.state10_entry_stage,g->course_phase.state10_entry_error,g->course_phase.state10_exit_stage,g->state_service.state_one_stage,g->state_service.entry_incomplete,
    script?atomic_load(&script->execution_phase):-1,script?script->course.channels[0].state:-1,script?script->course.channels[0].start_stage:0,script?script->course.channels[0].start_error:0,
    script?script->course.channels[1].state:-1,script?script->course.channels[1].start_stage:0,script?script->course.channels[1].start_error:0,
    w?w->course_reset_stage:0,w?w->course_reset_error:0,w?w->course_reset_section:0,w?w->course_reset_record:0);
  }
  if(g&&g->course){struct ssx3_course_requests *q=&g->course->requests;
   fprintf(stderr,"HUD47_MAP_COURSE_FAILURE selection=%d active=%u budget=%u scan=%u head=%u count=%u release=%u completion=%u producer=%u select=%u select_course=%u transition=%d argument=%d caller=%u course_transition=%u course_entry=%u phase_pending=%d phase_present=%d category_retire=%u section_release=%u\n",g->course->mapping.selection,q->active_pass,q->budget_pending,q->scan,q->head,q->count,q->release_pending,q->completion_stage,q->producer_pending,q->select_phase,q->select_course,q->transition_state,q->transition_argument,q->transition_caller_active,g->state_service.course_transition_stage,g->state_service.course_entry_stage,g->state_service.phase_pending,g->state_service.phase_present,g->category_retirement_stage,g->section_release_pending);}
  if(g&&g->course&&g->views&&g->world&&g->script_channels){struct ssx3_gameplay_course_phase *phase=&g->course_phase;struct ssx3_script_channel *ch=&g->script_channels->course.channels[0];
   fprintf(stderr,"HUD47_STATE11_CURSOR state=%d entry=%u update=%u special=%u loan=%u course_state=%d caller=%u caller_error=%d ch0=%d activation=%u playing=%u bc=%d view_index=%d enabled=%u/%u participants=%d/%d\n",
    phase->state,phase->entry_stage,phase->update_stage,(unsigned)phase->special,(unsigned)phase->transport_loan,g->state_service.course_state,g->state_service.course_caller_stage,g->state_service.course_caller_error,ch->state,ch->activation_stage,ch->playing,ch->field_bc,g->views->owned_views[0]?g->views->owned_views[0]->view_index:-1,(unsigned)g->world->parent.grid.sections.views[0].enabled,(unsigned)g->world->parent.grid.sections.views[1].enabled,phase->participant_index,phase->assignment_remaining);
   for(unsigned i=0;i<5;i++){struct ssx3_script_channel_item *item=&ch->queue[i];
    fprintf(stderr,"HUD47_STATE11_CH0 slot=%u group=%d roles=%d/%d/%d handle=%d\n",i,item->filter_group,item->roles[0],item->roles[1],item->roles[2],item->handle);}
  }
  if(g&&g->replay){struct ssx3_native_replay *r=g->replay;
   fprintf(stderr,"HUD47_MAP_FAILURE_CAUSE camera=%u replay_error=%d request60e=%u gate60d=%u pending=%u tick=%u highlight=%u\n",
    (unsigned)g->process->camera.frame_flags,r->recording_frame_error,(unsigned)r->statistics_request_60e,(unsigned)r->statistics_gate_60d,r->recording_pending!=NULL,r->reset_3c4,(unsigned)(r->highlight_active!=NULL));
  }
  if(g&&g->script_channels){struct ssx3_native_script_runtime *r=g->script_channels;struct ssx3_script_channel *ch=&r->course.channels[1];
   fprintf(stderr,"HUD47_MAP_SCRIPT_FAILURE frame_error=%d phase_end=%u section=%s channel_state=%d queue=%u/%u/%u b0=%d b4=%d b8=%d c0=%d flags=%u/%u/%u\n",
    r->course.frame_error,r->course.phase_end_pending,r->course.section,ch->state,ch->queue_read,ch->queue_write,ch->queue_full,ch->field_b0,ch->field_b4,ch->field_b8,ch->field_c0,ch->playing,ch->flag_a,ch->flag_b);
   for(unsigned i=0;i<5;i++){struct ssx3_script_channel_item *item=&ch->queue[i];
    fprintf(stderr,"HUD47_MAP_SCRIPT_QUEUE slot=%u group=%d task=%d handle=%d control=%d\n",i,item->filter_group,item->task,item->handle,item->control);}
   if(g->players&&g->players->humans[0]){struct ssx3_player_script *rider=NULL;int rider_error=ssx3_player_script_owned(g->players->humans[0],&rider);
    fprintf(stderr,"HUD47_MAP_RIDER_FAILURE lookup=%d present=%u entry_stage=%u leave_stage=%u\n",rider_error,rider!=NULL,rider?rider->entry_stage:0,rider?rider->leave.stage:0);}
   for(struct ssx3_native_script_task *t=r->active_tasks;t;t=t->next){
    fprintf(stderr,"HUD47_MAP_SCRIPT_ACTIVE id=%d pool=%u scheduled=%u scheduled_error=%d time=%g pause=%d retiring=%u scopes=%u\n",t->script_id,t->index,t->scheduled_state,t->scheduled_error,(double)t->scheduled_time,t->pause_count,t->retiring,t->scope_count);
    fprintf(stderr,"HUD47_MAP_SCRIPT_RESOURCE pool=%u source_slot=%d resource_id=%u source_key=%u\n",t->index,t->context?t->context->source_slot:-1,t->program_owner?t->program_owner->asset.resource_id:UINT32_MAX,t->program_owner?t->program_owner->asset.source_key:UINT32_MAX);
    if(t->scopes)for(unsigned i=0;i<t->scope_count;i++){struct ssx3_native_script_task_scope *s=&t->scopes[i];
     fprintf(stderr,"HUD47_MAP_SCRIPT_ACTIVE_SCOPE id=%d index=%u ready=%u command=%zu observer=%d\n",t->script_id,i,s->ready,s->command_index,s->current_command?(int)s->current_command->observer_key:-1);}
   }
   if(ch->queue_read<5){struct ssx3_script_channel_item *item=&ch->queue[ch->queue_read];
    fprintf(stderr,"HUD47_MAP_SCRIPT_HEAD group=%d task=%d handle=%d control=%d\n",item->filter_group,item->task,item->handle,item->control);
    if(item->handle>=0&&item->handle<16){struct ssx3_native_script_context *c=&r->contexts[item->handle];struct ssx3_native_script_task *t=c->task;
     fprintf(stderr,"HUD47_MAP_SCRIPT_CONTEXT active=%u source_state=%u prepare_error=%d task=%d scheduled=%u scheduled_error=%d time=%g scopes=%u\n",c->active,c->source_state,c->prepare_error,t?t->script_id:-1,t?t->scheduled_state:0,t?t->scheduled_error:0,t?(double)t->scheduled_time:0.0,t?t->scope_count:0);
     if(t&&t->scopes)for(unsigned i=0;i<t->scope_count;i++){struct ssx3_native_script_task_scope *s=&t->scopes[i];
      fprintf(stderr,"HUD47_MAP_SCRIPT_SCOPE index=%u ready=%u command=%zu observer=%d\n",i,s->ready,s->command_index,s->current_command?(int)s->current_command->observer_key:-1);}
    }
   }
   if(r->observers.embedded){struct ssx3_native_script_four_channel *four=&r->observers.embedded->four_channel;
    fprintf(stderr,"HUD47_MAP_SCRIPT_WORLD world_error=%d pairs=%u/%u launch_error=%d\n",four->world_error,four->world_pair_count,four->world_pair_cursor,four->launch_error);}
  }
  if(g&&g->replay){struct ssx3_native_replay *r=g->replay;
   fprintf(stderr,"HUD47_PRODUCTION_REPLAY_STOP state=%d initialized=%u load_error=%d frames=%d recorded=%u available=%u stats=%d/%d gate60c=%u reset608=%u input601=%u input602=%u\n",
    r->state,r->recording_initialized,r->recording_load_error,r->frames.frame_count,r->frames.recorded.count,r->frames.available.count,
    r->statistics[0].frame!=NULL,r->statistics[1].frame!=NULL,(unsigned)r->statistics_gate_60c,r->reset_608,(unsigned)r->input_gate_601,(unsigned)r->input_gate_602);
  }
  if(g&&g->players){struct ssx3_player_manager *m=g->players;struct ssx3_player_reset_services reset={0};int inputs=ssx3_player_manager_course_reset_inputs(m,&reset);
   fprintf(stderr,"HUD47_PRODUCTION_MANAGER_STOP active=%u frame=%u index=%u phase=%u count=%u error=%d state=%d current_phase=%d tick=%u inputs=%d prefix=%u/%d proximity=%d\n",m->frame.active,m->frame.stage,m->frame.index,m->frame.phase,m->frame.count,m->frame.error,m->state,m->current_phase,m->tick,inputs,m->state3_prefix_stage,m->state3_prefix_error,m->proximity_failure);
   fprintf(stderr,"HUD47_PRODUCTION_PLAYER_PREFIX preframe=%u/%u/%u/%d input=%u/%u/%d control=%u/%u/%d animation=%u/%u/%d pose=%u/%u/%d course=%u/%u/%u/%d\n",m->state3_preframe.stage,m->state3_preframe.index,m->state3_preframe.phase,m->state3_preframe.error,m->state3_input.stage,m->state3_input.index,m->state3_input.error,m->state3_control.stage,m->state3_control.index,m->state3_control.error,m->state3_animation.stage,m->state3_animation.index,m->state3_animation.error,m->state3_pose_frame.stage,m->state3_pose_frame.index,m->state3_pose_frame.error,m->state3_course_progress.stage,m->state3_course_progress.index,m->state3_course_progress.finish_stage,m->state3_course_progress.error);
   fprintf(stderr,"HUD47_PRODUCTION_PLAYER_EFFECTS effect=%u/%u/%d post=%u/%u/%d wake=%u/%u/%d spark=%u/%u/%d physics=%u/%u/%u/%d through=%u/%d\n",m->state3_effect_frame.stage,m->state3_effect_frame.index,m->state3_effect_frame.error,m->state3_post_effects.stage,m->state3_post_effects.index,m->state3_post_effects.error,m->state3_wake_frame.stage,m->state3_wake_frame.index,m->state3_wake_frame.error,m->state3_spark_frame.stage,m->state3_spark_frame.index,m->state3_spark_frame.error,m->state3_physics_effects.active,m->state3_physics_effects.phase,m->state3_physics_effects.index,m->state3_physics_effects.error,m->state3_through_physics_effects.stage,m->state3_through_physics_effects.error);
  }
  return native?native:EIO;
 }
 if(replay41_observer_error)return replay41_observer_error;
 if(running&&replay41_live_fixture&&replay41_live_target&&replay41_live_target!=7&&!replay41_live_seen&&p->gameplay){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  int finish_ready=!getenv("SSX3_NATIVE_TEST_REPLAY41_FINISHOV")||
   (g->ui&&ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("finishov"))&&g->state_service.state_five_phase==1);
  if(g->state_service.current_present&&g->state_service.current==replay41_live_target&&!g->state_service.entry_incomplete&&
     ((replay41_live_target==5&&g->state_five.active&&g->state_five.entry_stage==5&&!g->state_five.update_stage&&!g->state_five.exit_stage&&finish_ready)||
      (replay41_live_target==13&&g->state_thirteen.active&&!g->state_thirteen.stage&&!g->state_thirteen.update_stage)||
      (replay41_live_target==14&&g->state_fourteen.active&&!g->state_fourteen.stage&&!g->state_fourteen.update_stage)||
      (replay41_live_target==15&&g->state_fifteen.active))){
   int e=replay41_live_module_probe(replay41_live_fixture,g);if(e)return e;replay41_live_seen=1;
  }
 }
 if(running&&replay41_live_fixture&&replay41_live_target==7&&getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_SEVEN")&&p->gameplay){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  if(g->state_service.current_present&&g->state_service.current==7&&g->state_seven.active)replay41_live_seen=1;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_CAMERA")&&g->replay->state>0&&g->replay->state<10&&g->views&&g->views->camera_count){
   struct ssx3_game_view_chase_controller *controller=g->views->controllers[0];struct ssx3_game_view *view=g->views->owned_views[0];
   if(controller&&view&&(controller->flags&2u)&&controller->active_selection==0x5d&&controller->algorithms&&controller->algorithms->count&&view->frame_ready){
    if(!isfinite(view->camera.position[0])||!isfinite(view->camera.position[1])||!isfinite(view->camera.position[2]))return EIO;
    if(!replay41_camera_seen){uint32_t flags=controller->flags;int32_t active=controller->active_selection,last=controller->last_added;
     unsigned count=controller->algorithms->count;struct ssx3_game_view_algorithm *pending=controller->pending_algorithm;
     int e=ssx3_game_view_controller_replay_override_preflight(controller,0x0b);
     if(e||controller->flags!=flags||controller->active_selection!=active||controller->last_added!=last||
        controller->algorithms->count!=count||controller->pending_algorithm!=pending)return EIO;}
    replay41_camera_seen=1;}}
  for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)
   if(ssx3_gameplay_screen10_is_context(g,c)&&c->first_screen)replay41_result10_seen=1;
  if(g->replay->saved_frame){
   if(!replay41_saved_seen){replay41_saved_frame=g->replay->saved_frame;replay41_saved_script=g->script_channels;
    int e=replay41_saved_five_fields(g,replay41_saved_frame,&replay41_saved_current,&replay41_saved_phase,&replay41_saved_countdown);
    if(e)return e;if(replay41_saved_current!=7||!replay41_saved_script)return EIO;replay41_live_seen=replay41_saved_seen=1;}
   if(g->replay->saved_frame!=replay41_saved_frame)return EIO;
   if(g->state_service.current_present&&g->state_service.current==5){
    if(!g->state_five.active||g->state_five.script!=replay41_saved_script||g->state_seven.active)return EIO;
    replay41_saved_playback=1;}
  }else if(replay41_saved_seen&&replay41_saved_playback&&!g->replay->saved_frame&&g->state_service.current_present&&g->state_service.current==7){
   if(!g->state_seven.active||g->state_five.snapshot_bound)return EIO;replay41_saved_return=1;}
 }
 if(running&&replay41_live_fixture&&replay41_live_target==5&&getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_FIVE")&&p->gameplay){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  if(!replay41_saved_script&&g->state_service.current_present&&g->state_service.current==5&&g->state_five.active)
   replay41_saved_script=g->state_five.script;
  if(replay41_saved_script&&g->replay->saved_frame){
   if(!replay41_saved_seen){replay41_saved_frame=g->replay->saved_frame;
    int e=replay41_saved_five_fields(g,replay41_saved_frame,&replay41_saved_current,&replay41_saved_phase,&replay41_saved_countdown);if(e)return e;if(replay41_saved_current!=5)return EIO;
    replay41_saved_seen=1;}
   if(g->replay->saved_frame!=replay41_saved_frame)return EIO;
   if(g->state_service.current_present&&g->state_service.current==5&&(!g->state_five.active||g->state_five.script!=replay41_saved_script))return EIO;
   if(g->state_service.current_present&&(g->state_service.current==3||g->state_service.current==4)){
    if(g->state_five.active)return EIO;replay41_saved_playback=1;}
  }else if(replay41_saved_seen&&replay41_saved_playback&&!g->replay->saved_frame&&g->state_service.current_present&&g->state_service.current==5){
   if(!g->state_five.active||g->state_five.script!=replay41_saved_script||
      g->state_service.state_five_phase!=replay41_saved_phase||g->state_service.state_five_countdown!=replay41_saved_countdown)return EIO;replay41_saved_return=1;
  }
 }
 if(running&&replay41_live_fixture&&replay41_live_target==5&&replay41_live_seen&&p->gameplay){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  if(g->state_service.previous_present&&g->state_service.previous==5&&g->state_service.current_present&&
     (g->state_service.current==7||g->state_service.current==12)&&!g->state_five.active&&!g->state_service.entry_incomplete)replay41_live_left=1;
 }
 return running?0:EIO;
}
static int production_loop_begin(struct ssx3_native_game_process_context *p,struct ssx3_native_game_state *first)
{
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;int native=0;
 if(!ssx3_native_game_loop_begin(loop,first,&native))return native?native:EIO;
 double deadline=active_draw_time()+120.0;
 while(!p->published_game_module||loop->current!=p->published_game_module->module_parent){
  int e=production_loop_frame(p);if(e)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 if(!ssx3_native_production_game_module_is(loop->current)||loop->next||loop->mode||
    p->published_game_module!=p->gameplay||p->gameplay->activation.stage)return EIO;
 return 0;
}
struct production_pad_observer {
 struct ssx3_native_ui_controller *pad;
 unsigned cycle,request,control;
 int pressed,released,error;
};
static void production_pad_observe(void *context)
{
 struct production_pad_observer *o=context;
 if(!o->pad->controls||o->control>=(unsigned)o->pad->controls->count){o->error=ENODATA;return;}
 const struct ssx3_native_game_control *c=&o->pad->controls->controls[o->control];
 if(!o->pressed&&c->value>0.0f&&(o->control==1?c->repeat:c->pressed)){
  o->pressed=1;fprintf(stderr,"HUD47_PRODUCTION_PAD_DOWN cycle=%u step=%u\n",o->cycle,o->request);fflush(stderr);
 }
 if(o->pressed&&!c->active&&c->value==0.0f)o->released=1;
}
struct production_button_observer {
 struct ssx3_native_game_process_context *process;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_native_game_loop *loop;
 struct ssx3_native_ui_controller *pad;
 const struct ssx3_native_controller *device;
 unsigned cycle;
 int pressed,released,seen_state_three,error;
 unsigned sample_mask;
};
static void production_button_sample(void *context)
{
 struct production_button_observer *o=context;
 if(!o->process->frontend||o->process->gameplay!=o->game||
    o->process->published_game_module!=o->game||o->process->frontend->game_loop!=o->loop||
    o->loop->current!=o->game->module_parent||o->loop->mode||!o->process->frontend->actions||
    o->process->frontend->actions->controller_slots[0]!=o->pad||o->pad->device!=o->device||
    !ssx3_native_controller_has_handle(o->device)||!o->game->players||!o->game->players->humans[0]||
    o->game->players->humans[0]->input!=o->pad){o->error=EIO;return;}
 for(unsigned i=0;i<4;i++){
  struct ssx3_native_ui_controller *pad=o->process->frontend->actions->controller_slots[i];
  const struct ssx3_native_game_control *c=pad&&pad->controls&&pad->controls->count>8?&pad->controls->controls[8]:NULL;
  if(c&&c->value>0.0f&&!(o->sample_mask&(1u<<i))){
   o->sample_mask|=1u<<i;fprintf(stderr,"HUD47_INPUT_SAMPLE cycle=%u slot=%u value=%g active=%u pressed=%u age=%d state=%d pending=%d\n",o->cycle,i,(double)c->value,(unsigned)c->active,(unsigned)c->pressed,c->change_age,o->game->state_service.current,o->game->state_service.pending);fflush(stderr);
  }
 }
 if(!o->pad->controls||o->pad->controls->count<=8){o->error=ENODATA;return;}
 const struct ssx3_native_game_control *c=&o->pad->controls->controls[8];
 if(!o->pressed&&c->value>0.0f&&c->pressed){
  o->pressed=1;fprintf(stderr,"HUD47_PRODUCTION_BUTTON_DOWN cycle=%u\n",o->cycle);fflush(stderr);
 }
 if(o->pressed&&!c->active&&c->value==0.0f)o->released=1;
}
static void production_button_observe(void *context)
{
 struct production_button_observer *o=context;
 if(!o->process->frontend||o->process->gameplay!=o->game||
    o->process->published_game_module!=o->game||o->process->frontend->game_loop!=o->loop||
    o->loop->current!=o->game->module_parent||o->loop->mode||!o->process->frontend->actions||
    o->process->frontend->actions->controller_slots[0]!=o->pad){o->error=EIO;return;}
 if(o->game->state_service.current_present&&o->game->state_service.current==3&&
    !o->game->state_service.entry_incomplete&&!o->game->state_two.active)o->seen_state_three=1;
 if(!o->pad->controls||o->pad->controls->count<=8){o->error=ENODATA;return;}
 const struct ssx3_native_game_control *c=&o->pad->controls->controls[8];
 if(!o->pressed&&c->value>0.0f&&c->pressed){
  o->pressed=1;fprintf(stderr,"HUD47_PRODUCTION_BUTTON_DOWN cycle=%u\n",o->cycle);fflush(stderr);
 }
 if(o->pressed&&!c->active&&c->value==0.0f)o->released=1;
}
static int production_pad_action(struct ssx3_native_game_process_context *p,unsigned cycle,unsigned *step,const char *name,unsigned control)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_native_ui_controller *pad=p->frontend->actions->controller_slots[0];
 if(!g||!loop||!pad||!pad->controls||control>=(unsigned)pad->controls->count)return ENODATA;
 if(loop->input_observer||loop->input_observer_context)return EBUSY;
 const struct ssx3_native_game_control *initial=&pad->controls->controls[control];
 if(initial->active||initial->value>0.0f)return EBUSY;
 struct production_pad_observer observation={pad,cycle,++*step,control,0,0,0};
 loop->input_observer_context=&observation;loop->input_observer=production_pad_observe;
 double deadline=active_draw_time()+45.0;int result=0;
 fprintf(stderr,"HUD47_PRODUCTION_PAD_REQUEST cycle=%u step=%u control=%s\n",cycle,observation.request,name);fflush(stderr);
 while(!observation.released){
  int e=production_loop_frame(p);if(e){result=e;break;}
  if(p->gameplay!=g||loop->current!=g->module_parent){result=EIO;break;}
  if(observation.error){result=observation.error;break;}
  if(active_draw_time()>deadline){
   const struct ssx3_native_game_control *c=&pad->controls->controls[control];int32_t selected=-1;int native=0;
   int selected_ok=ssx3_game_services_active_controller(p->frontend->services,0,&selected,&native);
   fprintf(stderr,"HUD47_PRODUCTION_PAD_TIMEOUT cycle=%u step=%u selected=%d selection_ok=%d selection_error=%d handle=%d count=%d value=%g active=%u pressed=%u repeat=%u age=%d updates=%u state=%d pending=%d\n",cycle,observation.request,selected,selected_ok,native,ssx3_native_controller_has_handle(pad->device),pad->controls->count,(double)c->value,(unsigned)c->active,(unsigned)c->pressed,(unsigned)c->repeat,c->change_age,atomic_load_explicit(&loop->game_updates,memory_order_relaxed),g->state_service.current,g->state_service.pending);
   result=ETIMEDOUT;break;}
 }
 loop->input_observer=NULL;loop->input_observer_context=NULL;
 return result;
}
static struct ssx3_ui_context *production_pause_context(struct ssx3_native_gameplay_state *g,unsigned kind)
{
 for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next){
  if(!(c->state_flags&0x20u)||((c->state_flags>>8)&63u)!=5u)continue;
  if((kind==0&&c==g->pause_frame.context)||(kind==1&&ssx3_gameplay_pause_options_is_context(c))||
     (kind==2&&ssx3_gameplay_audio_menu_is_context(c))||
     (kind==3&&ssx3_gameplay_world_map_is_context(c))||(kind==4&&ssx3_gameplay_session_map_is_context(c)))return c;
 }
 return NULL;
}
static int production_pause_wait(struct ssx3_native_game_process_context *p,unsigned kind)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;double deadline=active_draw_time()+45.0;
 while(!production_pause_context(g,kind)){
  int e=production_loop_frame(p);if(e)return e;if(p->gameplay!=g)return EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 struct ssx3_ui_context *context=production_pause_context(g,kind);
 uint32_t frames=p->frontend->renderer->frame_number;
 while(p->frontend->renderer->frame_number-frames<2u){
  int e=production_loop_frame(p);if(e)return e;
  if(p->gameplay!=g||production_pause_context(g,kind)!=context)return EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 return 0;
}
static int production_pause_select(struct ssx3_native_game_process_context *p,unsigned cycle,unsigned *step,uint32_t command)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 for(unsigned n=0;n<16;n++){
  struct ssx3_ui_context *c=production_pause_context(g,0);if(!c)return ENODATA;
  struct ssx3_ui_object *object=NULL;
  for(struct ssx3_ui_screen *screen=c->first_screen;screen&&!object;screen=screen->next_screen)
   object=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("Menu"));
  if(!object||!object->definition||object->definition->node_kind!=3)return ENODATA;
  struct ssx3_ui_menu *menu=(void *)object;if(!menu->selected)return ENODATA;
  fprintf(stderr,"HUD47_PRODUCTION_PAUSE_SELECTION cycle=%u actual_command=%u target_command=%u index=%u\n",cycle,menu->selected->command,command,menu->selected_index);
  if(menu->selected->command==command)return production_pad_action(p,cycle,step,"a",8);
  int e=production_pad_action(p,cycle,step,"down",1);if(e)return e;
 }
 return ENOENT;
}
static struct ssx3_ui_object *production_map_node(struct ssx3_ui_context *context,const char *name)
{
 if(!context)return NULL;for(struct ssx3_ui_screen *screen=context->first_screen;screen;screen=screen->next_screen){
  struct ssx3_ui_object *node=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id(name));if(node)return node;}
 return NULL;
}
static int production_map_content(struct ssx3_native_game_process_context *p,unsigned kind)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;if(!g||!p->map_textures||!p->frontend->renderer)return ENODATA;
 double deadline=active_draw_time()+45.0;struct ssx3_ui_context *context=NULL;int32_t selector=-1;
 for(;;){context=production_pause_context(g,kind);if(!context)return ENODATA;
  if(kind==3&&(!p->frontend->audio||!p->frontend->audio->map_in_use||p->frontend->audio->map_owner!=context))return ENODATA;
  if(kind==4&&!p->ai_paths.world_borrowers)return ENODATA;
  struct ssx3_ui_object *node=production_map_node(context,"MapPic");if(!node||!node->definition||node->definition->node_kind!=1)return ENODATA;
  struct ssx3_ui_sprite *sprite=(void *)node;selector=sprite->fallback_texture_selector;int matches=0;int16_t drawn=-1;float uv[4][2];
  if(!sprite->texture&&selector>0&&(node->flags&0x40u)&&ssx3_ui_sprite_texture_coordinates(sprite,&drawn,uv)&&drawn==selector)for(unsigned i=0;i<5;i++){
   struct ssx3_map_texture_slot *slot=&p->map_textures->slots[i];
   if(slot->reservation&&slot->state==3&&slot->texture==selector&&ssx3_renderer_texture_image(&p->frontend->renderer->textures,(unsigned)selector))++matches;
  }
  if(matches==1)break;if(matches>1)return EINVAL;
  int e=production_loop_frame(p);if(e)return e;if(p->gameplay!=g)return EIO;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 if(kind==4){unsigned location=0,indicator=0,visited=0;
  for(struct ssx3_ui_screen *screen=context->first_screen;screen;screen=screen->next_screen)for(struct ssx3_ui_object *v=screen->first;v;v=v->next){
   if(v->definition)continue;struct ssx3_ui_sprite *sprite=(void *)v;if(!sprite->texture)continue;
   uint32_t id=sprite->texture->identifier;location+=id==ssx3_ui_name_id("location");indicator+=id==ssx3_ui_name_id("indicator");visited+=id==ssx3_ui_name_id("dot_visited");}
  if(!location||!indicator||!visited)return ENODATA;
  fprintf(stderr,"HUD47_MAP_MARKERS_PASS location=%u indicator=%u visited=%u\n",location,indicator,visited);
 }
 fprintf(stderr,"HUD47_MAP_TEXTURE_PASS kind=%u selector=%d actual_MapPic_uploaded_map\n",kind,selector);return 0;
}
static int production_map_popup(struct ssx3_ui_context *context)
{struct ssx3_ui_object *popup=production_map_node(context,"ConfirmPopup");return popup&&(popup->flags&0x40u);}
static struct ssx3_ui_object *production_map_selected_item(struct ssx3_ui_object *object)
{
 if(!object||!object->definition||object->definition->node_kind!=3)return NULL;
 struct ssx3_ui_menu *menu=(void *)object;if(menu->selected_index<menu->window_start)return NULL;
 struct ssx3_ui_object *item=menu->group.first;unsigned offset=(unsigned)menu->selected_index-(unsigned)menu->window_start;
 while(offset--&&item)item=item->next;return item;
}
static int production_world_selected(struct ssx3_native_game_process_context *p,struct ssx3_ui_context *context,int32_t *event)
{
 struct ssx3_game_mode_process *m=&p->game_mode;struct ssx3_ui_object *object=NULL;
 if(m->map_stage==0){object=production_map_node(context,"SP_PeakList");if(!object||!object->definition||object->definition->node_kind!=3)return ENODATA;
  struct ssx3_ui_object *selected=production_map_selected_item(object);if(!selected||(selected->command!=1&&selected->command!=2))return EINVAL;
  *event=m->map_catalog.third[selected->command==1?12:16].id;return 0;}
 if(m->map_stage!=2||m->map_peak<0||m->map_peak>=3||m->map_group<0||m->map_group>=3)return EINVAL;
 static const char *const names[3][3]={{"Peak1RaceLocations","Peak1FreestyleLocations","Peak1FreerideLocations"},{"Peak2RaceLocations","Peak2FreestyleLocations","Peak2FreerideLocations"},{"Peak3RaceLocations","Peak3FreestyleLocations","Peak3FreerideLocations"}};
 object=production_map_node(context,names[m->map_peak][m->map_group]);if(!object||!object->definition||object->definition->node_kind!=3)return ENODATA;
 struct ssx3_ui_object *selected=production_map_selected_item(object);if(!selected)return ENODATA;unsigned i=selected->command;
 if((m->map_group==0&&i>=4)||(m->map_group==1&&i>=5)||(m->map_group==2&&i>=8))return ERANGE;
 *event=m->map_group==0?m->map_catalog.first[m->map_peak*4+i].id:m->map_group==1?m->map_catalog.second[m->map_peak*5+i].id:m->map_catalog.third[m->map_peak*8+i].id;return 0;
}
static int production_world_confirm(struct ssx3_native_game_process_context *p,unsigned cycle,unsigned *step,int32_t *expected)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 for(unsigned n=0;n<48;n++){
  struct ssx3_ui_context *context=production_pause_context(g,3);if(!context)return ENODATA;
  if(production_map_popup(context)){int e=production_world_selected(p,context,expected);if(e)return e;
   if(!getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION"))return production_pad_action(p,cycle,step,"a",8);
   if(*expected==5){production_map_destination=*expected;return production_pad_action(p,cycle,step,"a",8);}
   e=production_pad_action(p,cycle,step,"b",9);if(e)return e;e=production_pad_action(p,cycle,step,"down",1);if(e)return e;continue;}
  int before=p->game_mode.map_stage;
  if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")&&(before==0||before==1)){char name[32];if(before==0)snprintf(name,sizeof name,"SP_PeakList");else snprintf(name,sizeof name,"SPG_Peak%dGoals",p->game_mode.map_peak+1);
   struct ssx3_ui_object *selected=production_map_selected_item(production_map_node(context,name));if(!selected)return ENODATA;
   if(selected->command!=(before==0?0u:2u)){int e=production_pad_action(p,cycle,step,"down",1);if(e)return e;continue;}}
  int e=production_pad_action(p,cycle,step,"a",8);if(e)return e;
  context=production_pause_context(g,3);if(!context)return ENODATA;
  if(production_map_popup(context))continue;
  if(p->game_mode.map_stage==before){e=production_pad_action(p,cycle,step,"down",1);if(e)return e;}
 }
 return ENOENT;
}
static int production_map_pause_run(struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;unsigned step=0,kind=getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")?3:(cycle%2)?4:3,command=kind==3?11:10;
 int32_t stack=p->camera.frame_stack_index,flags=p->camera.frame_flags;
 int e=production_pad_action(p,cycle,&step,"start",4);if(e)return e;e=production_pause_wait(p,0);if(e)return e;
 if(!g->pause_frame.stack_owned||!g->pause_frame.sound_paused||p->camera.frame_stack_index!=stack+1)return EIO;
 for(unsigned visit=0;visit<2;visit++){
  e=production_pause_select(p,cycle,&step,command);if(e)return e;e=production_pause_wait(p,kind);if(e)return e;
  e=production_map_content(p,kind);if(e)return e;
  if(!visit){e=production_pad_action(p,cycle,&step,"b",9);if(e)return e;e=production_pause_wait(p,0);if(e)return e;
   if(production_pause_context(g,kind)||!g->pause_frame.stack_owned||!g->pause_frame.sound_paused||p->camera.frame_stack_index!=stack+1)return EBUSY;
   if(kind==3&&p->frontend->audio->map_in_use)return EBUSY;fprintf(stderr,"HUD47_MAP_BACK_PASS cycle=%u kind=%u\n",cycle,kind);}
 }
 if(cycle>=2&&!getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")){fprintf(stderr,"HUD47_MAP_ABORT_READY cycle=%u kind=%u\n",cycle,kind);return 0;}
 int target=kind==3?14:15;production_map_destination=-1;production_map_activated=0;production_map_destination_live=0;production_map_abort_retained=0;production_map_watch_target=target;production_map_watch_seen=0;production_map_preloaded=0;production_map_fifteen_exit=0;production_map_observation_count=0;production_map_last_current=production_map_last_pending=production_map_last_phase14=production_map_last_active14=production_map_last_active15=-1;
 if(kind==4){struct ssx3_ui_context *context=production_pause_context(g,kind);struct ssx3_ui_object *object=production_map_node(context,"SessionViewPoints");
  struct ssx3_ui_object *selected_item=production_map_selected_item(object);if(!selected_item)return ENODATA;
  int32_t expected=(int32_t)selected_item->command;
  e=production_pad_action(p,cycle,&step,"a",8);if(e)return e;context=production_pause_context(g,kind);if(!context||!production_map_popup(context))return ENODATA;
  e=production_pad_action(p,cycle,&step,"a",8);if(e)return e;int32_t selected=-1;
  e=ssx3_game_services_kind10_get_flag8(p->frontend->services,&selected);if(e)return e;if(selected!=expected)return EIO;}
 else {int32_t expected=-1;e=production_world_confirm(p,cycle,&step,&expected);if(e)return e;if(p->game_mode.selected_event!=expected)return EIO;}
 double deadline=active_draw_time()+90.0;
 while(!production_map_watch_seen||(kind==3&&getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")?(!production_map_preloaded||!production_map_activated||!production_map_destination_live):!(production_map_preloaded||production_map_fifteen_exit))){
  if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")&&(cycle==1||cycle==3)&&production_map_course5_load_pending(g)){
   const struct ssx3_course_requests *r=&g->course->requests;production_map_abort_retained=1;
   fprintf(stderr,"HUD47_MAP_PRELOAD_ABORT_READY cycle=%u select_phase=%u preload_started=%u member5=%u member38=%u queue=%u active_pass=%u\n",cycle,r->select_phase,g->state_fourteen.preload_started,r->state[5],r->state[38],r->count,r->active_pass);production_map_watch_target=0;return 0;}
  e=production_loop_frame(p);if(e)return e;if(p->gameplay!=g)return EIO;
  if(active_draw_time()>deadline){fprintf(stderr,"HUD47_MAP_CONTINUATION_STOP cycle=%u kind=%u seen=%d preload=%d exit15=%d current=%d previous=%d pending=%d entry=%d phase14=%u stage14=%u preload_owned=%u preload_started=%u stage15=%u active15=%u\n",cycle,kind,production_map_watch_seen,production_map_preloaded,production_map_fifteen_exit,g->state_service.current,g->state_service.previous,g->state_service.pending,g->state_service.entry_incomplete,g->state_fourteen.phase,g->state_fourteen.update_stage,(unsigned)g->state_fourteen.preload_owned,(unsigned)g->state_fourteen.preload_started,g->state_fifteen.entry_stage,g->state_fifteen.active);return ETIMEDOUT;}}
 if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")&&(cycle==1||cycle==3))fprintf(stderr,"HUD47_MAP_PRELOAD_ABORT_UNAVAILABLE cycle=%u naturally_retained_load_not_observed\n",cycle);
 if(kind==4&&!production_map_fifteen_exit)return EIO;
 if(kind==3&&getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")){if(production_map_destination!=5||!production_map_preloaded||!production_map_activated||!production_map_destination_live)return EIO;fprintf(stderr,"HUD47_MAP_DESTINATION_PASS cycle=%u event=%d preload=1 activated=1 archived_sections_ready=1\n",cycle,production_map_destination);}
 production_map_watch_target=0;if(p->camera.frame_stack_index>stack+1)return EIO;
 fprintf(stderr,"HUD47_MAP_CONFIRM_PASS cycle=%u kind=%u target=%d previous=%d current=%d pending=%d preload=%d exit15=%d\n",cycle,kind,target,g->state_service.previous,g->state_service.current,g->state_service.pending,production_map_preloaded,production_map_fifteen_exit);
 (void)flags;return 0;
}
static int production_map_reselect(struct ssx3_native_game_process_context *p,int32_t course)
{
 if(p->gameplay||p->published_game_module||p->frontend->game_loop->current||p->frontend->game_loop->next||ssx3_native_execution_manager_pending(p->frontend->game_loop->execution))return EBUSY;
 struct ssx3_game_services_owner *services=p->frontend->services;int native=0,matched=0;
 if(!ssx3_game_services_mode_session(services,1,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_course(services,course,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_category(services,4,&matched,&native)||!matched)return native?native:ENODATA;
 if(!ssx3_game_services_mode_event(services,12,&matched,&native)||!matched)return native?native:ENODATA;
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;return 0;
}
static int production_pause_run(struct ssx3_native_game_process_context *p,unsigned cycle)
{
 if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION"))return production_map_pause_run(p,cycle);
 struct ssx3_native_gameplay_state *g=p->gameplay;unsigned step=0;
 int32_t stack=p->camera.frame_stack_index,flags=p->camera.frame_flags;
 int e=production_pad_action(p,cycle,&step,"start",4);if(e)return e;
 e=production_pause_wait(p,0);if(e)return e;
 if(!g->pause_frame.stack_owned||!g->pause_frame.sound_paused||p->camera.frame_stack_index!=stack+1)return EIO;
 unsigned child=cycle?2:1;
 e=production_pause_select(p,cycle,&step,child==1?3:4);if(e)return e;
 e=production_pause_wait(p,child);if(e)return e;
 e=production_pad_action(p,cycle,&step,"b",9);if(e)return e;
 e=production_pause_wait(p,0);if(e)return e;
 if(production_pause_context(g,child))return EIO;
 if(!cycle){
  e=production_pause_select(p,cycle,&step,1);if(e)return e;
  double deadline=active_draw_time()+45.0;
  while(g->pause_frame.context||g->pause_frame.stack_owned||g->pause_frame.sound){
   e=production_loop_frame(p);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
  }
  if(p->camera.frame_stack_index!=stack||p->camera.frame_flags!=flags||g->pause_audio_menu||g->pause_request_menu||g->pause_profile)return EIO;
 }else {
  if(!g->pause_frame.context||!g->pause_frame.sound_paused)return EIO;
  fprintf(stderr,"HUD47_PRODUCTION_PAUSE_ABORT_READY cycle=%u actual_Pause_retained_for_module_abort\n",cycle);
 }
 fprintf(stderr,"HUD47_PRODUCTION_PAUSE_PASS cycle=%u actual_loop_SDL_%s_Back_%s\n",cycle,child==1?"Options":"Audio",cycle?"retained_for_abort":"Return");return 0;
}
struct hud47_effect_observation {unsigned frames;uint32_t last_frame;int seen,error;};
static void hud47_observe_effect(void *payload,unsigned view,int32_t kind,struct ssx3_renderer *r,
 struct ssx3_glyph_command *first,struct ssx3_glyph_command *last)
{
 struct hud47_effect_observation *o=payload;if(view||kind!=25)return;
 if(!r||!first||!last||last<first||!r->mapped_quad_vertices){o->error=EIO;return;}
 struct ssx3_glyph_vertex *vertices=r->mapped_quad_vertices;
 for(struct ssx3_glyph_command *it=first;it<last;it++){
  if(it->first_vertex<0||(unsigned)it->first_vertex>=r->quad_vertices_used){o->error=EIO;return;}
  if(vertices[(unsigned)it->first_vertex].color>>24){
   if(!o->seen||o->last_frame!=r->frame_number){o->last_frame=r->frame_number;o->seen=1;++o->frames;}
   return;
  }
 }
}
static int production_hud_effect_observe(struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 struct ssx3_ui_context *context=g&&g->ui?ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud")):NULL;
 if(!context||!g->players||g->players->human_count!=1||p->game_mode.selection.category!=4||p->game_mode.selection.event!=12)return ENODATA;
 struct ssx3_hud_notice *h=(void *)context;struct hud47_effect_observation o={0};
 if(h->effect_observer||h->effect_observer_data)return EBUSY;
 struct ssx3_player *player=g->players->humans[0];int32_t profile_value=0;
 if(!player||h->player_view_id[0]<0||h->player_view_id[0]>=g->players->player_count||
    g->players->players[h->player_view_id[0]]!=player||!player->metrics||!player->metrics->hud||player->metrics->hud_count<=25||
    player->metrics->hud[25].kind!=25||!player->metrics->hud[25].timing_initialized)return ENODATA;
 int e=ssx3_game_services_hud_progress(p->frontend->services,player,&profile_value);if(e)return e;
 if(player->metrics->hud[25].value!=profile_value||!h->configuration||(h->configuration->current.values&3u)!=0u)return ENODATA;
 struct ssx3_renderer *renderer=p->frontend->renderer;if(!renderer)return ENODATA;
 uint32_t start_frame=renderer->frame_number;double deadline=active_draw_time()+30.0;
 h->effect_observer=hud47_observe_effect;h->effect_observer_data=&o;
 while(!o.error&&o.frames<2){
  e=production_loop_frame(p);if(e)break;
  if(p->gameplay!=g||!g->ui||ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))!=context){e=EIO;break;}
  if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
 }
 if(p->gameplay==g&&g->ui&&ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))==context){h->effect_observer=NULL;h->effect_observer_data=NULL;}
 if(e)return e;if(o.error)return o.error;
 if(renderer->frame_number-start_frame<2u)return EIO;
 fprintf(stderr,"HUD47_EFFECT25_PASS cycle=%u profile=%d visible_frames=%u actual_profile_metrics_event12_HUD_and_Vulkan\n",cycle,profile_value,o.frames);
 return 0;
}
struct hud47_score_observation {unsigned frames[2];uint32_t last_frame[2];int seen[2],error;};
static void hud47_observe_score(void *payload,unsigned view,int32_t kind,struct ssx3_renderer *r,
 struct ssx3_glyph_command *first,struct ssx3_glyph_command *last)
{
 struct hud47_score_observation *o=payload;if(view>=2||kind!=7)return;
 if(!r||!first||!last||last<first||!r->mapped_quad_vertices){o->error=EIO;return;}
 struct ssx3_glyph_vertex *vertices=r->mapped_quad_vertices;
 for(struct ssx3_glyph_command *it=first;it<last;it++){
  if(it->first_vertex<0||(unsigned)it->first_vertex>=r->quad_vertices_used){o->error=EIO;return;}
  if(vertices[(unsigned)it->first_vertex].color>>24){
   if(!o->seen[view]||o->last_frame[view]!=r->frame_number){o->last_frame[view]=r->frame_number;o->seen[view]=1;++o->frames[view];}
   return;
  }
 }
}
static int production_hud_score_observe(struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 struct ssx3_ui_context *context=g&&g->ui?ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud")):NULL;
 if(!context||!g->players||g->players->human_count!=2||p->game_mode.selection.category!=3||p->game_mode.selection.event!=2)return ENODATA;
 struct ssx3_hud_notice *h=(void *)context;struct hud47_score_observation o={0};
 if(h->effect_observer||h->effect_observer_data)return EBUSY;
 if(!h->configuration||(h->configuration->current.values&3u)!=0u)return ENODATA;
 double deadline=active_draw_time()+120.0;int e=0,ready=0;
 while(!ready){
  ready=(h->hud_flags&2u)!=0;
  for(unsigned i=0;i<2;i++){
   struct ssx3_player *player=g->players->humans[i];
   if(!player||h->player_view_id[i]<0||h->player_view_id[i]>=g->players->player_count||
      g->players->players[h->player_view_id[i]]!=player||!player->metrics||!player->metrics->hud||player->metrics->hud_count<=7)return EIO;
   if(player->metrics->hud[7].kind!=7||!player->metrics->hud[7].timing_initialized||
      player->metrics->hud[7].value!=player->metrics->statistics.total_score||
      ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f)!=SSX3_NUM_LESS||
      !(((~h->view_activation[i].source_80&h->hud_flags)|h->view_activation[i].source_84)&2u))ready=0;
  }
  if(ready)break;
  e=production_loop_frame(p);if(e)return e;
  if(p->gameplay!=g||!g->ui||ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))!=context||!g->players||g->players->human_count!=2)return EIO;
  if(active_draw_time()>deadline){
   fprintf(stderr,"HUD47_SCORE_PRODUCER_STOP cycle=%u state=%d entry=%d flags=%08x kind=%d/%d contact=%g/%g\n",cycle,g->state_service.current,g->state_service.entry_incomplete,h->hud_flags,g->players->humans[0]->metrics->hud[7].kind,g->players->humans[1]->metrics->hud[7].kind,(double)g->players->humans[0]->contact_elapsed_4d0,(double)g->players->humans[1]->contact_elapsed_4d0);
   return ETIMEDOUT;
  }
 }
 struct ssx3_renderer *renderer=p->frontend->renderer;if(!renderer)return ENODATA;
 uint32_t start_frame=renderer->frame_number;deadline=active_draw_time()+30.0;
 h->effect_observer=hud47_observe_score;h->effect_observer_data=&o;
 while(!o.error&&(o.frames[0]<2||o.frames[1]<2)){
  e=production_loop_frame(p);if(e)break;
  if(p->gameplay!=g||!g->ui||ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))!=context){e=EIO;break;}
  if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
 }
 if(p->gameplay==g&&g->ui&&ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))==context){h->effect_observer=NULL;h->effect_observer_data=NULL;}
 if(e)return e;if(o.error)return o.error;if(renderer->frame_number-start_frame<2u)return EIO;
 fprintf(stderr,"HUD47_EFFECT7_PASS cycle=%u visible_frames=%u/%u actual_score_metrics_event2_HUD_and_Vulkan\n",cycle,o.frames[0],o.frames[1]);
 return 0;
}
struct hud47_trick_observation {unsigned frames;uint32_t last_frame;int seen,error,armed;};
static void hud47_observe_trick(void *payload,unsigned view,int32_t kind,struct ssx3_renderer *r,
 struct ssx3_glyph_command *first,struct ssx3_glyph_command *last)
{
 struct hud47_trick_observation *o=payload;if(view||kind!=1||!o->armed)return;
 if(!r||!first||!last||last<first||!r->mapped_quad_vertices){o->error=EIO;return;}
 struct ssx3_glyph_vertex *vertices=r->mapped_quad_vertices;
 for(struct ssx3_glyph_command *it=first;it<last;it++){
  if(it->first_vertex<0||(unsigned)it->first_vertex>=r->quad_vertices_used){o->error=EIO;return;}
  if(vertices[(unsigned)it->first_vertex].color>>24){
   if(!o->seen||o->last_frame!=r->frame_number){o->last_frame=r->frame_number;o->seen=1;++o->frames;}
   return;
  }
 }
}
struct hud47_trick_input_observation {
 struct ssx3_native_game_process_context *process;struct ssx3_native_gameplay_state *game;
 struct ssx3_native_game_loop *loop;struct ssx3_ui_context *context;
 struct ssx3_player *player;struct ssx3_native_ui_controller *pad;
 struct hud47_trick_observation *draw;unsigned cycle,stage;uint32_t charge_start;int error,x_seen,trace_seen,trace_state,trace_manager,trace_mode,trace_submode,trace_selection;
 uint32_t move_start,release_tick;unsigned move_done,attempt;
};
static int hud47_trick_owners_live(const struct hud47_trick_input_observation *o)
{
 struct ssx3_native_game_process_context *p=o->process;struct ssx3_native_gameplay_state *g=o->game;
 if(!p||p->gameplay!=g||!p->frontend||p->frontend->game_loop!=o->loop||!p->frontend->actions||
    p->frontend->actions->controller_slots[0]!=o->pad||!o->pad||!o->pad->controls||o->pad->controls->count<=10||
    !g->module_parent||o->loop->current!=g->module_parent||!g->ui||
    ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))!=o->context||
    !g->players||g->players->human_count!=2||g->players->humans[0]!=o->player)return 0;
 struct ssx3_hud_notice *h=(void *)o->context;int32_t id=h->player_view_id[0];
 return id>=0&&id<g->players->player_count&&g->players->players[id]==o->player&&
  o->player&&o->player->input==o->pad&&o->player->metrics&&o->player->metrics->hud&&o->player->metrics->hud_count>1;
}
static void hud47_trick_input_update(void *payload)
{
 struct hud47_trick_input_observation *o=payload;if(o->error||o->stage==7)return;
 if(!hud47_trick_owners_live(o)){o->error=EIO;return;}
 struct ssx3_native_gameplay_state *g=o->game;struct ssx3_player *p=o->player;
 const struct ssx3_native_game_control *a=&o->pad->controls->controls[8],*x=&o->pad->controls->controls[10],*up=&o->pad->controls->controls[0];
 if(!o->trace_seen||o->trace_state!=g->state_service.current||o->trace_manager!=g->players->state||
    o->trace_mode!=p->physics.mode||o->trace_submode!=p->physics.submode||o->trace_selection!=p->physics.animation_state.selection_state){
  o->trace_seen=1;o->trace_state=g->state_service.current;o->trace_manager=g->players->state;
  o->trace_mode=p->physics.mode;o->trace_submode=p->physics.submode;o->trace_selection=p->physics.animation_state.selection_state;
  fprintf(stderr,"HUD47_TRICK_STATE cycle=%u stage=%u state=%d pending=%d manager=%d tick=%u physics=%d/%d selection=%d up=%g contact=%g\n",
   o->cycle,o->stage,g->state_service.current,g->state_service.pending,g->players->state,g->players->tick,
   p->physics.mode,p->physics.submode,p->physics.animation_state.selection_state,(double)up->value,(double)p->contact_elapsed_4d0);
 }
 if((o->stage==3||o->stage==4||o->stage==5)&&g->players->tick%30u==0){
  int action=0;if(!o->pad->actions||!ssx3_native_action_test(o->pad->actions,o->pad->controls,0x1fu,&action)){o->error=EIO;return;}
  struct ssx3_menu_animation_owner *animation=p->load_prefix.animation.animation;
  struct ssx3_menu_animation_node *node=animation&&animation->lists?animation->lists[2].head:NULL;
  fprintf(stderr,"HUD47_TRICK_ADMISSION cycle=%u stage=%u tick=%u physics=%d/%d action=%d selection=%d phase=%d clip=%u events=%llx time=%g end=%g score=%g x=%g charge=%g\n",
   o->cycle,o->stage,g->players->tick,p->physics.mode,p->physics.submode,action,p->physics.rotation_pose.selection,p->physics.rotation_pose.trick_phase,
   animation?animation->current[2]:UINT32_MAX,(unsigned long long)(node?node->event_active:0),
   node?(double)node->channel[0].time:0.0,node?(double)node->channel[0].end_time:0.0,
   (double)p->metrics->trick.score,(double)x->value,(double)p->channels[SSX3_PLAYER_CAMERA_290].current);
 }
 switch(o->stage){
 case 0:
  if(g->state_service.current_present&&(g->state_service.current==3||g->state_service.current==4)&&
     !g->state_service.entry_incomplete&&g->state_service.pending!=5&&p->physics.mode==3&&p->physics.submode==6&&
     p->physics.animation_state.selection_state==2){
   if(up->value!=0.0f){o->error=EBUSY;return;}
   o->stage=8;fprintf(stderr,"HUD47_TRICK_UP_REQUEST cycle=%u\n",o->cycle);fflush(stderr);break;
  }
  if(g->state_service.current_present&&g->state_service.current==4&&g->state_service.previous==3&&
     !g->state_service.pending&&!g->state_service.entry_incomplete&&!g->state_service.state_four_stage&&
     p->physics.mode==0&&p->physics.submode==0){
   if(a->value!=0.0f||x->value!=0.0f){o->error=EBUSY;return;}
   if(!p->track.other_path)break;
   if(!o->move_done){if(up->value!=0.0f){o->error=EBUSY;return;}
    o->stage=11;fprintf(stderr,"HUD47_TRICK_MOVE_REQUEST cycle=%u\n",o->cycle);fflush(stderr);break;}
   if(up->value!=0.0f)break;
   ++o->attempt;o->release_tick=g->players->tick;o->stage=1;fprintf(stderr,"HUD47_TRICK_A_REQUEST cycle=%u attempt=%u\n",o->cycle,o->attempt);fflush(stderr);
  }break;
 case 1:
  if(p->physics.submode==2&&a->value>0.0f){o->charge_start=g->players->tick;o->stage=2;}
  else if(a->value>0.0f&&p->physics.mode==1){goto trick_retry;}
  break;
 case 2:
  if(a->value<=0.0f){o->error=ENODATA;return;}
  if(p->physics.submode!=2){goto trick_retry;}
  if(g->players->tick-o->charge_start>=30u&&
     ssx3_native_original_compare_f32(p->channels[SSX3_PLAYER_CAMERA_290].target,1.0f)==SSX3_NUM_EQUAL&&
     ssx3_native_original_compare_f32(p->channels[SSX3_PLAYER_CAMERA_290].current,1.0f)==SSX3_NUM_EQUAL){
   o->stage=10;fprintf(stderr,"HUD47_TRICK_X_REQUEST cycle=%u attempt=%u\n",o->cycle,o->attempt);fflush(stderr);
  }break;
 case 10:
  if(a->value<=0.0f||up->value!=0.0f){o->error=ENODATA;return;}
  if(p->physics.submode!=2){goto trick_retry;}
  if(x->value>0.0f){o->stage=3;o->release_tick=g->players->tick;fprintf(stderr,"HUD47_TRICK_X_BUFFERED cycle=%u attempt=%u\nHUD47_TRICK_A_RELEASE cycle=%u attempt=%u\n",o->cycle,o->attempt,o->cycle,o->attempt);fflush(stderr);}break;
 case 3:
  if(x->value<=0.0f){o->error=ENODATA;return;}
  if(p->physics.mode==1&&p->physics.submode==5&&a->value==0.0f){
   o->stage=4;o->x_seen=1;fprintf(stderr,"HUD47_TRICK_AIR_X_HELD cycle=%u attempt=%u tick=%u\n",o->cycle,o->attempt,g->players->tick);fflush(stderr);
  }else if(a->value==0.0f&&p->physics.mode==0&&p->physics.submode==0&&g->players->tick-o->release_tick>=120u)goto trick_retry;
  break;
 case 4:
  if(x->value<=0.0f){o->error=ENODATA;return;}
  if(p->physics.mode!=1||p->physics.submode!=5)goto trick_retry;
  if(x->value>0.0f)o->x_seen=1;
  if(o->x_seen&&p->physics.submode==5&&p->physics.rotation_pose.selection==0&&p->physics.rotation_pose.trick_phase>=2&&
     ssx3_native_original_compare_f32(p->metrics->trick.score,0.0f)==SSX3_NUM_GREATER){o->draw->armed=1;o->stage=5;}break;
 case 5:
  if(o->draw->error){o->error=o->draw->error;return;}
  if(o->draw->frames>=2){o->stage=6;fprintf(stderr,"HUD47_TRICK_X_RELEASE cycle=%u attempt=%u\n",o->cycle,o->attempt);fflush(stderr);}
  break;
 case 6:
  if(x->value==0.0f)o->stage=7;break;
 case 11:
  if(up->value>0.0f){o->move_start=g->players->tick;o->stage=12;
   fprintf(stderr,"HUD47_TRICK_MOVEMENT_DOWN cycle=%u tick=%u position=%g/%g/%g distance=%g\n",o->cycle,g->players->tick,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],(double)p->track.other_distance);}
  break;
 case 12:
  if(up->value<=0.0f){o->error=ENODATA;return;}
  if(g->players->tick-o->move_start>=30u){o->stage=13;fprintf(stderr,"HUD47_TRICK_MOVE_RELEASE cycle=%u\n",o->cycle);fflush(stderr);}
  break;
 case 13:
  if(up->value==0.0f){o->move_done=1;o->stage=0;
   fprintf(stderr,"HUD47_TRICK_MOVEMENT_RELEASED cycle=%u tick=%u position=%g/%g/%g distance=%g\n",o->cycle,g->players->tick,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],(double)p->track.other_distance);}
  break;
 case 14:
  if(x->value==0.0f&&a->value==0.0f&&p->physics.mode==0&&p->physics.submode==0){o->stage=0;o->x_seen=0;}
  break;
 case 8:
  if(up->value>0.0f&&p->physics.animation_state.selection_state==3){
   o->stage=9;fprintf(stderr,"HUD47_TRICK_UP_RELEASE cycle=%u\n",o->cycle);fflush(stderr);
  }break;
 case 9:
  if(up->value==0.0f)o->stage=0;break;
 }
 return;
trick_retry:
 fprintf(stderr,"HUD47_TRICK_RETRY cycle=%u attempt=%u tick=%u elapsed_ticks=%u physics=%d/%d surface=%d position=%g/%g/%g distance=%g score=%g phase=%d frames=%u\n",o->cycle,o->attempt,g->players->tick,g->players->tick-o->release_tick,p->physics.mode,p->physics.submode,p->surface_material_index,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],(double)p->track.other_distance,(double)p->metrics->trick.score,p->physics.rotation_pose.trick_phase,o->draw->frames);
 o->draw->armed=0;o->draw->frames=0;o->draw->seen=0;o->stage=14;
 fprintf(stderr,"HUD47_TRICK_A_RELEASE cycle=%u attempt=%u\nHUD47_TRICK_X_RELEASE cycle=%u attempt=%u\n",o->cycle,o->attempt,o->cycle,o->attempt);fflush(stderr);
}
static int replay41_enclosing_probe(struct player_speech_fixture *,struct ssx3_native_game_process_context *);
static int replay41_live_class0(const struct ssx3_grid_actor_process *actors)
{
 for(const struct ssx3_grid_actor *a=actors->buckets[1].active.first;a;a=a->next)
  if(a->source_class==0&&a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0&&a->object)return 1;
 return 0;
}
static int production_hud_trick_observe(struct player_speech_fixture *fixture,struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_ui_context *context=g&&g->ui?ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud")):NULL;
 struct ssx3_native_ui_controller *pad=p->frontend->actions->controller_slots[0];
 if(!context||!g->players||g->players->human_count!=2||p->game_mode.selection.category!=3||p->game_mode.selection.event!=2||
    !pad||!pad->controls||pad->controls->count<=10||loop->input_observer||loop->input_observer_context)return ENODATA;
 struct ssx3_hud_notice *h=(void *)context;struct ssx3_player *player=g->players->humans[0];
 struct hud47_trick_observation draw={0};
 struct hud47_trick_input_observation input={.process=p,.game=g,.loop=loop,.context=context,.player=player,.pad=pad,.draw=&draw,.cycle=cycle};
 if(!hud47_trick_owners_live(&input)||!h->configuration||(h->configuration->current.values&3u)!=0u||
    h->effect_observer||h->effect_observer_data)return ENODATA;
 double deadline=active_draw_time()+120.0;int e=0,class0_probed=0;
 h->effect_observer=hud47_observe_trick;h->effect_observer_data=&draw;
 loop->input_observer=hud47_trick_input_update;loop->input_observer_context=&input;
 while(!input.error&&input.stage!=7){
  e=production_loop_frame(p);if(e)break;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_CLASS0_PROBE")&&!class0_probed&&g->actor_registry&&replay41_live_class0(&g->actor_registry->actors)){
   e=replay41_enclosing_probe(fixture,p);if(e)break;class0_probed=1;
  }
  if(!hud47_trick_owners_live(&input)){e=EIO;break;}
  if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
 }
 loop->input_observer=NULL;loop->input_observer_context=NULL;
 int owners_live=hud47_trick_owners_live(&input);
 if(p->gameplay==g&&g->ui&&ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))==context){h->effect_observer=NULL;h->effect_observer_data=NULL;}
 if(!e)e=input.error;if(!e&&(!owners_live||input.stage!=7||!input.x_seen||draw.frames<2))e=ENODATA;
 if(!e){fprintf(stderr,"HUD47_EFFECT1_PASS cycle=%u visible_frames=%u real_ground_A_air_X_method_metrics_and_Vulkan\n",cycle,draw.frames);return 0;}
 fprintf(stderr,"HUD47_TRICK_STOP cycle=%u stage=%u error=%d state=%d manager=%d tick=%u physics=%d/%d score=%g trick_phase=%d fx1=%d a=%g x=%g start_selection=%d up=%g\n",cycle,input.stage,e,
  owners_live?g->state_service.current:-1,owners_live?g->players->state:-1,owners_live?g->players->tick:0,
  owners_live?player->physics.mode:-1,owners_live?player->physics.submode:-1,owners_live?(double)player->metrics->trick.score:0.0,
  owners_live?player->physics.rotation_pose.trick_phase:-1,owners_live?player->metrics->hud[1].kind:-1,
  owners_live?(double)pad->controls->controls[8].value:0.0,owners_live?(double)pad->controls->controls[10].value:0.0,
  owners_live?player->physics.animation_state.selection_state:-1,owners_live?(double)pad->controls->controls[0].value:0.0);
 return e;
}
#include "replay41_enclosing_probe.inc"
struct replay41_results_admission {struct ssx3_native_game_process_context *process;int error;};
static void replay41_results_admission_source(void *payload)
{
 struct replay41_results_admission *o=payload;struct ssx3_native_game_process_context *p=o->process;
 struct ssx3_native_gameplay_state *g=p?p->gameplay:NULL;struct ssx3_game_services_owner *services=p&&p->frontend?p->frontend->services:NULL;
 if(!g||!g->players||!g->players->humans[0]||!g->players->humans[0]->metrics||!services){o->error=ENODATA;return;}
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow(services,&characters,&data);if(e){o->error=e;return;}
 int32_t profile=-1;if(!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>2){o->error=ERANGE;return;}
 struct ssx3_game_mode_selection saved={0};ssx3_game_mode_selection_capture(&saved,characters);
 if(saved.course<0||saved.course>=23||p->game_mode.map_catalog.course_id[saved.course]!=11||p->game_mode.selection.event!=2){o->error=ENODATA;return;}
 struct ssx3_game_score_entry (*scores)[5]=NULL;e=ssx3_game_services_scores_borrow(services,&scores);if(e||!scores){o->error=e?e:ENODATA;return;}
 int award_present=0;e=ssx3_game_services_kind_existing(services,13,&award_present);if(e){o->error=e;return;}
 struct ssx3_mode_award_words *award=NULL;if(award_present){e=ssx3_game_services_award_words_borrow(services,&award);if(e||!award){o->error=e?e:ENODATA;return;}}
 unsigned award_initialized=award&&award->initialized;uint32_t award_amount=award_initialized?award->amount:0;
 int32_t current,round,elapsed;uint8_t a,b;e=ssx3_game_mode_hud_state(&p->game_mode,&current,&round,&a,&elapsed,&b);if(e){o->error=e;return;}
 int reward=0;for(unsigned i=0;i<32;i++)for(unsigned j=0;j<10;j++)reward+=(int8_t)p->rider_awards.counts[i][j];
 const struct ssx3_frontend_rules *rules=&p->frontend->frontend_rules;
 int rule=rules->player[0].flags||rules->player[0].word4||rules->player[0].word8||rules->flags||rules->value;
 uint32_t min=UINT32_MAX;for(unsigned i=0;i<5;i++){uint32_t v;memcpy(&v,&scores[23][i].score,4);if(v<min)min=v;}
 int32_t score=g->players->humans[0]->metrics->statistics.total_score;
 fprintf(stderr,"REPLAY41_RESULTS_ADMISSION profile=%d current=%d event=%d category=%d score=%d minimum=%u rules=%d ranks=%d/%d reward=%d award_present=%d award_initialized=%u award=%u\n",
  profile,current,p->game_mode.selection.event,p->game_mode.selection.category,score,min,rule,data->results.leaderboard_rank[0],data->results.leaderboard_rank[1],reward,award_present,award_initialized,award_amount);
 if(current==3||reward>0||award_amount>0||data->results.leaderboard_rank[1]>=0||(!rule&&profile<2&&!min))o->error=ENOTSUP;
}
static int replay41_results_admit(struct ssx3_native_game_process_context *p)
{
 if(!p||!p->gameplay||!p->gameplay->module_parent||!p->gameplay->module_parent->source_actor)return ENODATA;
 struct replay41_results_admission o={.process=p};int e=0;
 if(!ssx3_native_actor_call(p->gameplay->module_parent->source_actor,replay41_results_admission_source,&o,&e))return e?e:EIO;
 return o.error;
}
struct replay41_final_five {
 struct ssx3_replay_restore restore;struct ssx3_replay_frame partial;
 struct ssx3_native_game_process_context *process;struct ssx3_replay_frame *frame;
 int operation,error,done;
};
static struct replay41_final_five *replay41_final_five_retained;
static void replay41_final_five_source(void *payload)
{
 struct replay41_final_five *o=payload;struct ssx3_native_game_process_context *p=o->process;o->done=0;
 if(o->operation==2){o->error=ssx3_replay_restore_abort(&o->restore,&o->done);return;}
 struct ssx3_replay_frame *frame=o->operation==1?&o->partial:o->frame;
 o->error=ssx3_replay_restore_continue(&o->restore,p->gameplay,frame,p->frontend->renderer,p->frontend->audio->owner,&o->done);
}
static int replay41_final_five_call(struct replay41_final_five *o)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;if(!g||!g->module_parent||!g->module_parent->source_actor)return ENODATA;
 int e=0;if(!ssx3_native_actor_call(g->module_parent->source_actor,replay41_final_five_source,o,&e))return e?e:EIO;return o->error;
}
static int replay41_final_five_cleanup(void)
{
 struct replay41_final_five *o=replay41_final_five_retained;if(!o)return 0;
 if(o->restore.stage){o->operation=2;int e=replay41_final_five_call(o);if(o->restore.stage)return e?e:EBUSY;}
 int e=ssx3_replay_frame_close(&o->partial);if(e)return e;free(o);replay41_final_five_retained=NULL;return 0;
}
static int replay41_final_five_probe(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;if(!g||!g->replay||replay41_final_five_retained)return EBUSY;
 struct ssx3_replay_frame *selected=NULL;int32_t phase=0,countdown=0;
 for(struct ssx3_replay_frame *v=g->replay->frames.recorded.first;v;v=v->next){if(v==g->replay->saved_frame)continue;
  int32_t current=0,a=0,b=0;int e=replay41_saved_five_fields(g,v,&current,&a,&b);if(e)return e;if(current==5){selected=v;phase=a;countdown=b;}}
 if(!selected||selected->bytes<2)return ENODATA;
 struct replay41_final_five *o=calloc(1,sizeof *o);if(!o)return ENOMEM;replay41_final_five_retained=o;o->process=p;o->frame=selected;
 int e=ssx3_replay_frame_bind_native(&o->partial,selected,selected->payload,selected->bytes-1);if(e)return e;
 o->operation=1;double deadline=active_draw_time()+60.0;
 do{e=replay41_final_five_call(o);if(o->restore.error)break;if(e&&e!=EBUSY&&e!=EAGAIN)return e;
  if(o->done)return EIO;e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}while(1);
 if(e!=ENODATA||o->done||!o->restore.stage)return EIO;
 unsigned char *cursor=o->partial.read_cursor;e=replay41_final_five_call(o);if(e!=ENODATA||cursor!=o->partial.read_cursor)return EIO;
 o->operation=2;e=replay41_final_five_call(o);if(e!=ENODATA||!o->done)return EIO;
 e=ssx3_replay_frame_close(&o->partial);if(e)return e;
 for(unsigned reuse=0;reuse<2;reuse++){
  o->operation=0;deadline=active_draw_time()+60.0;
  do{e=replay41_final_five_call(o);if(o->restore.error)return o->restore.error;if(e&&e!=EBUSY&&e!=EAGAIN)return e;
   if(!o->done){e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}}while(!o->done);
  if(!g->state_service.current_present||g->state_service.current!=5||g->state_service.state_five_phase!=phase||g->state_service.state_five_countdown!=countdown||
     !g->state_five.active||g->state_five.script!=g->script_channels||g->replay_restore_active||g->replay_restore_damaged)return EIO;
 }
 fprintf(stderr,"REPLAY41_FINAL_FIVE_COMPONENT_PASS actual_recorded_frame short_abort_recovery reuse=2 tick=%d\n",selected->tick);
 return replay41_final_five_cleanup();
}
static int replay41_trigger_fail(unsigned cycle,int error)
{fprintf(stderr,"REPLAY41_TRIGGER_MOVE_RELEASE cycle=%u\n",cycle);fflush(stderr);return error;}
static int replay41_authored_trigger(struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 double deadline=active_draw_time()+120.0;
 for(;;){
  if(p->game_mode.selection.session==0&&p->game_mode.selection.category==3&&p->game_mode.selection.event==2&&
     ((g->state_service.pending==1&&g->state_service.pending_argument==1)||
      (g->state_service.current_present&&(g->state_service.current==1||g->state_service.current==2||g->state_service.current==3)))){
   fprintf(stderr,"REPLAY41_TRIGGER_MOVE_RELEASE cycle=%u\n",cycle);
   fprintf(stderr,"REPLAY41_TRIGGER_TRANSITION cycle=%u source=authored_collision category=%d event=%d state=%d pending=%d\n",cycle,p->game_mode.selection.category,p->game_mode.selection.event,g->state_service.current,g->state_service.pending);fflush(stderr);return 0;
  }
  if(g->state_service.current_present&&g->state_service.current==4&&!g->state_service.entry_incomplete)break;
  int e=production_loop_frame(p);if(e)return replay41_trigger_fail(cycle,e);
  if(p->gameplay!=g||loop->current!=g->module_parent)return replay41_trigger_fail(cycle,EIO);
  if(active_draw_time()>deadline)return replay41_trigger_fail(cycle,ETIMEDOUT);
 }
 if(p->game_mode.selection.session!=0||p->game_mode.selection.category!=4||p->game_mode.selection.event!=12||!g->world||!g->players||!g->players->humans[0])return replay41_trigger_fail(cycle,ENODATA);
 struct ssx3_grid_world *world=&g->world->parent.grid.world;
 if(world->category_count<=15||!world->categories[15]||world->categories[15]->count[3]<=560)return replay41_trigger_fail(cycle,ENODATA);
 struct ssx3_grid_object *object=world->categories[15]->slots[3][560].object;
 if(!object||object->draw.lighting_subject.handle!=0x2300f)return replay41_trigger_fail(cycle,ENODATA);
 uint32_t selector=UINT32_MAX;int e=ssx3_grid_metadata_parent_select(&g->world->parent.metadata,object,2,&selector);if(e)return replay41_trigger_fail(cycle,e);
 if(selector!=0x20f)return replay41_trigger_fail(cycle,ENODATA);
 struct ssx3_player *human=g->players->humans[0];
 fprintf(stderr,"REPLAY41_TRIGGER_READY cycle=%u handle=%x selector=%x position=%g/%g/%g target=%g/%g/%g\n",cycle,object->draw.lighting_subject.handle,selector,(double)human->motion.position[0],(double)human->motion.position[1],(double)human->motion.position[2],(double)object->draw.lighting_subject.transform[12],(double)object->draw.lighting_subject.transform[13],(double)object->draw.lighting_subject.transform[14]);
 fprintf(stderr,"REPLAY41_TRIGGER_MOVE_REQUEST cycle=%u\n",cycle);fflush(stderr);
 int result=0,seen_input=0,turn=1,turn_sign=0,last_command=2,last_throttle=2;unsigned sequence=0,calibration=0;
 uint32_t last=g->players->tick,started=last;float prior_x=human->transform[4],prior_y=human->transform[5],best=INFINITY;
 while(p->game_mode.selection.category==4&&p->game_mode.selection.event==12){
  float dx=object->draw.lighting_subject.transform[12]-human->motion.position[0];
  float dy=object->draw.lighting_subject.transform[13]-human->motion.position[1];
  float fx=human->transform[4],fy=human->transform[5];float distance=sqrtf(dx*dx+dy*dy),norm=sqrtf(fx*fx+fy*fy);
  if(!isfinite(distance)||!isfinite(norm)||norm<0.01f||!isfinite(human->motion.position[2])||
     !isfinite(human->velocity[0])||!isfinite(human->velocity[1])||!isfinite(object->draw.lighting_subject.transform[14])){result=ERANGE;break;}
  uint32_t tick=g->players->tick;
  if(!sequence||tick-last>=24u){
   if(sequence){float response=prior_x*fy-prior_y*fx;
    if(!turn_sign&&last_command&&fabsf(response)>0.01f)turn_sign=(response>0)==(last_command>0)?1:-1;
    if(!turn_sign&&++calibration>=4){turn=-turn;calibration=0;}
   }
   float cross=(fx*dy-fy*dx)/(norm*(distance>1.0f?distance:1.0f));
   float dot=(fx*dx+fy*dy)/(norm*(distance>1.0f?distance:1.0f));
   if(turn_sign){if(fabsf(cross)<0.12f&&dot>0)turn=0;
    else if(fabsf(cross)<0.03f&&dot<0)turn=last_command?last_command:1;
    else turn=(cross>0?1:-1)*turn_sign;}
   float away=human->velocity[0]*dx+human->velocity[1]*dy;
   if(!isfinite(cross)||!isfinite(dot)||!isfinite(away)){result=ERANGE;break;}
   int throttle=dot< -0.3f&&away< -100.0f*(distance>1.0f?distance:1.0f)?1:-1;
   if(turn!=last_command||throttle!=last_throttle||!sequence){fprintf(stderr,"REPLAY41_TRIGGER_STEER cycle=%u sequence=%u x=%d y=%d\n",cycle,++sequence,turn*24000,throttle);fflush(stderr);last_command=turn;last_throttle=throttle;}
   if(distance<best-250.0f||tick-started>=600u){best=distance;started=tick;
    fprintf(stderr,"REPLAY41_TRIGGER_PROGRESS cycle=%u tick=%u position=%g/%g/%g heading=%g/%g velocity=%g/%g distance=%g cross=%g dot=%g steer=%d response_sign=%d input=%d\n",cycle,tick,(double)human->motion.position[0],(double)human->motion.position[1],(double)human->motion.position[2],(double)fx,(double)fy,(double)human->velocity[0],(double)human->velocity[1],(double)distance,(double)cross,(double)dot,turn,turn_sign,seen_input);}
   prior_x=fx;prior_y=fy;last=tick;
  }
  e=production_loop_frame(p);if(e){result=e;break;}
  if(p->gameplay!=g||loop->current!=g->module_parent){result=EIO;break;}
  struct ssx3_native_ui_controller *pad=p->frontend->actions->controller_slots[0];
  if(pad&&pad->controls&&pad->controls->count>1&&(pad->controls->controls[0].value>0.0f||pad->controls->controls[1].value>0.0f))seen_input=1;
  if(active_draw_time()>deadline){result=ETIMEDOUT;break;}
 }
 fprintf(stderr,"REPLAY41_TRIGGER_MOVE_RELEASE cycle=%u\n",cycle);fflush(stderr);
 if(result)return result;
 if(p->game_mode.selection.category!=3||p->game_mode.selection.event!=2)return EIO;
 fprintf(stderr,"REPLAY41_TRIGGER_TRANSITION cycle=%u source=authored_collision category=%d event=%d state=%d pending=%d\n",cycle,p->game_mode.selection.category,p->game_mode.selection.event,g->state_service.current,g->state_service.pending);
 return 0;
}
static int production_frame_admit(struct player_speech_fixture *,struct ssx3_native_game_process_context *);
static int production_frame_join(struct player_speech_fixture *,struct ssx3_native_game_process_context *,int);
struct replay_ui_driver {
 struct player_speech_fixture *fixture;struct ssx3_native_game_process_context *process;
 struct ssx3_native_gameplay_state *expected_game;struct ssx3_native_game_state *expected_module;
 unsigned cycle,step,signed_write,loaded,context_receipts,seen_sixteen,signature_verified,seen_signed_read;int want_write,want_load;
 struct ssx3_replay_file_header saved_header;char saved_directory[13];
};
static int replay_ui_active(const struct ssx3_ui_context *c)
{return c&&c->registered&&(c->state_flags&0x20u)&&((c->state_flags>>8)&63u)==5u&&!c->activation_pending&&!c->retirement_phase&&!c->input_pending;}
static struct ssx3_ui_engine *replay_ui_engine(struct replay_ui_driver *o)
{
 struct ssx3_native_first_state_process *f=o->process->frontend;
 if(o->process->gameplay&&o->process->published_game_module==o->process->gameplay&&
    f->game_loop&&f->game_loop->current==o->process->gameplay->module_parent&&!f->game_loop->mode&&o->process->gameplay->ui)return o->process->gameplay->ui;
 return f->published_frontend&&f->game_loop&&f->game_loop->current==&f->published_frontend->state&&!f->game_loop->mode?f->published_frontend->ui_engine:NULL;
}
static struct ssx3_ui_context *replay_ui_context(struct replay_ui_driver *o,unsigned kind)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;struct ssx3_ui_engine *ui=replay_ui_engine(o);if(!ui)return NULL;
 for(unsigned list=0;list<2;list++)for(struct ssx3_ui_context *c=list?ui->first_context:ui->first_primary_context;c;c=c->next){
  if(!replay_ui_active(c))continue;
  int frontend= o->process->frontend->published_frontend&&ui==o->process->frontend->published_frontend->ui_engine;
  if((kind==0||kind==4||kind==5||kind==6||kind==7||kind==12)&&!frontend)continue;
  if((kind==0&&c->identity==2)||(kind==1&&ssx3_gameplay_replay_ui_is_context(c))||
     (kind==2&&ssx3_gameplay_replay_save_is_context(c))||(kind==3&&g&&ssx3_gameplay_screen10_is_context(g,c))||
     (kind==4&&c->identity==24)||(kind==5&&c->identity==32)||(kind==6&&c->identity==33)||
     (kind==7&&c->identity==0)||(kind==12&&c->identity==1))return c;
  if(kind==8&&o->process->frontend->save_context&&c->parent==&o->process->frontend->save_context->fe.base&&production_map_node(c,"Option0"))return c;
  if((kind==9||kind==10)&&ssx3_gameplay_choice_is_context(c)){
   struct ssx3_ui_object *title=production_map_node(c,"title_quit");
   if(title&&title->definition&&title->definition->node_kind==7&&((struct ssx3_ui_text *)title)->text_key==ssx3_ui_name_id(kind==9?"kT_OVRCMNQuitGame":"kT_CMNSaveBeforeQuit"))return c;
  }
  if(kind==11&&g&&g->state_two.active&&g->state_two.hud_child==c)return c;
 }
 return NULL;
}
static int replay_ui_observe(struct replay_ui_driver *o)
{
 struct ssx3_native_first_state_process *f=o->process->frontend;struct ssx3_ui_engine *ui=replay_ui_engine(o);
 if(ui&&ui->native_error)return ui->native_error;
 struct ssx3_native_save_manager *m=f->save_manager;
 if(o->want_write&&m&&m->kind==SSX3_SAVE_MANAGER_REPLAY&&m->io_write&&m->write_final_done&&!m->io_owned){
  const struct ssx3_native_save_result *r=&m->io_result;
  if(r->native_error||r->progress_error||r->short_io||r->consumer_cancelled)return r->native_error?r->native_error:r->progress_error?r->progress_error:EIO;
  if(r->payload_bytes!=0x80000||r->header_bytes!=20||!r->signature_checked||!r->signature_valid)return EBADMSG;
  if(!o->signed_write){o->signed_write=1;fprintf(stderr,"REPLAY_UI_SIGNED_WRITE cycle=%u payload=%zu signature=%zu checked=%u valid=%u worker_owned=%u\n",o->cycle,r->payload_bytes,r->header_bytes,r->signature_checked,r->signature_valid,m->io_owned);fflush(stderr);}
 }
 struct ssx3_save_context_base *b=f->save_context;
 if(o->want_load&&!o->seen_signed_read&&b&&b->fe.base.identity==33&&b->preserve_replay&&
    b->io_kind==SSX3_SAVE_MANAGER_REPLAY&&!b->io_write&&!b->io_active&&m&&b->manager==m&&
    m->context==b&&m->kind==SSX3_SAVE_MANAGER_REPLAY&&!m->io_owned&&!m->io_write&&m->io_result.signature_checked){
  const struct ssx3_native_save_result *r=&m->io_result;
  if(r->native_error||r->progress_error||r->short_io||r->consumer_cancelled)return r->native_error?r->native_error:r->progress_error?r->progress_error:EIO;
  if(r->payload_bytes!=0x80000||r->header_bytes!=20||!r->signature_checked||!r->signature_valid)return EBADMSG;
  o->seen_signed_read=1;fprintf(stderr,"REPLAY_UI_SIGNED_READ cycle=%u load=%u actual_live_manager signature_checked_valid worker_consumed\n",o->cycle,o->loaded+1);fflush(stderr);
 }
 for(unsigned kind=0;kind<13;kind++)if(!(o->context_receipts&(1u<<kind))&&replay_ui_context(o,kind)){
  o->context_receipts|=1u<<kind;fprintf(stderr,"REPLAY_UI_CONTEXT cycle=%u kind=%u\n",o->cycle,kind);fflush(stderr);
 }
 return 0;
}
static int replay_ui_sync_body(struct replay_ui_driver *o)
{
 struct player_speech_fixture *f=o->fixture;struct ssx3_native_game_process_context *p=o->process;
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_native_game_state *old=f->production_retirement.module;struct ssx3_native_gameplay_state *game=f->production_retirement.game;
 if(old&&loop->current!=old&&loop->next!=old&&p->module_owner!=old&&p->gameplay!=game&&p->published_game_module!=game){
  f->production_retirement.observed_consumed=1;f->production_retirement.module=NULL;f->production_retirement.game=NULL;
  int e=production_frame_join(f,p,0);if(e)return e;
  fprintf(stderr,"REPLAY_UI_MODULE_CONSUMED cycle=%u real_loop_destroy_and_publication_retired\n",o->cycle);fflush(stderr);
 }
 struct ssx3_native_gameplay_state *g=p->gameplay;
 if(!f->shared_fixture.f&&loop->current&&ssx3_native_production_game_module_is(loop->current)&&p->module_owner==loop->current&&g&&p->published_game_module==g&&g->module_parent==loop->current&&!g->activation.stage&&g->field_a8_ready){
  int e=production_frame_admit(f,p);if(e)return e;f->production_retirement.module=loop->current;f->production_retirement.game=g;
  e=shared_fixture_body_ready(&f->shared_fixture);if(e)return e;
 }
 return 0;
}
static int replay_ui_frame(struct replay_ui_driver *o)
{
 int e=production_loop_frame(o->process);int cleanup=replay_ui_sync_body(o);if(e)return e;if(cleanup)return cleanup;
 if(o->expected_game&&(o->process->gameplay!=o->expected_game||o->process->published_game_module!=o->expected_game||
    o->process->module_owner!=o->expected_module||o->process->frontend->game_loop->current!=o->expected_module))return ESTALE;
 return replay_ui_observe(o);
}
struct replay_ui_pad {
 struct replay_ui_driver *driver;struct ssx3_native_ui_controller *pad;const struct ssx3_native_controller *device;
 unsigned control,request;int pressed,released,error;
};
static void replay_ui_pad_observe(void *payload)
{
 struct replay_ui_pad *o=payload;struct ssx3_native_first_state_process *f=o->driver->process->frontend;
 if(!f||!f->actions||f->actions->controller_slots[0]!=o->pad||o->pad->device!=o->device||!ssx3_native_controller_has_handle(o->device)||!o->pad->controls||o->control>=(unsigned)o->pad->controls->count){o->error=ENODEV;return;}
 const struct ssx3_native_game_control *c=&o->pad->controls->controls[o->control];
 if(!o->pressed&&c->value>0.0f&&(c->pressed||c->repeat)){
  o->pressed=1;fprintf(stderr,"REPLAY_UI_PAD_DOWN cycle=%u step=%u\n",o->driver->cycle,o->request);fflush(stderr);}
 if(o->pressed&&!c->active&&c->value==0.0f)o->released=1;
}
static int replay_ui_press(struct replay_ui_driver *o,const char *name)
{
 static const char *const names[]={"up","down","left","right","start","back","a","b","x","y","lb","rb","up2","down2","left2","right2"};
 static const unsigned controls[]={0,1,2,3,4,5,8,9,10,11,14,15,22,23,21,20};unsigned index=0;
 while(index<sizeof controls/sizeof *controls&&strcmp(name,names[index]))++index;if(index==sizeof controls/sizeof *controls)return EINVAL;
 struct ssx3_native_first_state_process *f=o->process->frontend;struct ssx3_native_game_loop *loop=f->game_loop;
 struct ssx3_native_ui_controller *pad=f->actions?f->actions->controller_slots[0]:NULL;unsigned control=controls[index];
 if(!loop||!pad||!pad->controls||control>=(unsigned)pad->controls->count)return ENODATA;
 if(loop->input_observer||loop->input_observer_context||pad->controls->controls[control].active||pad->controls->controls[control].value>0.0f)return EBUSY;
 struct replay_ui_pad input={.driver=o,.pad=pad,.device=pad->device,.control=control,.request=++o->step};
 loop->input_observer=replay_ui_pad_observe;loop->input_observer_context=&input;
 fprintf(stderr,"REPLAY_UI_PAD_REQUEST cycle=%u step=%u control=%s\n",o->cycle,input.request,name);fflush(stderr);
 double deadline=active_draw_time()+45.0;int error=0;
 while(!input.released){error=replay_ui_frame(o);if(error)break;if(input.error){error=input.error;break;}if(active_draw_time()>deadline){error=ETIMEDOUT;break;}}
 loop->input_observer=NULL;loop->input_observer_context=NULL;return error;
}
static int replay_ui_wait(struct replay_ui_driver *o,unsigned kind)
{
 double deadline=active_draw_time()+360.0;
 while(!replay_ui_context(o,kind)){int e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline){fprintf(stderr,"REPLAY_UI_WAIT_STOP cycle=%u kind=%u\n",o->cycle,kind);return ETIMEDOUT;}}
 return replay_ui_observe(o);
}
static struct ssx3_ui_menu *replay_ui_menu(struct ssx3_ui_context *c,const char *name)
{
 if(!c)return NULL;if(name){struct ssx3_ui_object *v=production_map_node(c,name);return v&&v->definition&&v->definition->node_kind==3?(void *)v:NULL;}
 for(struct ssx3_ui_screen *s=c->first_screen;s;s=s->next_screen)if(s->input_enabled&&(s->root.flags&0x40u)&&!(s->root.flags&0x20u))
  for(size_t i=0;i<s->graph.count;i++){struct ssx3_ui_object *v=s->graph.objects[i];
   if(v&&v->definition&&v->definition->node_kind==3&&(v->flags&0x10u)&&!(v->flags&0x20u)&&((struct ssx3_ui_menu *)v)->selected)return (void *)v;}
 return NULL;
}
static int replay_ui_advance(struct replay_ui_driver *o,struct ssx3_ui_menu *menu)
{
 static const char *const directions[]={"up","down","left","right","up2","down2","left2","right2"};
 unsigned slot=menu->navigation[(menu->group.object.flags&1u)?1u:3u];if(slot>=8)return ERANGE;
 return replay_ui_press(o,directions[slot]);
}
static int replay_ui_select(struct replay_ui_driver *o,unsigned kind,const char *menu_name,uint32_t target,int identifier)
{
 int e=replay_ui_wait(o,kind);if(e)return e;struct ssx3_ui_context *context=replay_ui_context(o,kind);
 struct ssx3_ui_menu *menu=replay_ui_menu(context,menu_name);if(!menu||!menu->selected)return ENODATA;
 unsigned remaining=menu->item_count;
 for(;;){struct ssx3_ui_object *selected=production_map_selected_item(&menu->group.object);if(!selected)return ENODATA;
  if((identifier?selected->identifier:selected->command)==target)return 0;
  if(!remaining--||(menu->menu_flags&8u))return ENOENT;
  e=replay_ui_advance(o,menu);if(e)return e;
  if(replay_ui_context(o,kind)!=context)return EIO;
  menu=replay_ui_menu(context,menu_name);if(!menu||!menu->selected)return ENODATA;
 }
}
static int replay_ui_save_ready(struct replay_ui_driver *o,unsigned kind)
{
 double deadline=active_draw_time()+90.0;
 for(;;){struct ssx3_ui_context *c=replay_ui_context(o,kind);struct ssx3_save_context_base *b=(void *)c;
  struct ssx3_native_save_manager *m=b?b->manager:NULL;
  if(b&&m&&b->dialog_phase&&b->dialog_phase!=6&&m->started&&!m->navigation_busy&&m->device&&!m->creation_active&&!m->deletion_pending&&!ssx3_native_save_device_busy(m->device)&&m->event!=6&&m->event!=1&&!b->flag_46c&&!b->popup&&b->status_page==3&&m->selected_device==0&&m->applied_device==0&&m->device_status[0]!=1&&m->device_status[0]!=4&&m->device_status[0]!=7&&ssx3_native_save_device_mounted(m->device,0))return 0;
  int e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
static int replay_ui_popup_continue(struct replay_ui_driver *o)
{
 struct ssx3_save_context_base *b=o->process->frontend->save_context;if(!b||!b->popup)return ENODATA;
 if(b->popup_code!=2&&b->popup_code!=3&&b->popup_code!=5&&b->popup_code!=6)return ENOTSUP;
 int e=replay_ui_wait(o,8);if(e)return e;b=o->process->frontend->save_context;
 if(!b||!b->popup||(b->popup_code!=2&&b->popup_code!=3&&b->popup_code!=5&&b->popup_code!=6))return EIO;
 if(b->popup_code==2||b->popup_code==3){e=replay_ui_select(o,8,NULL,ssx3_ui_name_id("Option0"),1);if(e)return e;}
 return replay_ui_press(o,"a");
}
static int replay_ui_frontend_main(struct replay_ui_driver *o)
{
 double deadline=active_draw_time()+360.0;
 for(;;){
  if(replay_ui_context(o,0))return 0;
  if(replay_ui_context(o,7)){int e=replay_ui_press(o,"start");if(e)return e;}
  struct ssx3_save_context_base *b=o->process->frontend->save_context;
  if(b&&b->popup&&replay_ui_context(o,8)){
   int e=replay_ui_popup_continue(o);if(e)return e;
  }
  int e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
static int replay_ui_popup_open(struct replay_ui_driver *o)
{
 int e=replay_ui_wait(o,1);if(e)return e;
 struct ssx3_ui_menu *menu=replay_ui_menu(replay_ui_context(o,1),"ReplayMenu");if(!menu)return ENODATA;
 if(menu->menu_flags&8u){e=replay_ui_press(o,"start");if(e)return e;}
 double deadline=active_draw_time()+45.0;
 while(!(menu=replay_ui_menu(replay_ui_context(o,1),"ReplayMenu"))||(menu->menu_flags&8u)){
  e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 return 0;
}
static int replay_ui_open_save(struct replay_ui_driver *o)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;
 if(!g||!g->replay||g->replay->input_gate_601||!g->replay->frames.recorded.first)return ENODATA;
 int e=replay_ui_popup_open(o);if(e)return e;e=replay_ui_select(o,1,"ReplayMenu",0,0);if(e)return e;
 e=replay_ui_press(o,"a");if(e)return e;e=replay_ui_wait(o,2);if(e)return e;return replay_ui_save_ready(o,2);
}
static int replay_ui_saved_file(struct replay_ui_driver *o)
{
 struct ssx3_native_first_state_process *f=o->process->frontend;struct ssx3_native_save_manager *m=f->save_manager;
 if(!o->signed_write||!m||!m->creation_name[0]||f->save_dir_fd<0)return ENODATA;
 if(!f->save_signature_key||f->save_signature_key_bytes!=16)return ENOKEY;
 char directory[13];ssx3_native_save_directory_name(m->creation_name,directory);
 int dir=openat(f->save_dir_fd,directory,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);if(dir<0)return errno;
 int fd=openat(dir,"Data.ssx",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);int e=fd<0?errno:0;unsigned char *bytes=NULL;struct stat st;
 if(!e&&fstat(fd,&st))e=errno;if(!e&&(!S_ISREG(st.st_mode)||st.st_size!=0x80000+20))e=EILSEQ;
 if(!e){bytes=malloc(0x80000+20);if(!bytes)e=ENOMEM;}
 size_t at=0;while(!e&&at<0x80000+20){ssize_t n=read(fd,bytes+at,0x80000+20-at);if(n<0&&errno==EINTR)continue;if(n<=0){e=n<0?errno:EIO;break;}at+=(size_t)n;}
 unsigned char signature[EVP_MAX_MD_SIZE]={0};unsigned signature_bytes=0;
 if(!e&&(!HMAC(EVP_sha1(),f->save_signature_key,16,bytes,0x80000,signature,&signature_bytes)||signature_bytes!=20))e=EIO;
 if(!e&&CRYPTO_memcmp(signature,bytes+0x80000,20))e=EBADMSG;
 OPENSSL_cleanse(signature,sizeof signature);if(!e)o->signature_verified=1;
 if(!e&&memcmp(bytes+SSX3_GAME_SAVE_STATE_BYTES,"SSX3RP01",8))e=EILSEQ;
 struct ssx3_replay_file_header header={0};if(!e)e=ssx3_native_replay_file_peek(bytes,0x80000,&header);
 if(!e){o->saved_header=header;memcpy(o->saved_directory,directory,sizeof o->saved_directory);fprintf(stderr,"REPLAY_UI_NATIVE_FILE cycle=%u directory=%s payload=%zu signed_bytes=%llu frames=%u humans=%d participants=%d/%d tail_HMAC_verified=1\n",o->cycle,directory,(size_t)0x80000,(unsigned long long)st.st_size,header.frames,header.humans,header.participants[0],header.participants[1]);fflush(stderr);}
 free(bytes);if(fd>=0&&close(fd)&&!e)e=errno;if(close(dir)&&!e)e=errno;return e;
}
static int replay_ui_with_game(struct replay_ui_driver *o,int (*run)(struct replay_ui_driver *))
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;struct ssx3_native_game_state *module=o->process->module_owner;
 if(o->expected_game||o->expected_module)return EBUSY;
 if(!g||!module||o->process->published_game_module!=g||o->process->frontend->game_loop->current!=module||g->module_parent!=module)return EIO;
 o->expected_game=g;o->expected_module=module;int e=run(o);o->expected_game=NULL;o->expected_module=NULL;return e;
}
static int replay_ui_save(struct replay_ui_driver *o)
{
 int e=replay_ui_open_save(o);if(e)return e;
 if(o->process->frontend->save_context->replay_session)return EBUSY;
 e=replay_ui_press(o,"b");if(e)return e;
 double deadline=active_draw_time()+120.0;
 while(replay_ui_context(o,2)||!replay_ui_context(o,1)){e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 if(!o->process->gameplay||!o->process->gameplay->replay)return EIO;
 if(o->process->frontend->save_context||o->process->gameplay->replay->file_capture)return EBUSY;
 fprintf(stderr,"REPLAY_UI_SAVE_CANCEL cycle=%u actual_context_and_capture_consumed\n",o->cycle);fflush(stderr);
 e=replay_ui_open_save(o);if(e)return e;
 struct ssx3_save_context_base *b=(void *)replay_ui_context(o,2);struct ssx3_native_save_manager *m=b?b->manager:NULL;
 if(!m||m->entries[0].name[0]||m->entries[0].no_capacity)return EEXIST;
 e=replay_ui_select(o,2,NULL,0,0);if(e)return e;o->want_write=1;
 e=replay_ui_press(o,"a");if(e)return e;deadline=active_draw_time()+180.0;
 for(;;){
  b=o->process->frontend->save_context;
  if(!b)return EIO;
  if(b->popup&&replay_ui_context(o,8)){
   if(b->popup_code==5){if(!o->signed_write)return EIO;e=replay_ui_saved_file(o);if(e)return e;e=replay_ui_popup_continue(o);if(e)return e;break;}
   if(b->popup_code==2||b->popup_code==3){e=replay_ui_popup_continue(o);if(e)return e;}
   else if(b->popup_code!=22)return ENOTSUP;
  }
  e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 o->want_write=0;deadline=active_draw_time()+120.0;
 while(replay_ui_context(o,2)||!replay_ui_context(o,1)){e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 if(!o->process->gameplay||!o->process->gameplay->replay)return EIO;
 if(o->process->frontend->save_context||o->process->gameplay->replay->file_capture)return EBUSY;
 return 0;
}
static int replay_ui_exit(struct replay_ui_driver *o)
{
 int e=replay_ui_popup_open(o);if(e)return e;e=replay_ui_select(o,1,"ReplayMenu",1,0);if(e)return e;return replay_ui_press(o,"a");
}
static int replay_ui_to_frontend(struct replay_ui_driver *o)
{
 int e=replay_ui_wait(o,3);if(e)return e;e=replay_ui_select(o,3,"overlayMenu",1,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;
 double deadline=active_draw_time()+180.0;
 for(;;){struct ssx3_native_gameplay_state *g=o->process->gameplay;if(!g)return EIO;
  if(g->state_service.current_present&&(g->state_service.current==3||g->state_service.current==4)&&!g->state_service.entry_incomplete&&!g->state_two.active)break;
  if(replay_ui_context(o,11)){e=replay_ui_select(o,11,"overlayMenu",1,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;}
  e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 e=replay_ui_press(o,"start");if(e)return e;deadline=active_draw_time()+45.0;
 struct ssx3_ui_context *pause=NULL;
 for(;;){struct ssx3_native_gameplay_state *g=o->process->gameplay;
  if(!g||!g->ui)return EIO;pause=production_pause_context(g,0);if(pause)break;
  e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 struct ssx3_ui_menu *menu=replay_ui_menu(pause,"Menu");if(!menu)return ENODATA;unsigned remaining=menu->item_count;
 for(;;){struct ssx3_ui_object *item=production_map_selected_item(&menu->group.object);if(!item)return ENODATA;
  if(item->command==5||item->command==13)break;if(!remaining--)return ENOENT;
  e=replay_ui_advance(o,menu);if(e)return e;if(!o->process->gameplay||!o->process->gameplay->ui)return EIO;pause=production_pause_context(o->process->gameplay,0);menu=replay_ui_menu(pause,"Menu");if(!menu)return ENODATA;
 }
 e=replay_ui_press(o,"a");if(e)return e;e=replay_ui_select(o,9,NULL,0,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;
 e=replay_ui_select(o,10,NULL,1,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;
 e=replay_ui_frontend_main(o);if(e)return e;
 if(o->process->gameplay||o->process->published_game_module||o->process->module_owner||o->fixture->shared_fixture.f)return EBUSY;
 fprintf(stderr,"REPLAY_UI_FRONTEND_RETURN cycle=%u actual_Quit_state6_loading_frontend_MainMenu\n",o->cycle);fflush(stderr);return 0;
}
static int replay_ui_load_menu(struct replay_ui_driver *o,int cancel)
{
 int e=replay_ui_frontend_main(o);if(e)return e;e=replay_ui_press(o,"y");if(e)return e;
 e=replay_ui_select(o,4,"Menu",32,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;
 e=replay_ui_select(o,5,NULL,1,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;e=replay_ui_save_ready(o,6);if(e)return e;
 if(cancel){e=replay_ui_press(o,"b");if(e)return e;e=replay_ui_wait(o,5);if(e)return e;
  if(o->process->gameplay||o->process->published_game_module||o->process->frontend->save_context)return EBUSY;
  fprintf(stderr,"REPLAY_UI_LOAD_CANCEL cycle=%u actual_selection_context_consumed no_module_published\n",o->cycle);fflush(stderr);
  e=replay_ui_select(o,5,NULL,1,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;e=replay_ui_save_ready(o,6);if(e)return e;
 }
 struct ssx3_save_context_base *b=(void *)replay_ui_context(o,6);struct ssx3_native_save_manager *m=b?b->manager:NULL;
 if(!m)return ENODATA;unsigned slot=0;
 while(slot<4&&strcmp(m->entries[slot].directory,o->saved_directory))++slot;
 if(slot==4||!m->entries[slot].name[0]||!m->entries[slot].valid||m->entries[slot].no_capacity)return ENODATA;
 o->seen_sixteen=o->seen_signed_read=0;e=replay_ui_select(o,6,NULL,slot,0);if(e)return e;o->want_load=1;e=replay_ui_press(o,"a");if(e)return e;
 double deadline=active_draw_time()+360.0;
 while(!replay_ui_context(o,1)||!o->process->gameplay||o->process->gameplay->replay_restore_active||o->process->gameplay->replay->reset_608||o->process->gameplay->replay->timeline||o->process->gameplay->replay->seek){
  b=o->process->frontend->save_context;
  if(b&&b->popup&&replay_ui_context(o,8)){if(b->popup_code!=6)return ENOTSUP;e=replay_ui_popup_continue(o);if(e)return e;}
  e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 struct ssx3_native_gameplay_state *g=o->process->gameplay;struct ssx3_native_game_loop *loop=o->process->frontend->game_loop;
 if(!g||g!=o->process->published_game_module||loop->current!=g->module_parent||!o->fixture->shared_fixture.setup_complete||!g->roster||!g->roster->playback||!g->post_menu||g->post_menu->initial_phase_stage!=4||g->replay_restore_damaged||!ssx3_native_replay_file_playback(g->replay)||!g->players||g->players->human_count!=o->saved_header.humans||g->players->source_20!=o->saved_header.participants[0]||g->players->source_24!=o->saved_header.participants[1]||g->replay->frames.recorded.count!=o->saved_header.frames)return EIO;
 struct ssx3_ui_object *save=production_map_node(replay_ui_context(o,1),"option_savereplay");
 if(!save||(save->flags&0x40u)||!(save->flags&0x20u))return EIO;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow(o->process->frontend->services,&characters,&data);if(e)return e;
 if(!data||data->save_stream||data->save_stream_bytes||o->process->frontend->save_context)return EBUSY;
 if(!o->signature_verified)return EBADMSG;o->want_load=0;
 ++o->loaded;fprintf(stderr,"REPLAY_UI_FILE_PLAYBACK cycle=%u load=%u State16_entry=inferred observed_current16=%u roster=%d frames=%u controller=%u stream_consumed signed_load_admission=inferred observed_signed_read=%u saved_tail_HMAC_verified=1\n",o->cycle,o->loaded,o->seen_sixteen,g->players->human_count,g->replay->frames.recorded.count,g->replay->reset_24,o->seen_signed_read);fflush(stderr);return 0;
}
static void replay_ui_sample(void *payload)
{
 struct replay_ui_driver *o=payload;struct ssx3_native_gameplay_state *g=o->process->gameplay;
 struct ssx3_native_game_loop *loop=o->process->frontend->game_loop;
 if(!o->seen_sixteen&&g&&g==o->process->published_game_module&&loop->current==g->module_parent&&g->state_service.current_present&&g->state_service.current==16&&!g->state_service.entry_incomplete&&!g->state_sixteen.entry_stage&&ssx3_native_replay_file_playback(g->replay)){
  o->seen_sixteen=1;fprintf(stderr,"REPLAY_UI_STATE16 cycle=%u load=%u real_source_before_update input601=%u\n",o->cycle,o->loaded+1,g->replay->input_gate_601);fflush(stderr);}
}
static int replay_ui_wait_pause(struct replay_ui_driver *o)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;if(!g||!g->replay)return ENODATA;
 double deadline=active_draw_time()+90.0;
 while(g->replay->state!=3||g->replay->timeline||g->replay->reset_608){int e=replay_ui_frame(o);if(e)return e;if(o->process->gameplay!=g)return EIO;if(active_draw_time()>deadline)return ETIMEDOUT;}
 return 0;
}
static int replay_ui_controls(struct replay_ui_driver *o)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;if(!g||!g->replay||!g->views||!g->views->camera_count)return ENODATA;
 int e=0;if(g->replay->state!=3){e=replay_ui_press(o,"a");if(e)return e;}e=replay_ui_wait_pause(o);if(e)return e;
 static const int32_t cameras[9]={0x5d,0x0b,0x3c,0x3d,0x3e,0x5e,0x5f,0x60,0x61};
 for(unsigned i=0;i<9;i++){
  unsigned prior=g->replay->reset_614;if(prior>=9)return ERANGE;unsigned wanted=(prior+1u)%9;
  e=replay_ui_press(o,"y");if(e)return e;double deadline=active_draw_time()+90.0;
  while(g->replay->reset_614!=wanted||g->replay->timeline){e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
  struct ssx3_game_view_chase_controller *c=g->views->controllers[0];struct ssx3_game_view *v=g->views->owned_views[0];
  if(!c||!v||c->active_selection!=cameras[wanted]||!(c->flags&2u)||!v->frame_ready||!isfinite(v->camera.position[0])||!isfinite(v->camera.position[1])||!isfinite(v->camera.position[2]))return EIO;
 }
 struct ssx3_ui_object *top=production_map_node(replay_ui_context(o,1),"top");if(!top)return ENODATA;unsigned visible=top->flags&0x40u;
 e=replay_ui_press(o,"x");if(e)return e;top=production_map_node(replay_ui_context(o,1),"top");if(!top||(top->flags&0x40u)==visible)return EIO;
 e=replay_ui_press(o,"x");if(e)return e;
 int32_t before;memcpy(&before,&g->replay->reset_480,4);int32_t end;memcpy(&end,&g->replay->reset_3c8,4);
 if(end<=0)return ENODATA;
 if(before>=end){e=replay_ui_press(o,"lb");if(e)return e;e=replay_ui_wait_pause(o);if(e)return e;memcpy(&before,&g->replay->reset_480,4);}
 if(before>=end)return EIO;
 e=replay_ui_press(o,"rb");if(e)return e;e=replay_ui_wait_pause(o);if(e)return e;
 int32_t after;memcpy(&after,&g->replay->reset_480,4);if(after<=before)return EIO;
 before=after;e=replay_ui_press(o,"lb");if(e)return e;e=replay_ui_wait_pause(o);if(e)return e;
 memcpy(&after,&g->replay->reset_480,4);if(after>=before)return EIO;
 before=after;e=replay_ui_press(o,"b");if(e)return e;e=replay_ui_wait_pause(o);if(e)return e;
 memcpy(&after,&g->replay->reset_480,4);if(after<=before)return EIO;
 if(after>=end){e=replay_ui_press(o,"lb");if(e)return e;e=replay_ui_wait_pause(o);if(e)return e;memcpy(&after,&g->replay->reset_480,4);if(after>=end)return EIO;}
 e=replay_ui_press(o,"a");if(e)return e;double deadline=active_draw_time()+90.0;unsigned changes=0;uint32_t cursor=g->replay->reset_480;
 while(changes<2){e=replay_ui_frame(o);if(e)return e;if(g->replay->reset_480!=cursor){++changes;cursor=g->replay->reset_480;}if(active_draw_time()>deadline)return ETIMEDOUT;}
 fprintf(stderr,"REPLAY_UI_CONTROLS cycle=%u load=%u real_pause_step_resume cameras=9 timeline_toggle\n",o->cycle,o->loaded);fflush(stderr);return 0;
}
static int replay_ui_file_run(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 if(loop->input_observer||loop->input_observer_context||loop->input_sample_observer||loop->input_sample_observer_context||f->replay41_restore||replay41_final_five_retained||replay41_live_retained||replay41_live_target||replay41_live_fixture)return EBUSY;
 if(p->frontend->save_dir_fd<0||!p->frontend->save_signature_key||p->frontend->save_signature_key_bytes!=16)return ENOKEY;
 struct replay_ui_driver o={.fixture=f,.process=p,.cycle=cycle};loop->input_sample_observer=replay_ui_sample;loop->input_sample_observer_context=&o;
 int e=replay_ui_wait(&o,3);if(e)goto done;
 struct ssx3_native_gameplay_state *g=p->gameplay;if(!g||!g->replay->frames.recorded.first){e=ENODATA;goto done;}
 fprintf(stderr,"REPLAY_UI_RESULTS cycle=%u actual_state=%d recording_frames=%u session=%d course=%d category=%d event=%d\n",cycle,g->state_service.current,g->replay->frames.recorded.count,p->game_mode.selection.session,p->game_mode.selection.course,p->game_mode.selection.category,p->game_mode.selection.event);fflush(stderr);
 e=replay_ui_select(&o,3,"overlayMenu",6,0);if(e)goto done;e=replay_ui_press(&o,"a");if(e)goto done;
 e=replay_ui_wait(&o,1);if(e)goto done;e=replay_ui_with_game(&o,replay_ui_save);if(e)goto done;e=replay_ui_exit(&o);if(e)goto done;e=replay_ui_to_frontend(&o);if(e)goto done;
 for(unsigned reuse=0;reuse<2;reuse++){
  e=replay_ui_load_menu(&o,reuse==0);if(e)goto done;e=replay_ui_with_game(&o,replay_ui_controls);if(e)goto done;e=replay_ui_exit(&o);if(e)goto done;
  e=replay_ui_frontend_main(&o);if(e)goto done;
  if(p->gameplay||p->published_game_module||p->module_owner||f->shared_fixture.f){e=EBUSY;goto done;}
  fprintf(stderr,"REPLAY_UI_FILE_EXIT cycle=%u reuse=%u actual_State16_module_UI_file_retired\n",cycle,reuse);fflush(stderr);
 }
 if(o.signed_write!=1||!o.signature_verified||o.loaded!=2){e=EIO;goto done;}
 fprintf(stderr,"REPLAY_UI_FILE_PASS cycle=%u real_results_Save_cancel_signed_write_Frontend_load_cancel_State16_controls_exit reuse=2\n",cycle);fflush(stderr);
 done:
 loop->input_sample_observer=NULL;loop->input_sample_observer_context=NULL;
 if(e)fprintf(stderr,"REPLAY_UI_FILE_STOP cycle=%u error=%d step=%u loaded=%u signed=%u\n",cycle,e,o.step,o.loaded,o.signed_write);
 return e;
}

static int production_frame_run(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 const char *live=getenv("SSX3_NATIVE_TEST_REPLAY41_MODULE_LIVE");
 replay41_live_target=live?atoi(live):0;replay41_live_seen=replay41_live_left=0;replay41_live_fixture=replay41_live_target?f:NULL;
 replay41_saved_seen=replay41_saved_playback=replay41_saved_return=replay41_result10_seen=replay41_camera_seen=0;replay41_saved_script=NULL;replay41_saved_frame=NULL;
 if(getenv("SSX3_NATIVE_TEST_REPLAY_UI_FILE")&&(!getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")||getenv("SSX3_NATIVE_TEST_REPLAY41_MODULE_LIVE")||getenv("SSX3_NATIVE_TEST_REPLAY41_RESTORE")||getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_SEVEN")||getenv("SSX3_NATIVE_TEST_REPLAY41_ACTORS48")))return EINVAL;
 if(replay41_live_target&&replay41_live_target!=5&&replay41_live_target!=7&&replay41_live_target!=13&&replay41_live_target!=14&&replay41_live_target!=15)return EINVAL;
 if(!g||p->published_game_module!=g||!g->field_a8_ready||!g->players||!g->replay||!p->frontend->actions)return ENODATA;
 if(replay41_live_target==7&&getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_SEVEN")){
  if(g->replay->timeline_observer)return EBUSY;replay41_observer_error=replay41_auto_initial=0;g->replay->timeline_observer=replay41_timeline_observe;g->replay->timeline_observer_context=f;
 }
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_renderer *renderer=p->frontend->renderer;
 struct ssx3_native_ui_controller *controller=p->frontend->actions->controller_slots[0];
 if(!controller||!ssx3_native_controller_has_handle(controller->device))return ENODATA;
 double deadline=active_draw_time()+120.0;
 if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION")){
  while(!g->state_service.current_present||(g->state_service.current!=3&&g->state_service.current!=4)||g->state_service.entry_incomplete||g->state_two.active){
   int e=production_loop_frame(p);if(e)return e;if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;if(active_draw_time()>deadline)return ETIMEDOUT;}
  int32_t expected=p->game_mode.selection.base,humans=g->players->human_count;
  if(expected<1||expected>2||humans!=expected||g->players->player_count<humans||!g->players->humans[0]||!g->views||g->views->camera_count!=(unsigned)humans){
   fprintf(stderr,"HUD47_MAP_ELIGIBILITY_STOP source_base=%d total=%d delta=%d variant=%d actual_humans=%d actual_players=%d actual_views=%u\n",expected,p->game_mode.selection.total,p->game_mode.selection.delta,p->game_mode.selection.variant,humans,g->players->player_count,g->views?g->views->camera_count:0);return ENOTSUP;}
  int32_t selected_port=-1;int native=0;
  if(!ssx3_game_services_active_controller(p->frontend->services,0,&selected_port,&native))return native?native:EIO;
  if(selected_port!=0||!g->players->humans[0]->animation_events_enabled){
   fprintf(stderr,"HUD47_MAP_INPUT_ELIGIBILITY_STOP controller=%d animation_events=%d\n",selected_port,g->players->humans[0]->animation_events_enabled);return ENOTSUP;}
  fprintf(stderr,"HUD47_MAP_SOURCE_ROSTER base=%d total=%d humans=%d players=%d views=%u controller=%d animation_events=%d\n",expected,p->game_mode.selection.total,humans,g->players->player_count,g->views->camera_count,selected_port,g->players->humans[0]->animation_events_enabled);
  uint32_t updates=atomic_load_explicit(&loop->game_updates,memory_order_relaxed),players=g->players->tick,frames=renderer->frame_number;
  while(g->players->tick-players<2u||renderer->frame_number-frames<2u){int e=production_loop_frame(p);if(e)return e;
   if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;if(active_draw_time()>deadline)return ETIMEDOUT;}
  if(atomic_load_explicit(&loop->game_updates,memory_order_relaxed)==updates)return EIO;
  if(getenv("SSX3_NATIVE_TEST_HUD47_EFFECT_OBSERVE")){int e=production_hud_effect_observe(p,cycle);if(e)return e;}
  int e=production_pause_run(p,cycle);production_map_watch_target=0;if(e)return e;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_ACTORS48")&&production_map_destination_live){e=replay41_enclosing_probe(f,p);if(e)return e;}
  fprintf(stderr,"HUD47_PRODUCTION_INPUT_PASS cycle=%u real_SDL_controller_Pause_autonomous_freeride_HUD\n",cycle);
  fprintf(stderr,"HUD47_PRODUCTION_FRAME_PASS cycle=%u actual_CC290_D3840_game_loop manager_ticks=%u Vulkan_frames=%u replay=%d state=%d pending=%d\n",cycle,g->players->tick-players,renderer->frame_number-frames,g->replay->state,g->state_service.current,g->state_service.pending);
  return 0;
 }
 if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")){int e=replay41_authored_trigger(p,cycle);if(e)return e;}
 while(!g->state_two.active||g->state_two.stage!=25||!g->state_two.hud_child||
       ((g->state_two.hud_child->state_flags>>8)&63u)!=5u){
  int e=production_loop_frame(p);if(e)return e;
  if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 fprintf(stderr,"HUD47_PRODUCTION_SOURCE_STATE cycle=%u current_present=%d current=%d pending=%d phase_present=%d phase=%d phase_pending=%d entry=%d replay=%d field_a8_ready=%d humans=%d players=%d session=%d category=%d event=%d\n",cycle,
  g->state_service.current_present,g->state_service.current,g->state_service.pending,g->state_service.phase_present,g->state_service.phase,g->state_service.phase_pending,g->state_service.entry_incomplete,g->replay->state,g->field_a8_ready,g->players->human_count,g->players->player_count,p->game_mode.selection.session,p->game_mode.selection.category,p->game_mode.selection.event);
 uint32_t updates=atomic_load_explicit(&loop->game_updates,memory_order_relaxed),players=g->players->tick,frames=renderer->frame_number;
 if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESTORE"))return replay41_enclosing_probe(f,p);
 if(loop->input_observer||loop->input_observer_context||loop->input_sample_observer||loop->input_sample_observer_context)return EBUSY;
 if(!controller->controls||controller->controls->count<=8)return ENODATA;
 if(controller->controls->controls[8].active||controller->controls->controls[8].value>0.0f)return EBUSY;
 struct production_button_observer observation={.process=p,.game=g,.loop=loop,.pad=controller,.device=controller->device,.cycle=cycle};
 loop->input_observer_context=&observation;loop->input_observer=production_button_observe;
 loop->input_sample_observer_context=&observation;loop->input_sample_observer=production_button_sample;
 fprintf(stderr,"HUD47_PRODUCTION_BUTTON_READY cycle=%u\n",cycle);fflush(stderr);
 deadline=active_draw_time()+120.0;int button_error=0;
 while(!observation.released||!observation.seen_state_three||!g->state_service.current_present||
       !((getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")&&!getenv("SSX3_NATIVE_TEST_REPLAY_UI_FILE")&&(g->state_service.pending==5||g->state_service.current==5||g->state_service.current==7))||
         ((g->state_service.current==3||(g->state_service.current==4&&g->state_service.previous_present&&g->state_service.previous==3))&&
          g->state_service.pending!=5&&!g->state_service.entry_incomplete&&!g->state_two.active))||
       g->players->tick-players<2u||renderer->frame_number-frames<2u){
  int e=production_loop_frame(p);if(e){button_error=e;break;}
  if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode){button_error=EIO;break;}
  if(observation.error){button_error=observation.error;break;}
  if(active_draw_time()>deadline){button_error=ETIMEDOUT;break;}
 }
 loop->input_sample_observer=NULL;loop->input_sample_observer_context=NULL;
 loop->input_observer=NULL;loop->input_observer_context=NULL;
 if(button_error)return button_error;
 if(atomic_load_explicit(&loop->game_updates,memory_order_relaxed)==updates)return EIO;
 if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESTORE")){int e=replay41_enclosing_probe(f,p);if(e)return e;}
 if(getenv("SSX3_NATIVE_TEST_REPLAY_UI_FILE"))return replay_ui_file_run(f,p,cycle);
 if(getenv("SSX3_NATIVE_TEST_HUD47_SCORE_OBSERVE")){int e=production_hud_score_observe(p,cycle);if(e)return e;}
 if(getenv("SSX3_NATIVE_TEST_HUD47_TRICK_OBSERVE")){int e=production_hud_trick_observe(f,p,cycle);if(e)return e;}
 if(replay41_live_target==7&&getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_SEVEN")){
  int admission=replay41_results_admit(p);if(admission)return admission;
  deadline=active_draw_time()+360.0;
  while(!replay41_saved_playback){int e=production_loop_frame(p);if(e)return e;
   if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;}
  if(!replay41_auto_initial)return EIO;
  int component_error=replay41_final_five_probe(f,p);if(component_error)return component_error;
  unsigned step=0;int invoked=0;
  for(unsigned attempt=0;attempt<12&&!invoked;attempt++){
   struct ssx3_ui_context *context=NULL;for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)if(ssx3_gameplay_screen10_is_context(g,c)){context=c;break;}
   struct ssx3_ui_object *node=production_map_node(context,"overlayMenu");struct ssx3_ui_object *selected=production_map_selected_item(node);
   if(!selected)return ENODATA;
   if(selected->command==1){int e=production_pad_action(p,cycle,&step,"a",8);if(e)return e;invoked=1;}
   else {int e=production_pad_action(p,cycle,&step,"down",1);if(e)return e;}
  }
  if(!invoked)return ENOENT;
  deadline=active_draw_time()+120.0;
  while(!replay41_saved_return){int e=production_loop_frame(p);if(e)return e;
   if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;}
  if(!replay41_result10_seen)return ENODATA;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_CAMERA")){
   if(!replay41_camera_seen||!g->views||!g->views->camera_count||!g->views->controllers[0]||(g->views->controllers[0]->flags&2u))return EIO;
   fprintf(stderr,"REPLAY41_CAMERA_PASS cycle=%u actual_default_override_pose_and_release\n",cycle);}
  fprintf(stderr,"REPLAY41_SAVED_SEVEN_PASS cycle=%u actual_result10_auto_first natural5 final5_component saved7_return\n",cycle);
  g->replay->timeline_observer=NULL;g->replay->timeline_observer_context=NULL;replay41_live_fixture=NULL;return 0;
 }
 if(replay41_live_target==5&&getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_FIVE")){
  deadline=active_draw_time()+240.0;
  while(!replay41_saved_return){int e=production_loop_frame(p);if(e)return e;
   if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;}
  if(!replay41_live_seen)return ENODATA;
  fprintf(stderr,"REPLAY41_SAVED_FIVE_PASS cycle=%u actual_saved_frame_playback_return_script_owner\n",cycle);
  replay41_live_fixture=NULL;return 0;
 }
 if(replay41_live_target==5&&getenv("SSX3_NATIVE_TEST_REPLAY41_FINISHOV")){
  deadline=active_draw_time()+240.0;
  while(!replay41_live_left||ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("finishov"))){
   int e=production_loop_frame(p);if(e)return e;if(p->gameplay!=g||loop->current!=g->module_parent||loop->mode)return EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;
  }
  if(!replay41_live_seen)return ENODATA;
  fprintf(stderr,"REPLAY41_FINISHOV_LIFECYCLE_PASS cycle=%u real_state5_result_state7_or12 overlay_retired\n",cycle);
  replay41_live_fixture=NULL;return 0;
 }
 int pause_error=production_pause_run(p,cycle);production_map_watch_target=0;if(pause_error)return pause_error;
 fprintf(stderr,"HUD47_PRODUCTION_INPUT_PASS cycle=%u real_SDL_A_press_release actual_loop_consumption pre_event_phase5_Continue_state3\n",cycle);
 fprintf(stderr,"HUD47_PRODUCTION_FRAME_PASS cycle=%u actual_CC290_D3840_game_loop manager_ticks=%u Vulkan_frames=%u replay=%d state=%d pending=%d\n",cycle,g->players->tick-players,renderer->frame_number-frames,g->replay->state,g->state_service.current,g->state_service.pending);
 return 0;
}
static int production_frame_retire_body(void *payload)
{
 struct player_speech_fixture *f=payload;struct ssx3_native_game_process_context *p=f->production_retirement.process;
 if(f->production_retirement.observed_consumed)return f->replay41_restore||replay41_final_five_retained||replay41_live_retained?EBUSY:0;
 replay41_live_fixture=NULL;if(p&&p->gameplay&&p->gameplay->replay){p->gameplay->replay->timeline_observer=NULL;p->gameplay->replay->timeline_observer_context=NULL;}
 int final_error=replay41_final_five_cleanup();if(replay41_final_five_retained)return final_error?final_error:EBUSY;
 int live_error=replay41_live_module_retire(f);if(replay41_live_retained)return live_error?live_error:EBUSY;
 if(final_error)(void)shared_fixture_error(&f->shared_fixture,final_error);
 if(live_error)(void)shared_fixture_error(&f->shared_fixture,live_error);
 if(!p||!p->frontend||!p->frontend->game_loop)return EINVAL;
 int replay_error=replay41_enclosing_cleanup(f);if(f->replay41_restore)return replay_error?replay_error:EBUSY;
 if(replay_error)(void)shared_fixture_error(&f->shared_fixture,replay_error);
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_native_game_state *module=f->production_retirement.module;
 if(!module){module=loop->current;
  if(!module)return p->gameplay||p->published_game_module?EBUSY:0;
  if(!ssx3_native_production_game_module_is(module))return p->gameplay||p->published_game_module?EBUSY:0;
  f->production_retirement.module=module;f->production_retirement.game=p->gameplay?p->gameplay:p->published_game_module;
 }
 if(loop->current!=module){
  if(!loop->current&&!p->gameplay&&!p->published_game_module){f->production_retirement.module=NULL;f->production_retirement.game=NULL;return 0;}
  return EBUSY;
 }
 struct ssx3_native_gameplay_state *g=f->production_retirement.game;
 if(!g){g=p->gameplay?p->gameplay:p->published_game_module;f->production_retirement.game=g;}
 struct ssx3_renderer_process *render=p->startup?p->startup->renderer_process:NULL;
 if(render&&render->renderer&&!render->renderer->fatal_quiesced&&
    (ssx3_renderer_has_error(&render->renderer->renderer)||render->renderer->renderer.graphics->failed)){
  int e=ssx3_renderer_process_quiesce_failure(render);if(e)return e;
 }
 struct ssx3_native_game_state_result result=ssx3_native_production_game_module_abort(module);
 if(result.consumed){loop->current=NULL;f->production_retirement.module=NULL;f->production_retirement.game=NULL;
  if(getenv("SSX3_NATIVE_TEST_HUD47_GROUP_REJECT"))production_rejection_abort_error=result.native_error;
  if(result.native_error)(void)shared_fixture_error(&f->shared_fixture,result.native_error);return 0;}
 if(result.native_error!=EBUSY&&result.native_error!=EAGAIN)return result.native_error?result.native_error:EIO;
  if(!f->production_retirement.reported){
   if(render&&render->renderer&&render->renderer->fatal_quiesced&&g&&g->players){struct ssx3_player_manager *m=g->players;
    fprintf(stderr,"FATAL_ROSTER_RETIRE shutdown=%u/%u initial=%u counts=%d/%d players=%u populated=%u phase=%u/%u reset=%u sound=%u registry=%u borrower=%u\n",
     m->shutdown_stage,m->shutdown_index,g->roster?g->roster->initial_phase_started:0,m->player_count,m->human_count,m->owned_humans[0]!=NULL,
     m->populated_init.stage,m->phase_construct.kind,m->phase_retire_kind,m->course_reset_stage,m->sound_start_borrowers,m->actor_registry_borrowers,g->player_borrowers);
    fprintf(stderr,"FATAL_ROSTER_GUARDS phase_rebuild=%u append=%u transition=%u mission=%u frame=%u physics=%u/%u preframe=%u input=%u control=%u anim=%u pose=%u course=%u effect=%u post=%u wake=%u spark=%u state=%u/%u/%u/%u one=%u/%u course_input=%u camera=%u replay_input=%u scene=%u\n",
     m->phase_rebuild_stage,m->phase_append_stage,m->transition_reset_stage,m->mission_construct.stage,m->frame.active,m->state3_physics_effects.active,m->state3_through_physics_effects.stage,m->state3_preframe.stage,m->state3_input.stage,m->state3_control.stage,m->state3_animation.stage,m->state3_pose_frame.stage,m->state3_course_progress.stage,m->state3_effect_frame.stage,m->state3_post_effects.stage,m->state3_wake_frame.stage,m->state3_spark_frame.stage,g->state_two.active,g->state_three.stage,g->state_three_update.stage,g->state_service.state_four_stage,g->state_service.state_one_stage,g->state_service.state_one_update_stage,g->course_input!=NULL,m->owned_humans[0]?m->owned_humans[0]->player.camera_borrowers:0,m->owned_humans[0]&&m->owned_humans[0]->replay_input_owner!=NULL,m->owned_humans[0]&&m->owned_humans[0]->player.scene_lifetime!=NULL);
   }
   if(g&&g->players){struct ssx3_player_manager *m=g->players;
    fprintf(stderr,"REPLAY41_RETIRE_MANAGER shutdown=%u populated=%u counts=%d/%d/%d/%d/%d focus=%u/%zu/%u/%u danger=%u/%u anim=%d ai=%u phases=%u/%u/%u/%u frame=%u reset=%u/%u mission=%u sound=%u registry=%u player=%u input=%d two=%u one=%u/%u restore=%u/%u\n",m->shutdown_stage,m->populated_init.stage,m->player_count,m->human_count,m->computer_count,m->computer_actor_count,m->mission_count,m->focus?m->focus->snapshot_active:0,m->focus?m->focus->count:0,m->focus?m->focus->frame.stage:0,m->focus?m->focus->state:0,m->danger?m->danger->avalanche_borrowers:0,m->danger?m->danger->frame_stage:0,m->animation.owner.registry!=NULL,m->ai_paths_world_borrowers,m->phase_construct.kind,m->phase_retire_kind,m->phase_rebuild_stage,m->phase_append_stage,m->frame.active,m->course_reset_stage,m->transition_reset_stage,m->mission_construct.stage,m->sound_start_borrowers,m->actor_registry_borrowers,g->player_borrowers,g->course_input!=NULL,g->state_two.active,g->state_service.state_one_stage,g->state_service.state_one_update_stage,g->replay_restore_active,g->replay_restore_damaged);
   }
if(g&&g->script_channels){struct ssx3_native_script_runtime *r=g->script_channels;struct ssx3_script_channel *ch=&r->course.channels[1];
    struct ssx3_native_script_context *c=NULL;if(ch->queue_read<5){int handle=ch->queue[ch->queue_read].handle;if(handle>=0&&handle<16)c=&r->contexts[handle];}
    struct ssx3_native_script_task *task=c?c->task:NULL;struct ssx3_player_script *rider=NULL;
    if(g->players&&g->players->humans[0]){int e=ssx3_player_script_owned(g->players->humans[0],&rider);if(e)rider=NULL;}
    fprintf(stderr,"HUD47_MAP_ABORT_DETAIL state14=%u/%u/%u preload=%u/%u channel=%d cancel=%u task_retiring=%u context_retire=%u context_stopping=%u script_loan=%u rider=%u/%u sound_loans=%u pair=%u/%u course_transition=%u course_entry=%u stream=%u/%d\n",g->state_fourteen.active,g->state_fourteen.stage,g->state_fourteen.channels_touched,g->state_fourteen.preload_owned,g->state_fourteen.preload_started,ch->state,ch->cancel_stage,task?task->retiring:0,c?c->retire_phase:0,c?c->stopping:0,r->phase_borrowers,rider?rider->entry_stage:0,rider?rider->leave.stage:0,g->players?g->players->sound_start_borrowers:0,r->observers.embedded?r->observers.embedded->four_channel.world_pair_count:0,r->observers.embedded?r->observers.embedded->four_channel.world_pair_cursor:0,g->state_service.course_transition_stage,g->state_service.course_entry_stage,g->stream_frame.stage,g->stream_frame.error);
   }
   struct ssx3_gameplay_cc990_prefix *prefix=g?g->loading_prefix:NULL;
   struct ssx3_wscript_process *script=g?g->wscript_queue:NULL;
   struct ssx3_native_sound_context *sound=p->frontend->audio?p->frontend->audio->owner:NULL;
   unsigned sounds=0;if(sound)for(unsigned i=0;i<30;i++)if(sound->gameplay_active_sounds[i].active)sounds++;
   fprintf(stderr,"HUD47_PRODUCTION_RETIRE_PENDING error=%d prefix=%u early=%u post=%u world=%d players=%d registry=%d wscript=%d vm=%u/%d SoundContext=%d sounds=%u banks=%zu/%zu\n",result.native_error,prefix?prefix->close_stage:0,prefix?prefix->early_stage:0,g&&g->post_menu?g->post_menu->retire_stage:0,g&&g->world!=NULL,g&&g->players!=NULL,g&&g->actor_registry!=NULL,script!=NULL,script?script->vm_depth:0,script&&script->vm_continuation,sound?sound->inherited.context.depth:-99,sounds,p->frontend->renderer_owner->commands.bank[0].used,p->frontend->renderer_owner->commands.bank[1].used);f->production_retirement.reported=1;
  }
 return result.native_error;
}
static int production_frame_admit(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 if(!f||!p||!p->frontend||!p->frontend->renderer_owner)return EINVAL;
 if(f->production_retirement.process||f->shared_fixture.f)return EBUSY;
 int e=shared_fixture_admit_body(&f->shared_fixture,f,&p->frontend->renderer_owner->commands,f,production_frame_retire_body);
 if(e)return e;f->production_retirement.process=p;return 0;
}
static int production_frame_join(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p,int first)
{
 struct shared_fixture *s=&f->shared_fixture;
 if(!s->f&&getenv("SSX3_NATIVE_TEST_REPLAY_UI_FILE")&&p->frontend->game_loop->current&&!ssx3_native_production_game_module_is(p->frontend->game_loop->current))return first;
 if(!s->f){struct ssx3_native_game_state *current=p->frontend->game_loop->current;
  if(!p->gameplay&&!p->published_game_module&&(!current||!ssx3_native_production_game_module_is(current)))return first;
  int e=production_frame_admit(f,p);if(e)return first?first:e;}
 if(s->f!=f||!s->body_only||f->production_retirement.process!=p)return first?first:EBUSY;
 if(first)(void)shared_fixture_error(s,first);
 if(!f->production_retirement.deadline)f->production_retirement.deadline=active_draw_time()+90.0;
 for(;;){int e=shared_fixture_close(s);
  if(s->closed){e=shared_fixture_finish(s);if(s->f)return first?first:e?e:EBUSY;
   memset(&f->production_retirement,0,sizeof f->production_retirement);return first?first:e;}
  if(e!=EBUSY&&e!=EAGAIN)return first?first:e?e:EIO;
  if(active_draw_time()>f->production_retirement.deadline){
   struct ssx3_native_gameplay_state *g=f->production_retirement.game;struct ssx3_player_manager *m=g?g->players:NULL;
   if(m)fprintf(stderr,"FATAL_ROSTER_TIMEOUT shutdown=%u/%u initial=%u humans=%d owned=%u borrowers=%u\n",m->shutdown_stage,m->shutdown_index,g->roster?g->roster->initial_phase_started:0,m->human_count,m->owned_humans[0]!=NULL,g->player_borrowers);
   return first?first:ETIMEDOUT;
  }
  e=active_draw_pump(f);if(e){struct ssx3_process_callbacks *callbacks=f->sound->process->callbacks;
   fprintf(stderr,"HUD47_RETIRE_PUMP_FAILURE pump=%d first=%d callback=%d timer=%d\n",e,first,atomic_load(&callbacks->error),callbacks->timers?ssx3_native_timer_service_status(callbacks->timers):-1);return first?first:e;}
 }
}
static int production_frame_rules_check(const struct ssx3_frontend_rules *rules,const struct ssx3_frontend_rules *snapshot,unsigned cycle)
{
 if(!rules||!snapshot)return EINVAL;
 fprintf(stderr,"HUD47_PRODUCTION_RULES cycle=%u equal=%d flags=%08x value=%08x p0=%08x/%08x/%08x p1=%08x/%08x/%08x\n",
  cycle,memcmp(rules,snapshot,sizeof *rules)==0,(unsigned)rules->flags,(unsigned)rules->value,
  (unsigned)rules->player[0].flags,(unsigned)rules->player[0].word4,(unsigned)rules->player[0].word8,
  (unsigned)rules->player[1].flags,(unsigned)rules->player[1].word4,(unsigned)rules->player[1].word8);
 return memcmp(rules,snapshot,sizeof *rules)?EBUSY:0;
}
static int production_module_constructor_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_game_process_context *p=f->game.process;
 const int32_t initial_course=p->game_mode.selection.course;
 struct ssx3_native_first_state_process *front=p->frontend;
 struct ssx3_native_game_loop *loop=front->game_loop;
 if(!dynamic_audio||!dynamic_audio->start||!p->startup||!p->startup->screen||
    p->startup->input!=p->engine||!front->ui_object_initial||!front->fonts||
    front->animation||front->start_services||loop->current||loop->next)return EBUSY;
 int e=ssx3_native_gameplay_owner_close(&f->game);if(e)return e;
 front->animation=&f->animation;front->start_services=dynamic_audio->start;
 struct ssx3_native_startup_state_context context={p->startup,front,front->start_services};
 struct ssx3_frontend_rules *rules=&front->frontend_rules,saved_rules=*rules;
 ssx3_frontend_rules_clear(rules);ssx3_frontend_rules_set(rules,2,750);
 ssx3_frontend_rules_set(rules,3,1);ssx3_frontend_rules_set(rules,6,1);
 ssx3_frontend_rules_set(rules,7,1);ssx3_frontend_rules_set(rules,8,1);
 struct ssx3_native_game_state *first=NULL;int native=0;
 const char *previous_stage=f->stage;f->stage="E1A00 queued module cancellation";
 /* Preserve the pre-submission module cancellation case: E1A00 has
  * published its real owner and parent loan, but no task has entered. */
 uint32_t layer=p->scene_settings.current_layer;
 e=ssx3_native_production_game_module_publish(&context);
 struct ssx3_native_game_state *queued=loop->next;
 if(!e&&(!ssx3_native_production_game_module_is(queued)||!p->gameplay||p->published_game_module))e=EIO;
 if(!e&&(ssx3_native_game_start_services_close_script(dynamic_audio->start,&native)||native!=EBUSY))e=EIO;
 if(!e){struct ssx3_native_game_state_result r=queued->ops->ready(queued);
  if(r.native_error!=EBUSY||r.value)e=EIO;
 }
 if(queued){struct ssx3_native_game_state_result r=ssx3_native_production_game_module_abort(queued);
  if(!r.consumed){fprintf(stderr,"queued production module retained: %d\n",r.native_error);_Exit(1);}
  loop->next=NULL;if(!e)e=r.native_error;
 }
 if(!e&&(p->gameplay||p->published_game_module||p->scene_settings.current_layer!=layer))e=EIO;
 /* A real UI worker may be cancelled while it is only the queued next
  * owner. Join its task and destroy it without starting a module, then use
  * fresh allocations for the complete handoff below. */
 struct ssx3_native_game_state *cancelled=NULL;
 f->stage="D9950 queued UI worker cancellation";
 if(!e&&!ssx3_native_loading_game_construct(&cancelled,&context,&native))e=native?native:EIO;
 if(!e&&!ssx3_native_execution_manager_submit(loop->execution,&cancelled->task,&native))e=native?native:EIO;
 double cancel_deadline=active_draw_time()+180.0;
 while(cancelled&&ssx3_native_execution_manager_pending(loop->execution)){
  if(!ssx3_native_execution_manager_service_callback(loop->execution,&native)&&!e)e=native?native:EIO;
  int pump=active_draw_pump(f);if(pump&&!e)e=pump;
  if(active_draw_time()>cancel_deadline){fprintf(stderr,"loading cancellation retained worker: %d\n",e);_Exit(1);}
 }
 if(!e&&cancelled&&(cancelled->task.native_error||ssx3_native_execution_manager_status(loop->execution)))
  e=cancelled->task.native_error?cancelled->task.native_error:ssx3_native_execution_manager_status(loop->execution);
 if(cancelled){struct ssx3_native_game_state_result r=cancelled->ops->destroy(cancelled);
  if(!r.consumed){fprintf(stderr,"loading cancellation retained UI: %d\n",r.native_error);_Exit(1);}
  if(!e)e=r.native_error;
 }
 if(!e&&getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")){
  *rules=saved_rules;e=production_frame_rules_check(rules,&saved_rules,0);
 }
 int active_sound=getenv("SSX3_NATIVE_TEST_LOADER30")&&!(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")||getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"));
 if(!e&&!active_sound&&!ssx3_native_loading_pre_game_construct(&first,&context,&native))e=native?native:EIO;
 f->stage="D7D40 UI and production module loop";
 if(!e&&!active_sound){loop->next=first;
  if(getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")){
   e=production_frame_attach(f,p);if(!e)e=production_frame_admit(f,p);if(!e)e=production_loop_begin(p,first);
   if(!e){f->production_retirement.module=loop->current;f->production_retirement.game=p->gameplay;e=shared_fixture_body_ready(&f->shared_fixture);}
  }else {e=production_loop_begin(p,first);
   if(!e&&(!p->gameplay->post_menu||!p->gameplay->post_menu->sound||
      !p->gameplay->post_menu->sound->gameplay_queries))e=EIO;
  }
  /* D6E10's loading-UI snapshot may retire only its own generation. The
   * constructor's actual World images must survive until module retirement. */
  if(!e){struct ssx3_grid_crowd2d *crowd=p->gameplay->crowd2d;
   if(!crowd||!crowd->animation.opened)e=ENODATA;
   for(unsigned i=0;!e&&i<16;i++){
    int32_t id=crowd->animation.texture[i];
    if(id<0||!ssx3_renderer_texture_image(&front->renderer->textures,(unsigned)id))e=EIO;
   }
  }
 }
 if(!e&&getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR"))e=production_module_backend_error(f,p);
 else if(!e&&!active_sound&&getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")){
  int rejection=getenv("SSX3_NATIVE_TEST_HUD47_GROUP_REJECT")!=NULL;
  int actors48=getenv("SSX3_NATIVE_TEST_REPLAY41_ACTORS48")!=NULL;int32_t actors48_course=p->game_mode.selection.course;
  unsigned cycles=getenv("SSX3_NATIVE_TEST_REPLAY_UI_FILE")?1u:!actors48&&getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION")?4u:2u;
  for(unsigned i=0;i<cycles;i++){
   if(!e&&i){if(rejection)e=production_rejection_reselect(p);else if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION"))e=production_map_reselect(p,initial_course);
    if(!e&&actors48){int native=0;if(!ssx3_game_services_mode_course(p->frontend->services,actors48_course,&native))e=native?native:EIO;}
    if(!e)e=production_frame_rules_check(rules,&saved_rules,i);
    if(!e&&getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")){struct ssx3_game_services_owner *services=p->frontend->services;int matched=0;
     if(!ssx3_game_services_mode_category(services,4,&matched,&native)||!matched)e=native?native:ENODATA;
     if(!e&&(!ssx3_game_services_mode_event(services,12,&matched,&native)||!matched))e=native?native:ENODATA;
     if(!e&&!ssx3_game_services_restore_active_selection_snapshot(services,&native))e=native?native:EIO;
    }
    if(!e)e=production_frame_admit(f,p);if(!e)e=ssx3_native_production_game_module_publish(&context);
    if(!e)e=production_loop_begin(p,loop->next);
    if(!e){f->production_retirement.module=loop->current;f->production_retirement.game=p->gameplay;e=shared_fixture_body_ready(&f->shared_fixture);}}
   if(!e&&rejection){production_rejection_abort_error=0;int failure=production_frame_run(f,p,i);e=production_rejection_verify(p,i,failure);
    int cleanup=production_frame_join(f,p,0);if(!e)e=production_rejection_retired(p,i,cleanup);}
   else {if(!e)e=production_frame_run(f,p,actors48?i*2u:i);int retained=production_map_abort_retained;e=production_frame_join(f,p,e);if(!e&&retained)fprintf(stderr,"HUD47_MAP_PRELOAD_ABORT_PASS cycle=%u actual_module_body_retired\n",i);}if(e)break;
  }
 }else if(!e&&!active_sound)e=production_module_normal_stop(p);
 if(!e&&!getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")&&!getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"))e=production_module_fresh_reuse(f,&context,active_sound);
 if(!e&&getenv("SSX3_NATIVE_TEST_LOADER30_FATAL"))e=production_module_fatal_loader(f,&context);
 if(e)fprintf(stderr,"LOADING_GAME_HANDOFF_FAIL error=%d native=%d mode=%u current=%p next=%p published=%d manager=%d\n",
  e,native,loop->mode,(void *)loop->current,(void *)loop->next,p->published_game_module!=NULL,
  loop->execution?ssx3_native_execution_manager_status(loop->execution):0);
 if(getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"))e=production_frame_join(f,p,e);
 if(e&&p->gameplay&&p->gameplay->loading_prefix&&!ssx3_native_execution_manager_pending(loop->execution)){
  struct ssx3_gameplay_loader *failed=(void *)p->gameplay->loading_prefix;
  fprintf(stderr,"LOADER30_STOP loader=%u/%d prefix=%u/%d course=%u/%d roster=%u/%d post_menu=%u/%d early=%u\n",
   failed->stage,failed->error,failed->prefix.stage,failed->prefix.error,
   failed->prefix.course.stage,failed->prefix.course.error,failed->roster.stage,failed->roster.error,
   failed->post_menu.stage,failed->post_menu.error,failed->prefix.early_stage);
 }
 /* On any failure, join the actual submitted task before retiring either
  * Source state. The task manager and input timer remain the same owners. */
 struct ssx3_native_execution_manager *manager=loop->execution;
 double deadline=active_draw_time()+180.0;
 while(manager&&ssx3_native_execution_manager_pending(manager)){
  if(!ssx3_native_execution_manager_service_callback(manager,&native)&&!e)e=native?native:EIO;
  int pump=active_draw_pump(f);if(pump&&!e)e=pump;
  if(active_draw_time()>deadline){fprintf(stderr,"loading handoff retained worker: %d\n",e);_Exit(1);}
 }
 struct ssx3_native_process_state_retirement states={0};int consumed=0;
 deadline=active_draw_time()+180.0;
 while(!consumed){
  int cleanup=ssx3_native_process_state_retirement_continue(&states,p->engine,front,&consumed);
  if(!e&&states.consumed_error)e=states.consumed_error;
  if(consumed){if(!e)e=cleanup;break;}
  if((cleanup!=EBUSY&&cleanup!=EAGAIN)||active_draw_time()>deadline){
   fprintf(stderr,"LOADING_GAME_STATE_RETIRE_RETAINED first=%d cleanup=%d stage=%u\n",e,cleanup,states.stage);_Exit(1);
  }
  int pump=active_draw_pump(f);if(pump){fprintf(stderr,"LOADING_GAME_STATE_RETIRE_PUMP first=%d cleanup=%d\n",e,pump);_Exit(1);}
 }
 {int cleanup=ssx3_native_process_state_retirement_close(&states);if(cleanup){fprintf(stderr,"LOADING_GAME_STATE_OWNER_RETAINED error=%d\n",cleanup);_Exit(1);}}
 if(!e&&(p->module_owner||p->gameplay||p->published_game_module||p->scene_settings.layers||p->scene_settings.queries))e=EIO;
 *rules=saved_rules;front->start_services=NULL;front->animation=NULL;
 if(!e)e=ssx3_native_gameplay_owner_construct(&f->game);
 if(!e)e=ssx3_native_gameplay_owner_publish(&f->game,p);
 if(!e&&getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"))fprintf(stderr,"HUD47_PRODUCTION_MODULE_RETIRE_PASS actual_modules_full_parent_retirement\n");
 if(!e&&active_sound)fprintf(stderr,"LOADING_GAME_QUEUED_TASK_PASS real_292FD4_UI_worker_retirement\n");
 if(!e&&!active_sound)fprintf(stderr,"LOADING_GAME_HANDOFF_PASS D7D40 real_292FD4_UI ARA1 CC990 real_timer_source_retirement CA830_activated %s\n",getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")?"actual_CC290_D3840_qualified":"activation_component");
 if(!e)f->stage=previous_stage;
 return e;
}
static int hud47_restore_mode(struct player_speech_fixture *f,struct ssx3_game_services_owner *services)
{
 if(!f->restore_hud47_mode)return 0;
 if(f->gameplay_hud.game||(f->game.players&&(f->game.players->human_count||f->game.players->computer_count||f->game.players->computer_actor_count||f->game.players->player_count||f->game.players->phase_construct.kind||f->game.players->phase_rebuild_stage||f->game.players->phase_append_stage||f->game.players->phase_retire_kind||f->game.players->sound_start_borrowers)))return EBUSY;
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();if(!p)return ENODATA;
 int native=0,matched=0;
 if(!ssx3_game_services_mode_session(services,f->hud47_prior_session,&native))return native?native:EIO;
 {
  if(!ssx3_game_services_mode_category(services,f->hud47_prior_category,&matched,&native)||!matched)return native?native:ENODATA;
  if(!ssx3_game_services_mode_event(services,f->hud47_prior_event,&matched,&native))return native?native:EIO;
  if(p->game_mode.selection.event!=(int8_t)(uint8_t)f->hud47_prior_event)return EIO;
  if(!ssx3_game_services_mode_course(services,f->hud47_prior_course,&native))return native?native:EIO;
 }
 ssx3_game_mode_selection_set_base(&p->game_mode.selection,f->hud47_prior_base);
 if(!ssx3_game_services_mode_variant(services,f->hud47_prior_variant,&matched,&native))return native?native:EIO;
 if(!matched)return ENODATA;
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;
 f->restore_hud47_mode=0;
 fprintf(stderr,"HUD47_MULTI_MODE_RESTORE_PASS actual_session_base_variant_and_selection_owners\n");return 0;
}
static int hud47_rival_failure_retire(struct player_speech_fixture *f,int *first)
{
 if(!f||!first)return EINVAL;
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_player_manager *m=g->players;
 if(!g->constructed||!m)return 0;
 int e=0;
 if(g->state_two.active){e=ssx3_gameplay_state_abort_two(g);if(e&&g->state_two.active)return e;if(e&&!*first)*first=e;}
 if(g->state_service.phase_present||g->state_service.phase_pending){
  e=ssx3_gameplay_state_cancel_course_phase(g);
  if(e&&(g->state_service.phase_present||g->state_service.phase_pending))return e;if(e&&!*first)*first=e;
 }
 if(g->course_phase.script)return EBUSY;
 if(m->phase_construct.kind||m->phase_rebuild_stage||m->phase_append_stage){e=ssx3_player_manager_cancel_phase_construction(m);
  if(e&&(m->phase_construct.kind||m->phase_rebuild_stage||m->phase_append_stage))return e;if(e&&!*first)*first=e;}
 if(m->course_reset_stage||m->transition_reset_stage){e=ssx3_player_manager_cancel_course_reset(m);
  if(e&&(m->course_reset_stage||m->transition_reset_stage))return e;if(e&&!*first)*first=e;}
 if(g->state_service.state_one_update_stage||g->state_service.state_one_stage)return EBUSY;
 if(f->gameplay_hud.game){e=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);
  if(e&&f->gameplay_hud.game)return e;if(e&&!*first)*first=e;}
 e=ssx3_native_gameplay_close_view_effects(g);if(e)return e;
 e=ssx3_native_gameplay_close_views(g);if(e)return e;
 e=ssx3_native_gameplay_close_course_input(g);if(e)return e;
 if(m->computer_actor_count||m->phase_retire_kind==2){e=ssx3_player_manager_retire_computers_for_phase(m,1);
  if(e&&(m->computer_actor_count||m->phase_retire_kind))return e;if(e&&!*first)*first=e;}
 if(m->computer_count||m->phase_retire_kind==1){e=ssx3_player_manager_retire_computers_for_phase(m,0);
  if(e&&(m->computer_count||m->phase_retire_kind))return e;if(e&&!*first)*first=e;}
 if(m->computer_count||m->computer_actor_count||m->phase_construct.kind||m->phase_rebuild_stage||m->phase_append_stage||m->phase_retire_kind)return EBUSY;
 return 0;
}
static int player_lifecycle_speech(struct ssx3_native_sound_context *sound,
   struct ssx3_command_banks *banks,const struct ssx3_game_mode_selection *mode,const int *priority,
   struct ssx3_game_services_data *data,struct ssx3_native_game_action_owner *actions,int score_scope)
{
  if(score_scope==2&&getenv("SSX3_NATIVE_TEST_HUD47_READY_GPU")&&
     (!getenv("SSX3_NATIVE_TEST_HUD47_READY")||!getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")))return EINVAL;
  const int loader30_scope=score_scope==2&&(getenv("SSX3_NATIVE_TEST_LOADER30")||(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")||getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")));
  const int camera33_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_CAMERA33");
  const char *pulse23=getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23");
  const int pulse23_scope=score_scope==2&&pulse23&&!strcmp(pulse23,"1");
  const int audio46_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_AUDIO46");
  const int row44_scope=score_scope==2&&ssx3_native_fixture_case();
  if(score_scope==2&&(getenv("SSX3_NATIVE_TEST_AUDIO46_FADE")||getenv("SSX3_NATIVE_TEST_AUDIO46_METER"))&&!pulse23_scope)return EINVAL;
  if(pulse23_scope){
   const char *startup=getenv("SSX3_NATIVE_TEST_STATE3_SOUND_STARTUP");
   const char *hud=getenv("SSX3_NATIVE_TEST_STATE3_HUD_FRAME");
   const char *script=getenv("SSX3_NATIVE_TEST_SCRIPT_SOUND_FRAME");
   if(audio46_scope||!startup||strcmp(startup,"1")||!hud||strcmp(hud,"1")||!script||strcmp(script,"1"))return EINVAL;
  }
  const int audio46_lifetime_scope=score_scope==0&&getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME");
  const int hud47_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_HUD47");
  const int camera32_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_CAMERA32");
  const int class37_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_CLASS37");
  const int material35_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_MATERIAL35");
  const int fence36_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_FENCE36");
  const int trail25_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_TRAIL25");
  const int spark26_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_SPARK26");
  const int effects27_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_EFFECTS27");
  const int manager28_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_MANAGER28");
  const int focused_draw_scope=audio46_scope||camera33_scope||camera32_scope||material35_scope||fence36_scope;
  const int input47_scope=score_scope==2&&getenv("SSX3_NATIVE_TEST_HUD47_INPUT");
  const int focused_component_scope=row44_scope||input47_scope||pulse23_scope||hud47_scope||class37_scope||focused_draw_scope||trail25_scope||spark26_scope||effects27_scope||manager28_scope;
  if(player_speech_owner)return EBUSY;
  player_speech_owner=calloc(1,sizeof *player_speech_owner);if(!player_speech_owner)return ENOMEM;
  struct player_speech_fixture *f=player_speech_owner;f->sound=sound;f->stage="parents";f->live_priority=priority;
  struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
  struct ssx3_render_world *render=sound->process->world;
  if(!process||!render||process->gameplay)return EINVAL;
  int error=ssx3_native_gameplay_owner_construct(&f->game);if(error)return error;
  error=ssx3_native_gameplay_owner_publish(&f->game,process);if(error)return error;
  if(focused_component_scope&&!process->effect_buckets.opened){
   error=ssx3_game_effect_buckets_open(&process->effect_buckets,9);if(error)return error;
   f->opened_effect_buckets=1;
  }
  if(score_scope!=2){
   if(!process->effect_buckets.opened){error=ssx3_game_effect_buckets_open(&process->effect_buckets,9);if(error)return error;f->opened_effect_buckets=1;}
   error=ssx3_native_gameplay_open_course_triggers(&f->game);if(error)return error;
  }
  const uint32_t counts[3]={0,2,53},sizes[3]={0x4000,0x8000,0x20000};
  if(score_scope!=2){
   error=ssx3_gameplay_world_construct(&f->world,render,sound->files,*priority,counts,sizes,&f->settings);
   f->game.world=&f->world;if(error)return error;
   error=ssx3_native_grid_actor_bind_stream_clock(&f->world.parent.grid,process);if(error)return error;
  }
   ssx3_native_script_runtime_construct(&f->scripts);f->script_owner=&f->scripts;
  struct ssx3_character_process *characters=NULL;int native=0;
  if(!ssx3_game_services_characters(sound->process->services,&characters,&native))return native?native:EIO;
    f->stage="Script archive and runtime index";
    if(score_scope==2){
     if(!dynamic_audio||&dynamic_audio->sound!=sound->process)return EINVAL;
     struct ssx3_native_sound_start_bindings bindings={sound->process,&dynamic_audio->exits,
      sound->process->random,NULL,&dynamic_audio->world_audio};
     if(!ssx3_native_game_start_services_create(&dynamic_audio->start,process->engine,process->frontend,
       sound->files,priority,&f->animation,&bindings,sound->process->services,&native))return native?native:EIO;
     if(!ssx3_native_game_start_services_open_script(dynamic_audio->start,&native))return native?native:EIO;
     if(!ssx3_native_game_start_services_open_world_audio(dynamic_audio->start,&native))return native?native:EIO;
     f->script_owner=ssx3_native_game_start_script(dynamic_audio->start);if(!f->script_owner)return ENODATA;
    }else{
     struct ssx3_native_file_request script_mount={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
      .input.mount={"data/scripts/scdat.big","data/scripts/scdat.big"}};
     error=group_file_job(sound->files,&script_mount);f->script_provider=script_mount.result.provider;if(error)return error;
     if(!ssx3_native_script_runtime_open(&f->scripts,sound->files,priority,&native))return native?native:EIO;
     if(!ssx3_native_script_archive_slots_open(&f->local_script_archives,sound->files,&native))return native?native:EIO;
     f->scripts.archives=&f->local_script_archives;
     ssx3_native_script_embedded_construct(&f->script_embedded);
     f->scripts.observers.embedded=&f->script_embedded;
     for(unsigned i=0;i<2;i++)f->script_embedded.composite[i].runtime=&f->scripts;
    }
    if(score_scope!=2){error=ssx3_native_gameplay_open_script_observers(&f->game,&f->script_owner->observers);if(error)return error;}
    f->inputs=(struct ssx3_player_lifecycle_inputs){.gameplay=&f->game,.scripts=&f->script_owner->observers,
    .sound=sound,.sound_process=sound->process,.services=sound->process->services,.characters=characters,.service_data=data};
    if(score_scope==2){
     /* Real process animation and GameStart Script resources precede Humans. */
     if(ssx3_animation_runtime_open_selection(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK||
        ssx3_animation_runtime_open_mapping(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK||
        ssx3_animation_runtime_open_registry(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)return EIO;
     f->inputs.animation_assets=ssx3_native_game_start_animations(dynamic_audio->start);
     f->inputs.script_sounds=ssx3_native_game_start_sounds(dynamic_audio->start);
     if(!f->inputs.animation_assets||!f->inputs.script_sounds)return ENODATA;
     if(!ssx3_animation_assets_bind_registry(f->inputs.animation_assets,f->animation.registry,&native))return native?native:EIO;
     /* Material35 uses the fresh dynamic component lifetime below. The
      * unchanged worker/CC990 suites have separate accepted receipts. */
     if(!focused_component_scope){
     /* The prior frontend palette is retired before CC990 reloads irr.dat. */
     if(!ssx3_scene_light_palette_file_close(process->frontend->light_palette,sound->files))return EBUSY;
     f->stage="Sound worker real archive replacement";
     if(!loader30_scope){error=player_sound_worker_probe(f);if(error)return error;}
     f->stage="CC990 prefix, CC370 and CCC84 through CCD60";
     error=player_cc370_probe(f,banks,actions);if(error)return error;
     if(!ssx3_scene_light_palette_file_open(process->frontend->light_palette,sound->files,*priority))return EIO;
     /* The next suite is a fresh GameModule lifetime. The earlier selected
      * phase and pending state remain Source fields until this real close. */
     error=ssx3_native_gameplay_close_debug_font(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_menu_texture(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_script_channels(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_course_triggers(&f->game);if(error)return error;
     error=ssx3_native_gameplay_owner_close(&f->game);if(error)return error;
     if(loader30_scope){f->loader30_completed=1;return 0;}
     if(getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")){f->channel_completed=1;return 0;}
     error=ssx3_native_gameplay_owner_construct(&f->game);if(error)return error;
     error=ssx3_native_gameplay_owner_publish(&f->game,process);if(error)return error;
     }
     if(f->game.post_menu||f->loader.post_menu.game||f->loader.post_menu.final_ai||f->loader.post_menu.final_visual||f->loader.post_menu.final_stats)return EBUSY;
     error=ssx3_native_gameplay_open_course_triggers(&f->game);if(error)return error;
     error=ssx3_native_gameplay_open_script_module(&f->game,f->script_owner);if(error)return error;
     error=player_equipment_prepare_probe(sound->process->services,characters,NULL);if(error)return error;
     error=ssx3_gameplay_world_construct(&f->world,render,sound->files,*priority,counts,sizes,&f->settings);
     f->game.world=&f->world;if(error)return error;
     error=ssx3_native_grid_actor_bind_stream_clock(&f->world.parent.grid,process);if(error)return error;
     error=ssx3_gameplay_cc990_effects_open(&f->extracted_fx,&f->game,render->renderer,sound->files,priority);if(error)return error;
     ssx3_wscript_process_initialize_queue(&f->world_scripts);
    }
    error=ssx3_native_gameplay_open_replay(&f->game);if(error)return error;
    error=ssx3_native_gameplay_open_players(&f->game);if(error)return error;
   f->stage="authored AIPaths and reset services";
    error=player_fixture_track(sound->files,&f->game.process->ai_paths,&f->game.process->player,
     &f->original_track,&f->original_track_size,&f->world,&f->world_provider,
     sound->process->services,&process->game_mode.map_catalog,&f->track_ids,f->script_owner);if(error)return error;
    error=ssx3_native_gameplay_open_player_world(&f->game);if(error)return error;
   if(score_scope!=2){
    ssx3_wscript_process_initialize_queue(&f->world_scripts);
    if(ssx3_animation_runtime_open_selection(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK||
       ssx3_animation_runtime_open_mapping(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK||
       ssx3_animation_runtime_open_registry(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)return EIO;
    error=ssx3_player_animation_source_construct(&f->source,&f->animation);if(error)return error;
    if(ssx3_player_animation_source_load(&f->source,sound->files,priority)!=SSX3_ANIMATION_RUNTIME_OK)return EIO;
    if(!ssx3_animation_assets_open(&f->script_animations,f->animation.registry,16,1))return ENOMEM;
    if(!ssx3_script_sound_resources_open(&f->script_sounds,sound->process,16,10,&native))return native?native:EIO;
    f->inputs.animation_assets=&f->script_animations;f->inputs.script_sounds=&f->script_sounds;
   }
   /* Explicit normal-route component input, through the real mode constructor.
    * No Player state or returned readiness is supplied by this fixture. */
   ssx3_game_mode_selection_initialize(&f->load_mode,mode->title);
    f->reset=(struct ssx3_player_reset_services){.world=f->game.player_world,.renderer=render->renderer,
    .render_world=render,.effects=&render->player_effects_tuning,.settings=&f->settings,
    .module=&f->game,.players=f->game.players,.track=&f->game.process->ai_paths.data,.characters=characters,.service_data=data,
    .mode=&f->load_mode,.courses=&process->game_mode.map_catalog,.animations=f->animation.mapping,
    .catalog=&f->animation.selection->catalog,.random=&process->gameplay_random,
    .course_progress=&process->course_progress,.placement_radius=&process->player.placement_radius,
    .special_lift=&process->player.special_lift,.contact_extent=&process->player.contact_extent,
     .ground_min_factor=&process->player.ground_min_factor};
    f->reset.surfaces=f->game.surfaces;f->reset.scripts=&f->world_scripts;
   if(score_scope==2){
    /* The genuine kind-0 service writes a zero-participant snapshot, then
     * complete 13860 and six admitted empty 11E90 frames produce tick 6. */
    struct ssx3_game_mode_selection *selection=data->mode_selection;
    if(!selection)return ENODATA;
    /* Use actual kind-0 operations to leave the retained category-4 mode.
     * The authored session 1/category 3 row produces delta 0, including its
     * real character/profile side effects; no manager count is assigned. */
    f->stage="dynamic real session/category selection";int selected=0;
    if(!ssx3_game_services_mode_session(sound->process->services,1,&native))return native?native:EIO;
    if(!ssx3_game_services_mode_category(sound->process->services,3,&selected,&native))return native?native:EIO;
    if(!selected||selection->delta)return ENODATA;
    error=ssx3_game_mode_selection_set_variant(selection,0);if(error)return error;
    /* The same real two-player mode setup used below now also admits the
     * source-order Manager factory and its real cleanup/reentry. */
    ssx3_game_mode_selection_set_base(selection,2);
    if(!ssx3_game_services_restore_active_selection_snapshot(sound->process->services,&native))return native?native:EIO;
    int32_t saved_ports[2];
    for(unsigned i=0;i<2;i++){
     if(!ssx3_game_services_active_controller(sound->process->services,i,&saved_ports[i],&native))return native?native:EIO;
     if(!ssx3_game_services_character_controller(sound->process->services,i,(int32_t)i,&native))return native?native:EIO;
    }
    error=player_populated_manager_probe(f,actions,banks);
    for(unsigned i=0;i<2;i++)if(!ssx3_game_services_character_controller(sound->process->services,i,saved_ports[i],&native)&&!error)error=native?native:EIO;
    if(error)return error;
    ssx3_game_mode_selection_set_base(selection,0);
    if(!ssx3_game_services_restore_active_selection_snapshot(sound->process->services,&native))return native?native:EIO;
    struct ssx3_game_configuration *config=NULL;
    if(!ssx3_game_services_configuration(sound->process->services,&config,&native))return native?native:EIO;
    f->stage="dynamic zero-player HUD/state owner";
    error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(error)return error;
    f->stage="dynamic manager real empty initialization";
    error=ssx3_player_manager_initialize_empty(f->game.players,&f->reset,&f->animation,sound->files,priority);if(error)return error;
    f->stage="dynamic manager six real empty frames";
    /* The full-frame fixture constructs Players before its first frame,
     * preserving the real first Focus snapshot. The separate empty-frame
     * component continues to exercise its six genuine empty updates. */
    if(!manager28_scope&&!hud47_scope)for(unsigned i=0;i<6;i++){error=ssx3_player_manager_frame_empty(f->game.players,&f->reset);if(error)return error;}
    if(f->game.players->tick!=((manager28_scope||hud47_scope)?0u:6u))return EIO;
    f->stage="dynamic empty HUD retirement";
    error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
    f->stage="dynamic participant selection restore";
    ssx3_game_mode_selection_set_base(selection,2);
    if(!ssx3_game_services_restore_active_selection_snapshot(sound->process->services,&native))return native?native:EIO;
  if(getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")){
   const char *choice=getenv("SSX3_NATIVE_TEST_HUD47_RIVAL");
   int target=!strcmp(choice,"4")?4:!strcmp(choice,"5")?5:0;
   if(!target||!input47_scope||getenv("SSX3_NATIVE_TEST_HUD47_MULTI")||f->script_owner->course.entry_stage)return ENOTSUP;
   f->hud47_prior_session=selection->session;f->hud47_prior_base=selection->base;f->hud47_prior_variant=selection->variant;
   f->hud47_prior_category=selection->category;f->hud47_prior_event=selection->event;f->hud47_prior_course=selection->course;f->restore_hud47_mode=2;
   f->stage="HUD47 rival category selection";
   if(!ssx3_game_services_mode_category(sound->process->services,target==4?5:6,&selected,&native)||!selected)return native?native:ENODATA;
   f->stage="HUD47 rival event selection";
   if(!ssx3_game_services_mode_event(sound->process->services,target,&selected,&native)||!selected)return native?native:ENODATA;
   f->stage="HUD47 rival active selection restore";
   if(!ssx3_game_services_restore_active_selection_snapshot(sound->process->services,&native))return native?native:EIO;
   fprintf(stderr,"HUD47_RIVAL_MODE_SOURCE_PASS category=%d event=%d before_Human_and_Course_filters\n",selection->category,selection->event);
  }
  if(getenv("SSX3_NATIVE_TEST_HUD47_MULTI")){
   if(!input47_scope||process->game_mode.selection.session!=1||process->game_mode.selection.category!=3||f->script_owner->course.entry_stage)return ENOTSUP;
   f->hud47_prior_session=process->game_mode.selection.session;
   f->hud47_prior_base=process->game_mode.selection.base;f->hud47_prior_variant=process->game_mode.selection.variant;
   f->hud47_prior_category=selection->category;f->hud47_prior_event=selection->event;f->hud47_prior_course=selection->course;
   f->restore_hud47_mode=1;int native=0,matched=0;
   f->stage="HUD47 multiplayer session selection";
   if(!ssx3_game_services_mode_session(sound->process->services,2,&native))return native?native:EIO;
   f->stage="HUD47 multiplayer event selection";
   if(!ssx3_game_services_mode_event(sound->process->services,2,&matched,&native)||!matched)return native?native:ENODATA;
   f->stage="HUD47 multiplayer active selection restore";
   if(!ssx3_game_services_restore_active_selection_snapshot(sound->process->services,&native))return native?native:EIO;
   fprintf(stderr,"HUD47_MULTI_MODE_SOURCE_PASS real_FE_session2_event2_setters_and_selection_restore_before_Humans_and_Course_filters\n");
  }
    f->stage="dynamic Human create and load";
    error=ssx3_player_human_create(&f->human,&f->inputs);if(error)return error;
    error=player_fixture_load(f,banks,&f->reset);if(error)return error;
    if(!ssx3_game_services_active_controller(sound->process->services,0,&f->final_controller_port,&native))return native?native:EIO;
    if(!ssx3_game_services_character_controller(sound->process->services,0,0,&native))return native?native:EIO;
    f->restore_controller=1;
    error=ssx3_player_human_bind_input(f->human,actions);if(error)return error;
    error=ssx3_player_manager_adopt_human(f->game.players,&f->human);if(error)return error;
    error=player_fixture_open_views(f,actions,0);if(error)return error;
    struct ssx3_player *player=f->game.players->players[0];
    /* The ordinary route loads WORLD/MAIN before its Rider Sound event.
     * This separate lifetime must use that same actual bank producer. */
    f->stage="dynamic real WORLD/MAIN Sound bank";int main_loaded=0;
    error=ssx3_native_sound_context_world_main(sound,&main_loaded);if(error)return error;
    if(!main_loaded)return ENODATA;
    f->stage="dynamic authored Rider Sound";
    error=ssx3_test_player_sound_ready(player,&f->animation,&f->reset);if(error)return error;
    if(row44_scope){
     const char *which=ssx3_native_fixture_case();
     f->stage="row44 original queue and mission method boundaries";
     struct shared_fixture *shared=&f->shared_fixture;
     int mission=!strcmp(which,"mission");
     int mission39=!strcmp(which,"mission39");
     int mission39_two=!strcmp(which,"mission39-two");
     int replay41=!strcmp(which,"replay41");
     int replay41_surface=!strcmp(which,"replay41-surface");
     int replay41_manager=!strcmp(which,"replay41-manager");
     int replay41_wscript=!strcmp(which,"replay41-wscript");
     unsigned kind=!strcmp(which,"self")?1:!strcmp(which,"predecessor")?2:0;
     if(!mission&&!mission39&&!mission39_two&&!replay41&&!replay41_surface&&!replay41_manager&&!replay41_wscript&&!kind)return EINVAL;
     if(mission39_two||replay41_manager){
      f->stage="Mission39 actual two-Human parents";
      error=player_fixture_two_humans(f,actions,banks,2);if(error)return error;
      error=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,2);if(error)return error;
      error=ssx3_native_gameplay_open_view_effects(&f->game,&f->script_owner->observers);if(error)return error;
      error=ssx3_test_player_sound_ready(f->game.players->players[1],&f->animation,&f->reset);if(error)return error;
     }
     error=(mission39||mission39_two||replay41||replay41_manager||replay41_wscript)?shared_fixture_open(shared,f,banks,-1,0):mission?shared_fixture_qualify_map(shared,f,banks):shared_fixture_open(shared,f,banks,replay41_surface?8:kind==1?11:16,1);
     if(!error){shared->stage=replay41?"Replay41 services":mission39?"Mission39 factory":mission?"mission body":"Sky body";error=replay41_wscript?player_replay41_wscript_probe(shared):replay41_manager?player_replay41_manager_probe(shared):replay41_surface?player_replay41_surface_probe(shared):replay41?player_replay41_probe(shared):mission39_two?player_mission39_two_probe(shared):mission39?player_mission39_probe(shared):mission?row44_mission_method_probe(shared,0,5):row44_sky_fixture(shared,kind);}
     if(error)shared_fixture_fail(shared,error);
     {int x=shared_fixture_close(shared);if(!error)error=x;}
     if(error)return error;
     goto material35_retire;
    }
    if(hud47_scope){
     f->stage="HUD47 actual one-Human frame and score list";
     error=player_hud47_probe(f,banks);if(error)return error;
     goto material35_retire;
    }
    if(trail25_scope){
     f->stage="trail25 real Human reset history";
     error=player_trail25_probe(player,&f->reset);if(error)return error;
     goto material35_retire;
    }
    if(spark26_scope){
     f->stage="spark26 real Human effect update";
     error=player_spark26_probe(player,&f->reset,banks);if(error)return error;
     goto material35_retire;
    }
    if(effects27_scope||manager28_scope){
     f->stage="effects27 actual paired Human resources";
     error=player_fixture_two_humans(f,actions,banks,2);if(error)return error;
     error=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,2);if(error)return error;
     error=ssx3_native_gameplay_open_view_effects(&f->game,&f->script_owner->observers);if(error)return error;
     error=ssx3_test_player_sound_ready(f->game.players->players[1],&f->animation,&f->reset);if(error)return error;
     f->stage="effects27 ordered Physics callbacks";
     if(manager28_scope){error=player_manager28_probe(f,banks);if(error)return error;}
     else {error=player_effects27_probe(f->game.players,&f->reset,banks);if(error)return error;
      error=player_color_effects27_probe(f->game.players,&f->reset,banks);if(error)return error;}
     if(!manager28_scope||!getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE"))goto material35_retire;
    }
    const char *bam8=getenv("SSX3_NATIVE_TEST_BAM8_DIR");if(!bam8||!*bam8)return ENODATA;
    f->stage="dynamic state-4 collision Script owner";
    error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(error)return error;
    error=ssx3_gameplay_state_request_four(&f->game,0);if(error)return error;
    f->stage="dynamic authored class-4 probe";
    error=ssx3_native_gameplay_open_property_caches(&f->game,f->world.render);if(error)return error;
    error=ssx3_native_gameplay_bind_property_caches(&f->game);if(error)return error;
    if(manager28_scope&&getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")){
     f->stage="Sound46 standalone fixed-buffer retirement before World load";
     error=player_world_sound_retire(f);if(error)return error;
     if(sound->world_buffer_stage||sound->world_start.load_stage||sound->world_start.retire_stage||
        sound->events.event_groups||sound->events.crowd.initialized)return EBUSY;
     fprintf(stderr,"AUDIO46_PAUSE_WORLD_PREP real_standalone_fixed_buffers_retired\n");
     const char *bam4=getenv("SSX3_NATIVE_TEST_BAM4_COLLISION_DIR");if(!bam4||!*bam4)return ENODATA;
     error=player_property_sound_probe(f,player,bam4);if(error)return error;
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;goto material35_retire;
    }
    if(!fence36_scope&&!camera32_scope&&!camera33_scope&&!audio46_scope&&!getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")){f->stage="dynamic authored class-4 probe";error=player_dynamic_probe(f,player,bam8);if(error)return error;}
    if(class37_scope){
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     goto material35_retire;
    }
    if(focused_draw_scope){
     f->stage=audio46_scope?"audio46 actual DJ7 speech playback":camera33_scope?"camera33 interaction branches":camera32_scope?"camera32 real section and targets":fence36_scope?"fence36 real section active draw":"material35 real section active draw";
     error=player_active_draw_probe(f,player,banks);if(error)return error;
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     goto material35_retire;
    }
    if(getenv("SSX3_NATIVE_TEST_HUD47_MULTI")){
     f->stage="session2 actual two-Human roster before Course filter activation";
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     error=player_fixture_two_humans(f,actions,banks,2);if(error)return error;
     error=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,2);if(error)return error;
     error=ssx3_native_gameplay_open_view_effects(&f->game,&f->script_owner->observers);if(error)return error;
     error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(error)return error;
    }
    f->stage="real section active draw";error=player_active_draw_probe(f,player,banks);if(error)return error;
    const char *bam4=getenv("SSX3_NATIVE_TEST_BAM4_COLLISION_DIR");if(!bam4||!*bam4)return ENODATA;
    error=player_property_sound_probe(f,player,bam4);if(error)return error;
    /* The real WScript phase consumes the earlier independent components'
     * actual event queue before the next real-tick component sequence. */
    f->stage="bounded WScript event component frame";
    int script_events=f->world_scripts.event_count;
    error=ssx3_wscript_process_frame(&f->world_scripts,&f->world.parent.grid.world);if(error)return error;
    if(f->world_scripts.event_count||f->world_scripts.current_object||f->world_scripts.mission_current)return EIO;
    fprintf(stderr,"PLAYER_WSCRIPT_FRAME bounded_empty_missions events=%d\n",script_events);
    error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
    f->stage="dynamic two-Human probe";
    if(getenv("SSX3_NATIVE_TEST_HUD47_MULTI")){
     error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,config);if(error)return error;
     error=player_peer_probe(f,f->game.players->humans[0],f->game.players->humans[1]);if(error)return error;
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     error=ssx3_native_gameplay_close_view_effects(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
    }else if(getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")){
     error=ssx3_native_gameplay_close_view_effects(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
    }else {error=player_fixture_two_humans(f,actions,banks,1);if(error)return error;}
    /*13940's actual12710 resets the manager clock. Run it after the peer
     * component that needs the earlier genuine six empty-frame ticks. */
    f->stage="real common Player course metrics and ranking reset";
    error=ssx3_player_manager_reset_for_course(f->game.players,sound->process->services,1);if(error)return error;
    if(f->game.players->tick||f->game.players->ranking_kind||f->game.players->course_reset_stage)return EIO;
    for(int32_t i=0;i<f->game.players->player_count;i++)if(f->game.players->players[i]->course_rank_164)return EIO;
    fprintf(stderr,"PLAYER_COURSE_RESET_PASS actual_13940_12710_metrics_records_Physics_animation_reset_real_clock_reset_11E30_ranks humans=%d computers=%d\n",f->game.players->human_count,f->game.players->computer_count);

    if(!pulse23_scope&&!input47_scope){
    f->stage="dynamic actual category terrain query and hint lifetime";
    const char *terrain=getenv("SSX3_NATIVE_TEST_BAM1_DIR");if(!terrain||!*terrain)return ENODATA;
    error=player_physics_query_probe(f,player,terrain);if(error)return error;
    f->stage="dynamic mode4 terrain response and exit";
    error=player_physics_mode4_terrain_probe(f,player,actions);if(error)return error;
    f->stage="dynamic air actual frame operations";
    error=player_physics_air_probe(f,player,actions);if(error)return error;
    f->stage="dynamic Ground actual frame operations";
    error=player_physics_ground_probe(f,player,actions);if(error)return error;
    f->stage="dynamic Board actual frame operations";
    error=player_physics_board_probe(f,player,actions);if(error)return error;
    f->stage="authored course-trigger callbacks and retirement";
    error=player_course_trigger_probe(f,player,actions,terrain);if(error)return error;
    }
    /* Reconstruct actual live GameViews after the two-Human component has
     * closed its views; positional Sound monitors consume these cameras. */
    f->stage="dynamic Sound listener views";
    int32_t listener_count=f->game.players->human_count;
    if(listener_count<1||listener_count>2)return ENODATA;
    error=ssx3_native_gameplay_open_views(&f->game,&f->script_owner->observers,actions,(unsigned)listener_count);if(error)return error;
    for(int32_t i=0;i<listener_count;i++){
     error=ssx3_game_view_controller_reset(f->game.views->controllers[i],ssx3_player_manager_tick(f->game.players));if(error)return error;
     error=ssx3_game_view_update(f->game.views->owned_views[i]);if(error)return error;
    }
    f->stage="state1/state2 real runtime callbacks and HUD lifecycle";
    error=player_state2_runtime_probe(f,banks);if(error)return error;
    /* Deliver complete Source Sound frames only on observed real scheduler
     * ticks while both Humans and their Physics owners are still live.
     * 11B950/1070F0 may naturally expire an actual retained speech mapping. */
    f->stage="dynamic pre-retirement Sound frames";
    uint32_t sound_tick=atomic_load(&sound->process->callbacks->elapsed_ticks);unsigned sound_frames=0;
    for(unsigned wait=0;wait<5000;wait++){
     int mappings=0;
     error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)return error;
     for(unsigned j=0;j<10;j++)if(sound->speech.timers[j].active){
      for(unsigned i=0;i<2;i++)if(f->game.players->owned_humans[i]&&
       sound->speech.timers[j].entity==f->game.players->owned_humans[i]->player.speech_entity)mappings=1;
     }
     /* Only a real Player position loan requires this Player to stay live.
      * Static position copies and other owners are independent. 110350 in
      * the imminent Player destructor resets that Player's subject monitors;
      * keep their backing until that actual reset, without waiting here for
      * a persistent loop to complete naturally. */
     for(unsigned j=0;j<64;j++){
      const struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[j];
      if(!m->mode||!m->attachment_owner)continue;
      for(unsigned i=0;i<2;i++)if(f->game.players->owned_humans[i]){
       struct ssx3_player *p=&f->game.players->owned_humans[i]->player;
       if(p->speech_entity&&m->attachment_owner==&p->speech_entity->owner&&
          !(m->subject.kind==SSX3_SOUND_SUBJECT_PLAYER&&m->subject.value.player==p))mappings=1;
      }
     }
     {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock)return unlock;}
     error=atomic_load(&sound->process->device.tick.error);
     if(error){fprintf(stderr,"PLAYER_SOUND_FRAME device_tick_error=%d completed_frames=%u\n",error,sound_frames);return error;}
     if(!mappings)break;
     if(!ssx3_native_file_pump_actor(sound->files,&native))return native?native:EIO;
     ssx3_process_callbacks_dispatch(sound->process->callbacks,0);
     error=atomic_load(&sound->process->callbacks->error);if(error)return error;
     uint32_t now=atomic_load(&sound->process->callbacks->elapsed_ticks);
     if(now!=sound_tick){sound_tick=now;error=ssx3_native_sound_context_update_initial(sound);if(error){
      unsigned j=sound->inherited.monitor_update_cursor;
      struct ssx3_sound_bank_monitor *m=j<64?&sound->inherited.monitors[j]:NULL;
      struct ssx3_native_game_process_context *source=ssx3_native_game_process_current();
      fprintf(stderr,"PLAYER_SOUND_FRAME phase=%u monitor=%u mode=%d viewport=%d views=%u slots=%u game=%d game_constructed=%d manager=%d manager_constructed=%d player0=%d physics0=%d error=%d\n",
       sound->source_update_phase,j,m?m->mode:-1,m?m->viewport:-1,f->game.views?f->game.views->camera_count:0,
       source?source->state_slots_initialized:0,source&&source->gameplay!=NULL,
       source&&source->gameplay?source->gameplay->constructed:0,
       f->game.players!=NULL,f->game.players?f->game.players->constructed:0,
       f->game.players&&f->game.players->players[0]!=NULL,
       f->game.players&&f->game.players->players[0]?f->game.players->players[0]->physics.constructed:0,error);return error;}++sound_frames;}
     if(wait==4999){
      error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)return error;
      fprintf(stderr,"PLAYER_SOUND_GROUP_FRAME source_frames=%u audio_ticks=%u device_error=%d\n",sound_frames,sound->inherited.clock.actor->time,atomic_load(&sound->process->device.tick.error));
      for(unsigned j=0;j<64;j++){const struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[j];
       if(m->mode&&m->attachment){
        fprintf(stderr,"PLAYER_SOUND_FRAME retained monitor=%u mode=%d handle=%d close=%u viewport=%d bank=%d instrument=%d dynamic=%d subject=%d\n",j,m->mode,m->handle,m->close_on_end,m->viewport,m->bank_slot,m->instrument,m->attachment_owner!=NULL,m->subject.kind);
        struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
        if(m->mode==1&&m->handle>=0&&pool){
         size_t root=(uint32_t)m->handle&255u;
         if(root<pool->count){
          struct ssx3_audio_channel_slot *initial=&pool->slots[root];
          uint8_t tag=initial->event_tag;
          for(size_t k=0;k<pool->count;k++){
           struct ssx3_audio_channel_slot *slot=&pool->slots[k];
           if(k!=root&&(!tag||slot->event_tag!=tag))continue;
           struct ssx3_audio_voice_group *g=slot->group;
           fprintf(stderr,"PLAYER_SOUND_GROUP monitor=%u slot=%zu state=%u tag=%u last=%u kind=%d handle=%u stopped=%u pitch=%u factor=%u base=%u family=%u count=%u\n",j,k,slot->state,slot->event_tag,slot->event_last,slot->kind,g?g->handle:0,g?g->stopped:0,g?g->final_pitch:0,g?g->source_factor:0,g?g->base_pitch:0,g?g->hardware_family:0,g?g->count:0);
           if(g)for(unsigned c=0;c<g->count&&c<2;c++)fprintf(stderr,"PLAYER_SOUND_CHANNEL monitor=%u slot=%zu channel=%u active=%u paused=%u frequency=%u step=%u position=%u remaining_bytes=%zu pending_samples=%u\n",j,k,c,g->component[c].active,g->rate[c].paused,g->rate[c].frequency,g->rate[c].step,g->rate[c].source_position,g->voice.channel[c].remaining,g->voice.channel[c].pending_count);
          }
         }
        }
       }
      }
      {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock)return unlock;}
      return ETIMEDOUT;
     }
     struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
    }
    fprintf(stderr,"PLAYER_SOUND_FRAME complete_source_frames=%u actual_views=%d natural_mapping_non_subject_monitor_retirement=1\n",sound_frames,listener_count);
material35_retire:
    f->stage="dynamic Sound listener view retirement";
    error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
    error=ssx3_native_gameplay_close_effect_settings(&f->game);if(error)return error;
    /* Complete real Player retirement while Sound and its audio actor remain
     * alive. EBUSY retains the actual reverse loans; only the normal audio
     * producer and file/callback pumps may release them. */
    f->stage="dynamic Human and Sound loan retirement";
    for(unsigned wait=0;wait<5000;wait++){
     /* 1115D0 consumes actual queued handles against the live Sound clock;
      * its liveness checks retire naturally completed monitor backing. */
     error=ssx3_sound_player_queue_update(sound);if(error)return error;
     /* An expired queue entry may have dropped a still-live handle. Query
      * each actual retained Player monitor by its own handle through FF260;
      * FE8F0 consumes it only once its real backend is no longer live. */
     error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)return error;
     for(unsigned j=0;j<64&&!error;j++){
      struct ssx3_sound_bank_monitor *monitor=&sound->inherited.monitors[j];int matches=0;
      for(unsigned i=0;i<2;i++)if(f->game.players->owned_humans[i]){
       struct ssx3_native_speech_entity *entity=f->game.players->owned_humans[i]->player.speech_entity;
       if(entity&&monitor->attachment_owner==&entity->owner)matches=1;
      }
      if(matches&&monitor->mode>=1&&monitor->mode<=3){
       struct ssx3_sound_bank_monitor *actual=NULL;
       error=ssx3_sound_inherited_find_monitor(&sound->inherited,monitor->mode,monitor->handle,&actual);
      }
     }
     {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(!error)error=unlock;}
     if(error)return error;
     if(getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")&&f->game.players->computer_count){error=ssx3_player_manager_retire_computers_for_phase(f->game.players,0);if(error&&error!=EBUSY)return error;}
     if(f->game.players->owned_humans[1]){error=ssx3_player_manager_retire_human(f->game.players,1);if(error&&error!=EBUSY)return error;}
     if(player_fixture_human(f)){error=player_fixture_close_human(f);if(error&&error!=EBUSY)return error;}
     if(!f->game.players->owned_humans[1]&&!player_fixture_human(f)&&!f->game.players->computer_count&&!f->game.players->computer_actor_count&&!f->game.players->phase_construct.kind&&!f->game.players->phase_rebuild_stage&&!f->game.players->phase_append_stage&&!f->game.players->phase_retire_kind)break;
     if(wait==4999){
      int lock_error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);
      if(lock_error)return lock_error;
      for(unsigned i=0;i<2;i++)if(f->game.players->owned_humans[i]){
       struct ssx3_player *p=&f->game.players->owned_humans[i]->player;size_t loans=0;
       if(p->speech_entity)ssx3_speech_player_entity_outstanding(p->speech_entity,&loans);
       fprintf(stderr,"PLAYER_DYNAMIC_RETIRE human=%u loans=%zu input=%d physics=%d resources=%d camera=%u\n",
        i,loans,p->input!=NULL,p->physics.constructed,p->resources_started,p->camera_borrowers);
       for(unsigned j=0;j<10;j++){const struct ssx3_sound_speech_mapping *mapping=&sound->speech.timers[j];
        if(mapping->active&&mapping->entity==p->speech_entity)
         fprintf(stderr,"PLAYER_DYNAMIC_RETIRE mapping=%u voice=%d event=%x remaining=%d\n",j,mapping->voice,mapping->event,mapping->remaining);
       }
       for(unsigned j=0;j<64;j++){struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[j];
        if(p->speech_entity&&m->attachment_owner==&p->speech_entity->owner)
         fprintf(stderr,"PLAYER_DYNAMIC_RETIRE monitor=%u mode=%d handle=%d close=%u notification=%u subject=%d\n",
          j,m->mode,m->handle,m->close_on_end,m->notification_state,m->subject.kind);
       }
      }
      int unlock_error=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);
      return unlock_error?unlock_error:EBUSY;
     }
     if(!ssx3_native_file_pump_actor(sound->files,&native))return native?native:EIO;
     ssx3_process_callbacks_dispatch(sound->process->callbacks,0);
     error=atomic_load(&sound->process->callbacks->error);if(error)return error;
     struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
    }
    f->stage="dynamic input loan retirement";
    if(actions->player_borrowers)return EBUSY;
    if(f->restore_second_controller){
     if(!ssx3_game_services_character_controller(sound->process->services,1,f->final_second_controller_port,&native))return native?native:EIO;
     f->restore_second_controller=0;
     fprintf(stderr,"HUD47_INPUT_ASSIGNMENT_RETIRE_PASS both_Humans_and_action_loans_retired prior_player1_identity_restored=%d\n",f->final_second_controller_port);
    }
    if(!ssx3_game_services_character_controller(sound->process->services,0,f->final_controller_port,&native))return native?native:EIO;
    f->restore_controller=0;
    error=hud47_restore_mode(f,sound->process->services);if(error)return error;
    f->stage="dynamic manager initialization retirement";
    error=ssx3_player_manager_close_initialization(f->game.players,sound->files);if(error)return error;
    f->stage="dynamic Player World retirement";
    error=ssx3_native_gameplay_close_player_world(&f->game);if(error)return error;
    free(f->original_track);f->original_track=NULL;f->original_track_size=0;
    f->stage="dynamic object pool retirement";
    error=ssx3_native_gameplay_close_dynamic_objects(&f->game);if(error)return error;
    f->stage="dynamic Script marker group retirement";
    error=player_fixture_retire_markers(f);if(error)return error;
    f->stage="dynamic course trigger World loan retirement";
    {struct ssx3_player_course_trigger *trigger=&process->player.course_triggers;
     if((getenv("SSX3_NATIVE_TEST_AUDIO46_CUE104")||row44_scope)&&trigger->world==&f->world){size_t records=trigger->record_count;
      error=ssx3_player_course_trigger_unload(trigger);if(error)return error;
      fprintf(stderr,"AUDIO46_WORLD_TRIGGER_UNLOAD records=%zu real_6BF20_world_loan_retired\n",records);
     }
    }
    f->stage="dynamic World retirement";
    /* 1A28B0 may have submitted the real STRM file-close request. Only
     * resume only its concrete pending or just-completed stream operation. */
    {double deadline=active_draw_time()+30.0;
     for(;;){error=ssx3_gameplay_world_close(&f->world);if(error!=EAGAIN&&error!=EBUSY)break;
      struct ssx3_grid_world *world=&f->world.parent.grid.world;
      struct ssx3_native_strm *stream=world->stream;
      if(!stream||world->stream_request||world->shared||world->close_group<world->group_count||
         world->close_category<world->category_count){struct ssx3_gameplay_world *w=&f->world;
       fprintf(stderr,"AUDIO46_WORLD_CLOSE_RETAINED error=%d closing=%u cc370=%d borrowers=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u map=%u spatial=%zu,%zu grid=%d close=%zu/%zu,%zu/%zu shared=%d stream=%d request=%d cleanup=%d retiring=%d query=%zu property=%zu actor=%d trigger_world=%d trigger_records=%zu\n",
        error,w->closing,w->cc370_owner!=NULL,w->tail_effect_borrowers,w->effect_groups_borrowers,w->actor_registry_borrowers,w->player_borrowers,w->avalanche_borrowers,w->contact_cache_borrowers,w->view_borrowers,w->effect_setting_borrowers,w->course_trigger_borrowers,w->sky_borrowers,w->course_borrowers,w->maps.script_borrowers,w->spatial.query_owners,w->spatial.world_owners,world->world!=NULL,world->close_group,world->group_count,world->close_category,world->category_count,world->shared!=NULL,stream!=NULL,world->stream_request!=NULL,world->cleanup_uses!=NULL,world->retiring_object!=NULL,world->retiring_object?world->retiring_object->query_readers:0,world->retiring_object?world->retiring_object->property_readers:0,world->retiring_object&&world->retiring_object->actor!=NULL,process->player.course_triggers.world==w,process->player.course_triggers.record_count);
       return error; }
      int lock=pthread_mutex_lock(&stream->lock);if(lock)return lock;
      int stopping=stream->stopping,native=stream->native_error;
      int pending=stream->active||stream->launchers||stream->callbacks;
      int closed=stream->file==NULL;
      int unlock=pthread_mutex_unlock(&stream->lock);if(unlock)return unlock;
      if(native)return native;
      if(!stopping||(error==EBUSY?!pending:(!pending&&!closed)))return error;
      if(active_draw_time()>deadline)return ETIMEDOUT;
      error=active_draw_pump(f);if(error)return error;
     }
     if(error)return error;f->game.world=NULL;
    }
    f->stage="dynamic GameModule property cache retirement";
    if(!f->shared_fixture.f||!f->shared_fixture.property_owned){error=ssx3_native_gameplay_close_property_caches(&f->game);if(error)return error;}
    if(f->shared_fixture.f){error=shared_fixture_finish(&f->shared_fixture);if(error)return error;}
    if(f->world_provider){struct ssx3_native_file_request unmount={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={f->world_provider}};
     error=group_file_job(sound->files,&unmount);if(error||unmount.input.unmount.provider)return error?error:EBUSY;f->world_provider=NULL;}
    f->stage="dynamic manager and trigger retirement";
    error=ssx3_native_gameplay_close_players(&f->game);if(error)return error;
    error=ssx3_native_gameplay_close_course_triggers(&f->game);if(error)return error;
    if(f->opened_effect_buckets){error=ssx3_game_effect_buckets_close(&process->effect_buckets);if(error)return error;f->opened_effect_buckets=0;}
    error=ssx3_native_gameplay_close_replay(&f->game);if(error)return error;
    f->stage="dynamic real DebugFont and MenuSys texture retirement";
    error=ssx3_native_gameplay_close_debug_font(&f->game);if(error)return error;
    error=ssx3_native_gameplay_close_menu_texture(&f->game);if(error)return error;
    if(!focused_component_scope)fprintf(stderr,"CC990_MENU_PASS real_GameViewMan_DebugFont_MenuSys_controller_menu_xsh_source_name retirement_no_full_menu_frame_or_module_reentry\n");
    f->stage="dynamic real GameModule FX retirement";
    error=ssx3_gameplay_cc990_roster_retire_effects(&f->extracted_fx);if(error)return error;
    f->stage="dynamic GameModule Script channel retirement";
    error=ssx3_native_gameplay_close_script_channels(&f->game);if(error)return error;
    f->stage="dynamic GameModule retirement";
    error=ssx3_native_gameplay_owner_close(&f->game);if(error)return error;
    if(hud47_scope)f->hud47_completed=1;else if(audio46_scope)f->audio46_completed=1;else if(camera33_scope)f->camera33_completed=1;else if(camera32_scope)f->camera32_completed=1;else if(class37_scope)f->class37_completed=1;else if(manager28_scope)f->manager28_completed=1;else if(effects27_scope)f->effects27_completed=1;else if(spark26_scope)f->spark26_completed=1;else if(trail25_scope)f->trail25_completed=1;else if(fence36_scope)f->fence36_completed=1;else if(material35_scope)f->material35_completed=1;else f->dynamic_completed=1;
    return 0;
   }
   /* Actual constructions reuse the same parent owners, registry and Replay
   * input slots. No gameplay load-state, returned pointer or count is forged. */
   if(!audio46_lifetime_scope){
   f->stage="Human constructor";error=ssx3_player_human_create(&f->human,&f->inputs);if(error)return error;
   if(ssx3_player_update_speed_limit(&f->human->player)!=ENODATA)return EIO;
  if(!f->human->replay_input||f->human->player.physics.mode!=6||f->human->player.physics.submode!=14||
     f->human->player.physics.effects.construction_stage!=11||f->human->player.view_icon_class!=1)return EIO;
    if(ssx3_native_gameplay_close_players(&f->game)!=EBUSY||ssx3_native_gameplay_close_replay(&f->game)!=EBUSY||
       ssx3_native_gameplay_close_player_world(&f->game)!=EBUSY||
      ssx3_gameplay_world_close(&f->world)!=EBUSY||f->world.closing)return EIO;
   f->stage="Human load0 through7";error=player_fixture_load(f,banks,&f->reset);if(error)return error;
   if(f->human->player.load_error||f->human->player.reset.failure||f->human->player.physics.submode!=6)return EIO;
   f->stage="Human actual input binding and manager adoption";
   if(!actions||!actions->attached)return ENODATA;
   int32_t old_port;
   if(!ssx3_game_services_active_controller(sound->process->services,0,&old_port,&native))return native?native:EIO;
   if(!ssx3_game_services_character_controller(sound->process->services,0,0,&native))return native?native:EIO;
   error=ssx3_player_human_bind_input(f->human,actions);if(error)return error;
   struct ssx3_player_human *alias=f->human;
   if(!alias->player.input||!alias->player.input->controls||!alias->player.input->actions||
      ssx3_native_game_actions_close(actions))return EIO;
   int blocked=0;if(ssx3_native_process_input_source_controls_close(actions->input,&blocked)||blocked!=EBUSY)return EIO;
   error=ssx3_player_manager_adopt_human(f->game.players,&f->human);if(error)return error;
    if(f->human||f->game.players->human_count!=1||f->game.players->player_count!=1||
      f->game.players->players[0]!=&alias->player||f->game.players->humans[0]!=&alias->player||
       ssx3_player_human_close(&alias)!=EBUSY)return EIO;
     error=player_fixture_replay_input(f);if(error)return error;
     error=player_fixture_start_input(f,banks,actions);if(error)return error;
   error=player_fixture_open_views(f,actions,1);if(error)return error;
   error=player_fixture_camera_reset(f);if(error)return error;
   error=player_fixture_manual_frames(f,banks);if(error)return error;
   error=player_fixture_chase_frames(f,banks);if(error)return error;
   error=player_fixture_weighted_frames(f,banks);if(error)return error;
   error=player_fixture_chase_classes(f,banks);if(error)return error;
   error=player_fixture_reset_routes(f,alias);if(error)return error;
   /* The real 52EC0 producer initializes the kind-13 words consumed by
    * authored pulse7. The same produced career thresholds are used below. */
   const char *career_inputs=getenv("SSX3_NATIVE_TEST_BAM40_DIR");
   int qualify_speech7=score_scope&&career_inputs&&*career_inputs;
   if(qualify_speech7){
    f->stage="career threshold initialization before authored Script";int award_present=0;
    error=ssx3_game_services_kind_access(sound->process->services,13,&award_present);if(error)return error;
    if(!award_present)return ENODATA;
    error=ssx3_rider_award_career_initialize(process,sound->process->services);if(error)return error;
   }
   f->stage="authored Script enter/update/leave and reentry";
   error=player_fixture_authored_scope(f,alias,priority,banks,qualify_speech7);if(error)return error;
   f->stage="manager-owned Human active-Script retirement";
   if(ssx3_player_manager_retire_human(f->game.players,0)!=EBUSY||!f->script_task->scopes[2].values.observer)return EIO;
   error=ssx3_native_gameplay_close_view_effects(&f->game);if(error)return error;
   error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
   error=ssx3_native_gameplay_close_effect_settings(&f->game);if(error)return error;
   error=ssx3_player_manager_retire_human(f->game.players,0);if(error)return error;
   error=player_fixture_script_retire(f);if(error)return error;
   if(f->game.players->owned_humans[0]||f->game.players->humans[0]||f->game.players->players[0]||
      f->game.players->human_count||f->game.players->player_count||actions->player_borrowers)return EIO;
   if(!ssx3_game_services_character_controller(sound->process->services,0,old_port,&native))return native?native:EIO;
    puts("PLAYER_ADOPTION_PASS live_controller_action_map control_owner_retirement_refusal loaded_Human_transfer real_manager_views alias_close_refusal resumable_retirement no_full_139C0_or_Replay_timeline");
   puts("PLAYER_SCRIPT_PASS actual_00000000_ISB_AFL task_observer_target_Human0 enter_animation_event_five_updates leave_reset reentry active_scope_destructor_leave retained_program_animation_retirement_refusal_cleanup");
   puts("PLAYER_GAME_VIEW_PASS real_GameViewMan_outer_identity three_controller_lists Manual_Editor_borrowed_nodes default3_owned_node two_kind1_Script_objects input_loans_without_rebinding unsupported_factory_partial_cleanup Player_reset_camera_then_TransitionMan1 other_view_mode2_preserved retirement_reuse constructor_reset_retirement_scope no_active_Script_camera_execution");
   if(f->game.player_borrowers||f->world.player_borrowers||f->game.replay->player_borrowers)return EIO;
   f->stage="Human load/reset failure and retirement";
   error=ssx3_player_human_create(&f->human,&f->inputs);if(error)return error;
   struct ssx3_player_reset_services missing=f->reset;missing.track=NULL;
   error=player_fixture_load(f,banks,&missing);
   if(error!=ENODATA||f->human->player.load_state!=7||f->human->player.load_error!=ENODATA||
      f->human->player.reset.failure!=ENODATA)return EIO;
   struct ssx3_game_random random_before=process->gameplay_random;
   struct ssx3_player_reset_state failed_reset=f->human->player.reset;
   int failed_ready=1;error=ssx3_player_human_load(f->human,sound->files,&f->reset,&failed_ready);
   if(error!=ENODATA||failed_ready||memcmp(&random_before,&process->gameplay_random,sizeof random_before)||
      memcmp(&failed_reset,&f->human->player.reset,sizeof failed_reset))return EIO;
   error=ssx3_player_human_close(&f->human);if(error||f->human)return error?error:EIO;
   }
  f->stage="Human reuse";error=ssx3_player_human_create(&f->human,&f->inputs);if(error)return error;
  struct ssx3_game_view_target target={0};error=ssx3_game_view_target_bind(&target,&f->human->player);if(error)return error;
  if(ssx3_player_human_close(&f->human)!=EBUSY||!f->human->player.physics.constructed)return EIO;
  error=ssx3_game_view_target_close(&target);if(error)return error;
  /* Explicit selection input to the actual load0..6 service, not readiness. */
  f->human->player.selection_index=0;
  f->stage="Human scene and authored Rider";
   error=ssx3_test_player_scene_owner(&f->human->player,sound->process->services,sound->files,banks,mode,priority);
   if(error)return error;
   f->human->player.local_human_index=0;
   error=ssx3_player_prepare_focus(&f->human->player,f->game.players->focus);if(error)return error;
   error=ssx3_player_prepare_metrics(&f->human->player);if(error)return error;
   f->stage="state6 adoption and actual264E0 reset";
   int ready=0;error=ssx3_player_human_load(f->human,sound->files,&f->reset,&ready);if(error)return error;
   struct ssx3_player *p=&f->human->player;
   if(!ready||p->load_state!=7||p->reset.failure||p->physics.mode!=3||p->physics.submode!=6||
      !p->track.course_path||!p->track.other_path||!p->motion.rider||!p->motion.rider->configured||
      p->contact_elapsed_4d0!=-1.0f||p->contact_start_tick_4d4!=ssx3_player_manager_tick(f->game.players)||
      p->physics.effects.board_wake.tracks!=5)return EIO;
   if(!ssx3_menu_particles_resolve_bones(p->attached_effects.collection))return EIO;
   if(audio46_lifetime_scope)puts("AUDIO46_FIRST_HUMAN_LOAD actual_scene_reset_Physics_Rider_owners");
   else puts("PLAYER_LOAD_RESET_PASS real_BAM_AIPaths Human_load0_through7 state6_scene_adoption Rider_pose_collision state7_264E0_normal_route Physics6 effects_Focus_course_dirty missing_track_failure_latched_no_replay cleanup_reuse no_gameplay_readiness");
   f->stage="reused loaded-Human adoption and actual camera-owner reconstruction";
   if(!ssx3_game_services_active_controller(sound->process->services,0,&f->final_controller_port,&native))return native?native:EIO;
   if(!ssx3_game_services_character_controller(sound->process->services,0,0,&native))return native?native:EIO;
   f->restore_controller=1;
   error=ssx3_player_human_bind_input(f->human,actions);if(error)return error;
   struct ssx3_player_human *speech_human=f->human;
   error=ssx3_player_manager_adopt_human(f->game.players,&f->human);if(error)return error;
    error=player_fixture_open_views(f,actions,0);if(error)return error;
    if(audio46_lifetime_scope){
     f->stage="audio46 first Sound real WORLD/MAIN bank";int loaded=0;
     error=ssx3_native_sound_context_world_main(sound,&loaded);if(error)return error;
     if(!loaded)return ENODATA;
    }
    if(audio46_lifetime_scope&&getenv("SSX3_NATIVE_TEST_AUDIO46_GATES")){
     f->stage="audio46 constructed hardware PCM16";error=ssx3_test_audio46_pcm16(sound);if(error)return error;
    }
    f->stage="authored Rider Sound with genuine loaded-Human and GameView owners";
    error=ssx3_test_player_sound_ready(&speech_human->player,&f->animation,&f->reset);if(error)return error;
    if(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&!score_scope){
     f->stage="audio46 first Sound actual cue";
     error=audio46_first_lifetime_cue(sound,&speech_human->player);if(error)return error;
    }
    if(!score_scope&&!audio46_lifetime_scope){
     error=player_fixture_jump_sound(f,&speech_human->player);if(error)return error;
     error=player_fixture_jump_scoring(f,&speech_human->player);if(error)return error;
     error=player_fixture_ground_handoffs(f,&speech_human->player);if(error)return error;
    }
    const char *route_inputs=getenv("SSX3_NATIVE_TEST_BAM40_DIR");
    if(route_inputs&&*route_inputs&&!score_scope&&!audio46_lifetime_scope){
     f->stage="baseline BAM40 Player route";
     error=player_bam40_probe(&f->world,&f->world.parent.grid.descriptor,&speech_human->player,&f->reset,route_inputs,0);if(error)return error;
    }
    if(route_inputs&&*route_inputs&&score_scope){
     /* The CD06F HUD context and CB080 request are real component operations;
      * no Source state word, animation event or manager tick is assigned. */
     f->stage="actual gameplay HUD activation";struct ssx3_game_configuration *hud_config=NULL;
     if(!ssx3_game_services_configuration(sound->process->services,&hud_config,&native))return native?native:EIO;
     error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,hud_config);if(error)return error;
     /* Consume the thresholds produced by the actual 52EC0 operation
      * before authored Script; its enclosing game-state callers stay open. */
     struct ssx3_character_process *award_characters=NULL;
     if(!ssx3_game_services_characters(sound->process->services,&award_characters,&native))return native?native:EIO;
     int32_t award_profile=-1,award_selection=speech_human->player.selection_index;
     if(award_selection<0||award_selection>=19||!ssx3_character_selected_category(award_characters,(unsigned)award_selection,&award_profile))return ENODATA;
     uint32_t award_mapped=award_characters->active_selections[award_selection];if(award_mapped>=6)return ERANGE;
     int32_t award_character=award_characters->selections[award_mapped].character;
     uint32_t before_progress=0;error=ssx3_rider_award_progress_get(award_characters,award_profile,award_character,&before_progress);if(error)return error;
     uint32_t threshold=process->rider_award_next_threshold;
     if(award_profile!=0||threshold<=before_progress||threshold-before_progress>INT32_MAX)return ENODATA;
     f->stage="actual gameplay state 4 request";error=ssx3_gameplay_state_request_four(&f->game,0);if(error)return error;
     /* The amount is the explicit 33E40 component input; its boundary is
      * computed by the real 52EC0/profile producer above. */
     f->stage="career threshold award";
     error=ssx3_player_award_special(&speech_human->player,0,(int32_t)(threshold-before_progress));if(error)return error;
     uint32_t after_progress=0;error=ssx3_rider_award_progress_get(award_characters,award_profile,award_character,&after_progress);if(error)return error;
     if(after_progress!=threshold||process->rider_award_next_threshold==threshold)return EIO;
     fprintf(stderr,"PLAYER_CAREER_THRESHOLD before=%u reached=%u next=%u\n",before_progress,threshold,process->rider_award_next_threshold);
     f->stage="actual BAM40 Player ground probe and World loan retirement";
     error=player_bam40_probe(&f->world,&f->world.parent.grid.descriptor,&speech_human->player,&f->reset,route_inputs,1);if(error)return error;
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     if(f->game.ui||process->hud.course.instances||f->game.state_service.initialized)return EIO;
     f->stage="actual gameplay HUD reuse";
     error=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,&f->game,hud_config);if(error)return error;
     error=ssx3_gameplay_state_request_four(&f->game,0);if(error)return error;
     error=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(error)return error;
     if(f->game.ui||process->hud.course.instances||f->game.state_service.initialized)return EIO;
     fprintf(stderr,"PLAYER_SCORE_HUD_REUSE close_reopen_state4_close=1\n");
    }
    if(score_scope){
     /* The surrounding real input session is about to retire. Join the
      * actual view/controller borrowers and begin the Human destructor while
      * that session remains alive; any Sound-held loan remains owned. */
     f->stage="scoring input and view retirement";
     error=ssx3_native_gameplay_close_view_effects(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
     error=ssx3_native_gameplay_close_effect_settings(&f->game);if(error)return error;
     error=player_fixture_close_human(f);if(error&&error!=EBUSY)return error;
     if(actions->player_borrowers)return EBUSY;
     if(!ssx3_game_services_character_controller(sound->process->services,0,f->final_controller_port,&native))return native?native:EIO;
     f->restore_controller=0;f->score_completed=1;return 0;
    }
   if(!audio46_lifetime_scope){
    error=player_fixture_loops(f,&speech_human->player);if(error)return error;
    error=player_fixture_grunts(f,&speech_human->player,banks);if(error)return error;
    error=player_fixture_reactions_sound(f,&speech_human->player);if(error)return error;
  /* A real incomplete scope enter (missing owning task) must unwind through
   * the actual Player module on close. This is a failure fixture, not an
   * authored command accepted or a fabricated Script completion. */
  error=player_fixture_lean_warning(f,&speech_human->player);if(error)return error;
  error=player_fixture_mode_results(f,&speech_human->player);if(error)return error;
  error=player_fixture_two_humans(f,actions,banks,0);if(error)return error;
  f->stage="partial scope attachment";
  struct ssx3_player_script_lifecycle_inputs lifecycle={0};struct ssx3_player_script_motion_inputs motion={0};
   error=ssx3_player_human_bind_script(speech_human,&lifecycle,&motion);if(error)return error;
  if(!ssx3_native_script_arena_open(&f->arena,&native))return native?native:EIO;
  if(!ssx3_native_script_scope_open_program(&f->scope,&f->arena,&f->command,0,&native))return native?native:EIO;
  struct ssx3_native_script_handler *handler=ssx3_player_human_script_handler(speech_human);
   if(!handler||handler->registry_slot>=30||f->script_owner->observers.entries[handler->registry_slot].handler!=handler||
      ssx3_native_script_observer_attach(&f->script_owner->observers,handler,&f->scope,0,&native)||native!=EINVAL||
      f->scope.observer!=handler||handler->scope!=&f->scope)return EIO;
   /* The outer Sound test outlives this real input session. Its own context
    * borrow is distinct from Human's forward loan and Sound's position loan. */
   }
   error=ssx3_native_sound_context_acquire_player(sound);if(error)return error;f->sound_loan=1;
   if(!audio46_lifetime_scope){
    f->stage="voice and mapping";error=player_speech_loan(sound,speech_human,speech_human->player.speech_entity);if(error)return error;
   }
   const char *gate_carrier=getenv("SSX3_NATIVE_TEST_AUDIO46_GATE_CARRIER");
   if(getenv("SSX3_NATIVE_TEST_AUDIO46_GATES")&&getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&!score_scope&&gate_carrier&&!strcmp(gate_carrier,"music")){
    f->stage="audio46 music post-voice failure";error=audio46_music_postvoice_failure(f,&speech_human->player);if(error)return error;
   }
   f->stage="last camera/input use before the surrounding input session retires";
   error=ssx3_native_gameplay_close_view_effects(&f->game);if(error)return error;
   error=ssx3_native_gameplay_close_views(&f->game);if(error)return error;
   error=ssx3_native_gameplay_close_effect_settings(&f->game);if(error)return error;
   if(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&!score_scope){
    if(getenv("SSX3_NATIVE_TEST_AUDIO46_NATIVE_FAILURE")){
     f->stage="audio46 real callback shared-context refusal";
     const char *carrier=getenv("SSX3_NATIVE_TEST_AUDIO46_GATE_CARRIER");
     if(getenv("SSX3_NATIVE_TEST_AUDIO46_GATES")&&carrier&&!strcmp(carrier,"delayed"))error=audio46_delayed_postvoice_failure(sound,&speech_human->player);
     else if(getenv("SSX3_NATIVE_TEST_AUDIO46_GATES")&&carrier&&!strcmp(carrier,"music"))error=0;
     else error=audio46_real_callback_failure(sound,&speech_human->player);if(error)return error;
    }else{
     f->stage="audio46 real queued cue before Human retirement";
     error=audio46_queue_for_stop(sound,&speech_human->player);if(error)return error;
    }
   }
   error=player_fixture_close_human(f);
   if(audio46_lifetime_scope){
    if(error&&error!=EBUSY)return error;
    struct ssx3_player_human *held=player_fixture_human(f);
    if((!error&&held)||(error==EBUSY&&(!held||held!=speech_human||held->player.input||
       held->player.physics.constructed||held->player.resources_started))||actions->player_borrowers)return EIO;
   }else if(error!=EBUSY||player_fixture_human(f)!=speech_human||speech_human->player.input||
      speech_human->player.physics.constructed||speech_human->player.resources_started||
      f->scope.observer||actions->player_borrowers)return EIO;
   if(!ssx3_game_services_character_controller(sound->process->services,0,f->final_controller_port,&native))return native?native:EIO;
   f->restore_controller=0;
   f->checked=1;return 0;
}
int ssx3_test_player_speech_loan(struct ssx3_native_sound_context *sound,
   struct ssx3_command_banks *banks,const struct ssx3_game_mode_selection *mode,const int *priority,
   struct ssx3_game_services_data *data,struct ssx3_native_game_action_owner *actions,int score_scope)
{
 /* Material drawing has its own real dynamic lifetime below. The independent
  * baseline/scoring Player suites retain their ordinary coverage and coupled
  * teardown; they are not prerequisites or acceptance for this selector. */
 const char *pulse23=getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23");
 if(((pulse23&&!strcmp(pulse23,"1"))||getenv("SSX3_NATIVE_TEST_HUD47_INPUT")||ssx3_native_fixture_case())&&score_scope!=2)return 0;
 if(((getenv("SSX3_NATIVE_TEST_LOADER30")||(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")||getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")))||getenv("SSX3_NATIVE_TEST_AUDIO46")||getenv("SSX3_NATIVE_TEST_CAMERA33")||getenv("SSX3_NATIVE_TEST_CAMERA32")||getenv("SSX3_NATIVE_TEST_CLASS37")||getenv("SSX3_NATIVE_TEST_MATERIAL35")||getenv("SSX3_NATIVE_TEST_FENCE36")||getenv("SSX3_NATIVE_TEST_TRAIL25")||getenv("SSX3_NATIVE_TEST_SPARK26")||getenv("SSX3_NATIVE_TEST_EFFECTS27")||getenv("SSX3_NATIVE_TEST_MANAGER28"))&&score_scope!=2){
  if(!(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&score_scope==0)){
   fprintf(stderr,"FOCUSED_COMPONENT_SKIP independent_baseline_or_score_Player_suite\n");return 0;}
 }
   int e=player_lifecycle_speech(sound,banks,mode,priority,data,actions,score_scope);
 if(e)fprintf(stderr,"Human fixture stage=%s error=%d\n",player_speech_owner?player_speech_owner->stage:"allocation",e);
 return e;
}
/* Proposed caller supplies the already-published game process and these real
 * Source service owners; this function never manufactures a sound process. */
int ssx3_test_group_audio(struct ssx3_native_file_channel *files,
 struct ssx3_native_game_scheduler *scheduler,struct ssx3_game_services_owner *services,
 struct ssx3_game_random *random,const int *priority,const ssx3_native_output_settings *settings,
 int (*check_ui)(struct ssx3_native_sound_context *,void *),void *ui_context)
{
 if(!files||!scheduler||!services||!random||!priority||!settings)return EINVAL;
 struct ssx3_process_callbacks *callbacks=ssx3_native_game_scheduler_callbacks(scheduler);
 if(!callbacks||!ssx3_process_callbacks_is_actor(callbacks))return EPERM;
 struct ssx3_native_game_process_context *game=ssx3_native_game_process_current();
 if(!game||game->gameplay)return EINVAL;
 struct ssx3_process_exit_callbacks exits={0};struct ssx3_native_sound_process process={0};
 struct ssx3_native_file_provider *provider=NULL,*speech_provider=NULL;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/audio/audio.big",.prefix="data/audio/audio.big"}};
 struct ssx3_sound_context_attachment a={.values={0,0,0,1}},b={.values={1,0,0,1}};
 a.vector=a.values;b.vector=b.values;
 int error=0,consumed=0,loaded=0,handle_a=-1,handle_b=-1,pushed=0;int32_t nonspatial=-1;const char *stage="mount";
 error=group_file_job(files,&q);if(q.result.status==SSX3_NATIVE_FILE_OK)provider=q.result.provider;
 if(error||!provider){if(!error)error=EIO;goto done;}
 /*175670 startup owns this actual provider before Sound reads CHAR headers.
  * Without it, the optional missing-header branch genuinely creates no banks. */
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/audio/speech.big",.prefix="data/audio/speech.big"}};
 error=group_file_job(files,&q);if(q.result.status==SSX3_NATIVE_FILE_OK)speech_provider=q.result.provider;
 if(error||!speech_provider){if(!error)error=EIO;goto done;}
 stage="construct";error=ssx3_native_sound_process_construct(&process,callbacks,&exits,files,services,random,priority,settings,0);
 if(error)goto done;
 struct ssx3_native_sound_context *sound=process.published;
 if(!sound){error=EIO;goto done;}
 stage="WORLD CROWD bank";error=ssx3_native_sound_context_world_crowd(sound,&loaded);
 if(error||!loaded){if(!error)error=ENODATA;goto done;}
 stage="real Crowd loop boundary and rate";
 struct ssx3_audio_channel_actor *bank_actor=process.device.tick.actor;
 error=ssx3_native_audio_actor_lock(bank_actor);if(error)goto done;
 int32_t crowd_slot=sound->inherited.effects.states[5].bank_slot;
 if(crowd_slot<0||(size_t)crowd_slot>=process.device.banks.capacity||!process.device.banks.slots[crowd_slot].bank)error=ENODATA;
 else error=ssx3_test_crowd_bank_loop(process.device.banks.slots[crowd_slot].bank);
 {int e=ssx3_native_audio_actor_unlock(bank_actor);if(!error)error=e;}
 if(error)goto done;
 stage="groups and real crowd cues";
 error=ssx3_sound_event_owner_open_groups(&sound->events,sound,files,*priority,1,5,"CIRCUIT");if(error)goto done;
 struct ssx3_sound_context *context=&sound->inherited.context;
 error=ssx3_sound_context_push(context);if(error)goto done;pushed=1;
 stage="members and cluster";
 error=ssx3_world_audio_group_add(sound->events.event_groups,0,&a,100,0,&handle_a);if(error||handle_a<0){if(!error)error=ENODATA;goto done;}
 error=ssx3_world_audio_group_add(sound->events.event_groups,0,&b,96,0,&handle_b);if(error||handle_b<0){if(!error)error=ENODATA;goto done;}
 struct ssx3_world_audio_group *group=&sound->events.event_groups->groups[0];
 if(group->count!=2||group->cluster_count!=1||group->clusters[0].count!=2||!group->clusters[0].monitor||group->clusters[0].monitor->previous_distance!=1.0f||group->clusters[0].monitor->volume!=100){error=EIO;goto done;}
 /* The real aggregate updates the raw monitor volume but does not perform
  * the unadmitted gameplay listener update. */
 error=ssx3_world_audio_group_update(sound->events.event_groups,0);if(error)goto done;
 if(group->volume!=124||group->clusters[0].monitor->volume!=124){error=EIO;goto done;}
 stage="standalone effect spatial range retirement/restart";
 error=group_check_effect_range(sound,group->clusters[0].monitor->bank_slot,group->clusters[0].event);
 if(error)goto done;
 stage="real MIDI cue";error=ssx3_sound_event_owner_group_play(&sound->events,0,0,0);if(error)goto done;
 if(group->midi_handle<0||!group->midi_monitor||group->midi_monitor->previous_distance!=1.0f||group->midi_monitor->volume!=124){error=ENODATA;goto done;}
 struct ssx3_audio_channel_actor *audio_actor=sound->events.midi_tick.ticks->actor;
 error=ssx3_native_audio_actor_lock(audio_actor);if(error)goto done;
 unsigned positional_index=(unsigned)group->midi_handle&15u;
 struct ssx3_sound_midi_player *positional=&sound->events.midi_tick.players[positional_index];
 int positional_ok=positional->handle==group->midi_handle&&positional->volume_q16==0;
 {int e=ssx3_native_audio_actor_unlock(audio_actor);if(e)error=e;}
 if(error)goto done;if(!positional_ok){error=EIO;goto done;}
 /* Exercise FEAB0 with explicit scalar distances on the real producer's
  * retained cue. The normal group producer requests external volume, so this
  * is a component check and does not claim that its ordinary frame uses it. */
 stage="MIDI spatial range retirement/restart";
 struct ssx3_sound_bank_monitor *range_monitor=group->midi_monitor;
 int32_t old_midi=range_monitor->handle;float range_limit=1.0f;
 range_monitor->external_volume=0;range_monitor->close_on_end=0;
 memcpy(&range_monitor->vanish,&range_limit,sizeof range_limit);
 int in_range=0;
 error=ssx3_sound_monitor_update_range(&sound->inherited,range_monitor,2.0f,&in_range);
 if(error||in_range||range_monitor->enabled||!range_monitor->notification_state){if(!error)error=EIO;goto done;}
 error=group_wait_midi_retired(sound,old_midi);if(error)goto done;
 if(!range_monitor->midi_recipe.source){error=ENODATA;goto done;}
 error=ssx3_sound_monitor_update_range(&sound->inherited,range_monitor,0.0f,&in_range);
 if(error||!in_range||range_monitor->handle<0||range_monitor->handle==old_midi||!range_monitor->enabled){if(!error)error=EIO;goto done;}
 int32_t replacement=range_monitor->handle;
 error=ssx3_native_audio_actor_lock(audio_actor);if(error)goto done;
 struct ssx3_sound_midi_player *restarted=&sound->events.midi_tick.players[(unsigned)replacement&15u];
 int real_restart=restarted->handle==replacement&&restarted->state==3&&restarted->cue==range_monitor->midi_recipe.cue;
 error=ssx3_native_audio_actor_unlock(audio_actor);if(error)goto done;
 if(!real_restart){error=EIO;goto done;}
 struct ssx3_sound_monitor_outcome range_outcome={0};
 error=ssx3_sound_monitor_reset(&sound->inherited,range_monitor,&range_outcome);
 if(error||!range_outcome.backend_completed||range_monitor->midi_recipe.source){if(!error)error=EIO;goto done;}
 error=group_wait_midi_retired(sound,replacement);if(error)goto done;
 error=ssx3_sound_event_owner_group_play(&sound->events,0,0,0);if(error)goto done;
 if(!group->midi_monitor||group->midi_monitor!=range_monitor||group->midi_handle<0){error=EIO;goto done;}
 fprintf(stderr,"GROUP_MIDI_SPATIAL_RANGE_PASS scalar_distance real_cue stop_tick_retire_restart_monitor_reset_reuse\n");
 /* The attached 1024E0 lower request is genuinely muted until FEB00.
  * Exercise the same real cue/bank independently with a nonspatial request,
  * leaving the positional player and its monitor untouched. */
 stage="nonspatial real MIDI";
 struct ssx3_world_crowd_profile *profile=&sound->events.crowd.profiles[0];
 if(!profile->cue_count[0]){error=ENODATA;goto done;}
 struct ssx3_audio_event_request request=context->current[context->depth];
 request.layer.volume=100;
 struct ssx3_script_sound_effect *crowd=&sound->inherited.effects.states[5];
 if(crowd->state!=1){error=ENODATA;goto done;}
 error=ssx3_sound_midi_start(&sound->events.midi_tick,&sound->events.crowd,&profile->cues[0][0],
  (int16_t)crowd->bank_slot,-1,&request,&nonspatial);
 if(error||nonspatial<0){if(!error)error=ENODATA;goto done;}
 stage="nonspatial MIDI output PCM";int nonzero=0,note_seen=0;
 for(unsigned i=0;i<5000&&!(nonzero&&note_seen);i++){
  int e=0;if(!ssx3_native_file_pump_actor(files,&e)){error=e?e:EIO;goto done;}
  error=atomic_load(&process.device.tick.error);if(!error)error=atomic_load(&callbacks->error);if(error)goto done;
  error=ssx3_native_audio_actor_lock(audio_actor);if(error)goto done;
  for(unsigned n=0;n<24;n++){
   struct ssx3_sound_midi_channel *channel=&sound->events.midi_tick.channels[n];
   if(channel->player==(int8_t)((unsigned)nonspatial&15u)&&channel->handle>=0&&channel->pressed)note_seen=1;
  }
  error=ssx3_native_audio_actor_unlock(audio_actor);if(error)goto done;
  error=group_ring_nonzero(&process.device,&nonzero);if(error)goto done;
  if(!(nonzero&&note_seen)){struct timespec d={0,1000000};if(nanosleep(&d,NULL)){error=errno;goto done;}}
 }
 if(!nonzero||!note_seen){error=ETIMEDOUT;goto done;}
 error=group_stop_nonspatial(sound,&nonspatial);if(error)goto done;
 stage="last member";error=ssx3_world_audio_group_remove(sound->events.event_groups,handle_a,0.0f);if(error)goto done;handle_a=-1;
 if(group->count!=1||group->clusters[0].count!=1){error=EIO;goto done;}
 error=ssx3_world_audio_group_remove(sound->events.event_groups,handle_b,0.0f);if(error)goto done;handle_b=-1;
 if(group->count||group->cluster_count){error=EIO;goto done;}
 stage="callback retirement and reuse";
 for(unsigned i=0;i<5000;i++){
  int e=ssx3_sound_event_owner_close_groups(&sound->events,&consumed);
  if(consumed){if(e)error=e;break;}if(e!=EBUSY&&e!=EAGAIN){error=e?e:EIO;break;}
  int p=0;if(!ssx3_native_file_pump_actor(files,&p)){error=p?p:EIO;break;}
  struct timespec d={0,1000000};if(nanosleep(&d,NULL)){error=errno;break;}
 }
 if(!consumed&&!error)error=ETIMEDOUT;if(error)goto done;
 error=ssx3_sound_event_owner_open_groups(&sound->events,sound,files,*priority,1,5,"CIRCUIT");if(error)goto done;
 handle_a=-1;error=ssx3_world_audio_group_add(sound->events.event_groups,0,&a,100,0,&handle_a);
 if(error||handle_a<0){if(!error)error=ENODATA;goto done;}
 error=ssx3_world_audio_group_remove(sound->events.event_groups,handle_a,0.0f);if(error)goto done;handle_a=-1;
 consumed=0;error=ssx3_sound_event_owner_close_groups(&sound->events,&consumed);if(error||!consumed){if(!error)error=EBUSY;goto done;}
 if(check_ui){stage="real frontend UI/movie callers";error=check_ui(sound,ui_context);if(error)goto done;
  if(!(getenv("SSX3_NATIVE_TEST_LOADER30")||(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")||getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")))&&!ssx3_native_fixture_case()&&!getenv("SSX3_NATIVE_TEST_AUDIO46")&&!getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23")&&!getenv("SSX3_NATIVE_TEST_HUD47_INPUT")&&!getenv("SSX3_NATIVE_TEST_CAMERA33")&&!getenv("SSX3_NATIVE_TEST_CAMERA32")&&!getenv("SSX3_NATIVE_TEST_CLASS37")&&!getenv("SSX3_NATIVE_TEST_MATERIAL35")&&!getenv("SSX3_NATIVE_TEST_FENCE36")&&!getenv("SSX3_NATIVE_TEST_TRAIL25")&&!getenv("SSX3_NATIVE_TEST_SPARK26")&&!getenv("SSX3_NATIVE_TEST_EFFECTS27")&&!getenv("SSX3_NATIVE_TEST_MANAGER28")&&
     (!player_speech_owner||(!player_speech_owner->checked&&!player_speech_owner->score_completed))){error=ENODATA;goto done;}}
done:
 if(error)fprintf(stderr,"group audio fixture %s: %d\n",stage,error);
 if(process.published&&process.published->events.event_groups){int consumed=0;
  int e=ssx3_world_audio_group_quiesce(process.published->events.event_groups,&consumed);
  if(!error)error=e;
  if(!consumed){fprintf(stderr,"group audio fixture retained nested launch: %d\n",e);_Exit(1);}
 }
 if(process.published&&nonspatial>=0){int e=group_stop_nonspatial(process.published,&nonspatial);if(!error)error=e;}
 if(process.published&&nonspatial>=0){fprintf(stderr,"group audio fixture retained MIDI owner\n");_Exit(1);}
 if(process.published&&pushed){int e=ssx3_sound_context_pop(&process.published->inherited.context);if(!error)error=e;}
 if(player_speech_owner&&player_speech_owner->loader.prefix.game){
  struct player_speech_fixture *f=player_speech_owner;
  int e=player_cc370_close(f);if(f->loader.prefix.game){fprintf(stderr,"CC990 prefix retained real parents: %d\n",e);_Exit(1);}
  if(!error)error=e;
  e=ssx3_native_gameplay_close_occlusion(&f->game);if(e){fprintf(stderr,"CC370 retained occlusion: %d\n",e);_Exit(1);}
 }
  if(getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")&&player_speech_owner&&player_speech_owner->game.constructed){
   int cleanup=0;double deadline=active_draw_time()+30.0;
   do{
    cleanup=hud47_rival_failure_retire(player_speech_owner,&error);
    if(cleanup!=EBUSY&&cleanup!=EAGAIN)break;
    if(!player_speech_owner->sound){cleanup=ENODATA;break;}
    int pump=active_draw_pump(player_speech_owner);if(pump){cleanup=pump;break;}
    if(active_draw_time()>deadline){cleanup=ETIMEDOUT;break;}
   }while(1);
   if(cleanup){if(!error)error=cleanup;fprintf(stderr,"HUD47_RIVAL_RETAINED first_error=%d cleanup=%d state2_abort_error=%d Computer_and_parents_retained\n",error,cleanup,player_speech_owner->game.state_two.abort_error);_Exit(1);}
  }
  if(process.published){int e=ssx3_native_sound_context_stop_source(process.published);if(!error)error=e;
   if(!error&&getenv("SSX3_NATIVE_TEST_AUDIO46_NATIVE_FAILURE")&&audio46_retirement_observed&&!audio46_first_lifetime_closed){
    struct ssx3_sound_clock *clock=&process.published->inherited.clock;
    e=ssx3_native_audio_actor_lock(clock->actor);if(!e){
     if(!process.published->source_stopped||!clock->source_stopped||clock->dispatch_depth||clock->resume_pending||clock->resume_faulted||
        atomic_load(&process.device.tick.error)!=EINVAL)e=EIO;
     for(unsigned i=0;!e&&i<48;i++)if(clock->entries[i].target||clock->entries[i].payload_owner)e=EIO;
     int unlock=ssx3_native_audio_actor_unlock(clock->actor);if(!e)e=unlock;
    }
    if(!error)error=e;
    if(!error)fprintf(stderr,"AUDIO46_CALLBACK_ERROR_SOURCE_RETIRE clock_loans=0 resume=0 tick_error=EINVAL\n");
   }}
   if(player_speech_owner&&player_speech_owner->sound_loan&&!player_fixture_human(player_speech_owner)){
    struct ssx3_native_sound_context *held=player_speech_owner->sound;
    int e=ssx3_native_sound_process_close(&process);
    if(e!=EBUSY||process.published!=held){fputs("Audio46 fixture lost borrowed Sound context\n",stderr);_Exit(1);}
    e=ssx3_native_sound_context_release_player(held);if(e)abort();player_speech_owner->sound_loan=0;
   }
   if(player_speech_owner&&player_fixture_human(player_speech_owner)){
    /*Source no longer reads the layout. Retire the real camera target before
     * Human's destructor; Sound's retained position loans are separate. */
     int camera_error=0;
     if(player_speech_owner->transition_context){int native=0;
      if(!ssx3_native_script_stop_loaded(&player_speech_owner->scripts,player_speech_owner->transition_context,&native))camera_error=native?native:EIO;
      else player_speech_owner->transition_context=NULL;
     }
     if(!camera_error&&player_speech_owner->script_course_changed){int native=0;
      if(!ssx3_game_services_mode_course(player_speech_owner->sound->process->services,player_speech_owner->saved_script_course,&native))camera_error=native?native:EIO;
      else player_speech_owner->script_course_changed=0;
     }
     if(!camera_error)camera_error=ssx3_native_gameplay_close_view_effects(&player_speech_owner->game);
     if(!camera_error)camera_error=ssx3_native_gameplay_close_views(&player_speech_owner->game);
     if(!camera_error)camera_error=ssx3_native_gameplay_close_effect_settings(&player_speech_owner->game);
    if(camera_error){fprintf(stderr,"Player camera close: %d\n",camera_error);_Exit(1);}
   if(player_speech_owner->checked&&!player_speech_owner->sound_loan){
    fputs("Player fixture lost its explicit Sound loan\n",stderr);_Exit(1);
   }
   if(player_speech_owner->sound_loan){
   /* This real fixture caller still owns its forward Sound borrow. Once
    * Source is stopped, that loan alone must prevent context destruction.
    * Drop it at our last Sound call, before waiting on the reverse position
    * loans released by actual Sound retirement. No loan count is forged. */
    struct ssx3_native_sound_context *held=player_speech_owner->sound;
    int e=ssx3_native_sound_process_close(&process);
    if(e!=EBUSY||process.published!=held){fputs("Player fixture lost borrowed Sound context\n",stderr);_Exit(1);}
    /* Source really stopped; another constructor must retain/unwind the
     * partial parents when its Sound loan is now genuinely refused. */
    struct ssx3_player_human *partial=NULL;
    e=ssx3_player_human_create(&partial,&player_speech_owner->inputs);
    if(e!=EBUSY||!partial){fprintf(stderr,"Player stopped-Sound admission: %d\n",e);_Exit(1);}
    e=ssx3_player_human_close(&partial);
    if(e!=EBUSY||partial){fprintf(stderr,"Player failed-constructor unwind: %d\n",e);_Exit(1);}
     struct ssx3_player_human *human=player_fixture_human(player_speech_owner);
     e=player_fixture_close_human(player_speech_owner);
     if(player_speech_owner->checked&&(e!=EBUSY||player_fixture_human(player_speech_owner)!=human||human->player.resources_started||human->player.physics.constructed||
       player_speech_owner->scope.observer||!player_speech_owner->game.player_borrowers||!player_speech_owner->world.player_borrowers)){
      fprintf(stderr,"Player genuine scope/resource/Sound retirement: %d\n",e);_Exit(1);}
     if(player_speech_owner->sound_loan){
      e=ssx3_native_sound_context_release_player(held);if(e)abort();player_speech_owner->sound_loan=0;
     }
   }else{
    /* The scoring scope already began Human retirement while its input
     * session was alive. Resume it before Sound retirement if necessary;
     * the reverse speech loan can legitimately keep the Human alive. */
    int e=player_fixture_close_human(player_speech_owner);
    if(e&&e!=EBUSY&&!error)error=e;
   }
   }
 for(unsigned i=0;process.published||process.constructing||process.device.callbacks;i++){
  int e=ssx3_native_sound_process_close(&process);if(!e)break;
  if(e!=EAGAIN&&e!=EBUSY){if(!error)error=e;break;}
  if(i==5000){if(!error)error=ETIMEDOUT;break;}
  int p=0;if(!ssx3_native_file_pump_actor(files,&p)){if(!error)error=p?p:EIO;break;}
  struct timespec d={0,1000000};(void)nanosleep(&d,NULL);
 }
 if(!error&&getenv("SSX3_NATIVE_TEST_AUDIO46_NATIVE_FAILURE")&&audio46_retirement_observed&&!audio46_first_lifetime_closed){
  if(process.published||process.constructing||process.device.thread||
     atomic_load(&process.device.tick.error)!=EINVAL||process.device.thread_error!=EINVAL)error=EIO;
  else fprintf(stderr,"AUDIO46_CALLBACK_ERROR_JOIN tick_error=EINVAL audio_thread_error=EINVAL joined=1\n");
 }
 /* The higher sound destructor shuts down the device; the actual process
  * exit owner then retires its installed callback before device disposal. */
 if(!process.published&&!process.constructing&&process.device.callbacks){
  int e=process.device.exit_installed?ssx3_process_exit_dispatch(&exits):0;
  if(!error)error=e;
  if(!e){e=ssx3_sound_device_dispose(&process.device);if(!error)error=e;}
 }
 if(process.published||process.constructing||process.device.callbacks){fprintf(stderr,"group audio fixture retained process during %s\n",stage);_Exit(1);}
  if(player_speech_owner){struct player_speech_fixture *f=player_speech_owner;
    int e=0;
    if(f->shared_fixture.f){e=shared_fixture_close(&f->shared_fixture);if(e){fprintf(stderr,"SHARED_FIXTURE_CLEANUP_RETAINED error=%d first=%d stage=%s first_stage=%s\n",e,f->shared_fixture.first_error,f->shared_fixture.stage,f->shared_fixture.first_stage?f->shared_fixture.first_stage:"none");_Exit(1);}}
    if(f->shared_fixture.qualification_map_owned){e=shared_fixture_qualification_unbind(&f->shared_fixture);if(e){fprintf(stderr,"SHARED_FIXTURE_CALLER_MAP_RETAINED error=%d first=%d\n",e,f->shared_fixture.first_error);_Exit(1);}}
    if(f->gameplay_hud.game){e=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(!error)error=e;}
    e=player_fixture_close_human(f);if(!error)error=e;
    if(player_fixture_human(f)){fprintf(stderr,"group audio fixture retained Human backing: %d\n",e);_Exit(1);}
    int native=0;
    if(f->restore_controller&&!ssx3_game_services_character_controller(services,0,f->final_controller_port,&native))abort();
    if(f->restore_second_controller){
     if(f->game.players&&f->game.players->owned_humans[1]){fputs("HUD47 input retains live second Human controller assignment\n",stderr);_Exit(1);}
     if(!ssx3_game_services_character_controller(services,1,f->final_second_controller_port,&native))abort();
     f->restore_second_controller=0;
    }
    {int restored=hud47_restore_mode(f,services);if(restored&&!error)error=restored;}
   if(f->scope.arena&&!ssx3_native_script_scope_close_curves(&f->scope,&native)){fprintf(stderr,"Player scope close: %d\n",native);_Exit(1);}
    if(f->arena.backing&&!ssx3_native_script_arena_close(&f->arena)){fputs("Player scope retained arena\n",stderr);_Exit(1);}
    for(unsigned i=0;i<10;i++)if(f->descriptor_contexts[i]){if(!ssx3_native_script_stop_loaded(&f->scripts,f->descriptor_contexts[i],&native))abort();f->descriptor_contexts[i]=NULL;}
    if(f->transition_context){if(!ssx3_native_script_stop_loaded(&f->scripts,f->transition_context,&native))abort();f->transition_context=NULL;}

    if(f->game.player_world&&(ssx3_gameplay_world_close(&f->world)!=EBUSY||f->world.closing))abort();
    e=ssx3_native_gameplay_close_player_world(&f->game);if(e)abort();
    e=player_fixture_retire_markers(f);if(e){fprintf(stderr,"Player Script marker retirement: %d\n",e);_Exit(1);}
    e=ssx3_native_gameplay_close_script_channels(&f->game);if(e)abort();
    if(f->scripts.channel&&!ssx3_native_script_runtime_close(&f->scripts,&native))abort();
    if(f->scripts.observers.embedded==&f->script_embedded&&!ssx3_native_script_embedded_remove(&f->script_embedded,&f->scripts,&native))abort();
    if(f->local_script_archives.channel&&!ssx3_native_script_archive_slots_close(&f->local_script_archives,&native))abort();f->scripts.archives=NULL;
    if(f->script_provider){struct ssx3_native_file_request unmount={.job=SSX3_NATIVE_FILE_UNMOUNT,
     .priority=100,.input.unmount={f->script_provider}};
     if(group_file_job(files,&unmount))abort();f->script_provider=NULL;}
    if(f->script_sounds.sound&&!ssx3_script_sound_resources_close(&f->script_sounds,&native))abort();
    struct ssx3_animation_asset_shutdown assets_closed={0};
    if(f->script_animations.constructed&&!ssx3_animation_assets_close(&f->script_animations,&assets_closed))abort();
    if(f->source.owner.registry&&ssx3_player_animation_source_close(&f->source,files)!=SSX3_ANIMATION_RUNTIME_OK)abort();
    if(f->animation.registry&&ssx3_animation_runtime_close_registry(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)abort();
    if(f->animation.mapping&&ssx3_animation_runtime_close_mapping(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)abort();
    ssx3_animation_runtime_close_selection(&f->animation);
    free(f->original_track);f->original_track=NULL;f->original_track_size=0;
    e=ssx3_native_gameplay_close_dynamic_objects(&f->game);if(e){fprintf(stderr,"Player dynamic pool close: %d\n",e);_Exit(1);}
   e=ssx3_gameplay_world_close(&f->world);if(!error)error=e;
    if(e){fprintf(stderr,"Player World close: %d\n",e);_Exit(1);}f->game.world=NULL;
    if(!f->shared_fixture.f||!f->shared_fixture.property_owned){e=ssx3_native_gameplay_close_property_caches(&f->game);if(!error)error=e;}
    if(f->shared_fixture.f){e=shared_fixture_finish(&f->shared_fixture);if(!error)error=e;}
    if(f->world_provider){struct ssx3_native_file_request unmount={.job=SSX3_NATIVE_FILE_UNMOUNT,
     .priority=100,.input.unmount={f->world_provider}};
     if(group_file_job(files,&unmount))abort();f->world_provider=NULL;}
    e=ssx3_native_gameplay_close_players(&f->game);if(!error)error=e;
    e=ssx3_native_gameplay_close_course_triggers(&f->game);if(!error)error=e;
    if(f->opened_effect_buckets){int closed=ssx3_game_effect_buckets_close(&f->game.process->effect_buckets);if(!error)error=closed;}
   if(!e)e=ssx3_native_gameplay_close_replay(&f->game);if(!error)error=e;
   if(!e)e=ssx3_native_gameplay_owner_close(&f->game);if(!error)error=e;
   if(e){fprintf(stderr,"Player parents close: %d\n",e);_Exit(1);}
   unsigned score_completed=f->score_completed;
   free(player_speech_owner);player_speech_owner=NULL;
   if(!error){if(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME"))fprintf(stderr,"AUDIO46_FIRST_HUMAN_PARENTS_PASS actual_load_adoption_Rider_Sound_borrow_retirement\n");
    else if(score_completed)fprintf(stderr,"PLAYER_SCORE_LIFETIME_PASS real_Human_HUD_World_Script_Sound_parent_retirement\n");
    else fprintf(stderr,"PLAYER_LIFECYCLE_PASS real_Human_Physics11_Replay_Script_partial_scope_leave camera_borrow stopped_Sound_constructor_failure authored_Rider_dispatch real_voice_progress_retained_position_Sound_retirement parent_cleanup_reuse no_gameplay_readiness\n");}
 }
 if(speech_provider&&!process.published&&!process.constructing&&!process.device.callbacks){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={speech_provider}};
  int e=group_file_job(files,&q);if(!error)error=e;
  if(q.input.unmount.provider){fprintf(stderr,"group audio fixture retained speech archive\n");_Exit(1);}
 }
 if(provider&&!process.published&&!process.constructing&&!process.device.callbacks){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={provider}};
  int e=group_file_job(files,&q);if(!error)error=e;
  if(q.input.unmount.provider){fprintf(stderr,"group audio fixture retained archive\n");_Exit(1);}
 }
 if(!error&&getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&audio46_retirement_observed&&!audio46_first_lifetime_closed){
  if(audio46_cancel_pending_slot>=0||process.published||process.constructing||process.device.callbacks)return EBUSY;
  audio46_first_lifetime_closed=1;
  fprintf(stderr,"AUDIO46_FIRST_SOUND_RETIRED genuine_process_and_parent_cleanup=1\n");
 }
 return error;
}

/* A separate real Sound/GameStart lifetime spans the renderer's outer
 * retirement order. The actual process, Script and provider allocations stay
 * at stable addresses across all three Source cleanup phases. */
int ssx3_test_audio46_first_state_stop(struct ssx3_native_sound_context *sound)
{return audio46_first_state_stop_with_pending(sound);}
int ssx3_test_dynamic_audio_begin(struct ssx3_native_file_channel *files,
 struct ssx3_native_game_scheduler *scheduler,struct ssx3_game_services_owner *services,
 struct ssx3_game_random *random,const int *priority,const ssx3_native_output_settings *settings,
 int (*check_ui)(struct ssx3_native_sound_context *,void *),void *context)
{
 if(dynamic_audio||player_speech_owner||!files||!scheduler||!services||!random||!priority||!settings||!check_ui)return EINVAL;
 dynamic_audio=calloc(1,sizeof *dynamic_audio);if(!dynamic_audio)return ENOMEM;
 struct dynamic_audio_owner *d=dynamic_audio;d->files=files;d->services=services;d->scheduler=scheduler;int error=0;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/audio/audio.big",.prefix="data/audio/audio.big"}};
 error=group_file_job(files,&q);d->audio_provider=q.result.provider;if(error)return error;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/audio/speech.big",.prefix="data/audio/speech.big"}};
 error=group_file_job(files,&q);d->speech_provider=q.result.provider;if(error)return error;
 error=ssx3_native_sound_process_construct(&d->sound,ssx3_native_game_scheduler_callbacks(scheduler),
  &d->exits,files,services,random,priority,settings,0);if(error)return error;
 if(!d->sound.published)return ENODATA;
 error=check_ui(d->sound.published,context);if(error)return error;
 if(!player_speech_owner||(!player_speech_owner->dynamic_completed&&!player_speech_owner->channel_completed&&!player_speech_owner->material35_completed&&!player_speech_owner->fence36_completed&&!player_speech_owner->class37_completed&&!player_speech_owner->camera32_completed&&!player_speech_owner->audio46_completed&&!player_speech_owner->camera33_completed&&!player_speech_owner->hud47_completed&&!player_speech_owner->loader30_completed&&!player_speech_owner->trail25_completed&&!player_speech_owner->spark26_completed&&!player_speech_owner->effects27_completed&&!player_speech_owner->manager28_completed))return EIO;
 return 0;
}
int ssx3_test_dynamic_audio_retire_script(void)
{
 if(!dynamic_audio||!dynamic_audio->start)return EINVAL;int error=0;
 if(!ssx3_native_game_start_services_close_script(dynamic_audio->start,&error))return error?error:EIO;
 struct player_speech_fixture *f=player_speech_owner;if(!f||(!f->dynamic_completed&&!f->channel_completed&&!f->material35_completed&&!f->fence36_completed&&!f->class37_completed&&!f->camera32_completed&&!f->audio46_completed&&!f->camera33_completed&&!f->hud47_completed&&!f->loader30_completed&&!f->trail25_completed&&!f->spark26_completed&&!f->effects27_completed&&!f->manager28_completed))return EBUSY;
 if(f->animation.registry&&ssx3_animation_runtime_close_registry(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)return EBUSY;
 if(f->animation.mapping&&ssx3_animation_runtime_close_mapping(&f->animation)!=SSX3_ANIMATION_RUNTIME_OK)return EBUSY;
 ssx3_animation_runtime_close_selection(&f->animation);return 0;
}
int ssx3_test_dynamic_audio_retire_data(void)
{
 if(!dynamic_audio||!dynamic_audio->start)return EINVAL;int error=0;
 return ssx3_native_game_start_services_close_data(dynamic_audio->start,&error)?0:error?error:EIO;
}
int ssx3_test_dynamic_audio_finish(void)
{
 if(!dynamic_audio)return EINVAL;struct dynamic_audio_owner *d=dynamic_audio;
 struct player_speech_fixture *f=player_speech_owner;int error=0,native=0;
 int pending_tick_error=getenv("SSX3_NATIVE_TEST_AUDIO46_PENDING_ABORT")?atomic_load(&d->sound.device.tick.error):0;
 int pending_callback_error=getenv("SSX3_NATIVE_TEST_AUDIO46_PENDING_ABORT")?atomic_load(&d->sound.callbacks->error):0;
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE")&&d->sound.published){int completed=0;
  error=ssx3_sound_gameplay_pause(d->sound.published,1,&completed);if(error||!completed)return error?error:EBUSY;
  if(ssx3_native_sound_context_stop_source(d->sound.published)!=EBUSY)return EIO;
  completed=0;error=ssx3_sound_gameplay_pause_abort(d->sound.published,&completed);if(error||!completed)return error?error:EBUSY;
  fprintf(stderr,"AUDIO46_PAUSE_RETIRE_PASS real_paused_source_stop_conflict_resume_cleanup\n");
 }
 if(d->sound.world_audio){
  if(d->sound.published){int consumed=0;
   if(d->sound.published->events.event_groups){error=ssx3_world_audio_group_quiesce(d->sound.published->events.event_groups,&consumed);if(error||!consumed)return error?error:EBUSY;}
   consumed=0;error=ssx3_world_audio_group_retire_all(d->sound.published,&d->world_audio,&consumed);if(error||!consumed)return error?error:EBUSY;
  }
  error=ssx3_world_audio_unbind_sound(&d->world_audio,&d->sound);if(error){fprintf(stderr,"PLAYER_DYNAMIC_RETIRE Sound/world-audio unbind=%d\n",error);return error;}
  error=ssx3_world_audio_triggers_close(&d->world_audio);if(error){fprintf(stderr,"PLAYER_DYNAMIC_RETIRE world-audio close=%d\n",error);return error;}
 }
 if(d->sound.published){error=ssx3_native_sound_context_stop_source(d->sound.published);if(error)return error;}
 for(unsigned i=0;d->sound.published||d->sound.constructing||d->sound.device.callbacks;i++){
  int e=ssx3_native_sound_process_close(&d->sound);if(!e)break;
  if(e!=EAGAIN&&e!=EBUSY)return e;if(i==5000)return ETIMEDOUT;
  int n=0;if(!ssx3_native_file_pump_actor(d->files,&n))return n?n:EIO;
  struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
 }
 if(!d->sound.published&&!d->sound.constructing&&d->sound.device.callbacks){
  int e=d->sound.device.exit_installed?ssx3_process_exit_dispatch(&d->exits):0;if(e)return e;
  e=ssx3_sound_device_dispose(&d->sound.device);if(e)return e;
 }
 if(d->sound.published||d->sound.constructing||d->sound.device.callbacks)return EBUSY;
 if(f&&!f->dynamic_completed&&!f->channel_completed&&!f->material35_completed&&!f->fence36_completed&&!f->class37_completed&&!f->camera32_completed&&!f->audio46_completed&&!f->camera33_completed&&!f->hud47_completed&&!f->loader30_completed&&!f->trail25_completed&&!f->spark26_completed&&!f->effects27_completed&&!f->manager28_completed)return EBUSY;
 if(d->start){
  if(!ssx3_native_game_start_services_close_audio_archives(d->start,&native))return native?native:EIO;
  if(!ssx3_native_game_start_services_close(&d->start,&native))return native?native:EIO;
 }
 if(f){free(f);player_speech_owner=NULL;}
 struct ssx3_native_file_provider **providers[]={&d->speech_provider,&d->audio_provider};
 for(unsigned i=0;i<2;i++)if(*providers[i]){struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={*providers[i]}};
  error=group_file_job(d->files,&q);if(error||q.input.unmount.provider)return error?error:EBUSY;*providers[i]=NULL;}
 free(d);dynamic_audio=NULL;
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PENDING_ABORT")){
  if(audio46_pending_local_error!=EINVAL||audio46_pending_first_complete||pending_tick_error||pending_callback_error)return pending_tick_error?pending_tick_error:pending_callback_error?pending_callback_error:EIO;
  audio46_pending_first_complete=1;fprintf(stderr,"AUDIO46_PENDING_FIRST_PARENTS_PASS local_error=EINVAL Sound_GameStart_World_Human_retired=1\n");
 }
 if(ssx3_native_fixture_case())puts(!strncmp(ssx3_native_fixture_case(),"replay41",8)?"REPLAY41_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement":(!strcmp(ssx3_native_fixture_case(),"mission39")||!strcmp(ssx3_native_fixture_case(),"mission39-two"))?"MISSION39_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement":"ROW44_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement");
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PAUSE"))puts("AUDIO46_PAUSE_PARENTS_PASS real_GameStart_Script_Sound_two_Humans_World_retirement");
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_CHARTUNE"))puts("AUDIO46_CHARTUNE_PARENTS_PASS real_GameStart_Script_Sound_two_Humans_World_retirement");
 if(getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23")&&!strcmp(getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23"),"1"))puts("AUDIO46_PULSE23_PARENTS_PASS real_GameStart_Script_Sound_two_Humans_World_retirement");
 if(getenv("SSX3_NATIVE_TEST_HUD47_INPUT"))puts("HUD47_HOST_INPUT_PARENTS_PASS real_GameStart_Script_Sound_two_Humans_World_retirement");
 else if(getenv("SSX3_NATIVE_TEST_HUD47"))puts("HUD47_PARENTS_PASS real_GameStart_Script_Sound_one_Human_World_UI_font_texture_GPU_retirement bounded_frame_text_method_no_full_row_claim");
 else if(getenv("SSX3_NATIVE_TEST_EFFECTS27"))puts("EFFECTS27_PARENTS_PASS real_GameStart_Script_Sound_paired_Human_World_retirement no_full_Manager_tick_claim");
 else if(getenv("SSX3_NATIVE_TEST_SPARK26"))puts("SPARK26_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement no_full_Manager_claim");
 else if(getenv("SSX3_NATIVE_TEST_TRAIL25"))puts("TRAIL25_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement no_full_Manager_or_emission_claim");
 else if(getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"))puts("HUD47_PRODUCTION_PARENTS_PASS actual_outer_parent_retirement");
 else if(getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR"))puts("LOADER30_BACKEND_PARENTS_PASS real_failed_renderer_outer_parent_retirement");
 else if(getenv("SSX3_NATIVE_TEST_LOADER30_FATAL"))puts("LOADER30_FATAL_PARENTS_PASS consumed_terminal_manager real_outer_parent_retirement");
 else if(getenv("SSX3_NATIVE_TEST_LOADER30"))puts("LOADER30_PARENTS_PASS real_UI_CC990_CA830_active_Sound_cancel_CAC00_CC650_full_retirement no_CC290_frame_acceptance");
 else if(getenv("SSX3_NATIVE_TEST_AUDIO46")){
  const char *music=getenv("SSX3_NATIVE_TEST_AUDIO46_MUSIC_LOOP"),*career=getenv("SSX3_NATIVE_TEST_AUDIO46_CAREER"),*producer107=getenv("SSX3_NATIVE_TEST_AUDIO46_PRODUCER107");
  if(producer107&&!strcmp(producer107,"only"))puts("AUDIO46_PARENTS_PASS producer107_only actual_113810_cue_speech_Player_timer_Sound_Human_World_retirement");
  else if(music&&!strcmp(music,"only"))puts("AUDIO46_PARENTS_PASS music_only actual_Deep_sequence_Sound_Human_World_retirement");
  else if(career&&!strcmp(career,"only"))puts("AUDIO46_PARENTS_PASS career_only actual_20C0_Speech_Sound_Human_World_retirement");
  else puts("AUDIO46_PARENTS_PASS actual_DJ7_Speech_playback_completion_real_GameStart_Sound_Human_World_retirement_component_only");
 }
 else if(getenv("SSX3_NATIVE_TEST_CAMERA33"))puts("CAMERA33_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement interaction_component_no_full_Script_or_GameModule_frame_claim");
 else if(getenv("SSX3_NATIVE_TEST_CAMERA32"))puts("CAMERA32_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement camera_component_no_full_Script_or_GameModule_frame_claim");
 else if(getenv("SSX3_NATIVE_TEST_CLASS37"))puts("CLASS37_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement actor_stream_component_no_full_Replay_timeline_claim");
 else if(getenv("SSX3_NATIVE_TEST_FENCE36"))puts("FENCE36_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement no_CC990_or_full_dynamic_suite_claim");
 else if(getenv("SSX3_NATIVE_TEST_MATERIAL35"))puts("MATERIAL35_PARENTS_PASS real_GameStart_Script_Sound_Human_World_retirement no_CC990_or_full_dynamic_suite_claim");
 else puts(getenv("SSX3_NATIVE_TEST_SCRIPT_CHANNEL_FRAME")?"SCRIPT_CHANNEL_PARENTS_PASS real_CC990_GameStart_Script_Sound_World_retirement":"PLAYER_DYNAMIC_LIFETIME_PASS real_GameStart_Script_Sound_Human_World_retirement");return 0;
}
