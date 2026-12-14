#include "gameplay/metrics/metrics.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
enum {HUD_INACTIVE=52,HUD_COUNT=44,HUD_DYNAMIC_FIRST=35,HUD_DIRECT_COUNT=34};
void ssx3_rider_metrics_clear_hud(struct ssx3_rider_metrics *m)
{for(size_t i=0;i<m->hud_count;i++)m->hud[i].kind=HUD_INACTIVE;}
int ssx3_rider_metrics_clear_hud_kind(struct ssx3_rider_metrics *m,int32_t kind)
{
 if(!m||kind<0)return EINVAL;
 if(!m->hud)return 0;
 if(kind<HUD_DIRECT_COUNT){m->hud[kind].kind=HUD_INACTIVE;return 0;}
 for(size_t i=HUD_DYNAMIC_FIRST;i<m->hud_count;i++)
  if(m->hud[i].kind==kind)m->hud[i].kind=HUD_INACTIVE;
 return 0;
}
int ssx3_rider_metrics_has_hud_kind(struct ssx3_rider_metrics *m,unsigned kind,int *out)
{
 if(!m||!out||kind>=64)return EINVAL;
 if(!m->hud){*out=0;return 0;}
 if(m->effects_dirty){
  /* Real activation producers admit their kind once; ordinary cache reads
   * use the owned records directly. Construction writes only INACTIVE. */
  for(size_t i=0;i<m->hud_count;i++){
   unsigned active=(unsigned)m->hud[i].kind;
   if(active!=HUD_INACTIVE)m->active_effects[active>>5]|=UINT32_C(1)<<(active&31u);
  }
  m->effects_dirty=0;
 }
 *out=(m->active_effects[kind>>5]&(UINT32_C(1)<<(kind&31u)))!=0;return 0;
}
void ssx3_rider_metrics_clear_trick(struct ssx3_rider_metrics *m)
{
 struct ssx3_rider_trick_state *t=&m->trick;
 t->flags[0]=t->flags[1]=t->flags[2]=0;
 t->previous_air=t->previous_ground=t->air_state=t->ground_state=0;
 t->score=0.0f;t->multiplier=1.0f;t->chain_score=0.0f;
 t->air_time=t->ground_time=t->secondary_time=-1.0f;
 t->rotation_primary=t->rotation_secondary=0.0f;
 t->value_34=0.0f;t->value_38=-1.0f;t->value_3c=t->value_40=0.0f;
 t->value_44=t->value_48=t->value_4c=t->value_50=0;t->flag_54=0;
 t->recent_tricks[0]=t->recent_tricks[1]=t->recent_tricks[2]=0;
 t->value_64=-1.0f;t->mode_68=0;t->value_6c=0;t->value_70=-1.0f;
 t->value_74=t->value_78=t->bonus_score=0;
 t->value_80=t->value_84=t->value_88=t->value_8c=t->value_90=0;
}
void ssx3_rider_metrics_clear_chain(struct ssx3_rider_metrics *m)
{
 (void)ssx3_rider_metrics_clear_hud_kind(m,3);
 m->chain_count=0;m->chain_bonus=0;m->chain_deadline=-1.0f;
}
void ssx3_rider_metrics_reset(struct ssx3_rider_metrics *m)
{
 /* 32180,32B10,32200,34750,35290. These are native typed fields;
  * original offsets describe evidence rather than an executable layout. */
 ssx3_game_result_initialize(&m->statistics,m->live_score);
 ssx3_rider_metrics_clear_hud(m);
 memset(m->history,0,sizeof m->history);m->history_cursor=0;
 ssx3_rider_metrics_clear_trick(m);
 ssx3_rider_metrics_clear_chain(m);
 m->filtered_speed=0.0f;m->active_effects[0]=m->active_effects[1]=0;
 m->effects_dirty=1;
}
int ssx3_rider_metrics_create(struct ssx3_rider_metrics **out)
{
 if(!out||*out)return EINVAL;
 struct ssx3_rider_metrics *m=malloc(sizeof *m);if(!m)return ENOMEM;
 m->player=NULL;m->hud=NULL;m->hud_count=0;m->score_scale=1.0f;m->live_score=0;
 ssx3_rider_metrics_reset(m);*out=m;return 0;
}
int ssx3_rider_metrics_bind(struct ssx3_rider_metrics *m,struct ssx3_player *p,int32_t human)
{
 if(!m||!p)return EINVAL;
 if(m->player||m->hud)return EBUSY;
 m->player=p;
 if(human>=0){
  struct ssx3_rider_hud_effect *hud=malloc(HUD_COUNT*sizeof *hud);
  if(!hud)return ENOMEM;
  for(size_t i=0;i<HUD_COUNT;i++){hud[i].kind=HUD_INACTIVE;hud[i].index=(int32_t)i;hud[i].elapsed=0.0f;hud[i].duration=1.0f;hud[i].timing_initialized=1;}
  m->hud=hud;m->hud_count=HUD_COUNT;
 }
 return 0;
}
void ssx3_rider_metrics_destroy(struct ssx3_rider_metrics **owner)
{
 if(!owner||!*owner)return;
 struct ssx3_rider_metrics *m=*owner;
 /* 32100 precedes Player20C01's owner free. The enclosing Player stop joins
  * all statistics/HUD readers before destroying this owner. */
 free(m->hud);free(m);*owner=NULL;
}
void ssx3_rider_metrics_set_score(struct ssx3_rider_metrics *m,int32_t score)
{
 uint32_t previous,current,total;
 memcpy(&previous,&m->live_score,sizeof previous);memcpy(&current,&score,sizeof current);
 memcpy(&total,&m->statistics.total_score,sizeof total);
 total+=current-previous;
 m->live_score=score;memcpy(&m->statistics.total_score,&total,sizeof total);
}
void ssx3_rider_hud_effect_tick(struct ssx3_rider_hud_effect *effect)
{
 if(effect->kind==HUD_INACTIVE)return;
 uint32_t duration;memcpy(&duration,&effect->duration,sizeof duration);
 if(duration==UINT32_C(0xbf800000))return;
 effect->elapsed=ssx3_native_original_add_f32(effect->elapsed,0x1.111112p-6f);
 /* FNSTSW tests C0 only: unordered also declines expiry. */
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(effect->elapsed,effect->duration);
 if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER)
  effect->kind=HUD_INACTIVE;
}
