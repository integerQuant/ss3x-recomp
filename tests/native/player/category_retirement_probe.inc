#include "scripts/world/vm.h"
#include "grid/objects/dynamic_object_pool.h"
#include "player/state/focus.h"
#include "audio/process/sound_process.h"
#include "audio/sequence/frontend_sequence.h"
#include "services/game/game_music.h"
#include "audio/music/countdown_music.h"
#include "audio/streams/stream_registry.h"
#include "audio/streams/high_stream.h"
#include "audio/music/voice.h"
#include "audio/process/sound_inherited.h"
#include "audio/gameplay/sound_gameplay_queries.h"
#include "audio/gameplay/sound_gameplay_begin_tail.h"
#include "physics/sound/player_jump.h"
#include "audio/speech/player_entity.h"
#include "services/numeric/renderer_numeric.h"
/* Inspect the actual kind-2 tree, rather than treating a node's registered
 * bookkeeping as proof that the spatial service changed. */
static int category_probe_node_contains(const struct ssx3_scene_spatial_node *node,const struct ssx3_scene_spatial_item *item)
{
 if(!node)return 0;
 for(const struct ssx3_scene_spatial_item *p=node->items[2];p;p=p->next)if(p==item)return 1;
 for(unsigned i=0;i<8;i++)if(category_probe_node_contains(node->children[i],item))return 1;
 return 0;
}
static int category_probe_contains(const struct ssx3_scene_spatial_owner *scene,const struct ssx3_scene_spatial_item *item)
{for(unsigned i=0;i<8;i++)if(category_probe_node_contains(scene->roots[i].node,item))return 1;return 0;}
static int category_probe_native35(struct ssx3_wscript_process *script,uint32_t handle,uint32_t mode)
{
 struct ssx3_wscript_vm_argument args[2]={
  {.slot=0,.value={.value.bits=handle,.type=1}},
  {.slot=1,.value={.value.bits=mode,.type=1}}};
 struct ssx3_world_map_value out={0};
 int e=ssx3_wscript_invoke_native(script,35,args,2,&out);
 ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});return e;
}
/* Real nested scdat_A mount: member bytes agree with the already published
 * program, and child/provider/file ownership prevents early unmount. */
static int player_course_nested_archive_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_file_channel *files=f->sound->files;
 struct ssx3_native_file_provider *parent=NULL,*child=NULL;struct ssx3_native_file *file=NULL;
 int e=0;unsigned char bytes[1532];
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,.input.mount={"data/scripts/scdat.big","course-parent"}};
 e=group_file_job(files,&q);parent=q.result.provider;if(e)goto done;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,.input.mount={"course-parent|data/scripts/scdat_A.big","course-child"}};
 e=group_file_job(files,&q);child=q.result.provider;if(e)goto done;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={parent}};
 if(group_file_job(files,&q)!=EIO||q.result.status!=SSX3_NATIVE_FILE_UNSUPPORTED){e=EIO;goto done;}
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_OPEN,.priority=100,.input.open={"course-child|scr00000148.isb"}};
 e=group_file_job(files,&q);file=q.result.file;if(e)goto done;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,.priority=100,.input.read={file,0,bytes,sizeof bytes}};
 e=group_file_job(files,&q);if(e)goto done;
 if(q.result.transferred!=sizeof bytes||!f->script_owner->index.slots[148].object||
    memcmp(bytes+12,f->script_owner->index.slots[148].object->asset.encoded_header_prefix,32)){e=EIO;goto done;}
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={child}};
 if(group_file_job(files,&q)!=EIO||q.result.status!=SSX3_NATIVE_FILE_UNSUPPORTED)e=EIO;
 done:
 if(file){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_CLOSE,.priority=100,.input.close={file}};int x=group_file_job(files,&q);if(!e)e=x;}
 if(child){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={child}};int x=group_file_job(files,&q);if(!e)e=x;}
 if(parent){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={parent}};int x=group_file_job(files,&q);if(!e)e=x;}
 if(!e)fprintf(stderr,"PLAYER_COURSE_NESTED_ARCHIVE_PASS original_scdat_A_program148_bytes parent_child_and_open_file_unmount_refused child_then_parent_retired\n");
 return e;
}
/* The actual D4CF0 entry and D4090 cancellation component. F8A10/FA170
 * publishes real course files and D4E10 reaches its actual ready state.
 * Reentry cancels genuine queued filter requests. */
