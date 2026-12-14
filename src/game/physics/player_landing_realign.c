#include "physics/player_landing_realign.h"
#include "player/player_owner.h"
#include "rendering/renderer_owner.h"
#include "services/renderer_numeric.h"
#include "player/animation_pose_math.h"
#include "frontend/menu_animation_owner.h"
#include "player/player_animation_ops.h"
#include <errno.h>
#include <string.h>
int ssx3_player_landing_realign(struct ssx3_player *p,const struct ssx3_render_world *w)
{
 if(!p||!w)return EINVAL;
 uint32_t kind=p->reset.value_390;
 int must_flip=(kind==2&&!p->current_stance)||(kind!=2&&p->current_stance);
 if(must_flip){
  float axis[4]={p->transform[8],p->transform[9],p->transform[10],0.0f};
  ssx3_animation_quaternion_product(p->orientation,axis,p->orientation);
  int e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);if(e)return e;
  e=ssx3_player_toggle_stance(p,w);if(e)return e;
 }
 if(kind==1||kind==2)return 0;
 float angle=kind==4?0x1.921fb6p+0f:-0x1.921fb6p+0f;
 float axis[4];memcpy(axis,p->transform+8,sizeof axis);
 int e=ssx3_player_turn_axis(p,w,axis,angle);if(e)return e;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 e=ssx3_player_script_animation_turn(a,angle,w->unit_axes[2],w->homogeneous_origin);if(e)return e;
 return ssx3_player_animation_future_turn(a,angle,w->unit_axes[2],w->homogeneous_origin);
}
