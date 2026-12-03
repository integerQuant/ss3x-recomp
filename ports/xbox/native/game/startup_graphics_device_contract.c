#include "startup_graphics_device_contract.h"
#include <host_graphics_factory.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#define OWNERS 64u
#define CLIENTS 8u
struct client_slot {ssx3_device_contract_view *slot;ssx3_device_contract_view exact;};
struct ssx3_startup_graphics_device_contract {
 ssx3_startup_graphics_device_contract **original;
 struct ssx3_host_graphics_factory *factory;
 struct ssx3_host_graphics_resource *resource;
 struct ssx3_host_graphics_view loans[3];
 struct client_slot clients[CLIENTS];
 ssx3_device_contract_info publication;
 unsigned bound,retiring,released,clients_used;
 atomic_bool live;
};
static pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
static _Atomic(ssx3_startup_graphics_device_contract *) registry[OWNERS];
static unsigned count;
static uint64_t next_id=1;
static uint64_t id(void){return next_id==UINT64_MAX?0:next_id++;}
static ssx3_device_outcome outcome(ssx3_device_code c){ssx3_device_outcome o={.code=c};return o;}
static ssx3_device_outcome provider(struct ssx3_host_graphics_outcome f)
{ssx3_device_outcome o=outcome(SSX3_DEVICE_PROVIDER);o.provider_code=f.code;return o;}
static ssx3_startup_graphics_device_contract *find(const ssx3_startup_graphics_device_contract *p)
{
 for(unsigned k=0;k<OWNERS;k++){
  ssx3_startup_graphics_device_contract *q=atomic_load_explicit(registry+k,memory_order_acquire);
  if(q&&q==p)return atomic_load_explicit(&q->live,memory_order_acquire)?q:NULL;
 }
 return NULL;
}
static int viewport_ok(const ssx3_device_viewport *v)
{return v&&v->version==1&&!v->x&&!v->y&&v->width==640&&v->height==480&&v->scale_x_bits==0x3f800000u&&v->scale_y_bits==0x3f800000u;}
static int selected(const struct ssx3_host_graphics_plan *p)
{
 const struct ssx3_host_graphics_configuration *s=&p->config;
 return s->width==640&&s->height==480&&
 s->color_format==VK_FORMAT_R8G8B8A8_UNORM&&s->depth_format==VK_FORMAT_D32_SFLOAT_S8_UINT&&
 s->samples==VK_SAMPLE_COUNT_1_BIT&&p->color_count==2&&p->depth_count==1&&p->pitch==2560&&
 p->native_samples==1&&p->native_policy==SSX3_HOST_GRAPHICS_FACTORY_NATIVE_RGBA8_D24S8_1X&&
 p->native_color_format==SSX3_GPU_GL_RESOURCE_RGBA8&&p->native_depth_format==SSX3_GPU_GL_RESOURCE_D24S8&&
 p->surface_bytes==1228800&&p->color_bytes==2457600&&p->depth_bytes==1228800;
}
ssx3_device_outcome ssx3_startup_graphics_device_contract_create(ssx3_startup_graphics_device_contract **out,
 struct ssx3_host_graphics_factory *factory,struct ssx3_host_graphics_resource *resource,const ssx3_device_viewport *v)
{
 if(!out||*out||!factory||!resource||!viewport_ok(v))return outcome(SSX3_DEVICE_ARGUMENT);
 struct ssx3_host_graphics_resource_info info;
 struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_resource_info(factory,resource,&info);
 if(f.code)return provider(f);
 if(!info.ready||info.closing||info.gpu_state_uncertain||!info.factory_generation||!info.resource_generation||
 !info.color_generation[0]||!info.color_generation[1]||!info.depth_generation||!selected(&info.plan))return outcome(SSX3_DEVICE_SOURCE);
 pthread_mutex_lock(&mutex);ssx3_device_outcome result=outcome(SSX3_DEVICE_RESOURCES);
 if(count==OWNERS||!atomic_is_lock_free(registry))goto done;
 ssx3_startup_graphics_device_contract *q=calloc(1,sizeof(*q));
 if(!q){result.native_error=errno;goto done;}
 atomic_init(&q->live,true);if(!atomic_is_lock_free(&q->live)){free(q);goto done;}
 uint64_t generation=id();if(!generation){free(q);goto done;}
 q->original=out;q->factory=factory;q->resource=resource;q->publication.generation=generation;q->publication.native_viewport=*v;
 atomic_store_explicit(registry+count++,q,memory_order_release);*out=q;
 const uint32_t roles[3]={SSX3_HOST_GRAPHICS_COLOR0,SSX3_HOST_GRAPHICS_COLOR1,SSX3_HOST_GRAPHICS_DEPTH};
 for(unsigned k=0;k<3;k++){
  f=ssx3_host_graphics_factory_retain(factory,resource,roles[k],q->loans+k);
  if(q->loans[k].lease_id)q->bound|=1u<<k;
  if(f.code){result=provider(f);goto partial;}
  q->bound|=1u<<k;
  const struct ssx3_host_graphics_view *l=q->loans+k;
  uint64_t sub=k==2?info.depth_generation:info.color_generation[k];
  uint32_t native=k==2?info.plan.native_depth_format:info.plan.native_color_format;
  if(!l->ready||l->role!=roles[k]||l->factory_generation!=info.factory_generation||l->resource_generation!=info.resource_generation||
  l->subresource_generation!=sub||!l->lease_id||l->native_format!=native||l->width!=640||l->height!=480||
  l->row_stride!=2560||l->bytes!=1228800||!selected(&l->plan)){
   result=outcome(SSX3_DEVICE_SOURCE);goto partial;
  }
  q->publication.planes[k]=(ssx3_device_plane_info){l->factory_generation,l->resource_generation,l->subresource_generation,
   k==2?0x2au:6u,k==2?0x2eu:0x12u,l->native_format,l->width,l->height,l->row_stride,l->bytes};
 }
 result=outcome(SSX3_DEVICE_OK);goto done;
 partial:q->retiring=1;if(!q->bound)q->released=1;
 done:pthread_mutex_unlock(&mutex);return result;
}
ssx3_device_outcome ssx3_startup_graphics_device_contract_get_info(ssx3_startup_graphics_device_contract *arg,ssx3_device_contract_info *out)
{
 if(!out)return outcome(SSX3_DEVICE_ARGUMENT);
 pthread_mutex_lock(&mutex);ssx3_startup_graphics_device_contract *q=find(arg);ssx3_device_outcome r=outcome(SSX3_DEVICE_STALE);
 if(q){*out=q->publication;out->retiring=q->retiring;out->released=q->released;out->active_views=q->clients_used;r=outcome(SSX3_DEVICE_OK);}
 pthread_mutex_unlock(&mutex);return r;
}
static int vacant(const ssx3_device_contract_view *v){return !v->info&&!v->generation&&!v->lease_id;}
static int same(const ssx3_device_contract_view *a,const ssx3_device_contract_view *b)
{return a->info==b->info&&a->generation==b->generation&&a->lease_id==b->lease_id;}
static struct client_slot *slot(ssx3_startup_graphics_device_contract *q,const ssx3_device_contract_view *v)
{for(unsigned k=0;k<CLIENTS;k++)if(q->clients[k].slot==v)return q->clients+k;return NULL;}
ssx3_device_outcome ssx3_startup_graphics_device_contract_retain(ssx3_startup_graphics_device_contract *arg,ssx3_device_contract_view *out)
{
 if(!out||!vacant(out))return outcome(SSX3_DEVICE_ARGUMENT);
 pthread_mutex_lock(&mutex);ssx3_startup_graphics_device_contract *q=find(arg);ssx3_device_outcome r=outcome(SSX3_DEVICE_STALE);
 if(!q)goto done;
 if(q->retiring||q->released||q->bound!=7){r=outcome(SSX3_DEVICE_STATE);goto done;}
 struct client_slot *s=NULL;for(unsigned k=0;k<CLIENTS;k++)if(!q->clients[k].slot){s=q->clients+k;break;}
 if(!s){r=outcome(SSX3_DEVICE_RESOURCES);goto done;}
 uint64_t lease=id();if(!lease){r=outcome(SSX3_DEVICE_RESOURCES);goto done;}
 s->exact=(ssx3_device_contract_view){&q->publication,q->publication.generation,lease};s->slot=out;*out=s->exact;q->clients_used++;
 r=outcome(SSX3_DEVICE_OK);
 done:pthread_mutex_unlock(&mutex);return r;
}
ssx3_device_code ssx3_startup_graphics_device_contract_validate_view(const ssx3_startup_graphics_device_contract *arg,const ssx3_device_contract_view *v)
{
 ssx3_startup_graphics_device_contract *q=find(arg);if(!q||!v||q->retiring||q->released||q->bound!=7)return SSX3_DEVICE_STALE;
 struct client_slot *s=slot(q,v);return s&&same(v,&s->exact)?SSX3_DEVICE_OK:SSX3_DEVICE_STALE;
}
static void state_words(ssx3_device_plan *p)
{
 static const uint32_t constants[12]={0,0x3f000000,0x3f800000,0x40000000,0xbf800000,0,0x3f800000,0x40000000,0,0,0xbf800000,0};
 static const uint32_t matrix[16]={0x3f800000,0,0,0,0,0x3f800000,0,0,0,0,0x3f800000,0,0,0,0,0x3f800000};
 unsigned n=0;p->words[n++]=0x41ea4;p->words[n++]=0x3c;p->words[n++]=0x300b80;
 for(unsigned k=0;k<12;k++)p->words[n++]=constants[k];
 for(unsigned k=0;k<4;k++){
  p->words[n++]=0x400840u+k*0x40u;
  /* Exact22F090 writes method plus four source columns, 17 DWORDs. */
  for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++)p->words[n++]=matrix[col*4+row];
 }
 const uint32_t tail[10]={0x1009d0,0,0,0x3f800000,0,0x100a50,0,0,0,0x3f800000};
 for(unsigned k=0;k<10;k++){p->words[n++]=tail[k];}
 p->word_count=n;
}
ssx3_device_code ssx3_startup_graphics_device_contract_plan(const ssx3_startup_graphics_device_contract *q,
 const ssx3_device_contract_view *v,const ssx3_device_request *r,ssx3_device_plan *out)
{
 if(!r||!out)return SSX3_DEVICE_ARGUMENT;
 ssx3_device_code c=ssx3_startup_graphics_device_contract_validate_view(q,v);if(c)return c;
 ssx3_device_plan p={.consumer=r->consumer,.needs=SSX3_DEVICE_NEED_SOURCE_FIELDS};
 if(r->consumer==SSX3_DEVICE_STATE_22D430){
  if(r->argument_words!=1||(r->arguments[0]!=0&&r->arguments[0]!=0x11))return SSX3_DEVICE_SOURCE;
  unsigned mask=r->arguments[0];p.source_entry=0x22d430;p.callee_pop_bytes=4;
  p.patches[0]=(ssx3_device_patch){SSX3_DEVICE_PATCH_FLAGS8,mask&0x10?UINT32_MAX:~0x200u,mask&0x10?0x200u:0};
  p.patches[1]=(ssx3_device_patch){SSX3_DEVICE_PATCH_MODE1918,0,mask&~0x10u};p.patch_count=2;
  if(!mask){if(r->available_command_bytes<372)return SSX3_DEVICE_NEEDS_COMMAND_SPACE;
   p.needs|=SSX3_DEVICE_NEED_COMMAND_PRODUCER;p.patches[2]=(ssx3_device_patch){SSX3_DEVICE_PATCH_DIRTY245858,UINT32_MAX,0x1600};p.patch_count=3;state_words(&p);}
 }else if(r->consumer==SSX3_DEVICE_CLEAR_228110){
  const uint32_t selected_args[6]={0,0,0xf3,0,0x3f800000,0};
  if(r->argument_words!=6||memcmp(r->arguments,selected_args,sizeof selected_args))return SSX3_DEVICE_SOURCE;
  if(r->available_command_bytes<28)return SSX3_DEVICE_NEEDS_COMMAND_SPACE;
  p.source_entry=0x228110;p.callee_pop_bytes=24;p.needs|=SSX3_DEVICE_NEED_COMMAND_PRODUCER;p.word_count=7;
  /* Native unit scales / integral full viewport: CVTT(float(coord)+0.5)
     is exact here. No general floating environment/rounding claim. */
  const uint32_t clear[7]={0x81d98,639u<<16,479u<<16,0xc1d8c,0xffffff00u,0,0xf3};
  memcpy(p.words,clear,sizeof clear);
 }else if(r->consumer==SSX3_DEVICE_PRESENT_227DA0){
  if(r->argument_words!=1||r->arguments[0])return SSX3_DEVICE_SOURCE;
  p.source_entry=0x227da0;p.callee_pop_bytes=4;p.normalized_present_flags=5;
  p.needs|=SSX3_DEVICE_NEED_COMMAND_PRODUCER|SSX3_DEVICE_NEED_PRESENT_PRODUCER;*out=p;return SSX3_DEVICE_NEEDS_PRESENT_PROGRESS;
 }else return SSX3_DEVICE_SOURCE;
 *out=p;return SSX3_DEVICE_OK;
}
ssx3_device_outcome ssx3_startup_graphics_device_contract_release_view(ssx3_startup_graphics_device_contract *arg,ssx3_device_contract_view *v)
{
 pthread_mutex_lock(&mutex);ssx3_startup_graphics_device_contract *q=find(arg);ssx3_device_outcome r=outcome(SSX3_DEVICE_STALE);
 if(q&&v){struct client_slot *s=slot(q,v);if(s&&same(v,&s->exact)){memset(v,0,sizeof(*v));memset(s,0,sizeof(*s));q->clients_used--;r=outcome(SSX3_DEVICE_OK);r.consumed=1;}}
 pthread_mutex_unlock(&mutex);return r;
}
ssx3_device_outcome ssx3_startup_graphics_device_contract_retire(ssx3_startup_graphics_device_contract *arg)
{
 pthread_mutex_lock(&mutex);ssx3_startup_graphics_device_contract *q=find(arg);ssx3_device_outcome r=outcome(SSX3_DEVICE_STALE);
 if(!q)goto done;
 if(q->clients_used){r=outcome(SSX3_DEVICE_BUSY);goto done;}
 if(q->released){r=outcome(SSX3_DEVICE_OK);r.consumed=1;goto done;}
 /* F1 enforces actual creator thread before any native metadata effect. */
 struct ssx3_host_graphics_factory_info current;
 struct ssx3_host_graphics_outcome f=ssx3_host_graphics_factory_get_info(q->factory,&current);
 if(f.code){r=provider(f);goto done;}
 q->retiring=1;r=outcome(SSX3_DEVICE_OK);
 for(unsigned n=3;n;n--){unsigned k=n-1;if(!(q->bound&(1u<<k)))continue;
  f=ssx3_host_graphics_factory_release(q->factory,q->loans+k);
  if(f.release_consumed){q->bound&=~(1u<<k);r.effects|=1u<<k;}
  if(f.code||!f.release_consumed){unsigned effects=r.effects;r=provider(f);r.effects=effects;if(!f.code)r.provider_code=-1;break;}
 }
 if(!q->bound){q->released=1;r.consumed=1;}
 done:pthread_mutex_unlock(&mutex);return r;
}
ssx3_device_outcome ssx3_startup_graphics_device_contract_destroy(ssx3_startup_graphics_device_contract **out)
{
 if(!out)return outcome(SSX3_DEVICE_ARGUMENT);
 pthread_mutex_lock(&mutex);ssx3_startup_graphics_device_contract *q=find(*out);ssx3_device_outcome r=outcome(SSX3_DEVICE_STALE);
 if(q&&q->original==out){if(q->clients_used||q->bound||!q->released)r=outcome(SSX3_DEVICE_BUSY);
  else{q->original=NULL;q->factory=NULL;q->resource=NULL;atomic_store_explicit(&q->live,false,memory_order_release);*out=NULL;r=outcome(SSX3_DEVICE_OK);r.consumed=1;}}
 pthread_mutex_unlock(&mutex);return r;
}
