#include "rendering/scene/grid_crowd3d.h"
#include "replay/replay_frames.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "services/process/game_process_context.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "grid/objects/dynamic_object_pool.h"
#include "grid/class4/motion.h"
#include "grid/world/sections.h"
#include "grid/world/scheduler.h"
#include "scene/patches/material.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/matrix_math.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
struct crowd_entry { uint32_t handle,frame; struct ssx3_grid_object *loan; };
struct crowd_group {
 uint32_t key,anchor; size_t count,part_count,binding_count,frame_count;
 struct crowd_entry entries[32];
 struct ssx3_grid_object *anchor_loan;
 struct ssx3_grid_class4_motion *motion;float (*matrices)[16];
 struct ssx3_patch_binding overrides[8],*bindings[8];
 float time,step,duration;
};
struct ssx3_grid_crowd3d {struct ssx3_native_gameplay_state *game;struct crowd_group group[5];int failure;unsigned snapshot_stage;uint32_t snapshot_keys[5];unsigned char snapshot_groups[5][0x10c];};
static struct ssx3_grid_object *resolve(struct ssx3_grid_crowd3d *c,uint32_t key)
{
 struct ssx3_grid_world *w=&c->game->world->parent.grid.world;unsigned category=(uint8_t)key;size_t index=key>>8;
 if(c->game->dynamic_objects&&category==c->game->dynamic_objects->category)return ssx3_grid_dynamic_object_find(c->game->dynamic_objects,key);
 struct ssx3_world_resource_collection *v=category==255?w->shared:category<w->category_count?w->categories[category]:NULL;
 return v&&v->slots[3]&&index<v->count[3]?v->slots[3][index].object:NULL;
}
static void release_group(struct crowd_group *g)
{
 for(unsigned i=0;i<32;i++)if(g->entries[i].loan)ssx3_grid_object_query_release(g->entries[i].loan);
 if(g->anchor_loan)ssx3_grid_object_query_release(g->anchor_loan);
 free(g->motion);free(g->matrices);memset(g,0,sizeof *g);g->key=g->anchor=UINT32_MAX;
 for(unsigned i=0;i<32;i++)g->entries[i].handle=UINT32_MAX;
}
int ssx3_grid_crowd3d_open(struct ssx3_grid_crowd3d **out,struct ssx3_native_gameplay_state *game)
{
 if(!out||*out||!game||!game->world||!game->process||!game->world->render)return EINVAL;
 struct ssx3_grid_crowd3d *c=calloc(1,sizeof *c);if(!c)return ENOMEM;c->game=game;
 for(unsigned i=0;i<5;i++){c->group[i].key=c->group[i].anchor=UINT32_MAX;for(unsigned j=0;j<32;j++)c->group[i].entries[j].handle=UINT32_MAX;}
 *out=c;return 0;
}
/* 1D56F0 uses group-local matrices: root is local, children compose
 * the already produced parent. Only the translation row receives scale. */
