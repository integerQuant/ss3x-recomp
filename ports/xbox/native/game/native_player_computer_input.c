#include "native_player_computer_input.h"
#include "native_player_computer.h"
#include "native_player_manager.h"
#include "native_player_manager_frame.h"
#include "native_player_step.h"
#include "native_player_proximity.h"
#include "native_player_reset.h"
#include "native_game_process_context.h"
#include "native_gameplay_owner.h"
#include "native_game_services.h"
#include "native_game_services_data.h"
#include "native_game_random.h"
#include "native_renderer_numeric.h"
#include "native_replay_input_history.h"
#include "native_player_track_regions.h"
#include "native_player_track_frame.h"
#include "native_renderer_owner.h"
#include "native_action_math.h"
#include "native_player_contact_physics.h"
#include "native_menu_animation_owner.h"
#include "native_menu_animation_select.h"
#include "native_animation_process.h"
#include "native_player_lifecycle.h"
#include "native_player_service_scale.h"
#include <xmmintrin.h>
#include <errno.h>
#include <string.h>

/* 193B0: 16DD0 selects the first real active Human proximity record.
 * The other Player and process tuning remain owned by the manager/process. */
static int update_target(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const float *t,float *out)
{
 if(!s->service_data||!s->service_data->owner||!s->mode)return ENODATA;
 int present=0,e=ssx3_game_services_kind_access(s->service_data->owner,0,&present);if(e)return e;if(!present)return ENODATA;
 int index=-1;
 for(int i=0;i<6;i++)if(p->proximity[i].active&&p->proximity[i].other_human){index=i;break;}
 *out=1.0f;
 if(index<0||!p->reset.value_15c||s->mode->session==2)return 0;
 if(index>=s->players->player_count||!s->players->players[index])return ENODATA;
 /* Source 27CEE0, 0x47435000. */
 uint32_t threshold_bits=0x47435000u;float threshold;memcpy(&threshold,&threshold_bits,4);
 enum ssx3_numeric_order ord=ssx3_native_original_compare_f32(p->track.course_remaining,threshold);
 if(ord==SSX3_NUM_GREATER||ord==SSX3_NUM_EQUAL)return 0;
 float difference=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(
  s->players->players[index]->track.course_remaining,p->track.course_remaining));
 int a=ssx3_native_original_compare_f32(difference,p->reset.value_154);
 if((a==SSX3_NUM_EQUAL||a==SSX3_NUM_GREATER)&&(p->reset.value_15c==2||p->reset.value_15c==3)){
  double v=ssx3_native_pc24_sub_extended(difference,p->reset.value_154);
  v=ssx3_native_pc24_divide_memory(v,p->reset.value_154);
  float k=ssx3_native_pc24_add_store(v,1.0f);
  *out=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(t[55],k));return 0;
 }
 int b=ssx3_native_original_compare_f32(difference,p->reset.value_158);
 if(b==SSX3_NUM_GREATER&&(p->reset.value_15c==1||p->reset.value_15c==3)){
  double v=ssx3_native_pc24_sub_extended(difference,p->reset.value_158);
  v=ssx3_native_pc24_divide_memory(v,p->reset.value_158);
  v=ssx3_native_pc24_add_memory_extended(v,1.0f);
  float k=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(v,1.0f));
  *out=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(k),t[54]);
 }
 return 0;
}
/* 1F200 -> 1E900. Preserve the intermediate PC24 values and the source store. */
static float approach(float current,float target,float limit)
{
 double high=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(target),limit);
 int high_order=ssx3_native_pc24_compare_registers(high,ssx3_native_pc24_load_extended(current));
 if(high_order==SSX3_NUM_LESS||high_order==SSX3_NUM_EQUAL)
  return ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(current,limit));
 double low=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(target),limit);
 int low_order=ssx3_native_pc24_compare_registers(low,ssx3_native_pc24_load_extended(current));
 if(low_order==SSX3_NUM_GREATER)
  return ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(current),limit);
 return target;
}
/* 17AA0, Physics mode 6: real tick, selection and gameplay 202C70 stream. */
static int start_packet(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const float *t,struct ssx3_replay_input_record *packet,int decide)
{
 struct ssx3_player *p=&c->player;int32_t tick;memcpy(&tick,&s->players->tick,4);
 /* 17AAF FILD i32 is exact, then 17ABD stores F32 before subtraction. */
 float tick_spill=ssx3_native_pc24_store_extended((double)tick);
 float remaining=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(t[58],tick_spill));
 float cutoff=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(t[60],60.0f));
 uint32_t offset_bits=(uint32_t)p->selection_index*10u-10u;int32_t offset;memcpy(&offset,&offset_bits,4);
 /* 17AF1 FILD i32 and 17AF5 FSTP F32 precede the subtraction. */
 float offset_spill=ssx3_native_pc24_store_extended((double)offset);
 cutoff=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(cutoff,offset_spill));
 int order=ssx3_native_original_compare_f32(remaining,cutoff);
 if((order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER)&&p->selection_index<4){
  packet->first=(packet->first&~UINT32_C(0x20000))|UINT32_C(0x1f000);return 0;
 }
 double second=ssx3_native_pc24_mul_pair_extended(t[59],60.0f);
 order=ssx3_native_pc24_compare_registers(second,ssx3_native_pc24_load_extended(remaining));
 if(order==SSX3_NUM_GREATER&&p->selection_index<3){
  packet->first=(packet->first&~UINT32_C(0x1e000))|UINT32_C(0x21000);return 0;
 }
 if(decide&&tick%20==0){
  if(!s->random)return ENODATA;
  uint32_t draw=ssx3_game_random_next(s->random);
  int32_t signed_draw;memcpy(&signed_draw,&draw,4);
  double loaded=(double)signed_draw; /* FILD retains every signed i32 bit. */
  if(signed_draw<0)loaded=ssx3_native_pc24_add_memory_extended(loaded,0x1p32f);
  float draw_spill=ssx3_native_pc24_store_extended(loaded); /* 17BB5 */
  c->value_e70=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(draw_spill),100.0f);
  if(!(ssx3_game_random_next(s->random)&1u))c->value_e70=-c->value_e70;
 }
 uint32_t v=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(c->value_e70,31.0f));
 packet->first=(packet->first&~UINT32_C(0x3f000))|((v<<12)&UINT32_C(0x3f000));return 0;
}
/* 15980 uses these exact packed SSE reduction and reciprocal-square-root
 * stages; zero, NaN and the fourth lane remain observable. */
static __m128 ai_dot(__m128 a,__m128 b)
{
 __m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 return _mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
}
static __m128 ai_normalize(__m128 v,const struct ssx3_render_world *w)
{
 __m128 square=ai_dot(v,v),r=_mm_rsqrt_ps(square);
 __m128 correction=_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),_mm_mul_ps(_mm_mul_ps(square,r),r));
 return _mm_mul_ps(_mm_mul_ps(_mm_mul_ps(correction,r),_mm_loadu_ps(w->normalization_half)),v);
}
/* 15BF0 -> 15980. The native Player view of Source +4F0/+510 is the
 * retained other-path nearest / previous-ahead pair, not the Course path. */
static float ai_steer_to(struct ssx3_player *p,const struct ssx3_render_world *w,const float t[3],__m128 target)
{
 __m128 position=_mm_loadu_ps(p->motion.position);
 __m128 up=_mm_loadu_ps(p->transform+8);
 int order=ssx3_native_original_compare_f32(p->transform[10],0.0f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)up=_mm_loadu_ps(w->unit_axes[2]);
 __m128 velocity=_mm_loadu_ps(p->velocity);
 __m128 cross=_mm_sub_ps(_mm_shuffle_ps(_mm_mul_ps(velocity,_mm_shuffle_ps(up,up,0xc9)),
                                         _mm_mul_ps(velocity,_mm_shuffle_ps(up,up,0xc9)),0xc9),
                         _mm_mul_ps(_mm_shuffle_ps(up,up,0xc9),_mm_shuffle_ps(velocity,velocity,0xd2)));
 __m128 delta=_mm_sub_ps(target,position);
 /* Source stores the vector then writes exactly the Z lane to +0. */
 float lanes[4];_mm_storeu_ps(lanes,delta);lanes[2]=0.0f;delta=_mm_loadu_ps(lanes);
 __m128 direction=ai_normalize(delta,w);
 __m128 projection=_mm_mul_ps(up,ai_dot(direction,up));
 direction=ai_normalize(_mm_sub_ps(direction,projection),w);
 float side=_mm_cvtss_f32(ai_dot(direction,cross));
 float front=_mm_cvtss_f32(ai_dot(direction,velocity));
 float angle=ssx3_action_atan2(side,front);uint32_t bits;memcpy(&bits,&angle,4);bits&=0x7fffffffu;
 float magnitude;memcpy(&magnitude,&bits,4);
 uint32_t scale_bits=0x40c9453eu;float scale;memcpy(&scale,&scale_bits,4);
 magnitude=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(magnitude,scale));
 int threshold=ssx3_native_original_compare_f32(magnitude,t[1]);
 if(threshold==SSX3_NUM_LESS)return 0.0f;
 if(ssx3_native_original_compare_f32(magnitude,t[2])==SSX3_NUM_GREATER)magnitude=t[2];
 threshold=ssx3_native_original_compare_f32(angle,0.0f);
 if(threshold==SSX3_NUM_LESS)magnitude=ssx3_native_original_negate_f32(magnitude);
 return magnitude;
}
static float ai_steer(struct ssx3_player *p,const struct ssx3_render_world *w,const float t[3])
{
 __m128 position=_mm_loadu_ps(p->motion.position);
 __m128 target=_mm_add_ps(_mm_loadu_ps(p->track.other_previous_ahead),
  _mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(p->track.other_nearest),position),
             _mm_set1_ps(ssx3_native_original_load_store_f32(t[0]))));
 return ai_steer_to(p,w,t,target);
}
static float ai_length(__m128 v){return _mm_cvtss_f32(_mm_sqrt_ps(ai_dot(v,v)));}
static void ai_pack(uint32_t *word,uint32_t mask,unsigned shift,float value)
{
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(value,31.0f));
 *word=(*word&~mask)|((bits<<shift)&mask);
}
/* 17E50: the output direction is initialized even on a miss. */
static int ai_turn_region(struct ssx3_player *p,int *found,uint8_t *direction)
{
 if(!p->track.other_path)return ENODATA;
 struct ssx3_player_track_region rows[12];
 float end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(p->track.other_distance),50.0f);
 size_t count=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,rows);
 *found=0;*direction=0;
 for(size_t i=0;i<count;i++)if(rows[i].kind==19){*found=1;*direction=rows[i].value>0;break;}
 return 0;
}
/* 17D70: the speed and passed outputs are written only on a hit. */
static int ai_speed_region(struct ssx3_player *p,int *found,float *speed,uint8_t *passed)
{
 if(!p->track.other_path)return ENODATA;
 struct ssx3_player_track_region rows[12];
 float end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(p->track.other_distance),600.0f);
 size_t count=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,rows);
 *found=0;
 for(size_t i=0;i<count;i++)if(rows[i].kind==17){
  uint32_t bits=0x41de38e3u;float factor;memcpy(&factor,&bits,4);
  float value=ssx3_native_pc24_store_extended((double)rows[i].value);
  *speed=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(value,factor));
  int order=ssx3_native_original_compare_f32(p->track.other_distance,rows[i].begin);
  *passed=order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL; /* Source tests C0. */
  *found=1;break;
 }
 return 0;
}
/* 191C0: a shove attempt uses the live proximity table, process-owned
 * relationship service and the Player's last-shove tick. */
