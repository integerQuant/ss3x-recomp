#include "rendering/scene/grid_crowd2d.h"
#include "rendering/scene/grid_crowd3d.h"
#include "grid/objects/dynamic_object_pool.h"
#include "grid/class4/controller.h"
#include "grid/class4/owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/class4/attachments.h"
#include "grid/motion/spline_instance.h"
#include "grid/effects/surface_effect_manager.h"
#include "player/state/owner.h"
#include "gameplay/hud/draw.h"
#include "gameplay/ui/ui_runtime.h"
#include "gameplay/ui/choice.h"
#include "gameplay/hud/layout.h"
#include "gameplay/hud/notice.h"
#include "grid/world/course_progress.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/world/game_world_parent.h"
#include "gameplay/world/world_section_map.h"
#include "grid/actors/actor_binding.h"
#include "player/spray/game_splash.h"
#include "scripts/player/player_script.h"
#include "player/manager/state3_effect_frame.h"
#include "player/manager/state3_spark_frame.h"
#include "player/presentation/board_trail_frame.h"
#include "services/process/game_loop.h"
#include "frontend/startup/owner.h"
#include "player/manager/state3_pose_frame.h"
#include "player/manager/state3_animation.h"
#include "services/numeric/renderer_numeric.h"
#include "scene/lighting/region.h"
#include "player/manager/preframe24.h"
#include "audio/streams/sound_streams.h"
#include "physics/sound/player_queue.h"
#include "audio/gameplay/sound_startgate.h"
#include "gameplay/views/viewport_effect.h"
#include "gameplay/ui/screen9.h"
#include "gameplay/states/state_transition.h"
#include "gameplay/course/course_input.h"
#include "gameplay/course/course.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "audio/music/countdown_music.h"
#include "audio/gameplay/sound_gameplay_queries.h"
#include "audio/gameplay/sound_gameplay_begin_tail.h"
#include "physics/sound/player_jump.h"
#include "audio/speech/player_entity.h"
#include "audio/gameplay/sound_player_special.h"
#include "audio/sequence/frontend_sequence.h"
#include "audio/music/song.h"
#include "services/numeric/game_random.h"
#include "services/game/game_music.h"
#include "gameplay/session/replay_recording.h"
#include "gameplay/ui/ui_runtime.h"
#include "player/manager/countdown.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/context.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/update.h"
#include "frontend/ui/render.h"
#include "frontend/ui/context_registration.h"
#include "rendering/frames/frame.h"
#include "rendering/startup/process.h"
#include "services/process/process_startup.h"
#include "rendering/commands/command_banks.h"
#include "frontend/ui/first_state_context.h"
#include "scripts/world/process.h"
#include "scripts/runtime/script_course.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* Only the driver is registered with the temporary draw scope. The Source
 * screen9 remains registered once, on its genuine GamePlay UI engine. */
struct state2_draw_driver {struct ssx3_fe_ui_context fe;struct ssx3_ui_context *screen9;};
static void state2_driver_draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 struct state2_draw_driver *d=(void *)base;
 d->screen9->ops->draw(d->screen9,r,banks);
}
static const struct ssx3_ui_context_ops state2_driver_ops={.draw=state2_driver_draw};
static int state2_draw_screen9(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context *screen9,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!g||!g->ui||!screen9||screen9->engine!=g->ui||!screen9->ops||!screen9->ops->draw||
    !g->process||!g->process->startup||!g->process->startup->renderer_process||!r||!banks)return EINVAL;
 struct ssx3_renderer_process *render=g->process->startup->renderer_process;
 if(render->renderer!=r->owner||banks->selected>1)return EINVAL;
 struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
 struct state2_draw_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
 driver.fe.base.ops=&state2_driver_ops;driver.screen9=screen9;
 if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK)return EINVAL;
 size_t before=banks->bank[banks->selected].used;
 int ok=ssx3_ui_engine_draw(&scope,r,banks,&render->view);
 int drew=banks->bank[banks->selected].used>before;
 ssx3_ui_context_unlink(&driver.fe.base);
 if(!ok||g->ui->native_error)return g->ui->native_error?g->ui->native_error:r->native_error?r->native_error:EIO;
 if(!drew)return ENODATA;
 /* Frame rotation starts the recorded bank; the following real frame
  * executes its prior-bank tail before UI resources may retire. */
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;}
 return 0;
}

/* This invokes 1145B0(1) as an explicitly selected Sound component, not
 * a claim that the real Manager counter reached 60. */
static int player_state3_countdown_one_music(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *sound=f->sound;
 struct ssx3_native_game_process_context *p=f->game.process;
 if(!sound||!sound->process||!sound->process->random||!p||!f->game.players||!f->gameplay_hud.hud.hud)return ENODATA;
 /* Real 105150 retirement is the isolated component's input setup. It
  * establishes the genuine empty-sequence predicate; no playlist/song
  * field is forced and original enclosing loader order is unqualified. */
 int retire_error=0;
 if(!ssx3_native_game_audio_stop_music(&sound->game_audio,&retire_error))return retire_error?retire_error:EBUSY;
 if(sound->music.current_sequence||sound->music.playlist_enabled)return EIO;
 fprintf(stderr,"PLAYER_COUNTDOWN_ONE_SETUP actual_105150_previous_music_retirement outer_loader_order_unqualified\n");
 struct ssx3_sound_sequence *old=sound->music.current_sequence;
 int32_t value=sound->music.playlist_enabled&&old?old->last_value:-1;
 int branch=sound->countdown_music_enabled&&(!sound->music.playlist_enabled||value==201||value==1||value==2||value==3);
 int32_t count=f->game.players->source_1c;
 struct ssx3_game_random before=*sound->process->random;
 int consumed=0,e=ssx3_sound_countdown_cue(sound,1,&consumed);
 if(!consumed){
  if(e){int done=0,cleanup=ssx3_sound_state3_begin_cue_cancel(sound,&done);
   if(!done)fprintf(stderr,"PLAYER_COUNTDOWN_ONE_CUE_CANCEL retained=1 error=%d\n",cleanup);}
  return e?e:EBUSY;
 }
 if(!branch){
  if(e)return e;
  if(f->game.players->source_1c!=count)return EIO;
  fprintf(stderr,"PLAYER_COUNTDOWN_ONE_MUSIC_DECLINED actual_1145B0 predicate_music=%u playlist=%u value=%d no_Manager_countdown\n",
   sound->countdown_music_enabled,sound->music.playlist_enabled,value);
  return 0;
 }
 /* Once the cue has been consumed, resume only the actual retained music
  * continuation. Never invoke 1145B0 a second time. */
 if(e==EBUSY&&!sound->countdown_one.error&&sound->countdown_one.stage){
  for(unsigned wait=0;wait<5000&&sound->countdown_one.stage;wait++){
   int completed=0;e=ssx3_sound_countdown_music_one(sound,&completed);
   if(completed||((e&&e!=EBUSY)||sound->countdown_one.error))break;
   int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native)){e=native?native:EIO;break;}
   ssx3_process_callbacks_dispatch(sound->process->callbacks,0);
   e=atomic_load(&sound->process->callbacks->error);if(e)break;
   e=atomic_load(&sound->process->device.tick.error);if(e)break;
   struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
  }
 }
 unsigned published=sound->countdown_one.stage>=10;
 if(e||sound->countdown_one.stage){
  int done=0,x=ssx3_sound_countdown_music_one_abort(sound,&done);
  if(!done)fprintf(stderr,"PLAYER_COUNTDOWN_ONE_ABORT retained=1 error=%d stage=%u\n",x,sound->countdown_one.stage);
  if(published&&done){int native=0;if(!ssx3_native_game_audio_stop_music(&sound->game_audio,&native))
    fprintf(stderr,"PLAYER_COUNTDOWN_ONE_RETIRE retained=1 error=%d\n",native);}
  return e?e:x?x:EBUSY;
 }
 int32_t selected=sound->music.current_song;
 struct ssx3_sound_sequence *sequence=sound->music.current_sequence;
 if(selected<0||(size_t)selected>=sound->music.count||selected>=64||!sequence||!sound->music.entries[selected].song){
  if(sequence){int native=0;if(!ssx3_native_game_audio_stop_music(&sound->game_audio,&native))return native?native:EBUSY;}
  return ENODATA;
 }
 struct ssx3_native_music_entry *entry=&sound->music.entries[selected];
 int category=0,course=p->game_mode.selection.course,event=p->game_mode.selection.event;
 if((event>=6&&event<=8)||(course>=0&&course<=4))category=0;
 else if((event>=9&&event<=11)||(course>=5&&course<=7))category=1;
 else if(course>=8&&course<=10)category=2;else if(course>=11&&course<=13)category=3;else category=4;
 int ok=course>=0&&course<17&&sound->settings.output_mode!=2&&
  (sound->playlist_current&(UINT64_C(1)<<(unsigned)selected))&&sequence->song==entry->song&&
  sequence->loop_effect_phase==2&&sequence->flag_51&&sound->music.active_playlist==0&&
  sound->gameplay_music_previous_song==selected&&sound->startgate_music_sed==entry->song->sed_value&&
  f->game.players->source_1c==count&&memcmp(&before,sound->process->random,sizeof before)!=0;
 if(ok&&sound->settings.values[1].effective>0.0f){
  const char *title=entry->title;uint32_t expected=title&&*title?ssx3_ui_name_id(title):UINT32_C(0xf0000000);
  ok=(uint32_t)f->gameplay_hud.hud.hud->source_3b4==expected;
 }
 unsigned category_match=(unsigned)entry->categories[category],loop_phase=sequence->loop_effect_phase;
 /* 105150 is the actual owner operation for retiring the constructed music
  * sequence and its loop resource. It runs while Sound and HUD still live. */
 int native=0;if(!ssx3_native_game_audio_stop_music(&sound->game_audio,&native))return native?native:EBUSY;
 if(sound->music.current_sequence)return EBUSY;
 fprintf(stderr,"PLAYER_COUNTDOWN_ONE_MUSIC_%s real_1145B0_input1 Source_RNG_song_playlist category=%d category_match=%u loop_effect=%u HUD_event5_if_audible SED_profile_pause_callback real_sequence_retired counter=%d enclosing_order_unqualified\n",
  ok?"PASS":"MISMATCH",category,category_match,loop_phase,count);
 return ok?0:EIO;
}

