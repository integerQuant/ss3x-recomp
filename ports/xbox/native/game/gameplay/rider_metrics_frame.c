#include "gameplay/rider_metrics.h"
#include "gameplay/rider_metrics_hud_number.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

struct milestone {float threshold,award;};
static const struct milestone wall[]={{0x1.8000000000000p+2f,0x1.3880000000000p+12f},{0x1.0000000000000p+3f,0x1.3880000000000p+12f},{0x1.4000000000000p+3f,0x1.3880000000000p+13f},{-0x1.0000000000000p+0f,0x0.0p+0f}};
static const struct milestone hold[]={{0x1.8000000000000p+1f,0x1.f400000000000p+11f},{0x1.8000000000000p+2f,0x1.f400000000000p+10f},{0x1.2000000000000p+3f,0x1.f400000000000p+9f},{-0x1.0000000000000p+0f,0x0.0p+0f}};
static const struct milestone ground[]={{0x1.4000000000000p+2f,0x1.f400000000000p+9f},{0x1.4000000000000p+3f,0x1.f400000000000p+10f},{0x1.e000000000000p+3f,0x1.f400000000000p+11f},{0x1.4000000000000p+4f,0x1.f400000000000p+11f},{0x1.9000000000000p+4f,0x1.f400000000000p+11f},{0x1.e000000000000p+4f,0x1.f400000000000p+11f},{0x1.1800000000000p+5f,0x1.f400000000000p+11f},{0x1.4000000000000p+5f,0x1.f400000000000p+11f},{0x1.6800000000000p+5f,0x1.f400000000000p+11f},{0x1.9000000000000p+5f,0x1.f400000000000p+11f},{0x1.b800000000000p+5f,0x1.f400000000000p+11f},{0x1.e000000000000p+5f,0x1.f400000000000p+11f},{0x1.0400000000000p+6f,0x1.f400000000000p+11f},{0x1.1800000000000p+6f,0x1.f400000000000p+11f},{0x1.2c00000000000p+6f,0x1.f400000000000p+11f},{0x1.4000000000000p+6f,0x1.f400000000000p+11f},{0x1.5400000000000p+6f,0x1.f400000000000p+11f},{0x1.6800000000000p+6f,0x1.f400000000000p+11f},{0x1.7c00000000000p+6f,0x1.f400000000000p+11f},{0x1.9000000000000p+6f,0x1.f400000000000p+11f},{0x1.a400000000000p+6f,0x1.f400000000000p+11f},{0x1.b800000000000p+6f,0x1.f400000000000p+11f},{0x1.cc00000000000p+6f,0x1.f400000000000p+11f},{0x1.e000000000000p+6f,0x1.f400000000000p+11f},{-0x1.0000000000000p+0f,0x0.0p+0f}};
static const struct milestone special[]={{0x1.0000000000000p+1f,0x1.f400000000000p+10f},{0x1.8000000000000p+1f,0x1.f400000000000p+10f},{0x1.0000000000000p+2f,0x1.f400000000000p+10f},{0x1.4000000000000p+2f,0x1.f400000000000p+10f},{0x1.8000000000000p+2f,0x1.f400000000000p+10f},{0x1.c000000000000p+2f,0x1.f400000000000p+10f},{0x1.0000000000000p+3f,0x1.f400000000000p+10f},{0x1.2000000000000p+3f,0x1.f400000000000p+10f},{0x1.4000000000000p+3f,0x1.f400000000000p+10f},{0x1.6000000000000p+3f,0x1.f400000000000p+10f},{0x1.8000000000000p+3f,0x1.f400000000000p+10f},{-0x1.0000000000000p+0f,0x0.0p+0f}};
static const struct milestone air_distance[]={{0x1.3880000000000p+13f,0x1.f400000000000p+9f},{0x1.7700000000000p+13f,0x1.7700000000000p+11f},{0x1.b580000000000p+13f,0x1.3880000000000p+12f},{0x1.f400000000000p+13f,0x1.b580000000000p+12f},{0x1.1940000000000p+14f,0x1.1940000000000p+13f},{0x1.3880000000000p+14f,0x1.7700000000000p+13f},{0x1.57c0000000000p+14f,0x1.f400000000000p+13f},{0x1.7700000000000p+14f,0x1.3880000000000p+14f},{0x1.9640000000000p+14f,0x1.d4c0000000000p+14f},{0x1.b580000000000p+14f,0x1.3880000000000p+15f},{0x1.d4c0000000000p+14f,0x1.86a0000000000p+15f},{-0x1.0000000000000p+0f,0x0.0p+0f}};

