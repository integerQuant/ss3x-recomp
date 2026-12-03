#include "native_gameplay_snapshot_prefix.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_snowfall.h"
#include "native_grid_surface_effect_snapshot.h"
#include <errno.h>
#include <string.h>
int ssx3_gameplay_snapshot_prefix_write(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f)
{
 if(!g||!g->constructed||!g->surface_effects||!g->snowfall||!f)return EINVAL;
 return ssx3_surface_effect_snapshot_write(g->surface_effects,f);
}
int ssx3_gameplay_snapshot_prefix_restore(struct ssx3_gameplay_snapshot_prefix *p,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,int *done)
{
 if(!p||!g||!g->constructed||!g->surface_effects||!g->snowfall||!f||!done)return EINVAL;
 *done=0;
 if(p->stage&&(p->game!=g||p->frame!=f))return EBUSY;
 if(p->error)return p->error;
 if(!p->stage){p->game=g;p->frame=f;p->stage=1;}
 if(p->stage==1){int finished=0;int e=ssx3_surface_effect_snapshot_restore(&p->surface,g->surface_effects,f,&finished);
  if(e){int failure=ssx3_surface_effect_snapshot_error(p->surface);if(failure)p->error=failure;else if(e!=EBUSY&&e!=EAGAIN)p->error=e;return e;}
  if(!finished)return EBUSY;p->stage=2;
 }
 if(p->stage==2){int e=ssx3_gameplay_snowfall_snapshot_restore(g);if(e){p->error=e;return e;}p->stage=3;}
 memset(p,0,sizeof *p);*done=1;return 0;
}
int ssx3_gameplay_snapshot_prefix_abort(struct ssx3_gameplay_snapshot_prefix *p)
{
 if(!p||!p->stage)return EINVAL;
 if(p->surface){int e=ssx3_surface_effect_snapshot_abort(&p->surface);if(p->surface)return e?e:EBUSY;if(e&&!p->error)p->error=e;}
 int e=p->error;memset(p,0,sizeof *p);return e;
}
