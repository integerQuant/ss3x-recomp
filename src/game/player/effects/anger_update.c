#include "player/effects/anger.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "player/state/reset.h"
#include "physics/triggers/proximity.h"
#include "player/state/channels.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/view.h"
#include "replay/replay_owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include "player/effects/anger_scales.inc"

static int32_t advance(int32_t value,int32_t divisor)
{
 uint32_t bits=(uint32_t)value+1u;int32_t next;memcpy(&next,&bits,sizeof next);
 return next%divisor;
}
/*12E1D0: retained real camera targets and saved-profile relationship. */
int ssx3_player_anger_update(struct ssx3_player_anger *anger,const struct ssx3_player *p,
 const struct ssx3_player_anger_tuning *t,const struct ssx3_native_gameplay_state *g,
 struct ssx3_game_services_owner *services)
{
 if(!anger||!p||!t)return EINVAL;
 if(p->view_icon_class)return 0;
 if(!anger->views||!g||!g->process||!g->players||!g->views||!g->replay||!services)return ENODATA;
 if(g->views->camera_count>2)return ERANGE;
 for(unsigned i=0;i<g->views->camera_count;i++){
  const struct ssx3_game_view *view=g->views->owned_views[i];
  if(!view||!view->controller||!view->controller->chase)return ENODATA;
  const struct ssx3_player *target=view->controller->chase->calculation.target.player;
  if(!target)continue;
  struct ssx3_player_anger_view *v=&anger->views[i];
  if(p->effect_owner_active||(g->replay->state!=0&&g->replay->state<10)){v->intensity=0.0f;return 0;}
  int e=ssx3_native_game_process_relationship_get(g->process);if(e)return e;
  struct ssx3_player_reset_services inputs={0};
  e=ssx3_player_manager_course_reset_inputs(g->players,&inputs);if(e)return e;
  int level=0;e=ssx3_player_proximity_relationship(&inputs,(unsigned)p->selection_index,
                                               (unsigned)target->selection_index,&level);if(e)return e;
  int32_t old=v->level;v->level=level;
  unsigned palette=level<2?0:level<3?1:level<4?2:3;
  memcpy(v->color,t->colors[palette],sizeof v->color);
  v->intensity=ssx3_player_channel_approach(v->intensity,level<2?0.0f:1.0f,
                                         level<2?0x1.111112p-4f:0x1.99999cp-4f);
  v->color[0]=ssx3_native_original_mul_f32(v->intensity,0.8f);
  if(v->animation[0]>0||old!=level)v->animation[0]=advance(v->animation[0],41);
  if(v->animation[1]>0||(level>3&&v->animation[0]==0))v->animation[1]=advance(v->animation[1],31);
  if(v->animation[2]>0||old<level){
   if(old<level)v->animation[2]=0;
   v->animation[2]=advance(v->animation[2],24);
   if(v->animation[0]>0||v->animation[1]>0)v->animation[2]=0;
  }
  int a=v->animation[0],b=v->animation[1],c=v->animation[2];
  if(a<0||a>=41||b<0||b>=31||c<0||c>=24)return ERANGE;
  double x=ssx3_native_pc24_mul_pair_extended(anger_first[a],anger_third[b]);
  x=ssx3_native_pc24_mul_extended(x,anger_fifth[c]);
  v->scale[0]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,v->intensity));
  x=ssx3_native_pc24_mul_pair_extended(anger_second[a],anger_fourth[b]);
  x=ssx3_native_pc24_mul_extended(x,anger_sixth[c]);
  v->scale[1]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(x,v->intensity));
 }
 return 0;
}
