#include "native_sound_player_finish.h"
#include "native_player_collision.h"
#include "native_gameplay_ordering.h"
#include "native_gameplay_course.h"
#include "native_gameplay_course_phase.h"
/* World normally owns this independent WScript producer/consumer frame.
 * The fixture admits it only when prior real Player operations queued work;
 * active Mission/VM or missing World owners remain explicit native errors. */
static int finish28_wscript_pending(struct player_speech_fixture *f)
{
 if(f->world_scripts.event_count<0)return EINVAL;
 if(!f->world_scripts.event_count)return 0;
 return ssx3_wscript_process_frame(&f->world_scripts,&f->world.parent.grid.world);
}
/* Original BAM8 course paths with the current real BAM collision component.
 * This qualifies a course-path component, not a production course transition. */
static int finish28_paths(struct player_speech_fixture *f,int restore)
{
 unsigned char *bytes=NULL;size_t size=0;int e=0;
 if(restore){size=f->original_track_size;bytes=malloc(size);if(bytes)memcpy(bytes,f->original_track,size);}
 else{
  const char *dir=getenv("SSX3_NATIVE_TEST_BAM8_DIR");if(!dir)return ENODATA;
  char path[512];if(snprintf(path,sizeof path,"%s/14-00000008.bin",dir)>=(int)sizeof path)return ENAMETOOLONG;
  FILE *file=fopen(path,"rb");if(!file)return errno?errno:ENOENT;
  if(fseek(file,0,SEEK_END)){fclose(file);return EIO;}long n=ftell(file);
  if(n<=0||fseek(file,0,SEEK_SET)){fclose(file);return EIO;}
  size=(size_t)n;bytes=malloc(size);
  if(bytes&&fread(bytes,1,size,file)!=size)e=EIO;
  if(fclose(file)&&!e)e=EIO;
 }
 if(!bytes&&!e)e=ENOMEM;
 if(!e)e=ssx3_ai_paths_replace(&f->game.process->ai_paths,f->game.players,&f->game.process->player,&bytes,size);
 free(bytes);return e;
}
/* Shared authored junction driver. Callers establish the real mode/roster,
 * restore the AIPaths owner and abort any retained frame on failure. */
static int finish28_junction(struct player_speech_fixture *f,int stop_at_finish)
{
 struct ssx3_player_manager *m=f->game.players;int e=0,done=0;
 const struct ssx3_player_track_data *data=&f->game.process->ai_paths.data;
 const struct ssx3_player_track_path *path=NULL;const struct ssx3_player_track_region *finish=NULL;
 for(size_t i=0;i<data->secondary_count&&!finish;i++)for(size_t j=0;j<data->secondary[i].region_count;j++)
  if(data->secondary[i].regions[j].kind==1){path=&data->secondary[i];finish=&path->regions[j];break;}
 if(!finish){e=ENODATA;return e;}
 /* Keep the actual junction sample through incoming-path retirement.
  * EACB0 admits equal bounds; it deliberately declines decreasing bounds. */
 for(unsigned step=0;step<3;step++){
  f->stage="finish28 actual motion across original course junction";
  float position[4],distance=ssx3_native_original_sub_f32(path->length,finish->begin);
  e=ssx3_player_track_point(path,distance,position,NULL);if(e)return e;
  for(unsigned i=0;i<2;i++){
   struct ssx3_player *p=m->humans[i];float delta[4];
   for(unsigned j=0;j<4;j++)delta[j]=ssx3_native_original_sub_f32(position[j],p->motion.position[j]);
   e=ssx3_player_motion_displace(&p->motion,delta);if(e)return e;
  }
  uint32_t tick=m->tick;
  f->stage="finish28 original secondary reselection and complete Manager finish frame";
  e=manager28_pump_frame(f,&done);if(e)return e;
  if(!done||m->tick!=tick+1||m->frame.active||f->sound->finish_operation.stage||m->sound_start_borrowers){e=EIO;return e;}
  if(stop_at_finish){int ready=0;e=ssx3_gameplay_ordering_competitors_ready(m,&ready);if(e)return e;if(ready)break;}
 }
 for(unsigned i=0;i<2;i++){
  struct ssx3_player *p=m->humans[i];
  if(p->track.course_path!=path||ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f)==SSX3_NUM_LESS){
   ptrdiff_t secondary=-1;for(size_t j=0;j<data->secondary_count;j++)if(p->track.course_path==&data->secondary[j])secondary=(ptrdiff_t)j;
   fprintf(stderr,"FINISH28_NOT_REACHED player=%u secondary=%td remaining=%g contact=%g finish=%g\n",i,
    secondary,(double)p->track.course_remaining,(double)p->contact_elapsed_4d0,(double)finish->begin);
   e=ENODATA;return e;}
  struct ssx3_game_view_chase_controller *c=f->game.views->controllers[i];
  if(!c||c->last_added!=0x44){e=EIO;return e;}
 }
 return 0;
}
/* ASS1 is the selected course5. 35630 rebinds each Player through the
 * actual selection's authored spawn after a component motion input; no path
 * or cursor is supplied. Source 35870 then selects each real junction. */
static int threshold28_paths(struct player_speech_fixture *f);
/* Component movement retains the separation authored for the two real ASS1
 * Human start entries. Category4's course reset places both on the same
 * drop-point, so this occurs before the first paired Manager frame. */
static int handler2_authored_offsets(struct player_speech_fixture *f,float offsets[2][4],int place)
{
 const struct ssx3_player_track_data *d=&f->game.process->ai_paths.data;
 const struct ssx3_player_track_spawn *spawn[2]={NULL,NULL};
 for(size_t j=0;j<d->spawn_count;j++)for(unsigned i=0;i<2;i++)
  if(d->spawns[j].type==1&&d->spawns[j].player==(int32_t)i)spawn[i]=&d->spawns[j];
 if(!spawn[0]||(f->game.players->human_count>1&&!spawn[1]))return ENODATA;
 for(unsigned i=0;i<(unsigned)f->game.players->human_count;i++){
  struct ssx3_player *p=f->game.players->humans[i];if(!p||p->selection_index!=(int32_t)i)return ENODATA;
  float delta[4];
  for(unsigned j=0;j<3;j++){
   offsets[i][j]=ssx3_native_original_sub_f32(spawn[i]->position[j],spawn[0]->position[j]);
   delta[j]=ssx3_native_original_sub_f32(spawn[i]->position[j],p->motion.position[j]);
  }
  offsets[i][3]=delta[3]=0.0f;
  if(place){int e=ssx3_player_motion_displace(&p->motion,delta);if(e)return e;}
 }
 return 0;
}
static int handler2_move_sample(struct ssx3_player *p,const float sample[4],const float offset[4])
{
 float delta[4];for(unsigned j=0;j<4;j++){
  float target=ssx3_native_original_add_f32(sample[j],offset[j]);
  delta[j]=ssx3_native_original_sub_f32(target,p->motion.position[j]);
 }
 int e=ssx3_player_motion_displace(&p->motion,delta);if(e)return e;
 if(p->physics.mode==1){
  /* 23DA0 is the real Human impulse entry. A zero component impulse
   * leaves velocity unchanged but invokes its real 14A90 trajectory
   * configure at the newly displaced position; without it, 41590 writes
   * the old ContactPhysics position back on the next frame. */
  if(!p->manager_owner||!p->player_class||!p->player_class->apply_impulse)return ENODATA;
  struct ssx3_player_reset_services services={0};
  e=ssx3_player_manager_course_reset_inputs(p->manager_owner,&services);if(e)return e;
  static const float impulse[4]={0.0f,0.0f,0.0f,0.0f};
  e=p->player_class->apply_impulse(p,&services,impulse);if(e)return e;
 }
 return 0;
}
static int handler2_finish28_junction(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;
 const struct ssx3_player_track_data *d=&f->game.process->ai_paths.data;
 if(d->secondary_count<3)return ENODATA;
 const struct ssx3_player_track_path *incoming=&d->secondary[2],*middle=&d->secondary[0],*finish=&d->secondary[1];
 const struct ssx3_player_track_region *region=NULL;
 for(size_t i=0;i<finish->region_count;i++)if(finish->regions[i].kind==1){region=&finish->regions[i];break;}
 if(!region)return ENODATA;
 float offsets[2][4];int e=handler2_authored_offsets(f,offsets,0);if(e)return e;
 float incoming_end=ssx3_native_original_sub_f32(incoming->length,ssx3_player_track_length(incoming));
 float sample[4],distance=ssx3_native_original_sub_f32(incoming->length,ssx3_native_original_add_f32(incoming_end,500.0f));
 e=ssx3_player_track_point(incoming,distance,sample,NULL);if(e)return e;
 for(unsigned i=0;i<(unsigned)m->human_count;i++){
  struct ssx3_player *p=m->humans[i];e=handler2_move_sample(p,sample,offsets[i]);if(e)return e;
  e=ssx3_player_reset_track(p,d,&f->game.process->player,0);if(e)return e;
  if(p->track.course_path!=incoming)return ENODATA;
 }
 unsigned phase=0,step=0;
 e=ssx3_player_track_point(middle,0.0f,sample,NULL);if(e)return e;
 for(step=0;step<65;step++){
  f->stage="handler2 ASS1 first real Source junction";
  for(unsigned i=0;i<(unsigned)m->human_count;i++){e=handler2_move_sample(m->humans[i],sample,offsets[i]);if(e)goto failed;}
  uint32_t tick=m->tick;int done=0;e=manager28_pump_frame(f,&done);if(e)goto failed;
  if(!done||m->tick!=tick+1u||m->frame.active||f->sound->finish_operation.stage||m->sound_start_borrowers){e=EIO;goto failed;}
  if(m->humans[0]->track.course_path==middle&&(m->human_count==1||m->humans[1]->track.course_path==middle))break;
 }
 if(step==65){e=ETIMEDOUT;goto failed;}
 phase=1;
 float length=ssx3_player_track_length(middle);
 for(float along=2000.0f;along<length-4000.0f;along+=2000.0f){
  step=(unsigned)(along/2000.0f);f->stage="handler2 ASS1 middle path source projection";
  e=ssx3_player_track_point(middle,along,sample,NULL);if(e)goto failed;
  for(unsigned i=0;i<(unsigned)m->human_count;i++){e=handler2_move_sample(m->humans[i],sample,offsets[i]);if(e)goto failed;}
  uint32_t tick=m->tick;int done=0;e=manager28_pump_frame(f,&done);if(e)goto failed;
  if(!done||m->tick!=tick+1u||m->frame.active||f->sound->finish_operation.stage||m->sound_start_borrowers){e=EIO;goto failed;}
  if(m->humans[0]->track.course_path!=middle||(m->human_count>1&&m->humans[1]->track.course_path!=middle)){e=ENODATA;goto failed;}
 }
 /* Each real Human crosses the exact finish junction separately. Park the
  * other at an authored sample, keeping both real collision owners live. */
 float park[4],approach[4],after[4],before[4],zero[4]={0};
 e=ssx3_player_track_point(middle,length-4000.0f,park,NULL);if(e)goto failed;
 e=ssx3_player_track_point(middle,length-2000.0f,approach,NULL);if(e)goto failed;
 /* 360E0's local-length minus 200 gate must request 35870 with
  * skip_current; hold the corrected sample halfway inside that interval,
  * before the zero-width finish marker. */
 float near_end_sample=ssx3_native_original_mul_f32(200.0f,0.5f);
 e=ssx3_player_track_point(middle,ssx3_native_original_sub_f32(length,near_end_sample),before,NULL);if(e)goto failed;
 for(unsigned i=0;i<(unsigned)m->human_count;i++){e=handler2_move_sample(m->humans[i],park,offsets[i]);if(e)goto failed;}
 {uint32_t tick=m->tick;int done=0;e=manager28_pump_frame(f,&done);if(e)goto failed;
  if(!done||m->tick!=tick+1u||m->frame.active||f->sound->finish_operation.stage||m->sound_start_borrowers){e=EIO;goto failed;}}
 e=ssx3_player_track_point(finish,3000.0f,after,NULL);if(e)goto failed;
 distance=ssx3_native_original_sub_f32(finish->length,region->begin);
 e=ssx3_player_track_point(finish,distance,sample,NULL);if(e)goto failed;
 for(unsigned player=0;player<(unsigned)m->human_count;player++){
  phase=2+player;
  /* Calibrate against complete Physics frames while still 2000 local units
   * before the junction.  The accepted error is one quarter of 360E0's
   * 200-unit near-end interval; 35870 must not yet have left middle. */
  float correction[4]={0};int calibrated=0;
  for(step=0;step<12;step++){
   f->stage="handler2 ASS1 measured individual approach";
   e=handler2_move_sample(m->humans[0],player?after:approach,player?zero:correction);if(e)goto failed;
   if(m->human_count>1){e=handler2_move_sample(m->humans[1],player?approach:park,player?correction:zero);if(e)goto failed;}
   uint32_t tick=m->tick;int done=0;e=manager28_pump_frame(f,&done);if(e)goto failed;
   if(!done||m->tick!=tick+1u||m->frame.active||f->sound->finish_operation.stage||m->sound_start_borrowers){e=EIO;goto failed;}
   struct ssx3_player *p=m->humans[player];
   if(p->track.course_path!=middle){e=ENODATA;goto failed;}
   float nearest[4],separation=0.0f,along=0.0f;
   e=ssx3_player_track_nearest(middle,p->motion.position,nearest,&separation,1,&along);if(e)goto failed;
   float diff=ssx3_native_original_sub_f32(along,ssx3_native_original_sub_f32(length,2000.0f));
   if(diff<0.0f)diff=ssx3_native_original_negate_f32(diff);
   for(unsigned j=0;j<3;j++){
    float error=ssx3_native_original_sub_f32(approach[j],p->motion.position[j]);
    correction[j]=ssx3_native_original_add_f32(correction[j],error);
   }
   enum ssx3_numeric_order error_order=ssx3_native_original_compare_f32(diff,50.0f);
   enum ssx3_numeric_order previous_order=ssx3_native_original_compare_f32(p->track.course_remaining_previous,region->begin);
   if((error_order==SSX3_NUM_LESS||error_order==SSX3_NUM_EQUAL)&&previous_order==SSX3_NUM_GREATER){calibrated=1;break;}
  }
  if(!calibrated){e=ETIMEDOUT;goto failed;}
  /* Continue feedback from observed Physics, preserving real velocity,
   * source cursor, contact, event and completion. */
  int first_entry=0;
  for(step=0;step<65;step++){
   f->stage="handler2 ASS1 feedback approach to real finish junction";
   e=handler2_move_sample(m->humans[0],player?after:before,player?zero:correction);if(e)goto failed;
   if(m->human_count>1){e=handler2_move_sample(m->humans[1],player?before:park,player?correction:zero);if(e)goto failed;}
   uint32_t tick=m->tick;int done=0;e=manager28_pump_frame(f,&done);if(e)goto failed;
   if(!done||m->tick!=tick+1u||m->frame.active||f->sound->finish_operation.stage||m->sound_start_borrowers){e=EIO;goto failed;}
   struct ssx3_player *p=m->humans[player];
   enum ssx3_numeric_order contact=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
   if(p->track.course_path==finish&&!first_entry){
    first_entry=1;
    fprintf(stderr,"HANDLER2_FIRST_FINISH_PATH player=%u tick=%u step=%u cursor=%d remaining=%g previous=%g contact=%g position=%g/%g/%g velocity=%g/%g/%g\n",
     player,m->tick,step,p->track.course_cursor.segment,(double)p->track.course_remaining,(double)p->track.course_remaining_previous,
     (double)p->contact_elapsed_4d0,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],
     (double)p->velocity[0],(double)p->velocity[1],(double)p->velocity[2]);
   }
   if(p->track.course_path==finish&&contact!=SSX3_NUM_LESS&&contact!=SSX3_NUM_UNORDERED)break;
   for(unsigned j=0;j<3;j++){
    float error=ssx3_native_original_sub_f32(before[j],m->humans[player]->motion.position[j]);
    correction[j]=ssx3_native_original_add_f32(correction[j],error);
   }
  }
  if(step==65){e=ETIMEDOUT;goto failed;}
 }
 for(unsigned i=0;i<(unsigned)m->human_count;i++){
  struct ssx3_game_view_chase_controller *c=f->game.views->controllers[i];
  if(!c||c->last_added!=0x44){e=EIO;goto failed;}
 }
 return 0;
