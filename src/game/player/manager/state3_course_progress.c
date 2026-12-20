#include "player/manager/frame.h"
#include "player/manager/state3_course_progress.h"
#include "player/manager/state3_pose_frame.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "physics/contacts/contact_script.h"
#include "physics/routes/track_data.h"
#include "player/state/track_regions.h"
#include "physics/routes/track_frame.h"
#include "player/state/lifecycle.h"
#include "player/state/threshold_award.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "services/process/actor.h"
#include "frontend/startup/owner.h"
#include "services/modes/game_mode.h"
#include "replay/replay_owner.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/view.h"
#include "gameplay/views/controller.h"
#include "physics/sound/player_finish.h"
#include "player/speech/metric_speech.h"
#include "audio/process/sound_process.h"
#include "services/numeric/renderer_numeric.h"
#include <stdio.h>
#include "services/errors/diagnostics.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

static float course_squared(__m128 v)
{__m128 q=_mm_mul_ps(v,v);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));return _mm_cvtss_f32(_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e)));}
/* 35870: rank the nearest three secondary course paths using the real retained AIPaths. */
static int course_reselect(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint8_t skip_current)
{
 if(!s->track||!s->module||!s->module->process||!p->track.course_path)return ENODATA;
 float ahead=s->module->process->player.recovery_track_ahead;
 __m128 velocity=_mm_loadu_ps(p->velocity),predicted=_mm_loadu_ps(p->motion.position);
 float speed=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(course_squared(velocity))));
 if(!ssx3_native_float_equal(speed,0.0f))predicted=_mm_add_ps(predicted,_mm_mul_ps(velocity,_mm_set1_ps(ssx3_native_original_div_f32(ahead,speed))));
 float query[4];_mm_storeu_ps(query,predicted);
 const struct ssx3_player_track_path *paths[3],*selected=p->track.course_path;size_t count=0;
 int e=ssx3_player_track_course_candidates(s->track,query,paths,3,&count);if(e)return e;
 float best=1e37f;
 for(size_t i=0;i<count;i++){
  const struct ssx3_player_track_path *path=paths[i];if(!path)return ENODATA;
  if(path==p->track.course_path&&skip_current)continue;
  float nearest[4],separation,distance;e=ssx3_player_track_nearest(path,query,nearest,&separation,1,&distance);if(e)return e;
  if(path==p->track.course_path){
   float travelled=ssx3_native_original_sub_f32(path->length,p->track.course_remaining);
   float delta=ssx3_native_original_sub_f32(travelled,distance);uint32_t bits;memcpy(&bits,&delta,4);bits&=0x7fffffffu;memcpy(&delta,&bits,4);
   float limit=ssx3_native_original_add_f32(ahead,ahead);
   if(ssx3_native_original_compare_f32(delta,limit)==SSX3_NUM_GREATER)p->track.course_cursor.segment=-1;
  }
  float next[4],target=ssx3_native_original_add_f32(distance,ahead);e=ssx3_player_track_point(path,target,next,NULL);if(e)return e;
  float a=course_squared(_mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_loadu_ps(nearest)));
  float b=course_squared(_mm_sub_ps(predicted,_mm_loadu_ps(next)));
  float score=ssx3_native_original_add_f32(b,a);
  if(ssx3_native_original_compare_f32(score,best)==SSX3_NUM_LESS){best=score;selected=path;}
 }
 p->track.course_path=selected;return 0;
}

/* Sample only committed progress. Track pointers stay on the player actor
 * and the normal crash history needs no file writes while riding. */
static void race_progress(const struct ssx3_player_manager *m,const struct ssx3_player *p)
{
 if(p->local_human_index<0||!m->gameplay||!m->gameplay->process)return;
 const struct ssx3_game_mode_selection *mode=&m->gameplay->process->game_mode.selection;
 const struct ssx3_player_track_state *t=&p->track;
 if(m->tick%900==0)
  ssx3_diagnostic("ride course=%d event=%d rider=%d tick=%u left=%.0f segment=%d rank=%d",
   mode->course,mode->event,p->selection_index,m->tick,t->course_remaining,t->course_cursor.segment,p->course_rank_164);
 if(!m->trace_race||m->tick%2)return;
 const float *x=p->motion.position,*v=p->velocity,*nearby=t->other_nearest,*ahead=t->other_ahead;
 fprintf(stderr,"RACE_POSITION tick=%u state=%d course=%d event=%d rider=%d rank=%d left=%.1f segment=%d "
  "xyz=%.2f,%.2f,%.2f velocity=%.3f,%.3f,%.3f nearest=%.2f,%.2f ahead=%.2f,%.2f contact=%.2f surface=%d\n",
  m->tick,m->gameplay->state_service.current,mode->course,mode->event,p->selection_index,
  p->course_rank_164,t->course_remaining,t->course_cursor.segment,x[0],x[1],x[2],v[0],v[1],v[2],
  nearby[0],nearby[1],ahead[0],ahead[1],p->contact_elapsed_4d0,p->surface_kind);
}

