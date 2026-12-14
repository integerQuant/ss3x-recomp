#include "gameplay/rider_metrics_chain.h"
#include "gameplay/rider_metrics.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

int ssx3_rider_metrics_add_chain(struct ssx3_rider_metrics *m,int32_t contribution)
{
 if(!m)return EINVAL;
 if(contribution<=0)return 0;
 ++m->chain_count;
 int32_t count;memcpy(&count,&m->chain_count,sizeof count);
 float count_f=ssx3_native_original_i32_f32(count);
 float factor=ssx3_native_original_add_div_f32(count_f,10.0f,20.0f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(factor,0.5f);
 if(order==SSX3_NUM_LESS)factor=0.5f;
 else if(ssx3_native_original_compare_f32(factor,2.0f)==SSX3_NUM_GREATER)factor=2.0f;
 float input=ssx3_native_original_i32_f32(contribution);
 uint32_t increment=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(input,factor));
 m->chain_bonus+=increment;m->chain_deadline=-1.0f;
 if(m->hud){
  struct ssx3_rider_hud_effect *e=&m->hud[3];
  int32_t value=e->kind==52?0:e->value;
  int n=snprintf(e->text,sizeof e->text,"%d",value);
  if(n<0||(size_t)n>=sizeof e->text)return EOVERFLOW;
  e->value=value;e->kind=3;e->duration=-1.0f;e->elapsed=-0.0f;e->timing_initialized=1;e->subject=count;
 }
 return 0;
}

#include "gameplay/rider_metrics_finish.h"
#include "gameplay/rider_metrics_hud_number.h"
#include "services/game_mode_selection.h"
/*34770 finalizes the live chain before 34750 clears its owner.*/
int ssx3_rider_metrics_finalize_chain(struct ssx3_rider_metrics *m,const struct ssx3_rider_finish_services *s)
{
 if(!m||!s||!s->mode_get_zero||!s->special_award||!s->selection)return EINVAL;
 int32_t count,bonus;memcpy(&count,&m->chain_count,4);memcpy(&bonus,&m->chain_bonus,4);
 if(count>1&&bonus>0){
  uint32_t total;memcpy(&total,&m->statistics.total_score,4);total+=m->chain_bonus;memcpy(&m->statistics.total_score,&total,4);
  m->statistics.chain_trick_total+=m->chain_count;
  if(bonus>(int32_t)m->statistics.longest_chain_score)m->statistics.longest_chain_score=m->chain_bonus;
  if(count>(int32_t)m->statistics.longest_chain_count)m->statistics.longest_chain_count=m->chain_count;
  int e=s->mode_get_zero(s->mode_owner);if(e)return e;
  if(s->selection->category==4&&s->selection->session==0){int32_t amount=bonus/500;if(amount>20)amount=20;
   e=s->special_award(s->mode_owner,m,2,amount);if(e)return e;
  }else{int32_t slot;e=ssx3_rider_metrics_hud_number(m,38,bonus,1.5f,count,&slot);if(e)return e;
   e=ssx3_rider_metrics_hud_number(m,24,bonus,0.7f,0,&slot);if(e)return e;}
 }
 ssx3_rider_metrics_clear_chain(m);return 0;
}
