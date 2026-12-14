#include "gameplay/metrics/metrics.h"
#include "gameplay/metrics/number.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "gameplay/hud/player_hud_rotation.h"
#include "scripts/actions/math.h"
#include "player/state/channels.h"
#include "audio/gameplay/sound_player_special.h"
#include "services/numeric/renderer_numeric.h"
#include "gameplay/metrics/scores.h"
#include "gameplay/metrics/score_detail.h"
#include "services/game/game_services.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
/* 33665..33A3E, the ordered live effect-meter portion of 32E60. This
 * private part is not admitted independently of its enclosing operation. */
static float ratio(const struct ssx3_rider_hud_effect *e)
{return ssx3_native_original_div_f32(e->elapsed,e->duration);}
static float cap_one(float x)
{
 enum ssx3_numeric_order o=ssx3_native_original_compare_f32(x,1.0f);
 return o==SSX3_NUM_GREATER?1.0f:x;
}
static int32_t word_signed(uint32_t word)
{int32_t v;memcpy(&v,&word,4);return v;}
static int32_t wrap_add(int32_t a,int32_t b)
{uint32_t x=(uint32_t)a+(uint32_t)b;int32_t v;memcpy(&v,&x,4);return v;}
static int ssx3_rider_metrics_display_effects_fragment(struct ssx3_rider_metrics *m,struct ssx3_native_sound_context *sound)
{
 if(!m||!m->player||!m->hud||m->hud_count<34)return EINVAL;
 struct ssx3_player *p=m->player;struct ssx3_rider_hud_effect *h=m->hud;int e;
 float first=p->effect_scalar_364,second=first;
 if(h[5].kind!=52){
  float target=p->effect_value_370==3?0.0f:m->trick.score;
  target=cap_one(ssx3_native_original_add_f32(target,p->effect_scalar_364));
  first=ssx3_player_channel_approach(ratio(&h[5]),target,0x1.111112p-6f);
 }
 if(h[6].kind!=52)second=ssx3_player_channel_approach(ratio(&h[6]),p->effect_scalar_364,0x1.111112p-6f);
 e=ssx3_rider_hud_effect_progress(&h[5],5,0,first,0);if(e)return e;
 e=ssx3_rider_hud_effect_progress(&h[6],6,0,second,0);if(e)return e;
 int32_t mode=p->effect_mode_360;
 if(mode==0){e=ssx3_rider_metrics_clear_hud_kind(m,8);if(e)return e;}
 else{
  if(h[8].kind==52){e=ssx3_rider_hud_effect_progress(&h[8],8,0,0.0f,0);if(e)return e;}
  int32_t limited=mode>9?10:mode;int32_t value=wrap_add(limited,-1);
  float target=cap_one(ssx3_native_original_div_f32(ssx3_native_original_i32_f32(value),9.0f));
  float progress=ssx3_player_channel_approach(ratio(&h[8]),target,0x1.b4e81ep-8f);
  e=ssx3_rider_hud_effect_progress(&h[8],8,0,progress,value);if(e)return e;
 }
 int32_t limit=word_signed(UINT32_C(10)-(uint32_t)(mode>9?10:mode)),held=word_signed(m->trick.value_4c);
 if((!m->trick.flag_54&&!held)||limit<1){
  if(h[10].kind!=52){e=ssx3_sound_player_metric_special_end(sound,p);if(e)return e;}
  e=ssx3_rider_metrics_clear_hud_kind(m,10);if(e)return e;
 }else{
  int32_t value=wrap_add(held,m->trick.flag_54!=0);if(limit<value)value=limit;
  if(h[10].kind==52){e=ssx3_rider_hud_effect_progress(&h[10],10,0,0.0f,0);if(e)return e;
   e=ssx3_sound_player_metric_special_begin(sound,p);if(e)return e;}
  float target=cap_one(ssx3_native_original_div_f32(ssx3_native_original_i32_f32(value),9.0f));
  float progress=ssx3_player_channel_approach(ratio(&h[10]),target,0x1.111112p-6f);
  e=ssx3_rider_hud_effect_progress(&h[10],10,0,progress,value);if(e)return e;
 }
 if(h[9].kind==52){
  if(ssx3_native_original_compare_f32(p->effect_intensity_35c,0.0f)==SSX3_NUM_GREATER){
   e=ssx3_rider_hud_effect_progress(&h[9],9,0,0.0f,0);if(e)return e;
   e=ssx3_sound_player_metric_unlocked(sound,p);if(e)return e;
  }
 }else{
  float current=ratio(&h[9]);uint32_t bits;memcpy(&bits,&current,4);
  if(bits==UINT32_C(0x3f800000)&&ssx3_native_float_equal(p->effect_intensity_35c,0.0f)){
   e=ssx3_rider_metrics_clear_hud_kind(m,9);if(e)return e;
   e=ssx3_sound_player_metric_state_cue(sound,p);if(e)return e;
  }else{
   int32_t value=mode>10?11:mode;
   double portion=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(p->effect_intensity_35c),20.0f);
   float target=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(portion,1.0f));
   float progress=ssx3_player_channel_approach(current,target,0x1.111112p-6f);
   e=ssx3_rider_hud_effect_progress(&h[9],9,0,progress,value);if(e)return e;
  }
 }
 return ssx3_rider_hud_effect_progress(&h[7],7,m->statistics.total_score,0.0f,0);
}

