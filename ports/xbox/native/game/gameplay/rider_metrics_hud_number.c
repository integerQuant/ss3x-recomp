#include "gameplay/rider_metrics_hud_number.h"
#include "gameplay/rider_metrics.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

static int hud_slot(struct ssx3_rider_metrics *m,int32_t kind,int32_t *slot)
{
 if(!m||!slot)return EINVAL;
 if(!m->hud){*slot=-1;return 0;}
 int32_t index = kind;
 if (kind >= 34) {
  index = -1;
  float best = 1.0f;
  for (size_t i = 35; i < m->hud_count; ++i) {
   struct ssx3_rider_hud_effect *e = &m->hud[i];
   if (e->kind == 52) { index = (int32_t)i; break; }
   float ratio = ssx3_native_original_div_f32(e->elapsed, e->duration);
   if (ssx3_native_original_compare_f32(ratio, best) == SSX3_NUM_LESS) {
    best = ratio; index = (int32_t)i;
   }
  }
 }
 /* Source would write out of backing for -1; this owner cannot admit it. */
 if (index < 0 || (size_t)index >= m->hud_count) return ERANGE;
 *slot=index;return 0;
}
int ssx3_rider_metrics_hud_number(struct ssx3_rider_metrics *m,int32_t kind,
 int32_t value,float duration,int32_t subject,int32_t *slot)
{
 int32_t index;int error=hud_slot(m,kind,&index);if(error)return error;
 if(!slot)return EINVAL;if(index<0){*slot=index;return 0;}
 struct ssx3_rider_hud_effect *e = &m->hud[index];
 int n = snprintf(e->text, sizeof e->text, "%d", value);
 if (n < 0 || (size_t)n >= sizeof e->text) return EOVERFLOW;
 e->value = value; e->kind = kind; e->duration = duration;
 e->elapsed = 0.0f; e->timing_initialized=1; e->subject = subject;
 *slot = index;
 return 0;
}

/*32DC0/31FF0 retain the effect's index and write subject, clearing value. */
int ssx3_rider_metrics_hud_text(struct ssx3_rider_metrics *m,int32_t kind,
 const char *text,float duration,int32_t subject,int32_t *slot)
{
 if(!slot)return EINVAL;
 int32_t index;int error=hud_slot(m,kind,&index);if(error)return error;
 if(index<0){*slot=index;return 0;}
 struct ssx3_rider_hud_effect *e=&m->hud[index];
 size_t n=text?strlen(text):0;if(n>=sizeof e->text)return EOVERFLOW;
 if(n)memcpy(e->text,text,n);e->text[n]=0;
 e->kind=kind;e->duration=duration;e->elapsed=0.0f;e->timing_initialized=1;e->subject=subject;e->value=0;*slot=index;return 0;
}
int ssx3_rider_metrics_wrong_way(struct ssx3_rider_metrics *m)
{int32_t slot;return ssx3_rider_metrics_hud_text(m,51,"Wrong Way!",1.5f,0,&slot);}

/* 320B0 updates an existing direct cHUDFX slot. Value stays the same
 * integer payload as 32020; the distinct float input sets negative elapsed. */
int ssx3_rider_hud_effect_progress(struct ssx3_rider_hud_effect *effect,int32_t kind,
 int32_t value,float progress,int32_t subject)
{
 if(!effect)return EINVAL;
 int n=snprintf(effect->text,sizeof effect->text,"%d",value);
 if(n<0||(size_t)n>=sizeof effect->text)return EOVERFLOW;
 effect->value=value;effect->elapsed=ssx3_native_original_mul_f32(progress,-1.0f);
 effect->kind=kind;effect->duration=-1.0f;effect->timing_initialized=1;effect->subject=subject;return 0;
}