/* 23E00: completed substeps remain committed across a native wait/error. */
static int finish_player(struct ssx3_player_manager *m,struct ssx3_player *p,
 const struct ssx3_player_reset_services *services)
{
 int e=0;if(!m->state3_course_progress.finish_stage){
  ssx3_diagnostic("finish rider=%d tick=%u time=%d rank=%d dq=%u",p->selection_index,m->tick,m->state_ticks,
   p->course_rank_164,(unsigned)p->score_disqualified_4e0);
  m->state3_course_progress.finish_stage=1;
 }
 if(m->state3_course_progress.finish_stage==1){e=ssx3_player_metrics_finish_chain(p);if(e)return e;m->state3_course_progress.finish_stage=2;}
 if(m->state3_course_progress.finish_stage==2){
  p->reset.value_4d8=(uint32_t)m->state_ticks+p->reset.value_4dc;
  if(ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f)==SSX3_NUM_LESS)p->contact_elapsed_4d0=0.0f;
  m->state3_course_progress.finish_stage=3;
 }
 if(m->state3_course_progress.finish_stage==3){e=ssx3_player_finish_submit_result(p);if(e)return e;m->state3_course_progress.finish_stage=4;}
 if(m->state3_course_progress.finish_stage==4){
  int32_t index=p->local_human_index;
  if(index==0||index==1){if(!m->gameplay||!m->gameplay->views||!m->gameplay->views->owned_views[index]||!m->gameplay->views->owned_views[index]->controller)return ENODATA;
   e=ssx3_game_view_controller_finish(m->gameplay->views->owned_views[index]->controller,m->tick);if(e)return e;}
  m->state3_course_progress.finish_stage=5;
 }
 if(m->state3_course_progress.finish_stage==5){struct ssx3_native_sound_context *sound=NULL;
  e=ssx3_player_sound_binding(p,&sound);if(e)return e;int done=0;
  e=ssx3_sound_player_finish_step(sound,p,services,&done);
  if(e){if(sound->finish_operation.error)m->state3_course_progress.error=e;return e;}if(!done)return EBUSY;
  m->state3_course_progress.finish_stage=6;
 }
 if(m->state3_course_progress.finish_stage==6){if(p->score_disqualified_4e0==1)p->score_winner_178=0;m->state3_course_progress.finish_stage=0;return 0;}
 return EINVAL;
}
/* Results transport selects the new event before the previous field
 * stops moving. A crossing on the outgoing route cannot score in the
 * selected event. Keep ordinary connected-course travel and any already
 * admitted finish running to completion. */
