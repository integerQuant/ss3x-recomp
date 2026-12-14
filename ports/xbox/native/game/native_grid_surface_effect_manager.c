#include "native_grid_surface_effect_manager.h"
#include "native_grid_object.h"
#include "native_fixed_clock.h"
#include "native_patch_model_asset.h"
#include <errno.h>
#include <string.h>
int ssx3_surface_effect_find_entry(struct ssx3_surface_effect_manager *m,
 const struct ssx3_grid_object *object,const struct ssx3_surface_effect_configuration *config,
 struct ssx3_surface_effect_entry **out)
{
 if(!m||!object||!object->model||!config||!out)return EINVAL;*out=NULL;
 if(m->snapshot_active)return EBUSY;
 for(unsigned i=0;i<15;i++){struct ssx3_surface_effect_entry *e=&m->entries[i];
  if(e->object_count&&e->model_key==object->model->source_key&&
     !memcmp(&e->config,config,sizeof *config)){*out=e;return 0;}}
 for(unsigned i=0;i<15;i++)if(!m->entries[i].object_count&&!m->entries[i].strip.drawable&&!m->entries[i].strip.positions){*out=&m->entries[i];return 0;}
 return 0;
}
int ssx3_surface_effect_remove_object(struct ssx3_surface_effect_manager *m,
 const struct ssx3_grid_object *object,int *found)
{
 if(!m||!object||!object->model||!found)return EINVAL;*found=0;
 if(m->snapshot_active)return EBUSY;
 if(m->pending_release){
  if(m->pending_model_key!=object->model->source_key||m->pending_handle!=object->draw.lighting_subject.handle)return EBUSY;
  *found=1;if(!ssx3_mesh_strip_effect_release(&m->pending_release->strip))return EBUSY;
  m->pending_release=NULL;return 0;
 }
 for(unsigned i=0;i<15;i++){struct ssx3_surface_effect_entry *e=&m->entries[i];
  if(!e->object_count||e->model_key!=object->model->source_key)continue;
  for(size_t j=0;j<e->object_count;j++)if(e->objects[j]&&e->objects[j]->draw.lighting_subject.handle==object->draw.lighting_subject.handle){
   struct ssx3_grid_object *removed=e->objects[j];e->objects[j]=e->objects[--e->object_count];e->objects[e->object_count]=NULL;
   ssx3_grid_object_query_release(removed);*found=1;
   if(!e->object_count)e->snapshot_restored=0;
   if(!e->object_count&&!ssx3_mesh_strip_effect_release(&e->strip)){
    m->pending_release=e;m->pending_model_key=object->model->source_key;
    m->pending_handle=object->draw.lighting_subject.handle;return EBUSY;
   }
   return 0;
  }
 }
 return 0;
}

#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_game_services.h"
#include "native_renderer_owner.h"
#include "native_renderer_numeric.h"
/* 1D9500 performs the actual kind-0 service access even though 12B610
 * discards its value before reading the selected course's peak. */
int ssx3_surface_effect_advance_clock(struct ssx3_surface_effect_manager *m)
{
 if(!m||!m->process||!m->render||!m->process->frontend||!m->process->frontend->services)return EINVAL;
 if(m->snapshot_active||m->retiring||m->pending_add||m->pending_release)return EBUSY;
 struct ssx3_native_game_process_context *p=m->process;int present;
 int e=ssx3_game_services_kind_access(p->frontend->services,0,&present);if(e)return e;
 int course=p->game_mode.selection.course;if(course<0||course>=23)return ERANGE;
 int32_t source_peak=p->game_mode.map_catalog.course_peak[course];uint32_t peak_bits;memcpy(&peak_bits,&source_peak,4);
 ++peak_bits;int32_t peak;memcpy(&peak,&peak_bits,4);
 const struct ssx3_surface_effect_tuning *t=&p->surface_effect_tuning;
 float range=peak>=1&&peak<=3?t->peak[peak-1]:0.15f;
 int32_t frequency;e=ssx3_native_game_process_frequency(p,&frequency);if(e)return e;
 m->update_rate=frequency>0?(uint32_t)frequency:0;
 float stored_frequency=ssx3_native_original_i32_f32(frequency);
 double q=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),stored_frequency);
 m->elapsed=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(q,m->elapsed));
 enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(m->elapsed,1.0f);
 if(elapsed==SSX3_NUM_EQUAL||elapsed==SSX3_NUM_GREATER){
  m->elapsed=ssx3_native_original_sub_f32(m->elapsed,1.0f);
  m->base=ssx3_native_original_add_f32(m->delta,m->base);
  float lower=ssx3_native_original_negate_f32(range);
  m->delta=ssx3_native_pc24_store_extended(ssx3_game_random_range(&m->render->random,lower,range));
  double sum=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(m->delta),m->base);
  if(ssx3_native_pc24_compare_registers(sum,ssx3_native_pc24_load_extended(t->lower))==SSX3_NUM_LESS)
   m->delta=ssx3_native_original_sub_f32(t->lower,m->base);
  sum=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(m->delta),m->base);
  if(ssx3_native_pc24_compare_registers(sum,ssx3_native_pc24_load_extended(t->upper))==SSX3_NUM_GREATER)
   m->delta=ssx3_native_original_sub_f32(t->upper,m->base);
 }
 double current=ssx3_native_pc24_mul_pair_extended(m->delta,m->elapsed);
 m->current=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(current,m->base));
 return 0;
}