static int player_state3_startgate_sound(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *sound=f->sound;
 struct ssx3_native_sound_process *p=sound->process;
 struct ssx3_player_manager *players=f->game.players;
 if(!p||!players||!sound->speech.voices||!sound->music.started)return ENODATA;
 if(sound->settings.values[2].requested==0.0f)return ENODATA;
 int32_t song=sound->music.current_song;
 if(song<0||(size_t)song>=sound->music.count||!sound->music.entries[song].song)return ENODATA;
 if((p->speech_schedule.previous_event[0]&0xffffu)==0x20e5u)return EBUSY;
 int queue_found=0,e=ssx3_sound_player_queue_contains(sound,0,0,&queue_found);
 if(e)return e;if(queue_found)return EBUSY; /* Source skips session speech. */
 for(unsigned i=0;i<10;i++)if(sound->speech.timers[i].active&&sound->speech.timers[i].voice==0&&
  sound->speech.timers[i].event==0x20e5)return EBUSY;
 int32_t before_handles[64];int before_modes[64];
 for(unsigned i=0;i<64;i++){before_modes[i]=sound->inherited.monitors[i].mode;before_handles[i]=sound->inherited.monitors[i].handle;}
 uint32_t manager_tick=players->tick;int complete=0;
 for(unsigned wait=0;wait<5000&&!complete;wait++){
  e=ssx3_sound_startgate(sound,&complete);
  if(complete||((e&&e!=EBUSY)||sound->startgate.error))break;
  int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native)){e=native?native:EIO;break;}
  ssx3_process_callbacks_dispatch(p->callbacks,0);
  e=atomic_load(&p->callbacks->error);if(e)break;
  e=atomic_load(&p->device.tick.error);if(e)break;
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 if(e||!complete){int done=0,cleanup=ssx3_sound_startgate_cancel(sound,&done);
  if(!done)fprintf(stderr,"PLAYER_STATE3_STARTGATE_CANCEL retained=1 error=%d\n",cleanup);
  return e?e:cleanup?cleanup:EBUSY;}
 int32_t current=0,round=0,elapsed=0;uint8_t flag_b=0,flag_a=0;
 e=ssx3_game_mode_hud_state(&f->game.process->game_mode,&current,&round,&flag_b,&elapsed,&flag_a);if(e)return e;
 song=sound->music.current_song;
 if(song<0||(size_t)song>=sound->music.count||!sound->music.entries[song].song)return ENODATA;
 if(sound->startgate_marker!=-1||(uint32_t)sound->startgate_tick!=manager_tick||
    sound->startgate_previous_mode!=current||
    !sound->startgate_speech_sent||!sound->countdown_music_enabled||sound->startgate.stage)return EIO;
 int mapped=0,cue98=0,cue94=0;
 for(unsigned i=0;i<10;i++){const struct ssx3_sound_speech_mapping *m=&sound->speech.timers[i];
  if(m->active&&m->voice==0&&m->event==0x20e5&&m->category==10&&!m->entity)mapped=1;}
 for(unsigned i=0;i<64;i++){const struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[i];
  if(m->mode==1&&(m->mode!=before_modes[i]||m->handle!=before_handles[i])&&m->bank_slot==0){
   if(m->instrument==98)cue98=1;if(m->instrument==94)cue94=1;}}
 if(!mapped){fprintf(stderr,"PLAYER_STATE3_STARTGATE_QUALIFICATION_DECLINED actual_1146A0_completed 20E5_mapping_not_admitted cue98=%d cue94=%d\n",cue98,cue94);return ENODATA;} /* Source may genuinely decline. */
 int selected=0,playing=0,finished=0,had_pending=0,voice_slot=-1;int32_t voice_handle=-1;unsigned frames=0;
 uint32_t tick=atomic_load(&p->callbacks->elapsed_ticks);
 for(unsigned wait=0;wait<12000;wait++){
  if((p->speech_schedule.previous_event[0]&0xffffu)==0x20e5u)selected=1;
  for(unsigned i=0;i<16;i++)if(p->speech_schedule.pending[i].active&&
   (p->speech_schedule.pending[i].request.event_id&0xffffu)==0x20e5u)had_pending=1;
  if(voice_slot>=0){struct ssx3_sound_bank_monitor *v=&sound->inherited.monitors[voice_slot];
   if(playing&&(v->mode!=3||v->handle!=voice_handle))finished=1;}
  for(unsigned i=0;i<64;i++){struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[i];
   if(m->mode!=3||!m->stream||m->attachment||m->subject.kind!=SSX3_SOUND_SUBJECT_CATEGORY||
      m->subject.value.category!=10||(m->mode==before_modes[i]&&m->handle==before_handles[i]))continue;
   struct ssx3_audio_track_query_result track={0};e=ssx3_sound_stream_track_query(m->stream,m->handle,&track);if(e)return e;
   if(voice_slot<0){voice_slot=(int)i;voice_handle=m->handle;}
   if((int)i!=voice_slot||m->handle!=voice_handle)continue;
   if(track.state==2&&track.elapsed_ms>0)playing=1;
   if(track.state==3)finished=1;
  }
  if(selected&&playing&&finished&&frames)break;
  int native=0;if(!ssx3_native_file_pump_actor(sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(p->callbacks,0);
  e=atomic_load(&p->callbacks->error);if(e)return e;
  e=atomic_load(&p->device.tick.error);if(e)return e;
  uint32_t now=atomic_load(&p->callbacks->elapsed_ticks);
  if(now!=tick){tick=now;e=ssx3_native_sound_context_update_initial(sound);if(e)return e;++frames;}
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 if(!selected||!playing||!finished||!frames){
  fprintf(stderr,"PLAYER_STATE3_STARTGATE_QUALIFICATION_UNMET actual_1146A0_completed selected=%d pending_seen=%d playing=%d finished=%d sound_frames=%u cue98=%d cue94=%d\n",selected,had_pending,playing,finished,frames,cue98,cue94);
  return ENODATA;
 }
 fprintf(stderr,"PLAYER_STATE3_STARTGATE_SOUND_PASS actual_1146A0 20E5_real_mapping_selector_voice_stream_device_progress_completion normal_sound_frames=%u cue98_monitor=%d cue94_monitor=%d real_queue_empty_branch_music no_fake_countdown\n",frames,cue98,cue94);
 return 0;
}

/* Independent real component caller, after Peer and terrain/physics probes.
 * READY=1 selects the separate authored-menu callback route; default selects
 * the not-yet-ready CAC90 request4 route. These outcomes require distinct
 * process runs: once a real state2 exits, restoring state1 needs another real
 * Course transition, not fixture state writes. */
/* The query-constructor component supplies real owners to the contiguous
 * Manager prefix. Full 10C110 and the later 11E90 passes remain separate. */
static int player_state3_sound_queries(struct player_speech_fixture *f,int *completed)
{
 struct ssx3_native_sound_context *s=f->sound;
 struct ssx3_native_gameplay_state *g=&f->game;
 unsigned borrowers=g->world->effect_setting_borrowers;
 unsigned sound_loans=g->players->sound_start_borrowers;
 struct ssx3_scene_setting_world *settings=g->world->light_settings;
 unsigned query_count=0;
 for(struct ssx3_scene_setting_link *q=settings->queries;q;q=q->next)++query_count;
 float spark_elapsed[2],spark_scale[2];
 for(unsigned i=0;i<2;i++){
  const struct ssx3_particle_curve *c=g->players->humans[i]->physics.effects.spark.board_spark;
  if(!c)return ENODATA;spark_elapsed[i]=c->elapsed;spark_scale[i]=c->scale;
 }
 uint32_t tick=g->players->tick;*completed=0;
 int e=ssx3_sound_gameplay_queries_open(s,g);
 if(!e){unsigned actual=0;
  for(struct ssx3_scene_setting_link *q=settings->queries;q;q=q->next)++actual;
  if(g->world->effect_setting_borrowers!=borrowers||actual!=query_count+6)e=EIO;
 }
 if(!e){
  for(unsigned wait=0;wait<5000&&!*completed;wait++){
   e=ssx3_player_manager_state3_through_spark(g->players,completed);
   if(*completed||(e&&e!=EBUSY)||g->players->state3_spark_frame.error)break;
   int native=0;if(!ssx3_native_file_pump_actor(s->files,&native)){e=native?native:EIO;break;}
   ssx3_process_callbacks_dispatch(s->process->callbacks,0);
   e=atomic_load(&s->process->callbacks->error);if(e)break;
   e=atomic_load(&s->process->device.tick.error);if(e)break;
   struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
  }
  if(!e&&!*completed)e=EBUSY;
 }
 if(!e){
  float step=ssx3_native_original_div_f32(1.0f,ssx3_native_original_i32_f32(g->process->frontend->game_loop->frequency));
  for(unsigned i=0;i<2;i++){
   struct ssx3_player *p=g->players->humans[i];
   float expected=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(step,spark_scale[i]),spark_elapsed[i]);
   if(!ssx3_native_float_equal(p->physics.effects.spark.board_spark->elapsed,expected)){e=EIO;break;}
  }
  if(!e){
   struct ssx3_player *p=g->players->humans[0];
   struct ssx3_player_board_trail *trail=&p->physics.effects.board_trail;
   if(trail->mode!=2||trail->cursor!=0||trail->used!=0||
      !trail->position_written[0][63]||!trail->position_written[1][63]||
      trail->color_bytes_written[1][63]!=15u)e=EIO;
   if(!e)e=ssx3_player_board_trail_frame_mode3(p);
   if(!e&&(trail->mode!=0||trail->cursor!=0||trail->used!=0))e=EIO;
   for(unsigned lane=0;!e&&lane<6;lane++){
    if(!trail->position_written[lane][0]||
       trail->color_bytes_written[lane][0]!=15u||
       trail->color_bytes_written[lane][63]!=15u||
       ((uint8_t *)&trail->colors[lane][0])[3]||
       ((uint8_t *)&trail->colors[lane][63])[3])e=EIO;
   }
   if(!e&&(!trail->position_written[2][63]||!trail->position_written[3][63]||
            !trail->position_written[4][63]||!trail->position_written[5][63]))e=EIO;
  }
  if(!e)fprintf(stderr,"PLAYER_STATE3_TRAIL_INITIALIZED_COPY_PASS real_13B970 reset_mode2 initialized_history_preserved alpha_cleared no_later_Physics_or_Manager_tick\n");
 }
 if(e){fprintf(stderr,"PLAYER_STATE3_SOUND_QUERY_FAILURE error=%d output=%d music=%d/%d mix=%d\n",
   e,s->settings.output_mode,s->spatial_music_kind_5e20,s->spatial_music_value_5e24,s->spatial_mix_index_6014);
  fprintf(stderr,"PLAYER_STATE3_POST_EFFECT_FAILURE post=%u/%u/%d wake=%u/%u/%d spark=%u/%u/%d\n",
   g->players->state3_post_effects.stage,g->players->state3_post_effects.index,g->players->state3_post_effects.error,
   g->players->state3_wake_frame.stage,g->players->state3_wake_frame.index,g->players->state3_wake_frame.error,
   g->players->state3_spark_frame.stage,g->players->state3_spark_frame.index,g->players->state3_spark_frame.error);
  if(g->players->state3_spark_frame.stage)ssx3_player_manager_state3_through_spark_abort(g->players);
 }
 int close=ssx3_sound_gameplay_queries_close(s);if(!e)e=close;
 if(!e){unsigned actual=0;
  for(struct ssx3_scene_setting_link *q=settings->queries;q;q=q->next)++actual;
  if(actual!=query_count)e=EIO;
 }
 if(!e&&(s->gameplay_queries||g->world->effect_setting_borrowers!=borrowers||g->players->tick!=tick||g->players->sound_start_borrowers!=sound_loans))e=EIO;
 if(!e)fprintf(stderr,"PLAYER_STATE3_SOUND_QUERIES_PASS actual_six_170370_initialized_types0_2_1 two_25FF0_13EB20_13A220 music=%d/%d mix=%d output=%d actual_parent_query_links_retired no_10C110_or_full_Manager_frame_claim\n",
  s->spatial_music_kind_5e20,s->spatial_music_value_5e24,s->spatial_mix_index_6014,s->settings.output_mode);
 return e;
}
static int player_state3_sound_startup(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;int e=0,completed=0;
 for(unsigned wait=0;wait<5000&&!completed;wait++){
  e=ssx3_sound_gameplay_queries_start(s,&f->game,&completed);
  if(completed||(e&&e!=EBUSY)||s->gameplay_query_start.error)break;
  int native=0;if(!ssx3_native_file_pump_actor(s->files,&native)){e=native?native:EIO;break;}
  ssx3_process_callbacks_dispatch(s->process->callbacks,0);
  e=atomic_load(&s->process->callbacks->error);if(e)break;
  e=atomic_load(&s->process->device.tick.error);if(e)break;
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 if(!e&&!completed)e=EBUSY;
 if(e){fprintf(stderr,"PLAYER_STATE3_SOUND_STARTUP_FAILURE stage=%u error=%d profile=%d character=%d mask=%llx tail=%u/%d music=%u/%d mode=%d/%d material=%d/%d\n",
  s->gameplay_query_start.stage,e,s->gameplay_query_start.profile_mode,s->gameplay_query_start.character,
  (unsigned long long)s->gameplay_query_start.enabled,s->gameplay_begin_tail.stage,s->gameplay_begin_tail.error,
  s->countdown_one.stage,s->countdown_one.error,f->game.players->humans[0]->physics.mode,f->game.players->humans[1]->physics.mode,
  f->game.players->humans[0]->surface_material_index,f->game.players->humans[1]->surface_material_index);
  if(s->gameplay_query_start.stage)ssx3_sound_gameplay_queries_abort_start(s);
 }
 if(!e)fprintf(stderr,"PLAYER_STATE3_SOUND_STARTUP_PASS actual_10C110 real_profile_mode_playlist_music_six_queries_World_monitor_Player_speech_owners output=%d outer_CC990_order_unqualified\n",s->settings.output_mode);
 return e;
}
static unsigned state3_gameplay_monitors(const struct ssx3_native_sound_context *s)
{
 unsigned count=0;
 for(unsigned i=0;i<64;i++){
  const struct ssx3_sound_bank_monitor *m=&s->inherited.monitors[i];
  ssx3_sound_monitor_method f=m->frame_control.invoke;
  if(m->mode&&(f==ssx3_sound_gameplay_monitor_ret||f==ssx3_sound_gameplay_ground_monitor||
     f==ssx3_sound_gameplay_surface_monitor||f==ssx3_sound_gameplay_mode_monitor||
     f==ssx3_sound_gameplay_edge_monitor||f==ssx3_sound_gameplay_loop_51||f==ssx3_sound_gameplay_loop_52))++count;
 }
 return count;
}
static int player_state3_sound_live_monitors(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;
 unsigned before=state3_gameplay_monitors(s);
 /* Actual 806B9 -> FFF60 component argument, including its real pause
  * selector. This component does not advance a Manager or device clock. */
 uint32_t bits=UINT32_C(0x3ca3d70a);float elapsed;memcpy(&elapsed,&bits,4);
 if(s->monitor_pause_selector)elapsed=0.0f;
 int e=ssx3_sound_inherited_update_monitors(&s->inherited,elapsed);
 if(e){unsigned i=s->inherited.monitor_update_cursor;
  const struct ssx3_sound_bank_monitor *m=i<64?&s->inherited.monitors[i]:NULL;
  float vanish=0.0f;if(m)memcpy(&vanish,&m->vanish,4);
  fprintf(stderr,"PLAYER_STATE3_SOUND_LIVE_FAILURE error=%d monitor=%u instrument=%d before=%u after=%u callback_done=%u spatial_phase=%u distance=%g vanish=%g enabled=%u\n",e,i,m?m->instrument:-1,before,state3_gameplay_monitors(s),s->inherited.monitor_callback_done,s->inherited.spatial_phase,(double)s->inherited.spatial_distance,(double)vanish,m?m->enabled:0);return e;}
 unsigned after=state3_gameplay_monitors(s);
 if(before!=6||after!=6||s->monitor_pause_selector||s->inherited.monitor_update_active)return EIO;
 fprintf(stderr,"PLAYER_STATE3_SOUND_LIVE_PASS actual_FFF60_component six_live_Player_callbacks curves_factor_spatial_real_backend no_outer_Sound_or_Manager_frame_claim\n");
 return 0;
}
/* 116060 is the actual 10C2F0 component before query retirement. It
 * retires the persistent callbacks created by this selected startup scope. */
static int player_state3_sound_retire(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;int e=0,completed=0;
 unsigned before=state3_gameplay_monitors(s),loans=s->process->player_borrowers;
 for(unsigned wait=0;wait<5000&&!completed;wait++){
  e=ssx3_sound_gameplay_reset(s,&completed);
  if(completed||(e&&e!=EBUSY)||s->gameplay_reset.error)break;
  int native=0;if(!ssx3_native_file_pump_actor(s->files,&native)){e=native?native:EIO;break;}
  ssx3_process_callbacks_dispatch(s->process->callbacks,0);
  e=atomic_load(&s->process->callbacks->error);if(e)break;
  e=atomic_load(&s->process->device.tick.error);if(e)break;
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 if(!e&&!completed)e=EBUSY;
 if(e){fprintf(stderr,"PLAYER_STATE3_SOUND_RETIRE_FAILURE stage=%u error=%d monitors=%u\n",s->gameplay_reset.stage,e,state3_gameplay_monitors(s));
  int consumed=0;ssx3_sound_gameplay_reset_abort(s,&consumed);
 }
 if(!e&&(state3_gameplay_monitors(s)||s->gameplay_reset.stage||s->process->player_borrowers!=loans))e=EIO;
 if(!e)fprintf(stderr,"PLAYER_STATE3_SOUND_RETIRE_PASS real_116060 callbacks_before=%u after=0 Sound_loan_retired before_query_close no_full_10C2F0_claim\n",before);
 return e;
}
/* Selector 4: deliberately supplied Physics and material inputs to the real
 * loaded Human Players and their existing Sound owners. No game frame or
 * device tick is manufactured. 115FA0 needs a loaded non-Human and is not
 * qualified by this two-Human fixture. */
static struct ssx3_sound_bank_monitor *state3_rider_monitor(struct ssx3_native_sound_context *s,
 struct ssx3_player *p,ssx3_sound_monitor_method method)
{
 struct ssx3_sound_bank_monitor *found=NULL;
 for(unsigned i=0;i<64;i++){
  struct ssx3_sound_bank_monitor *m=&s->inherited.monitors[i];
  if(m->mode&&m->frame_control.invoke==method&&m->subject.kind==SSX3_SOUND_SUBJECT_PLAYER&&m->subject.value.player==p){
   if(found)return NULL;found=m;
  }
 }
 return found;
}
static unsigned state3_rider_same_cell,state3_rider_moved_cell;
static int state3_rider_invoke(struct ssx3_native_sound_context *s,struct ssx3_player *p,
 ssx3_sound_monitor_method method,int class_changed,int32_t instrument)
{
 struct ssx3_sound_bank_monitor *m=state3_rider_monitor(s,p,method);if(!m)return ENODATA;
 struct ssx3_sound_monitor_callback_result r=method(s,m,0.02f);
 if(r.native_error)return r.native_error;if(!r.completed)return EBUSY;
 struct ssx3_sound_bank_monitor *after=state3_rider_monitor(s,p,method);
 if(!after)return ENODATA;
 if(class_changed){
  if(after->instrument!=instrument||after->handle<0||m->volume!=0||m->center_scale!=64)return EIO;
  if(after==m)++state3_rider_same_cell;
  else {if(m->mode||after->center_scale!=0x8000u)return EIO;++state3_rider_moved_cell;}
 }
 return 0;
}
static int player_state3_rider_callbacks(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_player *p=f->game.players->humans[0];
 if(!s||!p||!s->inherited.monitors||state3_gameplay_monitors(s)!=6)return ENODATA;
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);if(!entity)return ENODATA;
 struct ssx3_sound_context *context=&s->inherited.context;
 if(context->depth!=-1||s->inherited.monitor_update_active||s->rider_monitor.stage)return EBUSY;
 int32_t old_mode=p->physics.mode,old_material=p->surface_material_index,old_override=s->player_surface_override;
 float old_turn=p->ground_sound_turn_720,old_side=p->ground_sound_side_724,old_pressure=p->ground_sound_pressure_728;
 float old_speed=p->vertical_speed,old_contact=p->contact_elapsed_4d0;
 int e=0,pushed=0;const char *stage="inputs";
 state3_rider_same_cell=state3_rider_moved_cell=0;
 p->ground_sound_turn_720=0.0f;p->ground_sound_side_724=0.0f;p->ground_sound_pressure_728=0.0f;
 p->vertical_speed=0.0f;p->contact_elapsed_4d0=-1.0f;
 /* 1151A0: mode 0 reaches the first 1103B0 point, all other modes use
  * the original zero-volume/64 defaults. This does not duplicate curves. */
 stage="ground modes";
 for(int mode=0;mode<6&&!e;mode++){
  p->physics.mode=mode;
  e=state3_rider_invoke(s,p,ssx3_sound_gameplay_ground_monitor,0,0);if(e)break;
  struct ssx3_sound_bank_monitor *m=state3_rider_monitor(s,p,ssx3_sound_gameplay_ground_monitor);
  if(!m||m->volume!=0||m->center_scale!=(mode==0?4096u:64u))e=EIO;
 }
 /* Material indices 0,2,1,4,7 map through 1100B0 to classes 0,1,2,3,7.
  * Each replacement itself publishes the cached class; no test writes it. */
 stage="material replacement";p->physics.mode=3;
 static const int32_t material[]={0,2,1,4,7};
 static const int32_t classes[]={0,1,2,3,7};
 for(unsigned i=0;i<sizeof material/sizeof material[0]&&!e;i++){
  p->surface_material_index=material[i];
  if(ssx3_sound_player_surface_class(s,p)!=classes[i]){e=EIO;break;}
  int surface_changed=p->ground_sound_surface_738!=classes[i];
  int edge_changed=p->ground_sound_surface_73c!=classes[i];
  e=state3_rider_invoke(s,p,ssx3_sound_gameplay_surface_monitor,surface_changed,classes[i]*8+4);
  if(!e)e=state3_rider_invoke(s,p,ssx3_sound_gameplay_edge_monitor,edge_changed,classes[i]*8+3);
  if(!e&&(p->ground_sound_surface_738!=classes[i]||p->ground_sound_surface_73c!=classes[i]))e=EIO;
  /* The next genuine callback takes the alternate calculator for this same
   * material. Curves read the actual mutable process cells. */
  if(!e)e=state3_rider_invoke(s,p,ssx3_sound_gameplay_surface_monitor,0,0);
  if(!e)e=state3_rider_invoke(s,p,ssx3_sound_gameplay_edge_monitor,0,0);
 }
 stage="surface physics modes";
 for(int mode=0;mode<6&&!e;mode++){
  p->physics.mode=mode;p->surface_material_index=7;s->player_surface_override=7;
  int32_t old_surface=p->ground_sound_surface_738,old_edge=p->ground_sound_surface_73c;
  int change_surface=mode!=1&&mode!=5&&old_surface!=7;
  int change_edge=mode!=1&&mode!=5&&old_edge!=7;
  e=state3_rider_invoke(s,p,ssx3_sound_gameplay_surface_monitor,change_surface,7*8+4);
  if(!e)e=state3_rider_invoke(s,p,ssx3_sound_gameplay_edge_monitor,change_edge,7*8+3);
  if(e)break;
  if(mode==1||mode==5){
   int32_t expect_surface=(uint32_t)old_surface-4u<5u?9:old_surface;
   int32_t expect_edge=(uint32_t)old_edge-4u<5u?9:old_edge;
   if(p->ground_sound_surface_738!=expect_surface||p->ground_sound_surface_73c!=expect_edge)e=EIO;
  }else if(p->ground_sound_surface_738!=7||p->ground_sound_surface_73c!=7)e=EIO;
  if(!e&&mode==2){
   struct ssx3_sound_bank_monitor *a=state3_rider_monitor(s,p,ssx3_sound_gameplay_surface_monitor);
   struct ssx3_sound_bank_monitor *b=state3_rider_monitor(s,p,ssx3_sound_gameplay_edge_monitor);
   if(!a||!b||a->volume||b->volume)e=EIO;
  }
 }
 /* Establish actual class 0 through the real callbacks. The following full
  * FFF60 component changes to class 1 with all context frames occupied. */
 stage="capacity setup";p->physics.mode=3;p->surface_material_index=0;
 if(!e)e=state3_rider_invoke(s,p,ssx3_sound_gameplay_surface_monitor,p->ground_sound_surface_738!=0,4);
 if(!e)e=state3_rider_invoke(s,p,ssx3_sound_gameplay_edge_monitor,p->ground_sound_surface_73c!=0,3);
 struct ssx3_sound_bank_monitor *target=state3_rider_monitor(s,p,ssx3_sound_gameplay_surface_monitor);
 struct ssx3_sound_bank_monitor *edge_target=state3_rider_monitor(s,p,ssx3_sound_gameplay_edge_monitor);
 ssx3_sound_monitor_method target_method=ssx3_sound_gameplay_surface_monitor;
 /* Both cached classes become stale. Original FFF60 visits physical cells;
  * prior real replacements may have put either callback first. */
 if(target&&edge_target&&edge_target<target){target=edge_target;target_method=ssx3_sound_gameplay_edge_monitor;}
 size_t loans_before=0,loans_after=0;unsigned sound_loans=s->process->player_borrowers;
 if(!e&&(!target||!edge_target))e=ENODATA;
 if(!e)e=ssx3_speech_player_entity_outstanding(entity,&loans_before);
 while(!e&&context->depth<3){e=ssx3_sound_context_push(context);if(!e)++pushed;}
 if(!e){
  p->surface_material_index=2;stage="capacity refusal";
  /* Supply the Original distance-enable input for this negative component.
   * Spatial updates were exercised with it enabled above; this isolates the
   * Rider constructor's capacity refusal from an independent FE9D0 restart.
   * No successful Sound frame is claimed for this failed attempt. */
  uint8_t spatial_enabled=s->inherited.monitor_flags[1];s->inherited.monitor_flags[1]=0;
  int refusal=ssx3_sound_inherited_update_monitors(&s->inherited,0.02f);
  s->inherited.monitor_flags[1]=spatial_enabled;
  if(refusal!=EINVAL||s->rider_monitor.stage!=2||s->rider_monitor.player!=p||
     s->rider_monitor.entity!=entity||s->rider_monitor.monitor!=target||
     s->rider_monitor.method!=target_method||!s->rider_monitor.launch.active||
     s->inherited.monitor_callback.invoke!=target_method||
     s->process->player_borrowers!=sound_loans+1){
   fprintf(stderr,"PLAYER_RIDER_CAPACITY_STATE refusal=%d stage=%u method_match=%d target_match=%d descriptor_match=%d loan=%u/%u cursor=%u spatial=%u\n",
    refusal,s->rider_monitor.stage,s->rider_monitor.method==target_method,s->rider_monitor.monitor==target,
    s->inherited.monitor_callback.invoke==target_method,s->process->player_borrowers,sound_loans,s->inherited.monitor_update_cursor,s->inherited.spatial_phase);
   e=refusal?refusal:EIO;
  }
  if(!e){e=ssx3_speech_player_entity_outstanding(entity,&loans_after);if(!e&&loans_after!=loans_before+1)e=EIO;}
 }
 if(s->rider_monitor.stage){
  int consumed=0,abort_error=ssx3_sound_gameplay_abort_monitor(s,p,&consumed);
  if(!consumed||abort_error!=EINVAL){if(!e)e=abort_error?abort_error:EIO;}
  if(!e&&(s->rider_monitor.stage||s->process->player_borrowers!=sound_loans))e=EIO;
  if(!e){e=ssx3_speech_player_entity_outstanding(entity,&loans_after);if(!e&&loans_after+1!=loans_before)e=EIO;}
 }
 while(pushed){int x=ssx3_sound_context_pop(context);if(x){if(!e)e=x;break;}--pushed;}
 /* The failed update stays cancelled until real 116060 retirement; it
  * must not be resumed as a completed Source callback or Sound frame. */
 if(!e&&(!s->inherited.monitor_update_aborted||!state3_rider_same_cell))e=EIO;
 if(!e&&ssx3_sound_inherited_update_monitors(&s->inherited,0.02f)!=ECANCELED)e=EIO;
 p->physics.mode=old_mode;p->surface_material_index=old_material;s->player_surface_override=old_override;
 p->ground_sound_turn_720=old_turn;p->ground_sound_side_724=old_side;p->ground_sound_pressure_728=old_pressure;
 p->vertical_speed=old_speed;p->contact_elapsed_4d0=old_contact;
 if(e){fprintf(stderr,"PLAYER_STATE3_RIDER_COMPONENT_FAILURE stage=%s error=%d rider_stage=%u context=%d\n",stage,e,s->rider_monitor.stage,context->depth);return e;}
 /* Retire actual changed callbacks and queries, then reopen 10C110 so later
  * enclosing State3 continues with the six original startup monitors. */
 e=player_state3_sound_retire(f);
 if(!e)e=ssx3_sound_gameplay_queries_close(s);
 if(!e)e=player_state3_sound_startup(f);
 if(!e&&(state3_gameplay_monitors(s)!=6||s->inherited.monitor_update_aborted))e=EIO;
 if(!e)fprintf(stderr,"PLAYER_STATE3_RIDER_COMPONENT_PASS explicit_Physics_material_inputs Human_modes0_5 classes0_1_2_3_7 same_cell_FE8B0 capacity_abort 116060_query_retire_10C110_reopen no_natural_frames nonHuman_115FA0_unqualified same_cell=%u moved_cell=%u\n",state3_rider_same_cell,state3_rider_moved_cell);
 return e;
}

/* The original 75 archive, its Script sound bank, live GameModule owners,
 * actual scheduler dispatch and periodic audio actor provide this join. */
static int player_state3_authored_sound_frame(struct player_speech_fixture *f)
{
 struct ssx3_native_script_runtime *r=f->script_owner;struct ssx3_native_sound_context *sound=f->sound;
 struct ssx3_native_script_context *context=NULL;struct ssx3_native_owned_archive *archive=NULL;
 struct ssx3_player_script *entered_player=NULL;
 struct ssx3_script_archive_publication *publication=NULL;struct ssx3_ui_file file={0};
 struct ssx3_script_selection_services selection={f->game.players,f->inputs.characters,f->inputs.service_data,f->world.render,sound};
 const char *natural_site="setup";uint32_t natural_count=UINT32_MAX,natural_kind=UINT32_MAX;
 unsigned runs=0,seen_event=0,seen_event_end=0,seen_music_pending=0,sound_frames=0;
 int32_t key=75;int native=0,error=0,pending=0;uint32_t start_tick=0,tick=0;int timer_slot=-1;
 struct ssx3_sound_clock_entry published_music_timer={0};
 const char *pulse_scope=getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23");
 int pulse_check=pulse_scope&&!strcmp(pulse_scope,"1");
 struct ssx3_sound_sequence *pulse_sequence=NULL;int32_t pulse_song=-1;int pulse_consumer=0,pulse_fade=0;
 const char *fade_scope=getenv("SSX3_NATIVE_TEST_AUDIO46_FADE");
 int fade_check=fade_scope&&!strcmp(fade_scope,"1");
 int32_t pulse_stream=-1;int pulse_gain_changed=0;
 struct ssx3_native_music_voice_gain_snapshot pulse_before={0},pulse_ramp={0},pulse_after={0};
 if(fade_check&&!pulse_check)return EINVAL;
 if(!r||!r->archives||!r->archives->records.storage||!r->course.sounds||!f->inputs.animation_assets||
    !sound||sound->gameplay_music_state_601c!=6||!f->game.replay||!f->game.players||
    f->game.state_service.entry_incomplete||!sound->inherited.clock.actor)return ENODATA;
 /* F8879/F6AC0 reserve ten Script effects starting at16; music loop12
  * must stay outside every numbered archive allocation. */
 if(r->course.sounds->count!=10)return EIO;
 if(f->transition_context)return EBUSY;
 if(!ssx3_ui_xsh_file_load(&file,sound->files,"data/scripts/scdat.big|data/scripts/00000075.big",*f->live_priority))return file.result.native_error?file.result.native_error:EIO;
 error=ssx3_native_owned_archive_open(&archive,&file.bytes,file.size);if(error)goto done;
 if(!ssx3_ui_file_close(&file,sound->files,*f->live_priority)){error=EIO;goto done;}
 if(!ssx3_script_archive_publication_open(&publication,archive,"00000075.big",f->inputs.animation_assets,
    &key,r->course.sounds,&r->index,&r->archives->records,&native)){error=native?native:EIO;goto done;}
 if(!ssx3_script_archive_publication_continue(publication,&native)){error=native?native:EIO;goto done;}
 const int32_t roles[3]={0,-1,-1};
 if(!ssx3_native_script_prepare_loaded(r,f->game.players,75,roles,&context,&native)||
    !ssx3_native_script_start_loaded(r,context,0,0,0,&native)){error=native?native:EIO;goto done;}
 if(!context||!context->task||context->task->scope_count<=4){error=ENODATA;goto done;}
 error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)goto done;
 start_tick=sound->inherited.clock.ticks;
 for(unsigned i=0;i<48;i++){struct ssx3_sound_clock_entry *entry=&sound->inherited.clock.entries[i];
  if(entry->active&&entry->payload_owner==sound&&entry->payload[0]==3&&entry->payload[1]==1){error=EBUSY;break;}}
 if(sound->spatial_music_flag_5e2d)error=EBUSY;
 {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(!error)error=unlock;}
 if(error)goto done;
 if(pulse_check){
  pulse_sequence=sound->music.current_sequence;
  pulse_fade=sound->music.playlist_enabled&&pulse_sequence;
  if(fade_check){
   natural_site="pulse23_prior_sequence";
   if(!pulse_fade||pulse_sequence->flag_48){error=ENODATA;goto done;}
   double ready_deadline=active_draw_time()+10.0;
   for(;;){
    natural_site="pulse23_ready_pump";int n=0;
    if(!ssx3_native_file_pump_actor(sound->files,&n)){error=n?n:EIO;goto done;}
    ssx3_process_callbacks_dispatch(sound->process->callbacks,0);
    error=atomic_load(&sound->process->callbacks->error);if(error)goto done;
    error=atomic_load(&sound->process->device.tick.error);if(error)goto done;
    if(sound->music.current_sequence!=pulse_sequence||pulse_sequence->flag_48){error=EIO;goto done;}
    natural_site="pulse23_prior_stream";
    error=ssx3_native_sound_sequence_primary_stream(sound->process->sequence_players,&pulse_stream);
    if(!error)error=ssx3_audio_stream_live_gain(sound->process->device.stream_registry,pulse_stream,&pulse_before);
    if(!error&&pulse_before.playing&&pulse_before.configured&&!pulse_before.pending&&
       pulse_before.volume_q16>0&&pulse_before.amplitude>0.0f&&!pulse_before.step)break;
    if(error&&error!=ENODATA&&error!=EBUSY)goto done;
    error=0;
    if(active_draw_time()>ready_deadline){error=ETIMEDOUT;goto done;}
    struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){error=errno;goto done;}
   }
  }
  if(sound->settings.output_mode!=0&&sound->settings.output_mode!=1&&sound->settings.output_mode!=3){error=ENODATA;goto done;}
 }
 /* Runtime frame supplies the real scoped services/selection and executes
  * every selected authored scope; it is not a direct handler invocation. */
 if(!ssx3_native_script_runtime_frame(r,&selection,&native)){natural_site="runtime_frame";error=native?native:EIO;goto done;}
 {struct ssx3_native_script_task_scope *first=&context->task->scopes[0];
  if(!first->ready||!first->values.observer){error=ENODATA;goto done;}
  struct ssx3_player_script *player_script=(void *)((char *)first->values.observer-
   offsetof(struct ssx3_player_script,handler));
  entered_player=player_script;
  if(player_script->player!=f->game.players->humans[0]||!player_script->lifecycle||!player_script->motion||
     !player_script->scope_entity||player_script->entry_stage!=6){error=EIO;goto done;}
  fprintf(stderr,"PLAYER_SCRIPT75_PLAYER_OWNER_PASS real_scope_Player_Human0 lifecycle_motion_speech_retained entry6\n");
 }
 error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)goto done;
 for(unsigned i=0;i<48;i++){struct ssx3_sound_clock_entry *entry=&sound->inherited.clock.entries[i];
  if(entry->active&&entry->payload_owner==sound&&entry->target==sound&&entry->selector==3000&&entry->payload[0]==3&&entry->payload[1]==1){timer_slot=(int)i;published_music_timer=*entry;break;}}
 {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(!error)error=unlock;}
 if(error)goto done;if(timer_slot<0){error=ENODATA;goto done;}
 if(fade_check){
  int32_t selected=-1;natural_site="pulse23_ramp";
  error=ssx3_native_sound_sequence_primary_stream(sound->process->sequence_players,&selected);if(error)goto done;
  if(selected!=pulse_stream){error=EIO;goto done;}
  error=ssx3_audio_stream_live_gain(sound->process->device.stream_registry,pulse_stream,&pulse_ramp);if(error)goto done;
  if(pulse_ramp.handle!=pulse_before.handle||!pulse_ramp.playing||pulse_ramp.target!=0||
     pulse_ramp.step!=-(pulse_before.volume_q16/100)||pulse_ramp.step>=0||pulse_ramp.volume_q16>pulse_before.volume_q16){error=EIO;goto done;}
 }
 if(pulse_check){pulse_song=sound->music.current_song;
  if((pulse_fade&&!pulse_sequence->flag_48)||pulse_song<0||(size_t)pulse_song>=sound->music.count||
     !(sound->playlist_current&(UINT64_C(1)<<(unsigned)pulse_song))){error=EIO;goto done;}
 }
 struct ssx3_native_script_four_channel *four=r->observers.embedded?&r->observers.embedded->four_channel:NULL;
 if(!four||!four->flags[0]||!four->sound_resource||!four->sound_resource->ready||
    four->sound_resource->effect_id<0||(size_t)four->sound_resource->effect_id>=sound->inherited.effects.count){error=EIO;goto done;}
 if(four->sound_resource->effect_id<16||four->sound_resource->effect_id>=26){error=EIO;goto done;}
 int effect=0;for(unsigned i=0;i<4;i++)if(four->selectors[i][0]>=0){struct ssx3_sound_bank_monitor *monitor=NULL;
  error=ssx3_sound_inherited_find_monitor(&sound->inherited,1,four->selectors[i][0],&monitor);if(error)goto done;
  if(monitor&&monitor->bank_slot==sound->inherited.effects.states[four->sound_resource->effect_id].bank_slot)effect=1;}
 if(!effect){error=EIO;goto done;}
 /* F3C50/FDA20 retain the bank as a pointer into this actual archive.
  * Verify both metadata and decoder boundaries while the audio actor owns
  * the bank; an independent file-sized bank must not inherit its suffix. */
 const uint8_t *truncated_speech=NULL;size_t truncated_bytes=0,truncated_frames=0;
 natural_site="bank_backing_lock";error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)goto done;
 {struct ssx3_script_sound_effect *entry=&sound->inherited.effects.states[four->sound_resource->effect_id];
  struct ssx3_script_sound_registry *registry=sound->inherited.effects.banks;
  const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(archive);
  struct ssx3_script_sound_bank *bank=NULL;
  if(!registry||entry->bank_slot<0||(size_t)entry->bank_slot>=registry->capacity||!entry->source||!root)error=EIO;
  else bank=registry->slots[entry->bank_slot].bank;
  if(!error&&(!bank||bank->archive!=archive||bank->bytes!=entry->source->bytes||
     bank->bytes_count!=entry->source->size||bank->sample_backing_count<=bank->bytes_count||
     bank->bytes+bank->sample_backing_count!=root->bytes+root->size))error=EIO;
  if(!error){int n=0;struct ssx3_script_sound_instrument *instrument=ssx3_script_sound_bank_instrument(bank,0,&n);
   if(!instrument||n||!instrument->ranges.count)error=n?n:EIO;
   else {struct ssx3_audio_sample_description *sample=&instrument->ranges.layers[0].sample;
    struct ssx3_script_sound_bank standalone=*bank;
    standalone.archive=NULL;standalone.sample_backing_count=standalone.bytes_count;
    if(sample->codec!=4||sample->version!=3||sample->channels!=2||sample->frames!=71424||
       sample->channel[1]<bank->bytes||(size_t)(sample->channel[1]-bank->bytes)>=bank->bytes_count||
       ssx3_script_sound_bank_sample_backing(&standalone)!=standalone.bytes_count)error=EIO;
    else {truncated_speech=sample->channel[1];truncated_bytes=bank->bytes_count-(size_t)(truncated_speech-bank->bytes);truncated_frames=sample->frames;}}

  }
  int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(!error)error=unlock;
 }
 if(error){natural_site="bank_backing";goto done;}
 /* The complete leaf has the final marker but no next-frame preload.
  * Removing the marker or asking for another frame must still fail. */
 for(unsigned boundary=0;boundary<3;boundary++){
  struct ssx3_native_microtalk_channel *decoder=calloc(1,sizeof *decoder);float samples[432];size_t total=0;
  if(!decoder){error=ENOMEM;goto done;}
  size_t frames=truncated_frames+(boundary==2?432:0);
  int e=ssx3_native_microtalk_sample_open(decoder,truncated_speech,truncated_bytes-(boundary==1),frames,3);
  while(!e&&total<frames){size_t got=0;e=ssx3_native_microtalk_channel_pull(decoder,samples,173,&got);total+=got;if(!e&&!got){e=EIO;break;}}
  if(boundary?(e!=ENODATA||total!=71280):(e||total!=frames||decoder->next!=decoder->end))error=EIO;
  free(decoder);if(error){natural_site="standalone_decoder_boundary";goto done;}
 }
 /* Continue this same authored task at most once for each delivered real
  * 60 Hz scheduler tick. Sound's independent 3000/10 ms clock and file
  * requests run concurrently; no task time or completion is synthesized. */
 int effect_id=four->sound_resource->effect_id;
 struct ssx3_native_script_task *task=context->task;
 unsigned race_positive_observed=0,race_timer_observed=0,timing_snapshot=0,timing_retired=0;
 uint32_t timing_elapsed=0,timing_duration=0;
 double deadline=active_draw_time()+30.0;
 uint32_t source_tick=atomic_load(&sound->process->callbacks->elapsed_ticks);
 struct ssx3_player *surface_player=f->game.players->players[0];
 if(!surface_player){error=ENODATA;goto done;}
 int32_t surface_key=surface_player->surface_patch_key;
 int32_t surface_before=sound->spatial_music_count_5b8c;
 int32_t surface_kind=surface_player->surface_kind;
 int surface_changed=surface_key!=-1&&(uint8_t)surface_key!=(uint8_t)surface_before;
 while(runs<2||pending||sound->source_update_active){
  natural_site="file_pump";int n=0;if(!ssx3_native_file_pump_actor(sound->files,&n)){error=n?n:EIO;goto done;}
  ssx3_process_callbacks_dispatch(sound->process->callbacks,0);
  natural_site="callback_error";error=atomic_load(&sound->process->callbacks->error);if(error)goto done;
  natural_site="audio_tick_error";error=atomic_load(&sound->process->device.tick.error);if(error)goto done;
  natural_site="clock_snapshot_lock";error=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(error)goto done;
  tick=sound->inherited.clock.ticks;
  pending=sound->spatial_music_flag_5e2d||sound->script_music.consuming;
  if(sound->spatial_music_flag_5e2d&&sound->script_music.pending_code==3)seen_music_pending=1;
  if(timer_slot>=0&&sound->script_music.pending_code==3){
   const struct ssx3_sound_clock_entry *entry=&sound->inherited.clock.entries[timer_slot];
   if(!entry->active||entry->callback!=published_music_timer.callback||entry->target!=published_music_timer.target||
      entry->payload_owner!=published_music_timer.payload_owner||entry->selector!=published_music_timer.selector||
      memcmp(entry->payload,published_music_timer.payload,sizeof entry->payload))seen_music_pending=1;
  }
  {int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(unlock){error=unlock;goto done;}}
  if(pulse_check&&runs==1&&!context->started&&pulse_consumer){
   natural_site="restart";if(!ssx3_native_script_start_loaded(r,context,0,0,0,&native)){error=native?native:EIO;goto done;}
  }
  uint32_t now=atomic_load(&sound->process->callbacks->elapsed_ticks);
  if(now!=source_tick){source_tick=now;
   /* A suspended 10BEB0 is still the prior Source frame. Resume it
    * before admitting another Script frame; missed ticks are not replayed. */
   if(!sound->source_update_active&&runs<2&&context->started){
    if(task->scheduled_time>=270.0f&&surface_player->metrics&&surface_player->metrics->hud&&surface_player->metrics->hud_count>6){
     struct ssx3_rider_hud_effect *hud=&surface_player->metrics->hud[6];
     if(hud->timing_initialized){memcpy(&timing_elapsed,&hud->elapsed,4);memcpy(&timing_duration,&hud->duration,4);timing_snapshot=1;}
    }
    if(!ssx3_native_script_runtime_frame(r,&selection,&native)){natural_site="runtime_frame";error=native?native:EIO;goto done;}
    if(context->started&&task->scope_count>4&&task->scopes[4].ready){
     struct ssx3_native_script_value_view values[5];
     natural_site="scope_values";error=ssx3_native_script_scope_read_values(&task->scopes[4].values,values,5);if(error)goto done;
     natural_kind=values[3].kind;natural_count=values[3].current.count;
     if(values[3].kind!=1){natural_site="event_kind";error=EIO;goto done;}
     if(values[3].current.count)seen_event|=1u<<runs;
     else if(seen_event&(1u<<runs)){
      if(task->scheduled_time<194.0f||four->selectors[0][0]>=0){natural_site="event_end";error=EIO;goto done;}
      seen_event_end|=1u<<runs;
     }
    }
    if(!context->started){
     struct ssx3_rider_hud_effect *hud=surface_player->metrics&&surface_player->metrics->hud&&surface_player->metrics->hud_count>6?&surface_player->metrics->hud[6]:NULL;
     uint32_t elapsed_bits=0,duration_bits=0;
     if(hud){memcpy(&elapsed_bits,&hud->elapsed,4);memcpy(&duration_bits,&hud->duration,4);}
     if(!timing_snapshot||!hud||hud->kind!=52||!hud->timing_initialized||
        elapsed_bits!=timing_elapsed||duration_bits!=timing_duration){natural_site="hud_reset_timing";error=EIO;goto done;}
     timing_retired|=1u<<runs;timing_snapshot=0;
     if(context->task!=task||context->source_state!=2||task->scheduled_state||
        entered_player->entry_stage||entered_player->scope_entity||entered_player->lifecycle||entered_player->motion||
        four->sound||four->sound_resource||four->launch_active||!(seen_event_end&(1u<<runs))){natural_site="natural_retire";error=EIO;goto done;}
     ++runs;
     if(runs<2&&(!pulse_check||pulse_consumer)){
      /* Restart the same naturally completed task through its real context;
       * the next delivered scheduler tick executes the new initialization. */
      natural_site="restart";if(!ssx3_native_script_start_loaded(r,context,0,0,0,&native)){error=native?native:EIO;goto done;}
     }
    }
   }
   if(fade_check&&!pulse_gain_changed&&!pulse_consumer){
    int32_t selected=-1;natural_site="pulse23_gain";
    error=ssx3_native_sound_sequence_primary_stream(sound->process->sequence_players,&selected);if(error)goto done;
    if(selected!=pulse_stream){error=EIO;goto done;}
    error=ssx3_audio_stream_live_gain(sound->process->device.stream_registry,pulse_stream,&pulse_after);if(error)goto done;
    if(pulse_after.handle!=pulse_before.handle||!pulse_after.playing||pulse_after.target!=0||
       pulse_after.step!=pulse_ramp.step||pulse_after.volume_q16>pulse_ramp.volume_q16){error=EIO;goto done;}
    if(!pulse_after.pending&&pulse_after.volume_q16<pulse_before.volume_q16&&pulse_after.amplitude<pulse_before.amplitude)pulse_gain_changed=1;
   }
   natural_site="sound_update";error=ssx3_native_sound_context_update_initial(sound);
   if(error&&error!=EBUSY)goto done;
   if(!error){
    if(pulse_check&&seen_music_pending&&!pulse_consumer&&!sound->spatial_music_flag_5e2d&&!sound->script_music.consuming){
     if(!sound->music.current_sequence||sound->music.active_playlist!=36||
        sound->music.current_sequence->song!=sound->music.entries[pulse_song].song){natural_site="pulse23_consumer";error=EIO;goto done;}
     pulse_consumer=1;
    }
    ++sound_frames;
    if(sound->race_clock_previous_5c3c<0||sound->race_clock_previous_5c3c>=3600){natural_site="race_previous_range";error=EIO;goto done;}
    if(sound->race_clock_previous_5c3c>0)race_positive_observed=1;
    natural_site="race_timer_lock";int lock=ssx3_native_audio_actor_lock(sound->inherited.clock.actor);if(lock){error=lock;goto done;}
    for(unsigned i=0;i<48;i++){struct ssx3_sound_clock_entry *entry=&sound->inherited.clock.entries[i];
     if(entry->active&&entry->callback==ssx3_sound_player_delayed_cue&&entry->target==sound&&entry->payload[1]==0x4e){
      if(entry->payload_owner!=&sound->settings.values[9].effective||entry->payload[0]!=0||entry->payload[2]!=127||entry->payload[3]!=0){natural_site="race_timer_payload";error=EIO;break;}
      race_timer_observed=1;
     }
    }
    int unlock=ssx3_native_audio_actor_unlock(sound->inherited.clock.actor);if(!error)error=unlock;
    if(error)goto done;
   }
   error=0;
  }
  if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
  struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){error=errno;goto done;}
 }
 if((pulse_check&&!pulse_consumer)||(fade_check&&!pulse_gain_changed)||!seen_music_pending||(uint32_t)(tick-start_tick)<300u||sound->music.active_playlist!=36||
    seen_event!=3||seen_event_end!=3||timing_retired!=3||!sound_frames){natural_site="final_observation";error=EIO;goto done;}
 if(surface_changed){
  if(sound->spatial_music_count_5b8c!=surface_key){natural_site="surface_key";error=EIO;goto done;}
  if(surface_kind<22&&!sound->source_5b90){natural_site="surface_active";error=EIO;goto done;}
 }
 if(fade_check)fprintf(stderr,"AUDIO46_FADE_PASS selected_stream=%d live_voice=%u volume_q16=%d_to_%d amplitude=%g_to_%g real_audio_ramp\n",pulse_stream,pulse_before.handle,pulse_before.volume_q16,pulse_after.volume_q16,(double)pulse_before.amplitude,(double)pulse_after.amplitude);
 if(pulse_check)fprintf(stderr,"AUDIO46_PULSE23_PASS authored75 real_song_selected prior_sequence_fade_branch=%d real3000ms_pending playlist36_song_loaded task_reuse full_owner_retirement_follows\n",pulse_fade);
 fprintf(stderr,"PLAYER_SCRIPT75_NATURAL_SOUND_PASS real_effect=%d scheduler_frames=%u two_natural_tasks two_event_ends task_reuse music_300_dispatch playlist36 race_positive=%u race_timer=%u\n",effect_id,sound_frames,race_positive_observed,race_timer_observed);

