#include "rendering/scene/grid_effect_groups.h"
#include "replay/replay_frames.h"
#include "rendering/effects/particle_emitter_draw.h"
#include "scene/particles/curve.h"
#include "grid/world/world.h"
#include "grid/objects/dynamic_object_pool.h"
#include "grid/objects/object.h"
#include "rendering/renderer/owner.h"
#include "services/process/game_process_context.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
struct effect_entry {uint32_t handle;struct ssx3_grid_object *dynamic_loan;};
struct ssx3_grid_effect_group {
 struct ssx3_grid_effect_descriptor descriptor;
 struct ssx3_particle_emitter emitter;
 struct ssx3_particle_bounds initial_bounds;
 float initial_target[4];
 struct effect_entry *entries;int32_t capacity,count;
 int failure;
};
int ssx3_grid_effect_groups_construct(struct ssx3_grid_effect_groups *g,struct ssx3_grid_world *w,struct ssx3_render_world *r,struct ssx3_grid_dynamic_object_pool **objects)
{
 if(!g||g->constructed||!w||!r||!r->renderer)return EINVAL;
 memset(g,0,sizeof *g);g->world=w;g->render=r;g->objects=objects;g->constructed=1;return 0;
}
static int open_slot(struct ssx3_grid_effect_groups *g,unsigned slot,const struct ssx3_grid_effect_descriptor *descriptor,int32_t capacity)
{
 if(!g||!g->constructed||!descriptor||slot>=4||capacity<0)return EINVAL;
 if(!g->world||!g->world->world)return ENODATA;
 if(g->failure)return g->failure;if(g->slots[slot])return 0; /* 1D53B0 genuine occupied decline */
 if((size_t)capacity>SIZE_MAX/sizeof(struct effect_entry))return EOVERFLOW;
 struct ssx3_grid_effect_group *v=calloc(1,sizeof *v);if(!v)return ENOMEM;
 g->slots[slot]=v;v->descriptor=*descriptor;v->capacity=capacity;
 if(capacity){v->entries=calloc((size_t)capacity,sizeof *v->entries);if(!v->entries)return g->failure=v->failure=ENOMEM;
 }
 struct ssx3_particle_emitter_parameters p={0};memcpy(&p,descriptor,sizeof *descriptor);
 /* Source descriptor word6 is radius and word51 is radius_end; the shared
  * native emitter parameters expose those two fields in the opposite order. */
 memcpy(&p.radius,&descriptor->words[6],4);memcpy(&p.radius_end,&descriptor->words[51],4);
 int e=ssx3_particle_emitter_configure(&v->emitter,&p,g->render->identity_matrix,g->render->zero_vector,&g->render->random);
 if(e)return g->failure=v->failure=e;
 v->initial_bounds=v->emitter.bounds;memcpy(v->initial_target,v->emitter.curve.target_origin,16);v->initial_target[3]=0.0f;return 0;
}
int ssx3_grid_effect_groups_open_slot(struct ssx3_grid_effect_groups *g,unsigned slot,const struct ssx3_grid_effect_descriptor *descriptor,int32_t capacity)
{if(g&&g->snapshot_stage)return EBUSY;return open_slot(g,slot,descriptor,capacity);}
int ssx3_grid_effect_groups_add(struct ssx3_grid_effect_groups *g,unsigned slot,uint32_t handle)
{
 if(!g||!g->constructed||slot>=4)return EINVAL;if(g->snapshot_stage)return EBUSY;if(!g->world||!g->world->world)return ENODATA;if(g->failure)return g->failure;
 struct ssx3_grid_effect_group *v=g->slots[slot];if(!v)return ENODATA;
 if(v->count<v->capacity){
  struct ssx3_grid_object *loan=NULL;
  if((uint8_t)handle==0x80){
   if(!g->objects||!*g->objects||!(*g->objects)->slots)return ENODATA;
   loan=ssx3_grid_dynamic_object_find(*g->objects,handle);if(!loan)return ENODATA;
   if(!ssx3_grid_object_query_retain(loan))return EBUSY;
  }
  v->entries[v->count++]=(struct effect_entry){handle,loan};
 }return 0;
}
int ssx3_grid_effect_groups_remove(struct ssx3_grid_effect_groups *g,unsigned slot,uint32_t handle)
{
 if(!g||!g->constructed||slot>=4)return EINVAL;if(g->snapshot_stage)return EBUSY;
 struct ssx3_grid_effect_group *v=g->slots[slot];if(!v)return ENODATA;
 for(int32_t i=0;i<v->count;i++)if(v->entries[i].handle==handle){
  if(v->entries[i].dynamic_loan)ssx3_grid_object_query_release(v->entries[i].dynamic_loan);
  int32_t last=--v->count;if(i<last)v->entries[i]=v->entries[last];
  v->entries[last]=(struct effect_entry){0};break;}return 0;
}
int ssx3_grid_effect_groups_remove_category(struct ssx3_grid_effect_groups *g,uint8_t category)
{
 if(!g||!g->constructed)return EINVAL;if(g->snapshot_stage)return EBUSY;
 for(unsigned j=0;j<4;j++){struct ssx3_grid_effect_group *v=g->slots[j];if(!v)continue;
  for(int32_t i=0;i<v->count;){if((uint8_t)v->entries[i].handle==category){
   if(v->entries[i].dynamic_loan)ssx3_grid_object_query_release(v->entries[i].dynamic_loan);
   int32_t last=--v->count;if(i<last)v->entries[i]=v->entries[last];v->entries[last]=(struct effect_entry){0};
  }else ++i;}}
 return 0;
}
int ssx3_grid_effect_groups_frame(struct ssx3_grid_effect_groups *g,const struct ssx3_native_game_process_context *process)
{
 if(!g||!g->constructed||!process)return EINVAL;if(g->snapshot_stage)return EBUSY;if(!g->world||!g->world->world)return ENODATA;if(g->failure)return g->failure;
 for(unsigned i=0;i<4;i++)if(g->slots[i]){int32_t frequency;int e=ssx3_native_game_process_frequency(process,&frequency);if(e)return e;
  e=ssx3_particle_emitter_frame(&g->slots[i]->emitter,frequency);if(e)return g->failure=e;}
 return 0;
}
static struct ssx3_grid_object *resolve(struct ssx3_grid_effect_groups *g,uint32_t key)
{
 struct ssx3_grid_world *w=g->world;
 unsigned category=(uint8_t)key;size_t index=key>>8;
 if(g->objects&&*g->objects&&category==(*g->objects)->category)return ssx3_grid_dynamic_object_find(*g->objects,key);
 struct ssx3_world_resource_collection *c=category==255?w->shared:category<w->category_count?w->categories[category]:NULL;
 return c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
}
static int draw_groups(struct ssx3_grid_effect_groups *g,struct ssx3_renderer *r,int sampled)
{
 if(!g||!g->constructed||!r)return EINVAL;if(g->snapshot_stage)return EBUSY;if(!g->world||!g->world->world)return ENODATA;if(g->failure)return g->failure;
 for(unsigned i=0;i<4;i++){struct ssx3_grid_effect_group *v=g->slots[i];if(!v)continue;
  for(int32_t j=0;j<v->count;j++){struct ssx3_grid_object *o=v->entries[j].dynamic_loan?v->entries[j].dynamic_loan:resolve(g,v->entries[j].handle);if(!o)continue;
   struct ssx3_particle_emitter local,*emitter=&v->emitter;
   if(sampled){local=v->emitter;emitter=&local;}
   __m128 pos=_mm_loadu_ps(o->draw.lighting_subject.transform+12);
   _mm_storeu_ps(emitter->bounds.minimum,_mm_add_ps(_mm_loadu_ps(v->initial_bounds.minimum),pos));
   _mm_storeu_ps(emitter->bounds.maximum,_mm_add_ps(_mm_loadu_ps(v->initial_bounds.maximum),pos));
   _mm_storeu_ps(emitter->curve.target_origin,_mm_add_ps(_mm_loadu_ps(v->initial_target),pos));
   int e=ssx3_particle_emitter_draw(emitter,g->render,r);if(e){if(!sampled)g->failure=e;return e;}
  }}return 0;
}
int ssx3_grid_effect_groups_draw(struct ssx3_grid_effect_groups *g,struct ssx3_renderer *r)
{return draw_groups(g,r,0);}
int ssx3_grid_effect_groups_sample(struct ssx3_grid_effect_groups *g,struct ssx3_renderer *r)
{return draw_groups(g,r,1);}
int ssx3_grid_effect_groups_restart(struct ssx3_grid_effect_groups *g)
{
 if(!g||!g->constructed)return EINVAL;if(g->snapshot_stage)return EBUSY;if(g->failure)return g->failure;
 for(unsigned i=0;i<4;i++)if(g->slots[i]){for(int32_t j=0;j<g->slots[i]->count;j++)if(g->slots[i]->entries[j].dynamic_loan)ssx3_grid_object_query_release(g->slots[i]->entries[j].dynamic_loan);
  free(g->slots[i]->entries);free(g->slots[i]);g->slots[i]=NULL;}return 0;
}
int ssx3_grid_effect_groups_close(struct ssx3_grid_effect_groups *g)
{
 if(!g)return EINVAL;if(!g->constructed)return 0;int saved=g->failure;g->failure=0;g->snapshot_stage=0;
 int e=ssx3_grid_effect_groups_restart(g);g->failure=saved;if(e)return e;
 g->world=NULL;g->render=NULL;g->objects=NULL;g->constructed=0;return 0;
}

#include "rendering/scene/grid_effect_groups_snapshot.inc"