static int ai_shove(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 struct ssx3_native_game_process_context *process,int *found,uint8_t *side)
{
 struct ssx3_player *p=&c->player;
 int32_t tick;memcpy(&tick,&s->players->tick,4);*found=0;
 if(tick%6)return 0;
 float facing=ssx3_action_atan2(p->transform[5],p->transform[4]);
 for(int i=0;i<s->players->player_count;i++){
  if(i==p->selection_index)continue;
  int order=ssx3_native_original_compare_f32(p->proximity[i].distance,200.0f);
  if(order!=SSX3_NUM_LESS)continue;
  float delta=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(facing,p->proximity[i].heading));
  float angle=ssx3_action_wrap_angle(delta),absolute;
  uint32_t bits;memcpy(&bits,&angle,4);bits&=0x7fffffffu;memcpy(&absolute,&bits,4);
  uint32_t low_bits=0x3f060a92u,high_bits=0x40278d36u;float low,high;
  memcpy(&low,&low_bits,4);memcpy(&high,&high_bits,4);
  if(ssx3_native_original_compare_f32(absolute,low)!=SSX3_NUM_GREATER||
     ssx3_native_original_compare_f32(absolute,high)!=SSX3_NUM_LESS)continue;
  int e=ssx3_native_game_process_relationship_get(process);if(e)return e;
  int relationship;e=ssx3_player_proximity_relationship(s,(unsigned)p->selection_index,(unsigned)i,&relationship);if(e)return e;
  if(relationship<3)continue;
  uint32_t deadline_bits=p->reset.value_16c+120u;int32_t deadline;memcpy(&deadline,&deadline_bits,4);
  if(deadline>=tick)continue;
  *side=ssx3_native_original_compare_f32(angle,0.0f)==SSX3_NUM_GREATER;
  p->reset.value_16c=s->players->tick;*found=1;return 0;
 }
 return 0;
}
/* 19050: retained action timer, sampled only when an actual nearby
 * Human has animation category 13. */
static int ai_timed_action(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const float *t,int *result)
{
 *result=0;
 int order=ssx3_native_original_compare_f32(c->value_f90,0.0f);
 if(order==SSX3_NUM_LESS){c->value_f90=0.0f;return 0;}
 if(order==SSX3_NUM_GREATER){
  c->value_f90=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(c->value_f90,0x1.111112p-6f));
  *result=c->value_f94;return 0;
 }
 int32_t tick;memcpy(&tick,&s->players->tick,4);if(tick%6)return 0;
 for(int i=0;i<s->players->player_count;i++){
  if(i==c->player.selection_index)continue;
  struct ssx3_player *other=s->players->players[i];
  if(!other)return ENODATA;
  if(!ssx3_player_view_icon_class(other))continue;
  order=ssx3_native_original_compare_f32(c->player.proximity[i].distance,200.0f);
  if(order!=SSX3_NUM_LESS)continue;
  if(!s->animations||!other->load_prefix.animation.animation)return ENODATA;
  uint32_t category;if(!ssx3_animation_process_category(s->animations,other->load_prefix.animation.animation,1,&category))return ENODATA;
  if(category!=13)continue;
  if(!s->random)return ENODATA;
  float threshold=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(t[65],100.0f));
  uint32_t sample=ssx3_game_random_next(s->random)%100u;
  float sample_f=ssx3_native_pc24_store_extended((double)sample);
  *result=ssx3_native_original_compare_f32(threshold,sample_f)==SSX3_NUM_GREATER;
  c->value_f94=(uint8_t)*result;c->value_f90=t[66];return 0;
 }
 return 0;
}
/* 17F50 and 16E00: select from the six actual proximity records.  A
 * retained target leaves direction untouched; callers initialize it. */
static int ai_competitor(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 int *found,uint8_t *direction)
{
 struct ssx3_player *p=&c->player;
 if(c->value_ed0>=0){
  if(c->value_ed0>=6)return ERANGE;
  int d=ssx3_native_original_compare_f32(p->proximity[c->value_ed0].distance,1050.0f);
  int side=ssx3_native_original_compare_f32(p->track.other_separation,600.0f);
  if(d==SSX3_NUM_GREATER||side==SSX3_NUM_GREATER)c->value_ed0=-1;
 }
 int32_t tick;memcpy(&tick,&s->players->tick,4);
 if(c->value_ed0<0&&ssx3_native_original_compare_f32(p->track.other_separation,540.0f)==SSX3_NUM_LESS&&tick%12==0){
  uint32_t initial_bits=0x501502f9u;float best;memcpy(&best,&initial_bits,4);
  float heading=ssx3_action_atan2(p->transform[5],p->transform[4]);
  for(int i=0;i<6;i++){
   const struct ssx3_player_proximity *near=&p->proximity[i];if(!near->active)continue;
   int order=ssx3_native_original_compare_f32(near->distance,700.0f);
   if(order==SSX3_NUM_GREATER)continue;
   uint8_t target=p->reset.flag_168&&p->reset.value_170==i;
   float delta=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(near->heading,heading));
   float cosine=ssx3_native_original_cos_f32(ssx3_action_wrap_angle(delta));
   if(target){uint32_t bits;memcpy(&bits,&cosine,4);bits&=0x7fffffffu;memcpy(&cosine,&bits,4);}
   double weight=target?ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(cosine),1.0f):
     ssx3_native_pc24_sub_extended(1.0f,cosine);
   float score=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(weight,near->distance));
   order=ssx3_native_original_compare_f32(score,best);
   if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){best=score;c->value_ed0=i;*direction=target;}
  }
 }
 *found=c->value_ed0>=0;return 0;
}
/* 17520: query live other-path regions and consume real jump/action fields. */
static int mode_two(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,struct ssx3_replay_input_record *packet)
{
 struct ssx3_player *p=&c->player;
 if(!s->render_world||!p->track.other_path)return ENODATA;
 const float *t=process->computer_tuning;
 struct ssx3_player_track_region region[12];
 float end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(t[61]),p->track.other_distance);
 size_t n=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,region);
 float speed=ai_length(_mm_loadu_ps(p->velocity));
 uint32_t threshold_bits=0x430ae38eu;float threshold;memcpy(&threshold,&threshold_bits,4);
 double low=ssx3_native_pc24_sub_extended(c->value_e70,threshold);
 if(ssx3_native_pc24_compare_registers(low,ssx3_native_pc24_load_extended(speed))==SSX3_NUM_GREATER)
  packet->first|=UINT32_C(0x4000);
 if(c->flags_e88_e8e[3]){
  __m128 begin=_mm_loadu_ps(c->vector_eb0);
  float travelled=ai_length(_mm_sub_ps(_mm_loadu_ps(p->motion.position),begin));
  float total=ai_length(_mm_sub_ps(_mm_loadu_ps(c->vector_ec0),begin));
  double bound=ssx3_native_pc24_sub_extended(total,t[61]);
  if(ssx3_native_pc24_compare_registers(bound,ssx3_native_pc24_load_extended(travelled))==SSX3_NUM_GREATER)
   packet->first|=UINT32_C(0x2000);
  return 0;
 }
 for(size_t i=0;i<n;i++)if(region[i].kind==16){
  packet->first|=UINT32_C(0x2000);
  float point[4];int e=ssx3_player_track_point(p->track.other_path,region[i].end,point,NULL);if(e)return e;
  __m128 offset=_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(p->track.other_nearest),_mm_loadu_ps(p->motion.position)),_mm_set1_ps(0.5f));
  float steer=ai_steer_to(p,s->render_world,process->computer_steering_tuning,_mm_sub_ps(_mm_loadu_ps(point),offset));
  ai_pack(&packet->second,UINT32_C(0x3f),0,steer);break;
 }
 ai_pack(&packet->first,UINT32_C(0x1f8000),15,c->value_e9c);
 ai_pack(&packet->first,UINT32_C(0x7e00000),21,c->value_ea0);
 return 0;
}
/* 19980: kind19 comes from 17E50 against Player+ A78's real AI path;
 * +520/+524 are the retained previous/current distances on that path. */
static int mode_one(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,struct ssx3_replay_input_record *packet)
{
 struct ssx3_player *p=&c->player;
 if(!s->render_world||!p->track.other_path)return ENODATA;
 int found;uint8_t direction;
 int e=ai_turn_region(p,&found,&direction);if(e)return e;
 float steer=ai_steer(p,s->render_world,process->computer_steering_tuning);
 uint32_t word=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(steer,31.0f));
 packet->first=(packet->first&~UINT32_C(0x00fc0000))|((word<<18)&UINT32_C(0x00fc0000));
 if(!found){packet->second&=~UINT32_C(0x3f);return 0;}
 float turn=direction?-1.0f:1.0f;
 word=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(turn,31.0f));
 packet->second=(packet->second&~UINT32_C(0x3f))|(word&UINT32_C(0x3f));
 float tilt=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(
  ssx3_native_pc24_load_extended(p->transform[2]),ssx3_native_pc24_load_extended(p->transform[2])));
 if(ssx3_native_original_compare_f32(tilt,-1.0f)==SSX3_NUM_LESS)tilt=-1.0f;
 else if(ssx3_native_original_compare_f32(tilt,1.0f)==SSX3_NUM_GREATER)tilt=1.0f;
 uint32_t bits;memcpy(&bits,&tilt,4);bits&=0x7fffffffu;float absolute;memcpy(&absolute,&bits,4);
 if(ssx3_native_original_compare_f32(absolute,0.1f)==SSX3_NUM_GREATER){
  word=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(tilt,31.0f));
  packet->first=(packet->first&~UINT32_C(0x3f000000))|((word<<24)&UINT32_C(0x3f000000));
 }
 return 0;
}
/* 180F0 -> 167A0: the probability low endpoint is the real process
 * BSS cell; the other endpoint and skill are live Source tuning. */
static int ai_jump_actions(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,uint8_t a,uint8_t b,uint8_t special,uint8_t direction)
{
 if(!s->random)return ENODATA;
 float low=process->computer_action_probability_315c40,high=process->computer_steering_tuning[6];
 uint8_t choice=0;
 if(ssx3_native_original_compare_f32(low,high)!=SSX3_NUM_GREATER){
  double range=ssx3_native_pc24_sub_extended(high,low);
  range=ssx3_native_pc24_mul_extended(range,c->value_e7c);
  float cutoff=ssx3_native_pc24_add_store(range,low);
  uint32_t sample=ssx3_game_random_next(s->random)%100u;
  int order=ssx3_native_original_compare_f32(cutoff,ssx3_native_pc24_store_extended((double)sample));
  choice=order!=SSX3_NUM_GREATER;
 }
 c->action_e84=-1;c->flags_e88_e8e[0]=!!(a||b);c->flags_e88_e8e[1]=choice;
 c->flags_e88_e8e[4]=special;c->flags_e88_e8e[2]=0;c->flags_e88_e8e[3]=direction;
 if(c->flags_e88_e8e[0]){
  c->value_e9c=a?1.0f:0.0f;c->value_ea0=b?1.0f:0.0f;
  if(ssx3_game_random_next(s->random)&1u)c->value_e9c=-c->value_e9c;
  if(ssx3_game_random_next(s->random)&1u)c->value_ea0=-c->value_ea0;
 }
 return 0;
}
struct ai_jump_region {
 int found;
 uint8_t passed,bit0,bit1,bit2,bit3;
};
static int ai_jump_region(struct ssx3_player_computer *c,struct ai_jump_region *out)
{
 *out=(struct ai_jump_region){0};
 struct ssx3_player *p=&c->player;if(!p->track.other_path)return ENODATA;
 struct ssx3_player_track_region rows[12];
 float end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(p->track.other_distance),300.0f);
 size_t count=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,rows);
 for(size_t i=0;i<count;i++)if(rows[i].kind==16){
  int32_t value=rows[i].value;int32_t shifted=value>>4;
  uint32_t bits=0x41de38e3u;float factor;memcpy(&factor,&bits,4);
  float spilled=ssx3_native_pc24_store_extended((double)shifted);
  c->value_e70=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(spilled,factor));
  struct ai_jump_region result={.found=1,
   .bit0=(uint8_t)((uint32_t)value&1u),.bit1=(uint8_t)(((uint32_t)value>>1)&1u),
   .bit2=(uint8_t)(((uint32_t)value>>2)&1u),.bit3=(uint8_t)(((uint32_t)value>>3)&1u)};
  int order=ssx3_native_original_compare_f32(rows[i].begin,p->track.other_distance);
  result.passed=order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL;
  int e=ssx3_player_track_point(p->track.other_path,rows[i].begin,c->vector_eb0,NULL);if(e)return e;
  e=ssx3_player_track_point(p->track.other_path,rows[i].end,c->vector_ec0,NULL);if(e)return e;
  *out=result;return 0;
 }
 return 0;
}
/* 18260: boost while braking, using the same packed speed calculation as
 * 181B0. */