/* 33A3E..33BE8 continues after the effect meters in the same HUD call. */
static int ssx3_rider_metrics_display_score_fragment(struct ssx3_rider_metrics *m,struct ssx3_game_services_owner *services)
{
 if(!m||!m->player||!m->hud||m->hud_count<34)return EINVAL;
 struct ssx3_rider_hud_effect *h=m->hud;int e;
 if(h[3].kind!=52){
  int32_t target=word_signed(m->chain_bonus),current=h[3].value,value;
  if(current>wrap_add(target,70))value=wrap_add(current,-70);
  else if(current<wrap_add(target,-70))value=wrap_add(current,70);else value=target;
  float progress=ssx3_player_channel_approach(ratio(&h[3]),1.0f,0x1.111112p-6f);
  e=ssx3_rider_hud_effect_progress(&h[3],3,value,progress,word_signed(m->chain_count));if(e)return e;
  if(ssx3_native_original_compare_f32(m->chain_deadline,0.0f)==SSX3_NUM_LESS)h[3].index=4;
  else {uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(m->chain_deadline,0x1.a22222p+1f));memcpy(&h[3].index,&bits,4);}
 }
 int32_t secondary=ssx3_rider_metrics_secondary_value(m),bonus=word_signed(m->trick.bonus_score);
 int32_t total=wrap_add(secondary,bonus);
 if(h[2].kind!=52||total>0){
  float progress=0.0f;
  if(h[2].kind!=52&&word_signed((uint32_t)h[2].value-(uint32_t)h[2].subject)==bonus)
   progress=ssx3_player_channel_approach(ratio(&h[2]),1.0f,0x1.111112p-6f);
  e=ssx3_rider_hud_effect_progress(&h[2],2,total,progress,secondary);if(e)return e;
 }
 int32_t profile_value;e=ssx3_game_services_hud_progress(services,m->player,&profile_value);if(e)return e;
 e=ssx3_rider_hud_effect_progress(&h[25],25,profile_value,0.0f,0);if(e)return e;
 if(h[4].kind!=52){
  float progress=ssx3_player_channel_approach(ratio(&h[4]),1.0f,0x1.111112p-6f);
  e=ssx3_rider_hud_effect_progress(&h[4],4,h[4].value,progress,0);if(e)return e;
 }
 return 0;
}

/* 32E60..32F40, called only after the enclosing HUD-presence test. */
static int ssx3_rider_metrics_display_open_fragment(struct ssx3_rider_metrics *m,struct ssx3_native_sound_context *sound)
{
 if(!m||!m->player||!m->hud||m->hud_count<34)return EINVAL;
 int32_t value=ssx3_rider_metrics_chain_value(m);int e;
 if(value>0){int32_t slot;
  e=ssx3_rider_metrics_hud_number(m,1,value,-1.0f,ssx3_rider_metrics_score_category(value),&slot);if(e)return e;
  e=ssx3_sound_player_metric_chain(sound,m->player,value);if(e)return e;
 }
 if(m->player->physics.submode==8&&m->player->physics.bailout.phase!=3){
  float value=m->player->physics.bailout.value_70;
  float progress=ssx3_native_original_compare_f32(value,1.0f)==SSX3_NUM_LESS?value:1.0f;
  e=ssx3_rider_hud_effect_progress(&m->hud[11],11,0,progress,0);if(e)return e;
 }else{e=ssx3_rider_metrics_clear_hud_kind(m,11);if(e)return e;}
 for(int kind=16;kind<=23;kind++){e=ssx3_rider_metrics_clear_hud_kind(m,kind);if(e)return e;}
 return 0;
}

