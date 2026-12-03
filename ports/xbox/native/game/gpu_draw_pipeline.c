#include "gpu_draw_pipeline.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

struct command {
    struct ssx3_gpu_draw_snapshot snapshot;
    struct ssx3_gpu_vertex_batch_options vertex;
    struct ssx3_gpu_texture_image_options texture;
    ssx3_gpu_vertex_batch *batch;
    ssx3_gpu_texture_image *image;
};
struct graph {
    ssx3_gpu_draw_owner *source;
    struct command commands[SSX3_GPU_DRAW_PIPELINE_DRAWS];
    struct ssx3_gpu_draw_compose_sample_draw draws[SSX3_GPU_DRAW_PIPELINE_DRAWS];
    uint32_t count;
    ssx3_gpu_draw_compose *compose;
    struct ssx3_gpu_draw_compose_sample_view computed;
    ssx3_gpu_present_sdl *presenter;
    struct ssx3_gpu_present_sdl_view readback;
};
struct reader {
    struct ssx3_gpu_draw_pipeline_view *slot;
    struct ssx3_gpu_draw_pipeline_view exact;
};
struct ssx3_gpu_draw_pipeline {
    pthread_mutex_t lock;
    pthread_t thread;
    ssx3_gpu_draw_pipeline **slot;
    struct ssx3_gpu_draw_pipeline_options options;
    struct graph *current,*candidate;
    unsigned phase,closing;
    uint64_t generation,publication,next_lease;
    struct reader readers[SSX3_GPU_DRAW_PIPELINE_VIEWS];
    struct ssx3_gpu_draw_pipeline_error error;
};
static atomic_uint_fast64_t generations=1;
static void cleanup_clear(ssx3_gpu_draw_pipeline *p){
    memset(&p->error.cleanup,0,sizeof p->error.cleanup);p->error.cleanup.draw=UINT32_MAX;
}
static void epoch_begin(ssx3_gpu_draw_pipeline *p){
    memset(&p->error,0,sizeof p->error);p->error.draw=UINT32_MAX;cleanup_clear(p);
}
static enum ssx3_gpu_draw_pipeline_status fail(ssx3_gpu_draw_pipeline *p,
    enum ssx3_gpu_draw_pipeline_status s,uint32_t draw){
    /* Refused reuse and cleanup do not start a new accepted operation. */
    if(s!=SSX3_GPU_PIPELINE_OK&&p->error.status==SSX3_GPU_PIPELINE_OK){p->error.status=s;p->error.draw=draw;}
    return s;
}
static enum ssx3_gpu_draw_pipeline_status enter(ssx3_gpu_draw_pipeline *p){
    if(!p)return SSX3_GPU_PIPELINE_ARGUMENT;
    if(!pthread_equal(pthread_self(),p->thread))return SSX3_GPU_PIPELINE_THREAD;
    if(pthread_mutex_trylock(&p->lock))return SSX3_GPU_PIPELINE_BUSY;
    return SSX3_GPU_PIPELINE_OK;
}
static enum ssx3_gpu_draw_pipeline_status leave(ssx3_gpu_draw_pipeline *p,
    enum ssx3_gpu_draw_pipeline_status s){pthread_mutex_unlock(&p->lock);return s;}