static int player_course_phase_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_native_script_runtime *r=f->script_owner;
 struct ssx3_player *player=g->players->humans[0];
 if(!r||r!=g->process->script_runtime||!player||r->phase_borrowers||r->index.count<=166||
    r->index.slots[148].object||!r->course.source_key||*r->course.source_key!=10)return ENODATA;
 struct ssx3_renderer *renderer=f->world.render->renderer;
 uint32_t frame=(uint32_t)renderer->frame_number;
 uint8_t human_gate=player->source_flag_84c;int32_t human_deadline=player->source_frame_850;
 int32_t expected_humans=g->process->game_mode.selection.session==2?2:1;
 if(g->players->human_count!=expected_humans)return ENODATA;
 int32_t saved_event=g->process->game_mode.selection.event;
 int e=0,ready=0,native=0,matched=0;
 int rival=getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")!=NULL;
 /* Explicit native mode input to the real event setter, selecting CD870's
  * handler0 branch. The existing real Human remains the +40/+7C owner. */
 if(!rival&&!ssx3_game_services_mode_event(f->sound->process->services,3,&matched,&native))e=native?native:EIO;
 if(!e&&!g->process->game_mode.manager)e=ssx3_native_game_process_open_game_modes(g->process);
 if(!e&&getenv("SSX3_NATIVE_TEST_SCRIPT_PUBLICATION")){
  struct ssx3_native_file_result idle={0};int idle_error=0;
  if(r->course.entry_stage||r->course.filter_operation||r->course.filter_bytes||r->course.archive_finishing||!r->archives||r->archives->pending)e=EBUSY;
  if(!e&&!ssx3_script_course_publish_frame(r,&idle,&idle_error))e=idle_error?idle_error:EIO;
  if(!e&&(r->course.entry_stage||r->course.pump_active||*r->course.source_key!=10))e=EIO;
  if(!e)fprintf(stderr,"SCRIPT_PUBLICATION_IDLE_PASS actual_zero_pending_before_course_entry no_publication_or_key_mutation\n");
 }
 if(!e)e=ssx3_gameplay_state_enter_course_phase(g);
 struct ssx3_native_file_result result={0};
 double deadline=active_draw_time()+30.0;
 if(!e&&(g->state_service.phase_pending||!g->state_service.phase_present||g->state_service.phase!=10||
         g->course_phase.state!=0||r->phase_borrowers!=1||player->source_flag_84c!=human_gate||
         player->source_frame_850!=human_deadline||(uint32_t)renderer->frame_number!=frame))e=EIO;
 if(!e&&(ssx3_native_game_process_script_begin_retire(g->process,r)!=EBUSY||
         g->process->script_retiring||ssx3_native_gameplay_close_course(g)!=EBUSY||
         ssx3_native_gameplay_close_script_channels(g)!=EBUSY))e=EIO;
 if(!e&&(ssx3_native_script_runtime_close(r,&native)||native!=EBUSY))e=EIO;
 if(!e&&getenv("SSX3_NATIVE_TEST_SCRIPT_PUBLICATION")){
  if(!r->course.filter_operation||!r->archives->slots[1].operation||!r->archives->pending)e=ENODATA;
  while(!e&&(r->course.filter_operation||r->course.filter_bytes||r->course.archive_finishing||r->archives->pending)){
   if(!ssx3_script_course_publish_frame(r,&result,&native))e=native?native:EIO;
   if(!e&&(r->course.filter_operation||r->archives->pending))e=active_draw_pump(f);
   if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;
  }
  if(!e&&(!r->course.group_count||!r->archives->slots[1].publication||!r->index.slots[148].object||*r->course.source_key!=10))e=EIO;
  if(!e&&!ssx3_script_course_publish_frame(r,&result,&native))e=native?native:EIO;
  if(!e)fprintf(stderr,"SCRIPT_PUBLICATION_FRAME_PASS pending_parent_retire_ebusy real_filter_and_archive publication_idle_noop source_key_restored\n");
 }

 while(!e&&!ready){
  if(!ssx3_script_course_ready(r,&ready,&result,&native))e=native?native:EIO;
  if(!e&&!ready)e=active_draw_pump(f);
  if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;
 }
 if(!e&&!rival){
  struct ssx3_script_channel *channel=&r->course.channels[0];
  uint32_t a=channel->queue_read,b=(a+1)%5;
  unsigned first_group=4u;
  size_t records=0;for(size_t i=0;i<r->course.group_count;i++)records+=r->course.groups[i].count;
  if(r->course.group_count!=28||records!=28||!r->index.slots[148].object||
     !r->index.slots[166].object||!r->archives->slots[1].publication||
     channel->queue_write!=(a+2)%5||channel->queue_full||channel->state||
     channel->queue[a].filter_group!=(int32_t)first_group||channel->queue[a].control!=3||channel->queue[a].handle!=-1||
     channel->queue[b].filter_group!=(int32_t)(first_group+1u)||channel->queue[b].control||channel->queue[b].handle!=-1||
     *r->course.source_key!=10)e=EIO;
  if(!e)e=player_course_nested_archive_probe(f);
  if(!e)e=ssx3_gameplay_state_step_course_transition(g);
  if(!e&&(g->course_phase.state!=1||g->course_phase.ticks!=1||channel->queue_read!=channel->queue_write||channel->queue_full))e=EIO;
  if(!e)e=ssx3_gameplay_state_step_course_transition(g);
  if(!e&&(g->course_phase.state!=2||g->course_phase.ticks!=2))e=EIO;
  for(int32_t expected=3;!e&&expected<=5;expected++){
   e=ssx3_gameplay_state_step_course_transition(g);
   if(!e&&(g->course_phase.state!=expected||g->course_phase.ticks!=(uint32_t)expected||
      g->players->humans[0]!=player||g->players->human_count!=expected_humans||g->players->computer_count||
      g->players->computer_actor_count||g->players->mission_count))e=EIO;
  }
  int phase_ready=0;if(!e)e=ssx3_native_gameplay_course_transition_ready(g,&phase_ready);
  if(!e&&!phase_ready)e=EIO;
  if(!e)fprintf(stderr,"PLAYER_COURSE_PHASE_ENTRY_PASS real_scfilterA_28_groups_28_records scdat_A_fixed_slot1_scripts_animation_sound session_filter_groups%u_%u_queued correct_computer_array_gates real_Human_camera_preserved actual_CAC90_phase0_through5_natural_ready\n",first_group,first_group+1u);
 }
 if(e)fprintf(stderr,"PLAYER_COURSE_PHASE_STOP error=%d native=%d entry=%u course_entry=%u update=%u state=%d groups=%zu archive=%p source=%d\n",e,native,g->course_phase.entry_stage,r->course.entry_stage,g->course_phase.update_stage,g->course_phase.state,r->course.group_count,(void *)r->archives->slots[1].publication,*r->course.source_key);
 int first=e;
 if(g->state_service.phase_present){int close=ssx3_gameplay_state_cancel_course_phase(g);if(!e)e=close;}
 if(!e&&(r->phase_borrowers||g->course_phase.script||g->state_service.phase_present||
         r->course.groups||r->course.filter_operation||r->archives->slots[1].publication||
         r->index.slots[148].object||r->index.slots[166].object||*r->course.source_key!=10))e=EIO;
 if(!e){
  /* Explicit D4CF0/D4090 component reuse cancels the genuine queued
   * filter groups and retires newly started files before any fake completion. */
  if(!e)e=ssx3_gameplay_course_phase_acquire(g,&g->course_phase);
  if(!e)e=ssx3_gameplay_course_phase_enter(g,&g->course_phase);
  if(g->course_phase.script){int close=ssx3_gameplay_course_phase_leave(g,&g->course_phase);if(!e)e=close;}
  if(!e&&(r->phase_borrowers||g->course_phase.script||g->course_phase.state!=5||r->course.groups||
          r->course.filter_operation||r->archives->slots[1].operation))e=EIO;
  if(!e)fprintf(stderr,"PLAYER_COURSE_PHASE_RETIRE_PASS actual_D4090_archive_unpublish_phase_loan_release queued_channel_cancel_partial_file_reentry_retired\n");
 }
 if(!rival&&!ssx3_game_services_mode_event(f->sound->process->services,saved_event,&matched,&native)&&!e)e=native?native:EIO;
 if(first)e=first;
 if(e)fprintf(stderr,"PLAYER_COURSE_PHASE_ERROR error=%d native=%d file=%d entry=%u phase=%d filter=%p groups=%zu archive=%p source=%d\n",e,native,result.status,g->course_phase.entry_stage,g->course_phase.state,
  (void *)r->course.filter_operation,r->course.group_count,(void *)r->archives->slots[1].publication,*r->course.source_key);
 return e;
}
/* A second real phase invocation selects handler0 event1, whose authored
 * participant range requests one ComputerRider. The asynchronous Player loader
 * and D4E10 readiness run naturally over the existing process and World. */
