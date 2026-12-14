#include "player/player_manager_frame.h"
#include "player/player_manager_state3_spark_frame.h"
#include "player/player_manager_state3_wake_frame.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "player/player_effects.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_world.h"
#include "services/game_process_context.h"
#include "frontend/first_state_owner.h"
#include "rendering/renderer_owner.h"
#include <errno.h>
#include <string.h>
int ssx3_player_manager_state3_through_spark(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed||!m->constructed)return EINVAL;*completed=0;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->state3_spark_frame.error)return m->state3_spark_frame.error;
 if(!m->state3_spark_frame.stage)m->state3_spark_frame.stage=1;
 if(m->state3_spark_frame.stage==1){int done=0;int e=ssx3_player_manager_state3_through_wake(m,&done);
  if(done)m->state3_spark_frame.stage=2;if(e){if(e!=EBUSY)m->state3_spark_frame.error=e;return e;}if(!done)return EBUSY;}
 while(m->state3_spark_frame.index<ssx3_player_manager_frame_count(m)){unsigned i=m->state3_spark_frame.index;struct ssx3_player *p=ssx3_player_manager_frame_player(m,i);
  struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);
  struct ssx3_native_gameplay_state *g=m->gameplay;
  if(!e&&(!ssx3_player_manager_frame_owns(m,i,p)||!g||!g->world||!g->world->render||!g->process||!g->process->frontend||!g->process->frontend->game_loop||!s.effects))e=ENODATA;
  if(!e)e=ssx3_player_spark_update(&p->physics.effects.spark,p,&s.effects->spark,g->world->render,
   g->process->frontend->game_loop,s.surfaces,&g->world->render->player_effects);
  if(e){m->state3_spark_frame.error=e;return e;}++m->state3_spark_frame.index;
 }
 memset(&m->state3_spark_frame,0,sizeof m->state3_spark_frame);*completed=1;return 0;
}
int ssx3_player_manager_state3_through_spark_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 struct ssx3_runtime_cancel *c=&m->cancellations.spark;
 ssx3_runtime_cancel_begin(c,m->state3_spark_frame.error);
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_through_wake_abort_continue(m,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 memset(&m->state3_spark_frame,0,sizeof m->state3_spark_frame);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_through_spark_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_spark_frame.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_through_spark_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
