#include "player/state/danger.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include <limits.h>
#include "grid/world/world.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_binding.h"
#include "grid/class4/owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/objects/dynamic_object_pool.h"
#include "grid/avalanche/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

/* Independent writable Source cells 2EF8AC/B0/B4. */
static struct ssx3_danger_tuning tuning={0x1.dff396p+4f,0x1.80248ap+3f,0x1.0036b8p+0f};
struct ssx3_danger_tuning *ssx3_danger_process_tuning(void){return &tuning;}
static uint32_t key(const struct ssx3_grid_object *o){return o->draw.lighting_subject.handle;}
static struct ssx3_grid_object *resolve(struct ssx3_player_manager *m,uint32_t k)
{
 struct ssx3_native_gameplay_state *g=m->gameplay;
 if(!g||!g->world)return NULL;
 struct ssx3_grid_world *w=&g->world->parent.grid.world;
 if(g->dynamic_objects&&(uint8_t)k==g->dynamic_objects->category)return ssx3_grid_dynamic_object_find(g->dynamic_objects,k);
 size_t n=k>>8;unsigned c=(uint8_t)k;
 struct ssx3_world_resource_collection *v=c==255?w->shared:c<w->category_count?w->categories[c]:NULL;
 return v&&v->slots[3]&&n<v->count[3]?v->slots[3][n].object:NULL;
}
/* Original +40: BASIC 1/2/3 uses its live finished byte; the other
 * object-bound actor constructors below install 1D4D40 (always true).
 * Keep kind and live typed backing joined to the Source class. */