/* A removed World object raises the spatial revision before waiting on its
 * actual Player query readers. Exercise the real refresh/light consumers as
 * the component advances World retirement; this does not execute an AI frame. */
static int player_course_refresh_queries(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;
 for(int32_t i=0;i<m->player_count;i++){
  struct ssx3_player *p=m->players[i];if(!p)return ENODATA;
  if(!p->nearby.scene||p->nearby.revision==p->nearby.scene->revision)continue;
  struct ssx3_scene_spatial_box box;
  memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
  int e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)return e;
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
  int32_t hips=p->load_prefix.binding.hips;
  if(!scene||!scene->bone_transforms||hips<0||(size_t)hips>=scene->pose_count)return ENODATA;
  e=ssx3_player_nearby_select_lights(&p->nearby,scene->bone_transforms[hips],p->load_prefix.lights);if(e)return e;
 }
 return 0;
}
/* Real 10A6D0/115F40 + FFF60 on the loaded, course-owned Computer. Explicit
 * Physics/material inputs qualify the Sound component only; no AI frame,
 * device tick or Source completion is fabricated. */
static struct ssx3_sound_bank_monitor *computer_rider_monitor(struct ssx3_native_sound_context *s,struct ssx3_player *p)
{
 struct ssx3_sound_bank_monitor *found=NULL;
 for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&s->inherited.monitors[i];
  if(m->mode&&m->frame_control.invoke==ssx3_sound_gameplay_mode_monitor&&
     m->subject.kind==SSX3_SOUND_SUBJECT_PLAYER&&m->subject.value.player==p){
   if(found)return NULL;found=m;
  }
 }
 return found;
}
static int computer_rider_check_monitor(struct ssx3_native_sound_context *s,struct ssx3_player *p,int32_t surface)
{
 struct ssx3_sound_bank_monitor *m=computer_rider_monitor(s,p);
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);
 if(!m||!entity||m->mode!=1||m->handle<0||m->bank_slot!=s->inherited.effects.states[1].bank_slot||
    m->instrument!=surface*8+6||m->viewport!=0||m->attachment_owner!=&entity->owner||
    m->attachment!=&entity->position||m->close_on_end)return EIO;
 float radius;memcpy(&radius,&m->radius,sizeof radius);
 return ssx3_native_float_equal(radius,p->manager_owner->gameplay->process->player.rider_nonhuman_sound_range)?0:EIO;
}
/* Inspect the real primary high/low stream while the course-owned Computer
 * and named MPF player remain live. File pumping and elapsed callbacks are
 * real; no second audio render or synthetic tick is supplied. */