static void ai_brake_boost(struct ssx3_player_computer *c,struct ssx3_replay_input_record *packet)
{
 float speed=ai_length(_mm_loadu_ps(c->player.velocity));
 uint32_t threshold_bits=0x44505555u;float threshold;memcpy(&threshold,&threshold_bits,4);
 float boost=ssx3_native_original_compare_f32(speed,threshold)==SSX3_NUM_LESS?1.0f:0x1.f0a3d8p-1f;
 uint32_t value=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(boost,31.0f));
 packet->first=(packet->first&UINT32_C(0x03fcffff))|(value<<26)|UINT32_C(0x30000);
}
/* 15F30 hit branch; a miss must change to 15C50 and call it immediately. */
static int ai_jump_stage_hit(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,struct ssx3_replay_input_record *packet,
 uint8_t passed,uint8_t b0,uint8_t b1,uint8_t b2,uint8_t b3)
{
 if(!s->render_world)return ENODATA;
 float steer=ai_steer(&c->player,s->render_world,process->computer_steering_tuning);
 ai_pack(&packet->first,UINT32_C(0x03f00000),20,steer);
 uint32_t bits;memcpy(&bits,&steer,4);bits&=0x7fffffffu;float absolute;memcpy(&absolute,&bits,4);
 double limit=ssx3_native_pc24_mul_pair_extended(process->computer_steering_tuning[3],100.0f);
 if(passed&&ssx3_native_pc24_compare_registers(limit,ssx3_native_pc24_load_extended(c->player.track.other_separation))==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(absolute,process->computer_steering_tuning[4])==SSX3_NUM_LESS){
  int e=ai_jump_actions(c,s,process,b1,b0,b2,b3);if(e)return e;
  packet->first|=UINT32_C(0xc000);return 0;
 }
 float speed=ai_length(_mm_loadu_ps(c->player.velocity));
 double lower=ssx3_native_pc24_sub_extended(c->value_e70,0x1.15c71cp+7f);
 if(ssx3_native_pc24_compare_registers(lower,ssx3_native_pc24_load_extended(speed))==SSX3_NUM_GREATER)
  ai_brake_boost(c,packet);
 else{
  double upper=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(c->value_e70),0x1.15c71cp+7f);
  if(ssx3_native_pc24_compare_registers(upper,ssx3_native_pc24_load_extended(speed))==SSX3_NUM_LESS)
   packet->second=(packet->second&~UINT32_C(0x3f))|UINT32_C(0x1f);
 }
 return 0;
}
/* 181B0: normal acceleration is suppressed by the live E78 tuning. */
static void ai_accelerate(struct ssx3_player_computer *c,const struct ssx3_player_process *process,
 struct ssx3_replay_input_record *packet)
{
 float speed=ai_length(_mm_loadu_ps(c->player.velocity));
 uint32_t bits=0x44505555u;float threshold;memcpy(&threshold,&bits,4);
 float boost=ssx3_native_original_compare_f32(speed,threshold)==SSX3_NUM_LESS?1.0f:0x1.f0a3d8p-1f;
 if(ssx3_native_original_compare_f32(c->value_e78,process->computer_steering_tuning[5])==SSX3_NUM_LESS)boost=0.0f;
 ai_pack(&packet->first,UINT32_C(0xfc000000),26,boost);
}
static int stage_cruise(struct ssx3_player_computer *,struct ssx3_replay_input_record *);
static int stage_jump(struct ssx3_player_computer *,struct ssx3_replay_input_record *);
static int stage_avoid(struct ssx3_player_computer *,struct ssx3_replay_input_record *);
static int stage_chase(struct ssx3_player_computer *,struct ssx3_replay_input_record *);
void ssx3_player_computer_stages_init(struct ssx3_player_process *process)
{
 process->computer_stages[0]=stage_jump;process->computer_stages[1]=stage_cruise;
 process->computer_stages[2]=stage_avoid;process->computer_stages[3]=stage_chase;
}
static void ai_set_stage(struct ssx3_player_computer *c,unsigned stage)
{
 struct ssx3_player_process *process=&c->player.manager_owner->gameplay->process->player;
 c->input_stage_fa8=process->computer_stages[stage];c->value_f96=(uint16_t)stage;
}
static int ai_stage_inputs(struct ssx3_player_computer *c,struct ssx3_player_reset_services *s,
 struct ssx3_player_process **process)
{
 struct ssx3_player_manager *m=c->player.manager_owner;
 if(!m||!m->gameplay||!m->gameplay->process)return ENODATA;
 *process=&m->gameplay->process->player;
 *s=(struct ssx3_player_reset_services){0};
 return ssx3_player_manager_course_reset_inputs(m,s);
}
/* 15C50: steering, speed/turn regions, then the actual stage changes. */
static int stage_cruise(struct ssx3_player_computer *c,struct ssx3_replay_input_record *packet)
{
 struct ssx3_player_reset_services s;struct ssx3_player_process *process;
 int e=ai_stage_inputs(c,&s,&process);if(e)return e;
 if(!s.render_world)return ENODATA;
 struct ssx3_player *p=&c->player;
 ai_pack(&packet->first,UINT32_C(0x03f00000),20,ai_steer(p,s.render_world,process->computer_steering_tuning));
 int found;uint8_t passed;
 e=ai_speed_region(p,&found,&c->value_e70,&passed);if(e)return e;
 if(found){
  float speed=ai_length(_mm_loadu_ps(p->velocity));
  double upper=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(c->value_e70),0x1.15c71cp+7f);
  if(ssx3_native_pc24_compare_registers(upper,ssx3_native_pc24_load_extended(speed))==SSX3_NUM_LESS){
   if(passed)packet->second=(packet->second&~UINT32_C(0x3f))|UINT32_C(0x1f);
  }else{
   double lower=ssx3_native_pc24_sub_extended(c->value_e70,0x1.15c71cp+7f);
   if(ssx3_native_pc24_compare_registers(lower,ssx3_native_pc24_load_extended(speed))==SSX3_NUM_GREATER){
    if(passed)ai_brake_boost(c,packet);else ai_accelerate(c,process,packet);
   }
  }
 }else{
  uint8_t direction;e=ai_turn_region(p,&found,&direction);if(e)return e;
  if(found){
   float turn=direction?-1.0f:1.0f;
   if(c->value_ea4==0){ai_pack(&packet->second,UINT32_C(0xfc0),6,turn);c->value_ea4=60;}
   else if(c->value_ea4>0){
    --c->value_ea4;if(c->value_ea4<=0)c->value_ea4=-1;
    ai_pack(&packet->second,UINT32_C(0xfc0),6,-turn);
   }else ai_pack(&packet->second,UINT32_C(0xfc0),6,turn);
  }else{
   c->value_ea4=0;
   int intensity=ssx3_native_original_compare_f32(p->effect_scalar_364,0.9f);
   if((intensity==SSX3_NUM_EQUAL||intensity==SSX3_NUM_GREATER)&&ssx3_native_original_compare_f32(p->effect_intensity_35c,0.0f)==SSX3_NUM_GREATER&&
      ssx3_native_original_compare_f32(c->value_e78,process->computer_brake_threshold_2ef768)==SSX3_NUM_GREATER)
    packet->first|=UINT32_C(0x20000);
   ai_accelerate(c,process,packet);
  }
 }
 struct ai_jump_region jump;
 e=ai_jump_region(c,&jump);if(e)return e;
 if(jump.found){c->value_ed0=-1;ai_set_stage(c,0);return 0;}
 uint8_t direction=0;e=ai_competitor(c,&s,&found,&direction);if(e)return e;
 if(found){
  if(direction)ai_set_stage(c,3);
  else{
   if(c->value_ed0>=s.players->player_count||!s.players->players[c->value_ed0])return ENODATA;
   if(!ssx3_player_view_icon_class(s.players->players[c->value_ed0]))ai_set_stage(c,2);
  }
 }
 return 0;
}
static int stage_jump(struct ssx3_player_computer *c,struct ssx3_replay_input_record *packet)
{
 struct ssx3_player_reset_services s;struct ssx3_player_process *process;
 int e=ai_stage_inputs(c,&s,&process);if(e)return e;
 struct ai_jump_region jump;
 e=ai_jump_region(c,&jump);if(e)return e;
 if(!jump.found){ai_set_stage(c,1);return stage_cruise(c,packet);}
 return ai_jump_stage_hit(c,&s,process,packet,jump.passed,jump.bit0,jump.bit1,jump.bit2,jump.bit3);
}
static int ai_follow_transitions(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,int chasing)
{
 struct ai_jump_region jump;
 int e=ai_jump_region(c,&jump);if(e)return e;
 if(jump.found){c->value_ed0=-1;ai_set_stage(c,0);return 0;}
 int found;uint8_t direction=(uint8_t)chasing;
 e=ai_competitor(c,s,&found,&direction);if(e)return e;
 if(!found){ai_set_stage(c,1);return 0;}
 if(!chasing&&direction){ai_set_stage(c,3);return 0;}
 if(chasing&&!direction){
  if(c->value_ed0>=s->players->player_count||!s->players->players[c->value_ed0])return ENODATA;
  if(!ssx3_player_view_icon_class(s->players->players[c->value_ed0]))ai_set_stage(c,2);
 }
 return 0;
}
/* 16450: avoid a real selected competitor; 35AC0 retains the actual path
 * owner and cursor rather than creating an artificial alternate path. */
static int stage_avoid(struct ssx3_player_computer *c,struct ssx3_replay_input_record *packet)
{
 struct ssx3_player_reset_services s;struct ssx3_player_process *process;
 int e=ai_stage_inputs(c,&s,&process);if(e)return e;
 if(!s.render_world||c->value_ed0<0||c->value_ed0>=s.players->player_count)return ENODATA;
 struct ssx3_player *p=&c->player,*other=s.players->players[c->value_ed0];if(!other)return ENODATA;
 float delta=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(p->proximity[c->value_ed0].heading,p->track.other_heading));
 float angle=ssx3_action_wrap_angle(delta),absolute;uint32_t bits;memcpy(&bits,&angle,4);bits&=0x7fffffffu;memcpy(&absolute,&bits,4);
 uint32_t right_bits=0x3fc90fdbu;float right;memcpy(&right,&right_bits,4);
 float own_speed=ai_length(_mm_loadu_ps(p->velocity)),other_speed=ai_length(_mm_loadu_ps(other->velocity));
 float steer=0.0f;
 if(ssx3_native_original_compare_f32(absolute,right)==SSX3_NUM_GREATER){
  steer=ai_steer(p,s.render_world,process->computer_steering_tuning);
  if(ssx3_native_original_compare_f32(own_speed,other_speed)==SSX3_NUM_LESS)ai_brake_boost(c,packet);
  else ai_accelerate(c,process,packet);
 }else{
  float cone=ssx3_action_atan2(150.0f,p->proximity[c->value_ed0].distance);
  int cone_order=ssx3_native_original_compare_f32(cone,absolute);
  int speed_order=ssx3_native_original_compare_f32(other_speed,own_speed);
  if((cone_order==SSX3_NUM_GREATER||cone_order==SSX3_NUM_EQUAL||cone_order==SSX3_NUM_UNORDERED)&&
     (speed_order==SSX3_NUM_LESS||speed_order==SSX3_NUM_UNORDERED)){
   if(!other->player_class||!other->player_class->track_class)return ENODATA;
   if(other->player_class->track_class(other)){
    if(other->track.other_path==p->track.other_path){e=ssx3_player_track_reselect(p,&s,0);if(e)return e;}
    steer=ai_steer(p,s.render_world,process->computer_steering_tuning);
    ai_accelerate(c,process,packet);
   }
  }else{
   steer=ai_steer(p,s.render_world,process->computer_steering_tuning);
   ai_accelerate(c,process,packet);
  }
 }
 ai_pack(&packet->first,UINT32_C(0x03f00000),20,steer);
 return ai_follow_transitions(c,&s,0);
}
/* 160D0: chase the selected Player, steering toward its actual velocity
 * projected 300 units from its actual position. */