failed:
 fprintf(stderr,"HANDLER2_JUNCTION_FAILURE error=%d phase=%u step=%u tick=%u state_ticks=%d frame=%u/%u target=%g/%g/%g finish=%g\n",
  e,phase,step,m->tick,m->state_ticks,m->frame.stage,m->frame.index,(double)sample[0],(double)sample[1],(double)sample[2],(double)region->begin);
 for(unsigned i=0;i<(unsigned)m->human_count;i++){
  const struct ssx3_player *p=m->humans[i];if(!p)continue;
  ptrdiff_t actual=-1;for(size_t j=0;j<d->secondary_count;j++)if(p->track.course_path==&d->secondary[j])actual=(ptrdiff_t)j;
  fprintf(stderr,"HANDLER2_JUNCTION_PLAYER player=%u path=%td cursor=%d remaining=%g previous=%g regions=%u contact=%g effect=%u disqualified=%d position=%g/%g/%g velocity=%g/%g/%g\n",
   i,actual,p->track.course_cursor.segment,(double)p->track.course_remaining,(double)p->track.course_remaining_previous,
   p->reset.value_5fc,(double)p->contact_elapsed_4d0,p->effect_owner_active,p->score_disqualified_4e0,
   (double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],
   (double)p->velocity[0],(double)p->velocity[1],(double)p->velocity[2]);
 }
 return e;
}
static int player_finish28_case(struct player_speech_fixture *f,int session,int event)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 int e=0,changed=0,done=0,mode_started=0,mode_changed=0,native=0,accepted=0;
 struct ssx3_game_services_owner *provider=f->sound->process->services;
 struct ssx3_game_mode_selection saved_mode=mode->selection;
 struct ssx3_character_selection saved_selection[6];
 for(unsigned i=0;i<6;i++){unsigned j=f->reset.characters->active_selections[i];if(j>=6)return ERANGE;
  saved_selection[i]=f->reset.service_data->current_selections[j];}
 f->stage="finish28 real Half Pipe session category event";mode_changed=1;
 if(!ssx3_game_services_mode_session(provider,session,&native)){e=native?native:EIO;goto out;}
 if(!ssx3_game_services_mode_category(provider,mode->title.event_category[event],&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_mode_event(provider,event,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(session==2&&event==3){
  if(!ssx3_game_services_mode_course(provider,8,&native)){e=native?native:EIO;goto out;}
 }
 if(session==2){
  if(!ssx3_game_services_mode_variant(provider,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
  if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native)){e=native?native:EIO;goto out;}
 }
 f->stage="finish28 real Human controller identities";
 e=computer28_human_controllers(f);if(e)goto out;
 f->stage="finish28 original BAM8 AIPaths replacement";
 e=finish28_paths(f,0);if(e)goto out;changed=1;
 f->stage="finish28 actual Manager course reset and handler0 start";
 e=finish28_wscript_pending(f);if(e)goto out;
 double deadline=active_draw_time()+10.0;
 do{e=ssx3_player_manager_reset_for_course(m,f->sound->process->services,1);
  if(e!=EBUSY||m->course_reset_error)break;
  e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }while(1);
 if(e)goto out;
 struct ssx3_player_reset_services services={0};e=ssx3_player_manager_course_reset_inputs(m,&services);if(e)goto out;
 for(unsigned i=0;i<2;i++){e=ssx3_player_reset(m->humans[i],&services);if(e)goto out;}
 mode_started=1;
 e=ssx3_game_mode_select_handler0(mode,mode->selection.event,m,f->sound->process->services,
  f->inputs.characters,f->inputs.service_data);if(e)goto out;
 /* The preceding camera component leaves a manual override. Use the real
  * 66E30 request so 66E90 can admit its ordinary finish-camera branch. */
 for(unsigned i=0;i<2;i++){
  if(!f->game.views||!f->game.views->controllers[i]){e=ENODATA;goto out;}
  ssx3_game_view_controller_clear_trigger(f->game.views->controllers[i]);
 }
 ssx3_player_manager_set_state(m,3);m->state_flag_15=1;
 e=finish28_junction(f,0);if(e)goto out;
 if(session==2){int32_t selected=-1;uint8_t flag,dirty;
  e=ssx3_game_mode_selected_handler(mode,&selected);if(e)goto out;
  e=ssx3_game_mode_script_gates(mode,&flag,&dirty);if(e)goto out;
  if(selected!=9||!dirty||mode->ranks[0]<0||mode->ranks[0]>1||mode->ranks[1]<0||mode->ranks[1]>1||mode->ranks[0]==mode->ranks[1]){e=EIO;goto out;}
  for(unsigned i=0;i<2;i++){
   uint32_t expected=m->humans[i]->score_disqualified_4e0?0:(uint32_t)m->humans[i]->metrics->statistics.total_score;
   if((uint32_t)mode->results[i]!=expected){e=EIO;goto out;}
  }
  if(((uint32_t)mode->results[0]>(uint32_t)mode->results[1]&&mode->ranks[0]!=0)||
     ((uint32_t)mode->results[1]>(uint32_t)mode->results[0]&&mode->ranks[1]!=0)||
     (mode->ranks[1]>0&&m->humans[1]->score_winner_178)){e=EIO;goto out;}
  fprintf(stderr,"MULTIPLAYER_COMPETITION28_PASS session2_event%d_handler9 actual_two_Human_scores_ranks_finish_camera_Sound\n",event);
 }else fprintf(stderr,"FINISH28_PASS original_BAM8_secondary_kind1 actual_motion_EB990_35870_2F290_23E00 paired_Human_handler0_result_camera44 real_Sound_finish_calls three_complete_Manager_ticks\n");
out:
 if(e)fprintf(stderr,"FINISH28_FAILURE stage=%s error=%d mode=%d/%d/%d accepted=%d native=%d finish_stage=%u sound_stage=%u tick=%u contact=%g/%g\n",f->stage,e,mode->selection.session,mode->selection.category,mode->selection.event,accepted,native,m->state3_course_progress.finish_stage,f->sound->finish_operation.stage,m->tick,(double)m->humans[0]->contact_elapsed_4d0,(double)m->humans[1]->contact_elapsed_4d0);
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(m->frame.active)return x?x:EBUSY;}
 if(mode_started&&e){int32_t selected=-1;int x=ssx3_game_mode_selected_handler(mode,&selected);if(x)return x;
  if(selected!=-1){x=ssx3_game_mode_reset_selected(mode);if(x)return x;}}
 if(mode_changed){
  if(!ssx3_game_services_mode_session(provider,saved_mode.session,&native))return native?native:EIO;
  for(unsigned i=0;i<6;i++){int x=color27_selection(provider,i,saved_selection[i].character,saved_selection[i].variant);if(x)return x;}
  if(!ssx3_game_services_mode_category(provider,saved_mode.category,&accepted,&native)||!accepted)return native?native:ENODATA;
  if(!ssx3_game_services_mode_event(provider,saved_mode.event,&accepted,&native))return native?native:EIO;
  if(!ssx3_game_services_mode_course(provider,saved_mode.course,&native))return native?native:EIO;
  if(!ssx3_game_services_mode_variant(provider,saved_mode.variant,&accepted,&native)||!accepted)return native?native:ENODATA;
  int x=computer28_human_controllers(f);if(x)return x;
  ssx3_game_mode_selection_set_base(&mode->selection,saved_mode.base);
  if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
 }
 if(changed){int x=finish28_paths(f,1);if(x)return x;}
 {int x=finish28_wscript_pending(f);if(x)return x;}
 struct ssx3_player_reset_services restore={0};int x=ssx3_player_manager_course_reset_inputs(m,&restore);if(x)return x;
 for(unsigned i=0;i<2;i++){x=ssx3_player_reset(m->humans[i],&restore);if(x)return x;}
 if(!e){e=manager28_pump_frame(f,&done);if(!e&&!done)e=EIO;}
 return e;
}
static int player_handler2_finish28_case(struct player_speech_fixture *f,int session)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 int e=0,changed=0,done=0,mode_started=0,mode_changed=0,native=0,accepted=0,registry_closed=0;
 struct ssx3_game_services_owner *provider=f->sound->process->services;
 struct ssx3_game_mode_selection saved_mode=mode->selection;
 struct ssx3_character_selection saved_selection[6];
 for(unsigned i=0;i<6;i++){unsigned j=f->reset.characters->active_selections[i];if(j>=6)return ERANGE;
  saved_selection[i]=f->reset.service_data->current_selections[j];}
 f->stage="handler2 real session category event and course";mode_changed=1;
 if(!ssx3_game_services_mode_session(provider,session,&native)){e=native?native:EIO;goto out;}
 if(!ssx3_game_services_mode_category(provider,4,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_mode_event(provider,12,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(mode->map_catalog.course_id[5]!=5||strcmp(mode->map_catalog.course_section[5],"ASS1")){e=ENODATA;goto out;}
 if(!ssx3_game_services_mode_course(provider,5,&native)){e=native?native:EIO;goto out;}
 if(!ssx3_game_services_mode_variant(provider,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native)){e=native?native:EIO;goto out;}
 f->stage="finish28 real Human controller identities";
 e=computer28_human_controllers(f);if(e)goto out;
 f->stage="handler2 original ASS1 course5 AIPaths replacement";
 e=threshold28_paths(f);if(e)goto out;changed=1;
 f->stage="handler2 actual Manager course reset and start";
 double deadline=active_draw_time()+10.0;
 do{e=ssx3_player_manager_reset_for_course(m,f->sound->process->services,1);
  if(e!=EBUSY||m->course_reset_error)break;
  e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }while(1);
 if(e)goto out;
 struct ssx3_player_reset_services services={0};e=ssx3_player_manager_course_reset_inputs(m,&services);if(e)goto out;
 for(unsigned i=0;i<2;i++){e=ssx3_player_reset(m->humans[i],&services);if(e)goto out;}
 /* Real, distinct authored start positions as paired component motion. */
 float offsets[2][4];e=handler2_authored_offsets(f,offsets,1);if(e)goto out;
 mode_started=1;
 e=ssx3_game_mode_select_handler2(mode,provider,f->inputs.characters,f->inputs.service_data);if(e)goto out;
 {
  int32_t first=-1,delta=0,current=0,round=0,elapsed=0;uint8_t fb=0,fa=0;
  e=ssx3_gameplay_ordering_first_selected(f->inputs.characters,f->inputs.service_data,&first);if(e)goto out;
  if(first<0||first>=6){e=ENODATA;goto out;}
  unsigned mapped=f->inputs.characters->active_selections[first];if(mapped>=6){e=ERANGE;goto out;}
  for(unsigned i=0;i<10;i++){int32_t character,variant;
   e=ssx3_game_mode_transition_assignment(mode,i,&character,&variant);if(e)goto out;
   if(character!=(i==(unsigned)first?f->inputs.service_data->current_selections[mapped].character:-1)){e=EIO;goto out;}
  }
  e=ssx3_game_mode_transition_delta(mode,&delta);if(e)goto out;
  e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto out;
  if(delta||current!=1||round||elapsed||fa||fb){e=EIO;goto out;}
  /* CD340 actually dispatches handler2's CD720: all arguments ignored,
   * return true, with no timer, result or ranking mutation. */
  for(unsigned i=0;i<2;i++){int result=0;
   e=ssx3_game_mode_threshold_award(mode,m,(int32_t)i,60,&result);if(e)goto out;
   if(!result||mode->results[i]!=0||mode->ranks[i]!=0x09090909){e=EIO;goto out;}
  }
  uint32_t score=1;e=ssx3_game_mode_round_score(mode,first,0,&score);if(e||score){if(!e)e=EIO;goto out;}
  int32_t after=0;e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&after,&fa);if(e)goto out;
  if(after!=elapsed){e=EIO;goto out;}
 }
 /* The preceding camera component leaves a manual override. Use the real
  * 66E30 request so 66E90 can admit its ordinary finish-camera branch. */
 for(unsigned i=0;i<2;i++){
  if(!f->game.views||!f->game.views->controllers[i]){e=ENODATA;goto out;}
  ssx3_game_view_controller_clear_trigger(f->game.views->controllers[i]);
 }
 ssx3_player_manager_set_state(m,3);m->state_flag_15=1;
 if(session==0){
  f->stage="handler2 late Focus failure and retained frame";
  e=ssx3_native_gameplay_close_actor_registry(&f->game);if(e)goto out;registry_closed=1;
  uint32_t tick=m->tick;
  e=manager28_pump_frame(f,&done);
  if(e!=ENODATA||done||m->tick!=tick||m->frame.stage!=5){if(!e)e=EIO;goto out;}
  int32_t ticks=m->state_ticks;
  if(ssx3_player_manager_frame(m,&done)!=ENODATA||done||m->tick!=tick||m->state_ticks!=ticks||
     ssx3_player_manager_retire_human(m,1)!=EBUSY||ssx3_player_reset(m->humans[0],&services)!=EBUSY||
     ssx3_native_gameplay_close_view_effects(&f->game)!=EBUSY||ssx3_native_gameplay_close_replay(&f->game)!=EBUSY||
     ssx3_gameplay_hud_ui_close(&f->gameplay_hud)!=EBUSY){e=EIO;goto out;}
  e=ssx3_player_manager_frame_abort(m);if(e!=ENODATA||m->frame.active){if(!e)e=EIO;goto out;}
  e=ssx3_native_gameplay_open_actor_registry(&f->game);if(e)goto out;registry_closed=0;
  e=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(e)goto out;
  e=manager28_pump_frame(f,&done);if(e||!done){if(!e)e=EIO;goto out;}
 }
 e=handler2_finish28_junction(f);if(e)goto out;
 {int32_t selected=-1;uint8_t flag,dirty;
  e=ssx3_game_mode_selected_handler(mode,&selected);if(e)goto out;
  e=ssx3_game_mode_script_gates(mode,&flag,&dirty);if(e)goto out;
  if(selected!=2||!flag||!dirty||mode->results[0]||mode->results[1]||
     mode->ranks[0]!=0x09090909||mode->ranks[1]!=0x09090909){e=EIO;goto out;}
  if(session==0&&(!f->sound->finish_summary.active||f->sound->finish_summary.rank!=0x09090909||f->sound->finish_summary.course!=5)){e=EIO;goto out;}
  for(unsigned i=0;i<2;i++){int32_t profile=-1;
   if(!ssx3_character_selected_category(f->inputs.characters,i,&profile)){e=EINVAL;goto out;}
   if(profile>=0&&profile<2&&
      (f->inputs.service_data->results.slots[profile].ranking!=0x09090909||
       f->inputs.service_data->results.leaderboard_rank[profile]!=-1)){e=EIO;goto out;}
  }
 }
 fprintf(stderr,"HANDLER2_FINISH28_PASS session=%d event12 paired_Human_ASS1_component_original_junction_finish_camera_Sound\n",session);
out:
 if(e)fprintf(stderr,"FINISH28_FAILURE stage=%s error=%d mode=%d/%d/%d accepted=%d native=%d finish_stage=%u sound_stage=%u tick=%u contact=%g/%g\n",f->stage,e,mode->selection.session,mode->selection.category,mode->selection.event,accepted,native,m->state3_course_progress.finish_stage,f->sound->finish_operation.stage,m->tick,(double)m->humans[0]->contact_elapsed_4d0,(double)m->humans[1]->contact_elapsed_4d0);
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(m->frame.active)return x?x:EBUSY;}
 if(registry_closed){int z=ssx3_native_gameplay_open_actor_registry(&f->game);if(z)return z;
  z=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(z)return z;}
 if(mode_started&&e){int32_t selected=-1;int x=ssx3_game_mode_selected_handler(mode,&selected);if(x)return x;
  if(selected!=-1){x=ssx3_game_mode_reset_selected(mode);if(x)return x;}}
 if(mode_changed){
  if(!ssx3_game_services_mode_session(provider,saved_mode.session,&native))return native?native:EIO;
  /* Leaving category4 clears its cloned second selection. Restore the
   * category before restoring the real saved characters/variants. */
  if(!ssx3_game_services_mode_category(provider,saved_mode.category,&accepted,&native)||!accepted)return native?native:ENODATA;
  for(unsigned i=0;i<6;i++){int x=color27_selection(provider,i,saved_selection[i].character,saved_selection[i].variant);if(x)return x;}
  if(!ssx3_game_services_mode_event(provider,saved_mode.event,&accepted,&native))return native?native:EIO;
  if(!ssx3_game_services_mode_course(provider,saved_mode.course,&native))return native?native:EIO;
  if(!ssx3_game_services_mode_variant(provider,saved_mode.variant,&accepted,&native)||!accepted)return native?native:ENODATA;
  int x=computer28_human_controllers(f);if(x)return x;
  ssx3_game_mode_selection_set_base(&mode->selection,saved_mode.base);
  if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
 }
 if(changed){int x=finish28_paths(f,1);if(x)return x;}
 struct ssx3_player_reset_services restore={0};int x=ssx3_player_manager_course_reset_inputs(m,&restore);if(x)return x;
 for(unsigned i=0;i<2;i++){x=ssx3_player_reset(m->humans[i],&restore);if(x)return x;}
 if(!e){e=manager28_pump_frame(f,&done);if(!e&&!done)e=EIO;}
 return e;
}
/* Session0 course17 excludes the finish-region callback while manager+89
 * is clear. Keep the real Players on an authored ASS1 sample and let Source
 * 15650 and the complete Manager frame produce the timeout and results. */
static int challenge28_timeout(struct player_speech_fixture *f,int which)
{
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 const struct ssx3_player_track_data *d=&f->game.process->ai_paths.data;
 if(d->secondary_count<3||d->tuning_count<1)return ENODATA;
 const struct ssx3_player_track_path *path=&d->secondary[2];
 float sample[4],offsets[2][4];
 float remaining=ssx3_native_original_add_f32(d->tuning[0].scalar,500.0f);
 int e=ssx3_player_track_point(path,ssx3_native_original_sub_f32(path->length,remaining),sample,NULL);if(e)return e;
 e=handler2_authored_offsets(f,offsets,0);if(e)return e;
 for(unsigned i=0;i<2;i++){
  e=handler2_move_sample(m->humans[i],sample,offsets[i]);if(e)return e;
  e=ssx3_player_reset_track(m->humans[i],d,&f->game.process->player,0);if(e)return e;
  if(m->humans[i]->track.course_path!=path)return ENODATA;
 }
 int32_t current,round,elapsed;uint8_t fb,fa;
 e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)return e;
 if(!fa||elapsed<0)return ENODATA;
 /* Match the original unsigned tick-to-seconds conversion and rounding at
  * the stage8 timeout comparison; no fixture clock or deadline is written. */
 float seconds=ssx3_native_pc24_store_extended((double)elapsed);
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(seconds,0x1.111112p-6f))*60u;
 int32_t deadline;memcpy(&deadline,&bits,4);
 if(deadline<0||m->state_ticks>deadline)return ERANGE;
 double budget=active_draw_time()+60.0;
 while(m->state_ticks<=deadline){
  f->stage="challenge session0 real running frame through timeout";
  for(unsigned i=0;i<2;i++){e=handler2_move_sample(m->humans[i],sample,offsets[i]);if(e)return e;}
  int32_t before=m->state_ticks;uint32_t tick=m->tick;int done=0;
  e=manager28_pump_frame(f,&done);if(e)return e;
  if(!done||m->frame.active||m->tick!=tick+1u||m->state_ticks!=before+1)return EIO;
  if(active_draw_time()>budget)return ETIMEDOUT;
 }
 if(f->sound->finish_operation.stage||m->sound_start_borrowers||m->state3_course_progress.finish_speech)return EBUSY;
 for(unsigned i=0;i<2;i++){
  struct ssx3_player *q=m->humans[i];
  if(!q->score_disqualified_4e0||q->contact_elapsed_4d0<0.0f||q->score_winner_178||
     mode->results[i]!=(which==4?360000:0)||!f->game.views||
     !f->game.views->controllers[i]||f->game.views->controllers[i]->last_added!=0x44)return EIO;
 }
 int32_t selected=-1,next,previous;uint8_t flag,dirty;
 e=ssx3_game_mode_selected_handler(mode,&selected);if(e)return e;
 e=ssx3_game_mode_script_gates(mode,&flag,&dirty);if(e)return e;
 e=ssx3_game_mode_round_phases(mode,&next,&previous);if(e)return e;
 if(selected!=which||!dirty||next!=1)return EIO;
 fprintf(stderr,"CHALLENGE28_TIMEOUT_PASS handler=%d session=0 real_ticks=%d elapsed=%d results_disqualified retained_owner\n",which,m->state_ticks,elapsed);
 return 0;
}
static int player_challenge_finish28_case(struct player_speech_fixture *f,int which,int session,int repeat)
{
 int event=which==4?6:which==5?4:which==6?5:9;
 int category=which==4||which==5?5:6;
 struct ssx3_player_manager *m=f->game.players;struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 int e=0,changed=0,done=0,mode_started=0,mode_changed=0,native=0,accepted=0,registry_closed=0;
 struct ssx3_game_services_owner *provider=f->sound->process->services;
 struct ssx3_game_mode_selection saved_mode=mode->selection;
 struct ssx3_character_selection saved_selection[6];
 for(unsigned i=0;i<6;i++){unsigned j=f->reset.characters->active_selections[i];if(j>=6)return ERANGE;
  saved_selection[i]=f->reset.service_data->current_selections[j];}
 f->stage="challenge real session category event and course";mode_changed=1;
 if(!ssx3_game_services_mode_session(provider,session,&native)){e=native?native:EIO;goto out;}
 if(!ssx3_game_services_mode_category(provider,category,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_mode_event(provider,event,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(mode->map_catalog.course_id[5]!=5||strcmp(mode->map_catalog.course_section[5],"ASS1")){e=ENODATA;goto out;}
 /* The challenge events use peak A; ASS1 is its actual authored linked
  * section. The paired motion drives that section as a component input. */
 int course=(which==4||which==7)?17:5;
 if(course==17&&(mode->map_catalog.course_id[17]!=17||strcmp(mode->map_catalog.course_section[17],"A"))){e=ENODATA;goto out;}
 if(!ssx3_game_services_mode_course(provider,course,&native)){e=native?native:EIO;goto out;}
 if(!ssx3_game_services_mode_variant(provider,(session!=2&&(which==5||which==6))?1:0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native)){e=native?native:EIO;goto out;}
 f->stage="finish28 real Human controller identities";
 e=computer28_human_controllers(f);if(e)goto out;
 f->stage="challenge original ASS1 course5 AIPaths replacement";
 e=threshold28_paths(f);if(e)goto out;changed=1;
 /* World normally dispatches the real WScript queue independently of the
  * Manager. This component fixture must consume the prior cases' actual
  * reset/jump events before another batch of real reset producers runs. */
 f->stage="challenge real WScript event frame before reuse";
 e=finish28_wscript_pending(f);if(e)goto out;
 f->stage="challenge actual Manager course reset and start";
 double deadline=active_draw_time()+10.0;
 do{e=ssx3_player_manager_reset_for_course(m,f->sound->process->services,1);
  if(e!=EBUSY||m->course_reset_error)break;
  e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }while(1);
 if(e)goto out;
 struct ssx3_player_reset_services services={0};e=ssx3_player_manager_course_reset_inputs(m,&services);if(e)goto out;
 for(unsigned i=0;i<2;i++){e=ssx3_player_reset(m->humans[i],&services);if(e)goto out;}
 /* Real, distinct authored start positions as paired component motion. */
 float offsets[2][4];e=handler2_authored_offsets(f,offsets,1);if(e)goto out;
 mode_started=1;
 e=ssx3_game_mode_select_challenge(mode,provider,f->inputs.characters,f->inputs.service_data);if(e)goto out;
 {
  int32_t selected=-1,current=0,round=0,elapsed=0;uint8_t fb=0,fa=0;
  e=ssx3_game_mode_selected_handler(mode,&selected);if(e)goto out;
  e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto out;
  if(selected!=which||current!=1){e=EIO;goto out;}
  if((which==5||which==6)&&session==2)for(unsigned i=0;i<2;i++){
   unsigned mapped=f->inputs.characters->active_selections[i];int32_t character,variant;
   if(mapped>=6||!m->humans[i]||m->humans[i]->selection_index!=(int32_t)i||
      f->inputs.service_data->current_selections[mapped].identity<0){e=ENODATA;goto out;}
   e=ssx3_game_mode_transition_assignment(mode,i,&character,&variant);if(e)goto out;
   if(character!=f->inputs.service_data->current_selections[mapped].character||
      variant!=f->inputs.service_data->current_selections[mapped].variant){e=EIO;goto out;}
  }
  for(int i=0;i<2;i++){uint32_t score=1;
   e=ssx3_game_mode_round_score(mode,i,0,&score);if(e||score){if(!e)e=EIO;goto out;}}
 }
 /* The preceding camera component leaves a manual override. Use the real
  * 66E30 request so 66E90 can admit its ordinary finish-camera branch. */
 for(unsigned i=0;i<2;i++){
  if(!f->game.views||!f->game.views->controllers[i]){e=ENODATA;goto out;}
  ssx3_game_view_controller_clear_trigger(f->game.views->controllers[i]);
 }
 ssx3_player_manager_set_state(m,session==0&&(which==4||which==7)?5:3);m->state_flag_15=1;
 if(repeat==0){
  f->stage="challenge late Focus failure and retained frame";
  e=ssx3_native_gameplay_close_actor_registry(&f->game);if(e)goto out;registry_closed=1;
  uint32_t tick=m->tick;
  e=manager28_pump_frame(f,&done);
  if(e!=ENODATA||done||m->tick!=tick||m->frame.stage!=5){if(!e)e=EIO;goto out;}
  int32_t ticks=m->state_ticks;
  if(ssx3_player_manager_frame(m,&done)!=ENODATA||done||m->tick!=tick||m->state_ticks!=ticks||
     ssx3_player_manager_retire_human(m,1)!=EBUSY||ssx3_player_reset(m->humans[0],&services)!=EBUSY||
     ssx3_native_gameplay_close_view_effects(&f->game)!=EBUSY||ssx3_native_gameplay_close_replay(&f->game)!=EBUSY||
     ssx3_gameplay_hud_ui_close(&f->gameplay_hud)!=EBUSY){e=EIO;goto out;}
  e=ssx3_player_manager_frame_abort(m);if(e!=ENODATA||m->frame.active){if(!e)e=EIO;goto out;}
  e=ssx3_native_gameplay_open_actor_registry(&f->game);if(e)goto out;registry_closed=0;
  e=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(e)goto out;
  e=manager28_pump_frame(f,&done);if(e||!done){if(!e)e=EIO;goto out;}
 }
 if(session==0&&(which==4||which==7))e=challenge28_timeout(f,which);
 else e=handler2_finish28_junction(f);
 if(e)goto out;
 {int32_t selected=-1;uint8_t flag,dirty;
  e=ssx3_game_mode_selected_handler(mode,&selected);if(e)goto out;
  e=ssx3_game_mode_script_gates(mode,&flag,&dirty);if(e)goto out;
  if(selected!=which||!dirty){e=EIO;goto out;}
  for(unsigned i=0;i<2;i++){
   struct ssx3_player *q=m->humans[i];
   int32_t expected=(which==4||which==5)?(q->score_disqualified_4e0?360000:(int32_t)q->reset.value_4d8):
      (q->score_disqualified_4e0?0:q->metrics->statistics.total_score);
   if(mode->results[i]!=expected){e=EIO;goto out;}
  }
 }
 fprintf(stderr,"CHALLENGE28_PASS handler=%d session=%d repeat=%d original_ASS1_frames_finish_result\n",which,session,repeat);
out:
 if(e)fprintf(stderr,"FINISH28_FAILURE stage=%s error=%d mode=%d/%d/%d accepted=%d native=%d finish_stage=%u sound_stage=%u tick=%u contact=%g/%g\n",f->stage,e,mode->selection.session,mode->selection.category,mode->selection.event,accepted,native,m->state3_course_progress.finish_stage,f->sound->finish_operation.stage,m->tick,(double)m->humans[0]->contact_elapsed_4d0,(double)m->humans[1]->contact_elapsed_4d0);
 if(e)fprintf(stderr,"CHALLENGE28_RESET_DETAIL queued=%d reset=%u/%u/%d human_reset=%d/%d\n",f->world_scripts.event_count,m->course_reset_stage,m->course_reset_index,m->course_reset_error,m->humans[0]->reset.failure,m->humans[1]->reset.failure);
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(m->frame.active)return x?x:EBUSY;}
 if(registry_closed){int z=ssx3_native_gameplay_open_actor_registry(&f->game);if(z)return z;
  z=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(z)return z;}
 if(mode_started&&e){int32_t selected=-1;int x=ssx3_game_mode_selected_handler(mode,&selected);if(x)return x;
  if(selected!=-1){x=ssx3_game_mode_reset_selected(mode);if(x)return x;}}
 if(mode_changed){
  if(!ssx3_game_services_mode_session(provider,saved_mode.session,&native))return native?native:EIO;
  /* Leaving category4 clears its cloned second selection. Restore the
   * category before restoring the real saved characters/variants. */
  if(!ssx3_game_services_mode_category(provider,saved_mode.category,&accepted,&native)||!accepted)return native?native:ENODATA;
  for(unsigned i=0;i<6;i++){int x=color27_selection(provider,i,saved_selection[i].character,saved_selection[i].variant);if(x)return x;}
  if(!ssx3_game_services_mode_event(provider,saved_mode.event,&accepted,&native))return native?native:EIO;
  if(!ssx3_game_services_mode_course(provider,saved_mode.course,&native))return native?native:EIO;
  if(!ssx3_game_services_mode_variant(provider,saved_mode.variant,&accepted,&native)||!accepted)return native?native:ENODATA;
  int x=computer28_human_controllers(f);if(x)return x;
  ssx3_game_mode_selection_set_base(&mode->selection,saved_mode.base);
  if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
 }
 if(changed){int x=finish28_paths(f,1);if(x)return x;}
 struct ssx3_player_reset_services restore={0};int x=ssx3_player_manager_course_reset_inputs(m,&restore);if(x)return x;
 for(unsigned i=0;i<2;i++){x=ssx3_player_reset(m->humans[i],&restore);if(x)return x;}
 if(session==0&&(which==4||which==7))ssx3_player_manager_set_state(m,3);
 if(!e){e=manager28_pump_frame(f,&done);if(!e&&!done)e=EIO;}
 return e;
}

/* The declared component starts an actual D5230 owner and executes its real
 * D5440 exit. DFED0 receives the real course request but its loader is not
 * claimed complete. World, WScript, Script, Replay and Metrics are live. */
static int challenge28_state10_component(struct player_speech_fixture *f)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_game_mode_process *mode=&g->process->game_mode;
 struct ssx3_game_services_owner *provider=f->sound->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_character_selection selections[6];
 for(unsigned i=0;i<6;i++){unsigned k=f->inputs.characters->active_selections[i];if(k>=6)return ERANGE;selections[i]=f->inputs.service_data->current_selections[k];}
 int32_t old_course=g->course->mapping.selection;int native=0,accepted=0,e=0,opened_timer=0;
 /* The real idle Replay arm is retained across these component calls.
  * Human borrowers prohibit Replay close/reconstruction here. */
 if(!g->replay||(g->replay->state!=14&&g->replay->state!=15))return ENOTSUP;
 if(g->course_phase.script||g->course_phase.entry_stage||g->course_phase.state10_entry_stage||g->course_phase.state10_exit_stage)return EBUSY;
 if(!g->timer){e=ssx3_native_gameplay_open_timer(g);if(e)return e;opened_timer=1;}
 for(int which=4;which<=7&&!e;which++){
  int event=which==4?6:which==5?4:which==6?5:9;
  int category=which==4||which==5?5:6;
  struct ssx3_gameplay_course_phase *phase=&g->course_phase;
  /* The previous exit has retired this component's phase loan. */
  ssx3_gameplay_course_phase_construct(phase);
  f->stage="challenge28 real WScript event frame before state10";
  e=finish28_wscript_pending(f);if(e)break;
  f->stage="challenge28 real state10 component selection and course request";
  if(!ssx3_game_services_mode_session(provider,0,&native)){e=native?native:EIO;break;}
  if(!ssx3_game_services_mode_category(provider,category,&accepted,&native)||!accepted){e=native?native:ENODATA;break;}
  if(!ssx3_game_services_mode_event(provider,event,&accepted,&native)||!accepted){e=native?native:ENODATA;break;}
  if(!ssx3_game_services_mode_course(provider,17,&native)){e=native?native:EIO;break;}
  if(!ssx3_game_services_mode_variant(provider,(which==5||which==6)?1:0,&accepted,&native)||!accepted){e=native?native:ENODATA;break;}
  if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native)){e=native?native:EIO;break;}
  e=ssx3_native_gameplay_request_course(g,0,0);if(e)break;
  e=ssx3_game_mode_select_challenge(mode,provider,f->inputs.characters,f->inputs.service_data);if(e)break;
  uint16_t before=0,after=0;
  if(which==4||which==7){e=ssx3_game_mode_challenge_count(mode,&before);if(e||before){if(!e)e=EIO;break;}}
  int32_t profile=-1;unsigned mapped=f->inputs.characters->active_selections[0];
  if(mapped>=6||!ssx3_character_selected_category(f->inputs.characters,0,&profile)||profile<0||profile>=3){e=ERANGE;break;}
  int character=f->inputs.service_data->current_selections[mapped].character;
  if(character<0||character>=10){e=ERANGE;break;}
  f->stage="challenge28 actual D5230 entry and D5440 exit";
  e=ssx3_gameplay_course_phase_acquire(g,phase);
  if(!e)e=ssx3_gameplay_course_state10_enter(g,phase);
  if(!e)e=ssx3_gameplay_course_state10_exit(g,phase);
  if(!e&&phase->script)e=EIO;
  if(!e&&!(f->inputs.characters->profiles[profile][character].progress[2]&(UINT32_C(1)<<17)))e=EIO;
  if(!e&&(which==4||which==7)){
   e=ssx3_game_mode_challenge_count(mode,&after);
   if(!e&&after!=1)e=EIO;
   struct ssx3_rider_metrics *metrics=g->players->players[0]->metrics;int found=0;
   if(!metrics||!metrics->hud)e=ENODATA;
   if(!e)for(size_t i=35;i<metrics->hud_count;i++)if(metrics->hud[i].kind==(which==4?42:43)&&metrics->hud[i].duration==5.0f&&metrics->hud[i].elapsed==0.0f)found=1;
   if(!e&&!found)e=EIO;
  }
  if(e&&phase->script){
   /* A failed WScript initializer or exit owns real partial effects. Keep
    * the embedded phase and all parents for its actual continuation. */
   if(phase->state10_entry_stage<7){int x=ssx3_gameplay_course_phase_leave(g,phase);if(x)return x;}
   if(phase->script)return e;
  }
  if(!e)fprintf(stderr,"CHALLENGE28_STATE10_PASS handler=%d actual_course17_request_D5230_D5440_idle_Replay_effects\n",which);
 }
 if(old_course>=0&&old_course<23){int x=ssx3_course_requests_select(&g->course->requests,(unsigned)old_course,0,0);if(!e)e=x;}
 if(!ssx3_game_services_mode_session(provider,saved.session,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_category(provider,saved.category,&accepted,&native)&&!e)e=native?native:EIO;
 for(unsigned i=0;i<6;i++){int x=color27_selection(provider,i,selections[i].character,selections[i].variant);if(!e)e=x;}
 if(!ssx3_game_services_mode_event(provider,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_course(provider,saved.course,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if(!ssx3_game_services_mode_variant(provider,saved.variant,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native)&&!e)e=native?native:EIO;
 if(mode->manager){int32_t selected=-1;int x=ssx3_game_mode_selected_handler(mode,&selected);
  if(!x&&selected!=-1)x=ssx3_game_mode_reset_selected(mode);if(!e)e=x;}
 if(opened_timer){int x=ssx3_native_gameplay_close_timer(g);if(!e)e=x;}
 return e;
}

/* ASS1 is an authored Slope Style component paired with the existing BAM
 * collision owner. Position and state requests are component fixtures; every
 * threshold and timer mutation is produced by the complete Manager frame. */
static int threshold28_paths(struct player_speech_fixture *f)
{
 const char *name=getenv("SSX3_NATIVE_TEST_THRESHOLD28_PATH");if(!name)return ENODATA;
 FILE *file=fopen(name,"rb");if(!file)return errno?errno:ENOENT;
 int e=0;unsigned char *bytes=NULL;size_t size=0;
 if(fseek(file,0,SEEK_END)){e=EIO;goto out;}long n=ftell(file);
 if(n<=0||fseek(file,0,SEEK_SET)){e=EIO;goto out;}
 size=(size_t)n;bytes=malloc(size);if(!bytes){e=ENOMEM;goto out;}
 if(fread(bytes,1,size,file)!=size){e=EIO;goto out;}
 e=ssx3_ai_paths_replace(&f->game.process->ai_paths,f->game.players,&f->game.process->player,&bytes,size);
out:
 free(bytes);if(fclose(file)&&!e)e=EIO;return e;
}
static int threshold28_move(struct player_speech_fixture *f,struct ssx3_player *p,const struct ssx3_player_track_path *path,float remaining)
{
 float target[4];int e=ssx3_player_track_point(path,ssx3_native_original_sub_f32(path->length,remaining),target,NULL);if(e)return e;
 float offsets[2][4];e=handler2_authored_offsets(f,offsets,0);if(e)return e;
 if(p->selection_index<0||p->selection_index>1)return ERANGE;
 return handler2_move_sample(p,target,offsets[p->selection_index]);
}
/* Component motion selects an actual ASS1 path1 sample before threshold2.
 * Source EB260/35870, not the fixture, must select the real course path.
 * A displaced course query triggers reselection on tick%60; the near-end
 * Source rule can select it sooner. Keep both real Players at the sample
 * while complete frames run, as in the accepted finish-junction fixture. */
static int threshold28_follow_ass1(struct player_speech_fixture *f,float target)
{
 struct ssx3_player_manager *m=f->game.players;
 const struct ssx3_player_track_data *d=&f->game.process->ai_paths.data;
 if(d->secondary_count<3)return ENODATA;
 for(unsigned step=0;step<65;step++){
  unsigned arrived=0;
  for(unsigned i=0;i<2;i++){
   struct ssx3_player *p=m->humans[i];
   if(p->track.course_path==&d->secondary[1]){
    if(p->track.course_remaining_previous<=d->tuning[1].scalar)return ERANGE;
    arrived++;
   }
   int e=threshold28_move(f,p,&d->secondary[1],target);if(e)return e;
  }
  if(arrived==2)return 0;
  uint32_t tick=m->tick;int done=0,e=manager28_pump_frame(f,&done);if(e)return e;
  if(!done||m->tick!=tick+1u||m->frame.active)return EIO;
 }
 return ETIMEDOUT;
}
static void threshold28_diagnostic(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 const struct ssx3_player_track_data *d=&f->game.process->ai_paths.data;
 uint16_t counts[2]={0,0};int32_t current=0,round=0,elapsed=0;uint8_t fb=0,fa=0;
 int ce=ssx3_game_mode_multiplayer_threshold_counts(mode,counts);
 int he=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);
 fprintf(stderr,"THRESHOLD28_STATE counters=%u/%u count_error=%d elapsed=%d hud_error=%d state_ticks=%d tick=%u manager_state=%d flags=%u/%u\n",counts[0],counts[1],ce,elapsed,he,m->state_ticks,m->tick,m->state,fb,fa);
 for(unsigned i=0;i<2;i++){
  struct ssx3_player *p=m->humans[i];if(!p)continue;ptrdiff_t path=-1;
  for(size_t k=0;k<d->secondary_count;k++)if(p->track.course_path==&d->secondary[k])path=(ptrdiff_t)k;
  unsigned hud=0;int value=0;
  if(p->metrics&&p->metrics->hud)for(size_t k=35;k<p->metrics->hud_count;k++)if(p->metrics->hud[k].kind==41){hud++;value=p->metrics->hud[k].value;}
  fprintf(stderr,"THRESHOLD28_PLAYER player=%u selection=%d path=%td cursor=%d remaining=%g previous=%g contact=%g icon=%u effect_owner=%u disqualified=%d hud41=%u value=%d\n",i,p->selection_index,path,p->track.course_cursor.segment,(double)p->track.course_remaining,(double)p->track.course_remaining_previous,(double)p->contact_elapsed_4d0,p->view_icon_class,p->effect_owner_active,p->score_disqualified_4e0,hud,value);
 }
}
static int threshold28_case(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_game_services_owner *provider=f->sound->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;struct ssx3_character_selection selections[6];
 int e=0,native=0,accepted=0,changed=0,started=0,done=0,registry_closed=0;
 for(unsigned i=0;i<6;i++){unsigned j=f->reset.characters->active_selections[i];if(j>=6)return ERANGE;selections[i]=f->reset.service_data->current_selections[j];}
 f->stage="threshold28 real session2 Slope Style R&B selection";
 if(!ssx3_game_services_mode_session(provider,2,&native)){e=native?native:EIO;goto out;}
 if(!ssx3_game_services_mode_category(provider,1,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_mode_event(provider,1,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(mode->map_catalog.course_id[5]!=5||strcmp(mode->map_catalog.course_section[5],"ASS1")){e=ENODATA;goto out;}
 if(!ssx3_game_services_mode_course(provider,5,&native)){e=native?native:EIO;goto out;}
 if(!ssx3_game_services_mode_variant(provider,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native)){e=native?native:EIO;goto out;}
 e=computer28_human_controllers(f);if(e)goto out;
 f->stage="threshold28 actual ASS1 kind14 paths and course reset";
 e=threshold28_paths(f);if(e)goto out;changed=1;
 double deadline=active_draw_time()+10.0;
 do{e=ssx3_player_manager_reset_for_course(m,provider,1);if(e!=EBUSY||m->course_reset_error)break;
  e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }while(1);if(e)goto out;
 struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)goto out;
 for(unsigned i=0;i<2;i++){e=ssx3_player_reset(m->humans[i],&reset);if(e)goto out;}
 started=1;e=ssx3_game_mode_select_handler0(mode,1,m,provider,f->inputs.characters,f->inputs.service_data);if(e)goto out;
 const struct ssx3_player_track_data *data=&f->game.process->ai_paths.data;
 if(data->secondary_count<=2||data->tuning_count<3||data->tuning[0].value!=60||data->tuning[1].value!=60||
    data->tuning[0].scalar!=176456.96875f||data->tuning[1].scalar!=75402.546875f||data->tuning[2].scalar!=0.0f){e=ENODATA;goto out;}
 const struct ssx3_player_track_path *path=&data->secondary[2];
 for(unsigned i=0;i<2;i++){
  e=threshold28_move(f,m->humans[i],path,data->tuning[0].scalar+500.0f);if(e)goto out;
  e=ssx3_player_reset_track(m->humans[i],data,&f->game.process->player,0);if(e)goto out;
  if(m->humans[i]->track.course_path!=path||m->humans[i]->track.course_remaining_previous<=data->tuning[0].scalar){e=ENODATA;goto out;}
 }
 ssx3_player_manager_set_state(m,5);m->state_flag_15=1;
 int32_t current,round,elapsed;uint8_t fb,fa;uint16_t counts[2];
 e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto out;
 int32_t initial=elapsed;
 f->stage="threshold28 close real registry before late Focus refusal";
 e=ssx3_native_gameplay_close_actor_registry(&f->game);if(e)goto out;registry_closed=1;
 for(unsigned crossing=0;crossing<2;crossing++){
  f->stage="threshold28 both Humans real motion and complete Manager frame";
  if(crossing){
   e=threshold28_follow_ass1(f,data->tuning[1].scalar+500.0f);if(e)goto out;
  }
  const struct ssx3_player_track_path *cross_path=crossing?&data->secondary[1]:path;
  for(unsigned i=0;i<2;i++){e=threshold28_move(f,m->humans[i],cross_path,data->tuning[crossing].scalar-500.0f);if(e)goto out;}
  uint32_t tick=m->tick;e=manager28_pump_frame(f,&done);
  if(crossing==0){
   if(e!=ENODATA||done||m->tick!=tick||m->frame.stage!=5){if(!e)e=EIO;goto out;}
   e=ssx3_game_mode_multiplayer_threshold_counts(mode,counts);if(e)goto out;
   e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto out;
   if(counts[0]!=1||counts[1]!=1||(uint32_t)elapsed!=(uint32_t)initial+3600u){e=EIO;goto out;}
   int hud=0;struct ssx3_rider_metrics *q=m->humans[0]->metrics;
   if(!q||!q->hud){e=ENODATA;goto out;}
   for(size_t j=35;j<q->hud_count;j++)if(q->hud[j].kind==41&&q->hud[j].value==60)hud=1;
   if(!hud){e=EIO;goto out;}
   e=sound28_threshold_observe(f);if(e)goto out;
   int32_t retained=elapsed,ticks=m->state_ticks;
   if(ssx3_player_manager_frame(m,&done)!=ENODATA||done||m->tick!=tick||m->state_ticks!=ticks||
      ssx3_player_manager_retire_human(m,1)!=EBUSY||ssx3_player_reset(m->humans[0],&reset)!=EBUSY||
      ssx3_native_gameplay_close_view_effects(&f->game)!=EBUSY||ssx3_native_gameplay_close_replay(&f->game)!=EBUSY||
      ssx3_gameplay_hud_ui_close(&f->gameplay_hud)!=EBUSY){e=EIO;goto out;}
   e=ssx3_game_mode_multiplayer_threshold_counts(mode,counts);if(e)goto out;
   e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto out;
   if(counts[0]!=1||counts[1]!=1||elapsed!=retained){e=EIO;goto out;}
   e=ssx3_player_manager_frame_abort(m);if(e!=ENODATA||m->frame.active){if(!e)e=EIO;goto out;}
   f->stage="threshold28 reopen real registry and Script binding";
   e=ssx3_native_gameplay_open_actor_registry(&f->game);if(e)goto out;registry_closed=0;
   e=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(e)goto out;
   e=manager28_pump_frame(f,&done);if(e)goto out;
   e=ssx3_game_mode_multiplayer_threshold_counts(mode,counts);if(e)goto out;
   e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto out;
   if(counts[0]!=1||counts[1]!=1||elapsed!=retained){e=EIO;goto out;}
  }else if(e)goto out;
  if(!done||m->tick!=tick+1||m->state_ticks<=0||m->frame.active){e=EIO;goto out;}
  e=ssx3_game_mode_multiplayer_threshold_counts(mode,counts);if(e)goto out;
  e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto out;
  if(counts[0]!=crossing+1||counts[1]!=crossing+1||(uint32_t)elapsed!=(uint32_t)initial+(crossing+1)*3600u){e=EIO;goto out;}
  if(crossing==1){int hud=0;struct ssx3_rider_metrics *q=m->humans[0]->metrics;
   if(!q||!q->hud){e=ENODATA;goto out;}
   for(size_t j=35;j<q->hud_count;j++)if(q->hud[j].kind==41&&q->hud[j].value==60)hud=1;
   if(!hud){e=EIO;goto out;}
  }
 }
 /* Start a fresh authentic handler9 round; preserve whatever real
  * state_ticks the course reset leaves, rather than supplying a timer. */
 f->stage="threshold28 real course and handler9 round reuse";
 deadline=active_draw_time()+10.0;
 do{e=ssx3_player_manager_reset_for_course(m,provider,1);if(e!=EBUSY||m->course_reset_error)break;
  e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
 }while(1);if(e)goto out;
 e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)goto out;
 for(unsigned i=0;i<2;i++){e=ssx3_player_reset(m->humans[i],&reset);if(e)goto out;}
 e=ssx3_game_mode_select_handler0(mode,1,m,provider,f->inputs.characters,f->inputs.service_data);if(e)goto out;
 e=ssx3_game_mode_multiplayer_threshold_counts(mode,counts);if(e)goto out;
 e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&elapsed,&fa);if(e)goto out;
 if(counts[0]||counts[1]){e=EIO;goto out;}
 /* Bind near the end of secondary2 (after threshold1), then let real
  * 35870 select the authored secondary1 sample before threshold2. */
 float end=ssx3_native_original_sub_f32(path->length,ssx3_player_track_length(path));
 for(unsigned i=0;i<2;i++){
  e=threshold28_move(f,m->humans[i],path,end+100.0f);if(e)goto out;
  e=ssx3_player_reset_track(m->humans[i],data,&f->game.process->player,0);if(e)goto out;
  if(m->humans[i]->track.course_path!=path){e=ENODATA;goto out;}
  if(!f->game.views||!f->game.views->controllers[i]){e=ENODATA;goto out;}
  ssx3_game_view_controller_clear_trigger(f->game.views->controllers[i]);
 }
 e=threshold28_follow_ass1(f,data->tuning[1].scalar+500.0f);if(e)goto out;
 f->stage="threshold28 real 15650 elapsed through timer boundary";
 if(elapsed<0||m->state_ticks>elapsed){e=ERANGE;goto out;}
 double expiry_deadline=active_draw_time()+15.0;
 while(m->state_ticks<elapsed){
  for(unsigned i=0;i<2;i++){e=threshold28_move(f,m->humans[i],&data->secondary[1],data->tuning[1].scalar+500.0f);if(e)goto out;}
  int32_t before=m->state_ticks;e=manager28_pump_frame(f,&done);if(e)goto out;
  if(!done||m->state_ticks!=before+1||m->frame.active){e=EIO;goto out;}
  if((m->state_ticks%60)==0){e=finish28_wscript_pending(f);if(e)goto out;}
  if(active_draw_time()>expiry_deadline){fprintf(stderr,"THRESHOLD28_EXPIRY_BUDGET elapsed=%d state_ticks=%d frame=%u tick=%u\n",elapsed,m->state_ticks,m->frame.stage,m->tick);e=ETIMEDOUT;goto out;}
 }
 /* 15650 increments before the Player pass. The loop's last frame
  * ran at equality; the next crossing runs at elapsed+1, where CF280
  * rejects before stage8 performs the real timeout. */
 e=finish28_wscript_pending(f);if(e)goto out;
 size_t hud41[2]={0,0};
 for(unsigned i=0;i<2;i++){
  struct ssx3_player *p=m->humans[i];
  if(p->track.course_path!=&data->secondary[1]||p->track.course_remaining_previous<=data->tuning[1].scalar||
     p->effect_owner_active||p->score_disqualified_4e0||!p->metrics||!p->metrics->hud){e=ENODATA;goto out;}
  for(size_t j=35;j<p->metrics->hud_count;j++)if(p->metrics->hud[j].kind==41)hud41[i]++;
 }
 f->stage="threshold28 expired crossing and real timeout Sound finish";
 for(unsigned i=0;i<2;i++){e=threshold28_move(f,m->humans[i],&data->secondary[1],data->tuning[1].scalar-500.0f);if(e)goto out;}
 uint32_t timeout_tick=m->tick;e=manager28_pump_frame(f,&done);if(e)goto out;
 if(!done||m->frame.active||m->tick!=timeout_tick+1u||m->state_ticks!=elapsed+1||
    f->sound->finish_operation.stage||m->sound_start_borrowers){e=EIO;goto out;}
 e=ssx3_game_mode_multiplayer_threshold_counts(mode,counts);if(e)goto out;
 if(counts[0]!=1||counts[1]!=1){e=EIO;goto out;}
 for(unsigned i=0;i<2;i++){
  struct ssx3_player *p=m->humans[i];size_t n=0;
  if(p->track.course_remaining>=data->tuning[1].scalar){e=EIO;goto out;}
  for(size_t j=35;j<p->metrics->hud_count;j++)if(p->metrics->hud[j].kind==41)n++;
  if(n!=hud41[i]){e=EIO;goto out;}
 }
 if(!m->humans[0]->score_disqualified_4e0||!m->humans[1]->score_disqualified_4e0||
    m->humans[0]->contact_elapsed_4d0<0.0f||m->humans[1]->contact_elapsed_4d0<0.0f){e=EIO;goto out;}
 {int32_t after;e=ssx3_game_mode_hud_state(mode,&current,&round,&fb,&after,&fa);if(e)goto out;
  if(after!=elapsed){e=EIO;goto out;}}
 {int32_t selected=-1;uint8_t flag,dirty;
  e=ssx3_game_mode_selected_handler(mode,&selected);if(e)goto out;
  e=ssx3_game_mode_script_gates(mode,&flag,&dirty);if(e)goto out;
  if(selected!=9||!dirty||mode->ranks[0]<0||mode->ranks[0]>1||mode->ranks[1]<0||mode->ranks[1]>1||mode->ranks[0]==mode->ranks[1]){e=EIO;goto out;}
  for(unsigned i=0;i<2;i++){
   uint32_t expected=m->humans[i]->score_disqualified_4e0?0:(uint32_t)m->humans[i]->metrics->statistics.total_score;
   if((uint32_t)mode->results[i]!=expected){e=EIO;goto out;}
  }
 }
 fprintf(stderr,"THRESHOLD28_PASS event1_ASS1_two_authored_crossings real_two_Human_frames CF280_positive_tie_counts_timer_HUD_real_timeout_finish_result_expired_CF280_rejected_no_HUD\n");
out:
 if(e){fprintf(stderr,"THRESHOLD28_FAILURE stage=%s error=%d tick=%u frame=%u course=%u/%d\n",f->stage,e,m->tick,m->frame.stage,m->state3_course_progress.stage,m->state3_course_progress.error);threshold28_diagnostic(f);}
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(m->frame.active)return x?x:EBUSY;}
 if(registry_closed){int x=ssx3_native_gameplay_open_actor_registry(&f->game);if(x)return x;
  x=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(x)return x;registry_closed=0;}
 if(started&&e){int32_t selected=-1;int x=ssx3_game_mode_selected_handler(mode,&selected);if(x)return x;if(selected!=-1){x=ssx3_game_mode_reset_selected(mode);if(x)return x;}}
 if(!ssx3_game_services_mode_session(provider,saved.session,&native))return native?native:EIO;
 for(unsigned i=0;i<6;i++){int x=color27_selection(provider,i,selections[i].character,selections[i].variant);if(x)return x;}
 if(!ssx3_game_services_mode_category(provider,saved.category,&accepted,&native)||!accepted)return native?native:ENODATA;
 if(!ssx3_game_services_mode_event(provider,saved.event,&accepted,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_course(provider,saved.course,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_variant(provider,saved.variant,&accepted,&native)||!accepted)return native?native:ENODATA;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
 {int x=computer28_human_controllers(f);if(x)return x;}
 if(changed){int x=finish28_paths(f,1);if(x)return x;}
 struct ssx3_player_reset_services restore={0};int x=ssx3_player_manager_course_reset_inputs(m,&restore);if(x)return x;
 for(unsigned i=0;i<2;i++){x=ssx3_player_reset(m->humans[i],&restore);if(x)return x;}
 ssx3_player_manager_set_state(m,3);m->state_flag_15=1;
 if(!e){e=manager28_pump_frame(f,&done);if(!e&&!done)e=EIO;}
 return e;
}
/* Join the real second view, effect and Sound loans before retiring Human1.
 * Both the rival and single-Human career components use this owner sequence. */
static int finish28_retire_second_human(struct player_speech_fixture *f,int *retired_human)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_player_manager *m=g->players;
 if(!retired_human||!g->views||!g->views->owned_views[0]||!g->views->owned_views[0]->manual||m->human_count!=2||m->player_count!=2)return ENODATA;
 struct ssx3_native_game_action_owner *actions=g->views->owned_views[0]->manual->actions;
 if(!actions)return ENODATA;
 int e=0,had_effect_settings=(g->effect_settings!=NULL);
 e=ssx3_native_gameplay_close_view_effects(g);if(e)return e;
 e=ssx3_native_gameplay_close_views(g);if(e)return e;
 if(had_effect_settings){e=ssx3_native_gameplay_close_effect_settings(g);if(e)return e;}
 {
  double deadline=active_draw_time()+10.0;
  do{e=ssx3_player_manager_retire_human(m,1);if(e!=EBUSY)break;
   e=ssx3_sound_player_queue_update(f->sound);if(e)return e;
   /* 1115D0 can drop a live handle; FF260 reaps only a monitor whose
    * actual backend has completed, preserving its real position loan. */
   e=ssx3_native_audio_actor_lock(f->sound->inherited.clock.actor);if(e)return e;
   for(unsigned j=0;j<64&&!e;j++){
    struct ssx3_sound_bank_monitor *monitor=&f->sound->inherited.monitors[j];
    struct ssx3_native_speech_entity *entity=m->owned_humans[1]?m->owned_humans[1]->player.speech_entity:NULL;
    if(entity&&monitor->attachment_owner==&entity->owner&&monitor->mode>=1&&monitor->mode<=3){
     struct ssx3_sound_bank_monitor *actual=NULL;
     e=ssx3_sound_inherited_find_monitor(&f->sound->inherited,monitor->mode,monitor->handle,&actual);
    }
   }
   {int unlock=ssx3_native_audio_actor_unlock(f->sound->inherited.clock.actor);if(!e)e=unlock;}
   if(e)return e;
   e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
  }while(1);
  if(e)return e;*retired_human=1;
 }
 if(had_effect_settings){e=ssx3_native_gameplay_open_effect_settings(g);if(e)return e;}
 e=ssx3_native_gameplay_open_views(g,&f->script_owner->observers,actions,1);if(e)return e;
 e=ssx3_native_gameplay_open_view_effects(g,&f->script_owner->observers);if(e)return e;
 return 0;
}

/* Real 3D650 Rider/rotation component input.  The authored row, Rider event
 * bits, 34850 hold clock/milestones and 354F0/2F040 own the score. */
static int modeflows28_earn(struct player_speech_fixture *f,uint32_t target)
{
 struct ssx3_player_manager *m=f->game.players;
 if(m->human_count!=1||!m->humans[0]||!m->humans[0]->metrics)return ENODATA;
 struct ssx3_player *p=m->humans[0];struct ssx3_rider_metrics *metrics=p->metrics;
 const struct ssx3_character_threshold *row=ssx3_character_threshold(f->inputs.characters,4);
 if(!row||row->first<=0||row->second<=0||metrics->statistics.total_score<0)return ENODATA;
 struct ssx3_player_reset_services services={0};int e=ssx3_player_manager_course_reset_inputs(m,&services);if(e)return e;
 int old_mode=p->physics.mode,old_submode=p->physics.submode;
 fprintf(stderr,"MODEFLOWS28_SCORE_INPUT target=%u row4=%d/%d scale=%g contact=%g mode=%d/%d total=%d live=%d\n",
  target,row->first,row->second,(double)metrics->score_scale,(double)p->contact_elapsed_4d0,old_mode,old_submode,metrics->statistics.total_score,metrics->live_score);
 if(p->contact_elapsed_4d0>=0.0f||metrics->score_scale<0.1f||metrics->score_scale>2.0f)return ENODATA;
 /* Three 34850 milestones award 4000+2000+1000 times score_scale,
  * independently of descriptor repetition. Use a conservative 6000 as
  * the per-cycle lower bound to derive a finite fixture budget. */
 uint32_t lower=(uint32_t)(6000.0f*metrics->score_scale);
 unsigned limit=target/lower+3u;if(limit>256u)return ERANGE;
 float step=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-6f);
 if(!(step>0.001f&&step<=1.0f))return ERANGE;
 unsigned hold_limit=(unsigned)(10.0f/step)+360u;
 e=ssx3_player_frame_pose(p,&services);if(e)return e;
 e=ssx3_player_physics_change_mode(p,&services,0);if(e)goto out;
 e=ssx3_player_physics_change_submode(p,&services,5);if(e)goto out;
 const struct ssx3_replay_input_record spin={0x1fff0000u,0},release={0x00ff0000u,0};
 const struct ssx3_replay_input_record start={0,0},hold={0x4000u,0};
 for(unsigned n=0;n<150;n++){
  e=ssx3_player_rotation_frame(p,&services,n<60?&spin:&release);if(e)goto out;
  if(p->physics.submode!=5){e=ENODATA;goto out;}
  ssx3_player_channels_update(p->channels);e=ssx3_player_frame_pose(p,&services);if(e)goto out;
 }
 for(unsigned cycle=0;(uint32_t)metrics->statistics.total_score<=target;cycle++){
  if(cycle>=limit){e=ETIMEDOUT;goto out;}
  int32_t before=metrics->statistics.total_score;int began=0,held=0;
  for(unsigned n=0;n<360;n++){
   e=ssx3_player_rotation_frame(p,&services,&start);if(e)goto out;
   if(p->physics.submode!=5){e=ENODATA;goto out;}
   if(p->physics.rotation_pose.trick_phase==2){began=1;break;}
   ssx3_player_channels_update(p->channels);e=ssx3_player_frame_pose(p,&services);if(e)goto out;
  }
  if(!began){e=ETIMEDOUT;goto out;}
  for(unsigned n=0;n<hold_limit;n++){
   e=ssx3_player_rotation_frame(p,&services,&hold);if(e)goto out;
   if(p->physics.submode!=5){e=ENODATA;goto out;}
   if(p->physics.rotation_pose.trick_phase==4){
    e=ssx3_player_metrics_frame(p);if(e)goto out;
    if(metrics->trick.value_84>=3){held=1;break;}
   }
   ssx3_player_channels_update(p->channels);e=ssx3_player_frame_pose(p,&services);if(e)goto out;
   if(n%60u==59u){e=finish28_wscript_pending(f);if(e)goto out;e=active_draw_pump(f);if(e)goto out;}
  }
  if(!held){e=ETIMEDOUT;goto out;}
  for(unsigned n=0;p->physics.rotation_pose.trick_phase!=0&&n<360;n++){
   e=ssx3_player_rotation_frame(p,&services,&release);if(e)goto out;
   ssx3_player_channels_update(p->channels);e=ssx3_player_frame_pose(p,&services);if(e)goto out;
  }
  if(p->physics.rotation_pose.trick_phase!=0){e=ETIMEDOUT;goto out;}
  float contribution=0.0f;e=ssx3_player_finish_jump_score(p,0,0,&contribution);if(e)goto out;
  e=ssx3_player_apply_score_gain(p,contribution,1);if(e)goto out;
  e=finish28_wscript_pending(f);if(e)goto out;
  fprintf(stderr,"MODEFLOWS28_SCORE_CYCLE cycle=%u before=%d after=%d target=%u gain=%g chain=%u/%u\n",cycle,before,
   metrics->statistics.total_score,target,(double)contribution,metrics->chain_count,metrics->chain_bonus);
  if(metrics->statistics.total_score<=before||
     (uint32_t)(metrics->statistics.total_score-before)<lower){e=ENODATA;goto out;}
 }
out:
 if(e)fprintf(stderr,"MODEFLOWS28_SCORE_FAILURE error=%d target=%u total=%d scale=%g trick=%g hold=%g/%g milestone=%u mode=%d/%d phase=%d contact=%g\n",
  e,target,metrics->statistics.total_score,(double)metrics->score_scale,(double)metrics->trick.score,
  (double)metrics->trick.value_34,(double)metrics->trick.value_38,metrics->trick.value_84,p->physics.mode,p->physics.submode,
  p->physics.rotation_pose.trick_phase,(double)p->contact_elapsed_4d0);
 if(p->physics.submode!=old_submode){int x=ssx3_player_physics_change_submode(p,&services,old_submode);if(!e)e=x;}
 if(p->physics.mode!=old_mode){int x=ssx3_player_physics_change_mode(p,&services,old_mode);if(!e)e=x;}
 return e;
}

/* Selected career owner stays live over CD310 reentry. The authored ASS1
 * paths and motion are component inputs; the selection and score catalog
 * remain the actual competition owners. */
static int modeflows28_career(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_game_services_owner *provider=f->sound->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_character_selection selections[6];
 int e=0,native=0,accepted=0,paths=0,started=0,done=0,registry_closed=0;
 for(unsigned i=0;i<6;i++){unsigned k=f->inputs.characters->active_selections[i];if(k>=6)return ERANGE;selections[i]=f->inputs.service_data->current_selections[k];}
 f->stage="modeflows career selection and actual snapshot";
 if(!ssx3_game_services_mode_session(provider,0,&native)){e=native?native:EIO;goto out;}
 if(!ssx3_game_services_mode_category(provider,3,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_mode_event(provider,2,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 /* Use a real course with all three original score rows. */
 int course=-1;
 for(int c=0;c<23&&course<0;c++){
  unsigned rows=0;for(unsigned j=0;j<30;j++)if(mode->map_catalog.competition_scores[j][0]==c){
   int r=mode->map_catalog.competition_scores[j][1];if(r>=1&&r<=3)rows|=1u<<(unsigned)(r-1);
  }
  if(rows==7&&mode->map_catalog.course_id[c]>=0&&
     ssx3_frontend_map_event_type(mode->map_catalog.course_id[c])==2)course=c;
 }
 if(course<0){e=ENODATA;goto out;}
 if(!ssx3_game_services_mode_course(provider,course,&native)){e=native?native:EIO;goto out;}
 if(!ssx3_game_services_mode_variant(provider,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native)){e=native?native:EIO;goto out;}
 e=computer28_human_controllers(f);if(e)goto out;
 e=threshold28_paths(f);if(e)goto out;paths=1;
 for(int round=1;round<=3;round++){
  f->stage="modeflows career real reset and round start";
  e=finish28_wscript_pending(f);if(e)goto out;
  double deadline=active_draw_time()+10.0;
  do{e=ssx3_player_manager_reset_for_course(m,provider,1);
   if(e!=EBUSY||m->course_reset_error)break;
   e=active_draw_pump(f);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}
  }while(1);
  if(e)goto out;
  struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)goto out;
  for(unsigned i=0;i<(unsigned)m->human_count;i++){e=ssx3_player_reset(m->humans[i],&reset);if(e)goto out;}
  e=computer28_human_controllers(f);if(e)goto out;
  float offsets[2][4];e=handler2_authored_offsets(f,offsets,1);if(e)goto out;
  started=1;
  if(round==1)e=ssx3_game_mode_select_handler0(mode,2,m,provider,f->inputs.characters,f->inputs.service_data);
  else e=ssx3_game_mode_handler0_start(mode,m,provider,f->inputs.characters,f->inputs.service_data);
  if(e)goto out;
  int32_t current,rv,elapsed,selected;uint8_t fb,fa;
  e=ssx3_game_mode_selected_handler(mode,&selected);if(e)goto out;
  e=ssx3_game_mode_hud_state(mode,&current,&rv,&fb,&elapsed,&fa);if(e)goto out;
  if(selected!=0||current!=round){e=EIO;goto out;}
  for(unsigned i=0;i<(unsigned)m->human_count;i++){
   if(!f->game.views||!f->game.views->controllers[i]){e=ENODATA;goto out;}
   ssx3_game_view_controller_clear_trigger(f->game.views->controllers[i]);
  }
  ssx3_player_manager_set_state(m,3);m->state_flag_15=1;
  if(round==1){
   f->stage="modeflows career retained frame failure and abort";
 e=ssx3_native_gameplay_close_actor_registry(&f->game);if(e)goto out;registry_closed=1;
 {uint32_t tick=m->tick;e=manager28_pump_frame(f,&done);
  if(e!=ENODATA||done||m->tick!=tick||m->frame.stage!=5){if(!e)e=EIO;goto out;}
  if(ssx3_player_manager_frame(m,&done)!=ENODATA||done||m->tick!=tick||
     ssx3_player_manager_retire_human(m,0)!=EBUSY||ssx3_player_reset(m->humans[0],&reset)!=EBUSY||
     ssx3_native_gameplay_close_view_effects(&f->game)!=EBUSY||ssx3_native_gameplay_close_replay(&f->game)!=EBUSY||
     ssx3_gameplay_hud_ui_close(&f->gameplay_hud)!=EBUSY){e=EIO;goto out;}
  if(ssx3_player_manager_frame_abort(m)!=ENODATA||m->frame.active){e=EIO;goto out;}}
 e=ssx3_native_gameplay_open_actor_registry(&f->game);if(e)goto out;registry_closed=0;
 e=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(e)goto out;
   e=0;
  }
  if(round>1){
   /* CEA10 sorts wrapped round1+round2 totals in round2, and the
    * current round alone in round3. Beat the third real simulated rival;
    * ties are left to the original sort, so require strictly greater. */
   uint32_t top[3]={0,0,0};
   for(int i=1;i<6;i++){
    uint32_t score=0;
    if(round==2){uint32_t first,second;
     e=ssx3_game_mode_round_score(mode,i,0,&first);if(e)goto out;
     e=ssx3_game_mode_round_score(mode,i,1,&second);if(e)goto out;
     score=first+second;
    }else {e=ssx3_game_mode_round_score(mode,i,2,&score);if(e)goto out;}
    for(unsigned j=0;j<3;j++)if(score>top[j]){
     for(unsigned k=2;k>j;k--)top[k]=top[k-1];top[j]=score;break;
    }
   }
   f->stage="modeflows career authored trick score producer";
   e=modeflows28_earn(f,top[2]);if(e)goto out;
  }
  f->stage="modeflows career complete selected Manager frames";
  e=handler2_finish28_junction(f);if(e)goto out;
  int32_t next,previous;uint8_t gate,dirty;
  e=ssx3_game_mode_round_phases(mode,&next,&previous);if(e)goto out;
  e=ssx3_game_mode_script_gates(mode,&gate,&dirty);if(e)goto out;
  for(int i=0;i<m->human_count;i++){
   uint32_t score;e=ssx3_game_mode_round_score(mode,i,round-1,&score);if(e)goto out;
   uint32_t actual=m->humans[i]->score_disqualified_4e0?0u:(uint32_t)m->humans[i]->metrics->statistics.total_score;
   if(score!=actual){e=EIO;goto out;}
  }
  if(next!=(round==1?2:round==2?3:0)||previous!=(round==1?1:round==2?1:0)||dirty!=(round==3)){
   fprintf(stderr,"MODEFLOWS28_PHASE round=%d next=%d previous=%d rank=%d dirty=%u\n",round,next,previous,mode->ranks[0],dirty);e=EIO;goto out;
  }
  fprintf(stderr,"MODEFLOWS28_CAREER_ROUND round=%d next=%d previous=%d rank=%d score=%d\n",round,next,previous,mode->ranks[0],m->humans[0]->metrics->statistics.total_score);
 }
 e=0;
out:
 if(e)fprintf(stderr,"MODEFLOWS28_CAREER_FAILURE stage=%s error=%d frame=%u/%u tick=%u\n",f->stage,e,m->frame.stage,m->frame.index,m->tick);
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(m->frame.active)return x?x:EBUSY;}
 if(registry_closed){int x=ssx3_native_gameplay_open_actor_registry(&f->game);if(x)return x;x=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(x)return x;}
 if(started&&e){int32_t selected=-1;int x=ssx3_game_mode_selected_handler(mode,&selected);if(x)return x;if(selected!=-1){x=ssx3_game_mode_reset_selected(mode);if(x)return x;}}
 if(!ssx3_game_services_mode_session(provider,saved.session,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_category(provider,saved.category,&accepted,&native)||!accepted)return native?native:ENODATA;
 for(unsigned i=0;i<6;i++){int x=color27_selection(provider,i,selections[i].character,selections[i].variant);if(x)return x;}
 if(!ssx3_game_services_mode_event(provider,saved.event,&accepted,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_course(provider,saved.course,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_variant(provider,saved.variant,&accepted,&native)||!accepted)return native?native:ENODATA;
 int x=computer28_human_controllers(f);if(x)return x;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if(!ssx3_game_services_restore_active_selection_snapshot(provider,&native))return native?native:EIO;
 if(paths){x=finish28_paths(f,1);if(x)return x;}
 x=finish28_wscript_pending(f);if(x)return x;
 struct ssx3_player_reset_services restore={0};x=ssx3_player_manager_course_reset_inputs(m,&restore);if(x)return x;
 for(unsigned i=0;i<(unsigned)m->human_count;i++){x=ssx3_player_reset(m->humans[i],&restore);if(x)return x;}
 ssx3_player_manager_set_state(m,3);m->state_flag_15=1;
 if(!e){e=manager28_pump_frame(f,&done);if(!e&&!done)e=EIO;}
 return e;
}

static int player_finish28_probe(struct player_speech_fixture *f)
{
 int e=player_finish28_case(f,1,2);if(e)return e;
 e=threshold28_case(f);if(e)return e;
 e=player_handler2_finish28_case(f,0);if(e)return e;
 e=player_handler2_finish28_case(f,1);if(e)return e;
 for(int which=4;which<=7;which++){
  /* Handlers5/6 use both real session2 Human rival assignments; their
   * other sessions require the actual rival Computer owner. */
  /* Session0 4/7 finishes by the real running-state timeout; session1
   * then reselects the handler and exercises ordinary finish and reuse. */
  if(which==4||which==7){e=player_challenge_finish28_case(f,which,0,0);if(e)return e;}
  int first=(which==5||which==6)?2:1,last=(which==5||which==6)?2:1;
  for(int session=first;session<=last;session++){
   e=player_challenge_finish28_case(f,which,session,0);if(e)return e;
  }
  e=player_challenge_finish28_case(f,which,first,1);if(e)return e;
 }
 e=player_finish28_case(f,2,2);if(e)return e;
 return challenge28_state10_component(f);
}
/* A real running Manager clock separates the finishes.  Movement is a
 * component input at the authored junction; neither time nor result is set.
 * In the losing case the other five actual Players cross first. */
/* Present independent physical samples to all six real owners. Completed
 * riders return to their own authored spawn, so the component input never
 * piles six collision bodies onto the same finish point. */
static int career_awards28_frame(struct player_speech_fixture *f,int arriving,const float finish[4])
{
 struct ssx3_player_manager *m=f->game.players;
 const struct ssx3_player_track_data *d=&f->game.process->ai_paths.data;
 static const float offset[4]={0,0,0,0};
 for(unsigned i=0;i<6;i++){
  struct ssx3_player *p=m->players[i];if(!p)return ENODATA;
  const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(d,1,p->selection_index);
  if(!spawn)return ENODATA;
  int e=handler2_move_sample(p,(int)i==arriving?finish:spawn->position,offset);if(e)return e;
 }
 uint32_t tick=m->tick;int32_t elapsed=m->state_ticks;int done=0;
 int e=manager28_pump_frame(f,&done);if(e)return e;
 if(!done||m->frame.active||m->tick!=tick+1u||m->state_ticks!=elapsed+1)return EIO;
 if(m->state_ticks%60==0)return finish28_wscript_pending(f);
 return 0;
}
static int career_awards28_arrivals(struct player_speech_fixture *f,int lose)
{
 struct ssx3_player_manager *m=f->game.players;
 const struct ssx3_player_track_data *d=&f->game.process->ai_paths.data;
 const struct ssx3_player_track_path *path=NULL;const struct ssx3_player_track_region *region=NULL;
 int e;
 for(size_t i=0;i<d->secondary_count&&!region;i++)for(size_t j=0;j<d->secondary[i].region_count;j++)
  if(d->secondary[i].regions[j].kind==1){path=&d->secondary[i];region=&path->regions[j];break;}
 if(!region||m->player_count!=6||m->human_count!=2||m->computer_count!=4)return ENODATA;
 float position[4];float distance=ssx3_native_original_sub_f32(path->length,region->begin);
 e=ssx3_player_track_point(path,distance,position,NULL);if(e)return e;
 /* 35FD0 checks separated courses at tick%60==0. Keep each actual input
  * through that periodic admission; finish peers sequentially, never overlap
  * bodies or write course bindings, contact times or handler results. */
 for(unsigned i=lose?1u:0u;i<(lose?6u:1u);i++){
  f->stage="career awards independent early arrival";
  for(unsigned step=0;step<63&&m->players[i]->contact_elapsed_4d0<0.0f;step++){
   e=career_awards28_frame(f,(int)i,position);if(e)return e;
  }
  if(m->players[i]->contact_elapsed_4d0<0.0f)return EIO;
 }
 if(m->humans[lose?0:1]->contact_elapsed_4d0>=0.0f)return EIO;
 int32_t first=m->state_ticks;
 f->stage="career awards running clock between arrivals";
 while(m->state_ticks-first<610){
  e=career_awards28_frame(f,-1,position);if(e)return e;
  if(m->humans[lose?0:1]->contact_elapsed_4d0>=0.0f)return EIO;
 }
 f->stage="career awards independent late arrival";
 for(unsigned step=0;step<63&&m->humans[lose?0:1]->contact_elapsed_4d0<0.0f;step++){
  e=career_awards28_frame(f,lose?0:1,position);if(e)return e;
 }
 {int ready=0;e=ssx3_gameplay_ordering_competitors_ready(m,&ready);if(e)return e;
  if(!ready){f->stage="career awards late Human did not finish";return EIO;}}
 return 0;
}
static int audio46_chartune_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_sound_context *s=f->sound;struct ssx3_game_mode_process *g=&f->game.process->game_mode;
 if(!f->game.replay||(f->game.replay->state!=0&&f->game.replay->state<10)||g->ranks[0]<0||g->ranks[0]>=3||s->settings.output_mode==2)return ENODATA;
 if(!f->game.ui||f->gameplay_hud.game!=&f->game)return ENODATA;
 struct ssx3_player *selected=NULL;int check=ssx3_sound_select_player(f->game.players,f->game.replay->state,-1,&selected);
 struct ssx3_player_reset_services held={0};if(!check)check=ssx3_player_manager_course_reset_inputs(f->game.players,&held);
 int present=0,level=0;if(!check)check=ssx3_game_services_kind_access(s->process->services,3,&present);
 if(!check&&selected)check=ssx3_player_service_level(held.characters,held.service_data,(unsigned)selected->selection_index,&level);
 if(check||!selected||!present)return check?check:ENODATA;
 double clean_deadline=active_draw_time()+30.0;int first=0;
 do{first=audio46_countdown_wscript(f,clean_deadline);if(first)return first;if(active_draw_time()>clean_deadline)return ETIMEDOUT;}while(f->world_scripts.event_count||f->world_scripts.mission_frame.active||f->world_scripts.frame_transition);
 first=audio46_scene_marker_wait(f,clean_deadline,0,0,UINT32_MAX,NULL);if(first)return first;
 first=audio46_music_stop(f);if(first)return first;
 first=ssx3_native_sound_context_prepare_world_buffers(s);if(first)return first;
 struct ssx3_native_file_request mount={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=*f->live_priority,.input.mount={.path="data/audio/music2.big",.prefix="data/audio/music2.big"}};
 first=group_file_job(s->files,&mount);struct ssx3_native_file_provider *provider=mount.result.provider;if(!provider)return first?first:ENODATA;
 if(!first)first=audio46_select_deep(s);int32_t saved=s->music.current_song;
 if(!first&&(!s->music.playlist_enabled||!s->music.current_sequence||saved<0))first=ENODATA;
 if(!first){int32_t depth=s->inherited.context.depth;unsigned loans=f->game.players->sound_start_borrowers;int e=0,done=0,locked=0;
  clean_deadline=active_draw_time()+30.0;e=audio46_scene_marker_wait(f,clean_deadline,0,0,UINT32_MAX,NULL);
  while(!e){e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e)break;locked=1;
   struct ssx3_audio_stream_query_result q={0};e=ssx3_sound_streams_query(&s->streams,0,&q);
   int busy=q.active_tracks||s->inherited.clock.dispatch_depth||s->source_update_active||s->speech.update_in_progress||s->speech.play_in_progress||s->process->speech_schedule.dispatch.selected_count||s->script_music.consuming||s->script_music.phase||s->spatial_music_flag_5e2d||s->countdown_one.stage||f->world_scripts.event_count||f->world_scripts.mission_frame.active||f->world_scripts.frame_transition;
   for(unsigned i=0;i<48;i++)busy|=s->inherited.clock.entries[i].active;
   for(unsigned i=0;i<16;i++)busy|=s->process->speech_schedule.pending[i].active;
   if(e||!busy)break;
   e=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);locked=0;if(e)break;
   e=active_draw_pump(f);if(!e)e=audio46_countdown_wscript(f,clean_deadline);if(!e)e=audio46_scene11_soundframe(f,clean_deadline);if(!e&&active_draw_time()>clean_deadline)e=ETIMEDOUT;
  }
  while(!e&&s->inherited.context.depth<3)e=ssx3_sound_context_push(&s->inherited.context);
  if(!e)e=ssx3_sound_chartune_start(s,&done);
  if(e!=EINVAL||done||s->chartune.error!=EINVAL||f->game.players->sound_start_borrowers!=loans+1)first=e?e:EIO;
  while(s->inherited.context.depth>depth){int x=ssx3_sound_context_pop(&s->inherited.context);if(x){if(!first)first=x;break;}}
  done=0;int x=ssx3_sound_chartune_abort(s,&done);if((x!=EINVAL||!done||f->game.players->sound_start_borrowers!=loans)&&!first)first=x?x:EIO;
  if(locked){int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(unlock&&!first)first=unlock;}
  if(!first)fprintf(stderr,"AUDIO46_CHARTUNE_ABORT actual_full_context EINVAL retained_loan joined=1\n");
 }
 for(unsigned cycle=0;!first&&cycle<2;cycle++){
  double deadline=active_draw_time()+35.0;int done=0,e=0;
  do{e=ssx3_sound_chartune_start(s,&done);if(done||e!=EBUSY)break;e=active_draw_pump(f);if(e)break;}while(active_draw_time()<deadline);
  if(e||!done){first=e?e:ETIMEDOUT;break;}
  if(!s->chartune.valid||s->chartune.saved!=saved||!s->music.current_sequence||s->music.current_sequence->last_value!=201){first=EIO;break;}
  while(active_draw_time()<deadline&&s->music.current_sequence&&s->music.current_sequence->start_phase!=3){e=active_draw_pump(f);if(e)break;e=audio46_scene11_soundframe(f,deadline);if(e)break;}
  if(e||!s->music.current_sequence||s->music.current_sequence->start_phase!=3||s->music.current_sequence->pending_selection!=-1||!s->music.current_sequence->selection_blocked){first=e?e:ETIMEDOUT;break;}
  uint32_t handle=0;e=audio46_scene_consume(f,(uint32_t)s->chartune.selection,&handle);if(e){first=e;break;}
  f->stage="audio46 chartune Source 10E370 timer";e=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(e){first=e;break;}
  done=0;e=ssx3_sound_chartune_enter(s,&done);int timer_armed=0;
  if(!e&&done&&s->chartune.active&&s->music.current_song==saved)for(unsigned i=0;i<48;i++){struct ssx3_sound_clock_entry *q=&s->inherited.clock.entries[i];if(q->active&&q->selector==10&&q->target==s&&q->payload[0]==3&&q->payload[1]==1)timer_armed++;}
  int timer_unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(e||timer_unlock||timer_armed!=1){first=e?e:timer_unlock?timer_unlock:EIO;break;}
  uint32_t tick=atomic_load(&s->process->callbacks->elapsed_ticks);int restored=0,observed=0,consumer_done=0;
  f->stage="audio46 chartune timer and Source 10E030 consumer";
  while(active_draw_time()<deadline){e=active_draw_pump(f);if(e)break;uint32_t now=atomic_load(&s->process->callbacks->elapsed_ticks);
   if(now!=tick&&!s->script_music.consuming){tick=now;e=audio46_scene11_soundframe(f,deadline);if(e)break;}
   if(s->spatial_music_flag_5e2d||s->script_music.consuming){observed=1;consumer_done=0;e=ssx3_sound_gameplay_pending_music_update(s,&consumer_done);
    if(e==EBUSY&&!s->countdown_one.error&&!s->script_music.error){e=0;continue;}if(e)break;}
   if(!observed&&s->script_music.pending_code==3&&s->music.current_sequence&&s->music.current_sequence->last_value!=201&&!s->spatial_music_flag_5e2d&&!s->script_music.consuming){observed=1;consumer_done=1;}
   if(observed&&consumer_done&&s->music.current_sequence&&s->music.current_sequence->last_value!=201&&!s->spatial_music_flag_5e2d&&!s->script_music.consuming&&s->music.current_song==saved){restored=1;break;}
  }
  if(e||!restored){int lock=ssx3_native_audio_actor_lock(s->inherited.clock.actor);if(!lock){unsigned timers=0;int remaining=0,payload=-1,force=-1;
    for(unsigned i=0;i<48;i++){struct ssx3_sound_clock_entry *q=&s->inherited.clock.entries[i];if(q->active&&q->selector==10&&q->payload[0]==3){++timers;remaining=q->remaining;payload=q->payload[0];force=q->payload[1];}}
    fprintf(stderr,"AUDIO46_CHARTUNE_RESTORE_STOP error=%d observed=%d done=%d state601c=%d pending=%u code=%d consuming=%u/%u countdown=%u/%d timers=%u remaining=%d payload=%d force=%d current=%d saved=%d value=%d\n",e,observed,consumer_done,s->gameplay_music_state_601c,s->spatial_music_flag_5e2d,s->script_music.pending_code,s->script_music.consuming,s->script_music.consuming_stage,s->countdown_one.stage,s->countdown_one.error,timers,remaining,payload,force,s->music.current_song,saved,s->music.current_sequence?s->music.current_sequence->last_value:-1);
    int unlock=ssx3_native_audio_actor_unlock(s->inherited.clock.actor);if(!e)e=unlock;}
   else if(!e)e=lock;first=e?e:ETIMEDOUT;break;}
  f->stage="audio46 chartune restored program36 PCM";uint32_t restored_voice=0;e=audio46_scene_consume(f,36,&restored_voice);if(e){first=e;break;}
  done=0;do{e=ssx3_sound_chartune_leave(s,&done);if(done||e!=EBUSY)break;e=active_draw_pump(f);if(e)break;}while(active_draw_time()<deadline);
  if(e||!done||s->chartune.active||s->chartune.deferred){first=e?e:EIO;break;}
  fprintf(stderr,"AUDIO46_CHARTUNE_CYCLE cycle=%u rank=%d program=%d saved=%d PCM_voice=%u callback_restored=1 stop_retired=1\n",cycle,g->ranks[0],s->chartune.selection,saved,handle);
  if(!cycle){int loaded=0;do{e=ssx3_sound_gameplay_load_current_music(s,0,&loaded);if(loaded||e!=EBUSY)break;e=active_draw_pump(f);if(e)break;}while(active_draw_time()<deadline);
   if(e||!loaded){first=e?e:ETIMEDOUT;break;}}
 }
 if(first){int done=0,e=ssx3_sound_chartune_abort(s,&done);if(!done)fprintf(stderr,"AUDIO46_CHARTUNE_ABORT_STOP error=%d done=%d\n",e,done);
  done=0;double cleanup_deadline=active_draw_time()+20.0;
  do{e=ssx3_sound_gameplay_pending_music_abort(s,&done);if(done||e!=EBUSY)break;e=active_draw_pump(f);if(e)break;}while(active_draw_time()<cleanup_deadline);
  if(!done)fprintf(stderr,"AUDIO46_CHARTUNE_MUSIC_ABORT_STOP error=%d done=%d consuming=%u stage=%u\n",e,done,s->script_music.consuming,s->countdown_one.stage);
 }
 if(s->music.current_sequence||s->game_audio.music_select_constructing||s->game_audio.music_select_active){int e=audio46_music_stop(f);if(e&&!first)first=e;}
 struct ssx3_native_file_request unmount={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=*f->live_priority,.input.unmount={provider}};
 int retire=group_file_job(s->files,&unmount);if(retire&&!first)first=retire;if(unmount.input.unmount.provider&&!first)first=EBUSY;
 if(first)return first;
 fprintf(stderr,"AUDIO46_CHARTUNE_PASS actual_ranked_race chartune201 real_PCM saved_index_callback 10D2F0_stop two_lifetimes\n");return 0;
}
static int finish28_race_case(struct player_speech_fixture *f,int requested_session,int gap_case,int inject_failure)
{
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_mode_process *mode=&f->game.process->game_mode;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 if(m->player_count!=6||m->human_count!=2||m->computer_count!=4||
    mode->selection.session!=1||mode->selection.category!=0||mode->selection.event!=0)return EINVAL;
 int career=requested_session==0,changed=requested_session!=1;
 int e=0,paths=0,started=0,done=0,native=0,accepted=0;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_character_settings *gap_profile=NULL;uint16_t initial_value=0,initial_step=0;
 if(gap_case){
  unsigned active=f->inputs.characters->active_selections[0];if(active>=6)return ERANGE;
  int character=f->inputs.characters->selections[active].character;if(character<0||character>=10)return ERANGE;
  gap_profile=&f->inputs.characters->profiles[0][character];
  initial_value=gap_profile->current[1];initial_step=gap_profile->previous[1];
 }
 if(changed){
  f->stage="Race28 actual session/category/event and snapshot";
  if(!ssx3_game_services_mode_session(services,requested_session,&native)){e=native?native:EIO;goto out;}
  if(!ssx3_game_services_mode_category(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
  if(!ssx3_game_services_mode_event(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
  /* Course0 is authored Snow Jam, with a real event0 career score slot.
   * A retained frontend course can belong to a different event family. */
  if(mode->map_catalog.course_id[0]!=0){e=ENODATA;goto out;}
  if(!ssx3_game_services_mode_course(services,0,&native)){e=native?native:EIO;goto out;}
  /* Retain the declared two-Human component roster through the real base
   * setter. Session2 allows variant0; its handler supplies four assignments.
   * Production roster replacement remains unqualified. */
  ssx3_game_mode_selection_set_base(&mode->selection,2);
  if(!ssx3_game_services_mode_variant(services,requested_session==2?0:4,&accepted,&native)||!accepted){e=native?native:ENODATA;goto out;}
  if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;goto out;}
 }
 f->stage="Race finish28 original BAM8 paths";
 e=finish28_paths(f,0);if(e)goto out;paths=1;
 for(unsigned round=1;round<=(gap_case?1u:career?3u:1u);round++){
  f->stage="Race finish28 real six-rider course reset";
  e=computer28_course_reset(f);if(e)goto out;
  struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)goto out;
  for(unsigned i=0;i<2;i++){e=ssx3_player_reset(m->humans[i],&reset);if(e)goto out;}
  e=computer28_human_controllers(f);if(e)goto out;
  f->stage="Race finish28 authentic selected owner start";started=1;
  if(round==1)e=ssx3_game_mode_select_race(mode,0,m,services,f->inputs.characters,f->inputs.service_data);
  else e=ssx3_game_mode_handler1_start(mode,m,services,f->inputs.characters,f->inputs.service_data);
  if(e)goto out;
  int32_t current,round_value,elapsed;uint8_t flag_b,flag_a;
  e=ssx3_game_mode_hud_state(mode,&current,&round_value,&flag_b,&elapsed,&flag_a);if(e)goto out;
  if(current!=(career?(int32_t)round:3)){e=EIO;goto out;}
  for(unsigned i=0;i<2;i++){
   if(!f->game.views||!f->game.views->controllers[i]){e=ENODATA;goto out;}
   ssx3_game_view_controller_clear_trigger(f->game.views->controllers[i]);
  }
  /* Source15650 supplies the career elapsed time. This explicit state
   * request does not claim natural countdown or module progression. */
  ssx3_player_manager_set_state(m,changed?5:3);m->state_flag_15=1;
  if(career&&!gap_case&&round==1&&getenv("SSX3_NATIVE_TEST_SOUND28_WRITERS")){
   f->stage="Sound28 actual wipeout score producers before career accumulation";
   for(unsigned i=0;i<5;i++){float penalty=0.0f;e=ssx3_player_apply_wipeout_score(m->players[0],1.0f,1,&penalty);if(e)goto out;}
   if(m->players[0]->metrics->statistics.wipeout_secondary!=5){e=EIO;goto out;}
   e=sound28_career_clock(f);if(e)goto out;
  }
  if(gap_case&&inject_failure){
   /* Actual Focus registry failure retains the frame; exercise its normal
    * abort and reacquire before the very same live Race owner continues. */
   f->stage="career awards Race retained frame failure";
   e=ssx3_native_gameplay_close_actor_registry(&f->game);if(e)goto out;
   uint32_t tick=m->tick;int32_t elapsed=m->state_ticks;
   e=manager28_pump_frame(f,&done);
   int expected=e==ENODATA&&!done&&m->tick==tick&&m->state_ticks==elapsed+1&&m->frame.active&&
      ssx3_player_manager_retire_human(m,0)==EBUSY;
   int aborted=m->frame.active?ssx3_player_manager_frame_abort(m):0;
   e=expected&&aborted==ENODATA&&!m->frame.active?0:EIO;
   {int x=ssx3_native_gameplay_open_actor_registry(&f->game);if(!x)x=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(x&&!e)e=x;}
   if(e)goto out;
  }
  if(gap_case)f->stage="career awards arrival driver";
  e=getenv("SSX3_NATIVE_TEST_SOUND28_SUMMARY")&&career&&!gap_case?sound28_career_arrivals(f,round):
   gap_case?career_awards28_arrivals(f,gap_case==2):finish28_junction(f,changed);if(e)goto out;
  if(gap_case)f->stage="career awards final result";
  /* An actual Computer may finish during the long stagger; CF3E0 uses
   * its finished time in that case. Only the unchanged baseline requires
   * four unfinished projections. */
  if(!gap_case)for(unsigned i=0;i<4;i++)if(m->computers[i]->contact_elapsed_4d0>=0.0f){e=EIO;goto out;}
  if(requested_session==2){
   int32_t selected=-1;uint8_t flag,dirty;
   e=ssx3_game_mode_selected_handler(mode,&selected);if(e)goto out;
   e=ssx3_game_mode_script_gates(mode,&flag,&dirty);if(e)goto out;
   if(selected!=8||!dirty||m->state_ticks<=0){e=EIO;goto out;}
   for(unsigned i=0;i<6;i++)if(mode->ranks[i]<0||mode->ranks[i]>=6||
      mode->results[i]<=0||mode->results[i]==0x09090909){e=EIO;goto out;}
   for(unsigned i=0;i<2;i++)if(mode->ranks[i]>2&&m->humans[i]->score_winner_178){e=EIO;goto out;}
  }
  if(getenv("SSX3_NATIVE_TEST_AUDIO46_CHARTUNE")&&requested_session==1){e=audio46_chartune_probe(f);if(e)goto out;}
  if(gap_case){
   f->stage="career awards final rank and profile adjustment";
   int32_t selected=-1;e=ssx3_gameplay_ordering_first_selected(f->inputs.characters,f->inputs.service_data,&selected);if(e)goto out;
   uint32_t gap=(uint32_t)mode->results[1]-(uint32_t)mode->results[0];
   uint16_t expected_value=initial_value,expected_step=initial_step;
   if(gap_case==1){expected_step=(uint16_t)(expected_step+1u);if((int16_t)expected_step>1){
     if((int16_t)expected_value<2)expected_value=(uint16_t)(expected_value+1u);expected_step=0;}}
   else {expected_step=(uint16_t)(expected_step-1u);if((int16_t)expected_step< -1){
     if(expected_value)expected_value=(uint16_t)(expected_value-1u);expected_step=0;}}
   if(selected!=0||(gap_case==1?(mode->ranks[0]!=0||gap<=600u):mode->ranks[0]!=5)||
      gap_profile->current[1]!=expected_value||gap_profile->previous[1]!=expected_step){e=EIO;goto out;}
   fprintf(stderr,"CAREER_AWARDS28_GAP_ROUND case=%d round=%u rank=%d gap=%u profile=%u/%d\n",gap_case,round,mode->ranks[0],gap,gap_profile->current[1],(int16_t)gap_profile->previous[1]);
  }
  if(career&&!gap_case){
   int32_t next,previous,selected=-1;uint8_t flag,dirty;
   e=ssx3_game_mode_round_phases(mode,&next,&previous);if(e)goto out;
   e=ssx3_game_mode_script_gates(mode,&flag,&dirty);if(e)goto out;
   e=ssx3_gameplay_ordering_first_selected(f->inputs.characters,f->inputs.service_data,&selected);if(e)goto out;
   if(selected<0||selected>=6||mode->ranks[selected]<0||mode->ranks[selected]>2||
      next!=(round<3?(int32_t)round+1:0)||previous!=(round<3?(int32_t)round:0)||
      dirty!=(round==3)||m->state_ticks<=0){e=EIO;goto out;}
   if(getenv("SSX3_NATIVE_TEST_SOUND28_SUMMARY")){
    if(round==3){e=sound28_career_consume(f);if(e)goto out;}
   }
   fprintf(stderr,"CAREER_RACE28_ROUND_PASS round=%u next=%d previous=%d rank=%d elapsed=%d dirty=%u real_running_state_full_frames\n",
    round,next,previous,mode->ranks[selected],m->state_ticks,dirty);
  }
 }
 if(gap_case){
  int32_t selected=-1;e=ssx3_gameplay_ordering_first_selected(f->inputs.characters,f->inputs.service_data,&selected);if(e)goto out;
  if(selected!=0||(gap_case==1?(mode->ranks[0]!=0||((uint32_t)mode->results[1]-(uint32_t)mode->results[0])<=600u):mode->ranks[0]!=5)){e=EIO;goto out;}
  fprintf(stderr,"CAREER_AWARDS28_GAP_PASS case=%d rank=%d results=%d/%d actual_running_clock\n",gap_case,mode->ranks[0],mode->results[0],mode->results[1]);
 }else if(career)fprintf(stderr,"CAREER_RACE28_PASS actual_session0_rounds1_2_3 qualifier_participants positive_elapsed_unfinished_estimates real_results_awards_summary_calls declared_six_owner_component\n");
 else if(requested_session==2)fprintf(stderr,"MULTIPLAYER_RACE28_PASS actual_session2_two_Human_four_Computer_owner_frame authored_finish real_elapsed_results_camera_Sound_calls\n");
 else fprintf(stderr,"RACE_FINISH28_PASS original_BAM8_kind1 paired_Humans real_four_unfinished_Computers handler1_setup_estimates_results_camera44_Source_Sound_calls full_Manager_ticks\n");
out:
 if(e){
  fprintf(stderr,"RACE_FINISH28_FAILURE session=%d case=%d stage=%s error=%d frame=%u/%u course=%u/%d finish=%u tick=%u elapsed=%d state=%d\n",requested_session,gap_case,f->stage,e,
   m->frame.stage,m->frame.index,m->state3_course_progress.stage,m->state3_course_progress.error,m->state3_course_progress.finish_stage,m->tick,m->state_ticks,m->state);
  if(gap_case){
   int ready=-1,first=-1;int re=ssx3_gameplay_ordering_competitors_ready(m,&ready);
   int se=ssx3_gameplay_ordering_first_selected(f->inputs.characters,f->inputs.service_data,&first);
   fprintf(stderr,"CAREER_AWARDS28_STOP ready=%d/%d selected=%d/%d active0=%u initial=%u/%d actual=%u/%d\n",ready,re,first,se,
    f->inputs.characters->active_selections[0],initial_value,(int16_t)initial_step,
    gap_profile?gap_profile->current[1]:0,gap_profile?(int16_t)gap_profile->previous[1]:0);
   for(unsigned i=0;i<10;i++)fprintf(stderr,"CAREER_AWARDS28_ORDER index=%u rank=%d slot=%d result=%d\n",i,mode->ranks[i],mode->slots[i],mode->results[i]);
   const struct ssx3_player_track_data *track=&f->game.process->ai_paths.data;
   int target_printed=0;
   for(size_t j=0;j<track->secondary_count&&!target_printed;j++)for(size_t k=0;k<track->secondary[j].region_count;k++){
    const struct ssx3_player_track_region *r=&track->secondary[j].regions[k];if(r->kind!=1)continue;
    float sample[4];int x=ssx3_player_track_point(&track->secondary[j],ssx3_native_original_sub_f32(track->secondary[j].length,r->begin),sample,NULL);
    if(!x)fprintf(stderr,"CAREER_AWARDS28_TARGET path=%zu region=%g/%g target=%g/%g/%g\n",j,(double)r->begin,(double)r->end,(double)sample[0],(double)sample[1],(double)sample[2]);
    target_printed=1;break;
   }
   for(int i=0;i<m->player_count&&i<6;i++){struct ssx3_player *p=m->players[i];
    if(!p){fprintf(stderr,"CAREER_AWARDS28_PLAYER index=%d missing\n",i);continue;}
    ptrdiff_t path=-1;for(size_t j=0;j<track->secondary_count;j++)if(p->track.course_path==&track->secondary[j])path=(ptrdiff_t)j;
    fprintf(stderr,"CAREER_AWARDS28_PLAYER index=%d selection=%d human=%d view=%u contact=%g finish_time=%u disqualified=%u winner=%u course_path=%td cursor=%d remaining=%g/%g position=%g/%g/%g physics=%d/%d\n",
     i,p->selection_index,p->local_human_index,p->view_icon_class,(double)p->contact_elapsed_4d0,p->reset.value_4d8,p->score_disqualified_4e0,p->score_winner_178,path,p->track.course_cursor.segment,
     (double)p->track.course_remaining,(double)p->track.course_remaining_previous,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],p->physics.mode,p->physics.submode);
   }
  }
 }
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(m->frame.active)return x?x:EBUSY;}
 /* CD870 resets the live owner on the next case's selection. Retain it
  * between successful cases; explicitly reset at final teardown or error. */
 if(started&&e){int32_t selected=-1;int x=ssx3_game_mode_selected_handler(mode,&selected);if(x)return x;
  if(selected!=-1){x=ssx3_game_mode_reset_selected(mode);if(x)return x;}}
 if(changed){
  if(!ssx3_game_services_mode_session(services,saved.session,&native))return native?native:EIO;
  if(!ssx3_game_services_mode_category(services,saved.category,&accepted,&native)||!accepted)return native?native:ENODATA;
  if(!ssx3_game_services_mode_event(services,saved.event,&accepted,&native)||!accepted)return native?native:ENODATA;
  if(!ssx3_game_services_mode_course(services,saved.course,&native))return native?native:EIO;
  ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
  if(!ssx3_game_services_mode_variant(services,saved.variant,&accepted,&native)||!accepted)return native?native:ENODATA;
  if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;
 }
 if(paths){int x=finish28_paths(f,1);if(x)return x;}
 if(gap_case){int x=finish28_wscript_pending(f);if(x)return x;}
 int x=computer28_course_reset(f);if(x)return x;
 struct ssx3_player_reset_services reset={0};x=ssx3_player_manager_course_reset_inputs(m,&reset);if(x)return x;
 for(unsigned i=0;i<2;i++){x=ssx3_player_reset(m->humans[i],&reset);if(x)return x;}
 ssx3_player_manager_set_state(m,3);m->state_flag_15=1;
 if(!e){uint32_t tick=m->tick;e=manager28_pump_frame(f,&done);if(!e&&(!done||m->tick!=tick+1u))e=EIO;}
 if(!e)fprintf(stderr,"RACE_FINISH28_REUSE_PASS session=%d actual_original_paths_restore six_owner_reset ordinary_frame_reuse pending_parent_retirement\n",requested_session);
 return e;
}
static int player_race_finish28_probe(struct player_speech_fixture *f)
{
 if(getenv("SSX3_NATIVE_TEST_CAREER_AWARDS28")){
  struct ssx3_character_process *characters=f->inputs.characters;
  unsigned active=characters->active_selections[0];if(active>=6)return ERANGE;
  int character=characters->selections[active].character;if(character<0||character>=10)return ERANGE;
  struct ssx3_character_settings *profile=&characters->profiles[0][character];
  uint16_t value=profile->current[1],step=profile->previous[1];
  /* 51200/51280's reachable step range is -1..1. A saturated upper
   * profile must decrease first; every operation still comes from a full
   * selected Race finish, and the reverse sequence returns both words. */
  if((int16_t)step< -1||(int16_t)step>1||(int16_t)value<0||(int16_t)value>2)return ENODATA;
  int first=value==2?2:1,e=0,changed=0;
  for(unsigned n=0;n<3;n++){
   e=finish28_race_case(f,0,first,n==0);if(e)return e;
   if(profile->current[1]!=value){changed=1;break;}
  }
  if(!changed)return EIO;
  for(unsigned n=0;n<6;n++){
   if(profile->current[1]==value&&profile->previous[1]==step)break;
   int direction=profile->current[1]<value?1:profile->current[1]>value?2:
    (int16_t)profile->previous[1]<(int16_t)step?1:2;
   e=finish28_race_case(f,0,direction,0);if(e)return e;
  }
  if(profile->current[1]!=value||profile->previous[1]!=step)return EIO;
  fprintf(stderr,"CAREER_AWARDS28_GAP_RESTORE_PASS actual_results profile=%u/%d\n",value,(int16_t)step);
  return 0;
 }
 int e=finish28_race_case(f,1,0,0);if(e||getenv("SSX3_NATIVE_TEST_AUDIO46_CHARTUNE"))return e;
 e=finish28_race_case(f,0,0,0);return e?e:finish28_race_case(f,2,0,0);
}

/* Join actual Computer Sound borrowers rather than overriding their lifetime. */
static int rival28_retire_computers(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;double deadline=active_draw_time()+10.0;int e;
 do{e=ssx3_player_manager_retire_computers_for_phase(m,0);
  if(!m->computer_count)return e;
  if(e!=EBUSY)return e?e:EBUSY;
  e=ssx3_sound_player_queue_update(f->sound);if(e)return e;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(1);
}
/* The four-Computer Race component retires before this one-Human/one-Computer
 * component. Source D4E10's actual assignment setter and the native factory
 * create the rival in common slot 1; no roster storage is edited directly. */
static int player_rival28_computer_probe(struct player_speech_fixture *f,int *retired_human)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_player_manager *m=g->players;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_character_selection selections[6];int e=0,native=0,accepted=0,changed_paths=0,opened_timer=0;
 int32_t old_course=g->course->mapping.selection;
 if(!retired_human||m->human_count!=2||m->player_count!=6||m->computer_count!=4||!g->views||!g->views->owned_views[0])return ENODATA;
 *retired_human=0;if(!g->views->owned_views[0]->manual)return ENODATA;
 for(unsigned i=0;i<6;i++){unsigned k=f->inputs.characters->active_selections[i];if(k>=6)return ERANGE;selections[i]=f->inputs.service_data->current_selections[k];}
 f->stage="rival28 actual four-Computer and second-view retirement";
 e=rival28_retire_computers(f);if(e)return e;
 e=finish28_retire_second_human(f,retired_human);if(e){if(*retired_human)goto out;return e;}
 if(!g->timer){e=ssx3_native_gameplay_open_timer(g);if(e)goto out;opened_timer=1;}
 if(!g->replay||(g->replay->state!=14&&g->replay->state!=15)){e=ENOTSUP;goto out;}
 if(g->course_phase.script||g->course_phase.entry_stage||g->course_phase.state10_entry_stage||g->course_phase.state10_exit_stage){e=EBUSY;goto out;}
 e=threshold28_paths(f);if(e)goto out;changed_paths=1;
 for(int which=5;which<=6&&!e;which++)for(int session=0;session<=1&&!e;session++)for(int repeat=0;repeat<2&&!e;repeat++){
  int event=which==5?4:5,category=which==5?5:6;
  f->stage="rival28 real WScript event frame before reset";
  e=finish28_wscript_pending(f);if(e)break;
  f->stage="rival28 actual event/course/snapshot and handler selection";
  if(!ssx3_game_services_mode_session(services,session,&native)){e=native?native:EIO;break;}
  if(!ssx3_game_services_mode_category(services,category,&accepted,&native)||!accepted){e=native?native:ENODATA;break;}
  if(!ssx3_game_services_mode_event(services,event,&accepted,&native)||!accepted){e=native?native:ENODATA;break;}
  if(mode->map_catalog.course_id[14]!=14){e=ENODATA;break;}
  if(!ssx3_game_services_mode_course(services,14,&native)){e=native?native:EIO;break;}
  if(!ssx3_game_services_mode_variant(services,1,&accepted,&native)||!accepted){e=native?native:ENODATA;break;}
  if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)){e=native?native:EIO;break;}
  e=ssx3_game_mode_select_challenge(mode,services,f->inputs.characters,f->inputs.service_data);if(e)break;
  int32_t character,variant;e=ssx3_game_mode_transition_assignment(mode,1,&character,&variant);if(e)break;
  e=ssx3_game_services_transition_selection(services,1,character,variant);if(e)break;
  f->stage="rival28 actual Computer factory and asynchronous load";
  e=ssx3_player_manager_rebuild_computers(m,services);if(e)break;
  if(m->human_count!=1||m->computer_count!=1||m->player_count!=2||m->players[1]!=m->computers[0]||
     !m->owned_computers[0]||m->computers[0]->selection_index!=1||m->computers[0]->local_human_index!=-1){e=EIO;break;}
  {unsigned k=f->inputs.characters->active_selections[1];if(k>=6||f->inputs.service_data->current_selections[k].identity!=-1||
     f->inputs.service_data->current_selections[k].character!=character||f->inputs.service_data->current_selections[k].variant!=variant){e=EIO;break;}}
  {double deadline=active_draw_time()+60.0;
   for(;;){int ready=0;e=ssx3_player_manager_players_loaded(m,&ready);if(e||ready)break;
    e=ssx3_player_manager_load_first_pending(m);if(e&&e!=EBUSY)break;
    e=active_draw_pump(f);if(e)break;if(active_draw_time()>deadline){e=ETIMEDOUT;break;}}
   if(e)break;
  }
  {double deadline=active_draw_time()+60.0;
   do{e=ssx3_player_manager_reset_for_course(m,services,1);if(e!=EBUSY||m->course_reset_error)break;
    e=active_draw_pump(f);if(e)break;if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
   }while(1);if(e)break;
  }
  e=ssx3_player_manager_set_ranking(m,1);if(e)break;
  struct ssx3_player_reset_services reset={0};e=ssx3_player_manager_course_reset_inputs(m,&reset);if(e)break;
  e=ssx3_player_reset(m->humans[0],&reset);if(e)break;
  {float offsets[2][4];e=handler2_authored_offsets(f,offsets,1);if(e)break;}
  if(!g->views||!g->views->controllers[0]){e=ENODATA;break;}
  ssx3_game_view_controller_clear_trigger(g->views->controllers[0]);
  /* D5230's actual category5/6 producer enables the real Computer. The
   * state10 exit calls the actual constant-true rival threshold method. */
  e=finish28_wscript_pending(f);if(e)break;
  ssx3_gameplay_course_phase_construct(&g->course_phase);
  e=ssx3_native_gameplay_request_course(g,0,0);if(e)break;
  e=ssx3_gameplay_course_phase_acquire(g,&g->course_phase);if(e)break;
  e=ssx3_gameplay_course_state10_enter(g,&g->course_phase);if(e)break;
  e=ssx3_gameplay_course_state10_exit(g,&g->course_phase);if(e)break;
  if(!m->state_flag_15||g->course_phase.script){e=EIO;break;}
  /* The actual running-state frame produces elapsed ticks for the
   * unfinished rival estimate; state3 leaves that clock at zero. */
  ssx3_player_manager_set_state(m,5);
  f->stage="rival28 full Manager frames and authored ASS1 finish";
  e=handler2_finish28_junction(f);if(e)break;
  if(m->computers[0]->contact_elapsed_4d0>=0.0f||mode->ranks[0]<0||mode->ranks[0]>1||
     mode->ranks[1]<0||mode->ranks[1]>1||mode->ranks[0]==mode->ranks[1]||mode->results[1]==0x09090909){e=EIO;break;}
  if(which==5&&(uint32_t)mode->results[1]==0u){e=EIO;break;}
  fprintf(stderr,"RIVAL28_PASS handler=%d session=%d reuse=%d real_Human0_Computer1 course14 ASS1_component_frames_result_unfinished_projection\n",which,session,repeat);
  e=rival28_retire_computers(f);if(e)break;
 }