static int computer_peak_music_playback(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *sound=f->sound;
 struct ssx3_native_sound_process *process=sound->process;
 struct ssx3_sound_sequence *sequence=sound->music.current_sequence;
 if(!sequence||!sequence->loaded||!sequence->bank_published||!sequence->primary||
    sequence->primary_result<0||sequence->primary_result>=24||!process->device.tick.actor||
    !process->device.stream_registry)return ENODATA;
 struct ssx3_audio_channel_actor *actor=process->device.tick.actor;
 struct ssx3_audio_stream_registry *registry=process->device.stream_registry;
 int32_t primary_index=sequence->primary_result;
 uint32_t tick=atomic_load(&process->callbacks->elapsed_ticks),observed=0;
 int32_t elapsed=-1;double deadline=active_draw_time()+30.0;
 for(;;){
  int e=active_draw_pump(f);if(e)return e;
  e=atomic_load(&process->device.tick.error);if(e)return e;
  uint32_t next=atomic_load(&process->callbacks->elapsed_ticks);
  if(next!=tick){tick=next;++observed;
   e=ssx3_native_sound_context_update_initial(sound);
   if(e&&e!=EBUSY)return e;
  }
  if(sound->music.current_sequence!=sequence)return ECANCELED;
  e=ssx3_native_audio_actor_lock(actor);if(e)return e;
  int playing=0;
  struct ssx3_high_stream *high=process->high_streams.slots[primary_index];
  if(sound->music.current_sequence!=sequence||!high||high->manual||high->registry!=registry||high->low_handle<0)e=EIO;
  else if((size_t)high->low_handle>=registry->capacity)e=EIO;
  else {
   struct ssx3_audio_stream_slot *slot=&registry->slots[high->low_handle];
   if(slot->voice&&!slot->starting&&!slot->transition_pending&&high->tracks){
    for(size_t i=0;i<high->track_capacity;i++)if(high->tracks[i].handle>=0){
     struct ssx3_audio_track_query_result q=ssx3_audio_stream_track_query(registry,high->tracks[i].handle);
     if(q.native_error==EBUSY)continue;
     if(q.native_error){e=q.native_error;break;}
     if(q.game_result>=0&&q.state==2&&q.elapsed_ms>0){elapsed=q.elapsed_ms;playing=1;break;}
    }
   }
  }
  int release=ssx3_native_audio_actor_unlock(actor);if(!e)e=release;
  if(e)return e;
  if(playing&&observed&&!sound->source_update_active){
   fprintf(stderr,"PLAYER_COMPUTER_PEAK_PCM_PASS actual_primary_MPF_MUS_player physical_voice elapsed_ms=%d real_elapsed_ticks=%u live_Computer\n",elapsed,observed);
   return 0;
  }
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
static int player_course_computer_rider_sound(struct player_speech_fixture *f)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_native_sound_context *s=f->sound;
 struct ssx3_player_manager *manager=g->players;struct ssx3_player *p=manager?manager->computers[0]:NULL;
 if(!p||p->load_state!=7||!manager->owned_computers[0]||p->local_human_index!=-1||
    p->view_icon_class||!g->world||!g->world->light_settings||!g->replay||s->gameplay_queries||
    s->gameplay_query_start.stage||s->gameplay_reset.stage)return ENODATA;
 if(g->process->game_mode.selection.session!=1||g->process->game_mode.selection.category!=3)return ENOTSUP;
 int32_t old_mode=p->physics.mode,old_material=p->surface_material_index,old_override=s->player_surface_override;
 float old_turn=p->ground_sound_turn_720,old_side=p->ground_sound_side_724,old_pressure=p->ground_sound_pressure_728,old_speed=p->vertical_speed;
 unsigned loans=s->process->player_borrowers,world_loans=g->world->effect_setting_borrowers;
 int e=0,loaded=0,completed=0,attempted=0;const char *stage="WORLD/BOARD";
 e=ssx3_native_sound_context_world_board(s,&loaded);
 if(!e&&(!loaded||s->inherited.effects.count<=1||s->inherited.effects.states[1].state!=1))e=ENODATA;
 if(!e){
  attempted=1;stage="10C110 course music and rider startup";double deadline=active_draw_time()+30.0;
  while(!completed){
   e=ssx3_sound_gameplay_queries_start(s,g,&completed);
   if(completed||(e&&e!=EBUSY)||s->gameplay_query_start.error)break;
   e=active_draw_pump(f);if(e)break;if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
  }
  if(!e&&!completed)e=EBUSY;
 }
 if(!e){ /* Confirm the actual course selected the authenticated Peak entry. */
  int course=g->process->game_mode.selection.course,event=g->process->game_mode.selection.event;
  unsigned peak=(course==17||course==18)?1u:(course==19||course==20)?2u:3u;
  static const char *const names[]={NULL,"Peak1","Peak2","Peak3"};
  size_t index=0;struct ssx3_sound_sequence *sequence=s->music.current_sequence;
  if(course<17||(event>=6&&event<=11)||s->settings.output_mode==2||
     ssx3_frontend_sequence_find_song(&s->music,names[peak],&index)||
     s->music.current_song!=(int32_t)index||!sequence||sequence->song!=s->music.entries[index].song||
     sequence->last_value!=(int32_t)peak||!sequence->flag_51||s->music.active_playlist!=12||
     sequence->loop_effect_phase!=2||s->countdown_one.stage||!s->gameplay_queries)e=EIO;
 }
 if(!e){int32_t surface=ssx3_sound_player_surface_class(s,p);
  stage="115C60 publication";e=computer_rider_check_monitor(s,p,surface);
  if(!e&&(p->ground_sound_surface_738!=surface||p->ground_sound_surface_73c!=surface))e=EIO;
 }
 if(!e){
  /* These are deliberate component inputs on the real Computer, not a
   * substitute identity or a claim that its Physics frame produced them. */
  p->ground_sound_turn_720=0.0f;p->ground_sound_side_724=0.0f;
  p->ground_sound_pressure_728=0.2f;p->vertical_speed=0.5f;
  stage="115FA0 mode0 class1";p->physics.mode=0;p->surface_material_index=2;
  e=ssx3_sound_inherited_update_monitors(&s->inherited,0.02f);
  if(!e&&(ssx3_sound_player_surface_class(s,p)!=1||p->ground_sound_surface_738!=1))e=EIO;
  if(!e)e=computer_rider_check_monitor(s,p,1);
 }
 if(!e){
  /* Mode4 reads the actual shared override instead of Player material.
   * Class3 dispatches calculator type2 in precisely this Physics mode. */
  stage="115FA0 mode4 class3";p->physics.mode=4;s->player_surface_override=4;
  e=ssx3_sound_inherited_update_monitors(&s->inherited,0.02f);
  if(!e&&(ssx3_sound_player_surface_class(s,p)!=3||p->ground_sound_surface_738!=3))e=EIO;
  if(!e)e=computer_rider_check_monitor(s,p,3);
 }
 if(!e){
  stage="115FA0 inactive modes";
  static const int modes[]={1,2,3,5};
  for(unsigned i=0;i<sizeof modes/sizeof modes[0]&&!e;i++){
   p->physics.mode=modes[i];
   e=ssx3_sound_inherited_update_monitors(&s->inherited,0.02f);
   struct ssx3_sound_bank_monitor *m=computer_rider_monitor(s,p);
   if(!e&&(!m||m->volume!=0||p->ground_sound_surface_738!=3))e=EIO;
  }
 }
 /* Restore only supplied inputs. Cache, monitors and their real backend are
  * retired by 116060, not restored or fabricated by the fixture. */
 p->physics.mode=old_mode;p->surface_material_index=old_material;s->player_surface_override=old_override;
 p->ground_sound_turn_720=old_turn;p->ground_sound_side_724=old_side;p->ground_sound_pressure_728=old_pressure;p->vertical_speed=old_speed;
 /* Observe music after fresh Rider publication and its component checks;
  * full Sound frames may naturally fade an out-of-range positional voice. */
 if(!e){stage="Peak MPF sample/MUS playback";e=computer_peak_music_playback(f);}
 if(e)fprintf(stderr,"PLAYER_COURSE_COMPUTER_RIDER_STOP stage=%s error=%d start=%u/%d tail=%u/%d rider=%u\n",stage,e,s->gameplay_query_start.stage,s->gameplay_query_start.error,s->gameplay_begin_tail.stage,s->gameplay_begin_tail.error,s->rider_monitor.stage);
 int first=e;
 if(s->gameplay_query_start.stage){int x=ssx3_sound_gameplay_queries_abort_start(s);if(!first)first=x;}
 if(s->gameplay_begin_tail.stage){int x=ssx3_sound_gameplay_begin_tail_abort(s);if(!first)first=x;}
 if(attempted&&!s->gameplay_query_start.stage&&!s->gameplay_begin_tail.stage){
  int done=0,x=0;double deadline=active_draw_time()+30.0;
  while(!done){
   x=ssx3_sound_gameplay_reset(s,&done);
   if(done||(x&&x!=EBUSY)||s->gameplay_reset.error)break;
   x=active_draw_pump(f);if(x)break;if(active_draw_time()>deadline){x=ETIMEDOUT;break;}
  }
  if(!x&&!done)x=EBUSY;
  if(x&&s->gameplay_reset.stage){int consumed=0;int abort_error=ssx3_sound_gameplay_reset_abort(s,&consumed);if(!consumed&&!x)x=abort_error?abort_error:EBUSY;}
  if(!first)first=x;
 }
 if(!first&&s->gameplay_queries){int x=ssx3_sound_gameplay_queries_close(s);if(x)first=x;}
 /* A second genuine startup after the first reset replaces the real sequence
  * and reopens the queries. No source state or clock is fabricated. */
 if(!first){int done=0,x=0;double deadline=active_draw_time()+30.0;
  while(!done){
   x=ssx3_sound_gameplay_queries_start(s,g,&done);
   if(done||(x&&x!=EBUSY)||s->gameplay_query_start.error)break;
   x=active_draw_pump(f);if(x)break;if(active_draw_time()>deadline){x=ETIMEDOUT;break;}
  }
  if(!x&&!done)x=EBUSY;
  if(!x&&(!s->music.current_sequence||s->music.current_sequence->last_value<1||
     s->music.current_sequence->last_value>3||s->music.active_playlist!=12))x=EIO;
  if(x&&s->gameplay_query_start.stage){int abort_error=ssx3_sound_gameplay_queries_abort_start(s);if(!x)x=abort_error;}
  if(!x){
   /* 1145B0's music component has a distinct named-branch return: 104650
    * pauses the real sequence; ordinary previous-song/SED stores do not run.
    * The Manager countdown is not advanced or supplied by this component. */
   int32_t count=manager->source_1c,previous=s->gameplay_music_previous_song,sed=s->startgate_music_sed;
   uint32_t manager_tick=manager->tick;done=0;deadline=active_draw_time()+30.0;
   while(!done){
    x=ssx3_sound_countdown_music_one(s,&done);
    if(done||(x&&x!=EBUSY)||s->countdown_one.error)break;
    x=active_draw_pump(f);if(x)break;if(active_draw_time()>deadline){x=ETIMEDOUT;break;}
   }
   if(!x&&!done)x=EBUSY;
   if(!x&&(!s->music.current_sequence||s->music.current_sequence->last_value!=1||
      s->music.active_playlist!=12||s->gameplay_music_previous_song!=previous||
      s->startgate_music_sed!=sed||manager->source_1c!=count||manager->tick!=manager_tick))x=EIO;
   if(x&&s->countdown_one.stage){int consumed=0;int a=ssx3_sound_countdown_music_one_abort(s,&consumed);
    if(!consumed)fprintf(stderr,"PLAYER_PEAK_COUNTDOWN_ABORT retained=1 error=%d\n",a);}
   if(!x)fprintf(stderr,"PLAYER_PEAK_COUNTDOWN_ONE_PASS course17_Peak1 actual_music_replacement_select12_range127_pause Source_previous_song_SED_preserved no_Manager_tick_or_countdown_claim\n");
  }
  if(!x){done=0;deadline=active_draw_time()+30.0;
   while(!done){
    x=ssx3_sound_gameplay_reset(s,&done);
    if(done||(x&&x!=EBUSY)||s->gameplay_reset.error)break;
    x=active_draw_pump(f);if(x)break;if(active_draw_time()>deadline){x=ETIMEDOUT;break;}
   }
   if(!x&&!done)x=EBUSY;
   if(x&&s->gameplay_reset.stage){int consumed=0;int abort_error=ssx3_sound_gameplay_reset_abort(s,&consumed);if(!consumed&&!x)x=abort_error?abort_error:EBUSY;}
  }
  if(!first)first=x;
 }
 if(s->gameplay_queries){int x=ssx3_sound_gameplay_queries_close(s);if(!first)first=x;}
 if(s->music.current_sequence){int x=0,stopped=0;double deadline=active_draw_time()+30.0;
  while(!stopped){
   stopped=ssx3_native_game_audio_stop_music(&s->game_audio,&x);
   if(stopped||(x&&x!=EBUSY))break;
   x=active_draw_pump(f);if(x)break;if(active_draw_time()>deadline){x=ETIMEDOUT;break;}
  }
  if(!stopped&&!first)first=x?x:EBUSY;
 }
 if(!first&&(s->music.current_sequence||s->game_audio.stop_phase||s->countdown_one.stage))first=EBUSY;
 if(!first&&(computer_rider_monitor(s,p)||s->gameplay_queries||s->rider_monitor.stage||
    s->process->player_borrowers!=loans||g->world->effect_setting_borrowers!=world_loans))first=EIO;
 if(!first)fprintf(stderr,"PLAYER_COURSE_COMPUTER_RIDER_PASS actual_phase5_loaded_Computer WORLD_BOARD_real_bank1 10C110_Peak_music_10A6D0_115F40_115C60 FFF60_115FA0_modes0_4 classes1_3 explicit_Physics_material_inputs 116060_and_music_retire no_AI_frame_claim\n");
 return first;
}

static int player_course_computer_phase_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 struct ssx3_player_manager *m=g->players;
 struct ssx3_player *human=m->humans[0];
 int32_t saved_event=g->process->game_mode.selection.event;
 int32_t saved_variant=g->process->game_mode.selection.variant;
 uint32_t loans=g->player_borrowers;
 int e=0,native=0,matched=0,constructed=0,loaded=0;
 int multi=getenv("SSX3_NATIVE_TEST_HUD47_MULTI")!=NULL;
 int rival=getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")!=NULL;int32_t expected_humans=multi?2:1;
 if(!human||m->human_count!=expected_humans||m->player_count!=expected_humans||m->computer_count||m->computer_actor_count||g->course_phase.script)return ENODATA;
 if(!multi&&!rival&&!ssx3_game_services_mode_event(services,1,&matched,&native))e=native?native:EIO;
 if(!e)e=ssx3_native_gameplay_open_timer(g);
 if(!e)e=ssx3_native_gameplay_open_course_input(g);
 if(!e)e=ssx3_gameplay_state_request_course_phase(g);
 if(!e)e=ssx3_gameplay_state_enter_course_phase(g);
 double deadline=active_draw_time()+45.0;
 while(!e&&g->course_phase.state!=5){
  e=ssx3_gameplay_state_step_course_transition(g);
  if(!e&&multi&&g->course_phase.state>=3&&(m->human_count!=2||m->player_count!=2||m->computer_count||m->computer_actor_count||g->player_borrowers!=loans))e=EIO;
  if(!e&&!multi&&g->course_phase.state>=3){
   struct ssx3_player *computer=m->computers[0];
   if(m->computer_count!=1||m->player_count!=2||!computer||!m->owned_computers[0]||
      m->players[0]!=human||m->players[1]!=computer||computer->local_human_index!=-1||
      computer->selection_index!=1||computer->player_class==human->player_class||
      g->player_borrowers!=loans+1)e=EIO;
   else {constructed=1;if(computer->load_state==7)loaded=1;}
  }
  if(!e)e=active_draw_pump(f);
  if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;
 }
 int ready=0;if(!e)e=ssx3_gameplay_course_phase_ready(&g->course_phase,&ready);
 if(!e&&(!ready||(!multi&&(!constructed||!loaded))||m->humans[0]!=human))e=EIO;
 const char *rider_sound_choice=getenv("SSX3_NATIVE_TEST_COMPUTER_RIDER_SOUND");
 if(!e&&!multi&&rider_sound_choice&&!strcmp(rider_sound_choice,"1"))e=player_course_computer_rider_sound(f);
 if(!e&&!multi&&!rival){
  struct ssx3_renderer *renderer=f->world.render->renderer;
  uint32_t frame=(uint32_t)renderer->frame_number;
  uint8_t human_gate=human->source_flag_84c;int32_t human_deadline=human->source_frame_850;
  int gate_ready=1;e=ssx3_player_manager_clear_frame_gate(m,0);
  if(!e)e=ssx3_player_manager_frame_gate_ready(m,0,&gate_ready);
  if(!e&&(gate_ready||m->computers[0]->source_flag_84c||
     (uint32_t)m->computers[0]->source_frame_850!=frame+4u||
     human->source_flag_84c!=human_gate||human->source_frame_850!=human_deadline||
     (uint32_t)renderer->frame_number!=frame))e=EIO;
 }

 if(!e&&(ssx3_native_gameplay_close_timer(g)!=EBUSY||ssx3_native_gameplay_close_course_input(g)!=EBUSY))e=EIO;
 /* Actual callbacks deliver elapsed time; World advances the queued stream,
  * then Course observes readiness and requests state 10 itself. */
 deadline=active_draw_time()+60.0;
 uint32_t sound_tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
 while(!e&&g->course->requests.transition_state){
  e=active_draw_pump(f);
  uint32_t next=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
  if(!e&&next!=sound_tick){
   sound_tick=next;e=ssx3_native_sound_context_update_initial(f->sound);
  }
  /* The actor's timer delivery may be deferred by this enclosing callback.
   * Present real frames just as the ordinary World retirement component does. */
  if(!e){struct ssx3_renderer *renderer=f->world.render->renderer;
   ssx3_native_renderer_frame(renderer,banks);
   if(ssx3_renderer_has_error(renderer))e=renderer->native_error?renderer->native_error:EIO;}
  if(!e){
   /* Reuse this World's explicit component group-clock domain throughout its
    * lifetime. Production callers read game_updates separately; this fixture
    * does not admit or synthesize that enclosing game loop. */
   uint32_t elapsed=atomic_load_explicit(&g->process->callbacks->elapsed_ticks,memory_order_relaxed);
   int32_t clock;memcpy(&clock,&elapsed,4);
   int step=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),clock);if(step!=EBUSY)e=step;}
  if(!e)e=player_course_refresh_queries(f);
  if(!e)e=ssx3_course_requests_tick(&g->course->requests);
  if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;
 }
 if(!e&&(!g->course->requests.ready_for_frame||g->state_service.pending!=10))e=EIO;
 if(!e)e=ssx3_gameplay_state_step_course_transition(g);
 if(!e&&(g->state_service.current!=10||g->state_service.entry_incomplete||g->state_service.phase_present||
   g->state_service.pending||g->course_phase.state10_entry_stage!=18||!g->course_phase.script||
   g->course_phase.script->phase_borrowers!=1))e=EIO;
 if(!e)e=ssx3_gameplay_state_step_course_transition(g);
 if(!e&&(g->course_phase.script||g->course_phase.state10_exit_stage!=7))e=EIO;
 if(!e&&(g->state_service.current!=1||g->state_service.pending||g->state_service.entry_incomplete||g->state_service.state_one_mode))e=EIO;
 /* D47E0 leaves the real course metadata/archive live. D62A0 still queries
  * it through FA2C0; the state2 fixture retires it after that continuation. */
 if(e)fprintf(stderr,"PLAYER_COURSE_COMPUTER_STOP error=%d current=%d pending=%d phase=%d phase_state=%d update=%u state10=%u/%u/%u one=%u course=%u wait=%u/%u ready=%u construct=%u/%u count=%d players=%d load=%d load_error=%d\n",e,g->state_service.current,g->state_service.pending,g->state_service.phase,g->course_phase.state,g->course_phase.update_stage,g->course_phase.state10_select_stage,g->course_phase.state10_entry_stage,g->course_phase.state10_exit_stage,g->state_service.state_one_stage,g->course->requests.transition_state,g->course->requests.waiting_load,g->course->requests.waiting_active,g->course->requests.ready_for_frame,m->phase_construct.kind,m->phase_construct.stage,m->computer_count,m->player_count,m->computers[0]?m->computers[0]->load_state:-1,m->computers[0]?m->computers[0]->load_error:0);
 if(e&&g->actor_registry&&g->actor_registry->script_loan){struct ssx3_wscript_process *script=g->actor_registry->script_loan;
  fprintf(stderr,"PLAYER_COURSE_WSCRIPT_STOP reset=%u section=%zu record=%zu error=%d exit=%u\n",script->course_reset_stage,script->course_reset_section,script->course_reset_record,script->course_reset_error,script->course_exit_stage);}
 if(e){struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
  for(size_t i=0;i<grid->descriptor.section_count;i++)if(grid->sections.sections[i].state){
   int32_t group=grid->descriptor.sections[i].group_index;
   if(group>=0&&(size_t)group<grid->descriptor.group_count){struct ssx3_grid_group_state *state=&grid->scheduler.groups[group];
    fprintf(stderr,"PLAYER_COURSE_WORLD_STOP section=%zu name=%s state=%u group=%d state=%u pinned=%u retire=%d renderer=%d\n",i,grid->descriptor.sections[i].name,grid->sections.sections[i].state,group,state->state,state->pinned,state->retire_frame,f->world.render->renderer->frame_number);}
  }
 }
 if(g->course_phase.script&&g->state_service.current==11){int x=ssx3_gameplay_state_cancel_course_phase(g);if(!e)e=x;}
 if(!g->course_phase.script){int x=ssx3_native_gameplay_close_course_input(g);if(!e)e=x;
  x=ssx3_native_gameplay_close_timer(g);if(!e)e=x;}
 if((!rival||e)&&!m->phase_construct.kind){int x=ssx3_player_manager_retire_computers_for_phase(m,0);if(!e)e=x;}
 if(!e&&((rival?(m->computer_count!=1||m->player_count!=2||g->player_borrowers!=loans+1):
                    (m->computer_count||m->player_count!=expected_humans||g->player_borrowers!=loans))||
    m->players[0]!=human||m->humans[0]!=human||m->phase_construct.kind||m->phase_rebuild_stage||m->phase_append_stage))e=EIO;
 if(!rival&&!ssx3_game_services_mode_event(services,saved_event,&matched,&native)&&!e)e=native?native:EIO;
 if(!rival&&!ssx3_game_services_mode_variant(services,saved_variant,&matched,&native)&&!e)e=native?native:EIO;
 if(!e&&multi)fprintf(stderr,"HUD47_MULTI_COURSE_TRANSITION_PASS actual_two_Human_zero_Computer_phase5_Course_ready_pending10_State10_exit_State1_all_real_owner_calls\n");
 if(!e&&!multi&&!rival)fprintf(stderr,"PLAYER_COURSE_COMPUTER_PASS actual_D4E10_event1_nonzero_participant_rebuild typed_ComputerRider_common_owner real_11360_async_load state7_phase5_ready Computer_frame_gate_waits_actual_renderer actual_Course_finish_pending10_CAC90_same_object_loan_transfer_D5230_WScript_Script_Sound_D53F0_pending1_D5440_exit_D47E0_state1_entry component_group_clock_no_enclosing_loop actual_11500_destructor_Human_camera_parent_loans_preserved\n");
 return e;
}
/* Call while the original section8/group33 owners, actor services, script,
 * player, Crowd managers and effect group remain live. The actual section
 * release executes E04CA -> CAA30 and leaves group cleanup to its scheduler. */