static int update(struct crowd_group *g,struct ssx3_grid_object *anchor)
{
 const struct ssx3_patch_model *m=&anchor->model->model;
 for(size_t i=0;i<g->part_count;i++){
  const struct ssx3_patch_model_part *p=&m->parts[i];float local[16];int e;
  if(p->secondary){e=ssx3_grid_class4_motion_pose(&g->motion[i],g->time,local);if(e)return e;}
  else {if(!p->transform)return ENODATA;memcpy(local,p->transform,sizeof local);}
  __m128 row=_mm_loadu_ps(local+12),scale=_mm_set_ps(1.0f,anchor->draw.scale,anchor->draw.scale,anchor->draw.scale);
  __asm__ volatile("mulps %1, %0" : "+x"(row) : "x"(scale));_mm_storeu_ps(local+12,row);
  if(p->parent==-1)memcpy(g->matrices[i],local,sizeof local);
  else {if(p->parent<0||(size_t)p->parent>=i)return ENODATA;memcpy(g->matrices[i],g->matrices[p->parent],sizeof local);ssx3_native_matrix_multiply(g->matrices[i],local);}
 }return 0;
}
static int initialize(struct ssx3_grid_crowd3d *c,struct crowd_group *g,struct ssx3_grid_object *o)
{
 if(!ssx3_patch_model_crowd_binding_ready(o->model))return EBUSY;
 const struct ssx3_patch_model *m=&o->model->model;int32_t frequency;int e=ssx3_native_game_process_frequency(c->game->process,&frequency);if(e)return e;
 if(m->part_count<0||(size_t)m->part_count>m->part_capacity||((size_t)m->part_count&&!m->parts)||o->model->binding_count>8)return ENOTSUP;
 if(!ssx3_grid_object_query_retain(o))return EBUSY;g->anchor_loan=o;g->anchor=o->draw.lighting_subject.handle;
 g->part_count=(size_t)m->part_count;g->duration=m->source_2c;
 g->step=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),ssx3_native_original_i32_f32(frequency)));
 if(g->part_count){g->motion=calloc(g->part_count,sizeof *g->motion);g->matrices=calloc(g->part_count,sizeof *g->matrices);if(!g->motion||!g->matrices)return ENOMEM;}
 for(size_t i=0;i<g->part_count;i++)if(m->parts[i].secondary){e=ssx3_grid_class4_motion_bind(&g->motion[i],m->parts[i].secondary);if(e)return e;}
 g->binding_count=o->model->binding_count;
 for(size_t i=0;i<g->binding_count;i++){
  struct ssx3_patch_binding *b=o->model->bindings[i];if(!b)return ENODATA;struct ssx3_patch_material *material=(void *)b;
  if(material->tail){if(!material->animation_valid||!material->animation_count)return ENODATA;
   if(!g->frame_count)g->frame_count=material->animation_count;
   g->overrides[i].flags=b->flags;g->overrides[0].texture[1]=-1;g->overrides[i].texture[0]=material->animation_frames[0];g->bindings[i]=&g->overrides[i];
  }else g->bindings[i]=b;
 }
 return update(g,o);
}
int ssx3_grid_crowd3d_change(struct ssx3_grid_crowd3d *c,struct ssx3_grid_object *o,int32_t op)
{
 if(!c||!o||!o->model)return EINVAL;if(c->failure)return c->failure;if(c->snapshot_stage)return EBUSY;if(op!=0&&op!=1)return 0;
 uint32_t key=o->model->source_key>>8,handle=o->draw.lighting_subject.handle;struct crowd_group *g=NULL;
 for(unsigned i=0;i<5;i++)if(c->group[i].key==key){g=&c->group[i];break;}
 if(op==1){if(!g)return 0;for(unsigned i=0;i<32;i++)if(g->entries[i].handle==handle){
   o->draw.lighting_subject.flags=(o->draw.lighting_subject.flags&~4u)|2u;o->spatial.kind=o->draw.lighting_subject.flags;
   if(g->entries[i].loan)ssx3_grid_object_query_release(g->entries[i].loan);g->entries[i].handle=UINT32_MAX;g->entries[i].loan=NULL;
   if(!--g->count)release_group(g);break;}return 0;}
 if(!g){for(unsigned i=0;i<5;i++)if(c->group[i].key==UINT32_MAX){g=&c->group[i];g->key=key;break;}if(!g)return 0;}
 unsigned index=0;while(index<32&&g->entries[index].handle!=UINT32_MAX)++index;if(index==32)return 0;
 if(!g->count){int e=initialize(c,g,o);if(e)return c->failure=e;}
 struct ssx3_grid_object *loan=NULL;if((uint8_t)handle==0x80){if(!ssx3_grid_object_query_retain(o))return c->failure=EBUSY;loan=o;}
 uint32_t frame=g->frame_count?ssx3_game_random_next(&c->game->world->render->random)%(uint32_t)g->frame_count:0;
 g->entries[index]=(struct crowd_entry){handle,frame,loan};++g->count;
 o->draw.lighting_subject.flags=(o->draw.lighting_subject.flags&~2u)|4u;o->spatial.kind=o->draw.lighting_subject.flags;return 0;
}
int ssx3_grid_crowd3d_remove_category(struct ssx3_grid_crowd3d *c,uint8_t category)
{
 if(!c)return EINVAL;if(c->snapshot_stage)return EBUSY;for(unsigned i=0;i<5;i++)for(unsigned j=0;j<32;j++){
  uint32_t h=c->group[i].entries[j].handle;if(h!=UINT32_MAX&&(uint8_t)h==category){struct ssx3_grid_object *o=resolve(c,h);if(!o)return ENODATA;int e=ssx3_grid_crowd3d_change(c,o,1);if(e)return e;}}
 return 0;
}
int ssx3_grid_crowd3d_frame(struct ssx3_grid_crowd3d *c)
{
 if(!c)return EINVAL;if(c->snapshot_stage)return EBUSY;if(c->failure)return c->failure;
 for(unsigned i=0;i<5;i++){struct crowd_group *g=&c->group[i];if(g->key==UINT32_MAX)continue;
  struct ssx3_grid_object *o=resolve(c,g->anchor);if(!o||o!=g->anchor_loan)return c->failure=ENODATA;
  g->time=ssx3_native_original_add_f32(g->step,g->time);
  if(ssx3_native_original_compare_f32(g->time,g->duration)==SSX3_NUM_GREATER)g->time=ssx3_native_original_sub_f32(g->time,g->duration);
  int e=update(g,o);if(e)return c->failure=e;
 }return 0;
}
int ssx3_grid_crowd3d_bindings_match(const struct ssx3_grid_crowd3d *c,const struct ssx3_patch_model *m,struct ssx3_patch_binding **p,size_t n)
{if(!c)return 0;for(unsigned i=0;i<5;i++){const struct crowd_group *g=&c->group[i];if(g->anchor_loan&&g->anchor_loan->model&&&g->anchor_loan->model->model==m&&p==g->bindings&&n==g->binding_count)return 1;}return 0;}
size_t ssx3_grid_crowd3d_object_loans(const struct ssx3_grid_crowd3d *c,const struct ssx3_grid_object *object)
{
 if(!c||!object)return 0;size_t count=0;
 for(unsigned i=0;i<5;i++){const struct crowd_group *g=&c->group[i];
  if(g->anchor_loan==object)++count;
  for(unsigned j=0;j<32;j++)if(g->entries[j].loan==object)++count;
 }
 return count;
}
int ssx3_grid_crowd3d_restart(struct ssx3_grid_crowd3d *c)
{if(!c)return EINVAL;if(c->snapshot_stage)return EBUSY;if(c->failure)return c->failure;for(unsigned i=0;i<5;i++)release_group(&c->group[i]);return 0;}
int ssx3_grid_crowd3d_close(struct ssx3_grid_crowd3d **p)
{if(!p)return EINVAL;if(!*p)return 0;for(unsigned i=0;i<5;i++)release_group(&(*p)->group[i]);free(*p);*p=NULL;return 0;}
int ssx3_grid_crowd3d_draw(struct ssx3_grid_crowd3d *c,struct ssx3_renderer *r,struct ssx3_patch_source_world *world)
{
 if(!c||!r||!world)return EINVAL;if(c->snapshot_stage)return EBUSY;if(c->failure)return c->failure;
 struct ssx3_native_grid_actor *grid=&c->game->world->parent.grid;
 for(unsigned i=0;i<5;i++){struct crowd_group *g=&c->group[i];if(g->key==UINT32_MAX)continue;
  struct ssx3_grid_object *anchor=resolve(c,g->anchor);if(!anchor||anchor!=g->anchor_loan)return c->failure=ENODATA;
  for(unsigned j=0;j<32;j++){struct crowd_entry *entry=&g->entries[j];if(entry->handle==UINT32_MAX)continue;
   struct ssx3_grid_object *o=resolve(c,entry->handle);if(!o||!o->model)return c->failure=ENODATA;
   unsigned section=(o->key>>8)&255u;int16_t group=(int16_t)(o->key>>16);
   if(section!=255){if(!grid->sections.sections||grid->sections.scheduler!=&grid->scheduler||!grid->scheduler.descriptor)return ENODATA;
    if(section>=grid->scheduler.descriptor->section_count)return ERANGE;if(grid->sections.sections[section].state!=6)continue;
    if(!grid->scheduler.groups)return ENODATA;if(group<0||(size_t)group>=grid->scheduler.descriptor->group_count)return ERANGE;
    if(grid->scheduler.groups[group].state!=3)continue;}
   if(!ssx3_patch_model_crowd_binding_ready(anchor->model)||!ssx3_patch_model_crowd_binding_ready(o->model))return EBUSY;
   if(g->frame_count>1){
    if(o->model!=anchor->model)return ENOTSUP;
    for(size_t k=0;k<g->binding_count;k++){struct ssx3_patch_material *m=(void *)anchor->model->bindings[k];
     if(m->tail){if(!m->animation_valid||entry->frame>=m->animation_count)return ENOTSUP;g->overrides[k].texture[0]=m->animation_frames[entry->frame];}}
    struct ssx3_patch_model_request q={.object=&o->draw,.bindings=g->bindings,.binding_count=g->binding_count,
     .crowd_owner=c,.transform=o->draw.lighting_subject.transform,.blend=1.0f,.part_transforms=(const float (*)[16])g->matrices,.part_transform_count=g->part_count};
    if(!ssx3_renderer_submit_patch_model(r,world,&q))return r->native_error?r->native_error:EIO;
   }else {
    struct ssx3_patch_model_request q={.object=&o->draw,.bindings=o->model->bindings,.binding_count=o->model->binding_count,
     .transform=o->draw.lighting_subject.transform,.blend=1.0f,.part_transforms=(const float (*)[16])g->matrices,.part_transform_count=g->part_count};
    if(!ssx3_renderer_submit_patch_model(r,world,&q))return r->native_error?r->native_error:EIO;
   }
  }
 }return 0;
}

#include "rendering/scene/grid_crowd3d_snapshot.inc"
