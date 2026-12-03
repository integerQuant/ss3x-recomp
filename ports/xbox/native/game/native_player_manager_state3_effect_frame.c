#include "native_player_manager_frame.h"
#include "native_player_manager_state3_effect_frame.h"
#include "native_player_manager_state3_course_progress.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include "native_player_reset.h"
#include "native_player_effect_process.h"
#include "native_player_effect_vectors.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_world.h"
#include "native_gameplay_course.h"
#include "native_renderer_owner.h"
#include <errno.h>
#include <string.h>
int ssx3_player_manager_state3_through_effects(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed||!m->constructed)return EINVAL;*completed=0;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(m->state3_effect_frame.error)return m->state3_effect_frame.error;
 if(!m->state3_effect_frame.stage)m->state3_effect_frame.stage=1;
 if(m->state3_effect_frame.stage==1){int done=0;int e=ssx3_player_manager_state3_course_progress_prefix(m,&done);
  if(done)m->state3_effect_frame.stage=2;if(e){if(!(e==EBUSY&&m->state3_course_progress.finish_stage==5&&!m->state3_course_progress.error))m->state3_effect_frame.error=e;return e;}if(!done)return EBUSY;}
 while(m->state3_effect_frame.index<ssx3_player_manager_frame_count(m)){unsigned i=m->state3_effect_frame.index;
  struct ssx3_player *p=ssx3_player_manager_frame_player(m,i);struct ssx3_native_gameplay_state *g=m->gameplay;
  if(!ssx3_player_manager_frame_owns(m,i,p)||!g||!g->world||!g->world->render){m->state3_effect_frame.error=ENODATA;return ENODATA;}
  struct ssx3_native_grid_actor *actor=&g->world->parent.grid;
  if(p->surface_patch_key!=-1){
   /* DF700 scans the live 2FCDE4 course-section table. The World AI-path
    * loader borrows the same identifiers only while that loader is bound;
    * its optional borrow is not this process/course owner. */
   if(!g->course||g->course->world!=g->world){m->state3_effect_frame.error=ENODATA;return ENODATA;}
   int32_t id=(uint8_t)p->surface_patch_key;unsigned n=0;
   while(n<50&&g->course->mapping.section_by_name[n]!=id)++n;p->surface_kind=(int32_t)n;
  }
  int native=0;int e=ssx3_player_effect_update(&g->world->render->player_effects,p,
   g->world->render->renderer,actor,g->course&&g->course->world==g->world?&g->course->mapping:NULL,&native);
  if(e||native){m->state3_effect_frame.error=e?e:native;return m->state3_effect_frame.error;}
  ssx3_player_effect_vectors_reset(&p->physics.effect_vectors);
  ++m->state3_effect_frame.index;
 }
 memset(&m->state3_effect_frame,0,sizeof m->state3_effect_frame);*completed=1;return 0;
}
int ssx3_player_manager_state3_through_effects_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_effect_frame.stage)return EINVAL;int first=m->state3_effect_frame.error;
 if(m->state3_course_progress.stage){int e=ssx3_player_manager_state3_course_progress_abort(m);if(m->state3_course_progress.stage)return e?e:EBUSY;if(e&&!first)first=e;}
 memset(&m->state3_effect_frame,0,sizeof m->state3_effect_frame);return first;
}
