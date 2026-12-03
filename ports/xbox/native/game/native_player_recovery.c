#include "native_player_recovery.h"
#include "native_player_owner.h"
#include "native_player_reset.h"
#include "native_player_transition.h"
#include "native_player_lifecycle.h"
#include "native_rider_metrics_hud_number.h"
#include "native_sound_player_jump.h"
#include "native_replay_owner.h"
#include "native_gameplay_owner.h"
#include "native_game_process_context.h"
#include "native_renderer_numeric.h"
#include "native_menu_animation_owner.h"
#include "native_rider_metrics_scores.h"
#include "native_transition_manager.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_player_challenge_recovery(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 p->physics.recovery.triggered=1;
 int e=ssx3_player_physics_change_submode(p,s,9);if(e)return e;
 e=ssx3_player_physics_change_mode(p,s,3);if(e)return e;
 p->physics.animation_state.selection_state=0;return 0;
}
int ssx3_player_recovery_handoff(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 uint8_t requested,int32_t reason,int *taken)
{
 if(!p||!s||!taken)return EINVAL;*taken=0;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 if(!requested&&!reason)return 0;
 p->effect_intensity_354=p->air_stream_intensity=0.0f;
 int e=0;
 if(reason==1||reason==4)e=ssx3_rider_metrics_wrong_way(p->metrics);
 if(!e){p->physics.recovery.triggered=reason!=0;e=ssx3_player_physics_change_submode(p,s,9);}
 if(!e)e=ssx3_player_physics_change_mode(p,s,3);
 struct ssx3_native_sound_context *sound=NULL;
 if(!e)e=ssx3_player_sound_binding(p,&sound);
 if(!e)e=ssx3_sound_player_recovery(sound,p,s);
 if(!e&&(!s->module||!s->module->replay||!s->players))e=ENODATA;
 if(!e)e=ssx3_native_replay_cancel_statistics(s->module->replay,s->players,p->selection_index);
 if(e){p->physics.input_failure=e;return e;}
 *taken=1;return 0;
}

static float distance_squared(const float a[4],const float b[4])
{
 __m128 v=_mm_sub_ps(_mm_loadu_ps(a),_mm_loadu_ps(b)),q=_mm_mul_ps(v,v);
 q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));return _mm_cvtss_f32(q);
}
int ssx3_player_reselect_recovery_track(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->track||!s->module||!s->module->process)return EINVAL;
 const struct ssx3_player_process *t=&s->module->process->player;
 const struct ssx3_player_track_path *paths[6],*replacement=NULL;size_t count;
 int e=ssx3_player_track_candidates(s->track,p->motion.position,paths,6,&count);if(e)return e;
 float best=1e37f;
 for(size_t i=0;i<count;i++){
  float nearest[4],ahead[4],separation,along;
  e=ssx3_player_track_nearest(paths[i],p->motion.position,nearest,&separation,1,&along);if(e)return e;
  /*EAFF0 leaves nearest untouched on an empty path. Authored recovery paths
   * require actual segment backing before this consumer can be admitted. */
  if(!paths[i]->segment_count)return ENOTSUP;
  float length=ssx3_player_track_length(paths[i]);
  if(!ssx3_player_view_icon_class(p)&&ssx3_native_pc24_compare_registers(
   ssx3_native_pc24_sub_memory_extended(length,200.0f),along)==SSX3_NUM_LESS)continue;
  float distance=ssx3_native_original_add_f32(t->recovery_track_ahead,along);
  e=ssx3_player_track_following(paths[i],&distance,ahead);if(e)return e;
  float cost=ssx3_native_original_add_f32(distance_squared(p->motion.position,ahead),distance_squared(p->motion.position,nearest));
  if(ssx3_native_original_compare_f32(cost,best)==SSX3_NUM_LESS){
   best=cost;replacement=paths[i]==p->track.other_path?NULL:paths[i];
  }
 }
 if(!p->track.other_path)return 0;
 if(replacement)p->track.other_path=replacement;
 p->track.other_cursor.segment=-1;
 e=ssx3_player_track_nearest_2d(p->track.other_path,p->motion.position,p->track.other_nearest,
  &p->track.other_cursor,&p->track.other_separation,&p->track.other_distance);if(e)return e;
 e=ssx3_player_track_following(p->track.other_path,&p->track.other_distance,p->track.other_nearest);if(e)return e;
 float distance=ssx3_native_original_add_f32(t->recovery_track_ahead,p->track.other_distance);
 e=ssx3_player_track_following(p->track.other_path,&distance,p->track.other_ahead);if(e)return e;
 p->track.other_distance_previous=p->track.other_distance;return 0;
}
int ssx3_player_recovery_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||p->load_state!=7||p->physics.submode!=9)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 float old=p->physics.recovery.phase;
 p->physics.recovery.phase=ssx3_player_channel_approach(old,1.0f,
  ssx3_native_original_mul_f32(p->reset.value_36c,0x1.99999cp-6f));
 int e=0;enum ssx3_numeric_order c=ssx3_native_original_compare_f32(old,0.5f);
 if((c==SSX3_NUM_LESS||c==SSX3_NUM_EQUAL)&&
    ssx3_native_original_compare_f32(p->physics.recovery.phase,0.5f)==SSX3_NUM_GREATER){
  e=ssx3_player_reselect_recovery_track(p,s);if(e)goto done;
  float direction[4],lift;
  e=ssx3_player_track_direction(p->track.other_path,p->track.other_distance,direction);if(e)goto done;
  e=ssx3_player_recovery_height(p,&lift);if(e)goto done;
  e=ssx3_player_reset_place(p,s,p->track.other_nearest,direction,lift,0x11f);if(e)goto done;
  e=ssx3_player_resume_course(p,s,1);if(e)goto done;
  float penalty;e=ssx3_rider_metrics_course_reset(p->metrics,p->physics.recovery.triggered?0:1,&penalty);if(e)goto done;
  e=ssx3_player_apply_score_gain(p,penalty,1);if(e)goto done;
 }
 uint32_t bits;memcpy(&bits,&p->physics.recovery.phase,sizeof bits);
 if(bits==0x3f800000u){
  if(p->animation_events_enabled&&p->local_human_index>=0){
   struct ssx3_transition_manager *transition=ssx3_gameplay_module_transition(s->module,p->local_human_index);
   if(!transition){e=ENODATA;goto done;}
   e=ssx3_transition_manager_reset(transition);if(e)goto done;
  }
  float discarded;e=ssx3_player_finish_jump_score(p,0,0,&discarded);if(e)goto done;
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
  if(!a||!a->lists||!a->lists[2].head){e=ENODATA;goto done;}
  a->lists[2].head->transform_parameter=UINT32_C(0x3f800000);
  e=ssx3_player_physics_change_submode(p,s,4);if(e)goto done;
  e=ssx3_player_physics_change_mode(p,s,1);
 }
done:
 if(e)p->physics.input_failure=e;return e;
}
