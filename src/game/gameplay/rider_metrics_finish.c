#include "gameplay/rider_metrics_finish.h"
#include "gameplay/rider_metrics.h"
#include "gameplay/rider_metrics_scores.h"
#include "gameplay/rider_metrics_score_detail.h"
#include "gameplay/rider_metrics_descriptor.h"
#include "gameplay/rider_metrics_apply_bonus.h"
#include "gameplay/rider_metrics_history.h"
#include "gameplay/rider_metrics_trick_effect.h"
#include "gameplay/rider_metrics_chain.h"
#include "gameplay/rider_metrics_hud_number.h"
#include "gameplay/gameplay_ordering.h"
#include "services/game_mode_selection.h"
#include "player/player_metric_speech.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <string.h>
static int32_t as_i32(uint32_t x){int32_t v;memcpy(&v,&x,4);return v;}
static int32_t add(int32_t a,int32_t b){return as_i32((uint32_t)a+(uint32_t)b);}
static int32_t half_turn(float f){
 int32_t n=as_i32(ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(f,0x1.ca5dcp+5f)));
 int32_t r=n%180;uint32_t z=(uint32_t)n-(uint32_t)r;
 if(r< -90)z-=180;else if(r>90)z+=180;
 n=as_i32(z);return n<0?as_i32(0u-z):n;
}
static float maximum(float previous,float current){
 return ssx3_native_original_compare_f32(previous,current)==SSX3_NUM_GREATER?previous:current;
}
int ssx3_rider_metrics_finish(struct ssx3_rider_metrics *m,const struct ssx3_rider_finish_services *s,
 int32_t a1,int32_t a2,int32_t a3,int32_t a4,uint8_t final,float *result)
{
 if(!m||!m->player||!s||!s->assets||!s->scripts||!s->manager||!s->mode_get_zero||!s->special_award||!s->selection||!result)return EINVAL;
 static const int kinds[]={1,2,4,28,29,30,31,32};int e,slot,ready;
 for(unsigned i=0;i<8;i++){e=ssx3_rider_metrics_clear_hud_kind(m,kinds[i]);if(e)return e;}
 e=ssx3_gameplay_ordering_competitors_ready_for_player(s->manager,m->player,&ready);if(e)return e;
 if(ready){*result=0;return 0;}
 struct ssx3_rider_trick_code code;int found,repeats=0;
 e=ssx3_rider_metrics_descriptor(m,s->assets,&code,a1,a2,a3,a4,&found);if(e)return e;
 float ret=0.0f;
 if(ssx3_rider_metrics_chain_value(m)>0){
  if(found){int32_t bonus;
   e=ssx3_rider_metrics_apply_bonus(m,s->assets,s->sound,&code,&bonus);if(e)return e;
   e=ssx3_rider_metrics_record_trick(m,&code,&repeats);if(e)return e;
   e=ssx3_rider_metrics_show_trick(m,s->assets,s->scripts,&code,(uint8_t)(repeats>0));if(e)return e;
  }
  int32_t primary=ssx3_rider_metrics_chain_value(m),multiplied=ssx3_rider_metrics_multiplied_score(m);
  int category=ssx3_rider_metrics_score_category(primary),secondary=ssx3_rider_metrics_secondary_value(m);
  int32_t divisor=repeats+1;
  e=ssx3_rider_metrics_add_chain(m,primary/divisor);if(e)return e;
  ret=ssx3_native_original_div_f32(m->trick.score,ssx3_native_original_i32_f32(divisor));
  int32_t adjusted=multiplied/divisor;adjusted-=adjusted%10;
  struct ssx3_game_result *g=&m->statistics;struct ssx3_rider_trick_state *t=&m->trick;
  g->base_score+=(uint32_t)secondary;g->total_score=add(g->total_score,add(secondary,adjusted));
  /* Source+108 and Source+164[index]. */
  ++g->source_108;++g->trick_categories[category];
  if(primary>g->best_trick_score){g->best_trick_score=primary;g->best_trick_first=as_i32(code.first);g->best_trick_second=as_i32(code.second);}
  g->grab_time=ssx3_native_original_add_f32(g->grab_time,t->value_3c);
  g->rotation_degrees[0]+=(uint32_t)half_turn(t->rotation_primary);
  g->rotation_degrees[1]+=(uint32_t)half_turn(t->rotation_secondary);
  /* Source+FC += trick+44; Source+100 += trick+78. */
  g->source_fc+=t->value_44;g->source_100+=t->value_78;
  /* Sound observes prior Source+10C, before any of the three stores below. */
  if(as_i32(t->value_4c)>0){e=ssx3_player_metric_landing_sound(s->sound,m->player,as_i32(t->value_4c),as_i32(g->source_10c));if(e)return e;}
  /* Source+10C/+110/+114 respectively. */
  g->source_10c+=t->value_4c;g->source_110+=t->value_50;g->source_114+=t->value_6c;
  /* Source+144/+148/+14C/+150 respectively, each selects prior only when greater. */
  g->source_144=maximum(g->source_144,t->secondary_time);
  g->source_148=maximum(g->source_148,t->value_40);
  g->source_14c=maximum(g->source_14c,t->air_time);
  g->source_150=maximum(g->source_150,t->value_70);
  g->total_score=add(g->total_score,as_i32(t->bonus_score));
  int32_t award=add(add(secondary,adjusted),as_i32(t->bonus_score));
  e=s->mode_get_zero(s->mode_owner);if(e)return e;
  if(s->selection->category==4&&s->selection->session==0){int32_t value=award/500;if(value>20)value=20;e=s->special_award(s->mode_owner,m,0,value);if(e)return e;}
  else {e=ssx3_rider_metrics_hud_number(m,repeats>0?36:35,award,2.5f,category,&slot);if(e)return e;
   e=ssx3_rider_metrics_hud_number(m,24,award,0.7f,0,&slot);if(e)return e;}
 }
 if((final?(!m->trick.air_state&&!m->trick.ground_state):(!a3&&!a4)) &&
    (ssx3_native_original_compare_f32(m->trick.score,0.0f)==SSX3_NUM_GREATER ||
     ssx3_native_original_compare_f32(m->chain_deadline,0.0f)==SSX3_NUM_LESS)){
  if(ssx3_native_original_compare_f32(1.5f,m->chain_deadline)==SSX3_NUM_GREATER)m->chain_deadline=1.5f;
 }
 *result=ret;return 0;
}
int ssx3_rider_metrics_finish_lean(struct ssx3_rider_metrics *m,const struct ssx3_rider_finish_services *s,float *out){
 int32_t air=m->trick.air_state;float time=m->trick.air_time,secondary=m->trick.secondary_time;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(secondary,0);
 uint8_t final=(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER);
 int e=ssx3_rider_metrics_finish(m,s,0,0,air,0,final,out);if(e)return e;
 ssx3_rider_metrics_clear_trick(m);m->trick.previous_air=m->trick.air_state=air;m->trick.air_time=time;m->trick.secondary_time=secondary;return 0;
}
int ssx3_rider_metrics_finish_wall(struct ssx3_rider_metrics *m,const struct ssx3_rider_finish_services *s,float *out)
{
 if(!m||!out)return EINVAL;
 ++m->trick.value_78;
 int e=ssx3_rider_metrics_finish(m,s,0,0,0,0,1,out);if(e)return e;
 ssx3_rider_metrics_clear_trick(m);m->trick.secondary_time=0.0f;return 0;
}
int ssx3_rider_metrics_finish_jump(struct ssx3_rider_metrics *m,const struct ssx3_rider_finish_services *s,uint8_t a,uint8_t b,float *out){
 int32_t air=m->trick.air_state,ground=m->trick.ground_state;float v=0;int e;
 if(m->trick.mode_68){m->trick.rotation_primary=0;m->trick.air_state=0;m->trick.air_time=-1;}
 else {e=ssx3_rider_metrics_finish(m,s,0,0,0,0,1,&v);if(e)return e;ssx3_rider_metrics_clear_trick(m);}
 m->trick.previous_air=air;m->trick.previous_ground=ground;m->trick.secondary_time=0;m->trick.flags[0]=a;m->trick.flags[1]=b;*out=v;return 0;
}
int ssx3_rider_metrics_finish_landing(struct ssx3_rider_metrics *m,const struct ssx3_rider_finish_services *s,
 int32_t stance,int32_t first,int32_t air,int32_t ground,float *out)
{
 if(!m||!out)return EINVAL;
 if(air&&ssx3_native_original_compare_f32(m->trick.score,0.0f)==SSX3_NUM_GREATER)
  m->trick.score=ssx3_native_original_add_f32(m->trick.score,0x1.0a3d7p-3f);
 int32_t mode=m->trick.mode_68;
 int e=ssx3_rider_metrics_finish(m,s,stance,first,air,ground,0,out);if(e)return e;
 ssx3_rider_metrics_clear_trick(m);
 m->trick.flags[0]=(uint8_t)stance;m->trick.flags[1]=(uint8_t)first;
 m->trick.previous_air=air;m->trick.previous_ground=ground;
 if(air){m->trick.air_state=air;m->trick.air_time=0.0f;}
 if(ground){m->trick.ground_state=ground;m->trick.ground_time=0.0f;}
 if(mode){m->trick.mode_68=mode;m->trick.value_64=0.0f;m->trick.flag_54=1;}
 return 0;
}

/*35300: preserve the two live times across the real score/clear. */
int ssx3_rider_metrics_finish_special(struct ssx3_rider_metrics *m,const struct ssx3_rider_finish_services *s,int32_t state,float *out)
{
 if(!m||!out)return EINVAL;
 float air=m->trick.air_time,secondary=m->trick.secondary_time;
 ++m->trick.value_4c;++m->trick.value_6c;
 int e=ssx3_rider_metrics_finish(m,s,0,0,0,0,0,out);if(e)return e;
 ssx3_rider_metrics_clear_trick(m);m->trick.air_time=air;m->trick.secondary_time=secondary;
 m->trick.previous_air=m->trick.air_state=state;return 0;
}