#include "native_gameplay_owner.h"
#include <stdlib.h>
static struct ssx3_game_effect_result manager_before(struct ssx3_game_effect_node *a,const struct ssx3_game_effect_node *b)
{(void)a;(void)b;return (struct ssx3_game_effect_result){.consumed=1};}
static struct ssx3_game_effect_result manager_replace(struct ssx3_game_effect_node *a,struct ssx3_game_effect_node *b)
{return manager_before(a,b);}
static struct ssx3_game_effect_result manager_destroy(struct ssx3_game_effect_node *node)
{
 struct ssx3_surface_effect_manager *m=(struct ssx3_surface_effect_manager *)node;
 if(m->actor_borrowers||m->snapshot_active||m->pending_add||m->pending_release)return (struct ssx3_game_effect_result){.native_error=EBUSY};
 m->retiring=1;
 for(unsigned i=0;i<15;i++){
  struct ssx3_surface_effect_entry *entry=&m->entries[i];
  if(!ssx3_mesh_strip_effect_release(&entry->strip))return (struct ssx3_game_effect_result){.native_error=EBUSY};
  for(size_t j=0;j<entry->object_count;j++)if(entry->objects[j])ssx3_grid_object_query_release(entry->objects[j]);
  entry->object_count=0;memset(entry->objects,0,sizeof entry->objects);
 }
 ssx3_game_effect_node_detach(node);if(m->parent&&m->parent->surface_effects==m)m->parent->surface_effects=NULL;
 free(m);return (struct ssx3_game_effect_result){.consumed=1};
}
static int draw_surfaces(struct ssx3_surface_effect_manager *,struct ssx3_renderer *,struct ssx3_patch_source_world *,uint64_t);
static int draw_node(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_draw_context *c)
{if(!c)return EINVAL;return draw_surfaces((struct ssx3_surface_effect_manager *)n,c->renderer,c->world,c->sample_ns);}
static int update_node(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_frame_context *c)
{(void)c;return ssx3_surface_effect_manager_update((struct ssx3_surface_effect_manager *)n);}
static int spatial_node(struct ssx3_game_effect_node *n){(void)n;return 0;}
static const struct ssx3_game_effect_ops manager_ops={manager_destroy,manager_before,manager_replace,draw_node,update_node,spatial_node};
int ssx3_surface_effect_manager_open(struct ssx3_surface_effect_manager **out,
 struct ssx3_native_gameplay_state *parent,struct ssx3_render_world *render)
{
 if(!out||*out||!parent||!parent->constructed||!parent->process||!render||!render->renderer)return EINVAL;
 struct ssx3_surface_effect_manager *m=calloc(1,sizeof *m);if(!m)return ENOMEM;
 m->node.ops=&manager_ops;m->parent=parent;m->process=parent->process;m->render=render;m->base=0.5f;m->delta=0.25f;
 int e=ssx3_game_effect_bucket_insert(&parent->process->effect_buckets,2,&m->node);if(e){free(m);return e;}
 for(unsigned i=0;i<15;i++){
  m->entries[i].model_key=UINT32_MAX;
  int32_t *next=&parent->process->surface_effect_tuning.next_parity;
  m->entries[i].frame_parity=*next;uint32_t bits;memcpy(&bits,next,4);++bits;memcpy(next,&bits,4);
  if(*next>=2)*next=0;
 }
 *out=m;return 0;
}
int ssx3_surface_effect_manager_close(struct ssx3_surface_effect_manager **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_surface_effect_manager *m=*slot;
 struct ssx3_game_effect_result r=manager_destroy(&m->node);if(!r.consumed)return r.native_error?r.native_error:EBUSY;
 *slot=NULL;return r.native_error;
}