static int stage_chase(struct ssx3_player_computer *c,struct ssx3_replay_input_record *packet)
{
 struct ssx3_player_reset_services s;struct ssx3_player_process *process;
 int e=ai_stage_inputs(c,&s,&process);if(e)return e;
 if(!s.render_world||c->value_ed0<0||c->value_ed0>=s.players->player_count)return ENODATA;
 struct ssx3_player *p=&c->player,*other=s.players->players[c->value_ed0];if(!other)return ENODATA;
 float delta=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(p->proximity[c->value_ed0].heading,p->track.other_heading));
 float angle=ssx3_action_wrap_angle(delta),absolute;uint32_t bits;memcpy(&bits,&angle,4);bits&=0x7fffffffu;memcpy(&absolute,&bits,4);
 uint32_t right_bits=0x3fc90fdbu;float right;memcpy(&right,&right_bits,4);
 float own_speed=ai_length(_mm_loadu_ps(p->velocity)),other_speed=ai_length(_mm_loadu_ps(other->velocity));
 float steer;
 if(ssx3_native_original_compare_f32(absolute,right)==SSX3_NUM_GREATER){
  steer=ai_steer(p,s.render_world,process->computer_steering_tuning);
  if(ssx3_native_original_compare_f32(p->proximity[c->value_ed0].distance,200.0f)==SSX3_NUM_GREATER&&
     ssx3_native_original_compare_f32(other_speed,own_speed)==SSX3_NUM_LESS)
   packet->second=(packet->second&~UINT32_C(0x3f))|UINT32_C(0x1f);
 }else{
  uint32_t low_bits=0x3e860a92u,high_bits=0x3f5f66f3u;float low,high;memcpy(&low,&low_bits,4);memcpy(&high,&high_bits,4);
  int high_order=ssx3_native_original_compare_f32(absolute,high);
  if(high_order==SSX3_NUM_LESS){
   int low_order=ssx3_native_original_compare_f32(absolute,low);
   if(low_order==SSX3_NUM_LESS)ai_brake_boost(c,packet);else ai_accelerate(c,process,packet);
  }else{
   int order=ssx3_native_original_compare_f32(other_speed,own_speed);
   if(order==SSX3_NUM_GREATER)ai_accelerate(c,process,packet);
   else if(order==SSX3_NUM_LESS)packet->second=(packet->second&~UINT32_C(0x3f))|UINT32_C(0x1f);
  }
  __m128 projected=_mm_add_ps(_mm_loadu_ps(other->motion.position),
   _mm_mul_ps(ai_normalize(_mm_loadu_ps(other->velocity),s.render_world),_mm_set1_ps(300.0f)));
  steer=ai_steer_to(p,s.render_world,process->computer_steering_tuning,projected);
 }
 ai_pack(&packet->first,UINT32_C(0x03f00000),20,steer);
 return ai_follow_transitions(c,&s,1);
}
static int mode_seven(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,struct ssx3_replay_input_record *packet)
{
 struct ssx3_player *p=&c->player;
 if(!s->render_world||!p->load_prefix.animation.animation||!p->load_prefix.animation.animation->lists)return ENODATA;
 struct ai_jump_region jump;
 int e=ai_jump_region(c,&jump);if(e)return e;
 c->flags_e88_e8e[4]=jump.found?jump.bit2:0;packet->first|=UINT32_C(0x1fe0000);
 if(jump.found&&jump.passed){packet->first|=UINT32_C(0x6000);
  return ai_jump_actions(c,s,process,jump.bit1,jump.bit0,jump.bit2,jump.bit3);}
 float tilt=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(
  ssx3_native_pc24_load_extended(p->transform[2]),ssx3_native_pc24_load_extended(p->transform[2])));
 if(ssx3_native_original_compare_f32(tilt,-1.0f)==SSX3_NUM_LESS)tilt=-1.0f;
 else if(ssx3_native_original_compare_f32(tilt,1.0f)==SSX3_NUM_GREATER)tilt=1.0f;
 uint32_t bits;memcpy(&bits,&tilt,4);bits&=0x7fffffffu;float absolute;memcpy(&absolute,&bits,4);
 if(ssx3_native_original_compare_f32(absolute,0.1f)==SSX3_NUM_GREATER)
  ai_pack(&packet->first,UINT32_C(0x7e000000),25,tilt);
 if(p->reset.value_390!=3&&p->reset.value_390!=4){
  uint32_t animation_category;
  if(!ssx3_animation_process_category(s->animations,p->load_prefix.animation.animation,2,&animation_category))return ENODATA;
  if(animation_category!=14){
   int order=ssx3_native_original_compare_f32(c->value_e9c,0.0f);
   float sign=order==SSX3_NUM_LESS?1.0f:-1.0f;
   ai_pack(&packet->second,UINT32_C(0x3f),0,sign);
  }
 }
 struct ssx3_player_track_region rows[12];
 float end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(p->track.other_distance),600.0f);
 size_t count=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,rows);
 for(size_t i=0;i<count;i++)if(rows[i].kind==17){
  float value=ssx3_native_pc24_store_extended((double)rows[i].value);
  uint32_t factor_bits=0x41de38e3u;float factor;memcpy(&factor,&factor_bits,4);
  c->value_e70=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(value,factor));
  int order=ssx3_native_original_compare_f32(p->track.other_distance,rows[i].begin);
  if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){
   double limit=ssx3_native_pc24_sub_extended(c->value_e70,0x1.15c71cp+7f);
   float speed=ai_length(_mm_loadu_ps(p->velocity));
   if(ssx3_native_pc24_compare_registers(limit,ssx3_native_pc24_load_extended(speed))==SSX3_NUM_GREATER)
    packet->first|=UINT32_C(0x10000);
  }
  break;
 }
 return 0;
}
/* 178D0: derive the two spin choices from the real contact subowner,
 * consuming gameplay RNG only for Source's two reached thresholds. */
static int mode_four(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,struct ssx3_replay_input_record *packet)
{
 struct ssx3_player *p=&c->player;if(!p->contact_physics||!s->random||!s->render_world)return ENODATA;
 const struct ssx3_player_contact_physics *contact=p->contact_physics;
 float distance=0.0f;
 if(contact->state==1||contact->state==3)
  distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(contact->depth,contact->depth_reference));
 c->flags_e88_e8e[0]=0;c->flags_e88_e8e[1]=0;c->flags_e88_e8e[2]=1;c->flags_e88_e8e[4]=0;c->action_e84=-1;
 int order=ssx3_native_original_compare_f32(1.0f,distance);
 if(order==SSX3_NUM_LESS){
  c->flags_e88_e8e[0]=1;c->value_e9c=1.0f;
  if(ssx3_game_random_next(s->random)&1u)c->value_e9c=-c->value_e9c;
 }else c->value_e9c=0.0f;
 order=ssx3_native_original_compare_f32(3.0f,distance);
 if(order==SSX3_NUM_LESS){
  c->flags_e88_e8e[0]=1;c->value_ea0=1.0f;
  if(ssx3_game_random_next(s->random)&1u)c->value_ea0=-c->value_ea0;
 }else c->value_ea0=0.0f;
 order=ssx3_native_original_compare_f32(distance,0.5f);
 if(order==SSX3_NUM_LESS&&
    ssx3_native_float_equal(c->value_ea0,0.0f)&&ssx3_native_float_equal(c->value_e9c,0.0f)){
  float steer=ssx3_native_original_negate_f32(ai_steer(p,s->render_world,process->computer_steering_tuning));
  ai_pack(&packet->first,UINT32_C(0x3f000000),24,steer);
 }
 packet->first=(packet->first&~UINT32_C(0x00ff0000))|UINT32_C(0x00ff0000);
 return 0;
}
/* 20E020 resolves each selection independently (including real RNG), then
 * reads one event-marker frame from the retained decoded animation bank.
 * Return its retained PC24 product; the Source caller divides before store. */
static int ai_animation_event(const struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 uint32_t selection,unsigned index,double *out)
{
 if(!s->animations||!s->catalog||!s->random||!s->animations->registry)return ENODATA;
 uint32_t resolved;enum ssx3_menu_animation_select_result r=ssx3_menu_animation_select(
  s->catalog,selection,p->load_prefix.character_mask,s->random,&resolved);
 if(r==SSX3_MENU_ANIMATION_DIVIDE_BY_ZERO)return EDOM;
 if(r!=SSX3_MENU_ANIMATION_SELECTED)return EINVAL;
 if(resolved==0x207u){*out=ssx3_native_pc24_load_extended(0.0f);return 0;}
 if(resolved>=SSX3_ANIMATION_NAME_COUNT)return ENODATA;
 struct ssx3_animation_registry *registry=s->animations->registry;
 int e=ssx3_animation_registry_enter(registry);if(e)return e;
 uint32_t selector=s->animations->selector[resolved];unsigned bank=selector&255u;size_t clip=selector>>8;
 if(bank>=255||!registry->bank[bank]||clip>=registry->bank[bank]->clip_count)e=ENODATA;
 else {
  const struct ssx3_animation_bank *b=registry->bank[bank];const struct ssx3_animation_clip *v=&b->clips[clip];
  if(index>=v->event_count)*out=ssx3_native_pc24_load_extended(-1.0f);
  else if((size_t)v->first_event+index>=b->event_count)e=ENODATA;
  else *out=ssx3_native_pc24_mul_pair_extended(ssx3_native_pc24_store_extended((double)b->events[v->first_event+index].time),0x1.111112p-5f);
 }
 int leave=ssx3_animation_registry_leave(registry);return e?e:leave;
}
/* 1F1C0, the genuine kind3 score stat and live Source tuning. */
static int ai_trick_rate(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,float *out)
{
 int present=0,e=ssx3_player_service_kind_access(p,3,&present);if(e)return e;if(!present)return ENODATA;
 double ratio;e=ssx3_player_service_score_gain(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
 double v=ssx3_native_pc24_sub_extended(process->computer_tuning[76],1.0f);
 v=ssx3_native_pc24_mul_registers(v,ratio);v=ssx3_native_pc24_add_memory_extended(v,1.0f);
 *out=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(v,process->computer_tuning[74]));return 0;
}
/* 18580 random trick candidate. This is a Source helper for the still
 * unconverted 19D00 selection graph and is not dispatched independently. */
