#include "native_player_manager_frame.h"
#include "native_player_manager_state3_post_effects.h"
#include "native_player_manager_state3_effect_frame.h"
#include "native_sound_gameplay_queries.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include "native_player_lifecycle.h"
#include "native_player_reset.h"
#include "native_player_physics.h"
#include "native_player_surface_danger.h"
#include <errno.h>
#include <string.h>
int ssx3_player_manager_state3_through_sound_danger(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed||!m->constructed)return EINVAL;*completed=0;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(m->state3_post_effects.aborting)return ECANCELED;
 if(m->state3_post_effects.error)return m->state3_post_effects.error;
 if(!m->state3_post_effects.stage)m->state3_post_effects.stage=1;
 if(m->state3_post_effects.stage==1){int done=0;int e=ssx3_player_manager_state3_through_effects(m,&done);
  if(done)m->state3_post_effects.stage=2;
  if(e){if(!(e==EBUSY&&m->state3_course_progress.finish_stage==5&&!m->state3_course_progress.error))m->state3_post_effects.error=e;return e;}if(!done)return EBUSY;}
 while(m->state3_post_effects.index<ssx3_player_manager_frame_count(m)){unsigned i=m->state3_post_effects.index;
  struct ssx3_player *p=ssx3_player_manager_frame_player(m,i);
  if(!ssx3_player_manager_frame_owns(m,i,p)||!m->danger){m->state3_post_effects.error=ENODATA;return ENODATA;}
  if(m->state3_post_effects.stage==2){struct ssx3_native_sound_context *sound=NULL;
   int e=ssx3_player_sound_binding(p,&sound);if(e){m->state3_post_effects.error=e;return e;}
   if(!sound){m->state3_post_effects.error=ENODATA;return ENODATA;}
   struct ssx3_sound_cancel_outcome result={0};m->state3_post_effects.query_active=1;
   e=ssx3_sound_gameplay_query_player_continue(sound,p,&result);
   if(result.completed)m->state3_post_effects.query_active=0;
   if(result.operation_error){m->state3_post_effects.error=result.operation_error;return e?e:result.operation_error;}
   if(result.cleanup_error){m->state3_post_effects.error=result.cleanup_error;return e?e:result.cleanup_error;}
   if(e){if(e!=EBUSY&&e!=EAGAIN)m->state3_post_effects.error=e;return e;}
   if(!result.completed)return EBUSY;m->state3_post_effects.stage=3;
  }
  if(m->state3_post_effects.stage==3){
   int e=ssx3_player_surface_danger(p,m);if(e){m->state3_post_effects.error=e;return e;}
   ++m->state3_post_effects.index;m->state3_post_effects.stage=2;
  }
 }
 memset(&m->state3_post_effects,0,sizeof m->state3_post_effects);*completed=1;return 0;
}
int ssx3_player_manager_state3_through_sound_danger_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 if(!m->state3_post_effects.stage){out->completed=1;return 0;}
 if(!m->state3_post_effects.aborting){m->state3_post_effects.aborting=1;m->state3_post_effects.cancel.operation_error=m->state3_post_effects.error;}
 *out=m->state3_post_effects.cancel;
 if(m->state3_post_effects.query_active){
  if(m->state3_post_effects.index>=ssx3_player_manager_frame_count(m))return EINVAL;
  struct ssx3_player *player=ssx3_player_manager_frame_player(m,m->state3_post_effects.index);
  if(!ssx3_player_manager_frame_owns(m,m->state3_post_effects.index,player))return EINVAL;
  struct ssx3_native_sound_context *sound=NULL;int e=ssx3_player_sound_binding(player,&sound);if(e)return e;if(!sound)return ENODATA;
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_gameplay_query_player_abort_continue(sound,&child);
  if(child.operation_error&&!m->state3_post_effects.cancel.operation_error)m->state3_post_effects.cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!m->state3_post_effects.cancel.cleanup_error)m->state3_post_effects.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=m->state3_post_effects.cancel;return e?e:EBUSY;}m->state3_post_effects.query_active=0;
 }
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_through_effects_abort_continue(m,&child);
  if(child.operation_error&&!m->state3_post_effects.cancel.operation_error)m->state3_post_effects.cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!m->state3_post_effects.cancel.cleanup_error)m->state3_post_effects.cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=m->state3_post_effects.cancel;return e?e:EBUSY;}
 }
 *out=m->state3_post_effects.cancel;out->completed=1;memset(&m->state3_post_effects,0,sizeof m->state3_post_effects);return out->cleanup_error;
}
int ssx3_player_manager_state3_through_sound_danger_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_post_effects.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_through_sound_danger_abort_continue(m,&out);return out.completed&&out.operation_error?out.operation_error:e;
}
