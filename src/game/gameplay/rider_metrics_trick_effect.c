#include "gameplay/rider_metrics_trick_effect.h"
#include "gameplay/rider_metrics.h"
#include "gameplay/rider_metrics_assets.h"
#include "scripts/wscript_process.h"
#include <errno.h>
#include <string.h>
int ssx3_rider_metrics_show_trick(struct ssx3_rider_metrics *m,
 const struct ssx3_rider_metrics_assets *assets,struct ssx3_wscript_process *scripts,
 const struct ssx3_rider_trick_code *code,uint8_t repeated)
{
 if(!m||!assets||!scripts||!code)return EINVAL;
 char text[256];int error=ssx3_rider_metrics_format_trick(assets,code,text,sizeof text);
 if(error)return error;
 if(m->hud){
  struct ssx3_rider_hud_effect *e=&m->hud[0];size_t n=strlen(text);
  if(n>=sizeof e->text)return EOVERFLOW;
  memcpy(e->text,text,n+1);e->kind=0;e->duration=3.0f;
  e->elapsed=0.0f;e->timing_initialized=1;e->subject=repeated;e->value=0;
 }
 return ssx3_wscript_process_enqueue_trick(scripts,code);
}
