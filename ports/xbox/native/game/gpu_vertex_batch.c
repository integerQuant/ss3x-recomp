#include "gpu_vertex_batch.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

struct publication {
    struct ssx3_gpu_vertex_batch_output *slot;
    struct ssx3_gpu_vertex_batch_output value;
};
struct ssx3_gpu_vertex_batch {
    pthread_mutex_t lock;
    ssx3_gpu_vertex_batch **slot;
    ssx3_gpu_draw_owner *owner;
    const struct ssx3_gpu_draw_snapshot *snapshot;
    struct ssx3_gpu_draw_lease source;
    ssx3_gpu_vertex_context *vertex;
    struct ssx3_gpu_vertex_batch_options options;
    struct ssx3_gpu_vertex_batch_identity identity;
    struct publication published[SSX3_GPU_VERTEX_BATCH_OUTPUTS];
    uint64_t generation,next_output;
    size_t used;
    int prepared,closing;
    struct ssx3_gpu_vertex_batch_error error;
};
static atomic_uint_fast64_t generations=1;
static int multiply(size_t a,size_t c,size_t *out) {
    if(c && a>SIZE_MAX/c)return 0;
    *out=a*c;return 1;
}
static int same_identity(const struct ssx3_gpu_vertex_batch_identity *a,
                         const struct ssx3_gpu_vertex_batch_identity *b) {
    return a->owner_generation==b->owner_generation && a->snapshot_id==b->snapshot_id &&
        a->source_generation==b->source_generation && a->program_identity==b->program_identity &&
        a->vertex_count==b->vertex_count && a->index_count==b->index_count;
}
static int vacant(const struct ssx3_gpu_vertex_batch_output *out) {
    const struct ssx3_gpu_vertex_batch_identity zero={0};
    return !out->data&&!out->bytes&&!out->count&&!out->first&&!out->mode&&
        !out->batch_generation&&!out->output_id&&same_identity(&out->source,&zero);
}
static enum ssx3_gpu_vertex_batch_status fail(ssx3_gpu_vertex_batch *b,
    enum ssx3_gpu_vertex_batch_status status,uint32_t element,uint32_t vertex)
{
    memset(&b->error,0,sizeof b->error);b->error.status=status;b->error.element=element;b->error.vertex=vertex;
    b->error.executor.step=UINT32_MAX;return status;
}
static enum ssx3_gpu_vertex_batch_status compute_error(ssx3_gpu_vertex_batch *b,
    enum ssx3_gpu_vertex_status status,uint32_t element,uint32_t vertex)
{
    enum ssx3_gpu_vertex_batch_status result=SSX3_GPU_VERTEX_BATCH_COMPUTE;
    if(status==SSX3_GPU_VERTEX_BUSY)result=SSX3_GPU_VERTEX_BATCH_BUSY;
    else if(status==SSX3_GPU_VERTEX_NOMEM)result=SSX3_GPU_VERTEX_BATCH_NOMEM;
    else if(status==SSX3_GPU_VERTEX_LEASE)result=SSX3_GPU_VERTEX_BATCH_LEASE;
    fail(b,result,element,vertex);
    b->error.executor.status=status;
    if (b->vertex && status!=SSX3_GPU_VERTEX_BUSY)
        (void)ssx3_gpu_vertex_last_error(b->vertex,&b->error.executor);
    return result;
}
static int overlap(const void *a,size_t an,const void *c,size_t cn) {
    return cn && (uintptr_t)a<(uintptr_t)c+cn && (uintptr_t)c<(uintptr_t)a+an;
}
static int destination(ssx3_gpu_vertex_batch *b,const void *out,size_t bytes) {
    if (!out || bytes>UINTPTR_MAX-(uintptr_t)out || overlap(out,bytes,b,sizeof *b) ||
        overlap(out,bytes,b->slot,sizeof *b->slot) || overlap(out,bytes,b->snapshot,sizeof *b->snapshot) ||
        overlap(out,bytes,b->source.data,sizeof *b->source.data))return 0;
    const struct ssx3_gpu_draw_view *v=b->source.data;
    if (overlap(out,bytes,v->program_words.data,v->program_words.bytes) ||
        overlap(out,bytes,v->constants.data,v->constants.bytes))return 0;
    for (unsigned i=0;i<v->resource_count;i++)
        if (overlap(out,bytes,v->resources[i].source.data,v->resources[i].source.bytes))return 0;
    for (unsigned i=0;i<SSX3_GPU_VERTEX_BATCH_OUTPUTS;i++)if(b->published[i].slot &&
        (overlap(out,bytes,b->published[i].slot,sizeof *b->published[i].slot) ||
         overlap(out,bytes,b->published[i].value.data,b->published[i].value.bytes)))return 0;
    return 1;
}
static int source_current(ssx3_gpu_vertex_batch *b) {
    const struct ssx3_gpu_draw_view *v=b->source.data;
    return b->snapshot->owner_generation==b->source.owner_generation &&
        b->snapshot->snapshot_id==b->source.snapshot_id && v->source_generation==b->identity.source_generation &&
        v->program_identity==b->identity.program_identity && v->vertex_count==b->identity.vertex_count &&
        v->index_count==b->identity.index_count;
}
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_create(ssx3_gpu_vertex_batch **out,
    ssx3_gpu_draw_owner *owner,const struct ssx3_gpu_draw_snapshot *snapshot,
    const struct ssx3_gpu_vertex_batch_options *options)
{
    if (!out || *out || !owner || !snapshot || !options) return SSX3_GPU_VERTEX_BATCH_ARGUMENT;
    if (!((options->profile==SSX3_GPU_VERTEX_BATCH_NATIVE_V1 && options->vertex.profile==SSX3_GPU_VERTEX_NV2A_CPU_11152557) ||
          (options->profile==SSX3_GPU_VERTEX_BATCH_FINITE_V2 &&
           (options->vertex.profile==SSX3_GPU_VERTEX_NV2A_CPU_RCC_FINITE_V2 || options->vertex.profile==SSX3_GPU_VERTEX_NV2A_CPU_RSQ_FINITE_V3))) ||
        !(options->vertex.required_output_mask&1) || (options->vertex.required_output_mask&~0x1ff9u))
        return SSX3_GPU_VERTEX_BATCH_PROFILE;
    if (options->maximum_vertices<3 || options->maximum_vertices>SSX3_GPU_VERTEX_BATCH_MAX_VERTICES ||
        !options->maximum_output_bytes || options->maximum_output_bytes>64u*1024u*1024u)
        return SSX3_GPU_VERTEX_BATCH_LIMIT;
    ssx3_gpu_vertex_batch *b=calloc(1,sizeof *b);
    if (!b)return SSX3_GPU_VERTEX_BATCH_NOMEM;
    uint_fast64_t gen=atomic_load(&generations);
    do {if(gen==UINT64_MAX){free(b);return SSX3_GPU_VERTEX_BATCH_LIMIT;}}
    while(!atomic_compare_exchange_weak(&generations,&gen,gen+1));
    if(pthread_mutex_init(&b->lock,NULL)){free(b);return SSX3_GPU_VERTEX_BATCH_NOMEM;}
    enum ssx3_gpu_draw_status retained=ssx3_gpu_draw_retain(owner,snapshot,&b->source);
    if(retained!=SSX3_GPU_DRAW_OK){pthread_mutex_destroy(&b->lock);free(b);
        return retained==SSX3_GPU_DRAW_BUSY?SSX3_GPU_VERTEX_BATCH_BUSY:SSX3_GPU_VERTEX_BATCH_LEASE;}
    const struct ssx3_gpu_draw_view *v=b->source.data;
    b->slot=out;b->owner=owner;b->snapshot=snapshot;b->options=*options;b->generation=gen;b->next_output=1;
    b->identity=(struct ssx3_gpu_vertex_batch_identity){b->source.owner_generation,b->source.snapshot_id,
        v->source_generation,v->program_identity,v->vertex_count,v->index_count};
    fail(b,SSX3_GPU_VERTEX_BATCH_OK,UINT32_MAX,UINT32_MAX);*out=b;
    return SSX3_GPU_VERTEX_BATCH_OK;
}
static enum ssx3_gpu_vertex_batch_status prepare_locked(ssx3_gpu_vertex_batch *b) {
    if(b->closing)return fail(b,SSX3_GPU_VERTEX_BATCH_CLOSING,UINT32_MAX,UINT32_MAX);
    if(!source_current(b))return fail(b,SSX3_GPU_VERTEX_BATCH_STALE,UINT32_MAX,UINT32_MAX);
    if(b->prepared)return fail(b,SSX3_GPU_VERTEX_BATCH_OK,UINT32_MAX,UINT32_MAX);
    enum ssx3_gpu_vertex_status status;
    if(!b->vertex){
        status=ssx3_gpu_vertex_create(&b->vertex,b->owner,b->snapshot,&b->options.vertex);
        if(status!=SSX3_GPU_VERTEX_OK)return compute_error(b,status,UINT32_MAX,UINT32_MAX);
    }
    status=ssx3_gpu_vertex_prepare(b->vertex);
    if(status!=SSX3_GPU_VERTEX_OK)return compute_error(b,status,UINT32_MAX,UINT32_MAX);
    b->prepared=1;return fail(b,SSX3_GPU_VERTEX_BATCH_OK,UINT32_MAX,UINT32_MAX);
}
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_prepare(ssx3_gpu_vertex_batch *b) {
    if(!b)return SSX3_GPU_VERTEX_BATCH_ARGUMENT;
    if(pthread_mutex_trylock(&b->lock))return SSX3_GPU_VERTEX_BATCH_BUSY;
    enum ssx3_gpu_vertex_batch_status result=prepare_locked(b);pthread_mutex_unlock(&b->lock);return result;
}
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_get_identity(ssx3_gpu_vertex_batch *b,
    struct ssx3_gpu_vertex_batch_identity *out)
{
    if(!b || !out)return SSX3_GPU_VERTEX_BATCH_ARGUMENT;
    if(pthread_mutex_trylock(&b->lock))return SSX3_GPU_VERTEX_BATCH_BUSY;
    enum ssx3_gpu_vertex_batch_status result=SSX3_GPU_VERTEX_BATCH_OK;
    if(!destination(b,out,sizeof *out))result=SSX3_GPU_VERTEX_BATCH_DESTINATION;
    else *out=b->identity;
    pthread_mutex_unlock(&b->lock);return result;
}
static uint32_t index_value(const unsigned char *p,unsigned width) {
    uint32_t result=0;for(unsigned i=0;i<width;i++)result|=(uint32_t)p[i]<<(i*8);return result;
}
static enum ssx3_gpu_vertex_batch_status geometry(ssx3_gpu_vertex_batch *b,
    const struct ssx3_gpu_vertex_batch_request *request,const unsigned char **indices,unsigned *width)
{
    if(!same_identity(&request->expected,&b->identity))return SSX3_GPU_VERTEX_BATCH_STALE;
    if(request->topology!=SSX3_GPU_DRAW_TRIANGLE_LIST ||
        (request->mode!=SSX3_GPU_VERTEX_BATCH_INDEXED && request->mode!=SSX3_GPU_VERTEX_BATCH_NONINDEXED))
        return SSX3_GPU_VERTEX_BATCH_PROFILE;
    if(!request->count || request->count%3 || request->first%3)return SSX3_GPU_VERTEX_BATCH_GEOMETRY;
    if(request->count>b->options.maximum_vertices)return SSX3_GPU_VERTEX_BATCH_LIMIT;
    const struct ssx3_gpu_draw_view *v=b->source.data;
    uint32_t available=request->mode==SSX3_GPU_VERTEX_BATCH_INDEXED?v->index_count:v->vertex_count;
    if(request->first>available || request->count>available-request->first)return SSX3_GPU_VERTEX_BATCH_GEOMETRY;
    *indices=NULL;*width=0;
    if(request->mode==SSX3_GPU_VERTEX_BATCH_INDEXED){
        if(!v->index_count || v->index_resource>=v->resource_count)return SSX3_GPU_VERTEX_BATCH_GEOMETRY;
        const struct ssx3_gpu_draw_resource *r=&v->resources[v->index_resource];
        if(r->kind!=SSX3_GPU_DRAW_INDEX)return SSX3_GPU_VERTEX_BATCH_GEOMETRY;
        if(r->format==SSX3_GPU_DRAW_U16LE)*width=2;
        else if(r->format==SSX3_GPU_DRAW_U32LE)*width=4;
        else return SSX3_GPU_VERTEX_BATCH_PROFILE;
        if(v->index_count>SIZE_MAX/(*width) || r->source.bytes!=(size_t)v->index_count*(*width))
            return SSX3_GPU_VERTEX_BATCH_GEOMETRY;
        *indices=r->source.data;
        /* Complete requested index preflight before the first computation. */
        for(uint32_t i=0;i<request->count;i++)
            if(index_value(*indices+(size_t)(request->first+i)*(*width),*width)>=v->vertex_count)
                return SSX3_GPU_VERTEX_BATCH_GEOMETRY;
    }
    return SSX3_GPU_VERTEX_BATCH_OK;
}
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_run(ssx3_gpu_vertex_batch *b,
    const struct ssx3_gpu_vertex_batch_request *request,struct ssx3_gpu_vertex_batch_output *out)
{
    if(!b || !request || !out)return SSX3_GPU_VERTEX_BATCH_ARGUMENT;
    if(pthread_mutex_trylock(&b->lock))return SSX3_GPU_VERTEX_BATCH_BUSY;
    if(!vacant(out)){pthread_mutex_unlock(&b->lock);return SSX3_GPU_VERTEX_BATCH_ARGUMENT;}
    enum ssx3_gpu_vertex_batch_status result=prepare_locked(b);
    if(result!=SSX3_GPU_VERTEX_BATCH_OK)goto done;
    if(!destination(b,out,sizeof *out) || overlap(out,sizeof *out,request,sizeof *request)){
        result=fail(b,SSX3_GPU_VERTEX_BATCH_DESTINATION,UINT32_MAX,UINT32_MAX);goto done;}
    const unsigned char *indices;unsigned width;
    result=geometry(b,request,&indices,&width);
    if(result!=SSX3_GPU_VERTEX_BATCH_OK){fail(b,result,UINT32_MAX,UINT32_MAX);goto done;}
    unsigned slot=0;while(slot<SSX3_GPU_VERTEX_BATCH_OUTPUTS && b->published[slot].slot)slot++;
    size_t bytes;
    if(slot==SSX3_GPU_VERTEX_BATCH_OUTPUTS || b->next_output==UINT64_MAX ||
        !multiply(request->count,sizeof(struct ssx3_gpu_vertex_result),&bytes)){
        result=fail(b,SSX3_GPU_VERTEX_BATCH_LIMIT,UINT32_MAX,UINT32_MAX);goto done;}
    if(bytes>b->options.maximum_output_bytes-b->used){result=fail(b,SSX3_GPU_VERTEX_BATCH_LIMIT,UINT32_MAX,UINT32_MAX);goto done;}
    struct ssx3_gpu_vertex_result *staging=calloc(request->count,sizeof *staging);
    if(!staging){result=fail(b,SSX3_GPU_VERTEX_BATCH_NOMEM,UINT32_MAX,UINT32_MAX);goto done;}
    for(uint32_t i=0;i<request->count;i++){
        uint32_t vertex=indices?index_value(indices+(size_t)(request->first+i)*width,width):request->first+i;
        enum ssx3_gpu_vertex_status computed=ssx3_gpu_vertex_execute(b->vertex,vertex,&staging[i]);
        if(computed!=SSX3_GPU_VERTEX_OK){result=compute_error(b,computed,i,vertex);free(staging);goto done;}
        if(staging[i].source_generation!=b->identity.source_generation ||
            staging[i].program_identity!=b->identity.program_identity ||
            staging[i].snapshot_id!=b->identity.snapshot_id || staging[i].vertex!=vertex){
            result=fail(b,SSX3_GPU_VERTEX_BATCH_STALE,i,vertex);free(staging);goto done;}
    }
    struct ssx3_gpu_vertex_batch_output value;memset(&value,0,sizeof value);
    value.data=staging;value.bytes=bytes;value.count=request->count;value.first=request->first;value.mode=request->mode;
    value.batch_generation=b->generation;value.output_id=b->next_output++;value.source=b->identity;
    b->published[slot].slot=out;b->published[slot].value=value;b->used+=bytes;*out=value;
    result=fail(b,SSX3_GPU_VERTEX_BATCH_OK,UINT32_MAX,UINT32_MAX);
done:
    pthread_mutex_unlock(&b->lock);return result;
}
static int same_output(const struct ssx3_gpu_vertex_batch_output *a,const struct ssx3_gpu_vertex_batch_output *c) {
    return a->data==c->data&&a->bytes==c->bytes&&a->count==c->count&&a->first==c->first&&a->mode==c->mode&&
        a->batch_generation==c->batch_generation&&a->output_id==c->output_id&&same_identity(&a->source,&c->source);
}
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_release(ssx3_gpu_vertex_batch *b,
    struct ssx3_gpu_vertex_batch_output *out)
{
    if(!b || !out)return SSX3_GPU_VERTEX_BATCH_ARGUMENT;
    if(pthread_mutex_trylock(&b->lock))return SSX3_GPU_VERTEX_BATCH_BUSY;
    enum ssx3_gpu_vertex_batch_status result=SSX3_GPU_VERTEX_BATCH_STALE;
    for(unsigned i=0;i<SSX3_GPU_VERTEX_BATCH_OUTPUTS;i++){
        struct publication *p=&b->published[i];
        if(p->slot!=out || !same_output(out,&p->value))continue;
        b->used-=p->value.bytes;free((void *)p->value.data);memset(p,0,sizeof *p);memset(out,0,sizeof *out);
        result=SSX3_GPU_VERTEX_BATCH_OK;break;
    }
    pthread_mutex_unlock(&b->lock);return result;
}
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_last_error(ssx3_gpu_vertex_batch *b,
    struct ssx3_gpu_vertex_batch_error *out)
{
    if(!b || !out)return SSX3_GPU_VERTEX_BATCH_ARGUMENT;
    if(pthread_mutex_trylock(&b->lock))return SSX3_GPU_VERTEX_BATCH_BUSY;
    enum ssx3_gpu_vertex_batch_status result=SSX3_GPU_VERTEX_BATCH_OK;
    if(!destination(b,out,sizeof *out))result=SSX3_GPU_VERTEX_BATCH_DESTINATION;
    else *out=b->error;
    pthread_mutex_unlock(&b->lock);return result;
}
enum ssx3_gpu_vertex_batch_status ssx3_gpu_vertex_batch_destroy(ssx3_gpu_vertex_batch **slot) {
    if(!slot || !*slot || (*slot)->slot!=slot)return SSX3_GPU_VERTEX_BATCH_ARGUMENT;
    ssx3_gpu_vertex_batch *b=*slot;
    if(pthread_mutex_trylock(&b->lock))return SSX3_GPU_VERTEX_BATCH_BUSY;
    for(unsigned i=0;i<SSX3_GPU_VERTEX_BATCH_OUTPUTS;i++)if(b->published[i].slot){
        pthread_mutex_unlock(&b->lock);return SSX3_GPU_VERTEX_BATCH_BUSY;}
    b->closing=1;
    if(b->vertex){
        enum ssx3_gpu_vertex_status status=ssx3_gpu_vertex_destroy(&b->vertex);
        if(status!=SSX3_GPU_VERTEX_OK){pthread_mutex_unlock(&b->lock);
            return status==SSX3_GPU_VERTEX_BUSY?SSX3_GPU_VERTEX_BATCH_BUSY:SSX3_GPU_VERTEX_BATCH_LEASE;}
    }
    enum ssx3_gpu_draw_status released=ssx3_gpu_draw_release(b->owner,&b->source);
    if(released!=SSX3_GPU_DRAW_OK){pthread_mutex_unlock(&b->lock);
        return released==SSX3_GPU_DRAW_BUSY?SSX3_GPU_VERTEX_BATCH_BUSY:SSX3_GPU_VERTEX_BATCH_LEASE;}
    pthread_mutex_unlock(&b->lock);pthread_mutex_destroy(&b->lock);free(b);*slot=NULL;
    return SSX3_GPU_VERTEX_BATCH_OK;
}
