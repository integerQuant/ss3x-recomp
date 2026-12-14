#include "gameplay/rider_metrics_scores.h"
#include "gameplay/rider_metrics.h"
#include "player/player_owner.h"
#include "services/game_services.h"
#include "frontend/character_process.h"
#include "gameplay/rider_metrics_hud_number.h"
#include "gameplay/rider_metrics_assets.h"
#include "gameplay/rider_metrics_descriptor.h"
#include "gameplay/rider_metrics_apply_bonus.h"
#include "gameplay/rider_metrics_history.h"
#include "gameplay/rider_metrics_trick_effect.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <string.h>

float ssx3_rider_metrics_begin_ground(struct ssx3_rider_metrics *m,int32_t state)
{
 m->trick.previous_ground=m->trick.ground_state=state;
 if(ssx3_native_original_compare_f32(m->trick.ground_time,0.0f)!=SSX3_NUM_GREATER)
  m->trick.ground_time=0.0f;
 m->chain_deadline=-1.0f; /*321C0; other chain state is retained. */
 return 0.0f;
}
float ssx3_rider_metrics_begin_special(struct ssx3_rider_metrics *m,int32_t mode,int32_t state)
{m->trick.previous_air=m->trick.air_state=state;m->trick.value_64=0.0f;m->trick.mode_68=mode;m->trick.flag_54=1;return 0.0f;}
static float magnitude(float value)
{uint32_t bits;memcpy(&bits,&value,4);bits&=0x7fffffffu;memcpy(&value,&bits,4);return value;}
float ssx3_rider_metrics_begin_wall(struct ssx3_rider_metrics *m,uint32_t kind)
{
 m->trick.score=ssx3_native_original_add_f32(m->trick.score,0.05f);
 m->trick.value_70=0.0f;m->trick.value_74=kind;m->trick.secondary_time=-1.0f;
 m->chain_deadline=-1.0f;return 0.0f;
}
float ssx3_rider_metrics_set_rotation(struct ssx3_rider_metrics *m,float rotation)
{
 double old=ssx3_native_pc24_mul_pair_extended(magnitude(m->trick.rotation_primary),0x1.04c26cp-6f);
 m->trick.score=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(old,m->trick.score));
 double next=ssx3_native_pc24_mul_pair_extended(magnitude(rotation),0x1.04c26cp-6f);
 m->trick.score=ssx3_native_pc24_add_store(next,m->trick.score);
 if(ssx3_native_original_compare_f32(m->trick.score,0.0f)==SSX3_NUM_LESS)m->trick.score=0.0f;
 m->trick.rotation_primary=rotation;return 0.0f;
}
/*326A0: replace the secondary rotation in the same trick score owner. */
float ssx3_rider_metrics_set_secondary_rotation(struct ssx3_rider_metrics *m,float rotation)
{
 double old=ssx3_native_pc24_mul_pair_extended(magnitude(m->trick.rotation_secondary),0x1.d55df6p-6f);
 m->trick.score=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(old,m->trick.score));
 double next=ssx3_native_pc24_mul_pair_extended(magnitude(rotation),0x1.d55df6p-6f);
 m->trick.score=ssx3_native_pc24_add_store(next,m->trick.score);
 if(ssx3_native_original_compare_f32(m->trick.score,0.0f)==SSX3_NUM_LESS)m->trick.score=0.0f;
 m->trick.rotation_secondary=rotation;return 0.0f;
}
float ssx3_rider_metrics_ground_turn(struct ssx3_rider_metrics *m,int32_t state)
{
 float rotation=ssx3_native_original_add_f32(m->trick.rotation_primary,0x1.921fb6p+1f);
 m->trick.ground_state=state;return ssx3_rider_metrics_set_rotation(m,rotation);
}

static int32_t finish(double value)
{
 value = ssx3_native_pc24_mul_extended(value,10000.0f);
 value = ssx3_native_pc24_add_memory_extended(value,5.0f);
 uint32_t bits = ssx3_native_pc24_integer_low_word(value);
 int32_t number;
 memcpy(&number, &bits, sizeof number);
 return number - number % 10;
}
int32_t ssx3_rider_metrics_chain_value(const struct ssx3_rider_metrics *m)
{
 return finish(ssx3_native_pc24_mul_pair_extended(m->score_scale,m->trick.score));
}
int32_t ssx3_rider_metrics_secondary_value(const struct ssx3_rider_metrics *m)
{
 return finish((double)m->trick.chain_score);
}