done:
 if(error){
  struct ssx3_native_script_task *task=context?context->task:NULL;
  struct ssx3_native_script_four_channel *debug_four=r&&r->observers.embedded?&r->observers.embedded->four_channel:NULL;
  fprintf(stderr,"PLAYER_SCRIPT75_NATURAL_FAILURE_SITE site=%s runs=%u seen=%u ended=%u music_seen=%u sound_frames=%u kind=%u count=%u started=%u source=%u selector0=%d race_previous=%d player_stage=%u player_entity=%d player_lifecycle=%d player_motion=%d four_sound=%d four_resource=%d four_launch=%u\n",
   natural_site,runs,seen_event,seen_event_end,seen_music_pending,sound_frames,natural_kind,natural_count,context?context->started:0,context?context->source_state:0,
   debug_four?debug_four->selectors[0][0]:-1,sound->race_clock_previous_5c3c,
   entered_player?entered_player->entry_stage:0,entered_player&&entered_player->scope_entity!=NULL,
   entered_player&&entered_player->lifecycle!=NULL,entered_player&&entered_player->motion!=NULL,
   debug_four&&debug_four->sound!=NULL,debug_four&&debug_four->sound_resource!=NULL,debug_four?debug_four->launch_active:0);
  fprintf(stderr,"PLAYER_SCRIPT75_SOUND_FRAME_FAIL error=%d native=%d task_state=%u task_error=%d time=%g update=%u/%u frame=%u/%u/%d music=%u/%u/%d clock_delta=%u pending=%d\n",
   error,native,task?task->scheduled_state:0,task?task->scheduled_error:0,task?(double)task->scheduled_time:0.0,
   sound->source_update_active,sound->source_update_phase,sound->gameplay_frame_phase,sound->gameplay_frame_index,sound->gameplay_frame_error,
   sound->script_music.phase,sound->script_music.consuming,sound->script_music.error,(uint32_t)(tick-start_tick),pending);
  if(task)for(size_t i=0;i<task->scope_count;i++){
   struct ssx3_native_script_task_scope *scope=&task->scopes[i];
   fprintf(stderr,"PLAYER_SCRIPT75_SCOPE index=%zu ready=%u command=%u choice=%zu active=%u error=%d observer=%d\n",
    i,scope->ready,scope->current_command?scope->current_command->observer_key:255,scope->command_index,
    scope->values.active,scope->values.native_error,scope->values.observer!=NULL);
   if(scope->current_command&&scope->current_command->observer_key==5&&scope->values.observer){
    struct ssx3_player_script *ps=(void *)((char *)scope->values.observer-offsetof(struct ssx3_player_script,handler));
    fprintf(stderr,"PLAYER_SCRIPT75_PLAYER_STATE player=%p lifecycle=%p motion=%p speech=%p entry=%u load=%d reset_failure=%d\n",
     (void *)ps->player,(void *)ps->lifecycle,(void *)ps->motion,(void *)ps->scope_entity,ps->entry_stage,
     ps->player?ps->player->load_state:-1,ps->player?ps->player->reset.failure:0);
   }
  }
 }
 if(context){int n=0;int stopped=ssx3_native_script_stop_loaded(r,context,&n);
  if(!stopped&&pulse_check){fprintf(stderr,"AUDIO46_PULSE23_RETAINED script_stop=%d first=%d\n",n,error);_Exit(1);}
  if(!stopped&&!error)error=n?n:EBUSY;
  if(stopped&&entered_player){
   if((entered_player->scope_entity||entered_player->entry_stage||entered_player->lifecycle||entered_player->motion)&&!error)error=EIO;
   if(!error)fprintf(stderr,"PLAYER_SCRIPT75_PLAYER_RETIRE_PASS real_scope_leave speech_loan_released bindings_reusable\n");
  }
 }
 {int consumed=0,e=ssx3_sound_gameplay_pending_music_abort(sound,&consumed);
  if(!consumed&&pulse_check){fprintf(stderr,"AUDIO46_PULSE23_RETAINED music_abort=%d first=%d\n",e,error);_Exit(1);}
  if((e||!consumed)&&!error)error=e?e:EBUSY;}
 if(publication){int n=0;int closed=ssx3_script_archive_publication_close(&publication,&n);
  if(!closed&&pulse_check){fprintf(stderr,"AUDIO46_PULSE23_RETAINED archive_close=%d first=%d\n",n,error);_Exit(1);}
  if(!closed&&!error)error=n?n:EBUSY;}
 if((file.file||file.bytes)&&!ssx3_ui_file_close(&file,sound->files,*f->live_priority)&&!error)error=EIO;
 ssx3_native_owned_archive_release(&archive);return error;
}
/* Real Script125 -> TRANSP's initializer-published functions 3/4. No map
 * entry, Player selection, task time or event is installed by this probe. */
static int player_state3_authored_wscript_pair(struct player_speech_fixture *f)
{
 struct ssx3_native_script_runtime *r=f->script_owner;struct ssx3_native_sound_context *sound=f->sound;
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_native_owned_archive *archive=NULL;struct ssx3_script_archive_publication *publication=NULL;
 struct ssx3_native_script_context *context=NULL;struct ssx3_ui_file file={0};
 struct ssx3_script_selection_services services={g->players,f->inputs.characters,f->inputs.service_data,f->world.render,sound};
 struct ssx3_native_script_four_channel *four=r&&r->observers.embedded?&r->observers.embedded->four_channel:NULL;
 struct ssx3_wscript_process *ws=g->actor_registry?g->actor_registry->script_loan:NULL;
 int error=0,native=0;int32_t key=125;unsigned runs=0,entered=0;const char *stage="real TRANSP owners";
 if(!r||!four||!sound||!g->course||!g->players||!ws||ws!=&f->world_scripts||!ws->actor_services||!ws->map_process)return ENODATA;
 int32_t section=g->course->mapping.section_by_name[43];
 if(section<0||section>=50)return ENODATA;
 unsigned section_borrowers_before=ws->paired_section_borrowers[section];
 struct ssx3_world_section_map_owner *owner=ws->map_process->sections.slots[section];
 if(!owner||!owner->map)return ENODATA;
 struct ssx3_world_map_value empty={0};
 struct ssx3_world_map_value *begin=ssx3_world_section_map_lookup_integer(owner->map,UINT32_C(0x0b62b144),&empty);
 if(!begin||begin->type!=5||!begin->value.program)return ENODATA;
 struct ssx3_world_map_value empty_end={0};
 struct ssx3_world_map_value *end=ssx3_world_section_map_lookup_integer(owner->map,UINT32_C(0x03700674),&empty_end);
 if(!end||end->type!=5||!end->value.program)return ENODATA;
 if(begin->value.program!=end->value.program||begin->auxiliary!=3||end->auxiliary!=4)return EIO;
 struct ssx3_grid_object *object=NULL;
 error=ssx3_player_script_grid_object(&g->world->parent.grid.world,UINT32_C(0x100),&object);
 if(error||!object)return error?error:ENODATA;
 stage="archive125 load";
 if(!ssx3_ui_xsh_file_load(&file,sound->files,"data/scripts/scdat.big|data/scripts/00000125.big",*f->live_priority))return file.result.native_error?file.result.native_error:EIO;
 error=ssx3_native_owned_archive_open(&archive,&file.bytes,file.size);if(error)goto done;
 if(!ssx3_ui_file_close(&file,sound->files,*f->live_priority)){error=EIO;goto done;}
 if(!ssx3_script_archive_publication_open(&publication,archive,"00000125.big",f->inputs.animation_assets,
    &key,r->course.sounds,&r->index,&r->archives->records,&native)){error=native?native:EIO;goto done;}
 if(!ssx3_script_archive_publication_continue(publication,&native)){error=native?native:EIO;goto done;}
 const int32_t roles[3]={0,-1,-1};
 if(!ssx3_native_script_prepare_loaded(r,g->players,125,roles,&context,&native)||
    !ssx3_native_script_start_loaded(r,context,0,0,0,&native)){error=native?native:EIO;goto done;}
 if(!context||!context->task||context->task->scope_count!=4){error=ENODATA;goto done;}
 struct ssx3_native_script_task *task=context->task;
 uint32_t source_tick=atomic_load(&sound->process->callbacks->elapsed_ticks);
 double deadline=active_draw_time()+90.0;
 while(runs<2||sound->source_update_active){
  int n=0;if(!ssx3_native_file_pump_actor(sound->files,&n)){error=n?n:EIO;goto done;}
  ssx3_process_callbacks_dispatch(sound->process->callbacks,0);
  error=atomic_load(&sound->process->callbacks->error);if(error)goto done;
  error=atomic_load(&sound->process->device.tick.error);if(error)goto done;
  uint32_t now=atomic_load(&sound->process->callbacks->elapsed_ticks);
  if(now!=source_tick){source_tick=now;
   if(!sound->source_update_active&&runs<2&&context->started){
    stage="runtime125";
    if(!ssx3_native_script_runtime_frame(r,&services,&native)){error=native?native:EIO;goto done;}
    if(context->started&&task->scheduled_state&&!(entered&(1u<<runs))){
     if(four->world_pair_count!=1||four->world_pairs[0].section!=(unsigned)section||
        four->world_pairs[0].name!=UINT32_C(0x03700674)||four->world_script!=ws||
        !ssx3_splash_draw_globals.script_reset||!object->actor||
        (object->actor->source_class!=1&&object->actor->source_class!=6)){error=EIO;goto done;}
     entered|=1u<<runs;
     if(runs==1){
      /* Reuse the completed task for one real initialization frame, then
       * exercise the actual early-cancel paired leave and descriptor return. */
      stage="cancel reused125";int n=0;
      if(!ssx3_native_script_stop_loaded(r,context,&n)){error=n?n:EBUSY;goto done;}
      if(four->world_script||four->world_pair_count||ws->paired_section_borrowers[section]!=section_borrowers_before||
         ssx3_splash_draw_globals.script_reset||!object->actor||
         (object->actor->source_class!=16&&object->actor->source_class!=6)){error=EIO;goto done;}
      context=NULL;task=NULL;++runs;
     }
    }
    if(context&&!context->started){stage="natural leave125";
     if(context->task!=task||context->source_state!=2||task->scheduled_state||
        !(entered&(1u<<runs))||four->world_script||four->world_pair_count||
        ws->paired_section_borrowers[section]!=section_borrowers_before||ssx3_splash_draw_globals.script_reset||
        !object->actor||(object->actor->source_class!=16&&object->actor->source_class!=6)){error=EIO;goto done;}
     ++runs;
     if(runs<2&&!ssx3_native_script_start_loaded(r,context,0,0,0,&native)){error=native?native:EIO;goto done;}
    }
   }
   stage="sound125";error=ssx3_native_sound_context_update_initial(sound);
   if(error&&error!=EBUSY)goto done;error=0;
  }
  if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
  struct timespec pause={.tv_nsec=1000000};if(nanosleep(&pause,NULL)){error=errno;goto done;}
 }
 fprintf(stderr,"PLAYER_SCRIPT125_WSCRIPT_PAIR_PASS real_TRANSP_functions3_4 actual_object100 native29_3_31_73 natural_finish reuse_early_cancel paired_leave2\n");
done:
 if(error)fprintf(stderr,"PLAYER_SCRIPT125_WSCRIPT_PAIR_FAIL stage=%s error=%d native=%d runs=%u entered=%u state=%u time=%g pairs=%u actor=%d\n",
  stage,error,native,runs,entered,context&&context->task?context->task->scheduled_state:0,
  context&&context->task?(double)context->task->scheduled_time:0.0,four?four->world_pair_count:0,object&&object->actor?object->actor->source_class:-1);
 if(context){int n=0;if(!ssx3_native_script_stop_loaded(r,context,&n)&&!error)error=n?n:EBUSY;}
 if(publication){int n=0;if(!ssx3_script_archive_publication_close(&publication,&n)&&!error)error=n?n:EBUSY;}
 if((file.file||file.bytes)&&!ssx3_ui_file_close(&file,sound->files,*f->live_priority)&&!error)error=EIO;
 ssx3_native_owned_archive_release(&archive);return error;
}
/* Restore the actual streamed TRANSP owners after the preceding independent
 * World component retired them. The source initializer runs the real table14
 * LUNs in order; it does not install selected function values itself. */