/* 32F40..3318C: genuine packet-mode direction and input indicator. The
 * caller continues through rotation classification for submode 5. */
static int ssx3_rider_metrics_display_direction_fragment(struct ssx3_rider_metrics *m,struct ssx3_player_manager *manager,int *classify,float *input_angle,uint8_t *input_neutral)
{
 if(!m||!m->player||!m->hud||m->hud_count<34||!classify||!input_angle||!input_neutral)return EINVAL;
 struct ssx3_player *p=m->player;struct ssx3_rider_hud_effect *h=m->hud;
 int32_t mode=p->physics.submode;int e;*classify=0;
 if(mode!=2&&mode!=5){static const int kinds[]={12,13,15,14};for(unsigned i=0;i<4;i++){e=ssx3_rider_metrics_clear_hud_kind(m,kinds[i]);if(e)return e;}return 0;}
 uint8_t neutral=0;
 float angle=mode==2?ssx3_player_hud_jump_input(p,&neutral):ssx3_player_hud_rotation_input(&p->physics.rotation_pose,&neutral);
 *input_angle=angle;*input_neutral=neutral;
 if(neutral){e=ssx3_rider_metrics_clear_hud_kind(m,13);if(e)return e;}
 else{
  if(!manager)return ENODATA;
  int32_t tick=word_signed(ssx3_player_manager_tick(manager));
  float time=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(tick),0x1.aceea2p-4f);
  float cosine=ssx3_action_cos(time);
  double position=ssx3_native_pc24_mul_pair_extended(cosine,0x1.eb851ep-6f);
  position=ssx3_native_pc24_add_registers(position,ssx3_native_pc24_mul_pair_extended(angle,0x1.45f306p-3f));
  float target=ssx3_native_pc24_store_extended(position);
  if(ssx3_native_original_compare_f32(target,0.0f)==SSX3_NUM_LESS)target=ssx3_native_original_add_f32(target,1.0f);
  if(h[13].kind!=52){
   float old=ratio(&h[13]),delta=ssx3_native_original_sub_f32(old,target);
   if(ssx3_native_original_compare_f32(delta,0.5f)==SSX3_NUM_GREATER){
    old=ssx3_native_original_sub_f32(old,1.0f);
    target=ssx3_player_channel_approach(old,target,0x1.111112p-5f);
    if(ssx3_native_original_compare_f32(target,0.0f)==SSX3_NUM_LESS)target=ssx3_native_original_add_f32(target,1.0f);
   }else if(ssx3_native_original_compare_f32(delta,-0.5f)==SSX3_NUM_LESS){
    old=ssx3_native_original_add_f32(old,1.0f);
    target=ssx3_player_channel_approach(old,target,0x1.111112p-5f);
    if(ssx3_native_original_compare_f32(target,1.0f)==SSX3_NUM_GREATER)target=ssx3_native_original_sub_f32(target,1.0f);
   }else target=ssx3_player_channel_approach(old,target,0x1.111112p-5f);
  }
  e=ssx3_rider_hud_effect_progress(&h[13],13,0,target,0);if(e)return e;
 }
 if(mode==2){
  if(neutral)return ssx3_rider_metrics_clear_hud_kind(m,12);
  int32_t slot;return ssx3_rider_metrics_hud_number(m,12,0,-1.0f,0,&slot);
 }
 *classify=1;return 0;
}