static int ai_random_trick(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,float time,int32_t *out)
{
 if(!s->random||!s->characters||!s->service_data)return ENODATA;
 c->flags_e88_e8e[5]=c->flags_e88_e8e[6]=0;c->value_e94=time;
 unsigned group=ssx3_game_random_next(s->random)%15u;
 int present=0,e=ssx3_player_service_kind_access(&c->player,6,&present);if(e)return e;if(!present)return ENODATA;
 const struct ssx3_game_trick_group *row=ssx3_game_services_trick_group(group);if(!row)return ENODATA;
 float rate;e=ai_trick_rate(&c->player,s,process,&rate);if(e)return e;
 double event;float finish,start;
 e=ai_animation_event(&c->player,s,row->field[0],2,&event);if(e)return e;
 finish=ssx3_native_pc24_div_store(event,rate);
 e=ai_animation_event(&c->player,s,row->field[0],1,&event);if(e)return e;
 start=ssx3_native_pc24_div_store(event,rate);
 if(ssx3_native_original_compare_f32(time,finish)==SSX3_NUM_GREATER){*out=-1;return 0;}
 c->value_e98=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(finish,time));
 c->value_e90=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(time,start));
 ++c->samples_edc[group];*out=(int32_t)group;return 0;
}
static float ai_abs(float x){uint32_t b;memcpy(&b,&x,4);b&=0x7fffffffu;memcpy(&x,&b,4);return x;}
/* 3C110/3C210, each calls the actual kind3 rotation-stat accessor. */
static int ai_rotation_time(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,unsigned axis,float *remaining,float *whole)
{
 struct ssx3_player_rotation_pose *r=&p->physics.rotation_pose;
 unsigned lane=axis?0:1;float cap=axis?0x1.921fb6p+2f:0x1.921fb6p+1f;
 float delta=ai_abs(ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(r->angle_history[lane],r->angle_goal[lane])));
 if(ssx3_native_original_compare_f32(delta,cap)==SSX3_NUM_GREATER)
  delta=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(delta,cap));
 *remaining=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(delta),r->rate[axis]);
 *whole=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(cap),r->rate[axis]);
 if(ssx3_native_original_compare_f32(p->air_stream_intensity,0.0f)==SSX3_NUM_GREATER){
  float factor=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(1.0f),process->air_tuning_3fc);
  *whole=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(factor,*whole));
  *remaining=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(factor,*remaining));
 }
 int present=0,e=ssx3_player_service_kind_access(p,3,&present);if(e)return e;if(!present)return ENODATA;
 double ratio;e=ssx3_player_service_rotation(s->characters,s->service_data,(unsigned)p->selection_index,p->speed_stat_override_adc,&ratio);if(e)return e;
 double v=ssx3_native_pc24_sub_extended(process->trick_score_stat_multiplier,1.0f);
 v=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_registers(v,ratio),1.0f);
 float factor=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(v,1.0f));
 *whole=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(factor,*whole));
 *remaining=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(factor,*remaining));return 0;
}
/* 17790 compares each actual rotation duration with contact time. */
static int ai_update_rotation_values(struct ssx3_player *p,const uint8_t flags[7],float *x,float *y,
 const struct ssx3_player_reset_services *s,const struct ssx3_player_process *process,float distance)
{
 float first,first_whole,second,second_whole;
 int e=ai_rotation_time(p,s,process,0,&first,&first_whole);if(e)return e;
 e=ai_rotation_time(p,s,process,1,&second,&second_whole);if(e)return e;
 if(flags[4]&&ssx3_native_original_compare_f32(1.0f,distance)==SSX3_NUM_GREATER){
  *x=*y=0.0f;return 0;
 }
 if(!flags[0])return 0;
 float window=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(distance),0.1f);
 if(!ssx3_native_float_equal(*x,0.0f)){
  int clear=ssx3_native_original_compare_f32(window,first)==SSX3_NUM_LESS;
  if(!clear&&ssx3_native_original_compare_f32(window,first_whole)==SSX3_NUM_LESS){
   double left=ssx3_native_pc24_sub_extended(first,0x1.99999ap-2f);
   clear=ssx3_native_pc24_compare_registers(left,ssx3_native_pc24_load_extended(0.0f))==SSX3_NUM_LESS;
  }
  if(clear)*x=0.0f;
 }
 if(!ssx3_native_float_equal(*y,0.0f)){
  int clear=ssx3_native_original_compare_f32(window,second)==SSX3_NUM_LESS;
  if(!clear&&ssx3_native_original_compare_f32(window,second_whole)==SSX3_NUM_LESS){
   double left=ssx3_native_pc24_sub_extended(second,0x1.99999ap-2f);
   clear=ssx3_native_pc24_compare_registers(left,ssx3_native_pc24_load_extended(0.0f))==SSX3_NUM_LESS;
  }
  if(clear)*x=*y=0.0f;
 }
 return 0;
}
static int ai_update_rotation(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,float distance)
{return ai_update_rotation_values(&c->player,c->flags_e88_e8e,&c->value_e9c,&c->value_ea0,s,process,distance);}
/* 16820/168A0: Source's independent low/high probability cells. */
static int ai_chance(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,float low,float high,int *result)
{
 if(!s->random)return ENODATA;*result=0;
 if(ssx3_native_original_compare_f32(low,high)==SSX3_NUM_GREATER)return 0;
 double v=ssx3_native_pc24_sub_extended(high,low);v=ssx3_native_pc24_mul_extended(v,c->value_e7c);
 float cutoff=ssx3_native_pc24_add_store(v,low);
 float sample=ssx3_native_pc24_store_extended((double)(ssx3_game_random_next(s->random)%100u));
 *result=ssx3_native_original_compare_f32(cutoff,sample)==SSX3_NUM_GREATER;return 0;
}
/* 18680 / 18860: three distinct real animation event-marker queries per
 * candidate, selecting the least-used eligible source group. */
static int ai_ranked_trick(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,float time,int special,int32_t *out)
{
 struct ssx3_player *p=&c->player;*out=-1;
 if(special){
  c->flags_e88_e8e[6]=0;
  int order=ssx3_native_original_compare_f32(p->effect_intensity_35c,0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)return 0;
 }else c->flags_e88_e8e[5]=0;
 c->value_e94=time;
 int present=0,e=ssx3_player_service_kind_access(p,6,&present);if(e)return e;if(!present)return ENODATA;
 float rate;e=ai_trick_rate(p,s,process,&rate);if(e)return e;
 int32_t best=10000;
 for(unsigned group=special?0:1;group<15;group++){
  const struct ssx3_game_trick_group *row=ssx3_game_services_trick_group(group);if(!row)return ENODATA;
  uint32_t candidate=row->field[3],equipped=438;
  if(special){
   e=ssx3_player_service_trick_choice(s->characters,s->service_data,(unsigned)p->selection_index,group,p->effect_mode_360>=5,0,&candidate);if(e)return e;
   if(candidate==438)continue;
  }else{
   if(candidate==438)continue;
   if(p->effect_value_ad4&1u){
    e=ssx3_player_service_trick_choice(s->characters,s->service_data,(unsigned)p->selection_index,group,p->effect_mode_360>=5,0,&equipped);if(e)return e;
   }
   if(ssx3_native_original_compare_f32(p->effect_intensity_35c,0.0f)==SSX3_NUM_GREATER&&equipped!=438)continue;
  }
  double event;float base,start,finish;
  e=ai_animation_event(p,s,row->field[0],1,&event);if(e)return e;base=ssx3_native_pc24_div_store(event,rate);
  e=ai_animation_event(p,s,candidate,1,&event);if(e)return e;start=ssx3_native_pc24_div_store(event,rate);
  e=ai_animation_event(p,s,candidate,2,&event);if(e)return e;finish=ssx3_native_pc24_div_store(event,rate);
  float combined=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(finish),base);
  int32_t use;uint32_t *samples=special?c->samples_f18:c->samples_f54;memcpy(&use,&samples[group],4);
  if(ssx3_native_original_compare_f32(combined,time)!=SSX3_NUM_LESS||use>=best)continue;
  if(special)c->flags_e88_e8e[5]=1;else c->flags_e88_e8e[6]=1;
  c->value_e98=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(time,combined));
  c->value_e90=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(finish,start));
  best=use;*out=(int32_t)group;
 }
 if(*out>=0){uint32_t *samples=special?c->samples_f18:c->samples_f54;++samples[*out];}
 return 0;
}
static int ai_pick_trick(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,float time,int32_t *out)
{
 *out=-1;if(c->flags_e88_e8e[4]&&ssx3_native_original_compare_f32(1.0f,time)==SSX3_NUM_GREATER)return 0;
 int order=ssx3_native_original_compare_f32(0.75f,time);
 if(order!=SSX3_NUM_LESS)return 0;
 if(!ssx3_native_float_equal(time,100.0f)){
  int selected=0,e;
  if(c->player.effect_value_ad4&1u){
   float low=process->computer_special_probability_315c44,high=process->computer_steering_tuning[7];
   if(ssx3_native_original_compare_f32(low,high)!=SSX3_NUM_GREATER){
    int present=0;e=ssx3_player_service_kind_access(&c->player,0,&present);if(e)return e;if(!present)return ENODATA;
    if(!s->mode)return ENODATA;
    if(s->mode->course!=14){
     e=ai_chance(c,s,low,high,&selected);if(e)return e;
     if(selected){e=ai_ranked_trick(c,s,process,time,1,out);if(e||*out!=-1)return e;}
    }
   }
  }
  e=ai_chance(c,s,process->computer_steering_tuning[8],process->computer_steering_tuning[9],&selected);if(e)return e;
  if(selected){e=ai_ranked_trick(c,s,process,time,0,out);if(e||*out!=-1)return e;}
 }
 int selected=0,e=ai_chance(c,s,process->computer_steering_tuning[10],process->computer_steering_tuning[11],&selected);if(e)return e;
 if(selected)return ai_random_trick(c,s,process,time,out);return 0;
}
/* 1A040: the real contact countdown, action selection and packet output. */
static int mode_five(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,struct ssx3_replay_input_record *packet)
{
 struct ssx3_player *p=&c->player;
 if(!p->contact_physics||!s->random)return ENODATA;
 const struct ssx3_player_contact_physics *contact=p->contact_physics;
 float distance=100.0f;
 if(contact->state==1||contact->state==3){
  distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(contact->depth,contact->depth_reference));
  if(ssx3_native_original_compare_f32(distance,15.0f)==SSX3_NUM_GREATER){
   uint32_t n;memcpy(&n,&p->computer_wait_4e4,4);++n;memcpy(&p->computer_wait_4e4,&n,4);
  }else p->computer_wait_4e4=0;
 }else p->computer_wait_4e4=0;
 if(p->computer_wait_4e4>30){p->computer_wait_4e4=0;packet->first|=UINT32_C(0x1000);return 0;}
 if(!c->flags_e88_e8e[1]){
  int e=ai_update_rotation(c,s,process,distance);if(e)return e;
  int order=ssx3_native_original_compare_f32(c->value_e98,0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)c->value_e98=15.0f;
  if(c->flags_e88_e8e[2]){c->flags_e88_e8e[2]=0;c->value_e98=distance;}
  else {
   uint32_t category=0;
   if(c->action_e84==-1&&ssx3_native_original_compare_f32(distance,0.5f)==SSX3_NUM_GREATER&&
      ssx3_native_original_compare_f32(distance,c->value_e98)==SSX3_NUM_LESS){
    if(!s->animations||!p->load_prefix.animation.animation)return ENODATA;
    if(!ssx3_animation_process_category(s->animations,p->load_prefix.animation.animation,2,&category))return ENODATA;
    if(category!=20){int32_t action;e=ai_pick_trick(c,s,process,distance,&action);if(e)return e;c->action_e84=action;goto publish;}
   }
   if(c->flags_e88_e8e[4]&&ssx3_native_original_compare_f32(1.0f,distance)==SSX3_NUM_GREATER){
    c->action_e84=-1;c->flags_e88_e8e[6]=0;
   }else {
    double barrier=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(c->value_e90),0.3f);
    int bound=ssx3_native_pc24_compare_registers(barrier,ssx3_native_pc24_load_extended(distance));
    int clear=(bound!=SSX3_NUM_LESS&&bound!=SSX3_NUM_UNORDERED);
    if(!clear){
     double remain=ssx3_native_pc24_sub_extended(c->value_e94,distance);
     int rem=ssx3_native_pc24_compare_registers(remain,ssx3_native_pc24_load_extended(process->computer_steering_tuning[12]));
     clear=rem==SSX3_NUM_GREATER&&!c->flags_e88_e8e[5];
    }
    if(clear){c->action_e84=-1;c->flags_e88_e8e[6]=c->flags_e88_e8e[5]=0;}
   }
  }
 }else if(ssx3_native_float_equal(c->value_ea0,0.0f)&&c->action_e84==-1){
  c->action_e84=(int32_t)(ssx3_game_random_next(s->random)%15u);
  if(ssx3_game_random_next(s->random)&1u)c->flags_e88_e8e[6]=1;
 }
 publish:
 ai_pack(&packet->first,UINT32_C(0x3f000000),24,c->value_e9c);
 ai_pack(&packet->second,UINT32_C(0x3f),0,c->value_ea0);
 packet->first=(packet->first&~UINT32_C(0x00ff0000))|(((uint32_t)c->action_e84&0xffu)<<16);
 if(c->flags_e88_e8e[5]||c->flags_e88_e8e[6])packet->first|=UINT32_C(0x4000);
 else packet->first&=~UINT32_C(0x4000);
 if(c->flags_e88_e8e[4]==1)packet->second=(packet->second&UINT32_C(0xfffe1fff))|UINT32_C(0x21000);
 return 0;
}
/* 18A20, called by 19CE0 in Physics submode8. Its two counters are
 * Computer-owned and survive until Source resets them or Player retires. */
static int mode_eight(struct ssx3_player_computer *c,const float *t,struct ssx3_replay_input_record *packet,int decide)
{
 struct ssx3_player *p=&c->player;
 if(p->physics.mode==1&&!p->contact_physics)return ENODATA;
 float heading=ssx3_action_atan2(p->transform[5],p->transform[4]);
 float delta=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(p->track.other_heading,heading));
 float wrapped=ssx3_action_wrap_angle(delta);uint32_t bits;memcpy(&bits,&wrapped,4);bits&=0x7fffffffu;
 float absolute;memcpy(&absolute,&bits,4);
 uint32_t threshold_bits=0x3f860a92u;float threshold;memcpy(&threshold,&threshold_bits,4);
 int count_heading=c->value_ed0<0&&ssx3_native_original_compare_f32(absolute,threshold)==SSX3_NUM_GREATER;
 if(count_heading){if(decide){uint32_t n;memcpy(&n,&c->value_ed8,4);++n;memcpy(&c->value_ed8,&n,4);}}
 else c->value_ed8=0;
 int result=0;
 if(p->physics.mode==2){
  if(decide){uint32_t n;memcpy(&n,&c->value_ed4,4);++n;memcpy(&c->value_ed4,&n,4);}
 }else if(p->physics.mode==4&&c->value_ed8>0)result=1;
 else if(p->physics.mode==1){
  c->value_ed4=0;
  if(ssx3_native_original_compare_f32(p->contact_physics->depth_reference,30.0f)==SSX3_NUM_GREATER)result=1;
 }else {
  int order=ssx3_native_original_compare_f32(p->track.other_separation,1000.0f);
  if(order!=SSX3_NUM_LESS){
   if(decide){uint32_t n;memcpy(&n,&c->value_ed4,4);++n;memcpy(&c->value_ed4,&n,4);}
   result=c->value_ed8>60;
  }else c->value_ed4=0;
 }
 if(!result){
  uint32_t n=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(t[64],60.0f));
  int32_t limit;memcpy(&limit,&n,4);result=c->value_ed4>limit;
 }
 packet->first=(packet->first&~UINT32_C(0x1000))|((uint32_t)!!result<<12);
 return 0;
}
/* 198F0 ordering: bailout, clear E8C, shove or timed action, then
 * invoke the Computer's bound FA8 stage on the same packet. */