#include "native_grid_surface_effect_geometry.h"
#include "native_grid_object_quad.h"
#include "native_player_manager.h"
#include <math.h>
/* Native operation failure leaves the real partial mesh in this manager until
 * its owning actor's cleanup, without replaying its four RNG draws. */
int ssx3_surface_effect_cancel_partial(struct ssx3_surface_effect_manager *m,const struct ssx3_grid_object *object)
{
 if(!m||!object)return EINVAL;if(!m->pending_add)return 0;
 if(m->pending_add_object!=object)return EBUSY;
 if(!ssx3_mesh_strip_effect_release(&m->pending_add->strip))return EBUSY;
 m->pending_add=NULL;m->pending_add_object=NULL;return 0;
}
int ssx3_surface_effect_has_restored_object(const struct ssx3_surface_effect_manager *m,const struct ssx3_grid_object *object)
{
 if(!m||!object)return 0;
 for(unsigned i=0;i<15;i++)if(m->entries[i].snapshot_restored)
  for(size_t j=0;j<m->entries[i].object_count;j++)if(m->entries[i].objects[j]==object)return 1;
 return 0;
}
int ssx3_surface_effect_entry_prepare(struct ssx3_surface_effect_manager *m,struct ssx3_surface_effect_entry *e)
{
 if(!m||!e||!m->process||!m->render||!m->render->renderer||e->strip.drawable||e->strip.positions)return EINVAL;
 for(unsigned i=0;i<4;i++)e->phase[i]=ssx3_native_pc24_store_extended(ssx3_game_random_range(&m->render->random,0.0f,1.0f));
 e->sample_count=0;e->scroll[0]=e->scroll[1]=0.0f;return 0;
}
int ssx3_surface_effect_entry_build_prepared(struct ssx3_surface_effect_manager *m,struct ssx3_surface_effect_entry *e,const struct ssx3_grid_object *object)
{
 if(!m||!e||!m->process||!m->render||!m->render->renderer||e->strip.drawable||e->strip.positions)return EINVAL;
 struct ssx3_grid_object_quad quad;int error=0;
 if(object){error=ssx3_grid_object_read_quad(object,0,&quad);if(error)return error;}
 e->columns=8;
 enum ssx3_numeric_order a=ssx3_native_original_compare_f32(e->config.low[2],0.01f);
 enum ssx3_numeric_order b=ssx3_native_original_compare_f32(e->config.low[3],0.01f);
 e->rows=(a==SSX3_NUM_LESS&&b==SSX3_NUM_LESS)?2:5;e->column_denominator=7.0f;e->row_denominator=(float)(e->rows-1);
 if(!object)return 0;
 if(!ssx3_renderer_create_mesh_strip(m->render->renderer,8,e->rows,&e->strip.drawable))return EIO;
 size_t vertices=(size_t)e->rows*8;e->strip.positions=malloc(vertices*3*sizeof(float));if(!e->strip.positions)return ENOMEM;
 struct ssx3_surface_effect_geometry geometry;error=ssx3_surface_effect_geometry_initial(&geometry,&quad,(size_t)e->rows);if(error)return error;
 memcpy(e->strip.positions,geometry.positions,vertices*3*sizeof(float));float positions[40][3];
 error=ssx3_surface_effect_geometry_animate(&geometry,&e->config,e->phase,m->current,m->process->surface_effect_tuning.wave,m->process->player.sine_table,positions);if(error)return error;
 if(!ssx3_native_mesh_strip_update_all(e->strip.drawable,&positions[0][0],vertices*3*sizeof(float),
     &geometry.colors[0][0],vertices*4*sizeof(float),&geometry.uv[0][0],vertices*2*sizeof(float)))return EIO;
 memcpy(e->current,positions,vertices*sizeof positions[0]);
 memcpy(e->previous,positions,vertices*sizeof positions[0]);e->sample_count=(uint32_t)vertices;
 return 0;
}
int ssx3_surface_effect_entry_build(struct ssx3_surface_effect_manager *m,struct ssx3_surface_effect_entry *e,const struct ssx3_grid_object *object)
{
 int error=ssx3_surface_effect_entry_prepare(m,e);return error?error:ssx3_surface_effect_entry_build_prepared(m,e,object);
}

