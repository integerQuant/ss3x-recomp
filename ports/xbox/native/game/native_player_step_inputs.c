#include "native_player_step.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include "native_process_input.h"
#include "native_control_snapshot.h"
#include "native_player_causal_input.h"
#include <errno.h>
#include <string.h>
int ssx3_player_step_input_cutoff(const struct ssx3_player_manager *m,const struct ssx3_player *p,uint64_t *out)
{
 if(!m||!p||!out)return EINVAL;
 const struct ssx3_player_step *step=&m->state3_pose_frame;
 if(!step->executing||step->stage!=1||m->cancellations.pose.active||m->state3_input.stage!=2||
    m->state3_input.index>=step->count||step->roster[m->state3_input.index]!=p)return EBUSY;
 int e=ssx3_player_step_validate(m);if(e)return e;if(step->time.rate!=90)return ENOTSUP;
 e=ssx3_player_domain_timing_validate(m,step->cutoff_ns,step->deadline_sequence);if(e)return e;
 *out=step->cutoff_ns;return 0;
}
void ssx3_player_step_inputs_release(struct ssx3_player_step *step)
{
 if(!step)return;
 for(unsigned i=0;i<6;i++)ssx3_native_control_snapshot_release(&step->inputs[i].snapshot);
 memset(step->inputs,0,sizeof step->inputs);
}
int ssx3_player_step_inputs_bind(struct ssx3_player_step *step)
{
 if(!step||!step->manager||step!=&step->manager->state3_pose_frame||step->stage||step->executing||step->count>6)return EINVAL;
 for(unsigned i=0;i<6;i++)if(step->inputs[i].snapshot||step->inputs[i].binding)return EBUSY;
 int e=0;
 for(unsigned i=0;i<step->count;i++){
  const struct ssx3_player *p=step->roster[i];if(!p){e=EINVAL;break;}
  const struct ssx3_native_ui_controller *binding=p->input;
  if(!binding||!binding->source)continue;
  if(binding->source_port>=4||binding->device!=ssx3_native_process_input_controller(binding->source,binding->source_port)||
     binding->controls!=ssx3_native_process_input_controls(binding->source,binding->source_port)){e=EINVAL;break;}
  step->inputs[i].binding=binding;step->inputs[i].captured=*binding;
  if(step->time.rate==90&&step->manager->domain_timing.playback)continue;
  e=ssx3_native_process_input_snapshot_borrow(binding->source,&step->inputs[i].snapshot);if(e)break;
 }
 if(e)ssx3_player_step_inputs_release(step);return e;
}
int ssx3_player_step_inputs_validate(const struct ssx3_player_step *step)
{
 if(!step||step->count>6)return EINVAL;
 for(unsigned i=0;i<step->count;i++){
  const struct ssx3_player *p=step->roster[i];if(!p)return EINVAL;
  const struct ssx3_native_ui_controller *binding=p->input;
  if(!step->inputs[i].binding){if(step->inputs[i].snapshot||(binding&&binding->source))return EBUSY;continue;}
  int recorded=step->time.rate==90&&step->manager&&step->manager->domain_timing.playback;
  if(binding!=step->inputs[i].binding||(recorded?!!step->inputs[i].snapshot:!step->inputs[i].snapshot))return EBUSY;
  const struct ssx3_native_ui_controller *saved=&step->inputs[i].captured;
  if(binding->source!=saved->source||binding->source_port!=saved->source_port||binding->device!=saved->device||
     binding->controls!=saved->controls||binding->actions!=saved->actions)return EBUSY;
  if(recorded)continue;
  const struct ssx3_native_game_controls *channels=NULL;
  int e=ssx3_native_process_input_snapshot_view(saved->source,step->inputs[i].snapshot,saved->source_port,&channels);if(e)return e;
 }
 for(unsigned i=step->count;i<6;i++)if(step->inputs[i].binding||step->inputs[i].snapshot)return EBUSY;
 return 0;
}
int ssx3_player_step_input_view_snapshot(const struct ssx3_player_manager *m,const struct ssx3_player *p,struct ssx3_native_ui_controller *out,struct ssx3_native_control_snapshot **snapshot,unsigned *rate)
{
 if(!p||!out||!snapshot||*snapshot||!rate)return EINVAL;
 if(!p->input||!m||!m->state3_pose_frame.stage)return ENOENT;
 if(m->domain_timing.playback)return ENOTSUP;
 const struct ssx3_player_step *step=&m->state3_pose_frame;
 if(!step->executing||step->stage!=1||m->cancellations.pose.active||m->state3_input.stage!=2||
    m->state3_input.index>=step->count||step->roster[m->state3_input.index]!=p)return EBUSY;
 int e=ssx3_player_step_validate(m);if(e)return e;
 if(!p->input->source){
  if(step->time.rate!=90)return ENOENT;
  e=ssx3_player_causal_input_view((struct ssx3_player_manager *)m,(struct ssx3_player *)p,step->cutoff_ns,out);
  if(!e)*rate=90;return e;
 }
 unsigned i=m->state3_input.index;
 *out=step->inputs[i].captured;out->controls=NULL;
 e=ssx3_native_process_input_snapshot_view(out->source,step->inputs[i].snapshot,out->source_port,&out->controls);
 if(!e){*snapshot=step->inputs[i].snapshot;*rate=step->time.rate;}return e;
}
int ssx3_player_step_input_view(const struct ssx3_player_manager *m,const struct ssx3_player *p,struct ssx3_native_ui_controller *out)
{struct ssx3_native_control_snapshot *snapshot=NULL;unsigned rate;return ssx3_player_step_input_view_snapshot(m,p,out,&snapshot,&rate);}
