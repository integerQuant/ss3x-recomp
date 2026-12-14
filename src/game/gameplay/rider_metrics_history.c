#include "gameplay/rider_metrics_history.h"
#include "gameplay/rider_metrics.h"
#include <errno.h>
int ssx3_rider_metrics_record_trick(struct ssx3_rider_metrics *m,
 const struct ssx3_rider_trick_code *code,int *count)
{
 if(!m||!code||!count)return EINVAL;
 const struct ssx3_rider_trick_state *t=&m->trick;
 *count=0;
 if(t->flags[2]||t->air_state||t->mode_68||t->value_74||t->ground_state)return 0;
 if((code->second&0x3f800u)!=0x800u&&(code->first&0xfc00000u)!=0x400000u)
  for(unsigned i=0;i<10;i++)
   if(m->history[i].first==code->first&&m->history[i].second==code->second)++*count;
 m->history[m->history_cursor]=*code;
 m->history_cursor=(m->history_cursor+1u)%10u;
 return 0;
}