static int replacing_field(const struct ssx3_native_gameplay_state *g)
{
 return g&&(g->state_service.current==13||
  (g->state_service.current==14&&g->state_fourteen.ready)||
  (g->state_service.current==11&&g->course_phase.transport_loan));
}
/* 2F290 calls kind-0 before inspecting either region kind. */
static int course_region_callback(struct ssx3_player_manager *m,struct ssx3_player *p,
 const struct ssx3_player_track_region *r,const struct ssx3_player_reset_services *services)
{
 if(m->state3_course_progress.finish_stage)return finish_player(m,p,services);
 if(!m->gameplay||!m->gameplay->process)return ENODATA;
 struct ssx3_game_mode_process *mode=&m->gameplay->process->game_mode;
 int present=0,e=ssx3_player_service_kind_access(p,0,&present);if(e)return e;
 int32_t course=mode->selection.course;if(course<0||course>=23)return ERANGE;
 int32_t id=mode->map_catalog.course_id[course];
 int category=mode->selection.category,session=mode->selection.session;
 int admitted=category>=0&&category<=3;
 if((category==5||category==6)&&!admitted){uint8_t flag,other;
  e=ssx3_game_mode_script_gates(mode,&flag,&other);if(e)return e;admitted=flag!=0;
 }
 if(id==1||(id>=5&&id<=13)||session)admitted=1;
 if(r->kind==1&&admitted&&!replacing_field(m->gameplay)){enum ssx3_numeric_order contact=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
  if(contact==SSX3_NUM_LESS||contact==SSX3_NUM_UNORDERED){
   if(m->trace_finish)fprintf(stderr,"HUD47_FINISH_REASON reason=region tick=%u state_ticks=%d manager_state=%d game_state=%d player=%d contact=%g disqualified=%u course=%d id=%d category=%d session=%d kind=%d value=%d begin=%g end=%g path=%p length=%g previous=%g current=%g position=%g/%g/%g separation=%g travelled=%g\n",m->tick,m->state_ticks,m->state,m->gameplay->state_service.current,p->selection_index,(double)p->contact_elapsed_4d0,(unsigned)p->score_disqualified_4e0,course,id,category,session,r->kind,r->value,(double)r->begin,(double)r->end,(void *)p->track.course_path,p->track.course_path?(double)p->track.course_path->length:0.0,(double)m->state3_course_progress.previous_remaining,(double)p->track.course_remaining,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],(double)m->state3_course_progress.separation,(double)m->state3_course_progress.travelled);
   return finish_player(m,p,services);
  }
 }
 if(r->kind==11){if(!m->gameplay->replay)return ENODATA;
  if(m->trace_race)fprintf(stderr,"RACE_CHECKPOINT tick=%u course=%d event=%d rider=%d value=%d\n",
   m->tick,course,mode->selection.event,p->selection_index,r->value);
  return ssx3_native_replay_checkpoint(m->gameplay->replay,m,p->selection_index,r->value);
 }
 return 0;
}
static int course_progress(struct ssx3_player_manager *m,int *completed,int after_pose)
{
 if(!m||!completed||!m->constructed)return EINVAL;*completed=0;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->state3_course_progress.error)return m->state3_course_progress.error;
 if(!m->state3_course_progress.stage)m->state3_course_progress.stage=1;
 if(m->state3_course_progress.stage==1){int done=0;int e=0;
  if(after_pose){if(!m->frame.active||!m->frame.domain||!m->frame.pose_boundary||m->frame.stage!=3||m->state3_pose_frame.stage)return EBUSY;done=1;}
  else e=ssx3_player_manager_state3_through_pose(m,&done);
  if(done)m->state3_course_progress.stage=2;if(e){m->state3_course_progress.error=e;return e;}if(!done)return EBUSY;}
 int reselection_update=0;
 struct ssx3_player *p=ssx3_player_manager_frame_player(m,m->state3_course_progress.index);
 if(!ssx3_player_manager_frame_owns(m,m->state3_course_progress.index,p)){m->state3_course_progress.error=ENODATA;return ENODATA;}
 struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);
 if(e){m->state3_course_progress.error=e;return e;}
 if(m->state3_course_progress.stage==2){
  e=ssx3_player_contact_script(p,&s);if(e){m->state3_course_progress.error=e;return e;}
  m->state3_course_progress.stage=3;
 }
 if(m->state3_course_progress.stage==3){
  if(p->effect_owner_active){m->state3_course_progress.previous_count=0;
   m->state3_course_progress.region_index=0;m->state3_course_progress.stage=7;}
  else {
  uint32_t count=p->reset.value_5fc;if(count>12){m->state3_course_progress.error=ERANGE;return ERANGE;}
  m->state3_course_progress.previous_count=count;
  memcpy(m->state3_course_progress.previous_regions,p->track.course_regions,count*sizeof p->track.course_regions[0]);
  if(!p->track.course_path){m->state3_course_progress.error=ENODATA;return ENODATA;}
  e=ssx3_player_track_nearest_2d(p->track.course_path,p->motion.position,
   m->state3_course_progress.nearest,&p->track.course_cursor,
   &m->state3_course_progress.separation,&m->state3_course_progress.travelled);
  if(e){m->state3_course_progress.error=e;return e;}
  m->state3_course_progress.previous_remaining=p->track.course_remaining_previous;
  p->track.course_remaining=ssx3_native_original_sub_f32(p->track.course_path->length,m->state3_course_progress.travelled);
  m->state3_course_progress.stage=4;
  }
 }
