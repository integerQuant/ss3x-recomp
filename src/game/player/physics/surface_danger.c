#include "player/physics/surface_danger.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include <errno.h>
static int surface_mode(const struct ssx3_player *p)
{return p->physics.mode==0||(p->physics.mode==2&&p->physics.board.state==0);}
int ssx3_player_surface_danger(struct ssx3_player *p,const struct ssx3_player_manager *m)
{
 if(!p||!m||!m->danger||!m->gameplay||!m->gameplay->process)return EINVAL;
 const struct ssx3_player_process *t=&m->gameplay->process->player;
 int surface=surface_mode(p);
 if(surface){
  double y=ssx3_native_pc24_mul_pair_extended(p->surface_normal[1],p->surface_normal[1]);
  double x=ssx3_native_pc24_mul_pair_extended(p->surface_normal[0],p->surface_normal[0]);
  float sum=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(y,x));
  float horizontal=ssx3_native_original_sqrt_f32(sum);
  float target=ssx3_action_atan2(horizontal,p->surface_normal[2]);
  float delta=ssx3_native_original_sub_f32(target,p->surface_angle_610);
  if(ssx3_native_original_compare_f32(delta,0x1.921fb6p+1f)==SSX3_NUM_GREATER)
   delta=ssx3_native_original_sub_f32(delta,0x1.921fb6p+2f);
  else if(ssx3_native_original_compare_f32(delta,-0x1.921fb6p+1f)==SSX3_NUM_LESS)
   delta=ssx3_native_original_add_f32(delta,0x1.921fb6p+2f);
  p->surface_angle_610=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(t->danger_surface_blend,delta),p->surface_angle_610);
 }
 if(p->selection_index<0||p->selection_index>=6)return ERANGE;
 uint32_t old=p->reset.value_60c,value=m->danger->group_state[p->selection_index];
 if(!value&&surface){ /*1F720 includes the positive equality branch. */
  double limit=ssx3_native_pc24_mul_pair_extended(t->danger_surface_degrees,0x1.1df46ap-6f);
  enum ssx3_numeric_order c=ssx3_native_pc24_compare_registers(limit,ssx3_native_pc24_load_extended(p->surface_angle_610));
  int steep=c==SSX3_NUM_LESS||c==SSX3_NUM_EQUAL;
  if(!steep){limit=ssx3_native_pc24_mul_pair_extended(t->danger_surface_degrees,-0x1.1df46ap-6f);
   steep=ssx3_native_pc24_compare_registers(limit,ssx3_native_pc24_load_extended(p->surface_angle_610))==SSX3_NUM_GREATER;}
  if(steep)value=1;
 }
 p->reset.value_60c=value;
 if(old!=value&&!p->metrics)return ENODATA; /*32800 returns0 without mutation. */
 return 0;
}
