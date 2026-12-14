#include "physics/player_physics_frame.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "physics/player_board_frame.h"
#include "physics/player_air_physics.h"
#include "physics/player_ground_physics_frame.h"
#include "physics/player_mode4_contact.h"
#include "physics/player_wall_contact.h"
#include "player/player_bounds.h"
#include "rendering/renderer_owner.h"
#include <errno.h>
#include <stdio.h>
int ssx3_player_physics_first_phase(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s)return EINVAL;
 if((uint32_t)p->physics.mode>5u)return 0;
 switch(p->physics.mode){
 case 0:return ssx3_player_ground_physics_first(p,s);
 case 1:return ssx3_player_air_physics_first(p,s);
 case 2:return ssx3_player_board_first_phase(p,s);
 case 3:
  if(!s->render_world)return ENODATA;
  return ssx3_player_update_transform(p,s->render_world->normalization_refinement,s->render_world->normalization_half);
 case 4:return ssx3_player_mode4_first_frame(p,s);
 case 5:return ssx3_player_wall_frame(p,s);
 default:return ENOTSUP;
 }
}
int ssx3_player_physics_second_phase(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s)return EINVAL;
 if((uint32_t)p->physics.mode>5u)return 0;
 int32_t mode=p->physics.mode,submode=p->physics.submode;int e=0;
 const char *owner="dispatch";
 switch(mode){
 case 0:owner="ground";e=ssx3_player_ground_physics_second(p,s);break;
 case 1:owner="air";e=ssx3_player_air_physics_second(p,s);break;
 case 2:owner="board";e=ssx3_player_board_second_phase(p,s);break;
 case 3:return 0;
 case 4:owner="mode4";e=ssx3_player_mode4_second_frame(p,s);break;
 case 5:
  ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);return 0;
 default:e=ENOTSUP;break;
 }
 if(e)fprintf(stderr,"PLAYER_PHYSICS_SECOND_FAILURE owner=%s error=%d selection=%d mode=%d/%d submode=%d/%d\n",owner,e,p->selection_index,mode,p->physics.mode,submode,p->physics.submode);
 return e;
}
