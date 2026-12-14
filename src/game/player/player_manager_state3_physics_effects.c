#include "player/player_manager_frame.h"
#include "player/player_manager_state3_physics_effects.h"
#include "player/player_manager_state3_spark_frame.h"
#include "player/player_manager.h"
#include "player/player_owner.h"
#include "player/player_lifecycle.h"
#include "player/player_reset.h"
#include "player/player_effects.h"
#include "player/player_board_trail_frame.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_world.h"
#include "gameplay/gameplay_course_input.h"
#include "services/game_process_context.h"
#include "frontend/first_state_owner.h"
#include "rendering/renderer_owner.h"
#include <errno.h>
#include <string.h>

/* Integration requires the manager to own two independent continuations:
 * struct { unsigned active,phase,index,count; int error; struct ssx3_player *roster[6]; } state3_physics_effects;
 * struct { unsigned stage; int error; } state3_through_physics_effects;
 * Full leaf implementations and corrected anger owner type are prerequisites. */
static int update(struct ssx3_player_manager *m,unsigned phase,struct ssx3_player *p)
{
 struct ssx3_player_reset_services s={0};
 int e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)return e;
 struct ssx3_native_gameplay_state *g=m->gameplay;
 if(!g||!g->world||!g->world->render||!g->process||!g->process->frontend||!s.effects)return ENODATA;
 struct ssx3_render_world *world=g->world->render;
 switch(phase){
 case 0: return ssx3_player_board_trail_update(p,&s.effects->trail,world,&g->process->player);
 case 1: return ssx3_player_speed_boost_update(&p->physics.effects.boost,p,&s.effects->boost,world,&g->process->player);
 case 2: return ssx3_player_air_planes_update(&p->physics.effects.planes,p,&s.effects->air);
 case 3: return ssx3_player_air_update(&p->physics.effects.air,p,(int32_t)m->tick,&s.effects->air);
 case 4: return ssx3_player_anger_update(&p->physics.effects.anger,p,&s.effects->anger,g,g->process->frontend->services);
 case 5: ssx3_player_color_pulse_update(&p->physics.effects.pulse,p,&s.effects->pulse);return 0;
 case 6: return ssx3_player_spray_update(&p->physics.effects.spray,p,s.renderer,s.animations,&s.effects->spray,s.surfaces,&g->splash,&s.effects->splash,&g->process->player);
 case 7: return ssx3_player_forearm_glow_update(&p->physics.effects.glow,p,s.animations,&s.effects->glow,world);
 case 8: return ssx3_player_update_special_effect(p);
 default: return EINVAL;
 }
}
int ssx3_player_manager_state3_physics_effects(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed||!m->constructed)return EINVAL;*completed=0;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(m->state3_physics_effects.error)return m->state3_physics_effects.error;
 if(!m->state3_physics_effects.active){
  unsigned n=0;
  if(m->frame.active){n=m->frame.count;memcpy(m->state3_physics_effects.roster,m->frame.roster,n*sizeof *m->frame.roster);}
  else {int e=ssx3_player_manager_select_update_roster(m,m->state3_physics_effects.roster,&n);if(e)return e;}
  m->state3_physics_effects.count=n;m->state3_physics_effects.active=1;
 }
 while(m->state3_physics_effects.phase<9){
  while(m->state3_physics_effects.index<m->state3_physics_effects.count){
   unsigned i=m->state3_physics_effects.index;struct ssx3_player *p=m->state3_physics_effects.roster[i];
   if(!p||p->manager_owner!=m){m->state3_physics_effects.error=ENODATA;return ENODATA;}
   int e=update(m,m->state3_physics_effects.phase,p);
   if(e){m->state3_physics_effects.error=e;return e;}
   ++m->state3_physics_effects.index;
  }
  m->state3_physics_effects.index=0;++m->state3_physics_effects.phase;
 }
 memset(&m->state3_physics_effects,0,sizeof m->state3_physics_effects);*completed=1;return 0;
}
int ssx3_player_manager_state3_physics_effects_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 struct ssx3_runtime_cancel *c=&m->cancellations.physics;
 ssx3_runtime_cancel_begin(c,m->state3_physics_effects.error);

 memset(&m->state3_physics_effects,0,sizeof m->state3_physics_effects);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_physics_effects_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_physics_effects.active)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_physics_effects_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
int ssx3_player_manager_state3_through_physics_effects(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed||!m->constructed)return EINVAL;*completed=0;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->state3_through_physics_effects.error)return m->state3_through_physics_effects.error;
 if(!m->state3_through_physics_effects.stage)m->state3_through_physics_effects.stage=1;
 if(m->state3_through_physics_effects.stage==1){int done=0;
  int e=ssx3_player_manager_state3_through_spark(m,&done);
  if(done)m->state3_through_physics_effects.stage=2;
  if(e){if(e!=EBUSY)m->state3_through_physics_effects.error=e;return e;}if(!done)return EBUSY;
 }
 int done=0,e=ssx3_player_manager_state3_physics_effects(m,&done);
 if(e){m->state3_through_physics_effects.error=e;return e;}
 if(done){memset(&m->state3_through_physics_effects,0,sizeof m->state3_through_physics_effects);*completed=1;}
 return 0;
}
int ssx3_player_manager_state3_through_physics_effects_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 struct ssx3_runtime_cancel *c=&m->cancellations.through_physics;
 ssx3_runtime_cancel_begin(c,m->state3_through_physics_effects.error);
 if(m->state3_physics_effects.active||m->cancellations.physics.active){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_physics_effects_abort_continue(m,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_through_spark_abort_continue(m,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 memset(&m->state3_through_physics_effects,0,sizeof m->state3_through_physics_effects);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_through_physics_effects_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_through_physics_effects.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_through_physics_effects_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
