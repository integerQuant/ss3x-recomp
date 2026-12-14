#include "scripts/player/velocity.h"
#include "player/state/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
int ssx3_player_script_finish_velocity(struct ssx3_player *p,const float before[4],const float after[4],float elapsed)
{
 if(!p||!before||!after)return EINVAL;
 if(p->effect_flag_aac)ssx3_native_sse_sub4(p->velocity,after,before);
 if(ssx3_native_original_compare_f32(elapsed,0.0f)==SSX3_NUM_GREATER)
  for(unsigned i=0;i<3;i++)p->velocity[i]=ssx3_native_original_div_f32(p->velocity[i],elapsed);
 return 0;
}