static int mode_zero(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 struct ssx3_native_game_process_context *process,const float *t,struct ssx3_replay_input_record *packet)
{
 int e=mode_eight(c,t,packet,1);if(e)return e;
 c->flags_e88_e8e[4]=0;
 int found;uint8_t side;e=ai_shove(c,s,process,&found,&side);if(e)return e;
 if(found)packet->first|=side?UINT32_C(0x80000):UINT32_C(0x40000);
 else{
  int active;e=ai_timed_action(c,s,t,&active);if(e)return e;
  if(active)packet->first|=UINT32_C(0xc0000);
 }
 if(!c->input_stage_fa8)return ENODATA;
 return c->input_stage_fa8(c,packet);
}
static int computer_read_legacy(struct ssx3_player *p,struct ssx3_replay_input_record *packet)
{
 if(!p||!packet||!p->manager_owner||p->load_state!=7||!p->physics.constructed)return EINVAL;
 struct ssx3_player_computer *c=(struct ssx3_player_computer *)p;
 struct ssx3_player_manager *m=p->manager_owner;
 if(!m->gameplay||!m->gameplay->process||!m->gameplay->process->player.computer_tuning_prepared)return ENODATA;
 /* Source 21740 leaves out-of-range submodes undispatched. */
 int32_t mode=p->physics.submode;
 struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)return e;
 const float *t=m->gameplay->process->player.computer_tuning;float target;
 *packet=(struct ssx3_replay_input_record){0};
 e=update_target(p,&s,t,&target);if(e)return e;
 float limit=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(t[81]),60.0f);
 p->reset.value_36c=approach(p->reset.value_36c,target,limit);
 if(mode==0){e=mode_zero(c,&s,m->gameplay->process,t,packet);if(e)return e;}
 if(mode==6){e=start_packet(c,&s,t,packet,1);if(e)return e;}
 if(mode==1){e=mode_one(c,&s,&m->gameplay->process->player,packet);if(e)return e;}
 if(mode==2){e=mode_two(c,&s,&m->gameplay->process->player,packet);if(e)return e;}
 if(mode==4){e=mode_four(c,&s,&m->gameplay->process->player,packet);if(e)return e;}
 if(mode==5){e=mode_five(c,&s,&m->gameplay->process->player,packet);if(e)return e;}
 if(mode==7){e=mode_seven(c,&s,&m->gameplay->process->player,packet);if(e)return e;}
 if(mode==8){e=mode_eight(c,t,packet,1);if(e)return e;}
 if(mode!=5)c->value_e98=0.0f;return 0;
}
struct intent_field {uint8_t word,shift,width,kind,index;};
enum {INTENT_BUTTON,INTENT_AXIS,INTENT_SELECTION,INTENT_DIRECTION};
#define IB(s,i) {0,s,1,INTENT_BUTTON,i}
#define IA(w,s,i) {w,s,6,INTENT_AXIS,i}
#define IS(s) {0,s,8,INTENT_SELECTION,0}
#define ID(w,s) {w,s,2,INTENT_DIRECTION,0}
static const struct intent_field intent0[]={IB(12,0),IB(13,1),IB(14,2),IB(15,3),IB(16,4),IB(17,5),IB(18,6),IB(19,7),IA(0,20,0),IA(0,26,1),IA(1,0,2),IA(1,6,3)};
static const struct intent_field intent1[]={IB(12,0),IB(13,1),IB(14,2),IB(15,3),IB(16,4),IB(17,5),IA(0,18,0),IA(0,24,1),IA(1,0,2),IA(1,6,3)};
static const struct intent_field intent2[]={IB(12,0),IB(13,1),IB(14,2),IA(0,15,0),IA(0,21,1),IA(1,0,2),IA(1,6,3)};
static const struct intent_field intent3[]={IB(12,0),IB(13,1),IB(14,2),IA(0,15,0),IA(0,21,1)};
static const struct intent_field intent4[]={IB(12,0),IB(13,1),IB(14,2),IB(15,3),IS(16),IA(0,24,0),IA(1,0,1)};
static const struct intent_field intent5[]={IB(12,0),IB(13,1),IB(14,2),IB(15,3),IS(16),IA(0,24,0),IA(1,0,1),IA(1,6,2),IA(1,12,3),ID(1,18)};
static const struct intent_field intent6[]={IA(0,12,0)};
static const struct intent_field intent7[]={IB(12,0),IB(13,1),IB(14,2),IB(15,3),IB(16,4),IS(17),IA(0,25,0),IA(1,0,1),IA(1,6,2)};
static const struct intent_field intent8[]={IB(12,0),IB(13,1)};
static const struct intent_field intent10[]={IA(0,12,0)};
static const struct intent_field intent11[]={IB(12,0),IB(13,1),IA(0,14,0)};
static const struct intent_field intent12[]={IB(12,0),IB(13,1),IB(14,2),IS(15),IA(0,23,0)};
#undef IB
#undef IA
#undef IS
#undef ID
struct intent_row {const struct intent_field *fields;unsigned count;};
#define IR(n) {intent##n,sizeof intent##n/sizeof *intent##n}
static const struct intent_row intent_rows[]={IR(0),IR(1),IR(2),IR(3),IR(4),IR(5),IR(6),IR(7),IR(8),{0},IR(10),IR(11),IR(12),{0}};
#undef IR
int ssx3_player_computer_intent_decode(int32_t mode,const struct ssx3_replay_input_record *packet,struct ssx3_player_computer_intent *intent)
{
 if(!packet||!intent)return EINVAL;
 if((uint32_t)mode>=sizeof intent_rows/sizeof *intent_rows)return ENOTSUP;
 struct ssx3_player_computer_intent value_out={0};
 const struct intent_row *row=&intent_rows[mode];uint32_t known[2]={0,0},words[2]={packet->first,packet->second};
 for(unsigned i=0;i<row->count;i++){const struct intent_field *f=&row->fields[i];uint32_t mask=(1u<<f->width)-1u;
  uint32_t value=(words[f->word]>>f->shift)&mask;known[f->word]|=mask<<f->shift;
  if(f->kind==INTENT_BUTTON)value_out.buttons[f->index]=(uint8_t)value;
  else if(f->kind==INTENT_AXIS)value_out.axes[f->index]=(int8_t)((value&32u)?(int)value-64:(int)value);
  else if(f->kind==INTENT_SELECTION)value_out.selection=(int16_t)((value&128u)?(int)value-256:(int)value);
  else value_out.direction=(int8_t)((value&2u)?(int)value-4:(int)value);
 }
 if((words[0]&~known[0])||(words[1]&~known[1]))return ENOTSUP;*intent=value_out;return 0;
}
int ssx3_player_computer_intent_encode(int32_t mode,const struct ssx3_player_computer_intent *intent,struct ssx3_replay_input_record *packet)
{
 if(!intent||!packet)return EINVAL;if((uint32_t)mode>=sizeof intent_rows/sizeof *intent_rows)return ENOTSUP;
 const struct intent_row *row=&intent_rows[mode];unsigned buttons=0,axes=0,selection=0,direction=0;
 for(unsigned i=0;i<row->count;i++){const struct intent_field *f=&row->fields[i];
  if(f->kind==INTENT_BUTTON)buttons|=1u<<f->index;
  else if(f->kind==INTENT_AXIS)axes|=1u<<f->index;
  else if(f->kind==INTENT_SELECTION)selection=1;else direction=1;
 }
 for(unsigned i=0;i<8;i++)if(intent->buttons[i]>1||(!(buttons&(1u<<i))&&intent->buttons[i]))return EINVAL;
 for(unsigned i=0;i<4;i++)if(intent->axes[i]<-32||intent->axes[i]>31||(!(axes&(1u<<i))&&intent->axes[i]))return EINVAL;
 if(intent->selection<-128||intent->selection>127||(!selection&&intent->selection))return EINVAL;
 if(intent->direction<-2||intent->direction>1||(!direction&&intent->direction))return EINVAL;
 struct ssx3_replay_input_record result={0};
 for(unsigned i=0;i<row->count;i++){const struct intent_field *f=&row->fields[i];uint32_t value;
  if(f->kind==INTENT_BUTTON)value=intent->buttons[f->index];
  else if(f->kind==INTENT_AXIS)value=(uint32_t)(int32_t)intent->axes[f->index];
  else if(f->kind==INTENT_SELECTION)value=(uint32_t)(int32_t)intent->selection;
  else value=(uint32_t)(int32_t)intent->direction;
  uint32_t *word=f->word?&result.second:&result.first;*word|=(value&((1u<<f->width)-1u))<<f->shift;
 }
 *packet=result;return 0;
}
void ssx3_player_computer_receipts_clear(struct ssx3_player_manager *m)
{if(m)memset(m->computer_receipts,0,sizeof m->computer_receipts);}
void ssx3_player_computer_jump_consumed(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->physics_step||!s->players||s->physics_step->time.rate!=90)return;
 struct ssx3_player_manager *m=s->players;
 if(!m->frame.active||!m->frame.domain||!m->frame.domain_owner||m->frame.tick!=m->tick||
    s->physics_step!=&m->state3_pose_frame||!m->state3_pose_frame.executing)return;
 unsigned i=0;while(i<m->frame.count&&m->frame.roster[i]!=p)++i;if(i>=m->frame.count||i>=6)return;
 struct ssx3_player_computer_receipt *r=&m->computer_receipts[i];
 if(r->active&&r->complete&&!r->error&&r->submode==0&&r->player==p&&r->owner==m->frame.domain_owner&&
    r->generation==m->physics_generation&&r->epoch==m->physics_epoch&&r->tick==m->tick)r->mode0_jump_consumed=1;
}
void ssx3_player_computer_shove_consumed(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->physics_step||!s->players||s->physics_step->time.rate!=90)return;
 struct ssx3_player_manager *m=s->players;
 if(!m->frame.active||!m->frame.domain||!m->frame.domain_owner||m->frame.tick!=m->tick||
    s->physics_step!=&m->state3_pose_frame||!m->state3_pose_frame.executing)return;
 unsigned i=0;while(i<m->frame.count&&m->frame.roster[i]!=p)++i;if(i>=m->frame.count||i>=6)return;
 struct ssx3_player_computer_receipt *r=&m->computer_receipts[i];
 if(r->active&&r->complete&&!r->error&&r->submode==0&&r->player==p&&r->owner==m->frame.domain_owner&&
    r->generation==m->physics_generation&&r->epoch==m->physics_epoch&&r->tick==m->tick){if(r->intent.buttons[6]!=r->intent.buttons[7])r->mode0_shove_consumed=1;}
}
static int ai_turn_region_identity(const struct ssx3_player *p,struct ssx3_player_track_region *out)
{
 if(!p||!p->track.other_path||!out)return 0;
 struct ssx3_player_track_region rows[12];
 float end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(p->track.other_distance),50.0f);
 size_t n=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,rows);
 for(size_t i=0;i<n;i++)if(rows[i].kind==19){*out=rows[i];return 1;}
 return 0;
}
static int mode_zero_held(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 struct ssx3_player_process *process,const struct ssx3_player_computer_receipt *receipt,
 struct ssx3_replay_input_record *packet)
{
 struct ssx3_player *p=&c->player;if(!s->render_world||!s->players||!p->track.other_path||!c->input_stage_fa8)return ENODATA;
 if(c->value_f96>3||c->input_stage_fa8!=process->computer_stages[c->value_f96])return EBUSY;
 if(receipt){int e=ssx3_player_computer_intent_encode(0,&receipt->intent,packet);if(e)return e;
  if(receipt->mode0_jump_consumed)packet->first&=~UINT32_C(0xc000);
  if(receipt->mode0_shove_consumed)packet->first&=~UINT32_C(0xc0000);
 }else if(ssx3_native_original_compare_f32(c->value_f90,0.0f)==SSX3_NUM_GREATER&&c->value_f94)packet->first|=UINT32_C(0xc0000);
 packet->first&=~UINT32_C(0xfff32000);packet->second&=~UINT32_C(0xfff);
 int e=mode_eight(c,process->computer_tuning,packet,0);if(e)return e;
 float steer=0.0f;uint32_t stage=c->value_f96;
 if(stage==0||stage==1){
  steer=ai_steer(p,s->render_world,process->computer_steering_tuning);
  if(stage==1){int found=0;uint8_t passed=0;float target=0.0f;
   e=ai_speed_region(p,&found,&target,&passed);if(e)return e;
   if(found){float speed=ai_length(_mm_loadu_ps(p->velocity));
    double upper=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(target),0x1.15c71cp+7f);
    if(ssx3_native_pc24_compare_registers(upper,ssx3_native_pc24_load_extended(speed))==SSX3_NUM_LESS){if(passed)packet->second=(packet->second&~UINT32_C(0x3f))|UINT32_C(0x1f);}
    else {double lower=ssx3_native_pc24_sub_extended(target,0x1.15c71cp+7f);
     if(ssx3_native_pc24_compare_registers(lower,ssx3_native_pc24_load_extended(speed))==SSX3_NUM_GREATER){if(passed)ai_brake_boost(c,packet);else ai_accelerate(c,process,packet);}}
    c->value_e70=target;
   }else {uint8_t direction=0;e=ai_turn_region(p,&found,&direction);if(e)return e;
    if(found){struct ssx3_player_track_region region;
     if(receipt&&receipt->mode0_turn_valid&&receipt->mode0_turn_path==p->track.other_path&&ai_turn_region_identity(p,&region)&&
        region.value==receipt->mode0_turn_value&&!memcmp(&region.begin,&receipt->mode0_turn_begin,sizeof(float))&&
        !memcmp(&region.end,&receipt->mode0_turn_end,sizeof(float)))
      packet->second|=((uint32_t)(int32_t)receipt->intent.axes[3]&63u)<<6;
    }
    else {int intensity=ssx3_native_original_compare_f32(p->effect_scalar_364,0.9f);
     if((intensity==SSX3_NUM_EQUAL||intensity==SSX3_NUM_GREATER)&&ssx3_native_original_compare_f32(p->effect_intensity_35c,0.0f)==SSX3_NUM_GREATER&&
        ssx3_native_original_compare_f32(c->value_e78,process->computer_brake_threshold_2ef768)==SSX3_NUM_GREATER)packet->first|=UINT32_C(0x20000);
     ai_accelerate(c,process,packet);}}
  }else {float speed=ai_length(_mm_loadu_ps(p->velocity));
   double low=ssx3_native_pc24_sub_extended(c->value_e70,0x1.15c71cp+7f);
   if(ssx3_native_pc24_compare_registers(low,ssx3_native_pc24_load_extended(speed))==SSX3_NUM_GREATER)ai_brake_boost(c,packet);
   else {double high=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(c->value_e70),0x1.15c71cp+7f);
    if(ssx3_native_pc24_compare_registers(high,ssx3_native_pc24_load_extended(speed))==SSX3_NUM_LESS)packet->second=(packet->second&~UINT32_C(0x3f))|UINT32_C(0x1f);}}
 }else {
  if(c->value_ed0<0||c->value_ed0>=s->players->player_count)return ENODATA;
  struct ssx3_player *other=s->players->players[c->value_ed0];if(!other)return ENODATA;
  float delta=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(p->proximity[c->value_ed0].heading,p->track.other_heading));
  float angle=ssx3_action_wrap_angle(delta),absolute;uint32_t bits;memcpy(&bits,&angle,4);bits&=0x7fffffffu;memcpy(&absolute,&bits,4);
  uint32_t right_bits=0x3fc90fdbu;float right;memcpy(&right,&right_bits,4);
  float own_speed=ai_length(_mm_loadu_ps(p->velocity)),other_speed=ai_length(_mm_loadu_ps(other->velocity));
  if(stage==2){
   if(ssx3_native_original_compare_f32(absolute,right)==SSX3_NUM_GREATER){steer=ai_steer(p,s->render_world,process->computer_steering_tuning);
    if(ssx3_native_original_compare_f32(own_speed,other_speed)==SSX3_NUM_LESS)ai_brake_boost(c,packet);else ai_accelerate(c,process,packet);
   }else {float cone=ssx3_action_atan2(150.0f,p->proximity[c->value_ed0].distance);
    int co=ssx3_native_original_compare_f32(cone,absolute),so=ssx3_native_original_compare_f32(other_speed,own_speed);
    if((co==SSX3_NUM_GREATER||co==SSX3_NUM_EQUAL||co==SSX3_NUM_UNORDERED)&&(so==SSX3_NUM_LESS||so==SSX3_NUM_UNORDERED)){
     if(!other->player_class||!other->player_class->track_class)return ENODATA;
     if(other->player_class->track_class(other)){steer=ai_steer(p,s->render_world,process->computer_steering_tuning);ai_accelerate(c,process,packet);}
    }else {steer=ai_steer(p,s->render_world,process->computer_steering_tuning);ai_accelerate(c,process,packet);}}
  }else if(ssx3_native_original_compare_f32(absolute,right)==SSX3_NUM_GREATER){steer=ai_steer(p,s->render_world,process->computer_steering_tuning);
   if(ssx3_native_original_compare_f32(p->proximity[c->value_ed0].distance,200.0f)==SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(other_speed,own_speed)==SSX3_NUM_LESS)
    packet->second=(packet->second&~UINT32_C(0x3f))|UINT32_C(0x1f);
  }else {uint32_t low_bits=0x3e860a92u,high_bits=0x3f5f66f3u;float low,high;memcpy(&low,&low_bits,4);memcpy(&high,&high_bits,4);
   int ho=ssx3_native_original_compare_f32(absolute,high);
   if(ho==SSX3_NUM_LESS){int lo=ssx3_native_original_compare_f32(absolute,low);if(lo==SSX3_NUM_LESS)ai_brake_boost(c,packet);else ai_accelerate(c,process,packet);}
   else {int order=ssx3_native_original_compare_f32(other_speed,own_speed);if(order==SSX3_NUM_GREATER)ai_accelerate(c,process,packet);else if(order==SSX3_NUM_LESS)packet->second=(packet->second&~UINT32_C(0x3f))|UINT32_C(0x1f);}
   __m128 projected=_mm_add_ps(_mm_loadu_ps(other->motion.position),_mm_mul_ps(ai_normalize(_mm_loadu_ps(other->velocity),s->render_world),_mm_set1_ps(300.0f)));
   steer=ai_steer_to(p,s->render_world,process->computer_steering_tuning,projected);
  }
 }
 ai_pack(&packet->first,UINT32_C(0x03f00000),20,steer);c->flags_e88_e8e[4]=0;return 0;
}
static int mode_four_held(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,struct ssx3_replay_input_record *packet,const struct ssx3_player_computer_receipt *receipt)
{
 struct ssx3_player *p=&c->player;if(!p->contact_physics||!s->random||!s->render_world)return ENODATA;
 const struct ssx3_player_contact_physics *contact=p->contact_physics;float distance=0.0f;
 if(contact->state==1||contact->state==3)distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(contact->depth,contact->depth_reference));
 unsigned first=ssx3_native_original_compare_f32(1.0f,distance)==SSX3_NUM_LESS;
 unsigned second=ssx3_native_original_compare_f32(3.0f,distance)==SSX3_NUM_LESS;
 int ready=(!first||(receipt&&(receipt->mode4_decisions&1u)))&&(!second||(receipt&&(receipt->mode4_decisions&2u)));
 if(ready){c->flags_e88_e8e[0]=(uint8_t)!!first;c->flags_e88_e8e[1]=0;c->flags_e88_e8e[2]=1;c->flags_e88_e8e[4]=0;c->action_e84=-1;
  c->value_e9c=first?receipt->mode4_axis[0]:0.0f;c->value_ea0=second?receipt->mode4_axis[1]:0.0f;}
 if(ssx3_native_original_compare_f32(distance,0.5f)==SSX3_NUM_LESS){
  float steer=ssx3_native_original_negate_f32(ai_steer(p,s->render_world,process->computer_steering_tuning));
  ai_pack(&packet->first,UINT32_C(0x3f000000),24,steer);
 }
 packet->first=(packet->first&~UINT32_C(0x00ff0000))|UINT32_C(0x00ff0000);return 0;
}
static int mode_five_held(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 const struct ssx3_player_process *process,struct ssx3_replay_input_record *packet)
{
 struct ssx3_player *p=&c->player;if(!p->contact_physics||!s->random)return ENODATA;
 const struct ssx3_player_contact_physics *contact=p->contact_physics;float distance=100.0f;
 int32_t wait=p->computer_wait_4e4;uint8_t flags[7];memcpy(flags,c->flags_e88_e8e,sizeof flags);
 float x=c->value_e9c,y=c->value_ea0,remaining=c->value_e98;int32_t action=c->action_e84;
 if(contact->state==1||contact->state==3){distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(contact->depth,contact->depth_reference));
  if(ssx3_native_original_compare_f32(distance,15.0f)!=SSX3_NUM_GREATER)wait=0;
 }else wait=0;
 if(wait>30){p->computer_wait_4e4=0;packet->first|=UINT32_C(0x1000);return 0;}
 if(!flags[1]){
  int e=ai_update_rotation_values(p,flags,&x,&y,s,process,distance);if(e)return e;
  int order=ssx3_native_original_compare_f32(remaining,0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)remaining=15.0f;
  if(flags[2]){flags[2]=0;remaining=distance;}
  else {
   if(action==-1&&ssx3_native_original_compare_f32(distance,0.5f)==SSX3_NUM_GREATER&&
      ssx3_native_original_compare_f32(distance,remaining)==SSX3_NUM_LESS){uint32_t category=0;
    if(!s->animations||!p->load_prefix.animation.animation)return ENODATA;
    if(!ssx3_animation_process_category(s->animations,p->load_prefix.animation.animation,2,&category))return ENODATA;
    if(category!=20)goto held_publish;
   }
   if(flags[4]&&ssx3_native_original_compare_f32(1.0f,distance)==SSX3_NUM_GREATER){action=-1;flags[6]=0;}
   else {double barrier=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(c->value_e90),0.3f);
    int bound=ssx3_native_pc24_compare_registers(barrier,ssx3_native_pc24_load_extended(distance));
    int clear=bound!=SSX3_NUM_LESS&&bound!=SSX3_NUM_UNORDERED;
    if(!clear){double left=ssx3_native_pc24_sub_extended(c->value_e94,distance);
     int order2=ssx3_native_pc24_compare_registers(left,ssx3_native_pc24_load_extended(process->computer_steering_tuning[12]));
     clear=order2==SSX3_NUM_GREATER&&!flags[5];}
    if(clear){action=-1;flags[6]=flags[5]=0;}}
  }
 }