/* 33C60: one threshold per call; the threshold index is the real
 * trick-state word, and all five shared milestone HUD kinds retire first. */
static int milestone(struct ssx3_rider_metrics *m,uint32_t *index,const struct milestone *rows,
 size_t count,float elapsed,int32_t kind,uint32_t *award)
{
 if(*index>=count)return ERANGE;
 const struct milestone *row=&rows[*index];
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(row->threshold,0.0f);
 *award=0;if(order==SSX3_NUM_LESS)return 0;
 order=ssx3_native_original_compare_f32(elapsed,row->threshold);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)return 0;
 double value=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(row->award,m->score_scale),0.5);
 uint32_t bits=ssx3_native_pc24_integer_low_word(value);int32_t score;memcpy(&score,&bits,4);++*index;
 for(int32_t i=28;i<=32;i++){int e=ssx3_rider_metrics_clear_hud_kind(m,i);if(e)return e;}
 bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(elapsed));int32_t subject;memcpy(&subject,&bits,4);
 int32_t slot;int e=ssx3_rider_metrics_hud_number(m,kind,score,1.5f,subject,&slot);if(e)return e;
 *award=(uint32_t)score;return 0;
}

#include "player/player_owner.h"
#include "player/player_reset.h"
#include <xmmintrin.h>
static int active_timer(float value)
{
 enum ssx3_numeric_order o=ssx3_native_original_compare_f32(value,0.0f);
 return o==SSX3_NUM_EQUAL||o==SSX3_NUM_GREATER;
}
/*348F5..34B4A only: this internal ordered portion does not stand in for
 * the enclosing 34850, its preceding chain expiry or its HUD/Sound tail. */
static int score_frame_values(struct ssx3_rider_metrics *m,float step,float speed)
{
 struct ssx3_rider_trick_state *t=&m->trick;uint32_t award;int e;
 if(active_timer(t->secondary_time)){
  t->secondary_time=ssx3_native_original_add_f32(t->secondary_time,step);
  e=milestone(m,&t->value_80,wall,sizeof wall/sizeof wall[0],t->secondary_time,28,&award);if(e)return e;t->bonus_score+=award;
 }
 if(active_timer(t->value_38)){
  t->value_38=ssx3_native_original_add_f32(t->value_38,step);
  t->score=ssx3_native_original_add_f32(t->score,t->value_34);
  e=milestone(m,&t->value_84,hold,sizeof hold/sizeof hold[0],t->value_38,32,&award);if(e)return e;t->bonus_score+=award;
 }
 if(active_timer(t->air_time)){
  float distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(speed,step));
  t->air_time=ssx3_native_original_add_f32(t->air_time,distance);
  t->score=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(distance,0x1.a36e2ep-15f),t->score);
  if(ssx3_native_original_compare_f32(m->player->transform[10],0.0f)==SSX3_NUM_LESS)
   t->chain_score=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(distance,0x1.a36e2ep-13f),t->chain_score);
  e=milestone(m,&t->value_90,air_distance,sizeof air_distance/sizeof air_distance[0],t->air_time,29,&award);if(e)return e;t->bonus_score+=award;
 }
 if(active_timer(t->ground_time)){
  t->ground_time=ssx3_native_original_add_f32(t->ground_time,step);
  double gain=ssx3_native_pc24_mul_pair_extended(step,100.0f);gain=ssx3_native_pc24_divide_memory(gain,10000.0f);
  t->score=ssx3_native_pc24_add_store(gain,t->score);
  e=milestone(m,&t->value_88,ground,sizeof ground/sizeof ground[0],t->ground_time,30,&award);if(e)return e;t->bonus_score+=award;
 }
 if(active_timer(t->value_64)){
  t->value_64=ssx3_native_original_add_f32(t->value_64,step);
  double gain=ssx3_native_pc24_mul_pair_extended(step,500.0f);gain=ssx3_native_pc24_divide_memory(gain,10000.0f);
  t->score=ssx3_native_pc24_add_store(gain,t->score);
 }
 if(active_timer(t->value_70)){
  t->value_70=ssx3_native_original_add_f32(t->value_70,step);
  double gain=ssx3_native_pc24_mul_pair_extended(step,500.0f);gain=ssx3_native_pc24_divide_memory(gain,10000.0f);
  t->score=ssx3_native_pc24_add_store(gain,t->score);
  e=milestone(m,&t->value_8c,special,sizeof special/sizeof special[0],t->value_70,31,&award);if(e)return e;t->bonus_score+=award;
 }
 m->statistics.total_speed=ssx3_native_original_add_f32(m->statistics.total_speed,speed);
 m->statistics.speed_samples=ssx3_native_original_add_f32(m->statistics.speed_samples,1.0f);
 double smooth=ssx3_native_pc24_mul_pair_extended(speed,0x1.99999ap-4f);
 smooth=ssx3_native_pc24_add_registers(smooth,ssx3_native_pc24_mul_pair_extended(m->filtered_speed,0x1.ccccccp-1f));
 m->filtered_speed=ssx3_native_pc24_store_extended(smooth);
 if(ssx3_native_original_compare_f32(m->filtered_speed,m->statistics.maximum_filtered_speed)==SSX3_NUM_GREATER)m->statistics.maximum_filtered_speed=m->filtered_speed;
 if(ssx3_native_original_compare_f32(speed,m->statistics.maximum_speed)==SSX3_NUM_GREATER)m->statistics.maximum_speed=speed;
 return 0;
}

