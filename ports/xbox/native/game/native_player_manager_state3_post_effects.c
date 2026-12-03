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
   int consumed=0;m->state3_post_effects.query_active=1;
   e=ssx3_sound_gameplay_query_player(sound,p,&consumed);
   if(consumed&&!e){m->state3_post_effects.query_active=0;m->state3_post_effects.stage=3;}
   if(e){if(e!=EBUSY||consumed)m->state3_post_effects.error=e;return e;}if(!consumed)return EBUSY;
  }
  if(m->state3_post_effects.stage==3){
   int e=ssx3_player_surface_danger(p,m);if(e){m->state3_post_effects.error=e;return e;}
   ++m->state3_post_effects.index;m->state3_post_effects.stage=2;
  }
 }
 memset(&m->state3_post_effects,0,sizeof m->state3_post_effects);*completed=1;return 0;
}
int ssx3_player_manager_state3_through_sound_danger_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_post_effects.stage)return EINVAL;int first=m->state3_post_effects.error;
 if(m->state3_post_effects.query_active&&m->state3_post_effects.index<ssx3_player_manager_frame_count(m)){
  struct ssx3_native_sound_context *sound=NULL;int e=ssx3_player_sound_binding(ssx3_player_manager_frame_player(m,m->state3_post_effects.index),&sound);
  if(!e&&sound)e=ssx3_sound_gameplay_query_player_abort(sound);
  if(e==EBUSY)return e;if(e&&!first)first=e;
 }
 if(m->state3_effect_frame.stage){int e=ssx3_player_manager_state3_through_effects_abort(m);if(m->state3_effect_frame.stage)return e?e:EBUSY;if(e&&!first)first=e;}
 memset(&m->state3_post_effects,0,sizeof m->state3_post_effects);return first;
}