static unsigned active(ssx3_gpu_draw_pipeline *p){
    unsigned n=0;for(unsigned i=0;i<SSX3_GPU_DRAW_PIPELINE_VIEWS;i++)n+=p->readers[i].slot!=NULL;return n;
}
static int overlap(const void *a,size_t an,const void *b,size_t bn){
    return bn&&(uintptr_t)a<(uintptr_t)b+bn&&(uintptr_t)b<(uintptr_t)a+an;
}
static int graph_destination(const struct graph *g,const void *out,size_t n){
    if(!g)return 1;
    const struct ssx3_gpu_sample_surface_view *s=&g->computed.samples;
    return !overlap(out,n,g,sizeof *g)&&!overlap(out,n,g->readback.rgba,g->readback.bytes)&&
        !overlap(out,n,s->rgba_samples,s->rgba_sample_bytes)&&!overlap(out,n,s->depth_samples,s->depth_sample_bytes)&&
        !overlap(out,n,s->stencil_samples,s->stencil_bytes)&&!overlap(out,n,s->coverage,s->coverage_bytes)&&
        !overlap(out,n,s->resolved_rgba,s->resolved_bytes)&&
        !overlap(out,n,g->computed.records,(size_t)g->computed.draw_count*sizeof *g->computed.records);
}
static int destination(ssx3_gpu_draw_pipeline *p,const void *out,size_t n){
    if(!out||n>UINTPTR_MAX-(uintptr_t)out||overlap(out,n,p,sizeof *p)||overlap(out,n,p->slot,sizeof *p->slot)||
        !graph_destination(p->current,out,n)||!graph_destination(p->candidate,out,n))return 0;
    for(unsigned i=0;i<SSX3_GPU_DRAW_PIPELINE_VIEWS;i++)
        if(p->readers[i].slot&&overlap(out,n,p->readers[i].slot,sizeof *p->readers[i].slot))return 0;
    return 1;
}
static enum ssx3_gpu_draw_pipeline_status source_error(ssx3_gpu_draw_pipeline *p,unsigned i,enum ssx3_gpu_draw_status s){
    if(p->error.status==SSX3_GPU_PIPELINE_OK){fail(p,SSX3_GPU_PIPELINE_SOURCE,i);p->error.source=s;}
    return SSX3_GPU_PIPELINE_SOURCE;
}
static enum ssx3_gpu_draw_pipeline_status vertex_error(ssx3_gpu_draw_pipeline *p,unsigned i,enum ssx3_gpu_vertex_batch_status s){
    if(p->error.status==SSX3_GPU_PIPELINE_OK){
        fail(p,SSX3_GPU_PIPELINE_VERTEX,i);p->error.vertex=s;
        if(p->candidate->commands[i].batch)(void)ssx3_gpu_vertex_batch_last_error(p->candidate->commands[i].batch,&p->error.vertex_detail);
    }
    return SSX3_GPU_PIPELINE_VERTEX;
}
static enum ssx3_gpu_draw_pipeline_status texture_error(ssx3_gpu_draw_pipeline *p,unsigned i,enum ssx3_gpu_texture_image_status s){
    if(p->error.status==SSX3_GPU_PIPELINE_OK){fail(p,SSX3_GPU_PIPELINE_TEXTURE,i);p->error.texture=s;}
    return SSX3_GPU_PIPELINE_TEXTURE;
}
static enum ssx3_gpu_draw_pipeline_status compose_error(ssx3_gpu_draw_pipeline *p,enum ssx3_gpu_draw_compose_status s){
    if(p->error.status==SSX3_GPU_PIPELINE_OK){
        fail(p,SSX3_GPU_PIPELINE_COMPOSE,UINT32_MAX);p->error.compose=s;
        if(p->candidate->compose){(void)ssx3_gpu_draw_compose_last_error(p->candidate->compose,&p->error.compose_detail);p->error.draw=p->error.compose_detail.draw;}
    }
    return SSX3_GPU_PIPELINE_COMPOSE;
}
static enum ssx3_gpu_draw_pipeline_status sdl_error(ssx3_gpu_draw_pipeline *p,enum ssx3_gpu_present_sdl_status s){
    if(p->error.status==SSX3_GPU_PIPELINE_OK){
        /* Creation already wrote its complete error into this stable tree. */
        fail(p,SSX3_GPU_PIPELINE_SDL,UINT32_MAX);p->error.sdl=s;
        if(p->candidate->presenter)(void)ssx3_gpu_present_sdl_last_error(p->candidate->presenter,&p->error.sdl_detail);
    }
    return SSX3_GPU_PIPELINE_SDL;
}
static enum ssx3_gpu_draw_pipeline_status cleanup_refused(ssx3_gpu_draw_pipeline *p,struct graph *g,
    enum ssx3_gpu_draw_pipeline_cleanup_stage stage,uint32_t draw,
    enum ssx3_gpu_draw_pipeline_status category,int32_t lower){
    struct ssx3_gpu_draw_pipeline_cleanup_error current;memset(&current,0,sizeof current);
    current.valid=1;current.stage=stage;current.draw=draw;current.status=category;current.lower_status=lower;
    /* Only a refused lower destroy leaves an owner available for this getter.
     * Never query a positively consumed presenter or copied pointer. */
    if(category==SSX3_GPU_PIPELINE_SDL&&g->presenter)
        current.sdl_detail_valid=ssx3_gpu_present_sdl_last_error(g->presenter,&current.sdl_detail)==SSX3_GPU_PRESENT_SDL_OK;
    if(p->error.status==SSX3_GPU_PIPELINE_OK){
        fail(p,category,draw);
        switch(category){
        case SSX3_GPU_PIPELINE_SDL:p->error.sdl=(enum ssx3_gpu_present_sdl_status)lower;
            if(current.sdl_detail_valid)p->error.sdl_detail=current.sdl_detail;
            break;
        case SSX3_GPU_PIPELINE_COMPOSE:p->error.compose=(enum ssx3_gpu_draw_compose_status)lower;
            if(g->compose)(void)ssx3_gpu_draw_compose_last_error(g->compose,&p->error.compose_detail);
            break;
        case SSX3_GPU_PIPELINE_TEXTURE:p->error.texture=(enum ssx3_gpu_texture_image_status)lower;break;
        case SSX3_GPU_PIPELINE_VERTEX:p->error.vertex=(enum ssx3_gpu_vertex_batch_status)lower;
            if(draw<g->count&&g->commands[draw].batch)(void)ssx3_gpu_vertex_batch_last_error(g->commands[draw].batch,&p->error.vertex_detail);
            break;
        case SSX3_GPU_PIPELINE_SOURCE:p->error.source=(enum ssx3_gpu_draw_status)lower;break;
        default:break;
        }
    }
    p->error.cleanup=current;
    /* Historical aggregate return is retained; exact category/code are above. */
    return SSX3_GPU_PIPELINE_BUSY;
}
/* Stop at the FIRST refusal; every exact ownership slot remains heap-stable.
 * Three roots share this reverse order and exact diagnostic recording. */