static int player_state3_wscript_transp_component(struct player_speech_fixture *f,struct ssx3_command_banks *banks,int *retained)
{
 if(!retained)return EINVAL;*retained=0;
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 struct ssx3_grid_world *w=&grid->world;struct ssx3_wscript_process *ws=g->actor_registry?g->actor_registry->script_loan:NULL;
 int e=0,first=0,track=0,sound=0,markers=0,requested=0,initialized=0,accepted=0;
 const char *cue104_value=getenv("SSX3_NATIVE_TEST_AUDIO46_CUE104");int cue104_borrow=cue104_value&&!strcmp(cue104_value,"1");
 const char *stage="admit";double deadline=active_draw_time()+90.0;
 int32_t section=(g->course?g->course->mapping.section_by_name[43]:-1),group_index=-1;
 int section_valid=section>=0&&(size_t)section<grid->descriptor.section_count&&grid->descriptor.sections;
 if(section_valid)group_index=grid->descriptor.sections[section].group_index;
 int group_valid=group_index>=0&&(size_t)group_index<grid->descriptor.group_count&&grid->scheduler.groups;
 int borrowed=cue104_borrow&&section_valid&&group_valid&&grid->scheduler.groups[group_index].state==3&&
  (grid->sections.sections[section].state==5||grid->sections.sections[section].state==6)&&w->categories[section];
 int track_match=w->ai_paths==&g->process->ai_paths&&w->track_process==g->process&&
  w->track_services==f->sound->process->services&&w->track_identifiers==&f->track_ids&&w->track_manager==g->players;
 int markers_match=w->script_markers==&f->script_owner->markers&&w->script_identifiers==&f->track_ids;
 if(!ws||ws!=&f->world_scripts||!g->course||!g->effect_groups||!grid->sections.sections||
    !section_valid||!group_valid||!w->categories||ws->course_reset_stage||ws->course_exit_stage||
    (w->ai_paths&&!track_match)||(w->sound_process&&w->sound_process!=f->sound->process)||
    (w->script_markers&&!markers_match)||w->stream_request||
    (!borrowed&&(grid->scheduler.groups[group_index].state||grid->scheduler.groups[group_index].pinned||
    grid->sections.sections[section].state||w->categories[section]))){
  fprintf(stderr,"PLAYER_SCRIPT125_TRANSP_ADMIT ws=%d course=%d effects=%d sections=%d section=%d group=%d group_state=%u pinned=%u section_state=%u category=%d request=%d stream_group=%zu init=%u/%d exit=%u/%d track=%d/%d sound=%d/%d markers=%d/%d\n",
   ws==&f->world_scripts,g->course!=NULL,g->effect_groups!=NULL,grid->sections.sections!=NULL,section,group_index,
   group_valid?grid->scheduler.groups[group_index].state:0,group_valid?grid->scheduler.groups[group_index].pinned:0,
   section_valid&&grid->sections.sections?grid->sections.sections[section].state:0,
   section_valid&&w->categories?w->categories[section]!=NULL:0,w->stream_request!=NULL,w->stream_group,
   ws?ws->course_reset_stage:0,ws?ws->course_reset_error:0,ws?ws->course_exit_stage:0,ws?ws->course_exit_error:0,
   w->ai_paths!=NULL,track_match,w->sound_process!=NULL,w->sound_process==f->sound->process,
   w->script_markers!=NULL,markers_match);
  return EBUSY;
 }
 /* Existing identical World bindings remain owned by their original caller. */
 stage="bind real World owners";
 if(!w->ai_paths){e=ssx3_grid_world_bind_ai_paths(w,g->process,f->sound->process->services,&f->track_ids,g->players);if(e)goto cleanup;track=1;}
 if(!w->sound_process){e=ssx3_grid_world_bind_sound(w,f->sound->process);if(e)goto cleanup;sound=1;}
 if(!w->script_markers){if(!ssx3_grid_world_bind_script_markers(w,&f->script_owner->markers,&f->track_ids)){e=EIO;goto cleanup;}markers=1;}
 stage="request and activate actual TRANSP";
 if(!borrowed){e=ssx3_grid_sections_request(&grid->sections,(size_t)section,1.0f);if(e)goto cleanup;requested=1;}
 while(grid->sections.sections[section].state!=5&&grid->sections.sections[section].state!=6){
  e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(e&&e!=EBUSY)goto cleanup;
  e=active_draw_pump(f);if(e)goto cleanup;
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto cleanup;}
 }
 e=ssx3_grid_sections_activate(&grid->sections,(size_t)section,&accepted);if(e||!accepted){if(!e)e=EBUSY;goto cleanup;}
 stage="real 167D30 and 166D80 metadata initialization";
 e=ssx3_wscript_course_initialize(ws,g->process);if(e)goto cleanup;initialized=1;
 stage="authored Script125 paired World event";
 e=player_state3_authored_wscript_pair(f);
cleanup:
 first=e;
 /* An unconsumed Script125 stop still owns World and its actual scope
  * callbacks; do not detach the section, registry or map underneath it. */
 for(unsigned i=0;i<16;i++){struct ssx3_native_script_context *c=&f->script_owner->contexts[i];
  if(c->active&&c->task&&c->task->program_owner&&c->task->program_owner->asset.source_key==125){
   if(!first)first=EBUSY;*retained=1;goto retained_child;
  }
 }
 if(ws->paired_scope_borrowers||ws->object_stop_borrowers){if(!first)first=EBUSY;*retained=1;goto retained_child;}
 /* A partial 167D30/166D80 can own maps, missions, VM effects and its
  * retained cursor. There is no scoped abort owner for it yet. */
 if(ws->course_reset_stage&&ws->course_reset_stage!=6){
  if(!first)first=EBUSY;*retained=1;goto retained_child;
 }
 /* Only a completed 166D80 has the normal state10 exit responsibility. */
 if(initialized){int x=ssx3_wscript_course_destroy_missions(ws);
  if(!x)x=ssx3_wscript_course_exit_programs(ws);
  if(!x)x=ssx3_wscript_course_finish_exit(ws);
  if(x){if(!first)first=x;*retained=1;goto retained_child;}
 }
 if(requested){
  /* 1A2EE0 refuses a still-loading section; keep its real transfers alive. */
  while(grid->sections.sections[section].state==2&&!w->stream_error&&active_draw_time()<=deadline){
   int x=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(x&&x!=EBUSY){if(!first)first=x;break;}
   x=active_draw_pump(f);if(x){if(!first)first=x;break;}
  }
  /* The GameModule caller performs the real CAA30 actor/WScript
   * retirement after accepting the 1A2EE0 section release. */
  if(grid->sections.sections[section].state==2){
   /* stream_cancel is owned only when the outstanding request belongs to
    * this section's physical group. It cancels transfer, not scheduler state2;
    * no public bounded API retires that failed section/group continuation. */
   int32_t group=grid->descriptor.sections[section].group_index;
   if(!first&&w->stream_error)first=w->stream_error;
   if(w->stream_request&&group>=0&&w->stream_group==(size_t)group){
    int cancel=ssx3_grid_world_stream_cancel(w);if(!first&&cancel)first=cancel;
   }
   if(!first)first=w->stream_error?w->stream_error:EBUSY;
   *retained=1;goto retained_child;
  }
  int x=ssx3_native_gameplay_release_section(g,(uint32_t)section,&accepted);
  if(!x&&!accepted)x=EBUSY;
  if(x){if(!first)first=x;*retained=1;goto retained_child;}
  while(!x&&grid->sections.sections[section].state&&active_draw_time()<=deadline){
   ssx3_native_renderer_frame(f->reset.renderer,banks);
   if(ssx3_renderer_has_error(f->reset.renderer)){x=f->reset.renderer->native_error?f->reset.renderer->native_error:EIO;break;}
   x=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(x==EBUSY)x=0;
   if(!x)x=active_draw_pump(f);
  }
  if(!x&&grid->sections.sections[section].state)x=ETIMEDOUT;
  if(x){if(!first)first=x;*retained=1;goto retained_child;}
 }
 if(markers){int x=ssx3_grid_world_unbind_script_markers(w);if(x){if(!first)first=x;*retained=1;goto retained_child;}}
 if(track){int x=ssx3_grid_world_unbind_ai_paths(w);if(x){if(!first)first=x;*retained=1;goto retained_child;}}
 if(sound){int x=ssx3_grid_world_unbind_sound(w);if(x){if(!first)first=x;*retained=1;goto retained_child;}}
 if(first)fprintf(stderr,"PLAYER_SCRIPT125_TRANSP_STOP stage=%s error=%d section=%d state=%u stream_error=%d init=%u/%d exit=%u\n",
  stage,first,section,grid->sections.sections[section].state,w->stream_error,ws->course_reset_stage,ws->course_reset_error,ws->course_exit_stage);
 else fprintf(stderr,"PLAYER_SCRIPT125_TRANSP_PASS streamed_section actual_LUN_table14 initializer_then_pair real_World_retire\n");
 return first;
retained_child:
 fprintf(stderr,"PLAYER_SCRIPT125_TRANSP_RETAINED stage=%s error=%d section=%d state=%u request=%d stream_group=%zu init=%u/%d exit=%u; bounded section/init abort is unqualified\n",
  stage,first,section,grid->sections.sections[section].state,w->stream_request!=NULL,w->stream_group,
  ws->course_reset_stage,ws->course_reset_error,ws->course_exit_stage);
 return first?first:EBUSY;
}
struct hud47_split_driver {struct ssx3_fe_ui_context fe;struct ssx3_hud_notice *hud;int error;};
static void hud47_split_draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 struct hud47_split_driver *driver=(void *)base;struct ssx3_hud_notice *h=driver->hud;
 struct ssx3_native_gameplay_state *g=h->game;unsigned count=g->views->active_count;
 if(count!=2){driver->error=ENODATA;return;}
 struct ssx3_hud_draw_scope scope={ssx3_hud_layouts(count),count};
 for(unsigned i=0;i<count;i++){
  int32_t id=h->player_view_id[i];
  if(id<0||id>=g->players->player_count||!g->players->players[id]){driver->error=ENODATA;return;}
  uint32_t flags=(~h->view_activation[i].source_80&h->hud_flags)|h->view_activation[i].source_84;
  size_t before=banks->bank[banks->selected].used;
  driver->error=ssx3_hud_notice_draw_course(h,i,flags,g->players->players[id],r,banks,&scope);
  if(!driver->error&&banks->bank[banks->selected].used<=before)driver->error=ENODATA;
  if(!driver->error&&(!h->course[i].previous_player_known||h->course[i].previous_player!=g->players->players[id]->selection_index))driver->error=EIO;
  if(driver->error)return;
 }
}
static const struct ssx3_ui_context_ops hud47_split_ops={.draw=hud47_split_draw};
static int hud47_split_release(struct player_speech_fixture *f,double deadline)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 for(;;){int accepted=0,e=ssx3_native_gameplay_release_section(g,6,&accepted);
  if(!e&&accepted)return 0;
  if(e!=EBUSY||!g->section_release_pending)return e?e:EBUSY;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
static int hud47_view_tree_has_group(const struct ssx3_grid_descriptor_node *n,unsigned group)
{
 for(;n;n=n->next){
  if(n->group&&n->group->identifier==group)return 1;
  if(n->child&&hud47_view_tree_has_group(n->child,group))return 1;
 }
 return 0;
}
static int hud47_view_owned_groups_pending(const struct ssx3_native_grid_actor *grid,const uint8_t *owned,int shared)
{
 if(!owned)return 0;
 for(size_t i=0;i<grid->descriptor.group_count;i++){
  if(!owned[i]||(!shared&&(i==3||i==9)))continue;
  if(grid->scheduler.groups[i].state||grid->world.groups[i].entries||grid->world.groups[i].pending)return 1;
  if(grid->world.stream_request&&grid->world.stream_group==i)return 1;
 }
 return 0;
}
static int hud47_view_pin_shared(struct ssx3_native_grid_actor *grid,int group3,int group9)
{
 int e=0;if(group3)e=ssx3_grid_scheduler_pin(&grid->scheduler,3,1);
 if(!e&&group9)e=ssx3_grid_scheduler_pin(&grid->scheduler,9,1);
 return e;
}
static int hud47_view_wait_ready(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 int group3,int group9,double deadline,int *ready)
{
 struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 uint32_t sound_tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);int32_t tick=active_draw_tick();int e=0;
 for(;;){
  e=ssx3_game_view_layout_stream_update(f->game.views);
  int pin=hud47_view_pin_shared(grid,group3,group9);if(!e)e=pin;if(e)return e;
  e=ssx3_game_view_layout_stream_ready(f->game.views,ready);if(e||*ready)return e;
  int32_t next_tick;
  do{e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
   next_tick=active_draw_tick();}while(next_tick==tick);
  tick=next_tick;uint32_t next=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
  if(next!=sound_tick){sound_tick=next;e=ssx3_native_sound_context_update_initial(f->sound);if(e)return e;}
  ssx3_native_renderer_frame(f->world.render->renderer,banks);
  if(ssx3_renderer_has_error(f->world.render->renderer))return f->world.render->renderer->native_error?f->world.render->renderer->native_error:EIO;
  e=ssx3_gameplay_world_tick(&f->world,tick,0);
  pin=hud47_view_pin_shared(grid,group3,group9);if(!e)e=pin;if(e)return e;
 }
}
static int hud47_split_method(struct player_speech_fixture *f,struct ssx3_command_banks *banks,int *retained)
{
 if(!retained)return EINVAL;*retained=0;
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 struct ssx3_grid_world *w=&grid->world;struct ssx3_course_progress *progress=&g->process->course_progress;
 struct ssx3_hud_notice *hud=f->gameplay_hud.hud.hud;struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=g->process->startup->renderer_process;
 int e=0,first=0,track=0,sound=0,markers=0,group3=0,group9=0,requested=0;
 const char *stage="admission";unsigned completed=0;int ready_before=-1,ready_after=-1;
 int view_ready_test=getenv("SSX3_NATIVE_TEST_HUD47_VIEW_READY")!=NULL;uint8_t *owned_groups=NULL;
 struct ssx3_player_course_trigger *triggers=&g->process->player.course_triggers;
 if(!hud||!g->views||g->views->active_count!=2||g->players->human_count!=2||!progress->enabled||
    !f->script_owner||!g->actor_registry||g->actor_registry->script_loan!=&f->world_scripts||
    !g->effect_groups||!g->dynamic_objects||!f->world_scripts.map_process||!w->categories||
    g->actor_registry->services.effect_groups!=g->effect_groups||g->actor_registry->services.object_pool!=g->dynamic_objects||
    grid->descriptor.section_count<=6||grid->descriptor.group_count<=22||grid->descriptor.sections[6].group_index!=22||
    grid->descriptor.sections[6].resource_counts[21]!=1||w->course_progress!=progress||
    grid->sections.sections[6].state||w->categories[6]||grid->scheduler.groups[22].state||
    grid->scheduler.groups[3].state||grid->scheduler.groups[9].state||w->stream_request||
    !g->occlusion||!triggers->constructed||triggers->world||triggers->records||triggers->active[0]||triggers->active[1])return ENODATA;
 if((w->ai_paths&&(w->ai_paths!=&g->process->ai_paths||w->track_process!=g->process||
    w->track_services!=f->sound->process->services||w->track_identifiers!=&f->track_ids||w->track_manager!=g->players))||
    (w->sound_process&&w->sound_process!=f->sound->process)||
    (w->script_markers&&(w->script_markers!=&f->script_owner->markers||w->script_identifiers!=&f->track_ids)))return EBUSY;
 if(view_ready_test){
  for(size_t i=0;i<grid->descriptor.section_count;i++)if(i!=6&&grid->sections.sections[i].state){
   fprintf(stderr,"HUD47_VIEW_ADMISSION section=%zu state=%u\n",i,grid->sections.sections[i].state);return EBUSY;}
  for(size_t i=0;i<grid->descriptor.group_count;i++)if(grid->scheduler.groups[i].pinned){
   fprintf(stderr,"HUD47_VIEW_ADMISSION pinned_group=%zu state=%u\n",i,grid->scheduler.groups[i].state);return EBUSY;}
  const unsigned shared[3]={3,9,22};
  for(unsigned i=0;i<3;i++)if(w->groups[shared[i]].entries||w->groups[shared[i]].pending){
   fprintf(stderr,"HUD47_VIEW_ADMISSION shared_group=%u retained_owner\n",shared[i]);return EBUSY;}
  if(hud47_view_tree_has_group(grid->descriptor.sections[6].root,3)||
     hud47_view_tree_has_group(grid->descriptor.sections[6].root,9)){
   fprintf(stderr,"HUD47_VIEW_ADMISSION shared_group_in_section6_tree\n");return ENOTSUP;}
  owned_groups=calloc(grid->descriptor.group_count,sizeof *owned_groups);if(!owned_groups)return ENOMEM;
  for(size_t i=0;i<grid->descriptor.group_count;i++)owned_groups[i]=grid->scheduler.groups[i].state==0&&!grid->world.groups[i].entries&&!grid->world.groups[i].pending;
 }
 if(!w->ai_paths){stage="AI paths bind";e=ssx3_grid_world_bind_ai_paths(w,g->process,f->sound->process->services,&f->track_ids,g->players);if(e)goto cleanup;track=1;}
 if(!w->sound_process){stage="Sound bind";e=ssx3_grid_world_bind_sound(w,f->sound->process);if(w->sound_process==f->sound->process)sound=1;if(e)goto cleanup;}
 if(!w->script_markers){stage="Script markers bind";if(!ssx3_grid_world_bind_script_markers(w,&f->script_owner->markers,&f->track_ids)){e=EIO;goto cleanup;}markers=1;}
 double deadline=active_draw_time()+120.0;
 stage="shared group3";e=ssx3_grid_scheduler_request(&grid->scheduler,3,1.0f,active_draw_tick());if(e)goto cleanup;group3=1;
 e=ssx3_grid_scheduler_pin(&grid->scheduler,3,1);if(e)goto cleanup;
 while(grid->scheduler.groups[3].state!=3){e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(e)goto cleanup;
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto cleanup;}e=active_draw_pump(f);if(e)goto cleanup;}
 stage="shared group9";e=ssx3_grid_scheduler_request(&grid->scheduler,9,1.0f,active_draw_tick());if(e)goto cleanup;group9=1;
 e=ssx3_grid_scheduler_pin(&grid->scheduler,9,1);if(e)goto cleanup;
 while(grid->scheduler.groups[9].state!=3){e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(e)goto cleanup;
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto cleanup;}e=active_draw_pump(f);if(e)goto cleanup;}
 if(view_ready_test){
  stage="actual pre-publication view stream readiness";
  e=ssx3_game_view_layout_stream_update(g->views);
  {int x=hud47_view_pin_shared(grid,group3,group9);if(!e)e=x;}if(e)goto cleanup;
  e=ssx3_game_view_layout_stream_ready(g->views,&ready_before);if(e)goto cleanup;
 }
 for(unsigned cycle=0;cycle<2;cycle++){
  stage="section6 stream";e=ssx3_grid_sections_request(&grid->sections,6,1.0f);if(e)goto cleanup;requested=1;
  while(grid->sections.sections[6].state!=5&&grid->sections.sections[6].state!=6){
   e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(e)goto cleanup;
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto cleanup;}e=active_draw_pump(f);if(e)goto cleanup;}
  if(!progress->geometry||!w->categories[6]||!w->groups[22].entries){e=ENODATA;goto cleanup;}
  if(view_ready_test){
   stage="actual post-publication view stream readiness";
   e=hud47_view_wait_ready(f,banks,group3,group9,deadline,&ready_after);if(e)goto cleanup;
  }
  stage="real Player progress";e=ssx3_course_progress_update(progress,g->players->players,(size_t)g->players->player_count);if(e)goto cleanup;
  stage="both-view Course radar draw";
  struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
  struct hud47_split_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
  driver.fe.base.ops=&hud47_split_ops;driver.hud=hud;
  if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK){e=EINVAL;goto cleanup;}
  size_t queued_before=banks->bank[banks->selected].used;
  if(!ssx3_ui_engine_draw(&scope,r,banks,&render->view))e=r->native_error?r->native_error:EIO;
  if(!e&&driver.error)e=driver.error;ssx3_ui_context_unlink(&driver.fe.base);
  if(banks->bank[banks->selected].used>queued_before&&!ssx3_renderer_has_error(r))for(unsigned i=0;i<2;i++){
   ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r)){if(!e)e=r->native_error?r->native_error:EIO;break;}}
  if(e)goto cleanup;
  if(getenv("SSX3_NATIVE_TEST_HUD47_UNRESTRICTED")){
   stage="complete actual two-view unrestricted HUD callback";
   if(!hud->configuration||(hud->configuration->current.values&3u)||(hud->configuration->stored.values&3u)||hud->inhibited||hud->inhibit_depth){e=ENODATA;goto cleanup;}
   int native=0;
   if(ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&native)!=SSX3_NATIVE_UI_UPDATE_OK){e=native?native:EIO;goto cleanup;}
   struct ssx3_render_state *state_before=r->current_draw_state;struct ssx3_camera_state *camera_before=r->camera;
   size_t view_before=render->view.current;queued_before=banks->bank[banks->selected].used;
   struct ssx3_glyph_command *glyph_before=r->glyph_cursor;
   if(!ssx3_ui_engine_draw(g->ui,r,banks,&render->view)||ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;goto cleanup;}
   if(banks->bank[banks->selected].used<=queued_before||r->glyph_cursor<=glyph_before||r->current_draw_state!=state_before||r->camera!=camera_before||render->view.current!=view_before){e=EIO;goto cleanup;}
   for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;goto cleanup;}}
   fprintf(stderr,"HUD47_SPLIT_CALLBACK_PASS cycle=%u actual_FE0_A7170_full_AE9A0_two_views real_glyphs_Vulkan_restored_render_scope\n",cycle);
  }
  stage="section6 release";e=hud47_split_release(f,deadline);if(e)goto cleanup;
  stage="GPU-delayed section6 and group22 retirement";
  uint32_t cleanup_sound_tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
  while(grid->sections.sections[6].state||grid->scheduler.groups[22].state||
        hud47_view_owned_groups_pending(grid,owned_groups,0)){
   uint32_t next=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
   if(next!=cleanup_sound_tick){cleanup_sound_tick=next;e=ssx3_native_sound_context_update_initial(f->sound);if(e)goto cleanup;}
   ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;goto cleanup;}
   e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);
   if(view_ready_test){int x=hud47_view_pin_shared(grid,group3,group9);if(!e)e=x;}
   if(e&&e!=EBUSY)goto cleanup;e=0;
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto cleanup;}e=active_draw_pump(f);if(e)goto cleanup;}
  if(progress->geometry||w->categories[6]||w->groups[22].entries){e=EBUSY;goto cleanup;}
  requested=0;++completed;
 }
