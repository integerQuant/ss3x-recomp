#include "replay/player_replay.h"
#include "replay/player_replay_prefix.h"
#include "replay/player_replay_aux.h"
#include "replay/player_replay_hints.h"
#include "replay/player_replay_submodes.h"
#include "replay/player_replay_track.h"
#include "player/player_owner.h"
#include "player/player_lifecycle.h"
#include "player/player_manager.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_world.h"
#include "rendering/renderer_internal.h"
#include "replay/replay_frames.h"
#include <errno.h>
#include <stdio.h>

static int owner(struct ssx3_player *p,struct ssx3_gameplay_world *w,struct ssx3_replay_frame *f,int write)
{
 if(!p||!w||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 struct ssx3_player_script *s=NULL;int e=ssx3_player_script_owned(p,&s);if(e)return e;
 if(!p->manager_owner||!p->manager_owner->gameplay||p->manager_owner->gameplay->players!=p->manager_owner||p->manager_owner->gameplay->world!=w)return ENODATA;
 if(!w->constructing||!w->parent.constructed||!w->render||p->load_state!=7||!p->physics.constructed)return ENODATA;
 return w->closing||((!write||p->manager_owner->gameplay->schedule.checkpoint_writer!=f)&&ssx3_player_impact_pending(&p->impact_publication))?EBUSY:0;
}
int ssx3_player_replay_write(struct ssx3_player *p,struct ssx3_gameplay_world *w,struct ssx3_replay_frame *f)
{
 int e;const char *stage;
#define PLAYER_STEP(label,call) do {stage=label;e=(call);if(e)goto failed;} while(0)
 PLAYER_STEP("owner",owner(p,w,f,1));PLAYER_STEP("prefix",ssx3_player_replay_prefix_write(p,f));
 PLAYER_STEP("aux",ssx3_player_replay_aux_write(f,p));PLAYER_STEP("hints",ssx3_player_replay_hints_write(p,w,f));
 PLAYER_STEP("submodes",ssx3_player_replay_submodes_write(f,p));PLAYER_STEP("track",ssx3_player_replay_track_write(p,f));
#undef PLAYER_STEP
 return 0;
failed:
 fprintf(stderr,"REPLAY_PLAYER_FAILURE stage=%s error=%d bytes=%u player=%p selection=%d load=%d physics=%u\n",stage,e,f?f->bytes:0,(void *)p,p?p->selection_index:-1,p?p->load_state:-1,p?p->physics.constructed:0);return e;
}
int ssx3_player_replay_restore(struct ssx3_player *p,struct ssx3_gameplay_world *w,struct ssx3_replay_frame *f,struct ssx3_renderer *r,const struct ssx3_player_effects_process *process)
{
 int e=owner(p,w,f,0);if(e)return e;
 if(!r||!r->owner||r->owner->world!=w->render||process!=&w->render->player_effects_tuning)return EINVAL;
 e=ssx3_player_replay_prefix_restore(p,f);if(e)return e;
 e=ssx3_player_replay_aux_read(f,p);if(e)return e;
 e=ssx3_player_replay_hints_restore(p,w,f);if(e)return e;
 e=ssx3_player_replay_submodes_read(f,p,r,process);if(e)return e;
 e=ssx3_player_replay_track_restore(p,f);if(e)return e;
 return ssx3_player_replay_finish_restore(p);
}
