#include "gameplay/states/transition_manager.h"
#include "scripts/runtime/script_embedded.h"
#include "rendering/renderer/internal.h"
#include "rendering/frames/source.h"
#include "rendering/textures/texture_table.h"
#include "services/numeric/game_random.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/game_process_context.h"
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

void ssx3_transition_shape_pool_initialize(struct ssx3_transition_shape_pool *p)
{memset(p,0,sizeof *p);}
static struct ssx3_transition_shape *allocate_shape(struct ssx3_transition_shape_pool *p)
{
 if(!p)return NULL;
 for(unsigned i=0;i<4;i++)if(!p->occupied[i]){p->occupied[i]=1;return &p->shapes[i];}
 return p->exhausted_fallback;
}
static int release_shape(struct ssx3_transition_shape_pool *p,struct ssx3_transition_shape *s)
{
 if(!s)return 0;if(!p)return EINVAL;
 /*14F4E0 clears an original pool slot even if another manager's constructor
  * has already cleared/reused it. Preserve that original aliasing bug. */
 for(unsigned i=0;i<4;i++)if(s==&p->shapes[i]){s->kind=SSX3_TRANSITION_BASE;p->occupied[i]=0;return 0;}
 if(s==p->exhausted_fallback){s->kind=SSX3_TRANSITION_BASE;return 0;}return EINVAL;
}
int ssx3_transition_shape_release(struct ssx3_transition_shape_pool *p,struct ssx3_transition_shape **s)
{if(!s)return EINVAL;int e=release_shape(p,*s);if(!e)*s=NULL;return e;}
static int belongs(const struct ssx3_transition_shape_pool *p,const struct ssx3_transition_shape *s)
{if(!s)return 1;if(!p)return 0;for(unsigned i=0;i<4;i++)if(s==&p->shapes[i])return 1;return s==p->exhausted_fallback;}
struct ssx3_transition_shape *ssx3_transition_shape_solid(struct ssx3_transition_shape_pool *p,const float color[4])
{if(!color)return NULL;struct ssx3_transition_shape *s=allocate_shape(p);if(s){s->kind=SSX3_TRANSITION_SOLID;memcpy(s->color,color,sizeof s->color);}return s;}
struct ssx3_transition_shape *ssx3_transition_shape_linear(struct ssx3_transition_shape_pool *p,const float color[4],int32_t x,int32_t y)
{struct ssx3_transition_shape *s=ssx3_transition_shape_solid(p,color);if(s){s->kind=SSX3_TRANSITION_LINEAR;s->position.linear.x=x;s->position.linear.y=y;}return s;}
struct ssx3_transition_shape *ssx3_transition_shape_radial(struct ssx3_transition_shape_pool *p,const float color[4],struct ssx3_game_random *random)
{
 if(!random)return NULL;struct ssx3_transition_shape *s=ssx3_transition_shape_solid(p,color);if(!s)return NULL;
 s->kind=SSX3_TRANSITION_RADIAL;
 float x=ssx3_native_original_u32_f32(ssx3_game_random_next(random)%1000u);
 s->position.radial.x=ssx3_native_original_mul_div_f32(x,640.0f,1000.0f);
 float y=ssx3_native_original_u32_f32(ssx3_game_random_next(random)%1000u);
 s->position.radial.y=ssx3_native_original_mul_div_f32(y,480.0f,1000.0f);return s;
}
static struct ssx3_game_effect_result before(struct ssx3_game_effect_node *a,const struct ssx3_game_effect_node *b)
{(void)a;(void)b;return (struct ssx3_game_effect_result){0,0,1};}
static struct ssx3_game_effect_result replace(struct ssx3_game_effect_node *a,struct ssx3_game_effect_node *b)
{(void)a;(void)b;return (struct ssx3_game_effect_result){0,0,1};}
static struct ssx3_game_effect_result destroy(struct ssx3_game_effect_node *);
static int draw_node(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_draw_context *c)
{return ssx3_transition_manager_draw((struct ssx3_transition_manager *)n,c->gameplay,c->banks,c->view);}
static int update_node(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_frame_context *c)
{return c&&c->process?ssx3_transition_manager_update_plain((struct ssx3_transition_manager *)n,c->process):EINVAL;}
static int spatial_node(struct ssx3_game_effect_node *n){(void)n;return 0;}
static const struct ssx3_game_effect_ops manager_ops={destroy,before,replace,draw_node,update_node,spatial_node};
int ssx3_transition_manager_create(struct ssx3_transition_manager **out,
 struct ssx3_game_effect_buckets *buckets,struct ssx3_native_script_observer_registry *registry,
 struct ssx3_transition_shape_pool *pool,struct ssx3_renderer *renderer,int32_t index)
{
 if(!out||*out||!buckets||!registry||!pool||!renderer||index<0||index>=2)return EINVAL;
 struct ssx3_transition_manager *m=calloc(1,sizeof *m);if(!m)return ENOMEM;m->node.ops=&manager_ops;
 int e=ssx3_game_effect_bucket_insert(buckets,3,&m->node);if(e){free(m);return e;}
 m->owner_slot=out;*out=m;m->pool=pool;m->renderer=renderer;m->registry=registry;
 m->capture_selector=-1;m->script_id=-1;m->script_type=9;m->view_index=index;memset(pool->occupied,0,sizeof pool->occupied);
 m->script.kind=2;m->script.registry_slot=SIZE_MAX;
 size_t slot=SIZE_MAX;int native=0;
 if(!ssx3_native_script_observer_module_register(registry,&m->script,&slot,&native))return native?native:EIO;
 m->script_registered=1;
 if(registry->embedded){e=ssx3_native_script_embedded_transition(registry->embedded,index,m);if(e)return e;m->script_bound=1;}
 return 0;
}
int ssx3_transition_manager_reset(struct ssx3_transition_manager *m)
{
 if(!m)return EINVAL;
 if(!m->reset_phase){if(!m->active)return 0;m->active=0;m->paused=0;m->reset_phase=1;}
 if(m->reset_phase==1){int e=release_shape(m->pool,m->first);if(e)return e;m->first=NULL;m->reset_phase=2;}
 if(m->reset_phase==2){int e=release_shape(m->pool,m->second);if(e)return e;m->second=NULL;m->progress_source=NULL;m->reset_phase=3;}
 if(m->reset_phase==3){
  if(m->capture_selector!=-1){
   m->release_pending=1;if(!m->renderer||!ssx3_renderer_is_source(m->renderer))return EBUSY;
   memcpy(&m->release_frame,&m->renderer->source_frame_number,sizeof m->release_frame);
   m->capture_pending_draw=m->show_capture=0;
  }
  m->mode=0;m->reset_phase=0;
 }
 return 0;
}
int32_t ssx3_transition_manager_mode(const struct ssx3_transition_manager *m)
{return m->mode;}
int ssx3_transition_manager_start_plain(struct ssx3_transition_manager *m,int32_t mode,
 struct ssx3_transition_shape *first,struct ssx3_transition_shape *second,
 float fade_in,float hold,float fade_out,const float *progress)
{
 if(!m||m->closing)return EINVAL;
 if(m->active||m->reset_phase){int e=ssx3_transition_manager_reset(m);if(e)return e;}
 if(!belongs(m->pool,first)||!belongs(m->pool,second))return EINVAL;
 m->mode=mode;m->progress_source=progress;m->first=first;m->second=second;m->active=1;
 m->elapsed=0.0f;m->fade_in=fade_in;m->hold=hold;m->fade_out=fade_out;m->show_capture=0;return 0;
}
int ssx3_transition_manager_start_capture(struct ssx3_transition_manager *m,int32_t mode,
 struct ssx3_transition_shape *first,struct ssx3_transition_shape *second,
 float fade_in,float hold,float fade_out,const float *progress)
{
 if(!m||m->closing)return EINVAL;
 if(m->active||m->reset_phase){int e=ssx3_transition_manager_reset(m);if(e)return e;}
 if(!belongs(m->pool,first)||!belongs(m->pool,second))return EINVAL;
 if(!m->renderer||!ssx3_renderer_is_source(m->renderer))return EBUSY;
 /* 1D2940 creates the capture image with an unwritten payload. The Source
  * draw samples it before the capture blit, while native Vulkan cannot
  * sample an image without defined contents. No admitted producer currently
  * establishes those contents, including on a retained selector. Refuse
  * before queueing GPU work or taking ownership of the caller's shapes. */
 return ENOTSUP;
}
static int release_capture(struct ssx3_transition_manager *m)
{
 if(m->capture_selector==-1)return 0;
 if(!m->renderer||!ssx3_renderer_is_source(m->renderer))return EBUSY;
 if(!ssx3_renderer_texture_remove(m->renderer,(unsigned)m->capture_selector))return m->renderer->native_error?m->renderer->native_error:EBUSY;
 m->capture_selector=-1;m->capture_failure=0;return 0;
}
int ssx3_transition_manager_retire_capture(struct ssx3_transition_manager *m)
{
 if(!m)return EINVAL;if(!m->release_pending)return 0;
 if(!m->renderer||!ssx3_renderer_is_source(m->renderer))return EBUSY;
 uint32_t bits;memcpy(&bits,&m->renderer->source_frame_number,sizeof bits);bits-=m->release_frame;
 int32_t elapsed;memcpy(&elapsed,&bits,sizeof elapsed);if(elapsed<=2)return 0;
 int e=release_capture(m);if(!e)m->release_pending=0;return e;
}
int ssx3_transition_manager_update_plain(struct ssx3_transition_manager *m,
 const struct ssx3_native_game_process_context *process)
{
 if(!m||!process)return EINVAL;
 int e=ssx3_transition_manager_retire_capture(m);if(e)return e;
 if(!m->active||m->paused)return 0;
 if(m->script_error)return m->script_error;
 double duration=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(m->fade_out),m->hold);
 duration=ssx3_native_pc24_add_memory_extended(duration,m->fade_in);
 if((int32_t)m->script.active_groups>0)m->elapsed=m->script_elapsed;
 else if(m->progress_source)m->elapsed=ssx3_native_pc24_store_extended(
  ssx3_native_pc24_mul_extended(duration,*m->progress_source));
 else{
  int32_t frequency;e=ssx3_native_game_process_frequency(process,&frequency);if(e)return e;
  float rate=ssx3_native_original_i32_f32(frequency);
  double step=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),rate);
  m->elapsed=ssx3_native_pc24_add_store(step,m->elapsed);
 }
 enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(duration,ssx3_native_pc24_load_extended(m->elapsed));
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)
  return ssx3_transition_manager_reset(m);
 return 0;
}
static struct ssx3_game_effect_result destroy(struct ssx3_game_effect_node *node)
{
 struct ssx3_transition_manager *m=(struct ssx3_transition_manager *)((char *)node - offsetof(struct ssx3_transition_manager,node));
 m->closing=1;int e=ssx3_transition_manager_reset(m);if(e)return (struct ssx3_game_effect_result){e,0,0};
 if(m->release_pending){e=release_capture(m);if(e)return (struct ssx3_game_effect_result){e,0,0};m->release_pending=0;}
 if(m->capture_selector!=-1)return (struct ssx3_game_effect_result){EBUSY,0,0};
 if(m->script_bound){
  if(!m->registry->embedded||m->registry->embedded->composite[m->view_index].transition!=m)return (struct ssx3_game_effect_result){EINVAL,0,0};
  e=ssx3_native_script_embedded_transition(m->registry->embedded,m->view_index,NULL);if(e)return (struct ssx3_game_effect_result){e,0,0};m->script_bound=0;}
 if(m->script_registered){unsigned char removed=0;int native=0;
  if(!ssx3_native_script_observer_module_remove(m->registry,m->script.registry_slot,&removed,&native))return (struct ssx3_game_effect_result){native?native:EIO,0,0};
  if(!removed)return (struct ssx3_game_effect_result){EBUSY,0,0};m->script_registered=0;
 }
 ssx3_game_effect_node_remove(node);if(m->owner_slot&&*m->owner_slot==m)*m->owner_slot=NULL;
 free(m);return (struct ssx3_game_effect_result){0,0,1};
}
int ssx3_transition_manager_close(struct ssx3_transition_manager **slot)
{
 if(!slot)return EINVAL;if(!*slot)return 0;struct ssx3_game_effect_result r=destroy(&(*slot)->node);
 if(!r.consumed)return r.native_error?r.native_error:EBUSY;*slot=NULL;return r.native_error;
}