course_update_after_reselect:
 if(m->state3_course_progress.stage==4){
  float current=p->track.course_remaining,previous=m->state3_course_progress.previous_remaining;
  enum ssx3_numeric_order c=ssx3_native_original_compare_f32(current,previous);
  if(c==SSX3_NUM_LESS){
   if(!s.track){m->state3_course_progress.error=ENODATA;return ENODATA;}
   while(m->state3_course_progress.threshold_index<s.track->tuning_count){
    const struct ssx3_player_track_tuning *t=&s.track->tuning[m->state3_course_progress.threshold_index];
    if(ssx3_native_float_equal(t->scalar,0.0f))break;
    if(ssx3_native_original_compare_f32(t->scalar,current)==SSX3_NUM_LESS)break;
    if(ssx3_native_original_compare_f32(t->scalar,previous)==SSX3_NUM_LESS){
     /* 2F240 copies the rank before the real rules and event gates. */
     p->course_rank_160=p->course_rank_164;
     if(!m->gameplay||!m->gameplay->process||!m->gameplay->process->frontend){m->state3_course_progress.error=ENODATA;return ENODATA;}
     struct ssx3_native_game_process_context *process=m->gameplay->process;
     if(!(process->frontend->frontend_rules.flags&(1u<<9))){
      int present=0;e=ssx3_player_service_kind_access(p,0,&present);
      if(e||!present){m->state3_course_progress.error=e?e:ENODATA;return m->state3_course_progress.error;}
      if(process->game_mode.selection.event==1){e=ssx3_player_threshold_award(p,t->value);if(e){m->state3_course_progress.error=e;return e;}}
     }
    }
    ++m->state3_course_progress.threshold_index;
   }
   p->reset.value_5fc=(uint32_t)ssx3_player_track_enumerate_course_regions(p->track.course_path,previous,current,p->track.course_regions);
   p->track.course_remaining_previous=current;
  }else p->reset.value_5fc=(uint32_t)ssx3_player_track_enumerate_course_regions(p->track.course_path,previous,previous,p->track.course_regions);
  if(m->trace_finish&&m->tick==0&&m->gameplay->process->game_mode.selection.course==11){
   unsigned end_marker=0;for(uint32_t i=0;i<p->reset.value_5fc;i++)if(p->track.course_regions[i].kind==1)++end_marker;
   fprintf(stderr,"HUD47_COURSE_START player=%d game_state=%d length=%g previous=%g current=%g travelled=%g regions=%u finish_regions=%u\n",p->selection_index,m->gameplay->state_service.current,(double)p->track.course_path->length,(double)previous,(double)current,(double)m->state3_course_progress.travelled,p->reset.value_5fc,end_marker);
  }
  m->state3_course_progress.stage=reselection_update?6:5;
 }
 if(m->state3_course_progress.stage==5){
  if(ssx3_native_original_compare_f32(p->track.course_remaining_previous,0.0f)==SSX3_NUM_GREATER){
   int reselect=0;uint8_t skip=0;int32_t tick;memcpy(&tick,&m->tick,4);
   if(ssx3_native_original_compare_f32(m->state3_course_progress.separation,500.0f)==SSX3_NUM_GREATER&&tick%60==0)reselect=1;
   else if(ssx3_native_pc24_compare_registers(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(ssx3_player_track_length(p->track.course_path)),200.0f),ssx3_native_pc24_load_extended(m->state3_course_progress.travelled))==SSX3_NUM_LESS){reselect=1;skip=1;}
   else if(ssx3_player_track_course_crosses_event(p->track.course_path,
    p->track.course_remaining_previous,p->track.course_remaining))reselect=1;
   if(reselect){
    const struct ssx3_player_track_path *old=p->track.course_path;
    e=course_reselect(p,&s,skip);if(e){m->state3_course_progress.error=e;return e;}
    if(p->track.course_path!=old){
     p->track.course_cursor.segment=-1;
     e=ssx3_player_track_nearest_2d(p->track.course_path,p->motion.position,m->state3_course_progress.nearest,&p->track.course_cursor,&m->state3_course_progress.separation,&m->state3_course_progress.travelled);
     if(e){m->state3_course_progress.error=e;return e;}
     m->state3_course_progress.previous_remaining=p->track.course_remaining_previous;
     p->track.course_remaining=ssx3_native_original_sub_f32(p->track.course_path->length,m->state3_course_progress.travelled);
     m->state3_course_progress.threshold_index=0;m->state3_course_progress.stage=4;
     /* The second 35FD0 returns directly to callbacks, not another reselect. */
     reselection_update=1;goto course_update_after_reselect;
    }
   }
  }
  m->state3_course_progress.stage=6;
 }
 if(m->state3_course_progress.stage==6){
  while(m->state3_course_progress.region_index<p->reset.value_5fc){
   struct ssx3_player_track_region *r=&p->track.course_regions[m->state3_course_progress.region_index];
   if(!m->state3_course_progress.finish_stage)for(uint32_t j=0;j<m->state3_course_progress.previous_count;j++)
    if(m->state3_course_progress.previous_regions[j].kind==r->kind&&m->state3_course_progress.previous_regions[j].value==r->value){m->state3_course_progress.previous_regions[j].kind=0;break;}
   e=course_region_callback(m,p,r,&s);if(e){if(e!=EBUSY||m->state3_course_progress.finish_stage!=5)m->state3_course_progress.error=e;return e;}
   ++m->state3_course_progress.region_index;
  }
  m->state3_course_progress.region_index=0;m->state3_course_progress.stage=7;
 }
 if(m->state3_course_progress.stage==7){
  while(m->state3_course_progress.region_index<m->state3_course_progress.previous_count){
   const struct ssx3_player_track_region *r=&m->state3_course_progress.previous_regions[m->state3_course_progress.region_index];
   if(r->kind){e=course_region_callback(m,p,r,&s);if(e){if(e!=EBUSY||m->state3_course_progress.finish_stage!=5)m->state3_course_progress.error=e;return e;}}
   ++m->state3_course_progress.region_index;
  }
  e=ssx3_player_track_frame(p,&s);if(e){m->state3_course_progress.error=e;return e;}
  if(m->trace_race||m->tick%900==0)race_progress(m,p);
  m->state3_course_progress.stage=8;
 }
 if(m->state3_course_progress.stage==8){
  /* Human +1C is 118C0, reading the actual Player+844 byte. */
  enum ssx3_numeric_order contact=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
  int resumed=m->state3_course_progress.finish_stage!=0;
  if(resumed){e=finish_player(m,p,&s);if(e){if(e!=EBUSY||m->state3_course_progress.finish_stage!=5)m->state3_course_progress.error=e;return e;}}
  if(!resumed&&!m->state3_course_progress.finish_speech&&!replacing_field(m->gameplay)&&p->view_icon_class&&(contact==SSX3_NUM_LESS||contact==SSX3_NUM_UNORDERED)){
   if(!m->gameplay||!m->gameplay->process||!m->gameplay->process->frontend){m->state3_course_progress.error=ENODATA;return ENODATA;}
   struct ssx3_native_game_process_context *process=m->gameplay->process;
   int present=0;e=ssx3_player_service_kind_access(p,0,&present);
   if(e||!present){m->state3_course_progress.error=e?e:ENODATA;return m->state3_course_progress.error;}
   if(process->game_mode.selection.category==4){m->state3_course_progress.stage=9;goto course_after_finish;}
   int32_t current,round,elapsed;uint8_t flag_b,flag_a;
   e=ssx3_game_mode_hud_state(&process->game_mode,&current,&round,&flag_b,&elapsed,&flag_a);
   if(e){m->state3_course_progress.error=e;return e;}
   int finish=0,timed_out=0;
   if(flag_a&&!(process->frontend->frontend_rules.flags&(1u<<9))){
    double v=(double)elapsed;
    if(elapsed<0)v=ssx3_native_pc24_add_memory_extended(v,0x1p+32f);
    float seconds=ssx3_native_pc24_store_extended(v);
    uint32_t seconds_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(seconds,0x1.111112p-6f));
    uint32_t deadline_bits=seconds_bits*60u;int32_t deadline;memcpy(&deadline,&deadline_bits,4);
    if(m->state_ticks>deadline)finish=timed_out=1;
   }
   if(!finish&&p->score_disqualified_4e0==1&&m->gameplay->state_service.current==4)finish=1;
   if(finish){
    if(m->trace_finish)fprintf(stderr,"HUD47_FINISH_REASON reason=%s tick=%u state_ticks=%d manager_state=%d game_state=%d player=%d contact=%g disqualified=%u category=%d current=%d round=%d flag_a=%u elapsed=%d flags=%08x position=%g/%g/%g\n",timed_out?"timeout":"disqualified",m->tick,m->state_ticks,m->state,m->gameplay->state_service.current,p->selection_index,(double)p->contact_elapsed_4d0,(unsigned)p->score_disqualified_4e0,process->game_mode.selection.category,current,round,(unsigned)flag_a,elapsed,process->frontend->frontend_rules.flags,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2]);
    if(timed_out){p->score_disqualified_4e0=1;m->state3_course_progress.finish_speech=1;}
    e=finish_player(m,p,&s);if(e){if(e!=EBUSY||m->state3_course_progress.finish_stage!=5)m->state3_course_progress.error=e;return e;}
   }
  }
  if(m->state3_course_progress.finish_speech){struct ssx3_native_sound_context *sound=NULL;
   e=ssx3_player_sound_binding(p,&sound);if(!e)e=ssx3_player_metric_special_speech(sound,p,2);
   if(e){m->state3_course_progress.error=e;return e;}m->state3_course_progress.finish_speech=0;
  }
  m->state3_course_progress.stage=9;
 }