/* 3315D..333DA: selected directional wedges use the real pose history. */
static int ssx3_rider_metrics_display_wedges_fragment(struct ssx3_rider_metrics *m,float *direction,uint8_t *neutral,float *primary_out,float *secondary_out)
{
 if(!m||!m->player||!m->hud||m->hud_count<34||!direction||!neutral||!primary_out||!secondary_out)return EINVAL;
 struct ssx3_rider_hud_effect *h=m->hud;struct ssx3_player_rotation_pose *r=&m->player->physics.rotation_pose;
 *direction=ssx3_player_hud_rotation_direction(r,neutral);int e;
 if(*neutral){static const int kinds[]={12,13,15,14};for(unsigned i=0;i<4;i++){e=ssx3_rider_metrics_clear_hud_kind(m,kinds[i]);if(e)return e;}return 0;}
 int32_t slot;e=ssx3_rider_metrics_hud_number(m,12,0,-1.0f,0,&slot);if(e)return e;
 float a=*direction,abs_a;uint32_t bits;memcpy(&bits,&a,4);bits&=UINT32_C(0x7fffffff);memcpy(&abs_a,&bits,4);
 int kind=20,first=52,second=52,third=52,fourth=52;
 if(ssx3_native_original_compare_f32(abs_a,0x1.5fdbbep+1f)==SSX3_NUM_GREATER)kind=16;
 else if(ssx3_native_original_compare_f32(a,0x1.f6a7a2p+0f)==SSX3_NUM_GREATER){kind=23;first=21;second=22;third=17;fourth=16;}
 else if(ssx3_native_original_compare_f32(a,0x1.2d97c8p+0f)==SSX3_NUM_GREATER)kind=22;
 else if(ssx3_native_original_compare_f32(a,0x1.921fb6p-2f)==SSX3_NUM_GREATER){kind=21;first=23;second=22;third=19;fourth=20;}
 else if(ssx3_native_original_compare_f32(a,-0x1.f6a7a2p+0f)==SSX3_NUM_LESS){kind=17;first=19;second=18;third=23;fourth=16;}
 else if(ssx3_native_original_compare_f32(a,-0x1.2d97c8p+0f)==SSX3_NUM_LESS)kind=18;
 else if(ssx3_native_original_compare_f32(a,-0x1.921fb6p-2f)==SSX3_NUM_LESS){kind=19;first=17;second=18;third=21;fourth=20;}
 float primary=ssx3_player_hud_rotation_primary(r),secondary=ssx3_player_hud_rotation_secondary(r);
 *primary_out=primary;*secondary_out=secondary;
 e=ssx3_rider_hud_effect_progress(&h[kind],kind,0,1.0f,0);if(e)return e;
 int kinds[4]={first,second,third,fourth};
 for(unsigned i=0;i<4;i++)if(kinds[i]!=52){e=ssx3_rider_hud_effect_progress(&h[kinds[i]],kinds[i],0,i<2?primary:secondary,i<2?1:2);if(e)return e;}
 return 0;
}