out:
 if(e&&g->course_phase.script){
  if(g->course_phase.state10_entry_stage<7){int x=ssx3_gameplay_course_phase_leave(g,&g->course_phase);if(x)return x;}
  if(g->course_phase.script)return e;
 }
 if(e)fprintf(stderr,"RIVAL28_FAILURE stage=%s error=%d frame=%u tick=%u human=%d computer=%d\n",f->stage,e,m->frame.stage,m->tick,m->human_count,m->computer_count);
 if(e)fprintf(stderr,"RIVAL28_RESET_DETAIL queued=%d reset=%u/%u/%d human_reset=%d computer_reset=%d\n",f->world_scripts.event_count,m->course_reset_stage,m->course_reset_index,m->course_reset_error,m->humans[0]?m->humans[0]->reset.failure:0,m->computers[0]?m->computers[0]->reset.failure:0);
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(m->frame.active)return x?x:EBUSY;}
 if(m->course_reset_stage){int x=ssx3_player_manager_cancel_course_reset(m);if(m->course_reset_stage)return x?x:EBUSY;if(!e)e=x;}
 if(m->phase_construct.kind){int x=ssx3_player_manager_cancel_phase_construction(m);if(m->phase_construct.kind)return x?x:EBUSY;if(!e)e=x;}
 if(m->computer_count){int x=rival28_retire_computers(f);if(m->computer_count)return x?x:EBUSY;if(!e)e=x;}
 if(changed_paths){int x=finish28_paths(f,1);if(!e)e=x;}
 if(old_course>=0&&old_course<23){int x=ssx3_course_requests_select(&g->course->requests,(unsigned)old_course,0,0);if(!e)e=x;}
 if(opened_timer){int x=ssx3_native_gameplay_close_timer(g);if(!e)e=x;}
 if(!ssx3_game_services_mode_session(services,saved.session,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_category(services,saved.category,&accepted,&native)&&!e)e=native?native:EIO;
 for(unsigned i=0;i<6;i++){int x=color27_selection(services,i,selections[i].character,selections[i].variant);if(!e)e=x;}
 if(!ssx3_game_services_mode_event(services,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_course(services,saved.course,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 if(!ssx3_game_services_mode_variant(services,saved.variant,&accepted,&native)&&!e)e=native?native:EIO;
 /* Color/variant restoration marks a selection as AI. Restore the actual
  * remaining Human controller before CD870 resolves the first selection. */
 f->stage="rival28 remaining Human controller and Race owner restoration";
 if(!ssx3_game_services_character_controller(services,0,m->humans[0]->local_human_index,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)&&!e)e=native?native:EIO;
 if(!e){e=ssx3_game_mode_select_race(mode,0,m,services,f->inputs.characters,f->inputs.service_data);}
 return e;
}
