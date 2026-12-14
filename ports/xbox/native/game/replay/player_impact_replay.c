#include "replay/player_impact_replay.h"
#include "physics/player_impact.h"
#include "player/player_manager.h"
#include "player/player_manager_frame.h"
#include "player/player_manager_contacts.h"
#include "player/player_owner.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_world.h"
#include "replay/grid_replay_object.h"
#include "grid/grid_object.h"
#include "grid/grid_record12.h"
#include "replay/replay_frames.h"
#include "replay/replay_restore.h"
#include "replay/replay_timing.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { HEADER=64, PLAYER=12, ENTRY=168, MAX_ENTRIES=64, MAX_PLAYERS=6 };
struct cursor { unsigned char *p;size_t n; };
struct ssx3_player_impact_replay_transaction {
 struct ssx3_player_manager *manager;
 struct ssx3_player *players[MAX_PLAYERS];
 struct ssx3_player_impact_publication staged[MAX_PLAYERS],expected[MAX_PLAYERS];
 uint64_t old_sequence,old_completed,new_sequence;
 unsigned count,committed,finished;
};
static int u32(struct cursor *c,uint32_t *v,int write)
{
 if(c->n<4)return EILSEQ;
 if(write){for(unsigned i=0;i<4;i++)c->p[i]=(unsigned char)(*v>>(8*i));}
 else {*v=0;for(unsigned i=0;i<4;i++)*v|=(uint32_t)c->p[i]<<(8*i);}
 c->p+=4;c->n-=4;return 0;
}
static int u64(struct cursor *c,uint64_t *v,int write)
{
 uint32_t a=(uint32_t)*v,b=(uint32_t)(*v>>32);int e=u32(c,&a,write);if(e)return e;e=u32(c,&b,write);if(!e&&!write)*v=(uint64_t)a|((uint64_t)b<<32);return e;
}
static int floats(struct cursor *c,float *v,unsigned n,int write)
{
 for(unsigned i=0;i<n;i++){uint32_t b=0;if(write)memcpy(&b,v+i,4);int e=u32(c,&b,write);if(e)return e;if(!write)memcpy(v+i,&b,4);}return 0;
}
static int signed32(struct cursor *c,int32_t *v,int write)
{
 uint32_t b=0;if(write)memcpy(&b,v,4);int e=u32(c,&b,write);if(!e&&!write)memcpy(v,&b,4);return e;
}
static int record_io(struct cursor *c,struct ssx3_player_impact_record *r,int write)
{
 int e=u64(c,&r->order,write);if(e)return e;
 if((e=u32(c,&r->notification,write))||(e=u32(c,&r->object,write))||(e=u32(c,&r->definition,write))||(e=u32(c,&r->index,write)))return e;
 if((e=floats(c,r->contact.point,4,write))||(e=floats(c,r->contact.normal,4,write))||
    (e=floats(c,r->contact.auxiliary0,4,write))||(e=floats(c,r->contact.auxiliary1,4,write))||
    (e=floats(c,&r->contact.distance,1,write))||(e=signed32(c,&r->contact.kind,write))||
    (e=signed32(c,&r->contact.part,write))||(e=signed32(c,&r->contact.material,write))||
    (e=signed32(c,&r->contact.triangle,write))||(e=floats(c,r->contact.coordinates,2,write))||
    (e=floats(c,r->impact.point,4,write))||(e=floats(c,r->impact.origin,4,write))||
    (e=floats(c,r->impact.axis,4,write))||(e=floats(c,&r->impact.strength,1,write)))return e;
 return 0;
}
static int header(struct cursor *c,const struct ssx3_replay_timing_step *step,uint64_t *sequence,uint32_t *count,int write)
{
 uint32_t magic=0x494d5053u,version=1,legacy=step->legacy_tick,roster=step->roster;
 uint64_t epoch=step->epoch,tick=step->step,world=step->world_step,paused=step->paused_ns;
 int e;if((e=u32(c,&magic,write))||(e=u32(c,&version,write))||(e=u32(c,count,write))){return e;}
 uint32_t reserved=0;if((e=u32(c,&reserved,write))||(e=u64(c,&epoch,write))||(e=u64(c,&tick,write))||
 (e=u64(c,&world,write))||(e=u64(c,&paused,write))||(e=u32(c,&legacy,write))||
 (e=u32(c,&roster,write))||(e=u64(c,sequence,write)))return e;
 if(magic!=0x494d5053u||version!=1||reserved||epoch!=step->epoch||tick!=step->step||world!=step->world_step||
 paused!=step->paused_ns||legacy!=step->legacy_tick||roster!=step->roster||!*count||*count>MAX_PLAYERS||!*sequence)return EILSEQ;
 return 0;
}
static int roster(struct ssx3_player_manager *m,const struct ssx3_replay_timing_step *step,struct ssx3_player *players[6],unsigned *count)
{
 if(!m||!step||!m->gameplay||m->gameplay->players!=m||!m->gameplay->world||m->gameplay->world->closing)return EINVAL;
 int e=ssx3_player_manager_contact_handoff(m);if(e)return e;
 e=ssx3_player_manager_select_update_roster(m,players,count);if(e)return e;
 uint32_t bits=0;for(unsigned i=0;i<*count;i++){
  if(players[i]->selection_index<0||players[i]->selection_index>=6)return ERANGE;
  bits|=((uint32_t)players[i]->selection_index+1u)<<(3*i);
 }
 return bits==step->roster?0:ESTALE;
}
static int describe(struct ssx3_player_manager *m,struct ssx3_player *const *players,unsigned count,
 struct ssx3_replay_frame *dictionary,struct ssx3_player_impact_queue *queues)
{
 int e=0;
 struct ssx3_grid_world *world=&m->gameplay->world->parent.grid.world;
 for(unsigned i=0;i<count;i++){
  const struct ssx3_player_impact_publication *v=&players[i]->impact_publication;
  uint32_t selection=(uint32_t)players[i]->selection_index,queued=v->queued,tail=!!(v->contact.object&&v->notification!=2);
  queues[i].selection=selection;queues[i].queued=queued;queues[i].tail=tail;
  for(unsigned j=0;j<queued+tail;j++){
   const struct ssx3_player_impact_publication *x=NULL;e=ssx3_player_impact_replay_get(v,j,&x);if(e)goto fail;
   if(!x||!x->contact.object||x->contact.patch){e=ENOTSUP;goto fail;}
   struct ssx3_player_impact_record r={0};r.order=x->order.step;r.notification=x->notification;r.object=x->contact.object->draw.lighting_subject.handle;
   if(ssx3_grid_replay_object(world,m->gameplay->dynamic_objects,r.object)!=x->contact.object){e=ESTALE;goto fail;}
   if(x->contact.collision_definition){
    const struct ssx3_grid_record12_output *d=ssx3_grid_record12_output(x->contact.collision_definition);
    if(!d||d->subtype!=3||!d->value.actors){e=ESTALE;goto fail;}
    size_t k=0;while(k<d->count&&x->contact.collision_actor!=&d->value.actors[k])++k;
    if(k==d->count||k>UINT32_MAX){e=ESTALE;goto fail;}
    e=ssx3_replay_frame_collision_id(dictionary,x->contact.collision_definition,&r.definition);if(e)goto fail;r.index=(uint32_t)k;
   }else if(x->contact.collision_actor){e=ESTALE;goto fail;}
   r.contact=x->contact;r.impact=x->impact;
   r.contact.object=NULL;r.contact.collision_actor=NULL;r.contact.collision_definition=NULL;
   queues[i].entries[j]=r;
  }
 }
fail:return e;
}
int ssx3_player_impact_replay_capture(struct ssx3_player_manager *m,const struct ssx3_replay_timing_step *step,
 struct ssx3_replay_frame *dictionary,void **out,size_t *length)
{
 if(!out||!length)return EINVAL;*out=NULL;*length=0;if(!step||!dictionary)return EINVAL;
 struct ssx3_player *players[6]={0};unsigned count=0;int e=roster(m,step,players,&count);if(e)return e;
 if(!m->contact_completed||m->contact_sequence!=m->contact_completed||m->physics_epoch!=step->epoch||
    m->physics_steps!=step->step||!m->physics_tick_present||m->last_physics_tick!=step->legacy_tick)return EBUSY;
 struct ssx3_player_impact_queue *queues=calloc(count,sizeof *queues);if(!queues)return ENOMEM;
 e=describe(m,players,count,dictionary,queues);if(e)goto fail;
 e=ssx3_player_impact_replay_pack(queues,count,m->contact_completed,step,out,length);
fail:free(queues);return e;
}
int ssx3_player_impact_replay_pack(const struct ssx3_player_impact_queue *queues,unsigned count,uint64_t seq,
 const struct ssx3_replay_timing_step *step,void **out,size_t *length)
{
 if(!queues||!count||count>MAX_PLAYERS||!step||!out||*out||!length)return EINVAL;
 size_t size=HEADER+(size_t)count*PLAYER;
 for(unsigned i=0;i<count;i++){
  if(queues[i].tail>1||queues[i].queued>MAX_ENTRIES-queues[i].tail)return ERANGE;
  size+=(size_t)(queues[i].queued+queues[i].tail)*ENTRY;
 }
 unsigned char *bytes=malloc(size);if(!bytes)return ENOMEM;
 struct cursor c={bytes,size};uint32_t n=count;int e=header(&c,step,&seq,&n,1);if(e)goto fail;
 for(unsigned i=0;i<count;i++){
  uint32_t selection=queues[i].selection,queued=queues[i].queued,tail=queues[i].tail;
  if((e=u32(&c,&selection,1))||(e=u32(&c,&queued,1))||(e=u32(&c,&tail,1)))goto fail;
  for(unsigned j=0;j<queued+tail;j++){
   struct ssx3_player_impact_record r=queues[i].entries[j];
   if(r.contact.object||r.contact.collision_actor||r.contact.collision_definition||r.contact.patch){e=EINVAL;goto fail;}
   e=record_io(&c,&r,1);if(e)goto fail;
  }
 }
 if(c.n){e=EILSEQ;goto fail;}
 e=ssx3_player_impact_replay_validate(bytes,size,step);if(e)goto fail;
 *out=bytes;*length=size;return 0;
fail:free(bytes);return e;
}
static int inspect(const void *data,size_t length,const struct ssx3_replay_timing_step *step,uint64_t *sequence,uint32_t *count,const struct ssx3_replay_frame *dictionary)
{
 if(!data||!step||length<HEADER)return EINVAL;
 uint64_t cutoff=0;if(!step->epoch||!step->step||!step->world_step||ssx3_replay_timing_cutoff(step,&cutoff))return EILSEQ;
 struct cursor c={(unsigned char *)data,length};int e=header(&c,step,sequence,count,0);if(e)return e;
 uint32_t packed=0,seen=0;
 for(uint32_t i=0;i<*count;i++){
  uint32_t selection=0,queued=0,tail=0;
  if((e=u32(&c,&selection,0))||(e=u32(&c,&queued,0))||(e=u32(&c,&tail,0)))return e;
  if(selection>=6||(seen&(1u<<selection))||tail>1||queued>MAX_ENTRIES||queued+tail>MAX_ENTRIES)return EILSEQ;
  seen|=1u<<selection;packed|=(selection+1u)<<(3*i);uint64_t previous=0;
  for(uint32_t j=0;j<queued+tail;j++){
   struct ssx3_player_impact_record r={0};e=record_io(&c,&r,0);if(e)return e;
   if(!r.order||r.order<=previous||r.order>*sequence||r.notification>1||(!r.definition&&r.index))return EILSEQ;
   if(dictionary&&r.definition){
    struct ssx3_grid_record12 *definition=NULL;e=ssx3_replay_frame_collision_get(dictionary,r.definition,&definition);if(e)return e;
    const struct ssx3_grid_record12_output *d=ssx3_grid_record12_output(definition);
    if(!d||d->subtype!=3||!d->value.actors||r.index>=d->count)return ESTALE;
   }
   previous=r.order;
  }
 }
 return c.n||packed!=step->roster?EILSEQ:0;
}
int ssx3_player_impact_replay_validate(const void *data,size_t length,const struct ssx3_replay_timing_step *step)
{
 uint64_t seq=0;uint32_t count=0;return inspect(data,length,step,&seq,&count,NULL);
}
int ssx3_player_impact_replay_dictionary(const void *data,size_t length,const struct ssx3_replay_timing_step *step,const struct ssx3_replay_frame *dictionary)
{
 if(!dictionary)return EINVAL;
 uint64_t seq=0;uint32_t count=0;return inspect(data,length,step,&seq,&count,dictionary);
}
static int unchanged(struct ssx3_player_impact_replay_transaction *t)
{
 struct ssx3_player_manager *m=t->manager;
 if(!m||!m->constructed||m->contact_dispatching||m->state3_pose_frame.stage||m->state3_pose_frame.executing||
    m->state3_course_progress.stage||m->cancellations.pose.active||m->frame.active)return EBUSY;
 uint64_t seq=t->committed?t->new_sequence:t->old_sequence;
 uint64_t done=t->committed?t->new_sequence:t->old_completed;
 if(m->contact_sequence!=seq||m->contact_completed!=done)return ESTALE;
 struct ssx3_player *players[6]={0};unsigned count=0;int e=ssx3_player_manager_select_update_roster(m,players,&count);if(e)return e;
 if(count!=t->count)return ESTALE;
 for(unsigned i=0;i<count;i++)if(players[i]!=t->players[i]||memcmp(&players[i]->impact_publication,&t->expected[i],sizeof t->expected[i]))return ESTALE;
 return 0;
}
static int rebind(struct ssx3_player_impact_replay_transaction *t,struct ssx3_grid_world *world,
 const struct ssx3_replay_frame *dictionary,struct ssx3_player_impact_record r,unsigned i,unsigned tail)
{
 struct ssx3_player_manager *m=t->manager;int e=0;
   struct ssx3_grid_object *object=ssx3_grid_replay_object(world,m->gameplay->dynamic_objects,r.object);
   if(!object||object->retired||object->draw.lighting_subject.handle!=r.object){e=ESTALE;goto fail;}
   r.contact.object=object;
   if(r.definition){
    struct ssx3_grid_record12 *definition=NULL;e=ssx3_replay_frame_collision_get(dictionary,r.definition,&definition);if(e)goto fail;
    const struct ssx3_grid_record12_output *d=ssx3_grid_record12_output(definition);
    if(!d||d->subtype!=3||!d->value.actors||r.index>=d->count){e=ESTALE;goto fail;}
    r.contact.collision_definition=definition;r.contact.collision_actor=&d->value.actors[r.index];
   }
   struct ssx3_player_contact_order order={m,r.order,i};
   e=ssx3_player_impact_replay_append(&t->staged[i],&r.contact,&r.impact,&order,r.notification,tail);if(e)goto fail;
fail:return e;
}
int ssx3_player_impact_replay_prepare(struct ssx3_player_manager *m,const struct ssx3_replay_timing_step *step,
 const struct ssx3_replay_frame *dictionary,const void *data,size_t length,struct ssx3_player_impact_replay_transaction **out)
{
 if(!out)return EINVAL;*out=NULL;if(!dictionary)return EINVAL;
 uint64_t sequence=0;uint32_t saved_count=0;int e=inspect(data,length,step,&sequence,&saved_count,dictionary);if(e)return e;
 struct ssx3_player *players[6]={0};unsigned count=0;e=roster(m,step,players,&count);if(e)return e;
 if(count!=saved_count)return ESTALE;
 struct ssx3_player_impact_replay_transaction *t=calloc(1,sizeof *t);if(!t)return ENOMEM;
 t->manager=m;t->count=count;t->old_sequence=m->contact_sequence;t->old_completed=m->contact_completed;t->new_sequence=sequence;
 for(unsigned i=0;i<count;i++){t->players[i]=players[i];memcpy(&t->expected[i],&players[i]->impact_publication,sizeof t->expected[i]);}
 struct cursor c={(unsigned char *)data,length};e=header(&c,step,&sequence,&saved_count,0);if(e)goto fail;
 struct ssx3_grid_world *world=&m->gameplay->world->parent.grid.world;
 for(unsigned i=0;i<count;i++){
  uint32_t selection=0,queued=0,tail=0;
  if((e=u32(&c,&selection,0))||(e=u32(&c,&queued,0))||(e=u32(&c,&tail,0)))goto fail;
  if((int32_t)selection!=players[i]->selection_index){e=ESTALE;goto fail;}
  for(unsigned j=0;j<queued+tail;j++){
   struct ssx3_player_impact_record r={0};e=record_io(&c,&r,0);if(e)goto fail;
   e=rebind(t,world,dictionary,r,i,j>=queued);if(e)goto fail;
  }
 }
 e=unchanged(t);if(e)goto fail;*out=t;return 0;
fail:
 for(unsigned i=0;i<count;i++)ssx3_player_impact_clear(&t->staged[i]);free(t);return e;
}
int ssx3_player_impact_replay_commit(struct ssx3_player_impact_replay_transaction *t)
{
 if(!t||t->committed||t->finished)return EINVAL;int e=unchanged(t);if(e)return e;
 for(unsigned i=0;i<t->count;i++){
  e=ssx3_player_impact_replay_swap(&t->players[i]->impact_publication,&t->staged[i]);
  if(e){while(i){--i;ssx3_player_impact_replay_swap(&t->players[i]->impact_publication,&t->staged[i]);memcpy(&t->expected[i],&t->players[i]->impact_publication,sizeof t->expected[i]);}return e;}
  memcpy(&t->expected[i],&t->players[i]->impact_publication,sizeof t->expected[i]);
 }
 t->manager->contact_sequence=t->manager->contact_completed=t->new_sequence;t->committed=1;return 0;
}
int ssx3_player_impact_replay_finish(struct ssx3_player_impact_replay_transaction *t)
{
 if(!t||!t->committed||t->finished)return EINVAL;int e=unchanged(t);if(e)return e;
 for(unsigned i=0;i<t->count;i++){e=ssx3_player_impact_clear(&t->staged[i]);if(e)return e;}
 t->finished=1;return 0;
}
int ssx3_player_impact_replay_close(struct ssx3_player_impact_replay_transaction **owner)
{
 if(!owner)return EINVAL;struct ssx3_player_impact_replay_transaction *t=*owner;if(!t)return 0;
 if(t->committed&&!t->finished){int e=unchanged(t);if(e)return e;
  for(unsigned i=0;i<t->count;i++){e=ssx3_player_impact_replay_swap(&t->players[i]->impact_publication,&t->staged[i]);if(e)return e;}
  t->manager->contact_sequence=t->old_sequence;t->manager->contact_completed=t->old_completed;
 }
 for(unsigned i=0;i<t->count;i++){int e=ssx3_player_impact_clear(&t->staged[i]);if(e)return e;}
 free(t);*owner=NULL;return 0;
}