int ssx3_surface_effect_attach(struct ssx3_surface_effect_manager *m,struct ssx3_grid_object *object,
 const struct ssx3_surface_effect_parameters *p,int *attached)
{
 if(!m||!object||!object->model||!p||!attached||m->retiring)return EINVAL;*attached=0;
 if(m->pending_add||m->pending_release||m->snapshot_active)return EBUSY;
 struct ssx3_surface_effect_configuration c;int error=ssx3_surface_effect_configure(&c,p,m->process);if(error)return error;
 struct ssx3_surface_effect_entry *e=NULL;error=ssx3_surface_effect_find_entry(m,object,&c,&e);if(error||!e)return error;
 if(e->object_count>=60)return ENOSPC;
 int build=!e->object_count;
 if(!build&&!e->strip.drawable&&!e->strip.positions){build=1;for(size_t i=0;i<e->object_count;i++)if(e->objects[i]){build=0;break;}}
 if(build){if(!e->object_count){e->config=c;e->model_key=object->model->source_key;}
  m->pending_add=e;m->pending_add_object=object;
  error=ssx3_surface_effect_entry_build(m,e,object);if(error)return error;}
 if(!ssx3_grid_object_query_retain(object))return EBUSY;
 e->objects[e->object_count++]=object;m->pending_add=NULL;m->pending_add_object=NULL;*attached=1;return 0;
}
int ssx3_surface_effect_manager_update(struct ssx3_surface_effect_manager *m)
{
 if(!m||m->retiring||m->snapshot_active||m->pending_add||m->pending_release)return EBUSY;
 int error=ssx3_surface_effect_advance_clock(m);if(error)return error;
 if(!m->process->surface_effect_tuning.animate_enabled||ssx3_native_fixed_clock_now(&m->updated_ns))m->updated_ns=0;
 for(unsigned n=0;n<15;n++){struct ssx3_surface_effect_entry *e=&m->entries[n];
  if(!e->object_count||!m->process->surface_effect_tuning.animate_enabled||!e->strip.drawable)continue;
  double strength=ssx3_native_pc24_sub_extended(1.0f,e->config.scalar);
  strength=ssx3_native_pc24_mul_extended(strength,m->current);
  float w=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(strength,e->config.scalar));
  for(unsigned k=0;k<4;k++){
   double next=ssx3_native_pc24_mul_pair_extended(w,e->config.rate[k]);
   e->phase[k]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(next,e->phase[k]));
   enum ssx3_numeric_order c=ssx3_native_original_compare_f32(e->phase[k],1.0f);
   if(c==SSX3_NUM_EQUAL||c==SSX3_NUM_GREATER)e->phase[k]=ssx3_native_original_sub_f32(e->phase[k],1.0f);
  }
  if(!m->process->gameplay||!m->process->gameplay->players)return ENODATA;
  uint32_t tick=ssx3_player_manager_tick(m->process->gameplay->players);int32_t signed_tick;memcpy(&signed_tick,&tick,4);
  if(!e->strip.positions||(e->rows!=2&&e->rows!=5))return EINVAL;
  struct ssx3_surface_effect_geometry g;g.rows=(size_t)e->rows;
  size_t vertices=g.rows*8;
  memcpy(g.positions,e->strip.positions,vertices*sizeof g.positions[0]);
  memcpy(e->previous,e->current,vertices*sizeof e->current[0]);
  error=ssx3_surface_effect_geometry_animate(&g,&e->config,e->phase,m->current,m->process->surface_effect_tuning.wave,m->process->player.sine_table,e->current);if(error)return error;
  if(e->sample_count!=vertices)memcpy(e->previous,e->current,vertices*sizeof e->current[0]);
  e->sample_count=(uint32_t)vertices;
  if(signed_tick%2==e->frame_parity&&
     !ssx3_native_mesh_strip_update_positions(e->strip.drawable,&e->current[0][0],vertices*sizeof e->current[0]))return EIO;
  enum ssx3_numeric_order x=ssx3_native_original_compare_f32(e->config.scroll[0],0.001f);
  enum ssx3_numeric_order y=ssx3_native_original_compare_f32(e->config.scroll[1],0.001f);
  if(x==SSX3_NUM_GREATER||y==SSX3_NUM_GREATER){
   e->scroll[0]=ssx3_native_original_add_f32(e->scroll[0],e->config.scroll[0]);
   if(ssx3_native_original_compare_f32(e->scroll[0],1.0f)==SSX3_NUM_GREATER)e->scroll[0]=ssx3_native_original_sub_f32(e->scroll[0],1.0f);
   e->scroll[1]=ssx3_native_original_add_f32(e->config.scroll[1],e->scroll[1]);
   if(ssx3_native_original_compare_f32(e->scroll[1],1.0f)==SSX3_NUM_GREATER)e->scroll[1]=ssx3_native_original_sub_f32(e->scroll[1],1.0f);
  }
 }
 return 0;
}