course_after_finish:
 if(m->state3_course_progress.stage==9){
  if(!p->effect_owner_active){e=ssx3_player_metrics_frame(p);if(e){m->state3_course_progress.error=e;return e;}}
  m->state3_course_progress.stage=10;
 }
 if(m->state3_course_progress.stage==10){
  ssx3_player_publish_focus(p);
  if(++m->state3_course_progress.index<ssx3_player_manager_frame_count(m)){
   m->state3_course_progress.stage=2;m->state3_course_progress.previous_count=0;
   m->state3_course_progress.region_index=0;m->state3_course_progress.threshold_index=0;
   return course_progress(m,completed,after_pose);
  }
  memset(&m->state3_course_progress,0,sizeof m->state3_course_progress);*completed=1;return 0;
 }
 return EINVAL;
}
int ssx3_player_manager_state3_course_progress_prefix(struct ssx3_player_manager *m,int *completed)
{return course_progress(m,completed,0);}
int ssx3_player_manager_state3_course_progress_after_pose(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed)return EINVAL;*completed=0;
 if(!m->frame_executing||!m->frame_operation||!m->frame.active||!m->frame.domain||
    !m->frame.pose_boundary||m->frame.stage!=3||m->state3_pose_frame.stage||m->state3_pose_frame.executing||
    !m->gameplay||!m->gameplay->process||!m->gameplay->process->callbacks||
    !ssx3_native_actor_operation_current(m->gameplay->process->callbacks->actor,m->frame_operation))return EBUSY;
 return course_progress(m,completed,1);
}
int ssx3_player_manager_state3_course_progress_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 struct ssx3_runtime_cancel *c=&m->cancellations.course;ssx3_runtime_cancel_begin(c,m->state3_course_progress.error);
 if(c->cursor==0){if(m->state3_course_progress.finish_stage==4){
   struct ssx3_player *player=ssx3_player_manager_frame_player(m,m->state3_course_progress.index);
   if(!player||player->manager_owner!=m)return ssx3_runtime_cancel_pending(c,out,ENODATA);
   int32_t index=player->local_human_index;
   if(index==0||index==1){if(!m->gameplay||!m->gameplay->views||!m->gameplay->views->owned_views[index]||!m->gameplay->views->owned_views[index]->controller)return ssx3_runtime_cancel_pending(c,out,ENODATA);
    struct ssx3_sound_cancel_outcome child={0};int e=ssx3_game_view_controller_selection_abort_continue(m->gameplay->views->owned_views[index]->controller,&child);ssx3_runtime_cancel_join(c,&child);
    if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
   }
  }c->cursor=1;}
 if(c->cursor==1){if(m->state3_course_progress.finish_stage==5){
  struct ssx3_player *player=ssx3_player_manager_frame_player(m,m->state3_course_progress.index);
  if(!player||player->manager_owner!=m)return ssx3_runtime_cancel_pending(c,out,ENODATA);
  struct ssx3_native_sound_context *sound=NULL;int e=ssx3_player_sound_binding(player,&sound);
  if(e||!sound)return ssx3_runtime_cancel_pending(c,out,e?e:ENODATA);
  if(sound->finish_operation.stage&&sound->finish_operation.player!=player)return ssx3_runtime_cancel_pending(c,out,EBUSY);
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_player_finish_abort_continue(sound,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
 }
 m->state3_course_progress.finish_stage=0;c->cursor=2;}

 {struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_player_manager_state3_through_pose_abort_continue(m,&child);ssx3_runtime_cancel_join(c,&child);
  if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);
 }
 memset(&m->state3_course_progress,0,sizeof m->state3_course_progress);return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_course_progress_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_course_progress.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_course_progress_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