static enum ssx3_gpu_draw_pipeline_status cleanup(ssx3_gpu_draw_pipeline *p,struct graph **slot){
    struct graph *g=*slot;if(!g){cleanup_clear(p);return SSX3_GPU_PIPELINE_OK;}
    enum ssx3_gpu_present_sdl_status ps;
    if(g->readback.lease_id){ps=ssx3_gpu_present_sdl_release(g->presenter,&g->readback);
        if(ps)return cleanup_refused(p,g,SSX3_GPU_PIPELINE_CLEANUP_PRESENT_VIEW_RELEASE,UINT32_MAX,SSX3_GPU_PIPELINE_SDL,(int32_t)ps);}
    if(g->presenter){ps=ssx3_gpu_present_sdl_destroy(&g->presenter);
        if(ps)return cleanup_refused(p,g,SSX3_GPU_PIPELINE_CLEANUP_PRESENT_DESTROY,UINT32_MAX,SSX3_GPU_PIPELINE_SDL,(int32_t)ps);}
    enum ssx3_gpu_draw_compose_status cs;
    if(g->computed.lease_id){cs=ssx3_gpu_draw_compose_release_samples(g->compose,&g->computed);
        if(cs)return cleanup_refused(p,g,SSX3_GPU_PIPELINE_CLEANUP_COMPOSE_VIEW_RELEASE,UINT32_MAX,SSX3_GPU_PIPELINE_COMPOSE,(int32_t)cs);}
    if(g->compose){cs=ssx3_gpu_draw_compose_destroy(&g->compose);
        if(cs)return cleanup_refused(p,g,SSX3_GPU_PIPELINE_CLEANUP_COMPOSE_DESTROY,UINT32_MAX,SSX3_GPU_PIPELINE_COMPOSE,(int32_t)cs);}
    for(unsigned j=g->count;j;j--){
        struct command *c=&g->commands[j-1];
        if(c->image){enum ssx3_gpu_texture_image_status ts=ssx3_gpu_texture_image_destroy(&c->image);
            if(ts)return cleanup_refused(p,g,SSX3_GPU_PIPELINE_CLEANUP_IMAGE_DESTROY,j-1,SSX3_GPU_PIPELINE_TEXTURE,(int32_t)ts);}
        if(c->batch){enum ssx3_gpu_vertex_batch_status vs=ssx3_gpu_vertex_batch_destroy(&c->batch);
            if(vs)return cleanup_refused(p,g,SSX3_GPU_PIPELINE_CLEANUP_BATCH_DESTROY,j-1,SSX3_GPU_PIPELINE_VERTEX,(int32_t)vs);}
        if(c->snapshot.snapshot_id){enum ssx3_gpu_draw_status ds=ssx3_gpu_draw_snapshot_destroy(g->source,&c->snapshot);
            if(ds)return cleanup_refused(p,g,SSX3_GPU_PIPELINE_CLEANUP_SNAPSHOT_DESTROY,j-1,SSX3_GPU_PIPELINE_SOURCE,(int32_t)ds);}
    }
    if(g->source){enum ssx3_gpu_draw_status ds=ssx3_gpu_draw_owner_destroy(&g->source);
        if(ds)return cleanup_refused(p,g,SSX3_GPU_PIPELINE_CLEANUP_DRAW_OWNER_DESTROY,UINT32_MAX,SSX3_GPU_PIPELINE_SOURCE,(int32_t)ds);}
    free(g);*slot=NULL;cleanup_clear(p);return SSX3_GPU_PIPELINE_OK;
}
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_create(ssx3_gpu_draw_pipeline **out,
    const struct ssx3_gpu_draw_pipeline_options *o){
    if(!out||*out||!o)return SSX3_GPU_PIPELINE_ARGUMENT;
    if(o->profile!=SSX3_GPU_DRAW_PIPELINE_NATIVE_V1||o->flags||o->clip_policy!=SSX3_GPU_DRAW_PIPELINE_CLIP_HOMOGENEOUS_V1)
        return SSX3_GPU_PIPELINE_UNSUPPORTED;
    if(!o->width||!o->height||o->width>2048||o->height>2048||
        !o->maximum_copied_bytes||o->maximum_copied_bytes>64u*1024u*1024u||
        !o->maximum_chain_bytes||o->maximum_chain_bytes>64u*1024u*1024u||
        !o->maximum_readback_bytes||o->maximum_readback_bytes>16u*1024u*1024u||
        (size_t)o->width*o->height*4>o->maximum_readback_bytes||
        !o->maximum_sample_tests||o->maximum_sample_tests>134217728u)return SSX3_GPU_PIPELINE_LIMIT;
    ssx3_gpu_draw_pipeline *p=calloc(1,sizeof *p);if(!p)return SSX3_GPU_PIPELINE_NOMEM;
    uint_fast64_t gen=atomic_load(&generations);
    do{if(gen==UINT64_MAX){free(p);return SSX3_GPU_PIPELINE_LIMIT;}}
    while(!atomic_compare_exchange_weak(&generations,&gen,gen+1));
    if(pthread_mutex_init(&p->lock,NULL)){free(p);return SSX3_GPU_PIPELINE_NOMEM;}
    p->slot=out;p->thread=pthread_self();p->options=*o;p->generation=gen;p->next_lease=1;
    epoch_begin(p);*out=p;return SSX3_GPU_PIPELINE_OK;
}
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_stage(ssx3_gpu_draw_pipeline *p,
    uint32_t count,const struct ssx3_gpu_draw_pipeline_draw *draws){
    enum ssx3_gpu_draw_pipeline_status s=enter(p);if(s)return s;
    if(p->closing)return leave(p,SSX3_GPU_PIPELINE_CLOSING);
    if(p->candidate)return leave(p,fail(p,SSX3_GPU_PIPELINE_STATE,UINT32_MAX));
    if(!draws||!count||count>SSX3_GPU_DRAW_PIPELINE_DRAWS)return leave(p,fail(p,SSX3_GPU_PIPELINE_ARGUMENT,UINT32_MAX));
    size_t decoded=0;
    for(unsigned i=0;i<count;i++){
        const struct ssx3_gpu_draw_pipeline_draw *d=&draws[i];
        if(d->primitive!=SSX3_GPU_DRAW_TRIANGLE_LIST||d->input.primitive!=d->primitive||
            (d->mode!=SSX3_GPU_VERTEX_BATCH_INDEXED&&d->mode!=SSX3_GPU_VERTEX_BATCH_NONINDEXED)||
            d->samples.profile!=1||d->samples.sample_count!=4||d->samples.pattern!=1||d->samples.flags||
            d->texture.owner_generation||d->texture.snapshot_id||d->texture.source_generation||d->texture.program_identity)
            return leave(p,fail(p,SSX3_GPU_PIPELINE_UNSUPPORTED,i));
        if(d->raster.width!=p->options.width||d->raster.height!=p->options.height||
            !d->count||d->count>4096||d->first%3||d->count%3||
            d->texture.maximum_rgba_bytes>64u*1024u*1024u-decoded)
            return leave(p,fail(p,SSX3_GPU_PIPELINE_LIMIT,i));
        decoded+=d->texture.maximum_rgba_bytes;
    }
    epoch_begin(p); /* Only a fully preflighted new stage starts an epoch. */
    p->candidate=calloc(1,sizeof *p->candidate);
    if(!p->candidate)return leave(p,fail(p,SSX3_GPU_PIPELINE_NOMEM,UINT32_MAX));
    struct graph *g=p->candidate;g->count=count;p->phase=SSX3_GPU_PIPELINE_FAILED;
    enum ssx3_gpu_draw_status ds=ssx3_gpu_draw_owner_create(&g->source,p->options.maximum_copied_bytes);
    if(ds!=SSX3_GPU_DRAW_OK)return leave(p,source_error(p,UINT32_MAX,ds));
    for(unsigned i=0;i<count;i++){
        const struct ssx3_gpu_draw_pipeline_draw *d=&draws[i];struct command *c=&g->commands[i];
        ds=ssx3_gpu_draw_snapshot_create(g->source,&d->input,&c->snapshot);
        if(ds!=SSX3_GPU_DRAW_OK)return leave(p,source_error(p,i,ds));
        c->vertex=d->vertex;c->texture=d->texture;
        c->texture.owner_generation=c->snapshot.owner_generation;c->texture.snapshot_id=c->snapshot.snapshot_id;
        c->texture.source_generation=d->input.source_generation;c->texture.program_identity=d->input.program_identity;
        struct ssx3_gpu_draw_compose_sample_draw *target=&g->draws[i];
        target->draw.request.mode=d->mode;target->draw.request.topology=d->primitive;
        target->draw.request.first=d->first;target->draw.request.count=d->count;
        target->draw.raster=d->raster;target->samples=d->samples;target->fragment=d->fragment;
    }
    p->phase=SSX3_GPU_PIPELINE_STAGED;return leave(p,fail(p,SSX3_GPU_PIPELINE_OK,UINT32_MAX));
}
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_execute(ssx3_gpu_draw_pipeline *p){
    enum ssx3_gpu_draw_pipeline_status s=enter(p);if(s)return s;
    if(p->closing)return leave(p,SSX3_GPU_PIPELINE_CLOSING);
    if(active(p))return leave(p,fail(p,SSX3_GPU_PIPELINE_BUSY,UINT32_MAX));
    if(!p->candidate||p->phase!=SSX3_GPU_PIPELINE_STAGED)return leave(p,fail(p,SSX3_GPU_PIPELINE_STATE,UINT32_MAX));
    if(p->publication==UINT64_MAX)return leave(p,fail(p,SSX3_GPU_PIPELINE_LIMIT,UINT32_MAX));
    epoch_begin(p); /* Accepted execution, after all current-reader guards. */
    struct graph *g=p->candidate;p->phase=SSX3_GPU_PIPELINE_FAILED;
    for(unsigned i=0;i<g->count;i++){
        struct command *c=&g->commands[i];struct ssx3_gpu_draw_compose_draw *d=&g->draws[i].draw;
        enum ssx3_gpu_vertex_batch_status vs=ssx3_gpu_vertex_batch_create(&c->batch,g->source,&c->snapshot,&c->vertex);
        if(vs!=SSX3_GPU_VERTEX_BATCH_OK)return leave(p,vertex_error(p,i,vs));
        vs=ssx3_gpu_vertex_batch_get_identity(c->batch,&d->request.expected);
        if(vs!=SSX3_GPU_VERTEX_BATCH_OK)return leave(p,vertex_error(p,i,vs));
        vs=ssx3_gpu_vertex_batch_prepare(c->batch);
        if(vs!=SSX3_GPU_VERTEX_BATCH_OK)return leave(p,vertex_error(p,i,vs));
        enum ssx3_gpu_texture_image_status ts=ssx3_gpu_texture_image_create(&c->image,g->source,&c->snapshot,&c->texture);
        if(ts!=SSX3_GPU_TEXTURE_IMAGE_OK)return leave(p,texture_error(p,i,ts));
        ts=ssx3_gpu_texture_image_materialize(c->image);
        if(ts!=SSX3_GPU_TEXTURE_IMAGE_OK)return leave(p,texture_error(p,i,ts));
        d->batch=c->batch;d->image=c->image;
    }
    const struct ssx3_gpu_draw_compose_options co={SSX3_GPU_DRAW_COMPOSE_STENCIL4_V1,0,
        p->options.width,p->options.height,g->count,p->options.maximum_chain_bytes,p->options.maximum_sample_tests};
    enum ssx3_gpu_draw_compose_status cs=ssx3_gpu_draw_compose_create_samples(&g->compose,&co,g->draws);
    if(cs!=SSX3_GPU_DRAW_COMPOSE_OK)return leave(p,compose_error(p,cs));
    cs=ssx3_gpu_draw_compose_render(g->compose);
    if(cs!=SSX3_GPU_DRAW_COMPOSE_OK)return leave(p,compose_error(p,cs));
    cs=ssx3_gpu_draw_compose_retain_samples(g->compose,&g->computed);
    if(cs!=SSX3_GPU_DRAW_COMPOSE_OK)return leave(p,compose_error(p,cs));
    const struct ssx3_gpu_present_sdl_options po={SSX3_GPU_PRESENT_SDL_VULKAN_V1,0,
        p->options.width,p->options.height,p->options.maximum_readback_bytes};
    enum ssx3_gpu_present_sdl_status ps=ssx3_gpu_present_sdl_create(&g->presenter,&po,&p->error.sdl_detail);
    if(ps!=SSX3_GPU_PRESENT_SDL_OK)return leave(p,sdl_error(p,ps));
    cs=ssx3_gpu_draw_compose_present_samples(g->compose,&g->computed,g->presenter);
    if(cs!=SSX3_GPU_DRAW_COMPOSE_OK){
        compose_error(p,cs);p->error.sdl=p->error.compose_detail.present;
        (void)ssx3_gpu_present_sdl_last_error(g->presenter,&p->error.sdl_detail);
        return leave(p,p->error.status);
    }
    ps=ssx3_gpu_present_sdl_retain(g->presenter,&g->readback);
    if(ps!=SSX3_GPU_PRESENT_SDL_OK)return leave(p,sdl_error(p,ps));
    /* No more fallible construction before publication. The retired graph is
     * still owned, even if a lower teardown refuses during this call. */
    p->candidate=p->current;p->current=g;p->publication++;
    p->phase=p->candidate?SSX3_GPU_PIPELINE_RETIRING:SSX3_GPU_PIPELINE_EMPTY;
    if(cleanup(p,&p->candidate)==SSX3_GPU_PIPELINE_OK)p->phase=SSX3_GPU_PIPELINE_EMPTY;
    return leave(p,SSX3_GPU_PIPELINE_OK);
}
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_discard_candidate(ssx3_gpu_draw_pipeline *p){
    enum ssx3_gpu_draw_pipeline_status s=enter(p);if(s)return s;
    if(p->closing)return leave(p,SSX3_GPU_PIPELINE_CLOSING);
    s=cleanup(p,&p->candidate);if(!s)p->phase=SSX3_GPU_PIPELINE_EMPTY;
    return leave(p,s);
}
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_retain(ssx3_gpu_draw_pipeline *p,struct ssx3_gpu_draw_pipeline_view *out){
    enum ssx3_gpu_draw_pipeline_status s=enter(p);if(s)return s;
    if(p->closing)return leave(p,SSX3_GPU_PIPELINE_CLOSING);
    if(!p->current)return leave(p,SSX3_GPU_PIPELINE_STATE);
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_GPU_PIPELINE_DESTINATION);
    struct ssx3_gpu_draw_pipeline_view zero;memset(&zero,0,sizeof zero);
    if(memcmp(out,&zero,sizeof *out))return leave(p,SSX3_GPU_PIPELINE_ARGUMENT);
    unsigned i=0;while(i<SSX3_GPU_DRAW_PIPELINE_VIEWS&&p->readers[i].slot)i++;
    if(i==SSX3_GPU_DRAW_PIPELINE_VIEWS||p->next_lease==UINT64_MAX)return leave(p,SSX3_GPU_PIPELINE_LIMIT);
    struct reader *r=&p->readers[i];memset(&r->exact,0,sizeof r->exact);
    r->exact.computed=p->current->computed;r->exact.readback=p->current->readback;
    r->exact.owner_generation=p->generation;r->exact.publication_id=p->publication;r->exact.lease_id=p->next_lease++;
    r->slot=out;memcpy(out,&r->exact,sizeof *out);return leave(p,SSX3_GPU_PIPELINE_OK);
}
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_release(ssx3_gpu_draw_pipeline *p,struct ssx3_gpu_draw_pipeline_view *view){
    enum ssx3_gpu_draw_pipeline_status s=enter(p);if(s)return s;
    if(!view)return leave(p,SSX3_GPU_PIPELINE_ARGUMENT);
    for(unsigned i=0;i<SSX3_GPU_DRAW_PIPELINE_VIEWS;i++){
        struct reader *r=&p->readers[i];
        if(r->slot==view&&!memcmp(view,&r->exact,sizeof *view)){
            memset(view,0,sizeof *view);memset(r,0,sizeof *r);return leave(p,SSX3_GPU_PIPELINE_OK);
        }
    }
    return leave(p,SSX3_GPU_PIPELINE_STALE);
}
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_get_state(ssx3_gpu_draw_pipeline *p,struct ssx3_gpu_draw_pipeline_state *out){
    enum ssx3_gpu_draw_pipeline_status s=enter(p);if(s)return s;
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_GPU_PIPELINE_DESTINATION);
    struct ssx3_gpu_draw_pipeline_state v;memset(&v,0,sizeof v);
    v.owner_generation=p->generation;v.publication_id=p->publication;v.candidate_phase=p->phase;
    v.ready=p->current!=NULL;v.closing=p->closing;v.active_views=active(p);v.candidate_draw_count=p->candidate?p->candidate->count:0;
    memcpy(out,&v,sizeof v);return leave(p,SSX3_GPU_PIPELINE_OK);
}
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_last_error(ssx3_gpu_draw_pipeline *p,struct ssx3_gpu_draw_pipeline_error *out){
    enum ssx3_gpu_draw_pipeline_status s=enter(p);if(s)return s;
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_GPU_PIPELINE_DESTINATION);
    memcpy(out,&p->error,sizeof *out);return leave(p,SSX3_GPU_PIPELINE_OK);
}
enum ssx3_gpu_draw_pipeline_status ssx3_gpu_draw_pipeline_destroy(ssx3_gpu_draw_pipeline **slot){
    if(!slot||!*slot)return SSX3_GPU_PIPELINE_ARGUMENT;
    ssx3_gpu_draw_pipeline *p=*slot;enum ssx3_gpu_draw_pipeline_status s=enter(p);if(s)return s;
    if(slot!=p->slot)return leave(p,SSX3_GPU_PIPELINE_STALE);
    if(active(p))return leave(p,SSX3_GPU_PIPELINE_BUSY);
    p->closing=1;s=cleanup(p,&p->candidate);
    if(!s){p->phase=SSX3_GPU_PIPELINE_EMPTY;s=cleanup(p,&p->current);}
    if(s)return leave(p,s);
    pthread_mutex_unlock(&p->lock);pthread_mutex_destroy(&p->lock);free(p);*slot=NULL;return SSX3_GPU_PIPELINE_OK;
}