#include "native_gameplay_world.h"
#include "native_grid_sections.h"
#include "native_grid_scheduler.h"
#include "native_renderer_internal.h"
#include "native_renderer_matrix.h"
/* 1D8BC0 calls 1D81E0 for each occupied entry. The latter copies the
 * default state, changes its raster bits, and restores the previous scope. */
int ssx3_surface_effect_manager_draw(struct ssx3_surface_effect_manager *m,
 struct ssx3_renderer *r,struct ssx3_patch_source_world *world)
{return draw_surfaces(m,r,world,0);}
float ssx3_surface_effect_fraction(uint64_t updated,uint64_t now,uint32_t rate)
{
 if(!updated||!now||!rate||now<updated)return 1.0f;
 double fraction=(double)(now-updated)*rate/1000000000.0;
 return fraction>=1.0?1.0f:(float)fraction;
}
static int draw_surfaces(struct ssx3_surface_effect_manager *m,struct ssx3_renderer *r,
 struct ssx3_patch_source_world *world,uint64_t sample_ns)
{
 if(!m||m->retiring||m->snapshot_active||m->pending_add||m->pending_release)return EBUSY;
 if(!m->process||!m->render)return EINVAL;
 if(!m->process->surface_effect_tuning.draw_enabled)return 0;
 if(!m->parent||!m->parent->world)return ENODATA;
 if(!r||!world||!r->owner||r->owner->world!=m->render||!r->camera_matrix||!r->current_draw_state||!r->globals)return ENODATA;
 float fraction=ssx3_surface_effect_fraction(m->updated_ns,sample_ns,m->update_rate);
 struct ssx3_native_grid_actor *grid=&m->parent->world->parent.grid;
 float projection[16];memcpy(projection,r->first_transform,sizeof projection);ssx3_native_matrix_multiply(projection,r->camera_matrix);
 for(unsigned i=0;i<15;i++){struct ssx3_surface_effect_entry *e=&m->entries[i];
  if(!e->object_count)continue;
  float positions[40][3];const float (*sample)[3]=e->current;
  if(e->sample_count>40)return ERANGE;
  if(fraction<1.0f){
   for(uint32_t j=0;j<e->sample_count;j++)for(unsigned k=0;k<3;k++){
    float start=e->previous[j][k];
    positions[j][k]=start+(e->current[j][k]-start)*fraction;
   }
   sample=positions;
  }
  if(!ssx3_renderer_state_scope_available(r))return EBUSY;
  struct ssx3_render_state *saved=r->current_draw_state;saved[1]=r->globals->default_state;r->current_draw_state=saved+1;
  r->current_draw_state->raster=(r->current_draw_state->raster&~0x68u)|0x14u;
  int error=0;
  for(size_t j=0;j<e->object_count&&!error;j++){
   struct ssx3_grid_object *object=e->objects[j];if(!object)continue;
   unsigned section=(object->key>>8)&255u;int16_t group=(int16_t)(object->key>>16);
   if(section!=255){struct ssx3_grid_sections *sections=&grid->sections;struct ssx3_grid_scheduler *scheduler=&grid->scheduler;
    if(!sections->scheduler||sections->scheduler!=scheduler||!scheduler->descriptor||!sections->sections){error=ENODATA;break;}
    if(section>=scheduler->descriptor->section_count){error=ERANGE;break;}
    if(sections->sections[section].state!=6)continue;
    if(!scheduler->groups){error=ENODATA;break;}
    if(group<0||(size_t)group>=scheduler->descriptor->group_count){error=ERANGE;break;}
    if(scheduler->groups[group].state!=3)continue;
   }
   if(ssx3_native_box_visibility(object->box.minimum,object->box.maximum,projection)==1)continue;
   if(e->strip.drawable){
    if(e->strip.drawable->renderer!=r){error=EINVAL;break;}
    if(!object->model||!object->model->binding_count||!object->model->bindings||!object->model->bindings[0]){error=ENODATA;break;}
    if(!ssx3_patch_model_crowd_binding_ready(object->model)){error=EBUSY;break;}
    float uv[16];memcpy(uv,m->render->identity_matrix,sizeof uv);uv[12]=e->scroll[0];uv[13]=e->scroll[1];
    ssx3_native_mesh_strip_draw_sample(e->strip.drawable,object->model->bindings[0]->texture[0],
      object->draw.lighting_subject.transform,uv+12,sample,e->sample_count);
    if(ssx3_renderer_has_error(r))error=r->native_error?r->native_error:EIO;
   }else if(!ssx3_grid_object_draw(object,r,world,NULL,0,NULL,0,NULL))error=EIO;
  }
  r->current_draw_state=saved;if(error)return error;
 }
 return 0;
}