static int actor_unavailable(struct ssx3_grid_actor *a,int *out)
{
 if(!a){*out=1;return 0;}
 if(!a->bound||!a->object)return ENODATA;
 if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic&&a->source_class>=1&&a->source_class<=3){*out=a->basic->motion.finished;return 0;}
 if((a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0&&(a->source_class==0||a->source_class==13||a->source_class==17))||
    (a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4&&a->source_class==4)||
    (a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5&&a->source_class==5)||
    (a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9&&a->source_class==9)||
    (a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14&&a->source_class==14)||
    (a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15&&a->source_class==15)||
    (a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL&&a->rail&&a->source_class==20)||
    (a->kind==SSX3_GRID_ACTOR_SPRING_RAIL&&a->rail&&a->source_class==21)||
    (a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&a->hidden_paths)||
    (a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled&&(a->source_class==6||a->source_class==7||a->source_class==8||a->source_class==10||a->source_class==11||a->source_class==16||a->source_class==19||a->source_class==22))){*out=1;return 0;}
 return ENOTSUP;
}
static int actor_position(struct ssx3_grid_actor *a,float p[3])
{
 if(!a||!a->object)return EINVAL;float matrix[16];
 int e=ssx3_grid_actor_object_part_transform(a->object,-1,matrix);if(e)return e;
 memcpy(p,matrix+12,3*sizeof(float));return 0;
}
static int lookup(struct ssx3_danger_manager *d,struct ssx3_grid_object *o)
{
 if(!d||!o||!d->context)return EINVAL;
 if(d->frame_stage||d->frame_cancel.active)return EBUSY;
 if(d->registration_error)return d->registration_error;
 struct ssx3_player_manager *m=d->context;
 return resolve(m,key(o))==o?0:ENODATA;
}
int ssx3_danger_remove_hazard(struct ssx3_danger_manager *d,struct ssx3_grid_object *o)
{
 int e=lookup(d,o);if(e)return e;uint32_t remaining=d->count;
 for(unsigned i=0;i<64&&remaining;i++)if(d->states[i]!=2){--remaining;if((uint32_t)d->identifiers[i]==key(o)){d->states[i]=2;--d->count;break;}}
 return 0;
}
int ssx3_danger_add_hazard(struct ssx3_danger_manager *d,struct ssx3_grid_object *o,float radius,float lifetime)
{
 int e=lookup(d,o),inactive=1;if(e)return e;
 e=actor_unavailable(o->actor,&inactive);if(e)return e;if(inactive)return 0;
 e=ssx3_danger_remove_hazard(d,o);if(e)return e;
 for(unsigned i=0;i<64;i++)if(d->states[i]==2){
  /* 1ADAA..1ADC0 publish these words before the +60 getter. If a
   * native getter fails, keep the partial Source writes and latch the error;
   * no consumer or producer may interpret this unfinished slot. */
  d->states[i]=0;d->identifiers[i]=(int32_t)key(o);
  d->hazards[i].radius=radius;d->hazards[i].lifetime=lifetime;
  e=actor_position(o->actor,d->hazards[i].position);
  if(e){d->registration_error=e;return e;}
  ++d->count;break;
 }
 return 0;
}
int ssx3_danger_add_secondary(struct ssx3_danger_manager *d,struct ssx3_grid_object *o,int32_t severity)
{
 int e=lookup(d,o);if(e)return e;
 for(struct ssx3_danger_secondary *n=d->active;n;n=n->next)if((uint32_t)n->identifier==key(o)){++n->references;return 0;}
 if(!d->free_list)return ENOSPC;
 struct ssx3_danger_secondary *n=d->free_list;d->free_list=n->next;
 n->identifier=(int32_t)key(o);n->severity=severity;n->references=1;n->next=d->active;d->active=n;return 0;
}
int ssx3_danger_remove_secondary(struct ssx3_danger_manager *d,struct ssx3_grid_object *o)
{
 int e=lookup(d,o);if(e)return e;
 struct ssx3_danger_secondary **p=&d->active;
 while(*p&&(uint32_t)(*p)->identifier!=key(o))p=&(*p)->next;
 if(!*p)return 0;struct ssx3_danger_secondary *n=*p;
 if(--n->references)return 0;*p=n->next;n->next=d->free_list;d->free_list=n;
 if(!d->active)for(unsigned i=0;i<6;i++)d->group_count[i]=d->group_state[i]=0;
 return 0;
}
static int player_match(const struct ssx3_player *p,uint32_t k)
{
 for(unsigned i=0;i<64;i++){int32_t v=p->collision_object_keys[i];if(v==-1)break;if((uint32_t)v==k)return 1;}
 return 0;
}
static int danger_level(struct ssx3_danger_manager *d,struct ssx3_player_manager *m,unsigned slot,int32_t *out)
{
 int32_t level=(int32_t)d->group_count[slot];if(!level){*out=0;return 0;}
 const float *p=m->players[slot]->motion.position;
 if(d->avalanche_count){
  struct ssx3_gameplay_world *gw=m->gameplay?m->gameplay->world:NULL;
  if(!gw||!gw->render||!gw->parent.grid.world.avalanche)return ENODATA;
  struct ssx3_avalanche_sound_aggregate v;int e=ssx3_avalanche_sound_aggregate(gw->parent.grid.world.avalanche,p,gw->render->particle_zero_37e0a0,&v);if(e)return e;
  double threshold=ssx3_native_pc24_mul_pair_extended(tuning.avalanche_near,100.0f);
  enum ssx3_numeric_order c=ssx3_native_pc24_compare_registers(threshold,ssx3_native_pc24_load_extended(v.distance));
  int32_t candidate=1;if(c==SSX3_NUM_GREATER)candidate=3;else {
   threshold=ssx3_native_pc24_mul_pair_extended(tuning.avalanche_far,100.0f);
   c=ssx3_native_pc24_compare_registers(threshold,ssx3_native_pc24_load_extended(v.distance));if(c==SSX3_NUM_GREATER)candidate=2;
  }
  if(candidate>level){*out=candidate;return 0;}
 }
 if(level>=2){uint32_t remaining=d->count;
  for(unsigned i=0;i<64&&remaining;i++)if(d->states[i]!=2){--remaining;const struct ssx3_danger_hazard *h=&d->hazards[i];
   float r=ssx3_native_original_mul_f32(h->radius,h->radius),v[3];
   for(unsigned j=0;j<3;j++){float x=ssx3_native_original_sub_f32(h->position[j],p[j]);v[j]=ssx3_native_original_mul_f32(x,x);}
   enum ssx3_numeric_order x=ssx3_native_original_compare_f32(v[0],r),y=ssx3_native_original_compare_f32(v[1],r);
   if(x!=SSX3_NUM_GREATER&&y!=SSX3_NUM_GREATER){double sum=ssx3_native_pc24_add_registers(ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(v[2]),ssx3_native_pc24_load_extended(v[1])),ssx3_native_pc24_load_extended(v[0]));
    if(ssx3_native_pc24_compare_registers(sum,ssx3_native_pc24_load_extended(r))!=SSX3_NUM_GREATER){*out=level;return 0;}}
  }
 }
 *out=1;return 0;
}
static int acquire_frame_world(struct ssx3_danger_manager *d,struct ssx3_player_manager *m)
{
 if(!d->active&&!d->count)return 0;
 if(!m->gameplay||!m->gameplay->world)return ENODATA;
 struct ssx3_grid_world *grid=&m->gameplay->world->parent.grid.world;
 if(grid->danger_frame_borrowers==UINT_MAX)return EOVERFLOW;
 struct ssx3_grid_dynamic_object_pool *dynamic=m->gameplay->dynamic_objects;
 if(dynamic&&dynamic->danger_frame_borrowers==UINT_MAX)return EOVERFLOW;
 if(d->count&&!m->gameplay->actor_registry)return ENODATA;
 struct ssx3_grid_actor_process *actors=m->gameplay->actor_registry?&m->gameplay->actor_registry->actors:NULL;
 if(actors&&actors->danger_frame_borrowers==UINT_MAX)return EOVERFLOW;
 int e=ssx3_gameplay_world_acquire_player(m->gameplay->world);if(e)return e;
 d->frame_world=m->gameplay->world;if(dynamic){++dynamic->danger_frame_borrowers;d->frame_dynamic=dynamic;}++grid->danger_frame_borrowers;d->frame_grid=grid;if(actors){++actors->danger_frame_borrowers;d->frame_actors=actors;}return 0;
}
int ssx3_danger_frame(struct ssx3_danger_manager *d)
{
 if(!d||!d->context)return EINVAL;
 if(d->frame_cancel.active)return EBUSY;
 if(d->registration_error)return d->registration_error;
 struct ssx3_player_manager *m=d->context;
 if(m->player_count<0||m->player_count>6||m->human_count<0||m->human_count>2||
    m->computer_count<0||m->computer_count>5||m->computer_actor_count<0||m->computer_actor_count>5)return ENODATA;
 if(!d->frame_stage){
  if(d->active){
   if(!m->player_count)return ENODATA;unsigned slot=d->flags<(uint32_t)m->player_count?d->flags:0;
   struct ssx3_player *p=m->players[slot];if(!p)return ENODATA;
   int known=0;for(int j=0;j<m->human_count;j++)if(m->humans[j]==p)known=1;
   for(int j=0;j<m->computer_count;j++)if(m->computers[j]==p)known=1;
   for(int j=0;j<m->computer_actor_count;j++)if(m->computer_actors[j]==p)known=1;
   if(!known)return ENOTSUP;
   int32_t severity=0;
   for(struct ssx3_danger_secondary *n=d->active;n;n=n->next){
    struct ssx3_grid_object *o=resolve(m,(uint32_t)n->identifier);if(!o)return ENODATA;
    if(player_match(p,key(o))&&severity<n->severity)severity=n->severity;
   }
   int e=acquire_frame_world(d,m);if(e)return e;
   if(severity){d->group_count[slot]=(uint32_t)severity;d->group_timer[slot]=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(tuning.group_hold,60.0f));}
   d->frame_slot=slot;d->frame_stage=1;
  }else {int e=acquire_frame_world(d,m);if(e)return e;d->frame_stage=2;}
 }
 if(d->frame_stage==1){int32_t level;int e=danger_level(d,m,d->frame_slot,&level);if(e)return e;
  d->group_state[d->frame_slot]=(uint32_t)level;d->frame_stage=2;}
 if(d->frame_stage==2){
  for(unsigned i=0;i<6;i++)if(d->group_count[i]&&!--d->group_timer[i])d->group_count[i]=d->group_state[i]=0;
  d->frame_index=0;d->frame_remaining=d->count;d->frame_stage=3;
 }
 while(d->frame_stage!=5&&d->frame_index<64&&(d->frame_stage==4||d->frame_remaining)){unsigned i=d->frame_index;
  if(d->frame_stage==3){
   if(d->states[i]==2){++d->frame_index;continue;}
   --d->frame_remaining;
   if(d->states[i]==1){d->hazards[i].lifetime=ssx3_native_original_sub_f32(d->hazards[i].lifetime,0x1.111112p-6f);
    enum ssx3_numeric_order c=ssx3_native_original_compare_f32(d->hazards[i].lifetime,0.0f);
    if(c==SSX3_NUM_LESS||c==SSX3_NUM_EQUAL){d->states[i]=2;--d->count;++d->frame_index;continue;}}
   d->frame_stage=4;
  }
  struct ssx3_grid_object *o=resolve(m,(uint32_t)d->identifiers[i]);if(!o)return ENODATA;
  int inactive,e=actor_unavailable(o->actor,&inactive);if(e)return e;
  if(inactive)d->states[i]=1;else {e=actor_position(o->actor,d->hazards[i].position);if(e)return e;}
  ++d->frame_index;d->frame_stage=3;
 }
 d->frame_stage=5;
 if(d->frame_actors){--d->frame_actors->danger_frame_borrowers;d->frame_actors=NULL;}
 if(d->frame_dynamic){if(!d->frame_dynamic->danger_frame_borrowers)return EINVAL;--d->frame_dynamic->danger_frame_borrowers;d->frame_dynamic=NULL;}
 if(d->frame_grid){if(!d->frame_grid->danger_frame_borrowers)return EINVAL;--d->frame_grid->danger_frame_borrowers;d->frame_grid=NULL;}
 if(d->frame_world){int e=ssx3_gameplay_world_release_player(d->frame_world);if(e)return e;d->frame_world=NULL;}
 d->frame_stage=0;return 0;
}