held_publish:
 p->computer_wait_4e4=wait;c->value_e9c=x;c->value_ea0=y;c->value_e98=remaining;c->action_e84=action;
 memcpy(c->flags_e88_e8e,flags,sizeof flags);
 ai_pack(&packet->first,UINT32_C(0x3f000000),24,x);ai_pack(&packet->second,UINT32_C(0x3f),0,y);
 packet->first=(packet->first&~UINT32_C(0x00ff0000))|(((uint32_t)action&0xffu)<<16);
 if(flags[5]||flags[6])packet->first|=UINT32_C(0x4000);
 if(flags[4]==1)packet->second=(packet->second&UINT32_C(0xfffe1fff))|UINT32_C(0x21000);
 return 0;
}
static int mode_seven_held(struct ssx3_player_computer *c,const struct ssx3_player_reset_services *s,
 struct ssx3_replay_input_record *packet,const struct ssx3_player_computer_receipt *receipt)
{
 struct ssx3_player *p=&c->player;
 if(!s->render_world||!p->track.other_path||!p->load_prefix.animation.animation||!p->load_prefix.animation.animation->lists)return ENODATA;
 struct ssx3_player_track_region rows[12];
 float end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(p->track.other_distance),300.0f);
 size_t count=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,rows);
 int jump_found=0;uint8_t jump_special=0;float jump_speed=0.0f,jump_begin[4],jump_end[4];
 for(size_t i=0;i<count;i++)if(rows[i].kind==16){
  int order=ssx3_native_original_compare_f32(rows[i].begin,p->track.other_distance);
  int passed=order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL;
  int retained=receipt&&receipt->mode7_decision&&rows[i].value==receipt->mode7_value&&
   !memcmp(&rows[i].begin,&receipt->mode7_begin,sizeof(float))&&!memcmp(&rows[i].end,&receipt->mode7_end,sizeof(float));
  int e=ssx3_player_track_point(p->track.other_path,rows[i].begin,jump_begin,NULL);if(e)return e;
  e=ssx3_player_track_point(p->track.other_path,rows[i].end,jump_end,NULL);if(e)return e;
  int32_t shifted=rows[i].value>>4;uint32_t bits=0x41de38e3u;float factor;memcpy(&factor,&bits,4);
  jump_speed=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(ssx3_native_pc24_store_extended((double)shifted),factor));
  jump_found=1;jump_special=(uint8_t)(((uint32_t)rows[i].value>>2)&1u);
  if(passed){c->value_e70=jump_speed;memcpy(c->vector_eb0,jump_begin,sizeof jump_begin);memcpy(c->vector_ec0,jump_end,sizeof jump_end);
   c->flags_e88_e8e[4]=jump_special;packet->first|=UINT32_C(0x1fe0000);
   if(retained){memcpy(c->flags_e88_e8e,receipt->mode7_flags,sizeof receipt->mode7_flags);c->action_e84=-1;
    if(receipt->mode7_flags[0]){c->value_e9c=receipt->mode7_axis[0];c->value_ea0=receipt->mode7_axis[1];}
    packet->first|=UINT32_C(0x6000);}
   return 0;
  }
  break;
 }
 packet->first|=UINT32_C(0x1fe0000);
 float tilt=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(
  ssx3_native_pc24_load_extended(p->transform[2]),ssx3_native_pc24_load_extended(p->transform[2])));
 if(ssx3_native_original_compare_f32(tilt,-1.0f)==SSX3_NUM_LESS)tilt=-1.0f;
 else if(ssx3_native_original_compare_f32(tilt,1.0f)==SSX3_NUM_GREATER)tilt=1.0f;
 uint32_t bits;memcpy(&bits,&tilt,4);bits&=0x7fffffffu;float absolute;memcpy(&absolute,&bits,4);
 if(ssx3_native_original_compare_f32(absolute,0.1f)==SSX3_NUM_GREATER)ai_pack(&packet->first,UINT32_C(0x7e000000),25,tilt);
 if(p->reset.value_390!=3&&p->reset.value_390!=4){uint32_t category;
  if(!ssx3_animation_process_category(s->animations,p->load_prefix.animation.animation,2,&category))return ENODATA;
  if(category!=14){int order=ssx3_native_original_compare_f32(c->value_e9c,0.0f);
   ai_pack(&packet->second,UINT32_C(0x3f),0,order==SSX3_NUM_LESS?1.0f:-1.0f);}}
 end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(p->track.other_distance),600.0f);
 count=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,rows);
 float target_value=0.0f;int target_present=0;
 for(size_t i=0;i<count;i++)if(rows[i].kind==17){float value=ssx3_native_pc24_store_extended((double)rows[i].value);
  uint32_t factor_bits=0x41de38e3u;float factor;memcpy(&factor,&factor_bits,4);
  float target=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(value,factor));
  target_value=target;target_present=1;
  int order=ssx3_native_original_compare_f32(p->track.other_distance,rows[i].begin);
  if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){double limit=ssx3_native_pc24_sub_extended(target,0x1.15c71cp+7f);
   if(ssx3_native_pc24_compare_registers(limit,ssx3_native_pc24_load_extended(ai_length(_mm_loadu_ps(p->velocity))))==SSX3_NUM_GREATER)packet->first|=UINT32_C(0x10000);}
  break;
 }
 if(jump_found){c->value_e70=jump_speed;memcpy(c->vector_eb0,jump_begin,sizeof jump_begin);memcpy(c->vector_ec0,jump_end,sizeof jump_end);}
 c->flags_e88_e8e[4]=jump_special;if(target_present)c->value_e70=target_value;return 0;
}
int ssx3_player_computer_read_input(struct ssx3_player *p,struct ssx3_replay_input_record *packet)
{
 if(!p||!packet||!p->manager_owner)return EINVAL;struct ssx3_player_manager *m=p->manager_owner;
 struct ssx3_player_step *step=&m->state3_pose_frame;
 if(!step->executing){if(m->frame.domain)return EBUSY;return computer_read_legacy(p,packet);}
 if(step->time.rate==60)return computer_read_legacy(p,packet);
 if(step->time.rate!=90)return ENOTSUP;
 if(!m->frame.domain)return EBUSY;
 if(!m->frame.active||m->frame.stage!=3||!m->frame.domain_owner||m->frame.tick!=m->tick)return EBUSY;
 int e=ssx3_player_step_validate(m);if(e)return e;
 unsigned index=0;while(index<m->frame.count&&m->frame.roster[index]!=p)++index;
 if(index==m->frame.count||index>=6||!ssx3_player_manager_frame_owns(m,index,p))return ENODATA;
 if(step->stage!=1||m->state3_input.stage!=2||m->state3_input.index!=index)return EBUSY;
 struct ssx3_player_computer_receipt *r=&m->computer_receipts[index];
 if(r->active){
  if(r->player!=p||r->owner!=m->frame.domain_owner||r->generation!=m->physics_generation||r->epoch!=m->physics_epoch||r->tick!=m->tick)return EBUSY;
  if(r->error)return r->error;if(!r->complete)return EBUSY;
  if(r->submode!=p->physics.submode){
   int32_t mode=p->physics.submode;struct ssx3_replay_input_record next={0};
   struct ssx3_player_computer *c=(struct ssx3_player_computer *)p;
   if(mode==3||mode==9||mode==10||mode==11||mode==12||mode==13){c->value_e98=0.0f;*packet=next;return 0;}
   if(mode!=0&&mode!=1&&mode!=2&&mode!=4&&mode!=5&&mode!=6&&mode!=7&&mode!=8)return ENOTSUP;
   struct ssx3_player_reset_services s={0};e=ssx3_player_manager_course_reset_inputs(m,&s);if(e){r->error=e;return e;}
   if(!m->gameplay||!m->gameplay->process){r->error=ENODATA;return ENODATA;}
   struct ssx3_player_process *process=&m->gameplay->process->player;
   if(mode==0)e=mode_zero_held(c,&s,process,NULL,&next);
   else if(mode==1)e=mode_one(c,&s,process,&next);else if(mode==2)e=mode_two(c,&s,process,&next);
   else if(mode==4)e=mode_four_held(c,&s,process,&next,NULL);
   else if(mode==5)e=mode_five_held(c,&s,process,&next);
   else if(mode==6)e=start_packet(c,&s,process->computer_tuning,&next,0);
   else if(mode==7)e=mode_seven_held(c,&s,&next,NULL);else e=mode_eight(c,process->computer_tuning,&next,0);
   if(e){r->error=e;return e;}if(mode!=5)c->value_e98=0.0f;*packet=next;return 0;
  }
  if(r->submode==0){struct ssx3_player_computer *c=(struct ssx3_player_computer *)p;
   struct ssx3_player_reset_services s={0};e=ssx3_player_manager_course_reset_inputs(m,&s);if(e){r->error=e;return e;}
   if(!m->gameplay||!m->gameplay->process){r->error=ENODATA;return ENODATA;}
   struct ssx3_replay_input_record next={0};e=mode_zero_held(c,&s,&m->gameplay->process->player,r,&next);
   if(e){r->error=e;return e;}*packet=next;return 0;
  }
  if(r->submode==4||r->submode==5||r->submode==7||r->submode==8){struct ssx3_player_reset_services s={0};e=ssx3_player_manager_course_reset_inputs(m,&s);if(e){r->error=e;return e;}
   if(!m->gameplay||!m->gameplay->process){r->error=ENODATA;return ENODATA;}
   struct ssx3_player_computer *c=(struct ssx3_player_computer *)p;struct ssx3_player_process *process=&m->gameplay->process->player;
   struct ssx3_replay_input_record next={0};
   if(r->submode==4)e=mode_four_held(c,&s,process,&next,r);
   else if(r->submode==5)e=mode_five_held(c,&s,process,&next);
   else if(r->submode==7)e=mode_seven_held(c,&s,&next,r);
   else e=mode_eight(c,process->computer_tuning,&next,0);
   if(e){r->error=e;return e;}*packet=next;return 0;
  }
  if(r->submode==1||r->submode==2){struct ssx3_player_reset_services s={0};e=ssx3_player_manager_course_reset_inputs(m,&s);if(e){r->error=e;return e;}
   if(!m->gameplay||!m->gameplay->process){r->error=ENODATA;return ENODATA;}
   struct ssx3_player_computer *c=(struct ssx3_player_computer *)p;struct ssx3_player_process *process=&m->gameplay->process->player;
   struct ssx3_replay_input_record next={0};e=r->submode==1?mode_one(c,&s,process,&next):mode_two(c,&s,process,&next);
   if(e){r->error=e;return e;}*packet=next;return 0;
  }
  return ssx3_player_computer_intent_encode(r->submode,&r->intent,packet);
 }
 r->active=1;r->player=p;r->owner=m->frame.domain_owner;r->generation=m->physics_generation;r->epoch=m->physics_epoch;r->tick=m->tick;r->submode=p->physics.submode;
 unsigned mode4_decisions=0,mode7_decision=0;struct ssx3_player_track_region mode7_region={0};
 if(r->submode==7&&p->track.other_path){struct ssx3_player_track_region rows[12];
  float end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(p->track.other_distance),300.0f);
  size_t n=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,rows);
  for(size_t i=0;i<n;i++)if(rows[i].kind==16){int order=ssx3_native_original_compare_f32(rows[i].begin,p->track.other_distance);
   if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){mode7_region=rows[i];mode7_decision=1;}break;}
 }
 if(r->submode==4&&p->contact_physics){const struct ssx3_player_contact_physics *contact=p->contact_physics;float distance=0.0f;
  if(contact->state==1||contact->state==3)distance=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(contact->depth,contact->depth_reference));
  if(ssx3_native_original_compare_f32(1.0f,distance)==SSX3_NUM_LESS)mode4_decisions|=1u;
  if(ssx3_native_original_compare_f32(3.0f,distance)==SSX3_NUM_LESS)mode4_decisions|=2u;
 }
 struct ssx3_replay_input_record produced={0};
 e=computer_read_legacy(p,&produced);if(!e&&p->physics.submode!=r->submode)e=ENOTSUP;
 if(!e&&r->submode==4){struct ssx3_player_computer *c=(struct ssx3_player_computer *)p;
  r->mode4_decisions=mode4_decisions;r->mode4_axis[0]=c->value_e9c;r->mode4_axis[1]=c->value_ea0;}
 if(!e&&mode7_decision){struct ssx3_player_computer *c=(struct ssx3_player_computer *)p;
  r->mode7_decision=1;r->mode7_begin=mode7_region.begin;r->mode7_end=mode7_region.end;r->mode7_value=mode7_region.value;
  r->mode7_axis[0]=c->value_e9c;r->mode7_axis[1]=c->value_ea0;memcpy(r->mode7_flags,c->flags_e88_e8e,sizeof r->mode7_flags);}
 if(!e)e=ssx3_player_computer_intent_decode(r->submode,&produced,&r->intent);
 if(!e&&r->submode==0&&r->intent.axes[3]){struct ssx3_player_track_region region;
  if(ai_turn_region_identity(p,&region)){r->mode0_turn_valid=1;r->mode0_turn_path=p->track.other_path;
   r->mode0_turn_begin=region.begin;r->mode0_turn_end=region.end;r->mode0_turn_value=region.value;}}
 if(e){r->error=e;return e;}r->complete=1;*packet=produced;return 0;
}