static int player_category_retirement_probe(struct player_speech_fixture *f,struct ssx3_grid_object *object,int *accepted)
{
 struct ssx3_grid_world *w=&f->world.parent.grid.world;
 struct ssx3_world_resource_collection *c=w->categories[8];
 struct ssx3_grid_actor_change_queue *q=&f->game.actor_registry->changes;
 struct ssx3_grid_path *path=NULL;size_t index=0;
 if(!c||!c->slots[8]||!q->focus||!accepted||!f->game.dynamic_objects)return ENODATA;
 *accepted=0;
 size_t before=q->focus->state,other=0;
 for(size_t i=0;i<before;i++){uint8_t category=(uint8_t)q->objects[i]->draw.lighting_subject.handle;if(category!=8&&category!=0x80)++other;}
 for(;index<c->count[8];index++){path=c->slots[8][index].object;
  if(path&&path->ready&&path->count&&path->nodes&&path->nodes->registered)break;path=NULL;}
 if(!path||index>UINT32_MAX>>8)return ENODATA;
 uint32_t handle=((uint32_t)index<<8)|8u;struct ssx3_grid_path_node *node=path->nodes;
 if(!category_probe_contains(w->spatial_owner,&node->spatial))return EIO;
 int e=category_probe_native35(&f->world_scripts,handle,0);if(e)return e;
 if(node->registered||category_probe_contains(w->spatial_owner,&node->spatial)||path->hidden_borrowers!=1)return EIO;
 struct ssx3_grid_path *alias=path;
 if(ssx3_grid_path_close(&alias,w->spatial_owner)||alias!=path)return EIO;
 e=category_probe_native35(&f->world_scripts,handle,0);if(e)return e;
 e=category_probe_native35(&f->world_scripts,handle,1);if(e)return e;
 if(!node->registered||!category_probe_contains(w->spatial_owner,&node->spatial)||path->hidden_borrowers)return EIO;
 e=category_probe_native35(&f->world_scripts,handle,0);if(e)return e;
 struct ssx3_grid_object *clone=NULL;
 e=ssx3_grid_dynamic_object_clone(f->game.dynamic_objects,object,&clone);if(e)return e;
 uint32_t clone_handle=clone->draw.lighting_subject.handle;
 e=ssx3_grid_actor_change_enqueue(q,object);if(!e)e=ssx3_grid_actor_change_enqueue(q,clone);
 if(!e&&(q->focus->state!=before+2||!object->query_readers||!clone->query_readers))e=EIO;
 if(!e&&ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,w->spatial_owner)!=EBUSY)e=EIO;
 if(!e&&f->game.course){
  /* D5C6E's Course-side target is explicit. DFD50 must publish kind0's
   * changed course itself, through the actual state-11 entry and snapshot. */
  if(f->game.process->game_mode.selection.course!=0)e=EIO;
  if(!e){f->stage="runtime course preload and release producer";e=ssx3_native_gameplay_preload_transition_course(&f->game,17);}
  if(!e){f->stage="actual course queue retirement";e=ssx3_course_requests_tick(&f->game.course->requests);}
  if(e)fprintf(stderr,"PLAYER_COURSE_RETIRE_ERROR error=%d load_phase=%u select=%u pass=%u scan=%u release=%u completion=%u category=%u stage=%u accepted=%u vm=%zu object=%p mission=%p\n",
   e,f->game.course->loading_phase,f->game.course->requests.select_phase,f->game.course->requests.active_pass,
   f->game.course->requests.scan,f->game.course->requests.release_pending,f->game.course->requests.completion_stage,
   f->game.category_retirement_category,f->game.category_retirement_stage,f->game.section_release_pending,
   f->world_scripts.vm_depth,(void *)f->world_scripts.current_object,(void *)f->world_scripts.mission_current);
  if(!e){
   unsigned descriptor=0;while(descriptor<50&&f->game.course->mapping.section_by_name[descriptor]!=8)++descriptor;
   if(descriptor==50||f->game.course->requests.state[descriptor]!=7||f->game.section_release_pending){
    fprintf(stderr,"PLAYER_COURSE_RETIRE_STATE descriptor=%u state=%u pending=%u\n",descriptor,descriptor<50?f->game.course->requests.state[descriptor]:255,f->game.section_release_pending);e=EIO;
   }
   else *accepted=1;
  }
  if(!e)fprintf(stderr,"PLAYER_COURSE_RETIRE_PASS real_E01A0_release_producer_E04E2_state7_before_CAA30_acknowledged\n");
  if(!e){
   struct ssx3_course_requests *requests=&f->game.course->requests;
   if(requests->transition_state!=2||requests->transition_argument!=1||!requests->transition_caller_active||
      !requests->ready_for_frame||f->game.state_service.current!=11||!f->game.state_service.current_present||
      f->game.state_service.previous!=4||f->game.state_service.phase_pending!=10||
      f->game.state_service.entry_incomplete||f->game.state_service.course_transition_stage||
      f->game.process->game_mode.selection.course!=17||!f->game.process->game_mode.event_selected||
      f->inputs.characters->active_selections[16]!=17)e=EIO;
   int ready=1;if(!e)e=ssx3_native_gameplay_course_transition_ready(&f->game,&ready);
   if(!e&&ready)e=EIO;
   if(!e){f->stage="runtime course activation pending real phase10";e=ssx3_native_gameplay_activate_transition_course(&f->game);}
   if(!e)e=ssx3_course_requests_tick(requests);
   if(!e&&(requests->transition_state!=4||requests->transition_caller_active||requests->ready_for_frame||
           requests->stream_status!=4||f->game.state_service.phase_pending!=10))e=EIO;
   if(!e)fprintf(stderr,"PLAYER_COURSE_TRANSITION_ENTRY_PASS target17_transition7_resolved1 state4_to11 actual_kind0_snapshot phase10_pending activation_waits_no_fabricated_completion\n");
   if(!e){f->stage="actual course phase entry files and retirement";e=player_course_phase_probe(f);}
  }
 }else if(!e)e=ssx3_native_gameplay_release_section(&f->game,8,accepted);
 if(!e&&(!*accepted||q->focus->state!=other||!clone||clone->query_readers||
    ssx3_grid_dynamic_object_find(f->game.dynamic_objects,clone_handle)!=clone||
    !node->registered||!category_probe_contains(w->spatial_owner,&node->spatial)||path->hidden_borrowers))e=EIO;
 /* The same real path and handle can be disabled and restored again before
  * the real section scheduler performs the requested resource retirement. */
 if(!e)e=category_probe_native35(&f->world_scripts,handle,0);
 if(!e&&(node->registered||category_probe_contains(w->spatial_owner,&node->spatial)))e=EIO;
 if(!e)e=category_probe_native35(&f->world_scripts,handle,1);
 if(!e&&(!node->registered||!category_probe_contains(w->spatial_owner,&node->spatial)))e=EIO;
 if(clone){int x=ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,w->spatial_owner);if(!e)e=x;}
 /* Leave one real hidden entry for the actual class-18 destructor to restore. */
 if(!e)e=category_probe_native35(&f->world_scripts,handle,0);
 if(!e&&(node->registered||category_probe_contains(w->spatial_owner,&node->spatial)))e=EIO;
 if(!e)fprintf(stderr,"PLAYER_CATEGORY_RETIRE_PASS native35_real_path_hide_restore full_CAA30_section8_release category8_and_dynamic80_queue_loans spatial_tree_reuse real_class18_owner\n");
 return e;
}
