#include "native_player_manager_contacts.h"
#include "native_player_manager.h"
#include "native_player_manager_frame.h"
#include "native_player_owner.h"
#include "native_player_reset.h"
#include "native_player_step.h"
#include <errno.h>
static int precedes(const struct ssx3_player_contact_order *a,const struct ssx3_player_contact_order *b)
{return a->step<b->step||(a->step==b->step&&a->player<b->player);}
int ssx3_player_contact_order_select(const struct ssx3_player_manager *m,uint64_t completed,unsigned boundary,
 const struct ssx3_player_contact_order orders[6],const unsigned present[6],unsigned count,int *selected)
{
 if(!selected)return EINVAL;*selected=-1;
 if(!m||!orders||!present||count>6||boundary>=count)return EINVAL;
 int chosen=-1;struct ssx3_player_contact_order limit={m,completed,boundary};
 for(unsigned i=0;i<count;i++)if(present[i]){
  const struct ssx3_player_contact_order *key=&orders[i];
  if(key->manager!=m||!key->step||key->player>=6)return EINVAL;
  if(key->step>completed)return EBUSY;
  for(unsigned j=0;j<i;j++)if(present[j]&&orders[j].step==key->step&&orders[j].player==key->player)return EEXIST;
  if(precedes(&limit,key))continue;
  if(chosen<0||precedes(key,&orders[chosen]))chosen=(int)i;
 }
 *selected=chosen;return 0;
}
int ssx3_player_manager_contact_before_player(struct ssx3_player_manager *m,struct ssx3_player *player,const struct ssx3_player_reset_services *services)
{
 if(!m||!player||!services||!m->constructed||player->manager_owner!=m)return EINVAL;
 if(services->players!=m||services->module!=m->gameplay)return EINVAL;
 if(m->contact_dispatching||m->state3_pose_frame.stage||m->state3_pose_frame.executing||m->cancellations.pose.active)return EBUSY;
 if(!m->contact_completed)return ENODATA;
 unsigned count=ssx3_player_manager_frame_count(m),boundary=0;
 if(count>6)return ERANGE;
 while(boundary<count&&ssx3_player_manager_frame_player(m,boundary)!=player)++boundary;
 if(boundary==count)return ENODATA;
 m->contact_dispatching=1;int e=0;
 for(;;){
  struct ssx3_player_contact_order orders[6]={0};unsigned present[6]={0};
  for(unsigned i=0;i<count;i++){
   struct ssx3_player *p=ssx3_player_manager_frame_player(m,i);
   if(!ssx3_player_manager_frame_owns(m,i,p)){e=ESTALE;goto out;}
   int ready=0;e=ssx3_player_impact_order_peek(&p->impact_publication,&orders[i],&ready);if(e)goto out;present[i]=(unsigned)ready;
   if(present[i]&&!orders[i].manager){e=ENODATA;goto out;}
  }
  int selected=-1;e=ssx3_player_contact_order_select(m,m->contact_completed,boundary,orders,present,count,&selected);if(e||selected<0)goto out;
  struct ssx3_player *p=ssx3_player_manager_frame_player(m,(unsigned)selected);
  e=ssx3_player_impact_dispatch_ordered(p,services,&orders[selected]);if(e)goto out;
 }
out:
 m->contact_dispatching=0;return e;
}
