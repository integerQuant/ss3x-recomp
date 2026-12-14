#include "physics/routes/track_frame.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "physics/routes/track_data.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
static float track_frame_squared(__m128 v)
{__m128 q=_mm_mul_ps(v,v);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));return _mm_cvtss_f32(_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e)));}
/* 35AC0: actual candidate ranking and cursor rebind. The current path may
 * remain selected; native storage borrows the same retained AIPaths owner. */
int ssx3_player_track_reselect(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint8_t skip_current)
{
 if(!s->track||!s->module||!s->module->process||!p->track.other_path||!p->player_class||!p->player_class->track_class)return ENODATA;
 float ahead=s->module->process->player.recovery_track_ahead;
 __m128 velocity=_mm_loadu_ps(p->velocity);float speed=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(track_frame_squared(velocity))));
 __m128 predicted=_mm_loadu_ps(p->motion.position);
 if(!ssx3_native_float_equal(speed,0.0f))predicted=_mm_add_ps(predicted,_mm_mul_ps(velocity,_mm_set1_ps(ssx3_native_original_div_f32(ahead,speed))));
 float query[4];_mm_storeu_ps(query,predicted);
 const struct ssx3_player_track_path *paths[6],*selected=NULL;size_t count=0;
 int e=ssx3_player_track_candidates_filtered(s->track,query,paths,6,&count,0);if(e)return e;
 float best=1e37f,best_cost=-1.0f;
 for(size_t i=0;i<count;i++){
  const struct ssx3_player_track_path *path=paths[i];if(!path)return ENODATA;
  if(path==p->track.other_path&&skip_current)continue;
  float nearest[4],separation,distance;e=ssx3_player_track_nearest(path,query,nearest,&separation,1,&distance);if(e)return e;
  double limit=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(ssx3_player_track_length(path)),200.0f);
  if(ssx3_native_pc24_compare_registers(limit,ssx3_native_pc24_load_extended(distance))==SSX3_NUM_LESS)continue;
  if(!path->segment_count)return ENOTSUP;
  float target=ssx3_native_original_add_f32(ahead,distance),next[4];
  e=ssx3_player_track_point(path,target,next,NULL);if(e)return e;
  float a=track_frame_squared(_mm_sub_ps(_mm_loadu_ps(p->motion.position),_mm_loadu_ps(nearest)));
  float b=track_frame_squared(_mm_sub_ps(predicted,_mm_loadu_ps(next)));
  float score=ssx3_native_original_add_f32(b,a);
  if(p->player_class->track_class(p)==1){
   if(!p->player_class->track_cost)return ENOTSUP;
   float cost;e=p->player_class->track_cost(p,path,s,&cost);if(e)return e;
   if(ssx3_native_original_compare_f32(cost,best_cost)==SSX3_NUM_GREATER){best_cost=cost;selected=path==p->track.other_path?NULL:path;}
  }else if(ssx3_native_original_compare_f32(score,best)==SSX3_NUM_LESS){best=score;selected=path==p->track.other_path?NULL:path;}
 }
 if(!selected)return 0;
 p->track.other_path=selected;p->track.other_cursor.segment=-1;
 e=ssx3_player_track_nearest_2d(selected,p->motion.position,p->track.other_nearest,
  &p->track.other_cursor,&p->track.other_separation,&p->track.other_distance);if(e)return e;
 float target=ssx3_native_original_add_f32(p->track.other_distance,ahead);
 e=ssx3_player_track_point(selected,target,p->track.other_ahead,NULL);if(e)return e;
 p->track.other_distance_previous=p->track.other_distance;return 0;
}

/* EADE0, primary and base path virtual +4. Its comparisons deliberately
 * admit unordered endpoints and it performs no forward-motion test. */
static int track_frame_crosses_event(const struct ssx3_player_track_path *path,float previous,float current)
{
 for(size_t i=0;i<path->region_count;i++){
  const struct ssx3_player_track_region *r=&path->regions[i];
  if(ssx3_native_original_compare_f32(current,r->begin)==SSX3_NUM_LESS||
     ssx3_native_original_compare_f32(previous,r->end)==SSX3_NUM_GREATER)continue;
  if(r->kind==20||r->kind==18)return 1;
 }
 return 0;
}

#include "player/manager/manager.h"
/* 36290: 355E0 is an actual constant-false function, so the inverse planar
 * EB260 path is always taken at this caller. The manager supplies the real
 * tick and retained path owners supply every query/region. */
int ssx3_player_track_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->module||!s->module->process||!s->players||!p->track.other_path)return EINVAL;
 struct ssx3_player_track_state *track=&p->track;
 track->other_distance_previous=track->other_distance;
 int e=ssx3_player_track_nearest_2d(track->other_path,p->motion.position,track->other_nearest,
  &track->other_cursor,&track->other_separation,&track->other_distance);if(e)return e;
 float lookahead=ssx3_native_original_add_f32(track->other_distance,s->module->process->player.recovery_track_ahead);
 e=ssx3_player_track_point(track->other_path,lookahead,track->other_ahead,NULL);if(e)return e;
 memcpy(track->other_previous_ahead,track->other_ahead,16);
 if(ssx3_native_original_compare_f32(track->course_remaining_previous,0.0f)==SSX3_NUM_GREATER){
  int reselect=0;uint8_t skip_current=0;
  int32_t tick;uint32_t tick_bits=ssx3_player_manager_tick(s->players);memcpy(&tick,&tick_bits,4);
  if(ssx3_native_original_compare_f32(track->other_separation,500.0f)==SSX3_NUM_GREATER&&tick%60==0)reselect=1;
  else {
   double limit=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(ssx3_player_track_length(track->other_path)),200.0f);
   if(ssx3_native_pc24_compare_registers(limit,ssx3_native_pc24_load_extended(track->other_distance))==SSX3_NUM_LESS){reselect=1;skip_current=1;}
   else if(track_frame_crosses_event(track->other_path,track->other_distance_previous,track->other_distance))reselect=1;
  }
  if(reselect){e=ssx3_player_track_reselect(p,s,skip_current);if(e)return e;}
 }
 float x=ssx3_native_original_sub_f32(track->other_ahead[0],track->other_nearest[0]);
 float y=ssx3_native_original_sub_f32(track->other_ahead[1],track->other_nearest[1]);
 track->other_heading=ssx3_action_atan2(y,x);return 0;
}