#include "gameplay/rider_metrics_frame.h"
#include "gameplay/rider_metrics_display.h"
#include "gameplay/rider_metrics_chain.h"
#include "gameplay/rider_metrics_finish.h"
#include "gameplay/sound_player_metric.h"
#include "gameplay/gameplay_owner.h"
/* 34850's horizontal shuffle/add and sqrtps include the original fourth lane. */
static float source_speed(const float velocity[4])
{
 __m128 v=_mm_loadu_ps(velocity);v=_mm_mul_ps(v,v);
 __m128 pair=_mm_shuffle_ps(v,v,0xb1);v=_mm_add_ps(v,pair);
 pair=_mm_shuffle_ps(v,v,0x4e);v=_mm_add_ps(v,pair);v=_mm_sqrt_ps(v);
 return _mm_cvtss_f32(v);
}
int ssx3_rider_metrics_update_frame(struct ssx3_rider_metrics *m,const struct ssx3_rider_finish_services *finish,
 const struct ssx3_player_reset_services *services,struct ssx3_game_services_owner *game_services)
{
 if(!m||!m->player||!finish||!services)return EINVAL;
 /* HUD-facing state may only run with its genuinely activated owner. */
 if(m->hud&&(!services->module||!services->module->ui||!services->module->state_service.initialized||
             (services->module->state_service.entry_incomplete||services->module->state_service.hud_closing)))return ENODATA;
 float step=ssx3_native_original_mul_f32(m->player->reset.value_36c,0x1.111112p-6f);
 float speed=source_speed(m->player->velocity);
 if(active_timer(m->chain_deadline)&&m->player->physics.mode==0&&m->player->physics.submode!=1){
  m->chain_deadline=ssx3_native_original_sub_f32(m->chain_deadline,step);
  enum ssx3_numeric_order o=ssx3_native_original_compare_f32(m->chain_deadline,0.0f);
  if(o==SSX3_NUM_LESS||o==SSX3_NUM_EQUAL){int e=ssx3_rider_metrics_finalize_chain(m,finish);if(e)return e;}
 }
 int e=score_frame_values(m,step,speed);if(e)return e;
 e=ssx3_rider_metrics_update_display(m,finish->sound,game_services);if(e)return e;
 if(m->hud)for(size_t i=0;i<m->hud_count;i++)ssx3_rider_hud_effect_tick(&m->hud[i]);
 m->active_effects[0]=m->active_effects[1]=0;m->effects_dirty=1;
 return ssx3_sound_player_trick_score(m->player,services,m->trick.score);
}
