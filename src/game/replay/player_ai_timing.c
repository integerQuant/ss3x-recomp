#include "replay/player_ai_timing.h"
#include "replay/player_causal_replay.h"
#include "player/manager/manager.h"
#include "player/manager/cancel.h"
#include "player/physics/computer.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "replay/replay_timing.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct cursor { unsigned char *bytes;size_t size,at;int read,error; };
static void word(struct cursor *c,void *value,unsigned n)
{
 if(c->error)return;
 if(c->at>SIZE_MAX-n||(c->bytes&&c->at+n>c->size)){c->error=EBADMSG;return;}
 uint64_t bits=0;
 if(n!=1&&n!=2&&n!=4&&n!=8){c->error=EINVAL;return;}
 if(c->read){for(unsigned i=0;i<n;i++)bits|=(uint64_t)c->bytes[c->at+i]<<(8*i);if(n==4){uint32_t v=(uint32_t)bits;memcpy(value,&v,4);}
  else if(n==2){uint16_t v=(uint16_t)bits;memcpy(value,&v,2);}
  else if(n==1)*(uint8_t *)value=(uint8_t)bits;else memcpy(value,&bits,8);}
 else {if(n==4){uint32_t v;memcpy(&v,value,4);bits=v;}
  else if(n==2){uint16_t v;memcpy(&v,value,2);bits=v;}
  else if(n==1)bits=*(uint8_t *)value;else memcpy(&bits,value,8);
  if(c->bytes)for(unsigned i=0;i<n;i++)c->bytes[c->at+i]=(unsigned char)(bits>>(8*i));}
 c->at+=n;
}
static void codec(struct cursor *c,struct ssx3_player_ai_image *v)
{
#define W(x) word(c,&(x),sizeof(x))
 W(v->magic);W(v->version);W(v->size);W(v->count);
 W(v->epoch);W(v->step);W(v->world_step);W(v->paused_ns);W(v->tick);W(v->roster);
 W(v->random.accumulator);W(v->random.sum1);W(v->random.sum2);W(v->random.sum3);W(v->random.sum4);W(v->random.counter);
 W(v->players);W(v->mission);W(v->flag_8c);W(v->flag_8d);
 if(v->players>6||v->count>v->players){c->error=EBADMSG;return;}
 for(unsigned i=0;i<v->players;i++){W(v->speed[i]);W(v->effect[i]);}
 for(unsigned i=0;i<v->count;i++){
  struct ssx3_player_ai_record *r=&v->records[i];
  W(r->group);W(r->index);W(r->selection);W(r->stage);
  W(r->value_e74);W(r->value_e78);W(r->value_e7c);W(r->value_e80);W(r->flag_e82);W(r->flag_e83);W(r->action_e84);
  for(unsigned j=0;j<7;j++)W(r->flags_e88_e8e[j]);
  W(r->value_e90);W(r->value_e94);W(r->value_e98);W(r->value_e9c);W(r->value_ea0);
  for(unsigned j=0;j<4;j++)W(r->vector_eb0[j]);for(unsigned j=0;j<4;j++)W(r->vector_ec0[j]);
  W(r->value_ea4);W(r->value_e70);W(r->value_ed4);W(r->value_ed8);W(r->value_ed0);
  for(unsigned j=0;j<15;j++)W(r->samples_edc[j]);for(unsigned j=0;j<15;j++)W(r->samples_f18[j]);
  for(unsigned j=0;j<15;j++)W(r->samples_f54[j]);
  W(r->value_f96);W(r->value_f90);W(r->value_f94);
 }
#undef W
}
static int decode(const void *data,size_t length,struct ssx3_player_ai_image *v)
{
 if(!data||!v)return EINVAL;memset(v,0,sizeof *v);
 struct cursor c={(unsigned char *)data,length,0,1,0};codec(&c,v);
 if(c.error||c.at!=length||v->size!=length)return EBADMSG;return 0;
}
static void transfer(struct ssx3_player_computer *c,struct ssx3_player_ai_record *r,int restore)
{
#define F(n) do { if(restore)memcpy(&c->n,&r->n,sizeof c->n);else memcpy(&r->n,&c->n,sizeof c->n); } while(0)
 F(value_e74);F(value_e78);F(value_e7c);F(value_e80);F(flag_e82);F(flag_e83);F(action_e84);F(flags_e88_e8e);
 F(value_e90);F(value_e94);F(value_e98);F(value_e9c);F(value_ea0);F(vector_eb0);F(vector_ec0);
 F(value_ea4);F(value_e70);F(value_ed4);F(value_ed8);F(value_ed0);F(samples_edc);F(samples_f18);F(samples_f54);
 F(value_f96);F(value_f90);F(value_f94);
#undef F
}
static int boundary(struct ssx3_player_manager *m)
{
 if(!m||!m->constructed||!m->gameplay||m->gameplay->players!=m||!m->gameplay->process)return ENODATA;
 if(ssx3_player_manager_cancellation_busy(m)||m->proximity_failure||m->proximity_rank_launch||m->proximity_queue_evict||
    m->shutdown_stage||m->frame.active||m->frame_executing||m->contact_dispatching||m->state3_pose_frame.stage||
    m->state3_pose_frame.executing||m->phase_construct.kind||m->phase_retire_kind||m->mission_construct.stage||
    m->course_reset_stage||m->transition_reset_stage||m->populated_init.stage||m->physics_since_legacy)return EBUSY;
 if(m->player_count<0||m->player_count>6||m->computer_count<0||m->computer_count>5||m->computer_actor_count<0||m->computer_actor_count>5||
    m->human_count<0||m->human_count>2||m->mission_count<0||m->mission_count>1||
    m->computer_count+m->computer_actor_count+m->human_count+m->mission_count!=m->player_count)return ERANGE;
 for(unsigned i=0;i<6;i++){
  if(i<(unsigned)m->player_count&&(!m->players[i]||m->players[i]->manager_owner!=m||m->players[i]->selection_index!=(int32_t)i))return ESTALE;
  const struct ssx3_player_computer_receipt *a=&m->computer_receipts[i];
  const struct ssx3_player_ground_receipt *g=&m->ground_receipts[i];
  if(a->active||a->complete||a->player||a->owner||a->error||g->active||g->complete||g->player||g->owner||g->error)return ENOTSUP;
 }
 return 0;
}
static int owner(struct ssx3_player_manager *m,unsigned group,unsigned i,struct ssx3_player_computer **out)
{
 struct ssx3_player_computer *c=group?m->owned_computer_actors[i]:m->owned_computers[i];
 struct ssx3_player *p=group?m->computer_actors[i]:m->computers[i];
 if(!c||p!=&c->player||p->manager_owner!=m||p->selection_index<0||p->selection_index>=m->player_count||
    m->players[p->selection_index]!=p)return ESTALE;
 if(c->value_f96>3||!m->gameplay->process->player.computer_stages[c->value_f96]||
    c->input_stage_fa8!=m->gameplay->process->player.computer_stages[c->value_f96])return ENOTSUP;
 *out=c;return 0;
}
int ssx3_player_ai_timing_validate(const void *data,size_t length,const struct ssx3_replay_timing_step *s)
{
 if(!data||!s)return EINVAL;
 struct ssx3_player_ai_image v;int e=decode(data,length,&v);if(e)return e;
 if(v.magic!=0x31494150u||v.version!=1||v.count>v.players||v.mission>1||v.mission+v.count>v.players||v.flag_8c>1||v.flag_8d>1||
    v.epoch!=s->epoch||v.step!=s->step||v.world_step!=s->world_step||v.paused_ns!=s->paused_ns||
    v.tick!=s->legacy_tick||v.roster!=s->roster)return EBADMSG;
 if(!s->epoch||!s->step||!s->world_step||(s->roster>>18))return EBADMSG;
 unsigned roster_seen=0,gap=0;
 for(unsigned i=0;i<6;i++){
  unsigned id=(s->roster>>(3*i))&7u;if(!id){gap=1;continue;}
  if(id>v.players||gap||(roster_seen&(1u<<(id-1))))return EBADMSG;roster_seen|=1u<<(id-1);
 }
 if(!roster_seen)return EBADMSG;
 unsigned next[2]={0,0},seen=0;
 for(unsigned i=0;i<v.count;i++){
  const struct ssx3_player_ai_record *r=&v.records[i];
  if(r->group>1||r->index!=next[r->group]++||r->index>=5||r->selection>=v.players||
     (seen&(1u<<r->selection))||r->stage>3||r->stage!=r->value_f96||
     r->value_ed0 < -1||r->value_ed0>=(int32_t)v.players||r->flag_e82>1||r->flag_e83>1||r->value_f94>1)return EBADMSG;
  if(i&&v.records[i-1].group>r->group)return EBADMSG;seen|=1u<<r->selection;
 }
 return 0;
}
int ssx3_player_ai_timing_capture(struct ssx3_player_manager *m,const struct ssx3_replay_timing_step *s,void **out,size_t *length)
{
 if(!out||!length||!s)return EINVAL;*out=NULL;*length=0;int e=boundary(m);if(e)return e;
 if(m->tick!=s->legacy_tick+1u||m->physics_epoch!=s->epoch||m->physics_steps!=s->step||
    !m->domain_timing.owner||m->domain_timing.generation!=m->physics_generation||m->domain_timing.epoch!=s->epoch||
    m->domain_timing.prepared||m->domain_timing.packet_owner||!m->domain_timing.clock.active||
    !m->domain_timing.clock.paused||m->domain_timing.clock.cancelled||m->domain_timing.clock.completed!=s->step||
    m->domain_timing.clock.origin_ns<m->domain_timing.baseline_ns||
    m->domain_timing.clock.origin_ns-m->domain_timing.baseline_ns!=s->paused_ns)return ESTALE;
 for(unsigned i=0;i<6;i++){
  unsigned id=(s->roster>>(3*i))&7u;if(!id)break;
  if(id>6||id>(unsigned)m->player_count||!m->players[id-1]||
     m->players[id-1]->manager_owner!=m||m->players[id-1]->selection_index!=(int32_t)(id-1))return ESTALE;
 }
 struct ssx3_player_ai_image value;
 e=ssx3_player_ai_snapshot(m,&value);if(e)return e;
 return ssx3_player_ai_timing_pack(&value,s,out,length);
}
int ssx3_player_ai_snapshot(struct ssx3_player_manager *m,struct ssx3_player_ai_image *v)
{
 if(!v)return EINVAL;int e=boundary(m);if(e)return e;
 memset(v,0,sizeof *v);
 v->players=(unsigned)m->player_count;v->mission=(unsigned)m->mission_count;
 v->flag_8c=m->state_flag_8c;v->flag_8d=m->state_flag_8d;
 for(unsigned i=0;i<v->players;i++){v->speed[i]=m->players[i]->speed_stat_override_adc;v->effect[i]=m->players[i]->effect_value_ad4;}
 v->random=m->gameplay->process->gameplay_random;
 for(unsigned g=0;g<2;g++)for(int i=0;i<(g?m->computer_actor_count:m->computer_count);i++){
  struct ssx3_player_computer *c;e=owner(m,g,(unsigned)i,&c);if(e)return e;
  struct ssx3_player_ai_record *r=&v->records[v->count++];r->group=g;r->index=(unsigned)i;r->selection=(unsigned)c->player.selection_index;
  r->stage=c->value_f96;transfer(c,r,0);
  if(r->value_ed0>=0&&(r->value_ed0>=m->player_count||!m->players[r->value_ed0]))return ESTALE;
 }
 return 0;
}
int ssx3_player_ai_timing_pack(const struct ssx3_player_ai_image *value,const struct ssx3_replay_timing_step *s,void **out,size_t *length)
{
 if(!value||!s||!out||*out||!length)return EINVAL;
 struct ssx3_player_ai_image image=*value,*v=&image;
 v->magic=0x31494150u;v->version=1;v->epoch=s->epoch;v->step=s->step;
 v->world_step=s->world_step;v->paused_ns=s->paused_ns;v->tick=s->legacy_tick;v->roster=s->roster;
 struct cursor measure={0};codec(&measure,v);if(measure.error)return measure.error;
 if(measure.at>UINT32_MAX)return EOVERFLOW;
 v->size=(uint32_t)measure.at;unsigned char *bytes=malloc(measure.at);if(!bytes)return ENOMEM;
 struct cursor writer={bytes,measure.at,0,0,0};codec(&writer,v);
 int e=writer.error?writer.error:ssx3_player_ai_timing_validate(bytes,writer.at,s);
 if(e){free(bytes);return e;}
 *out=bytes;*length=writer.at;return 0;
}
int ssx3_player_ai_timing_unpack(const void *data,size_t size,const struct ssx3_replay_timing_step *s,struct ssx3_player_ai_image *out)
{
 if(!out)return EINVAL;
 int e=ssx3_player_ai_timing_validate(data,size,s);return e?e:decode(data,size,out);
}
int ssx3_player_ai_timing_roster(const void *data,size_t size,const struct ssx3_replay_timing_step *s,
 const struct ssx3_player_causal_replay_image *image,struct ssx3_player_replay_bindings *riders)
{
 if(!image||!riders)return EINVAL;
 uint32_t humans=riders->humans;
 struct ssx3_player_ai_image v;int e=ssx3_player_ai_timing_unpack(data,size,s,&v);if(e)return e;
 if(!humans||humans>2||v.count+v.mission+humans!=v.players||
    !image->roster_count||image->roster_count>v.players||image->group_count>humans)return EILSEQ;
 unsigned computer=0,controllers=0,literals=0;
 uint32_t computers[2][5]={0};
 for(unsigned i=0;i<v.count;i++){
  const struct ssx3_player_ai_record *r=&v.records[i];
  if(r->selection<humans)return EILSEQ;
  if(r->group&&r->index>=2)return ENOTSUP;
  computers[r->group][r->index]=r->selection+1;
  computer|=1u<<r->selection;
 }
 if(riders->players&&(riders->players!=v.players||riders->mission!=v.mission||
    memcmp(computers,riders->computers,sizeof computers)))return ENOTSUP;
 uint32_t roster=s->roster;
 for(unsigned i=0;i<image->roster_count;i++,roster>>=3){
  const struct ssx3_player_causal_replay_roster *r=image->roster+i;
  if(r->selection<0||(unsigned)r->selection>=v.players||(roster&7u)!=(unsigned)r->selection+1u)return EILSEQ;
  if(computer&(1u<<r->selection)){
   if(r->group!=UINT32_MAX||r->port!=UINT32_MAX)return EILSEQ;
  }else if(r->group==SSX3_REPLAY_LITERAL_GROUP){
   if((unsigned)r->selection<humans||++literals>v.mission||r->port!=UINT32_MAX)return EILSEQ;
  }else if((unsigned)r->selection>=humans||r->group>=image->group_count||r->port>=4||
            r->port!=riders->ports[r->selection]||++controllers>humans)return EILSEQ;
 }
 if(roster)return EILSEQ;
 riders->players=v.players;riders->mission=v.mission;
 memcpy(riders->computers,computers,sizeof computers);return 0;
}
int ssx3_player_ai_timing_restore(struct ssx3_player_manager *m,const struct ssx3_replay_timing_step *s,const void *data,size_t length,int commit)
{
 if(commit!=0&&commit!=1)return EINVAL;
 struct ssx3_player_ai_image v;int e=ssx3_player_ai_timing_unpack(data,length,s,&v);if(e)return e;
 return ssx3_player_ai_apply(m,&v,commit);
}
int ssx3_player_ai_apply(struct ssx3_player_manager *m,const struct ssx3_player_ai_image *image,int commit)
{
 if(!image||(commit!=0&&commit!=1))return EINVAL;
 int e=boundary(m);if(e)return e;
 struct ssx3_player_ai_image v=*image;
 if(v.players!=(unsigned)m->player_count||v.mission!=(unsigned)m->mission_count||v.count!=(unsigned)(m->computer_count+m->computer_actor_count))return ESTALE;
 struct ssx3_player_computer *owners[6];unsigned indices[2]={0};
 for(unsigned i=0;i<v.count;i++){
  struct ssx3_player_ai_record *r=&v.records[i];
  if(r->group>1||r->index!=indices[r->group]++||r->stage>3||r->stage!=r->value_f96||
     r->index>=(unsigned)(r->group?m->computer_actor_count:m->computer_count))return ESTALE;
  e=owner(m,r->group,r->index,&owners[i]);if(e)return e;
  if((unsigned)owners[i]->player.selection_index!=r->selection||
     !m->gameplay->process->player.computer_stages[r->stage]||
     (r->value_ed0>=0&&(r->value_ed0>=m->player_count||!m->players[r->value_ed0])))return ESTALE;
 }
 if(commit){
  if(v.flag_8c!=m->state_flag_8c||v.flag_8d!=m->state_flag_8d)return ESTALE;
  for(unsigned i=0;i<v.count;i++){transfer(owners[i],&v.records[i],1);
   owners[i]->input_stage_fa8=m->gameplay->process->player.computer_stages[v.records[i].stage];}
  for(unsigned i=0;i<v.players;i++){m->players[i]->speed_stat_override_adc=v.speed[i];m->players[i]->effect_value_ad4=v.effect[i];}
  m->gameplay->process->gameplay_random=v.random;
 }
 return 0;
}