/* 333DA..3365C: scoring classification follows the authored wedges. */
static int ssx3_rider_metrics_display_rotation_score_fragment(struct ssx3_rider_metrics *m,float direction,float input,uint8_t input_neutral,float primary,float secondary)
{
 if(!m||!m->player||!m->hud||m->hud_count<34)return EINVAL;
 struct ssx3_rider_hud_effect *h=m->hud;
 int32_t previous=h[14].kind==52?0:h[14].subject;
 if(input_neutral)return 0;
 float delta=ssx3_action_wrap_angle(ssx3_native_original_sub_f32(direction,input));
 uint32_t bits;float abs_delta,abs_direction,abs_input;
 memcpy(&bits,&delta,4);bits&=UINT32_C(0x7fffffff);memcpy(&abs_delta,&bits,4);
 memcpy(&bits,&direction,4);bits&=UINT32_C(0x7fffffff);memcpy(&abs_direction,&bits,4);
 memcpy(&bits,&input,4);bits&=UINT32_C(0x7fffffff);memcpy(&abs_input,&bits,4);
 int kind=0;float factor=0.0f;const char *text=NULL;
 if(ssx3_native_original_compare_f32(abs_delta,0x1.5fdbbep+1f)==SSX3_NUM_GREATER){
  kind=1;text="STALLED!";
  enum ssx3_numeric_order hi=ssx3_native_original_compare_f32(abs_direction,0x1.5fdbbep+1f);
  enum ssx3_numeric_order lo=ssx3_native_original_compare_f32(abs_direction,0x1.921fb6p-2f);
  if(hi==SSX3_NUM_GREATER||lo==SSX3_NUM_LESS)factor=1.0f;
  else if(ssx3_native_original_compare_f32(abs_direction,0x1.2d97c8p+0f)!=SSX3_NUM_GREATER||
          ssx3_native_original_compare_f32(abs_direction,0x1.f6a7a2p+0f)!=SSX3_NUM_LESS)factor=2.0f;
  else factor=5.0f;
 }else if(ssx3_native_original_compare_f32(abs_delta,0x1.2d97c8p+0f)==SSX3_NUM_GREATER){
  float product=ssx3_native_original_mul_f32(delta,direction);
  enum ssx3_numeric_order product_order=ssx3_native_original_compare_f32(product,0.0f);
  enum ssx3_numeric_order direction_order=ssx3_native_original_compare_f32(abs_direction,0x1.921fb6p+0f);
  if((product_order==SSX3_NUM_GREATER&&direction_order==SSX3_NUM_GREATER)||
     (product_order==SSX3_NUM_LESS&&direction_order==SSX3_NUM_LESS)){
   if(ssx3_native_original_compare_f32(secondary,0x1.99999ap-4f)==SSX3_NUM_GREATER){kind=2;text="OFF-AXIS!";factor=3.0f;}
  }else if(ssx3_native_original_compare_f32(primary,0x1.99999ap-4f)==SSX3_NUM_GREATER){kind=3;text="INVERTED!";factor=2.0f;}
 }else if(ssx3_native_original_compare_f32(abs_delta,0x1.921fb6p-2f)==SSX3_NUM_GREATER){
  enum ssx3_numeric_order low=ssx3_native_original_compare_f32(abs_input,0x1.921fb6p-1f);
  enum ssx3_numeric_order high=ssx3_native_original_compare_f32(abs_input,0x1.2d97c8p+1f);
  if(low!=SSX3_NUM_LESS&&high!=SSX3_NUM_GREATER){kind=5;text="LATE FLIP!";factor=2.0f;}
  else{kind=4;text="LATE SPIN!";factor=1.0f;}
 }
 int e;if(!kind){e=ssx3_rider_metrics_clear_hud_kind(m,15);return e?e:ssx3_rider_metrics_clear_hud_kind(m,14);}
 int32_t slot;e=ssx3_rider_metrics_hud_text(m,14,text,-1.0f,kind,&slot);if(e)return e;
 uint32_t factor_bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(factor));int32_t integer_factor;memcpy(&integer_factor,&factor_bits,4);
 e=ssx3_rider_metrics_hud_number(m,15,integer_factor,-1.0f,0,&slot);if(e)return e;
 m->trick.chain_score=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(factor,0x1.b4e81ep-11f),m->trick.chain_score);
 if(kind!=previous){int32_t secondary=ssx3_rider_metrics_secondary_value(m);
  e=ssx3_rider_hud_effect_progress(&h[2],2,wrap_add(secondary,word_signed(m->trick.bonus_score)),0.0f,secondary);if(e)return e;}
 return 0;
}
/* Full 32E60, with all its operations kept inside the original HUD gate. */
int ssx3_rider_metrics_update_display(struct ssx3_rider_metrics *m,struct ssx3_native_sound_context *sound,
 struct ssx3_game_services_owner *services)
{
 if(!m)return EINVAL;
 if(!m->hud)return 0;
 if(!m->player)return ENODATA;
 int e=ssx3_rider_metrics_display_open_fragment(m,sound);if(e)return e;
 int classify=0;float input=0.0f;uint8_t input_neutral=0;
 e=ssx3_rider_metrics_display_direction_fragment(m,m->player->manager_owner,&classify,&input,&input_neutral);if(e)return e;
 if(classify){float direction=0.0f,primary=0.0f,secondary=0.0f;uint8_t neutral=0;
  e=ssx3_rider_metrics_display_wedges_fragment(m,&direction,&neutral,&primary,&secondary);if(e)return e;
  if(!neutral){e=ssx3_rider_metrics_display_rotation_score_fragment(m,direction,input,input_neutral,primary,secondary);if(e)return e;}
 }
 e=ssx3_rider_metrics_display_effects_fragment(m,sound);if(e)return e;
 return ssx3_rider_metrics_display_score_fragment(m,services);
}
