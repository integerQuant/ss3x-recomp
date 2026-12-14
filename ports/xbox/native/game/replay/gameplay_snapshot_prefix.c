#include "replay/gameplay_snapshot_prefix.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_snowfall.h"
#include "grid/grid_surface_effect_snapshot.h"
#include <errno.h>
#include <string.h>
int ssx3_gameplay_snapshot_prefix_write(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f)
{
 if(!g||!g->constructed||!g->surface_effects||!g->snowfall||!f)return EINVAL;
 return ssx3_surface_effect_snapshot_write(g->surface_effects,f);
}
int ssx3_gameplay_snapshot_prefix_prepare(struct ssx3_gameplay_snapshot_prefix *p,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,int *done)
{
 if(!p||!g||!g->constructed||!g->surface_effects||!g->snowfall||!f||!done)return EINVAL;
 *done=0;
 if(p->stage&&(p->game!=g||p->frame!=f))return EBUSY;
 if(p->aborting)return EBUSY;if(p->error)return p->error;
 if(!p->stage){p->game=g;p->frame=f;p->stage=1;}
 if(p->stage==1){int finished=0;int e=ssx3_surface_effect_snapshot_prepare(&p->surface,g->surface_effects,f,&finished);
  if(e){int failure=ssx3_surface_effect_snapshot_error(p->surface);if(failure)p->error=failure;else if(e!=EBUSY&&e!=EAGAIN)p->error=e;return e;}
  if(!finished)return EBUSY;p->stage=2;
 }
 if(p->stage==2){int e=ssx3_gameplay_snowfall_snapshot_restore(g);if(e){p->error=e;return e;}p->stage=3;}
 *done=1;return 0;
}
int ssx3_gameplay_snapshot_prefix_finish(struct ssx3_gameplay_snapshot_prefix *p,int *done)
{
 if(!p||!done)return EINVAL;*done=0;if(p->aborting)return EBUSY;if(p->error)return p->error;if(p->stage!=3||!p->surface)return EINVAL;
 int finished=0;int e=ssx3_surface_effect_snapshot_finish(&p->surface,&finished);
 if(e){int failure=ssx3_surface_effect_snapshot_error(p->surface);if(failure)p->error=failure;else if(e!=EBUSY&&e!=EAGAIN)p->error=e;return e;}
 if(!finished)return EBUSY;memset(p,0,sizeof *p);*done=1;return 0;
}
int ssx3_gameplay_snapshot_prefix_restore(struct ssx3_gameplay_snapshot_prefix *p,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *f,int *done)
{
 if(!done)return EINVAL;*done=0;int prepared=0;int e=ssx3_gameplay_snapshot_prefix_prepare(p,g,f,&prepared);if(e)return e;
 return prepared?ssx3_gameplay_snapshot_prefix_finish(p,done):EBUSY;
}
int ssx3_gameplay_snapshot_prefix_abort_continue(struct ssx3_gameplay_snapshot_prefix *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||!p->stage)return EINVAL;
 if(p->cancel_running)return EBUSY;p->cancel_running=1;
 if(!p->aborting){p->aborting=1;p->cancel.operation_error=p->error;}
 if(p->surface){struct ssx3_sound_cancel_outcome child={0};int error=ssx3_surface_effect_snapshot_abort_continue(&p->surface,&child);
  if(child.operation_error&&!p->cancel.operation_error)p->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!p->cancel.cleanup_error)p->cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){p->cancel_running=0;*out=p->cancel;return error?error:EBUSY;}}
 *out=p->cancel;out->completed=1;memset(p,0,sizeof *p);return out->cleanup_error;
}
int ssx3_gameplay_snapshot_prefix_abort(struct ssx3_gameplay_snapshot_prefix *p)
{struct ssx3_sound_cancel_outcome out={0};int error=ssx3_gameplay_snapshot_prefix_abort_continue(p,&out);return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;}
