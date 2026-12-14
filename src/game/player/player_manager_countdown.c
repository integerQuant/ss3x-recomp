#include "player/player_step.h"
#include "player/player_manager_countdown.h"
#include "player/player_manager.h"
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include "player/player_owner.h"
#include <string.h>
#include "gameplay/gameplay_ordering.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_state_transition.h"
int ssx3_player_manager_timed_phase(const struct ssx3_player_manager *m)
{
 if(!m||!m->constructed)return EINVAL;
 if(m->current_phase!=m->state)return ESTALE;
 if(m->state==3)return 0;
 if(m->state==4){
  if(m->previous_state!=4||m->source_1c<0||m->source_1c>=180)return ESTALE;
  return m->previous_phase&&m->previous_phase!=4?ESTALE:0;
 }
 if(m->state!=5)return ENOTSUP;
 if(m->source_1c)return ESTALE;
 if(m->previous_state==4)return m->previous_phase==4?0:ESTALE;
 if(m->previous_state!=5||(m->previous_phase&&m->previous_phase!=5))return ESTALE;
 return 0;
}
int ssx3_player_manager_timed_race(const struct ssx3_player_manager *m,int category)
{
 int e=ssx3_player_manager_timed_phase(m);if(e)return e;
 if(m->source_1c)return ENOTSUP;
 return ssx3_player_manager_timed_roster(m,category);
}
int ssx3_player_manager_timed_roster(const struct ssx3_player_manager *m,int category)
{
 if(!m||!m->constructed)return EINVAL;
 if(category!=4&&!(m->mission_count&&m->human_count)&&
    ((!m->state_flag_15&&m->computer_count)||(m->state_flag_8c&&m->computer_actor_count)))return ENOTSUP;
 return 0;
}
int ssx3_player_manager_countdown_enter(struct ssx3_player_manager *m)
{if(!m||!m->constructed)return EINVAL;if((m->state3_pose_frame.stage||m->cancellations.pose.active)||m->state!=4)return EBUSY;m->source_1c=180;return 0;}
static int countdown_update(struct ssx3_player_manager *m,const struct ssx3_player_step *owner)
{
 if(!m||!m->constructed)return EINVAL;if(m->state!=4)return EBUSY;
 if(ssx3_player_step_admit(m,owner))return EBUSY;
 if(m->source_1c>0)--m->source_1c;else ssx3_player_manager_set_state(m,5);
 return 0;
}
int ssx3_player_manager_countdown_update(struct ssx3_player_manager *m)
{return countdown_update(m,NULL);}

int ssx3_player_manager_dispatch_countdown(struct ssx3_player_manager *m)
{return ssx3_player_manager_dispatch_countdown_owned(m,NULL);}
int ssx3_player_manager_dispatch_countdown_owned(struct ssx3_player_manager *m,const struct ssx3_player_step *owner)
{
 if(m&&ssx3_player_step_admit(m,owner)){return EBUSY;}
 if(!m||!m->constructed)return EINVAL;
 if(m->state!=4||m->current_phase!=4)return ENOTSUP;
 if(m->previous_state!=m->state){
  /* 15440 invokes 15600 then 15610 before publishing transition. */
  if(m->previous_state!=3||m->previous_phase!=3)return ENOTSUP;
  m->state_ticks=0;m->state_three_field_b4=0;
  m->source_1c=180;m->previous_state=m->state;m->previous_phase=0;
 }
 return countdown_update(m,owner);
}

/* 15440 and the seven Source state vtables at27CCD4..27CD27. State
 * identifiers are game enums; all calls and owners use normal native ABI. */
int ssx3_player_manager_dispatch_state(struct ssx3_player_manager *m)
{
 if(!m||!m->constructed||!m->gameplay)return EINVAL;
 if((m->state3_pose_frame.stage||m->cancellations.pose.active))return EBUSY;
 if(m->state<1||m->state>7||m->current_phase!=m->state)return ENOTSUP;
 if(m->previous_state!=m->state){
  /* The only effectful exit is Countdown's15640. */
  if(m->previous_phase==4)m->source_1c=0;
  switch(m->current_phase){
  case 2:m->state_flag_15=0;break; /*155E0*/
  case 3:m->state_ticks=0;m->state_three_field_b4=0;break; /*15600*/
  case 4:m->source_1c=180;break; /*15610*/
  default:break;
  }
  m->previous_state=m->state;m->previous_phase=0;
 }
 switch(m->current_phase){
 case 1:ssx3_player_manager_set_state(m,2);return 0; /*155D0*/
 case 2:ssx3_player_manager_set_state(m,5);return 0; /*155F0*/
 case 4:return ssx3_player_manager_countdown_update(m); /*15620*/
 case 5:{ /*15650: state time is published before the actual12AA0. */
  uint32_t bits=(uint32_t)m->state_ticks+1u;memcpy(&m->state_ticks,&bits,4);
  int ready=0,e=ssx3_gameplay_ordering_competitors_ready(m,&ready);if(e)return e;
  if(getenv("SSX3_NATIVE_TEST_HUD47_FINISH_TRACE")&&(ready||m->state_ticks==1))for(int i=0;i<m->human_count;i++){struct ssx3_player *p=m->humans[i];
   fprintf(stderr,"HUD47_FINISH_READY ready=%d tick=%u state_ticks=%d player=%d contact=%g disqualified=%u position=%g/%g/%g\n",ready,m->tick,m->state_ticks,p->selection_index,(double)p->contact_elapsed_4d0,(unsigned)p->score_disqualified_4e0,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2]);}
  if(ready){ssx3_player_manager_set_state(m,6);return ssx3_gameplay_state_request_deferred(m->gameplay,5,0);}
  return 0;
 }
 default:return 0; /*154C0/15500/15530*/
 }
}