int ssx3_rider_metrics_finalize_wipeout(struct ssx3_rider_metrics *m,int32_t *value)
{
 if (!m || !value) return EINVAL;
 int32_t primary=ssx3_rider_metrics_chain_value(m),slot,error;
 int32_t chain_bonus,combined;
 memcpy(&chain_bonus,&m->chain_bonus,sizeof chain_bonus);
 if(primary>0){
  error=ssx3_rider_metrics_clear_hud_kind(m,1);if(error)return error;
  error=ssx3_rider_metrics_hud_number(m,37,primary,1.5f,0,&slot);if(error)return error;
 }
 if(chain_bonus>0){
  error=ssx3_rider_metrics_clear_hud_kind(m,3);if(error)return error;
  error=ssx3_rider_metrics_hud_number(m,39,chain_bonus,1.5f,0,&slot);if(error)return error;
 }
 int32_t secondary=ssx3_rider_metrics_secondary_value(m);
 uint32_t bits;memcpy(&bits,&secondary,sizeof bits);bits+=m->trick.bonus_score;
 memcpy(&combined,&bits,sizeof combined);
 if(combined>0){
  static const int32_t kinds[]={2,29,28,30,31,32};
  for(size_t i=0;i<sizeof kinds/sizeof kinds[0];++i){
   error=ssx3_rider_metrics_clear_hud_kind(m,kinds[i]);if(error)return error;
  }
  error=ssx3_rider_metrics_hud_number(m,40,combined,1.5f,0,&slot);if(error)return error;
 }
 error=ssx3_rider_metrics_clear_hud_kind(m,4);if(error)return error;
 *value=primary;return 0;
}

int ssx3_rider_metrics_wipeout(struct ssx3_rider_metrics *m,int special,float *penalty)
{
 if(!m||!m->player||!penalty)return EINVAL;
 int error,slot,value;
 if((uint8_t)special){
  ++m->statistics.wipeout_secondary;
  error=ssx3_rider_metrics_hud_number(m,45,0,1.5f,0,&slot);if(error)return error;
 }else ++m->statistics.wipeouts;
 error=ssx3_rider_metrics_finalize_wipeout(m,&value);if(error)return error;
 uint32_t bits;memcpy(&bits,&value,sizeof bits);m->statistics.wipeout_cost+=bits;
 float result=ssx3_rider_metrics_chain_value(m)>0?-0.25f:0.0f;
 ssx3_rider_metrics_clear_trick(m);ssx3_rider_metrics_clear_chain(m);
 *penalty=result;return 0;
}

int ssx3_rider_metrics_course_reset(struct ssx3_rider_metrics *m,int wipeout,
                                    float *penalty)
{
 if(!m || !m->player || !penalty)return EINVAL;
 int32_t value;
 int error=ssx3_rider_metrics_finalize_wipeout(m,&value);
 if(error)return error;
 uint32_t bits;memcpy(&bits,&value,sizeof bits);
 m->statistics.contact_cost+=bits;
 ssx3_rider_metrics_clear_trick(m);
 ssx3_rider_metrics_clear_chain(m);
 ++m->statistics.statistic_24;
 /* Process globals 2F01A4/2F01A8 have these initialized F32 values;
  * no direct text writes to either were found. */
 const float coefficient=wipeout?0x1.666666p-1f:0x1.99999ap-4f;
 /* 34C0C/34C2C negate the retained product, then explicitly spill F32. */
 *penalty=ssx3_native_pc24_store_extended(-ssx3_native_pc24_mul_pair_extended(
  coefficient,m->player->effect_scalar_364));
 return 0;
}

/*32510 takes both the real kind-6 service and the constructor-populated
 * character threshold table. Score and hold rate use their own F32 stores. */