struct ssx3_player_impact_backup {
 struct ssx3_player_manager *manager;
 struct ssx3_replay_frame dictionary;
 struct ssx3_player_impact_replay_transaction *parked;
 struct ssx3_player_impact_queue queues[MAX_PLAYERS];
 uint64_t sequence,generation;
 unsigned count,retired,restored;
};
static int empty_exchange(struct ssx3_player_manager *m,struct ssx3_player_impact_replay_transaction **out)
{
 if(!m||!m->gameplay||!m->gameplay->world||m->gameplay->world->closing||m->gameplay->players!=m||
    !ssx3_replay_restore_scope_current(m->gameplay)||m->domain_timing.owner)return EBUSY;
 int e=ssx3_player_manager_contact_handoff(m);if(e)return e;
 struct ssx3_player_impact_replay_transaction *t=calloc(1,sizeof *t);if(!t)return ENOMEM;
 e=ssx3_player_manager_select_update_roster(m,t->players,&t->count);
 if(e||!t->count||t->count>MAX_PLAYERS){free(t);return e?e:ENODATA;}
 t->manager=m;t->old_sequence=m->contact_sequence;t->old_completed=t->new_sequence=m->contact_completed;
 for(unsigned i=0;i<t->count;i++)memcpy(t->expected+i,&t->players[i]->impact_publication,sizeof t->expected[i]);
 *out=t;return 0;
}
int ssx3_player_impact_backup_close(struct ssx3_player_impact_backup **slot)
{
 if(!slot)return EINVAL;struct ssx3_player_impact_backup *b=*slot;if(!b)return 0;
 int e=ssx3_player_impact_replay_close(&b->parked);if(e)return e;
 e=ssx3_replay_frame_close(&b->dictionary);if(e)return e;
 free(b);*slot=NULL;return 0;
}
int ssx3_player_impact_backup_park(struct ssx3_player_manager *m,struct ssx3_player_impact_backup **out)
{
 if(!out||*out)return EINVAL;
 struct ssx3_player_impact_backup *b=calloc(1,sizeof *b);if(!b)return ENOMEM;
 int e=empty_exchange(m,&b->parked);if(e)goto fail;
 b->manager=m;b->generation=m->physics_generation;b->sequence=m->contact_completed;b->count=b->parked->count;
 e=ssx3_replay_frame_allocate(&b->dictionary,1);if(e)goto fail;
 e=describe(m,b->parked->players,b->count,&b->dictionary,b->queues);if(e)goto fail;
 e=ssx3_player_impact_replay_commit(b->parked);if(e)goto fail;
 *out=b;return 0;
fail:ssx3_player_impact_backup_close(&b);return e;
}
int ssx3_player_impact_backup_resume(struct ssx3_player_impact_backup *b)
{
 if(!b||!b->parked||b->retired||!ssx3_replay_restore_scope_current(b->manager->gameplay))return EINVAL;
 int e=ssx3_player_impact_replay_close(&b->parked);if(e)return e;
 b->retired=1;return 0;
}
int ssx3_player_impact_backup_retire(struct ssx3_player_impact_backup *b)
{
 if(!b||!b->parked||b->retired||!ssx3_replay_restore_scope_current(b->manager->gameplay))return EINVAL;
 int e=ssx3_player_impact_replay_finish(b->parked);if(e)return e;
 b->retired=1;return ssx3_player_impact_replay_close(&b->parked);
}
int ssx3_player_impact_backup_restore(struct ssx3_player_impact_backup *b)
{
 if(!b||!b->retired||b->restored||b->parked)return EINVAL;
 struct ssx3_player_manager *m=b->manager;
 if(m->physics_generation!=b->generation)return ESTALE;
 struct ssx3_player_impact_replay_transaction *t=NULL;
 int e=empty_exchange(m,&t);if(e)return e;
 if(t->count!=b->count){e=ESTALE;goto done;}
 t->new_sequence=b->sequence;
 for(unsigned i=0;i<t->count;i++){
  const struct ssx3_player_impact_queue *q=b->queues+i;
  if((uint32_t)t->players[i]->selection_index!=q->selection){e=ESTALE;goto done;}
  for(unsigned j=0;j<q->queued+q->tail;j++){
   e=rebind(t,&m->gameplay->world->parent.grid.world,&b->dictionary,q->entries[j],i,j>=q->queued);
   if(e)goto done;
  }
 }
 e=ssx3_player_impact_replay_commit(t);if(e)goto done;
 e=ssx3_player_impact_replay_finish(t);if(!e)b->restored=1;
done:
 {int closed=ssx3_player_impact_replay_close(&t);if(closed)b->parked=t;return closed?closed:e;}
}