cleanup:
 first=e;
 if(first&&view_ready_test){
  fprintf(stderr,"HUD47_VIEW_READY_STOP stage=%s error=%d before=%d after=%d flags=%u/%u enabled=%u/%u current=%g/%g nearest=%g/%g stream_group=%zu request=%d source_error=%d stream_error=%d\n",
   stage,first,ready_before,ready_after,g->views->owned_views[0]?g->views->owned_views[0]->flag_b4:0,
   g->views->owned_views[1]?g->views->owned_views[1]->flag_b4:0,grid->sections.views[0].enabled,grid->sections.views[1].enabled,
   (double)grid->sections.views[0].current_distance,(double)grid->sections.views[1].current_distance,
   (double)grid->sections.views[0].nearest_distance,(double)grid->sections.views[1].nearest_distance,
   w->stream_group,w->stream_request!=NULL,w->source_error,w->stream_error);
  for(size_t i=0;owned_groups&&i<grid->descriptor.group_count;i++)if(owned_groups[i]&&grid->scheduler.groups[i].state)
   fprintf(stderr,"HUD47_VIEW_GROUP id=%zu state=%u pinned=%u last=%d retire=%d\n",i,grid->scheduler.groups[i].state,
    grid->scheduler.groups[i].pinned,grid->scheduler.groups[i].last_request,grid->scheduler.groups[i].retire_frame);
 }
 if(first)fprintf(stderr,"HUD47_SPLIT_METHOD_STOP stage=%s error=%d cycles=%u section6=%u group22=%u stream_group=%zu stream_error=%d source_error=%d kind=%u selector=0x%08x record_size=%zu record_read=%zu remaining=%u request=%d track_error=%d sound_error=%d marker_error=%d course_error=%d pool2_available=%zu\n",
  stage,first,completed,grid->sections.sections[6].state,grid->scheduler.groups[22].state,w->stream_group,w->stream_error,w->source_error,
  (unsigned)w->record_kind,w->record_selector,w->record_size,w->record_read,w->records_remaining,w->stream_request!=NULL,
  w->stream_load?w->stream_load->track_error:0,w->stream_load?w->stream_load->sound_error:0,
  w->stream_load?w->stream_load->marker.native_error:0,w->stream_load?w->stream_load->course.native_error:0,grid->capacity.pools[2].available);
 if(w->stream_error&&w->stream_request&&((view_ready_test&&owned_groups&&w->stream_group<grid->descriptor.group_count&&owned_groups[w->stream_group])||w->stream_group==3||w->stream_group==9)){
  int x=ssx3_grid_world_stream_cancel(w);if(x&&!first)first=x;*retained=1;free(owned_groups);return first?first:EBUSY;
 }
 if(requested&&grid->sections.sections[6].state==2&&!w->stream_error){
  double drain_deadline=active_draw_time()+90.0;
  while(grid->sections.sections[6].state==2){
   int x=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);
   if(view_ready_test){int pin=hud47_view_pin_shared(grid,group3,group9);if(!x)x=pin;}
   if(!x){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r))x=r->native_error?r->native_error:EIO;}
   if(!x)x=active_draw_pump(f);
   if(x||active_draw_time()>drain_deadline){if(!first)first=x?x:ETIMEDOUT;*retained=1;free(owned_groups);return first;}
  }
 }
 if(requested){
  if(grid->sections.sections[6].state==1){int accepted=0;int x=ssx3_grid_sections_release(&grid->sections,6,&accepted);if((x||!accepted)&&!first)first=x?x:EBUSY;}
  else if(grid->sections.sections[6].state==5||grid->sections.sections[6].state==6||g->section_release_pending){
   int x=hud47_split_release(f,active_draw_time()+90.0);if(x){if(!first)first=x;*retained=1;free(owned_groups);return first;}}
  if(grid->sections.sections[6].state==2){
   if(w->stream_request&&w->stream_group==22){int x=ssx3_grid_world_stream_cancel(w);if(x&&!first)first=x;}
   *retained=1;free(owned_groups);return first?first:EBUSY;
  }
 }
 if(group9){int x=ssx3_grid_scheduler_unpin(&grid->scheduler,9,active_draw_tick());if(x&&!first)first=x;}
 if(group3){int x=ssx3_grid_scheduler_unpin(&grid->scheduler,3,active_draw_tick());if(x&&!first)first=x;}
 deadline=active_draw_time()+90.0;uint32_t sound_tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
 while(grid->sections.sections[6].state||grid->scheduler.groups[22].state||
       (group9&&grid->scheduler.groups[9].state)||(group3&&grid->scheduler.groups[3].state)||
       hud47_view_owned_groups_pending(grid,owned_groups,1)){
  int x=0;uint32_t next=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
  if(next!=sound_tick){sound_tick=next;x=ssx3_native_sound_context_update_initial(f->sound);}
  if(!x){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r))x=r->native_error?r->native_error:EIO;}
  if(!x)x=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(x==EBUSY)x=0;
  if(!x)x=active_draw_pump(f);if(!x&&active_draw_time()>deadline)x=ETIMEDOUT;
  if(x){if(!first)first=x;*retained=1;free(owned_groups);return first;}
 }
 if(triggers->world){
  int x=ssx3_native_gameplay_close_course_triggers(g);
  if(!x)x=ssx3_native_gameplay_open_course_triggers(g);
  if(x){if(!first)first=x;*retained=1;free(owned_groups);return first;}
 }
 if(triggers->world||f->world.course_trigger_borrowers){if(!first)first=EBUSY;*retained=1;free(owned_groups);return first;}
 if(markers){int x=ssx3_grid_world_unbind_script_markers(w);if(x){if(!first)first=x;*retained=1;free(owned_groups);return first;}}
 if(track){int x=ssx3_grid_world_unbind_ai_paths(w);if(x){if(!first)first=x;*retained=1;free(owned_groups);return first;}}
 if(sound){int x=ssx3_grid_world_unbind_sound(w);if(x){if(!first)first=x;*retained=1;free(owned_groups);return first;}}
 if(!first&&completed==2&&view_ready_test)fprintf(stderr,"HUD47_VIEW_READY_PASS before=%d after=%d actual_two_views_stream_publication_and_retirement_two_cycles\n",ready_before,ready_after);
 if(!first&&completed==2)fprintf(stderr,"HUD47_SPLIT_METHOD_PASS real_shared3_9_two_actual_section6_group22_both_views_draw_GPU_retirement_reuse\n");
 free(owned_groups);return first;
}
static int hud47_input_tick(struct player_speech_fixture *f,uint32_t *previous)
{
 double deadline=active_draw_time()+5.0;
 for(;;){
  uint32_t tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
  if(tick!=*previous&&ssx3_native_process_input_consume(f->game.process->frontend->actions->input)){*previous=tick;return 0;}
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);
  int error=atomic_load(&f->sound->process->callbacks->error);if(error)return error;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
 }
}
#include "audio/audio46_countdown_probe.inc"
#include "audio/audio46_scene18_probe.inc"
#include "audio/audio46_native30_probe.inc"
static int hud47_draw_countdown_go(struct player_speech_fixture *,struct ssx3_command_banks *,struct ssx3_hud_notice *,int,int32_t);
static int hud47_go_natural(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_player_manager *m=g->players;
 struct ssx3_native_sound_context *sound=f->sound;struct ssx3_hud_notice *h=f->gameplay_hud.hud.hud;
 if(!m||!sound||!h||!g->ui||!g->ui->input||!g->course||!g->course_input||!g->actor_registry||
    !g->actor_registry->script_loan||!g->views||g->state_service.current!=3||m->state!=4||m->source_1c!=179||
    m->frame.active||!f->world_scripts.map_process)return ENODATA;
 uint32_t tick=atomic_load(&sound->process->callbacks->elapsed_ticks);double deadline=active_draw_time()+120.0;
 unsigned countdown=0,go=0,event_seen=0,frames=0;int e=0,native=0;const char *stage="real elapsed tick";
 while(!go||g->state_service.current!=4){
  e=active_draw_pump(f);if(e)break;
  e=atomic_load(&sound->process->device.tick.error);if(e)break;
  uint32_t now=atomic_load(&sound->process->callbacks->elapsed_ticks);
  if(now==tick){if(active_draw_time()>deadline){e=ETIMEDOUT;break;}continue;}tick=now;
  if(!g->process->frontend->actions||!g->process->frontend->actions->input){e=ENODATA;break;}
  (void)ssx3_native_process_input_consume(g->process->frontend->actions->input);
  stage="WScript";e=audio46_countdown_wscript(f,deadline);if(e)break;
  stage="Manager frame";int completed=0;
  do{
   e=ssx3_player_manager_frame(m,&completed);
   if(e==EBUSY&&!m->frame.error&&!completed){e=active_draw_pump(f);if(e)break;if(active_draw_time()>deadline){e=ETIMEDOUT;break;}}
   else break;
  }while(!completed);
  if(e||!completed){if(!e)e=EIO;break;}++frames;
  stage="State3 update";
  if(g->state_service.current==3&&!g->state_service.pending){
   do{
    e=ssx3_gameplay_state_update_three(g);
    if(e==EBUSY&&g->state_three_update.stage&&!g->state_three_update.error){e=active_draw_pump(f);if(e)break;if(active_draw_time()>deadline){e=ETIMEDOUT;break;}}
    else break;
   }while(g->state_three_update.stage);
   if(e)break;
   if(m->source_1c<=0&&g->state_service.pending==4&&h->source_3c4==8)event_seen=1;
  }
  if(g->state_service.pending){
   if(g->state_service.pending!=4){e=ENOTSUP;break;}
   stage="actual pending4 transition";e=ssx3_gameplay_state_step_course_transition(g);if(e)break;
  }
  stage="Sound frame";
  do{
   e=ssx3_native_sound_context_update_initial(sound);
   if(e==EBUSY&&sound->source_update_active){e=active_draw_pump(f);if(e)break;if(active_draw_time()>deadline){e=ETIMEDOUT;break;}}
   else break;
  }while(1);
  if(e)break;
  stage="real HUD update";native=0;
  if(ssx3_native_ui_engine_update(g->ui,g->ui->input,&native)!=SSX3_NATIVE_UI_UPDATE_OK){e=native?native:EIO;break;}
  if(!h->frame_native_completed){e=EIO;break;}
  int visible=!h->inhibited&&!h->inhibit_depth&&(g->replay->state==0||g->replay->state>=10);
  if(!countdown&&visible&&h->source_3c4==80&&m->source_1c>0){stage="countdown draw";e=hud47_draw_countdown_go(f,banks,h,0,m->source_1c);if(e)break;countdown=1;}
  if(!go&&visible&&event_seen&&h->source_3c4==8&&h->source_3c0>0.0f){stage="GO draw";e=hud47_draw_countdown_go(f,banks,h,1,m->source_1c);if(e)break;go=1;}
  if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
 }
 if(!e&&(!countdown||!go||!event_seen||g->state_service.current!=4||g->state_service.pending))e=ENODATA;
 if(e)fprintf(stderr,"HUD47_GO_STOP stage=%s error=%d frames=%u count=%d state=%d pending=%d manager=%u/%d update=%u/%d hud=%d/%g countdown=%u go=%u\n",
  stage,e,frames,m->source_1c,g->state_service.current,g->state_service.pending,m->frame.stage,m->frame.error,
  g->state_three_update.stage,g->state_three_update.error,h->source_3c4,(double)h->source_3c0,countdown,go);
 if(!e)fprintf(stderr,"HUD47_GO_NATURAL_PASS actual_Manager_frames_D4B50_StartgateOpen_HUD_event6_pending4_A7170_two_textured_methods frames=%u\n",frames);
 return e;
}
struct audio46_course8_loan {int section,requested,track,sound,markers,sky,occlusion,group3,group9,request3,request9,course_started;unsigned char *prior_path,*loaded_path;const char *stage;};
static void audio46_course8_diagnostic(struct player_speech_fixture *f,struct audio46_course8_loan *l,int error)
{
 struct ssx3_native_grid_actor *grid=&f->world.parent.grid;struct ssx3_grid_world *w=&grid->world;
 struct ssx3_grid_world_load *load=w->stream_load;
 fprintf(stderr,"AUDIO46_CUE104_COURSE_ERROR stage=%s error=%d section=%d section_state=%u group3=%u/%u group9=%u/%u group33=%u/%u stream=%d group=%zu kind=%u selector=%08x size=%zu remaining=%u stream_error=%d close_error=%d track_error=%d sound_error=%d property_error=%d record12_error=%d record16_error=%d course_phase=%u course=%d\n",l->stage?l->stage:"?",error,l->section,l->section>=0?grid->sections.sections[l->section].state:0,grid->scheduler.groups[3].state,grid->scheduler.groups[3].pinned,grid->scheduler.groups[9].state,grid->scheduler.groups[9].pinned,grid->scheduler.groups[33].state,grid->scheduler.groups[33].pinned,w->stream_request!=NULL,w->stream_group,(unsigned)w->record_kind,w->record_selector,w->record_size,w->records_remaining,w->stream_error,w->close_error,load?load->track_error:0,load?load->sound_error:0,load?load->property_error:0,load?load->record12_error:0,load?load->record16_error:0,f->game.course?f->game.course->loading_phase:0,f->game.course?f->game.course->loading_course:-1);
}
static int audio46_course8_open(struct player_speech_fixture *f,struct audio46_course8_loan *loan)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 struct ssx3_grid_world *w=&grid->world;int e=0,active=0,section=-1,ready=0;double deadline=active_draw_time()+180.0;
 loan->stage="admission";
 if(!g->course||g->process->game_mode.selection.course!=0||!g->actor_registry||!f->world_scripts.map_process)return ENODATA;
 e=ssx3_player_effect_course_section_for(&g->course->mapping,0,&section);if(e)return e;
 if(section!=8||(size_t)section>=grid->descriptor.section_count||grid->descriptor.sections[section].group_index!=33)return ENODATA;
 for(size_t i=0;i<grid->descriptor.section_count;i++)if(grid->sections.sections[i].state)return EBUSY;
 if(w->categories[section]||w->groups[33].entries||grid->scheduler.groups[3].state||grid->scheduler.groups[3].pinned||grid->scheduler.groups[9].state||grid->scheduler.groups[9].pinned)return EBUSY;
 loan->section=section;loan->prior_path=g->process->ai_paths.backing;
 loan->stage="track binding";
 if(!w->ai_paths){e=ssx3_grid_world_bind_ai_paths(w,g->process,f->sound->process->services,&f->track_ids,g->players);if(e)return e;loan->track=1;}
 else if(w->ai_paths!=&g->process->ai_paths||w->track_manager!=g->players||w->track_identifiers!=&f->track_ids)return EBUSY;
 loan->stage="sound binding";
 if(!w->sound_process){e=ssx3_grid_world_bind_sound(w,f->sound->process);if(e)return e;loan->sound=1;}
 else if(w->sound_process!=f->sound->process)return EBUSY;
 if(w->course_progress&&w->course_progress!=&g->process->course_progress)return EBUSY;
 if(!w->course_progress&&!ssx3_grid_world_bind_course_progress(w,&g->process->course_progress))return EIO;
 loan->stage="marker binding";
 if(!w->script_markers){if(!ssx3_grid_world_bind_script_markers(w,&f->script_owner->markers,&f->track_ids))return EIO;loan->markers=1;}
 else if(w->script_markers!=&f->script_owner->markers||w->script_identifiers!=&f->track_ids)return EBUSY;
 loan->stage="sky";if(!g->sky){e=ssx3_native_gameplay_open_sky(g);if(e)return e;loan->sky=1;}
 loan->stage="begin course";e=ssx3_native_gameplay_begin_course_load(g);if(e)return e;loan->course_started=1;
 loan->stage="occlusion";if(!g->occlusion){e=ssx3_native_gameplay_open_occlusion(g);if(e)return e;loan->occlusion=1;}
 for(unsigned j=0;j<2;j++){
  unsigned group=j?9:3;int *pinned=j?&loan->group9:&loan->group3;loan->stage=j?"shared group9":"shared group3";
  e=ssx3_grid_scheduler_request(&grid->scheduler,group,1.0f,active_draw_tick());if(e)return e;
  if(j)loan->request9=1;else loan->request3=1;
  e=ssx3_grid_scheduler_pin(&grid->scheduler,group,1);if(e)return e;*pinned=1;
  while(grid->scheduler.groups[group].state!=3){e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(e)return e;
   e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 }
 loan->stage="course readiness";
 while(!ready){e=ssx3_native_gameplay_step_course_load(g,&ready);if(e)return e;if(!ready){e=active_draw_pump(f);if(e)return e;}if(active_draw_time()>deadline)return ETIMEDOUT;}
 loan->stage="course completion";e=ssx3_course_requests_tick(&g->course->requests);if(e)return e;
 if(g->course->mapping.selection!=0||g->course->mapping.section_by_name[0]!=section||!w->stream_pacing||!w->stream_pacing->enabled)return ENODATA;
 loan->stage="section8 request";e=ssx3_grid_sections_request(&grid->sections,(size_t)section,1.0f);if(e)return e;loan->requested=1;
 while(grid->sections.sections[section].state!=5&&grid->sections.sections[section].state!=6){
  e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(e&&e!=EBUSY)return e;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 loan->stage="section8 activation";e=ssx3_grid_sections_activate(&grid->sections,(size_t)section,&active);if(e)return e;if(!active)return EBUSY;
 if(!w->categories[section]||!w->categories[section]->slots[1]||!w->categories[section]->count[1]||!g->process->ai_paths.backing||g->process->ai_paths.replacing)return ENODATA;
 loan->loaded_path=g->process->ai_paths.backing;
 fprintf(stderr,"AUDIO46_CUE104_COURSE_READY course=0 section=%d group=33 patches=%zu path_changed=%d shared3_9_course_ready\n",section,w->categories[section]->count[1],g->process->ai_paths.backing!=loan->prior_path);
 return 0;
}
static size_t audio46_actor_object_loans(const struct ssx3_grid_actor *a,const struct ssx3_grid_object *object)
{
 if(!a||!object)return 0;size_t count=a->object==object;
 const struct ssx3_grid_class4_attachments *attachments=NULL;const struct ssx3_grid_class4_controller *pending=NULL;
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4){attachments=a->class4->attachments;pending=a->class4->pending_controller;}
 else if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){attachments=a->basic->base.attachments;pending=a->basic->base.pending_controller;}
 else if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){attachments=a->class14->attachments;pending=a->class14->pending_controller;}
 else if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){attachments=a->class0->attachments;pending=a->class0->pending_controller;}
 if(pending&&pending->follow_object==object)++count;
 if(attachments){if(attachments->controller&&attachments->controller->follow_object==object)++count;
  for(const struct ssx3_grid_spline_instance *p=attachments->splines;p;p=p->next)if(p->object==object)++count;}
 return count;
}
static size_t audio46_registry_object_loans(const struct ssx3_gameplay_actor_registry *registry,const struct ssx3_grid_object *object)
{
 if(!registry||!object)return 0;size_t count=0;
 for(unsigned i=0;i<9;i++){
  const struct ssx3_grid_actor_bucket *bucket=&registry->actors.buckets[i];
  for(const struct ssx3_grid_actor *a=bucket->active.first;a;a=a->next)count+=audio46_actor_object_loans(a,object);
  for(const struct ssx3_grid_actor *a=bucket->pending.first;a;a=a->next)count+=audio46_actor_object_loans(a,object);
  if(bucket->retiring)count+=audio46_actor_object_loans(bucket->retiring,object);
 }
 return count;
}
static int audio46_course8_close(struct player_speech_fixture *f,struct ssx3_command_banks *banks,struct audio46_course8_loan *loan,int *actor_open)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 struct ssx3_grid_world *w=&grid->world;double deadline=active_draw_time()+30.0;int e=0,accepted=0;
 if(loan->course_started&&g->course&&g->course->loading_phase){int ready=0;loan->stage="complete admitted course load";
  while(!ready&&!w->stream_error&&active_draw_time()<deadline){e=ssx3_native_gameplay_step_course_load(g,&ready);if(e)return e;
   if(!ready){e=active_draw_pump(f);if(e)return e;}}
  if(!ready)return w->stream_error?w->stream_error:ETIMEDOUT;
  e=ssx3_course_requests_tick(&g->course->requests);if(e)return e;
 }
 loan->stage="retire sky";if(loan->sky){e=ssx3_native_gameplay_close_sky(g);if(e)return e;loan->sky=0;}
 loan->stage="retire Player impact publications";
 struct ssx3_player_manager *players=g->players;struct ssx3_wscript_process *scripts=&f->world_scripts;
 if(!players||players->player_count<0||players->player_count>6)return EINVAL;
 unsigned has_impact=0;for(int i=0;i<players->player_count;i++){
  struct ssx3_player *player=players->players[i];if(!player||player->manager_owner!=players)return ENODATA;
  if(player->impact_publication.contact.object)has_impact=1;
 }
 if(has_impact&&(players->frame.active||players->state3_prefix_stage||players->state3_preframe.stage||players->state3_input.stage||
    players->state3_control.stage||players->state3_animation.stage||players->state3_pose_frame.stage||
    players->state3_course_progress.stage||players->state3_effect_frame.stage||players->state3_post_effects.stage||
    players->state3_wake_frame.stage||players->state3_spark_frame.stage||players->state3_physics_effects.active||
    players->state3_through_physics_effects.stage||ssx3_wscript_continuation_busy(scripts)||scripts->event_count||
    scripts->challenge_messages.read!=scripts->challenge_messages.write||scripts->current_object||scripts->current_impact||
    scripts->current_contact||scripts->mission_current||scripts->mission_child_current||scripts->object_stop_borrowers||
    scripts->paired_scope_borrowers)){
  fprintf(stderr,"AUDIO46_IMPACT_BUSY manager=%u/%u/%u/%u script=%d/%d/%d/%d/%d/%d/%d/%u/%u\n",
   players->frame.active,players->state3_prefix_stage,players->state3_effect_frame.stage,players->state3_physics_effects.active,
   ssx3_wscript_continuation_busy(scripts),scripts->event_count,scripts->challenge_messages.read!=scripts->challenge_messages.write,
   scripts->current_object!=NULL,scripts->current_impact!=NULL,scripts->current_contact!=NULL,
   scripts->mission_current!=NULL||scripts->mission_child_current!=NULL,scripts->object_stop_borrowers,scripts->paired_scope_borrowers);
  return EBUSY;
 }
 for(int i=0;i<players->player_count;i++){
  struct ssx3_player *player=players->players[i];
  if(player->impact_publication.contact.object){ssx3_player_impact_clear(&player->impact_publication);
   fprintf(stderr,"AUDIO46_CUE104_IMPACT_RETIRED player=%d\n",i);}
 }
 loan->stage="finish section transfers";
 for(size_t i=0;i<grid->descriptor.section_count;i++){
  while(grid->sections.sections[i].state==2&&!w->stream_error&&active_draw_time()<deadline){
   e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(e&&e!=EBUSY)return e;e=active_draw_pump(f);if(e)return e;
  }
  if(grid->sections.sections[i].state==2){int32_t group=grid->descriptor.sections[i].group_index;
   if(w->stream_request&&group>=0&&w->stream_group==(size_t)group){e=ssx3_grid_world_stream_cancel(w);if(e)return e;}
   return w->stream_error?w->stream_error:EBUSY;
  }
  if(grid->sections.sections[i].state==1||grid->sections.sections[i].state==5||grid->sections.sections[i].state==6){
   e=ssx3_native_gameplay_release_section(g,(uint32_t)i,&accepted);if(e||!accepted)return e?e:EBUSY;
  }
 }
 loan->stage="retire actor registry";
 if(*actor_open){e=ssx3_native_gameplay_close_actor_registry(g);if(e)return e;*actor_open=0;}
 loan->stage="unpin shared groups";
 if(loan->group9){e=ssx3_grid_scheduler_unpin(&grid->scheduler,9,active_draw_tick());if(e)return e;loan->group9=0;}
 if(loan->group3){e=ssx3_grid_scheduler_unpin(&grid->scheduler,3,active_draw_tick());if(e)return e;loan->group3=0;}
 loan->stage="drain World";double next_diagnostic=active_draw_time();
 if(f->sound->source_update_active)return EBUSY;
 while(active_draw_sections_pending(grid)||grid->scheduler.groups[3].state||grid->scheduler.groups[9].state){
  if(active_draw_time()>=next_diagnostic){
   fprintf(stderr,"AUDIO46_CUE104_WORLD_DRAIN t=%.3f tick=%d sound_active=%u sound_phase=%u queries=%d course=%d sky=%d stream=%d/%d source_error=%d focus=%u/%u/%d current_object=%d vm_depth=%zu continuation=%d release=%u/%u\n",active_draw_time(),active_draw_tick(),f->sound->source_update_active,f->sound->source_update_phase,f->sound->gameplay_queries!=NULL,g->course!=NULL,g->sky!=NULL,w->stream_request!=NULL,w->stream_error,w->source_error,g->players->focus->frame.stage,g->players->focus->state,g->actor_registry?g->actor_registry->changes.update_failure:0,f->world_scripts.current_object!=NULL,f->world_scripts.vm_depth,f->world_scripts.vm_continuation!=NULL,g->section_release_pending,g->category_retirement_stage);
   for(size_t i=0;i<grid->descriptor.section_count;i++)if(grid->sections.sections[i].state)fprintf(stderr,"AUDIO46_CUE104_WORLD_SECTION section=%zu state=%u group=%d\n",i,grid->sections.sections[i].state,grid->descriptor.sections[i].group_index);
   for(size_t i=0;i<grid->descriptor.group_count;i++)if(grid->scheduler.groups[i].state)fprintf(stderr,"AUDIO46_CUE104_WORLD_GROUP group=%zu state=%u pinned=%u last=%d retire=%d uses=%zu pending=%zu remaining=%zu\n",i,grid->scheduler.groups[i].state,grid->scheduler.groups[i].pinned,grid->scheduler.groups[i].last_request,grid->scheduler.groups[i].retire_frame,w->groups[i].count,w->groups[i].pending,w->groups[i].remaining);
   for(size_t i=0;i<grid->descriptor.group_count;i++){
    const struct ssx3_world_resource_use *use=ssx3_world_uses_last(&w->groups[i]);if(!use)continue;
    struct ssx3_world_resource_collection *collection=use->collection==255?w->shared:
     use->collection<w->category_count?w->categories[use->collection]:NULL;
    struct ssx3_world_resource_slot *slot=collection&&use->kind<SSX3_WORLD_RESOURCE_TYPES&&
     use->index<collection->count[use->kind]&&collection->slots[use->kind]?&collection->slots[use->kind][use->index]:NULL;
    size_t queued=0,dependent=0;if(slot&&slot->object&&use->kind==2){struct ssx3_patch_model_asset *model=slot->object;queued=model->queued_readers;dependent=model->dependent_readers;}
    fprintf(stderr,"AUDIO46_CUE104_WORLD_LAST group=%zu kind=%u collection=%u index=%u slot=%d references=%u object=%d queued=%zu dependent=%zu owns_cleanup=%d retiring_object=%d object_queries=%zu object_property=%zu object_actor=%d\n",i,use->kind,use->collection,use->index,slot!=NULL,slot?(unsigned)slot->references:0,slot&&slot->object!=NULL,queued,dependent,w->cleanup_uses==&w->groups[i],w->retiring_object!=NULL,w->retiring_object?w->retiring_object->query_readers:0,w->retiring_object?w->retiring_object->property_readers:0,w->retiring_object&&w->retiring_object->actor!=NULL);
   }
   if(w->retiring_object){
    size_t nearby_matches=0,surface_matches=0;
    for(int i=0;i<g->players->player_count&&i<6;i++)if(g->players->players[i]){
     struct ssx3_player_nearby_query *q=&g->players->players[i]->nearby;
     for(int j=0;j<q->object_count&&j<64;j++)if(q->objects[j]==w->retiring_object){
      ++nearby_matches;fprintf(stderr,"AUDIO46_CUE104_WORLD_READER owner=player_nearby player=%d slot=%d count=%d\n",i,j,q->object_count);}
    }
    if(g->surface_effects)for(int i=0;i<15;i++){
     struct ssx3_surface_effect_entry *entry=&g->surface_effects->entries[i];
     for(size_t j=0;j<entry->object_count&&j<60;j++)if(entry->objects[j]==w->retiring_object){
      ++surface_matches;fprintf(stderr,"AUDIO46_CUE104_WORLD_READER owner=surface entry=%d slot=%zu count=%zu\n",i,j,entry->object_count);}
    }
    size_t impact=0,crowd2d=0;
    for(int i=0;i<g->players->player_count&&i<6;i++)if(g->players->players[i]&&g->players->players[i]->impact_publication.contact.object==w->retiring_object){
     ++impact;fprintf(stderr,"AUDIO46_CUE104_WORLD_READER owner=impact player=%d\n",i);}
    if(g->crowd2d)for(unsigned i=0;i<128;i++)if(g->crowd2d->entries[i].object==w->retiring_object){
     ++crowd2d;fprintf(stderr,"AUDIO46_CUE104_WORLD_READER owner=crowd2d slot=%u\n",i);}
    size_t crowd3d=ssx3_grid_crowd3d_object_loans(g->crowd3d,w->retiring_object);
    size_t clone=ssx3_grid_dynamic_object_source_loans(g->dynamic_objects,w->retiring_object);
    size_t actor=audio46_registry_object_loans(g->actor_registry,w->retiring_object);
    fprintf(stderr,"AUDIO46_CUE104_WORLD_READER_TOTAL queries=%zu nearby=%zu surface=%zu impact=%zu crowd2d=%zu crowd3d=%zu clone=%zu actor=%zu\n",w->retiring_object->query_readers,nearby_matches,surface_matches,impact,crowd2d,crowd3d,clone,actor);
   }
   next_diagnostic=active_draw_time()+5.0;
  }
  if(f->sound->source_update_active)return EBUSY;
  ssx3_native_renderer_frame(f->reset.renderer,banks);if(ssx3_renderer_has_error(f->reset.renderer))return EIO;
  e=ssx3_gameplay_world_tick(&f->world,active_draw_tick(),0);if(e&&e!=EBUSY)return e;
  if(w->retiring_object&&w->retiring_object->removal_started&&!w->retiring_object->registered){
   for(int i=0;i<g->players->player_count&&i<6;i++)if(g->players->players[i]){
    struct ssx3_player *player=g->players->players[i];struct ssx3_player_nearby_query *q=&player->nearby;int found=0;
    for(int j=0;j<q->object_count&&j<64;j++)if(q->objects[j]==w->retiring_object){found=1;break;}
    if(found){if(q->scene!=&f->world.spatial)return EBUSY;
     struct ssx3_scene_spatial_box bounds;memcpy(bounds.minimum,player->motion.pose_460,16);memcpy(bounds.maximum,player->motion.pose_470,16);
     e=ssx3_player_nearby_refresh(q,&bounds);if(e)return e;
     if(!q->functional_active){e=ssx3_player_nearby_complete(q,g->dynamic_objects);if(e)return e;}
    }
   }
  }
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 if(w->categories[loan->section]||w->groups[33].entries)return EBUSY;loan->requested=loan->request3=loan->request9=loan->course_started=0;
 if(loan->markers){e=ssx3_grid_world_unbind_script_markers(w);if(e)return e;loan->markers=0;}
 if(loan->track){e=ssx3_grid_world_unbind_ai_paths(w);if(e)return e;loan->track=0;}
 if(loan->sound){e=ssx3_grid_world_unbind_sound(w);if(e)return e;loan->sound=0;}
 if(loan->occlusion){e=ssx3_native_gameplay_close_occlusion(g);if(e)return e;loan->occlusion=0;}
 if(g->process->ai_paths.replacing){e=ssx3_ai_paths_continue(&g->process->ai_paths);if(e)return e;}
 if(loan->prior_path&&g->process->ai_paths.backing!=loan->prior_path){e=audio46_countdown_paths(f,1);if(e)return e;}
 return 0;
}
static int hud47_controller_zero_probe(struct player_speech_fixture *f,const char *phase)
{
 struct ssx3_player_manager *m=f->game.players;if(!m||m->human_count!=1||m->computer_count!=1)return ENODATA;
 struct ssx3_player_human *h=m->owned_humans[0];
 if(!h||!h->player.input||!h->player.input->device||h->maximum_measurement!=0.0f||h->current_measurement!=0.0f)return ENOTSUP;
 int enabled=0,native=0;int32_t scheme=0;
 if(!ssx3_game_services_controller_options_get(f->sound->process->services,(unsigned)h->player.local_human_index,&enabled,&scheme,&native))return native?native:EIO;
 int e=ssx3_player_manager_update_vibration(m);if(e)return e;
 if(h->maximum_measurement!=0.0f||h->current_measurement!=0.0f||m->vibration_error)return EIO;
 fprintf(stderr,"HUD47_CONTROLLER_ZERO_PASS phase=%s profile=%d replay=%d actual_Human_1C2F0_1C1A0_existing_reset_envelopes_two_motor_desired_stores_Computer_noop positive_envelope_and_hardware_unqualified\n",phase,enabled,f->game.replay->state);
 return 0;
}
int ssx3_test_hud47_physical_input(unsigned);
static int hud47_pause_frame_input(struct player_speech_fixture *f)
{
 double deadline=active_draw_time()+5.0;struct ssx3_native_process_input *input=f->game.process->frontend->actions->input;
 for(;;){if(ssx3_native_process_input_consume(input))return 0;int native=0;
  if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);int error=atomic_load(&f->sound->process->callbacks->error);if(error)return error;
  if(active_draw_time()>deadline)return ETIMEDOUT;struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);}
}
static int hud47_pause_host_component(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;int e=0,advance=0;unsigned cycle=0;const char *stage="admission";
 if(!g->ui||!g->ui->input||!g->players||!g->process||!g->script_channels||!g->actor_registry||!g->actor_registry->script_loan||
    g->state_service.current!=3||g->process->game_mode.selection.session!=1||g->process->game_mode.selection.category==4)return ENODATA;
 int32_t stack=g->process->camera.frame_stack_index,flags=g->process->camera.frame_flags;
 for(cycle=1;cycle<=2;cycle++){
  double deadline=active_draw_time()+45.0;stage="wait real Start";
  fprintf(stderr,"HUD47_PAUSE_WAIT_START cycle=%u real_SDL_controller\n",cycle);fflush(stderr);
  while(!g->pause_frame.context||!(g->pause_frame.context->state_flags&0x20u)||((g->pause_frame.context->state_flags>>8)&63u)!=5u){
   e=hud47_pause_frame_input(f);if(e)goto failed;advance=0;e=ssx3_gameplay_frame_ui(g,&advance);if(e&&(e!=EBUSY&&e!=EAGAIN||!g->pause_frame.sound_pending||g->pause_frame.sound_error||g->ui_frame.error))goto failed;e=0;
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
  struct ssx3_ui_context *pause=g->pause_frame.context;if(!ssx3_gameplay_choice_is_context(pause)||!g->pause_frame.stack_owned||advance){e=EIO;goto failed;}
  stage="real pause draw";e=state2_draw_screen9(g,pause,f->world.render->renderer,banks);if(e)goto failed;
  fprintf(stderr,"HUD47_PAUSE_MENU_READY cycle=%u real_SDL_Return\n",cycle);fflush(stderr);stage="wait real Return";
  while(g->pause_frame.context||g->pause_frame.stack_owned||g->pause_frame.sound){e=hud47_pause_frame_input(f);if(e)goto failed;
   advance=0;e=ssx3_gameplay_frame_ui(g,&advance);if(e&&(e!=EBUSY&&e!=EAGAIN||!g->pause_frame.sound_pending||g->pause_frame.sound_error||g->ui_frame.error))goto failed;e=0;if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}}
  if(g->process->camera.frame_stack_index!=stack||g->process->camera.frame_flags!=flags||g->pause_frame.stage||g->pause_frame.sound||g->pause_frame.sound_pending||f->sound->music_pause_active){e=EIO;goto failed;}
 }
 fprintf(stderr,"HUD47_PAUSE_HOST_PASS two_real_Start_Return_UI_draw_retirement_stack_reuse Sound_pause_resume_required\n");return 0;
failed:
 fprintf(stderr,"HUD47_PAUSE_HOST_STOP stage=%s cycle=%u error=%d frame=%u/%d pause=%u/%u/%d context=%p stack=%d\n",stage,cycle,e,g->ui_frame.stage,g->ui_frame.error,g->pause_frame.stage,g->pause_frame.motor_cursor,g->pause_frame.stack_owned,(void *)g->pause_frame.context,g->process->camera.frame_stack_index);
 {int x=ssx3_gameplay_frame_ui_abort(g);if(!e)e=x;}return e;
}
static int player_state2_runtime_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_native_game_process_context *p=g->process;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 struct ssx3_game_mode_selection *mode=&p->game_mode.selection;
 struct ssx3_renderer *renderer=f->world.render->renderer;
 const char *input_choice=getenv("SSX3_NATIVE_TEST_HUD47_INPUT");
 int input_route=input_choice&&!strcmp(input_choice,"1");
 const char *countdown_choice=getenv("SSX3_NATIVE_TEST_AUDIO46_COUNTDOWN");
 int countdown_route=countdown_choice&&!strcmp(countdown_choice,"1");
 int multi_route=getenv("SSX3_NATIVE_TEST_HUD47_MULTI")!=NULL;
 int go_route=getenv("SSX3_NATIVE_TEST_HUD47_GO")!=NULL;
 int pause_route=getenv("SSX3_NATIVE_TEST_HUD47_PAUSE")!=NULL;
 int rival_route=getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")!=NULL;
 const char *physical_choice=getenv("SSX3_NATIVE_TEST_HUD47_PHYSICAL");
 int physical_route=physical_choice&&!strcmp(physical_choice,"1");
 int controller_route=getenv("SSX3_NATIVE_TEST_HUD47_CONTROLLER")!=NULL;
 if(controller_route&&(!input_route||!rival_route))return ENOTSUP;
 if(physical_route&&(!input_route||!rival_route))return ENOTSUP;
 const char *choice=getenv("SSX3_NATIVE_TEST_STATE2_READY");
 const char *three_choice=getenv("SSX3_NATIVE_TEST_STATE3_ENTRY");
 const char *startgate_choice=getenv("SSX3_NATIVE_TEST_STATE3_STARTGATE");
 int startgate_route=startgate_choice&&!strcmp(startgate_choice,"1");
 const char *four_choice=getenv("SSX3_NATIVE_TEST_STATE3_TO4");
 int four_route=four_choice&&!strcmp(four_choice,"1");
 const char *hud_choice=getenv("SSX3_NATIVE_TEST_STATE3_HUD_FRAME");
 int hud_route=hud_choice&&!strcmp(hud_choice,"1");
 const char *sound_choice=getenv("SSX3_NATIVE_TEST_STATE3_SOUND_QUERIES");
 int sound_route=sound_choice&&!strcmp(sound_choice,"1");
 const char *startup_choice=getenv("SSX3_NATIVE_TEST_STATE3_SOUND_STARTUP");
 int startup_reentry=startup_choice&&!strcmp(startup_choice,"2");
 int startup_component=startup_choice&&!strcmp(startup_choice,"4");
 int startup_live=startup_component||(startup_choice&&!strcmp(startup_choice,"3"));
 int startup_route=startup_live||startup_reentry||(startup_choice&&!strcmp(startup_choice,"1"));
 const char *script_sound_choice=getenv("SSX3_NATIVE_TEST_SCRIPT_SOUND_FRAME");
 int script_sound_route=script_sound_choice&&!strcmp(script_sound_choice,"1");
 if(rival_route&&(!input_route||multi_route))return EINVAL;
 if(go_route&&(!input_route||multi_route||rival_route||!hud_route||!startup_route||four_route||script_sound_route))return EINVAL;
 if(pause_route&&(!input_route||multi_route||rival_route||!hud_route||!startup_route||four_route||script_sound_route||go_route))return EINVAL;
 if(script_sound_route&&(!startup_route||!hud_route))return EINVAL;
 if(startup_route&&sound_route)return EINVAL;
 const char *one_choice=getenv("SSX3_NATIVE_TEST_COUNTDOWN_ONE_MUSIC");
 int one_route=one_choice&&!strcmp(one_choice,"1");
 int three_route=startup_route||sound_route||hud_route||four_route||startgate_route||one_route||(three_choice&&!strcmp(three_choice,"1"));
 int ready_route=input_route||three_route||(choice&&!strcmp(choice,"1"));
 if(countdown_route&&(!four_route||!hud_route||!startup_route||!script_sound_route||
    !getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23")||strcmp(getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23"),"1")))return EINVAL;
 if((four_route&&(startgate_route||one_route))||(hud_route&&((four_route&&!countdown_route)||startgate_route||one_route)))return EINVAL;
 const char *cue104_choice=getenv("SSX3_NATIVE_TEST_AUDIO46_CUE104");
 int cue104_course=cue104_choice&&!strcmp(cue104_choice,"1");
 struct audio46_course8_loan cue104_loan={.section=-1};
 int e=0,native=0,matched=0,event_changed=0,map_bound=0,actor_open=0;
 int timer_open=0,input_open=0,course_open=0,viewport_open=0,hud_open=0,screen_activated=0,view_effects_open=0,effect_groups_open=0,dynamic_objects_open=0,split_occlusion_open=0,transp_retained=0;
 int cue104_surface_open=0,cue104_crowd2d_open=0,cue104_crowd3d_open=0;
 int pause_menu_open=0;unsigned pause_actions_before=0;
 struct ssx3_native_game_action_owner *pause_actions=NULL;
 int32_t saved_event=mode->event,saved_variant=mode->variant;
 struct ssx3_ui_context *selected_context=NULL;
 int32_t initial_stack=p->camera.frame_stack_index;
 uint32_t restore_stack_value=0;
 #define STATE2_CHECK(x) do{if(!(x)){fprintf(stderr,"PLAYER_STATE2_ASSERT line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 STATE2_CHECK(g->constructed&&g->state_service.current_present&&g->state_service.current==1&&
  !g->state_service.initialized&&!g->state_service.entry_incomplete&&!g->state_service.pending&&
  g->players&&g->players->human_count==(rival_route?1:2)&&g->players->player_count==2&&g->views&&g->views->camera_count==(rival_route?1:2)&&
  !g->ui&&!g->timer&&!g->course_input&&!g->course&&!g->viewport_effect&&!g->actor_registry&&
  !g->transition[0]&&!g->transition[1]&&!g->splash.splash[0]&&!g->splash.splash[1]&&
  !f->world_scripts.map_process&&g->script_channels==f->script_owner&&f->script_owner->course.channels_constructed);
 STATE2_CHECK(f->script_owner->course.entry_stage==4&&f->script_owner->course.groups&&
  f->script_owner->archives->slots[1].publication);
 STATE2_CHECK(mode->session==(multi_route?2:1)&&saved_event>=0&&saved_event<14&&
  (rival_route?((mode->category==5&&saved_event==4)||(mode->category==6&&saved_event==5)):mode->category==3));
 STATE2_CHECK(initial_stack>=0&&initial_stack<7);
 {int32_t entry=p->camera.frame_stack[initial_stack];STATE2_CHECK(entry>=0&&entry<2);restore_stack_value=p->camera.frame_flag_table[entry];}
 if(!rival_route&&!multi_route&&mode->event!=1){if(!ssx3_game_services_mode_event(services,1,&matched,&native)){e=native?native:EIO;goto done;}event_changed=1;}
 struct ssx3_game_configuration *config=NULL;
 if(!ssx3_game_services_configuration(services,&config,&native)){e=native?native:EIO;goto done;}
 f->stage="state2 reopen real HUD";
 e=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,g,config);if(f->gameplay_hud.game)hud_open=1;if(e)goto done;
 STATE2_CHECK(g->state_service.current_present&&g->state_service.current==1&&g->state_service.initialized);
 /* Earlier real Course phase state2/update stage6 ran CD870 -> D0B40
  * with event1 and session1, writing the handler0 score array. */
 if(multi_route){
  int32_t handler=-1;e=ssx3_game_mode_selected_handler(&p->game_mode,&handler);if(e)goto done;
  STATE2_CHECK(handler==9);
 }else STATE2_CHECK(rival_route||p->game_mode.handler0_scores_ready);
 f->stage="state2 reopen real Course, timer and input";
 e=ssx3_native_gameplay_open_course(g);if(g->course)course_open=1;if(e)goto done;
 e=ssx3_native_gameplay_open_timer(g);if(g->timer)timer_open=1;if(e)goto done;
 e=ssx3_native_gameplay_open_course_input(g);if(g->course_input)input_open=1;if(e)goto done;
 f->stage="state2 reopen real view effects";
 e=ssx3_native_gameplay_open_view_effects(g,&f->script_owner->observers);
 if(g->transition[0]||g->transition[1]||g->splash.splash[0]||g->splash.splash[1])view_effects_open=1;
 if(e)goto done;
 f->stage="state2 reopen viewport effect";
 e=ssx3_native_gameplay_open_viewport_effect(g,renderer);if(g->viewport_effect)viewport_open=1;if(e)goto done;
 f->stage="state2 rebind live World map and actor registry";
 e=ssx3_wscript_bind_map(&f->world_scripts,&f->world.maps);if(e)goto done;map_bound=1;
 if(cue104_course&&!g->crowd2d){f->stage="cue104 real CrowdMan2d owner";
  e=ssx3_native_gameplay_open_crowd2d_sound(g,f->sound->process);if(g->crowd2d)cue104_crowd2d_open=1;if(e)goto done;}
 if(cue104_course&&!g->crowd3d){f->stage="cue104 real CrowdMan3d owner";
  e=ssx3_native_gameplay_open_crowd3d(g);if(g->crowd3d)cue104_crowd3d_open=1;if(e)goto done;}
 if(go_route||script_sound_route||getenv("SSX3_NATIVE_TEST_HUD47_SPLIT")){e=ssx3_native_gameplay_open_effect_groups(g);if(g->effect_groups)effect_groups_open=1;if(e)goto done;}
 if(getenv("SSX3_NATIVE_TEST_HUD47_SPLIT")&&!g->occlusion){e=ssx3_native_gameplay_open_occlusion(g);if(g->occlusion)split_occlusion_open=1;if(e)goto done;}
 if((go_route||cue104_course||getenv("SSX3_NATIVE_TEST_HUD47_SPLIT"))&&!g->dynamic_objects){e=ssx3_native_gameplay_open_dynamic_objects(g);if(g->dynamic_objects)dynamic_objects_open=1;if(e)goto done;}
 if(cue104_course&&!g->surface_effects){f->stage="cue104 real surface effect owner";
  e=ssx3_native_gameplay_open_surface_effects(g,g->world->render);if(g->surface_effects)cue104_surface_open=1;if(e)goto done;}
 e=ssx3_native_gameplay_open_actor_registry(g);if(g->actor_registry)actor_open=1;if(e)goto done;
 e=ssx3_native_gameplay_bind_actor_script(g,&f->world_scripts);if(e)goto done;
 if(cue104_course){f->stage="cue104 real course0 section8 and paths";e=audio46_course8_open(f,&cue104_loan);if(e){audio46_course8_diagnostic(f,&cue104_loan,e);goto done;}}
 f->stage="state1 real idle updates through pending2";
 for(unsigned i=0;i<8&&!g->state_service.pending;i++){
  e=ssx3_gameplay_state_update_one(g);if(e)goto done;
 }
 STATE2_CHECK(g->state_service.current==1&&g->state_service.state_one_mode==4&&g->state_service.pending==2&&
  !g->state_service.pending_argument&&!g->state_service.state_one_update_stage);
 f->stage="state1 exit and state2 real entry";
 e=ssx3_gameplay_state_enter_two(g);if(e)goto done;
 STATE2_CHECK(g->state_service.current==2&&g->state_two.active&&g->state_two.stage==25&&
  !g->state_two.ready&&!g->state_service.pending&&!g->state_service.entry_incomplete&&
  p->camera.frame_stack_index==initial_stack+1&&g->ui->first_primary_context);
 if(!ready_route){
  f->stage="state2 pre-ready CAC90 request4";
  e=ssx3_gameplay_state_request_four(g,0);if(e)goto done;
  STATE2_CHECK(g->state_service.current==4&&!g->state_service.pending&&!g->state_service.entry_incomplete&&
   !g->state_two.active&&p->camera.frame_stack_index==initial_stack&&p->camera.frame_flags==restore_stack_value);
  fprintf(stderr,"PLAYER_STATE2_TO4_PASS actual_state1_idle_pending2 D4940_D6070 state2_not_ready CAC90_update_D66D0 state4 Source_stack_restore no_UI_or_frame_completion\n");
 }else{
  if(three_route){
   /* The genuine CCD60 allocation is invoked as a component after this
    * fixture reconstructed +34; original outer-loader ordering is not claimed. */
   f->stage="real CCD60 Replay recording allocation component";
   e=ssx3_native_gameplay_initialize_replay_recording(g);if(e)goto done;
   STATE2_CHECK(g->replay->recording_initialized&&g->replay->frames.frame_count==10&&g->replay->state==10);
   if(startup_route){
    /* D6070 supplies actual mode3 Players to this selected Sound
     * component; the original enclosing CC990 order remains unqualified. */
    f->stage="real 10C110 Sound startup component after D6070 Player reset";
    if(startup_component){int board_loaded=0;
     e=ssx3_native_sound_context_world_board(f->sound,&board_loaded);if(e)goto done;
     STATE2_CHECK(board_loaded&&f->sound->inherited.effects.states[1].state==1);
    }
    e=player_state3_sound_startup(f);if(e)goto done;
    if(startup_live){e=player_state3_sound_live_monitors(f);if(e)goto done;}
    if(startup_component){f->stage="rider Sound explicit component inputs";e=player_state3_rider_callbacks(f);if(e)goto done;}
    if(startup_reentry){
     f->stage="real Sound monitor/query retirement and startup component reuse";
     e=player_state3_sound_retire(f);if(e)goto done;
     e=ssx3_sound_gameplay_queries_close(f->sound);if(e)goto done;
     e=player_state3_sound_startup(f);if(e)goto done;
     fprintf(stderr,"PLAYER_STATE3_SOUND_REENTRY_PASS actual_116060 six_queries_retired real_10C110_reopen six_persistent_callbacks no_outer_course_loop_claim\n");
    }
   }
  }
  f->stage="state2 authored screen and selected menu component";
  struct ssx3_ui_context *context=g->state_two.hud_child;selected_context=context;
  STATE2_CHECK(context&&context->ops&&context->ops->activate&&(context->state_flags&0x20u));
  native=0;
  enum ssx3_native_ui_update_status ui_status=ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&native);
  screen_activated=context->first_screen!=NULL;
  if(ui_status!=SSX3_NATIVE_UI_UPDATE_OK){e=native?native:EIO;goto done;}
  STATE2_CHECK(((context->state_flags>>8)&0x3fu)==4u&&f->gameplay_hud.hud.hud->source_c94==-1.0f);
  fprintf(stderr,"PLAYER_STATE2_UI_FRAME_PASS actual_1A7630_1AB230_screen9_activation_transition_ticks HUD_A7170_early_return actual_input_owner\n");
  struct ssx3_ui_screen *screen=context->first_screen;STATE2_CHECK(screen);
  if(input_route){
   fprintf(stderr,"HUD47_INPUT_ATTACH_READY actual_State2_UI_owner wait_real_device_hotplug\n");fflush(stderr);
   (void)ssx3_native_process_input_latest(g->process->frontend->actions->input);
   uint32_t tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);double deadline=active_draw_time()+(physical_route?180.0:10.0);
   while(((context->state_flags>>8)&0x3fu)!=5u||
         !ssx3_native_controller_has_handle(g->process->frontend->actions->controller_slots[0]->device)||
         (!rival_route&&!ssx3_native_controller_has_handle(g->process->frontend->actions->controller_slots[1]->device))){
    e=hud47_input_tick(f,&tick);if(e)goto done;
    native=0;if(ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&native)!=SSX3_NATIVE_UI_UPDATE_OK){e=native?native:EIO;goto done;}
    if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
   }
  }else {native=0;if(!ssx3_ui_screen_set_active(screen,1,&native)){e=native?native:EIO;goto done;}}
  f->stage="state2 actual screen9 draw and renderer frame";
  e=state2_draw_screen9(g,context,renderer,banks);if(e)goto done;
  fprintf(stderr,"PLAYER_STATE2_SCREEN9_DRAW_PASS actual_registered_context authored_screen_commands two_renderer_frames component_scope_no_pixel_readback\n");
  f->stage="state2 authored pre-event graph inspection";
  struct ssx3_ui_menu *menu=NULL;
  if(!rival_route&&!multi_route){
   struct ssx3_ui_object *object=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("overlayMenu"));
   STATE2_CHECK(object&&object->definition&&object->definition->node_kind==3);
   menu=(struct ssx3_ui_menu *)object;
   STATE2_CHECK(menu->selected&&menu->selected->identifier==ssx3_ui_name_id("overlayOpt0"));
  }
  if(multi_route){
   const char *required[]={"topScore","title1","title2","name","vs","obj1","obj2","screendata"};
   for(unsigned i=0;i<sizeof required/sizeof *required;i++)if(!ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id(required[i]))){
    fprintf(stderr,"HUD47_MULTI_GRAPH_MISSING name=%s category=%d event=%d\n",required[i],mode->category,mode->event);
    e=ENODATA;goto done;
   }
   fprintf(stderr,"HUD47_MULTI_SCREEN_PASS actual_C7E00_context21_C0540_50multifs_pre_two_live_Humans_session2_filters4_5_native_UI_Vulkan\n");
  }
  if(input_route){
   const char *origin=getenv("SSX3_NATIVE_TEST_INPUT_ORIGIN");if(!origin||!*origin)origin="unverified";
   int32_t ports[2]={-1,-1};for(unsigned i=0;i<(rival_route?1u:2u);i++){
    native=0;if(!ssx3_game_services_active_controller(services,i,&ports[i],&native)){e=native?native:EIO;goto done;}
   }
   fprintf(stderr,"HUD47_INPUT_LIVE_IDENTITIES first=%d second=%d retained_second=%u\n",ports[0],ports[1],f->restore_second_controller);
   STATE2_CHECK(ports[0]==0&&(rival_route||(ports[1]==1&&f->restore_second_controller)));
   if(physical_route){
    (void)ssx3_test_hud47_physical_input(1);uint32_t physical_tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);double physical_deadline=active_draw_time()+30.0;
    for(;;){int status=ssx3_test_hud47_physical_input(0);if(status<0){e=-status;goto done;}if(status==2)break;
     e=hud47_input_tick(f,&physical_tick);if(e)goto done;
     if(active_draw_time()>physical_deadline){e=ETIMEDOUT;goto done;}
    }
   }
   if(controller_route){e=hud47_controller_zero_probe(f,"before_Continue");if(e)goto done;}
   fprintf(stderr,"HUD47_INPUT_READY origin=%s actual_State2_preevent_phase5 humans=%d context=%d press_Continue_on_controller waiting_real_UI_input\n",origin,g->players->human_count,rival_route?20:multi_route?21:9);fflush(stderr);
   f->stage="HUD47 host controller actual SDL action and pre-event UI path";
   uint32_t tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);double deadline=active_draw_time()+(physical_route?180.0:45.0);
   unsigned frames=0,notified=0,pending_frames=0;
   while(g->state_two.ready!=1||(rival_route&&g->state_two.hud_child)){
    e=hud47_input_tick(f,&tick);if(e)goto done;
    native=0;if(ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&native)!=SSX3_NATIVE_UI_UPDATE_OK){e=native?native:EIO;goto done;}
    if(g->ui->pending_primary&&g->ui->pending_primary->input_pending)++pending_frames;
    if(p->hud.screen_selection==(rival_route?3:1)&&!notified)++notified;
    e=ssx3_gameplay_hud_transition_tick(g);if(e)goto done;++frames;
    if(active_draw_time()>deadline){
     if(multi_route&&g->state_two.hud_child){
      struct ssx3_ui_context *live=g->state_two.hud_child;struct ssx3_ui_screen *active=live->first_screen;
      fprintf(stderr,"HUD47_MULTI_INPUT_TIMEOUT phase=%u ready=%u selection=%d pending=%u screens=%d\n",
       (unsigned)((live->state_flags>>8)&63u),g->state_two.ready,p->hud.screen_selection,live->input_pending,active!=NULL);
      if(active)for(size_t i=0;i<active->graph.count&&i<32;i++){
       struct ssx3_ui_object *o=active->graph.objects[i];if(!o)continue;
       fprintf(stderr,"HUD47_MULTI_NODE index=%zu id=%08x kind=%d flags=%08x\n",i,(unsigned)o->identifier,
        o->definition?(int)o->definition->node_kind:-1,(unsigned)o->flags);
      }
     }
     e=ETIMEDOUT;goto done;
    }
   }
   STATE2_CHECK(notified==1&&!p->hud.screen_selection&&(rival_route?(g->replay->state==14||g->replay->state==15):g->replay->state==13)&&frames>=2);
   if(multi_route){
    int down=1;deadline=active_draw_time()+10.0;
    while(down){
     e=hud47_input_tick(f,&tick);if(e)goto done;down=0;
     for(unsigned i=0;i<2;i++){
      struct ssx3_native_ui_controller *controller=p->frontend->actions->controller_slots[i];int pressed=0;
      if(!controller||!controller->actions||!controller->controls||!ssx3_native_action_test(controller->actions,controller->controls,0x7a,&pressed)){e=EIO;goto done;}
      down|=pressed;
     }
     if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
    }
   }
   if(rival_route){
    struct ssx3_native_ui_controller *controller=p->frontend->actions->controller_slots[0];
    int down=1;deadline=active_draw_time()+10.0;
    while(down){
     e=hud47_input_tick(f,&tick);if(e)goto done;
     if(!controller||!controller->actions||!controller->controls||!ssx3_native_action_test(controller->actions,controller->controls,0x7a,&down)){e=EIO;goto done;}
     if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
    }
    selected_context=NULL;screen_activated=0;
    STATE2_CHECK(!g->ui->pending_primary&&!g->players->sound_start_borrowers);
   }
   if(physical_route){
    deadline=active_draw_time()+10.0;
    for(;;){int status=ssx3_test_hud47_physical_input(0);if(status<0){e=-status;goto done;}if(status==4)break;
     e=hud47_input_tick(f,&tick);if(e)goto done;
     if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
    }
    fprintf(stderr,"HUD47_PHYSICAL_INPUT_PASS verified_live_nonvirtual_USB_or_Bluetooth_port0_same_connection_fresh_A_press_release_actual_UI_State2_ready no_whole_loader_claim\n");fflush(stderr);
   }
   if(controller_route){e=hud47_controller_zero_probe(f,"after_Continue");if(e)goto done;}
   fprintf(stderr,"HUD47_HOST_INPUT_PASS origin=%s context=%d real_SDL_controller_actions_menu_notify5_State2_ready frames=%u pending_frames=%u primary_retired=%d physical_acceptance_unqualified\n",origin,rival_route?20:multi_route?21:9,frames,pending_frames,!g->state_two.hud_child);
  }else{
  if(!menu){e=ENOTSUP;goto done;}
  native=0;if(!ssx3_ui_menu_action(menu,0,&native)){e=native?native:EIO;goto done;}
  STATE2_CHECK(p->hud.screen_selection==1&&!g->state_two.ready);
  f->stage="state2 real two-frame notification and Replay component";
  e=ssx3_gameplay_hud_transition_tick(g);if(e)goto done;
  STATE2_CHECK(p->hud.screen_selection==2&&!g->state_two.ready);
  e=ssx3_gameplay_hud_transition_tick(g);if(e)goto done;
  STATE2_CHECK(!p->hud.screen_selection&&g->state_two.ready==1&&g->replay->state==13);
  }
  if(three_route){
   /* One real CAC90 component call updates State2, admits pending3, runs
    * D66D0 then D65B0; it does not run the enclosing GameModule frame. */
   f->stage="CAC90 state2 ready to real state3 entry";
   e=ssx3_gameplay_state_step_course_transition(g);if(e)goto done;
   STATE2_CHECK(g->state_service.current==3&&g->state_service.previous==2&&
    !g->state_service.pending&&!g->state_service.entry_incomplete&&!g->state_two.active&&
    !g->state_three.stage&&g->replay->state==11&&g->players->state==4&&
    p->camera.frame_stack_index==initial_stack&&p->camera.frame_flags==restore_stack_value);
   /* One genuine 11E90 prefix through both Human input/control/animation
    * callbacks and mode3 Physics/pose/matrix passes. Later contact/history
    * callbacks and the Manager tick do not run. */
   f->stage="actual Manager ranking/proximity and two Human input/control/animation callbacks";
   struct ssx3_player_manager *manager=g->players;
   struct ssx3_player *rider[2]={manager->players[0],manager->players[1]};
   STATE2_CHECK(rider[0]&&rider[1]&&manager->humans[0]==rider[0]&&manager->humans[1]==rider[1]&&
    rider[0]->metrics&&rider[1]->metrics&&manager->ranking_kind==2);
   uint32_t saved_tick=manager->tick;int32_t signed_tick;memcpy(&signed_tick,&saved_tick,4);
   STATE2_CHECK(signed_tick%6==0); /* Required to qualify the real 14400 ranking branch. */
   int32_t scores[2];float elapsed_before[2];int refresh[2],mode70=0,retained_contacts=0;
   struct ssx3_player_impact_publication expected_impact[2];
   e=ssx3_native_gameplay_course_input_mode(g,&mode70);if(e)goto done;
   for(unsigned i=0;i<2;i++){
    scores[i]=rider[i]->excluded_845?-65535:rider[i]->metrics->statistics.total_score;
    elapsed_before[i]=rider[i]->contact_elapsed_4d0;
    expected_impact[i]=rider[i]->impact_publication;
    if(expected_impact[i].contact.object)++retained_contacts;
    expected_impact[i].contact.object=NULL;
    expected_impact[i].contact.collision_actor=NULL;expected_impact[i].contact.collision_definition=NULL;
    expected_impact[i].object_lifetime=expected_impact[i].actor_lifetime=NULL;expected_impact[i].query_owned=0;
    STATE2_CHECK(rider[i]->nearby.scene==&f->world.spatial);
    refresh[i]=(signed_tick%3==rider[i]->selection_index%3)||
     rider[i]->nearby.revision!=rider[i]->nearby.scene->revision||mode70==1||mode70==3;
   }
   STATE2_CHECK(refresh[0]||refresh[1]);
   size_t spatial_loans=f->world.spatial.query_owners;
   STATE2_CHECK(spatial_loans>=2);
   unsigned first=scores[0]<scores[1]?1u:0u;
   int preframe_done=0;
   if(sound_route){f->stage="actual Manager prefix through Sound, Danger, wake and spark";
    e=player_state3_sound_queries(f,&preframe_done);
   }else e=ssx3_player_manager_state3_through_effects(manager,&preframe_done);
   if(e)goto done;
   STATE2_CHECK(preframe_done&&!manager->state3_effect_frame.stage&&!manager->state3_course_progress.stage&&!manager->state3_pose_frame.stage&&!manager->state3_animation.stage&&!manager->state3_control.stage&&!manager->state3_input.stage&&
    !manager->state3_preframe.stage&&!manager->state3_prefix_stage&&
    manager->source_1c==179&&manager->previous_state==4&&manager->previous_phase==0&&manager->tick==saved_tick&&
    f->world.spatial.query_owners==spatial_loans);
   STATE2_CHECK(rider[first]->course_rank_164==0&&rider[1u-first]->course_rank_164==1);
   if(rider[0]->proximity[1].active)
    STATE2_CHECK(!memcmp(&rider[0]->proximity[1].distance,&rider[1]->proximity[0].distance,sizeof(float)));
   for(unsigned i=0;i<2;i++){
    enum ssx3_numeric_order order=ssx3_native_original_compare_f32(elapsed_before[i],0.0f);
    float expected=(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER)?
     ssx3_native_original_add_f32(elapsed_before[i],0x1.111112p-6f):elapsed_before[i];
    STATE2_CHECK(!rider[i]->frame_flag_45c&&!rider[i]->frame_flag_a64&&
     !rider[i]->impact_publication.contact.object&&
     !memcmp(&rider[i]->impact_publication,&expected_impact[i],sizeof expected_impact[i])&&
     rider[i]->collision_object_keys[0]==-1&&
     !memcmp(rider[i]->motion.position_990,g->world->render->particle_zero_37e0a0,sizeof rider[i]->motion.position_990)&&
     !memcmp(&rider[i]->contact_elapsed_4d0,&expected,sizeof expected));
    if(refresh[i])STATE2_CHECK(rider[i]->nearby.revision==rider[i]->nearby.scene->revision&&
     rider[i]->nearby.object_count>=0&&rider[i]->nearby.patch_count>=0&&rider[i]->nearby.other_count>=0);
    if(rider[i]->physics.mode==1)STATE2_CHECK(rider[i]->speed_limit_350==0x1.a0aaacp+11f);
   }
   fprintf(stderr,"PLAYER_STATE3_PLAYER_CALLBACKS_PASS 15440_14400_rank_pair two_24BA0_input_22140_22240_1F390_1F3A0_24CC0_1F3C0_1F430_24CD0_224C0 real_scene_lights_bones_animation_pose_matrices owners_retained contact_loans_released=%d count179 no_tick_or_following_frame\n",retained_contacts);
   for(unsigned i=0;i<2;i++)STATE2_CHECK(rider[i]->track.course_path&&rider[i]->reset.value_5fc<=12&&
    rider[i]->physics.effect_vectors.count==0&&!rider[i]->physics.effect_vectors.first_enabled&&!rider[i]->physics.effect_vectors.second_enabled);
   fprintf(stderr,"PLAYER_STATE3_COURSE_EFFECTS_PASS two_24CD0_real_projection_regions_history_metrics_focus two_224C0_real_setting_queries_lighting_Physics_reset no_Manager_tick\n");
   f->stage="actual state3 CAC90 update with live countdown179";
   e=ssx3_gameplay_state_step_course_transition(g);if(e)goto done;
   STATE2_CHECK(g->state_service.current==3&&!g->state_service.pending&&!g->state_three_update.stage&&g->players->source_1c==179);
   fprintf(stderr,"PLAYER_STATE3_WAIT_PASS actual_D4B50 live_counter179 no_Manager_tick_or_startgate_completion\n");
   STATE2_CHECK(selected_context&&selected_context->registered&&
    (selected_context->state_flags&0x20u)&&((selected_context->state_flags>>8)&0x3fu)==7u);
   f->stage="actual 1AAF80 primary retirement after state3 mark";
   e=ssx3_gameplay_ui_update_primary(&f->gameplay_hud);if(e)goto done;
   struct ssx3_ui_context *live=g->ui->first_primary_context;
   while(live&&live!=selected_context)live=live->next;
   STATE2_CHECK(!live);
   screen_activated=0;selected_context=NULL;
   if(pause_route){
    f->stage="HUD47 real DebugFont and MenuSys borrowed views";
    if(!g->views||!g->views->owned_views[0]||!g->views->owned_views[0]->manual||!f->script_owner){e=ENODATA;goto done;}
    pause_actions=g->views->owned_views[0]->manual->actions;
    if(!pause_actions||pause_actions!=p->frontend->actions){e=ENODATA;goto done;}
    if(!g->debug_font){e=ssx3_native_gameplay_open_debug_font(g);if(e)goto done;}
    if(g->menu){e=EBUSY;goto done;}
    pause_actions_before=pause_actions->player_borrowers;
    e=ssx3_native_gameplay_open_menu_after_views(g,&f->script_owner->observers,pause_actions);
    pause_menu_open=g->menu!=NULL;if(e)goto done;
    STATE2_CHECK(ssx3_native_gameplay_menu_ready(g)&&pause_actions->player_borrowers==pause_actions_before+1);
    f->stage="HUD47 real SDL pause Return and reopen";e=hud47_pause_host_component(f,banks);if(e)goto done;
    STATE2_CHECK(ssx3_native_gameplay_menu_ready(g)&&pause_actions->player_borrowers==pause_actions_before+1);
   }
   if(hud_route){
    /* 1A7630 performs the actual primary/secondary UI actor update and
     * the complete selected-domain A7170 callback with real live owners. */
    f->stage="State3 actual UI update with full selected HUD callback";
    struct ssx3_hud_notice *diagnostic_hud=f->gameplay_hud.hud.hud;
    fprintf(stderr,"PLAYER_STATE3_HUD_PREREQUISITES camera_flags=%08x script_channels=%p script_phase=%d hud=%p hud_flags=%08x banner_time=%g banner_id=%08x ui=%p ui_error=%d\n",
     (unsigned)p->camera.frame_flags,(void *)g->script_channels,
     g->script_channels?(int)atomic_load(&g->script_channels->execution_phase):-1,
     (void *)diagnostic_hud,diagnostic_hud?(unsigned)diagnostic_hud->hud_flags:0,
     diagnostic_hud?(double)diagnostic_hud->source_190:0.0,
     diagnostic_hud?(unsigned)diagnostic_hud->source_3b4:0,
     (void *)g->ui,g->ui?g->ui->native_error:0);
    STATE2_CHECK(!(p->camera.frame_flags&9u)&&g->script_channels&&
     atomic_load(&g->script_channels->execution_phase)==2&&diagnostic_hud);
    if(script_sound_route)STATE2_CHECK(diagnostic_hud->hud_flags&UINT32_C(0x10000));
    int ui_error=0;enum ssx3_native_ui_update_status status=
     ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&ui_error);
    fprintf(stderr,"PLAYER_STATE3_HUD_RESULT status=%d ui_error=%d engine_error=%d completed=%u hud_flags=%08x banner_time=%g lines=%d title_last=%d dimensions=%g,%g\n",
     (int)status,ui_error,g->ui->native_error,diagnostic_hud->frame_native_completed,
     (unsigned)diagnostic_hud->hud_flags,(double)diagnostic_hud->source_190,
     diagnostic_hud->source_3a4,diagnostic_hud->source_3a8,
     (double)diagnostic_hud->source_3ac,(double)diagnostic_hud->source_3b0);
    STATE2_CHECK(status==SSX3_NATIVE_UI_UPDATE_OK&&!ui_error&&!g->ui->native_error&&
     f->gameplay_hud.hud.hud->frame_native_completed&&
     f->gameplay_hud.hud.hud->source_c94==-1.0f&&
     (!(diagnostic_hud->hud_flags&UINT32_C(0x10000))||
      (diagnostic_hud->source_190>=0&&diagnostic_hud->source_3a4>=4&&diagnostic_hud->source_3a4<=5))&&
     g->players->source_1c==179&&
     p->course_progress.enabled==((f->gameplay_hud.hud.hud->hud_flags>>6)&1u));
    if(script_sound_route)STATE2_CHECK((diagnostic_hud->hud_flags&UINT32_C(0x10000))&&
     diagnostic_hud->source_190>=0&&diagnostic_hud->source_3a4>=4&&diagnostic_hud->source_3a4<=5);
    fprintf(stderr,"PLAYER_STATE3_HUD_FRAME_PASS real_1A7630_secondary_A7170 live_mode_timer_notice_profile_metrics_two_Humans_course_progress no_outer_game_frame\n");
    if(getenv("SSX3_NATIVE_TEST_HUD47_SPLIT")){f->stage="HUD47 real split Course radar method";e=hud47_split_method(f,banks,&transp_retained);if(e)goto done;}
    if(script_sound_route){f->stage="authored75 Sound ordered frame and real clock";
     e=player_state3_authored_sound_frame(f);if(e)goto done;
     f->stage="audio46 original-rule HUD meter and pitched playback";
     e=audio46_meter_probe(f);if(e)goto done;
     f->stage="authored125 paired WScript natural leave and reuse";
     e=player_state3_wscript_transp_component(f,banks,&transp_retained);if(e)goto done;}
   }
   if(go_route){f->stage="HUD47 natural countdown and GO";e=hud47_go_natural(f,banks);if(e)goto done;}
   if(four_route){
    /* CB080 deferred4, then CAC90: the existing pending target makes
     * Source skip D4B50. The earlier count179 update already ran once. */
    f->stage="actual state3 deferred4 CAC90 selection and entry";
    uint32_t tick_before=g->players->tick;
    e=ssx3_gameplay_state_request_deferred(g,4,0);if(e)goto done;
    STATE2_CHECK(g->state_service.pending==4&&!g->state_service.pending_argument&&g->players->source_1c==179);
    e=ssx3_gameplay_state_step_course_transition(g);if(e)goto done;
    STATE2_CHECK(g->state_service.current==4&&g->state_service.previous==3&&
     !g->state_service.pending&&!g->state_service.entry_incomplete&&!g->state_service.state_four_stage&&
     !g->state_three_update.stage&&g->players->state==5&&g->players->state_flag_15==1&&
     !g->players->state_flag_8c&&g->players->source_1c==179&&g->players->tick==tick_before&&
     g->views->previous_mode==4&&g->views->active_count==2);
    fprintf(stderr,"PLAYER_STATE3_TO4_COMPONENT_PASS deferred4_CAC90_skips_D4B50 CA030_exit_CA600_layout_D4C50_entry count179_unchanged no_natural_countdown no_outer_frame\n");
    if(countdown_route){
     if(cue104_course&&g->process->ai_paths.backing!=cue104_loan.loaded_path){f->stage="cue104 streamed course path changed";e=ENODATA;goto done;}
     const char *scene18_choice=getenv("SSX3_NATIVE_TEST_AUDIO46_SCENE18");
     int scene18_route=scene18_choice&&!strcmp(scene18_choice,"1");
     const char *native30_choice=getenv("SSX3_NATIVE_TEST_AUDIO46_NATIVE30");
     int native30_route=native30_choice&&!strcmp(native30_choice,"1");
     if(scene18_route&&native30_route){e=EINVAL;goto done;}
     f->stage=native30_route?"audio46 authored Native30":"audio46 scene18 or countdown";
     e=native30_route?audio46_native30_probe(f):scene18_route?audio46_scene18_probe(f):audio46_countdown_probe(f);if(e)goto done;}

   }
   if(startgate_route){f->stage="actual session1 startgate Sound component";e=player_state3_startgate_sound(f);if(e)goto done;}
   if(one_route){f->stage="actual countdown-one music Sound component";
    e=player_state3_countdown_one_music(f);if(e)goto done;}
   fprintf(stderr,"PLAYER_STATE3_ENTRY_COMPONENT_PASS CCD60_component Replay13 CAC90_D66D0_D65B0 Replay11 Manager_state4 Sound1145B0 StartlightBegin_lookup primary_1AAD80_1AAF80_real_retirement no_further_Manager_countdown no_full_UI_frame no_physical_input outer_loader_order_unqualified\n");
  }else{
   if(multi_route){
    f->stage="context21 actual 1AAD80 primary deactivation and C0B60 Sound join component";
    e=ssx3_native_ui_mark_primary_for_state(g->ui);if(e)goto done;
    double deadline=active_draw_time()+15.0;
    for(;;){
     e=ssx3_gameplay_ui_update_primary(&f->gameplay_hud);if(e)goto done;
     if(!g->state_two.hud_child)break;
     if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}e=active_draw_pump(f);if(e)goto done;
    }
    selected_context=NULL;screen_activated=0;
    STATE2_CHECK(!g->state_two.hud_child&&!g->ui->pending_primary&&!g->players->sound_start_borrowers&&
     f->sound->gameplay_start_tick_5404==ssx3_player_manager_tick(g->players));
    fprintf(stderr,"HUD47_MULTI_DEACTIVATE_PASS actual_1AAD80_1AAF80_C0B60_10A7F0_before_C4A10_viewport_HUD_child_unlink all_Sound_and_child_loans_retired component_scope\n");
   }
   e=ssx3_gameplay_state_update_two(g);if(e)goto done;
   STATE2_CHECK(g->state_service.pending==3&&!g->state_service.pending_argument);
   f->stage="state2 exit callback with pending3";
   if(rival_route){
    double deadline=active_draw_time()+30.0;
    do{
     e=ssx3_gameplay_state_exit_two(g);
     if(e==EBUSY){e=active_draw_pump(f);if(e)goto done;if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}}
     else break;
    }while(1);
   }else e=ssx3_gameplay_state_exit_two(g);
   if(e)goto done;
   STATE2_CHECK(!g->state_two.active&&p->camera.frame_stack_index==initial_stack&&p->camera.frame_flags==restore_stack_value&&
    g->state_service.current==2&&g->state_service.pending==3);
   if(input_route)fprintf(stderr,"HUD47_HOST_INPUT_RETIRE_PASS actual_State2_exit_menu_child_viewport_and_native_parents physical_acceptance_unqualified\n");
   else fprintf(stderr,"PLAYER_STATE2_MENU_COMPONENT_PASS authored_screen_menu_selected_notify5 two_real_callback_ticks Replay13 pending3 D66D0_Source_exit physical_input_not_claimed state3_entry_not_claimed\n");
  }
 }
 done:
 if(transp_retained){fprintf(stderr,"PLAYER_STATE2_RETAINED streamed section owns real World/actor/map parents error=%d\n",e);return e?e:EBUSY;}
 if(e)fprintf(stderr,"PLAYER_STATE2_FAILURE stage=%s error=%d current=%d pending=%d two_stage=%u two_error=%d active=%u reset_stage=%u reset_error=%d\n",
  f->stage?f->stage:"?",e,g->state_service.current,g->state_service.pending,g->state_two.stage,g->state_two.error,g->state_two.active,g->players->course_reset_stage,g->players->course_reset_error);
 if(e&&three_route)fprintf(stderr,"PLAYER_STATE3_FAILURE entry=%u/%d update=%u/%d gate=%u/%d speech=%u/%d music=%u/%d count=%d\n",
  g->state_three.stage,g->state_three.error,g->state_three_update.stage,g->state_three_update.error,
  f->sound->startgate.stage,f->sound->startgate.error,f->sound->startgate_speech.stage,f->sound->startgate_speech.error,
  f->sound->countdown_one.stage,f->sound->countdown_one.error,g->players->source_1c);
 /* On partial failure, actual state2 cancellation owns its retained Script
  * loan and Source stack. Never clear cursors or assume an unfinished abort. */
 if(g->players&&g->players->frame.active){int x=0;double deadline=active_draw_time()+15.0;
  do{x=ssx3_player_manager_frame_abort(g->players);if(!g->players->frame.active)break;
   if(x!=EBUSY&&x!=EAGAIN)break;int pump=active_draw_pump(f);if(pump){x=pump;break;}
   if(active_draw_time()>deadline){x=ETIMEDOUT;break;}
  }while(1);
  if(!e)e=x;
  if(g->players->frame.active){fprintf(stderr,"HUD47_GO_RETAINED Manager frame first_error=%d abort=%d\n",e,x);_Exit(1);}
 }
 if(g->players&&g->players->state3_effect_frame.stage){
  fprintf(stderr,"PLAYER_STATE3_EFFECT_FAILURE stage=%u index=%u error=%d course=%u/%u/%d\n",g->players->state3_effect_frame.stage,g->players->state3_effect_frame.index,g->players->state3_effect_frame.error,
   g->players->state3_course_progress.stage,g->players->state3_course_progress.index,g->players->state3_course_progress.error);
  int x=ssx3_player_manager_state3_through_effects_abort(g->players);if(!e)e=x;
 }
 if(g->players&&g->players->state3_pose_frame.stage){
  fprintf(stderr,"PLAYER_STATE3_POSE_FAILURE stage=%u index=%u error=%d\n",g->players->state3_pose_frame.stage,g->players->state3_pose_frame.index,g->players->state3_pose_frame.error);
  int x=ssx3_player_manager_state3_through_pose_abort(g->players);if(!e)e=x;
 }
 if(g->players&&g->players->state3_animation.stage){
  fprintf(stderr,"PLAYER_STATE3_CALLBACK_FAILURE animation=%u/%d control=%u/%d input=%u/%d preframe=%u/%d prefix=%u/%d\n",
   g->players->state3_animation.stage,g->players->state3_animation.error,g->players->state3_control.stage,g->players->state3_control.error,
   g->players->state3_input.stage,g->players->state3_input.error,g->players->state3_preframe.stage,g->players->state3_preframe.error,
   g->players->state3_prefix_stage,g->players->state3_prefix_error);
  int x=ssx3_player_manager_state3_through_animation_abort(g->players);if(!e)e=x;
 }
 if(g->state_service.state_four_stage>=100){int x=ssx3_gameplay_state_abort_four_from_three(g);if(!e)e=x;}
 if(g->state_three_update.stage){int x=0;double deadline=active_draw_time()+15.0;
  do{x=ssx3_gameplay_state_abort_three_update(g);if(!g->state_three_update.stage)break;
   if(x!=EBUSY&&x!=EAGAIN)break;int pump=active_draw_pump(f);if(pump){x=pump;break;}
   if(active_draw_time()>deadline){x=ETIMEDOUT;break;}
  }while(1);
  if(!e)e=x;
  if(g->state_three_update.stage){fprintf(stderr,"HUD47_GO_RETAINED State3 Sound first_error=%d abort=%d\n",e,x);_Exit(1);}
 }
 if(g->state_three.stage){int x=ssx3_gameplay_state_abort_three(g);if(!e)e=x;}
 if(g->state_two.active){int x=0;
  if(rival_route){double deadline=active_draw_time()+30.0;
   do{x=ssx3_gameplay_state_abort_two(g);if(x!=EBUSY)break;
    int pump=active_draw_pump(f);if(pump){x=pump;break;}if(active_draw_time()>deadline){x=ETIMEDOUT;break;}
   }while(g->state_two.active);
  }else x=ssx3_gameplay_state_abort_two(g);
  if(!e)e=x;
 }
 if(screen_activated&&!g->state_two.active&&g->ui){
  struct ssx3_ui_context *c=g->ui->first_primary_context;int x=0;
  while(c&&c!=selected_context)c=c->next;
  if(c&&(!c->ops||!c->ops->close_screens))x=ENODATA;
  else if(c&&!c->ops->close_screens(c,&native))x=native?native:EIO;
  if(!e)e=x;
 }
 if(f->sound->gameplay_query_start.stage){int x=ssx3_sound_gameplay_queries_abort_start(f->sound);if(!e)e=x;}
 if(script_sound_route){int consumed=0,x=ssx3_sound_gameplay_pending_music_abort(f->sound,&consumed);
  if(!consumed&&!e)e=x?x:EBUSY;else if(x&&!e)e=x;}
 if(cue104_course&&f->sound->source_update_active){int x=0;double frame_deadline=active_draw_time()+30.0;
  while(f->sound->source_update_active&&active_draw_time()<frame_deadline){
   x=ssx3_native_sound_context_update_initial(f->sound);
   if(x&&x!=EBUSY)break;
   if(f->sound->source_update_active){x=active_draw_pump(f);if(x)break;}
  }
  if(!x&&f->sound->source_update_active)x=ETIMEDOUT;
  if(x||f->sound->source_update_active){fprintf(stderr,"AUDIO46_CUE104_SOUND_FRAME_RETAINED error=%d first=%d active=%u phase=%u\n",x,e,f->sound->source_update_active,f->sound->source_update_phase);if(!e)e=x?x:EBUSY;_Exit(1);}
 }
 if(startup_route&&!f->sound->gameplay_query_start.stage&&!f->sound->gameplay_begin_tail.stage){int x=player_state3_sound_retire(f);if(!e)e=x;}
 if(f->sound->gameplay_queries){int x=ssx3_sound_gameplay_queries_close(f->sound);if(!e)e=x;}
 if(cue104_course&&(f->sound->source_update_active||f->sound->gameplay_queries||f->sound->gameplay_reset.stage||f->sound->gameplay_query_start.stage)){
  fprintf(stderr,"AUDIO46_CUE104_SOUND_PARENT_RETAINED first=%d queries=%d reset=%u start=%u\n",e,f->sound->gameplay_queries!=NULL,f->sound->gameplay_reset.stage,f->sound->gameplay_query_start.stage);_Exit(1);}
 if(cue104_course&&course_open&&g->course&&g->course->loading_phase){
  int x=0,ready=0;double close_deadline=active_draw_time()+30.0;cue104_loan.stage="complete admitted Course before close";
  while(!ready&&!x&&active_draw_time()<close_deadline){x=ssx3_native_gameplay_step_course_load(g,&ready);if(!x&&!ready)x=active_draw_pump(f);}
  if(!x&&!ready)x=ETIMEDOUT;if(!x)x=ssx3_course_requests_tick(&g->course->requests);
  if(x){audio46_course8_diagnostic(f,&cue104_loan,x);if(!e)e=x;_Exit(1);}
 }
 if(cue104_course&&course_open){int x=ssx3_native_gameplay_close_course(g);if(!e)e=x;
  if(x||g->course){struct ssx3_course_requests *requests=g->course?&g->course->requests:NULL;
   fprintf(stderr,"AUDIO46_CUE104_COURSE_PARENT_RETAINED error=%d first=%d loading=%u query=%d release=%u completion=%u producer=%u select=%u active=%u budget=%u transition=%u\n",x,e,g->course?g->course->loading_phase:0,f->sound->gameplay_queries!=NULL,requests?requests->release_pending:0,requests?requests->completion_stage:0,requests?requests->producer_pending:0,requests?requests->select_phase:0,requests?requests->active_pass:0,requests?requests->budget_pending:0,requests?requests->transition_phase:0);_Exit(1);}course_open=0;}
 if(cue104_course&&(cue104_loan.requested||cue104_loan.track||cue104_loan.sound||cue104_loan.markers||cue104_loan.sky||cue104_loan.occlusion||cue104_loan.group3||cue104_loan.group9||cue104_loan.request3||cue104_loan.request9||cue104_loan.course_started)){
  int x=audio46_course8_close(f,banks,&cue104_loan,&actor_open);if(x)audio46_course8_diagnostic(f,&cue104_loan,x);if(!e)e=x;
  if(x||cue104_loan.requested||cue104_loan.track||cue104_loan.sound||cue104_loan.markers||cue104_loan.sky||cue104_loan.occlusion||cue104_loan.group3||cue104_loan.group9||cue104_loan.request3||cue104_loan.request9||cue104_loan.course_started){fprintf(stderr,"AUDIO46_CUE104_COURSE_RETAINED error=%d first=%d section=%d requested=%d track=%d sound=%d markers=%d\n",x,e,cue104_loan.section,cue104_loan.requested,cue104_loan.track,cue104_loan.sound,cue104_loan.markers);_Exit(1);}
 }
 if(pause_route&&(g->ui_frame.stage||g->pause_frame.stage||g->pause_frame.context||g->pause_frame.stack_owned||g->pause_frame.sound)){int x=ssx3_gameplay_frame_ui_abort(g);if(!e)e=x;}
 if(hud_open){int x=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(!e)e=x;}
 if(pause_menu_open){int x=ssx3_native_gameplay_close_menu_component(g);if(!e)e=x;
  if(x||!ssx3_native_gameplay_menu_children_retired(g)||!pause_actions||pause_actions->player_borrowers!=pause_actions_before){
   fprintf(stderr,"HUD47_PAUSE_MENU_RETAINED error=%d first=%d borrowers=%u expected=%u\n",x,e,pause_actions?pause_actions->player_borrowers:0,pause_actions_before);
   _Exit(1);
  }
  fprintf(stderr,"HUD47_PAUSE_MENU_RETIRE_PASS real_controller_loan_released borrowed_views_retained\n");
 }
 if(view_effects_open){int x=ssx3_native_gameplay_close_view_effects(g);if(!e)e=x;}
 if(viewport_open){int x=ssx3_native_gameplay_close_viewport_effect(g);if(!e)e=x;}
 if(actor_open){int x=ssx3_native_gameplay_close_actor_registry(g);if(!e)e=x;}
 if(cue104_crowd3d_open){int x=ssx3_native_gameplay_close_crowd3d(g);if(!e)e=x;
  if(x||g->crowd3d){fprintf(stderr,"AUDIO46_CUE104_CROWD3D_RETAINED error=%d first=%d actor_registry=%d\n",x,e,g->actor_registry!=NULL);_Exit(1);}}
 if(cue104_crowd2d_open){int x=ssx3_native_gameplay_close_crowd2d(g);if(!e)e=x;
  if(x||g->crowd2d){fprintf(stderr,"AUDIO46_CUE104_CROWD2D_RETAINED error=%d first=%d actor_registry=%d model_borrowers=%zu\n",x,e,g->actor_registry!=NULL,f->world.render->renderer->owner->crowd2d_model_borrowers);_Exit(1);}}
 if(cue104_surface_open){int x=ssx3_native_gameplay_close_surface_effects(g);if(!e)e=x;
  if(x||g->surface_effects){fprintf(stderr,"AUDIO46_CUE104_SURFACE_RETAINED error=%d first=%d\n",x,e);_Exit(1);}}
 if(effect_groups_open){int x=ssx3_native_gameplay_close_effect_groups(g);if(!e)e=x;}
 if(dynamic_objects_open){int x=ssx3_native_gameplay_close_dynamic_objects(g);if(!e)e=x;}
 if(split_occlusion_open){int x=ssx3_native_gameplay_close_occlusion(g);if(!e)e=x;}
 if(map_bound){int x=ssx3_wscript_unbind_map(&f->world_scripts);if(!e)e=x;}
 if(input_open){int x=ssx3_native_gameplay_close_course_input(g);if(!e)e=x;}
 if(course_open){int x=ssx3_native_gameplay_close_course(g);if(!e)e=x;}
 if(timer_open){int x=ssx3_native_gameplay_close_timer(g);if(!e)e=x;}
 if(!g->state_two.active&&!g->state_service.state_one_update_stage){struct ssx3_native_file_result result={0};int x=0;
  if(!ssx3_script_course_close(f->script_owner,&result,&native))x=native?native:EIO;
  if(!e)e=x;
 }
 if(event_changed&&!g->state_two.active&&!g->state_service.state_four_stage&&!g->state_service.state_one_update_stage){int x=0;
  if(!ssx3_game_services_mode_event(services,saved_event,&matched,&native))x=native?native:EIO;
  if(!x)x=ssx3_game_mode_selection_set_variant(mode,saved_variant);
  if(!e)e=x;
 }
 if(e)fprintf(stderr,"PLAYER_STATE2_STOP stage=%s error=%d current=%d pending=%d two_stage=%u two_error=%d active=%u\n",
  f->stage?f->stage:"?",e,g->state_service.current,g->state_service.pending,g->state_two.stage,g->state_two.error,g->state_two.active);
 #undef STATE2_CHECK
 return e;
}