int ssx3_rider_metrics_start_trick(struct ssx3_rider_metrics *m,struct ssx3_game_services_owner *services,
 const struct ssx3_character_process *characters,int32_t trick,float *out)
{
 if(!m||!services||!characters||!out)return EINVAL;
 int present=0,e=ssx3_game_services_kind_access(services,6,&present);if(e)return e;
 (void)present;if(trick<0||trick>=85)return ERANGE;
 const struct ssx3_character_threshold *row=ssx3_character_threshold(characters,(unsigned)trick);if(!row)return ENODATA;
 float first=ssx3_native_original_i32_f32(row->first),second=ssx3_native_original_i32_f32(row->second);
 float score=ssx3_native_original_div_f32(first,10000.0f);
 double rate=ssx3_native_pc24_mul_pair_extended(second,0x1.111112p-6f);
 m->trick.value_34=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(rate,10000.0f));
 m->trick.score=ssx3_native_original_add_f32(score,m->trick.score);
 if(ssx3_native_original_compare_f32(m->trick.value_38,0.0f)==SSX3_NUM_LESS)m->trick.value_38=0.0f;
 if(trick>0x22)m->trick.flag_54=1;
 m->chain_deadline=-1.0f;*out=0.0f;return 0;
}
/*325C0 -> 32340 preserves its peculiar three-entry duplicate insertion. */
int ssx3_rider_metrics_end_trick(struct ssx3_rider_metrics *m,int32_t trick,float *out)
{
 if(!m||!out)return EINVAL;
 uint32_t bits=(uint32_t)trick;
 for(unsigned i=0;i<3;i++){
  uint32_t old=m->trick.recent_tricks[i];
  if(!old||(old==bits&&i<2&&!m->trick.recent_tricks[i+1])){m->trick.recent_tricks[i]=bits;break;}
 }
 if(trick>0x22){++m->trick.value_4c;if(!m->player)return ENODATA;if(m->player->effect_mode_360>=6)++m->trick.value_50;}
 else if(trick>0x12)++m->trick.value_48;else ++m->trick.value_44;
 m->trick.value_3c=ssx3_native_original_add_f32(m->trick.value_38,m->trick.value_3c);
 if(ssx3_native_original_compare_f32(m->trick.value_40,m->trick.value_38)!=SSX3_NUM_GREATER)
  m->trick.value_40=m->trick.value_38;
 m->trick.value_38=-1.0f;m->trick.flag_54=0;*out=0.0f;return 0;
}

/*353F0 invokes 34D80's actual descriptor/bonus/history/script preview first.
 * It resets only its original fields when score is positive, then 321C0. */
int ssx3_rider_metrics_begin_air(struct ssx3_rider_metrics *m,struct ssx3_native_sound_context *sound,
 struct ssx3_wscript_process *scripts,uint8_t stance,float *out)
{
 if(!m||!m->player||!scripts||!out)return EINVAL;
 const struct ssx3_rider_metrics_assets *assets=ssx3_rider_metrics_authored_assets();
 struct ssx3_rider_trick_code code;int found=0,e=ssx3_rider_metrics_descriptor(m,assets,&code,0,0,0,0,&found);
 if(e)return e;
 if(found){
  int32_t bonus;e=ssx3_rider_metrics_apply_bonus(m,assets,sound,&code,&bonus);if(e)return e;
  int repeats;e=ssx3_rider_metrics_record_trick(m,&code,&repeats);if(e)return e;
  e=ssx3_rider_metrics_show_trick(m,assets,scripts,&code,(uint8_t)(repeats>0));if(e)return e;
 }
 if(ssx3_native_original_compare_f32(m->trick.score,0.0f)==SSX3_NUM_GREATER){
  m->trick.rotation_primary=m->trick.rotation_secondary=0.0f;m->trick.value_38=-1.0f;
  m->trick.flags[2]=1;m->trick.flags[0]=stance;m->trick.flags[1]=0;
  m->trick.previous_air=m->trick.previous_ground=0;
  m->trick.recent_tricks[0]=m->trick.recent_tricks[1]=m->trick.recent_tricks[2]=0;
 }
 m->chain_deadline=-1.0f;*out=0.0f;return 0;
}