int ssx3_danger_busy(const struct ssx3_danger_manager *d)
{return d&&(d->frame_stage!=0||d->frame_cancel.active);}
/* Release only native lifetime loans: committed Source groups, timer ticks,
 * and processed hazards remain committed. The caller abandons this frame. */
int ssx3_danger_frame_abort_continue(struct ssx3_danger_manager *d,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!d)return EINVAL;
 struct ssx3_runtime_cancel *c=&d->frame_cancel;ssx3_runtime_cancel_begin(c,0);
 if(d->frame_actors){if(!d->frame_actors->danger_frame_borrowers)return ssx3_runtime_cancel_pending(c,out,EINVAL);
  --d->frame_actors->danger_frame_borrowers;d->frame_actors=NULL;}
 if(d->frame_dynamic){if(!d->frame_dynamic->danger_frame_borrowers)return ssx3_runtime_cancel_pending(c,out,EINVAL);
  --d->frame_dynamic->danger_frame_borrowers;d->frame_dynamic=NULL;}
 if(d->frame_grid){if(!d->frame_grid->danger_frame_borrowers)return ssx3_runtime_cancel_pending(c,out,EINVAL);
  --d->frame_grid->danger_frame_borrowers;d->frame_grid=NULL;}
 if(d->frame_world){int e=ssx3_gameplay_world_release_player(d->frame_world);if(e)return ssx3_runtime_cancel_pending(c,out,e);d->frame_world=NULL;}
 d->frame_stage=0;return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_danger_frame_abort(struct ssx3_danger_manager *d)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_danger_frame_abort_continue(d,&out);return out.operation_error?out.operation_error:e;}
