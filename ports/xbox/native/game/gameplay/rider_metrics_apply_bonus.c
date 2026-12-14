#include "gameplay/rider_metrics_apply_bonus.h"
#include "gameplay/rider_metrics.h"
#include "player/player_owner.h"
#include "gameplay/rider_metrics_assets.h"
#include "gameplay/rider_metrics_bonus.h"
#include "gameplay/rider_metrics_hud_number.h"
#include "player/player_metric_speech.h"
#include "services/renderer_numeric.h"
#include <errno.h>
int ssx3_rider_metrics_apply_bonus(struct ssx3_rider_metrics *m,
 const struct ssx3_rider_metrics_assets *assets,struct ssx3_native_sound_context *sound,
 struct ssx3_rider_trick_code *code,int32_t *bonus)
{
 if(!m||!m->player||!assets||!code||!bonus)return EINVAL;
 struct ssx3_rider_trick_code matched=*code;
 int32_t amount=ssx3_rider_metrics_match_bonus(assets,&matched);
 *code=matched;*bonus=amount;
 if(amount>0){
  float value=ssx3_native_original_i32_f32(amount);
  m->trick.score=ssx3_native_original_mul_add_f32(value,0x1.a36e2ep-14f,m->trick.score);
  int32_t slot;
  int error=ssx3_rider_metrics_hud_number(m,50,amount,1.5f,0,&slot);
  if(error)return error;
  return ssx3_player_metric_bonus_speech(sound,m->player);
 }
 return 0;
}
