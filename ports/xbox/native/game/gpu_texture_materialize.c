#include "gpu_texture_materialize.h"
#include "gpu_texture_decode.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

struct consumer {struct ssx3_gpu_texture_image_view *slot;uint64_t id;};
struct ssx3_gpu_texture_image {
    pthread_mutex_t lock;
    ssx3_gpu_texture_image **slot;
    ssx3_gpu_draw_owner *owner;
    const struct ssx3_gpu_draw_snapshot *snapshot;
    struct ssx3_gpu_draw_lease source;
    struct ssx3_gpu_texture_image_options options;
    struct ssx3_gpu_texture_image_level levels[SSX3_GPU_TEXTURE_IMAGE_LEVELS];
    struct consumer consumers[SSX3_GPU_TEXTURE_IMAGE_VIEWS];
    unsigned char *rgba;
    size_t bytes;
    uint64_t generation,next_lease;
    int ready,closing;
};
static atomic_uint_fast64_t generations=1;
static int mul(size_t a,size_t b,size_t *out){if(b && a>SIZE_MAX/b)return 0;*out=a*b;return 1;}
static int add(size_t a,size_t b,size_t *out){if(a>SIZE_MAX-b)return 0;*out=a+b;return 1;}
static unsigned dxt(unsigned format) {
    if(format==SSX3_GPU_TEXTURE_IMAGE_DXT1)return SSX3_GPU_DXT1;
    if(format==SSX3_GPU_TEXTURE_IMAGE_DXT3)return SSX3_GPU_DXT3;
    if(format==SSX3_GPU_TEXTURE_IMAGE_DXT5)return SSX3_GPU_DXT5;
    return 0;
}
static unsigned draw_format(unsigned format) {
    if(format==SSX3_GPU_TEXTURE_IMAGE_RGBA8)return SSX3_GPU_DRAW_RAW4;
    if(format==SSX3_GPU_TEXTURE_IMAGE_DXT1)return SSX3_GPU_DRAW_DXT1;
    if(format==SSX3_GPU_TEXTURE_IMAGE_DXT3)return SSX3_GPU_DRAW_DXT3;
    if(format==SSX3_GPU_TEXTURE_IMAGE_DXT5)return SSX3_GPU_DRAW_DXT5;
    return 0;
}
static unsigned chain_levels(uint32_t w,uint32_t h) {
    unsigned levels=1;
    while(w>1 || h>1){w=w>1?w/2:1;h=h>1?h/2:1;levels++;}
    return levels;
}
static int overlaps(const void *a,size_t an,const void *b,size_t bn) {
    return bn && (uintptr_t)a<(uintptr_t)b+bn && (uintptr_t)b<(uintptr_t)a+an;
}
static int source_current(ssx3_gpu_texture_image *image) {
    const struct ssx3_gpu_texture_image_options *o=&image->options;
    const struct ssx3_gpu_draw_view *v=image->source.data;
    return o->owner_generation==image->source.owner_generation && o->snapshot_id==image->source.snapshot_id &&
        image->snapshot->owner_generation==image->source.owner_generation &&
        image->snapshot->snapshot_id==image->source.snapshot_id &&
        o->source_generation==v->source_generation && o->program_identity==v->program_identity;
}
static int destination(ssx3_gpu_texture_image *image,const void *out,size_t bytes) {
    if(!out || bytes>UINTPTR_MAX-(uintptr_t)out || overlaps(out,bytes,image,sizeof *image) ||
        overlaps(out,bytes,image->slot,sizeof *image->slot) || overlaps(out,bytes,image->snapshot,sizeof *image->snapshot) ||
        overlaps(out,bytes,image->source.data,sizeof *image->source.data) || overlaps(out,bytes,image->rgba,image->bytes))return 0;
    const struct ssx3_gpu_draw_view *v=image->source.data;
    if(overlaps(out,bytes,v->program_words.data,v->program_words.bytes) ||
       overlaps(out,bytes,v->constants.data,v->constants.bytes))return 0;
    for(unsigned i=0;i<v->resource_count;i++)if(overlaps(out,bytes,v->resources[i].source.data,v->resources[i].source.bytes))return 0;
    for(unsigned i=0;i<SSX3_GPU_TEXTURE_IMAGE_VIEWS;i++)if(image->consumers[i].slot &&
        overlaps(out,bytes,image->consumers[i].slot,sizeof *image->consumers[i].slot))return 0;
    return 1;
}
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_create(ssx3_gpu_texture_image **out,
    ssx3_gpu_draw_owner *owner,const struct ssx3_gpu_draw_snapshot *snapshot,
    const struct ssx3_gpu_texture_image_options *options)
{
    if(!out || *out || !owner || !snapshot || !options)return SSX3_GPU_TEXTURE_IMAGE_ARGUMENT;
    if((options->profile!=SSX3_GPU_TEXTURE_IMAGE_NATIVE_V1 &&
        options->profile!=SSX3_GPU_TEXTURE_IMAGE_SUPPLIED_LEVELS_V2) || !draw_format(options->format) || options->flags)
        return SSX3_GPU_TEXTURE_IMAGE_PROFILE;
    if(!options->width || !options->height || options->width>8192 || options->height>8192 ||
        !options->level_count || options->level_count>chain_levels(options->width,options->height) ||
        (options->profile==SSX3_GPU_TEXTURE_IMAGE_NATIVE_V1 &&
         options->level_count!=chain_levels(options->width,options->height)) ||
        options->level_count>SSX3_GPU_TEXTURE_IMAGE_LEVELS)
        return SSX3_GPU_TEXTURE_IMAGE_GEOMETRY;
    if(!options->maximum_rgba_bytes || options->maximum_rgba_bytes>64u*1024u*1024u)return SSX3_GPU_TEXTURE_IMAGE_LIMIT;
    ssx3_gpu_texture_image *image=calloc(1,sizeof *image);if(!image)return SSX3_GPU_TEXTURE_IMAGE_NOMEM;
    uint_fast64_t gen=atomic_load(&generations);
    do {if(gen==UINT64_MAX){free(image);return SSX3_GPU_TEXTURE_IMAGE_LIMIT;}}
    while(!atomic_compare_exchange_weak(&generations,&gen,gen+1));
    if(pthread_mutex_init(&image->lock,NULL)){free(image);return SSX3_GPU_TEXTURE_IMAGE_NOMEM;}
    enum ssx3_gpu_draw_status retained=ssx3_gpu_draw_retain(owner,snapshot,&image->source);
    if(retained!=SSX3_GPU_DRAW_OK){pthread_mutex_destroy(&image->lock);free(image);
        return retained==SSX3_GPU_DRAW_BUSY?SSX3_GPU_TEXTURE_IMAGE_BUSY:SSX3_GPU_TEXTURE_IMAGE_LEASE;}
    image->slot=out;image->owner=owner;image->snapshot=snapshot;image->options=*options;
    image->generation=gen;image->next_lease=1;*out=image;return SSX3_GPU_TEXTURE_IMAGE_OK;
}
static enum ssx3_gpu_texture_image_status plan(ssx3_gpu_texture_image *image,
    struct ssx3_gpu_texture_image_level levels[SSX3_GPU_TEXTURE_IMAGE_LEVELS],size_t *total)
{
    if(!source_current(image))return SSX3_GPU_TEXTURE_IMAGE_STALE;
    const struct ssx3_gpu_texture_image_options *o=&image->options;
    const struct ssx3_gpu_draw_view *v=image->source.data;
    uint32_t w=o->width,h=o->height;*total=0;
    for(unsigned level=0;level<o->level_count;level++){
        unsigned index=o->resources[level];if(index>=v->resource_count)return SSX3_GPU_TEXTURE_IMAGE_GEOMETRY;
        const struct ssx3_gpu_draw_resource *r=&v->resources[index];
        if(!o->resource_identities[level] || o->resource_identities[level]!=r->identity)return SSX3_GPU_TEXTURE_IMAGE_STALE;
        if(r->kind!=SSX3_GPU_DRAW_TEXTURE || r->format!=draw_format(o->format))return SSX3_GPU_TEXTURE_IMAGE_PROFILE;
        if(!r->source.data || !r->source.bytes || r->source.bytes>UINTPTR_MAX-(uintptr_t)r->source.data)return SSX3_GPU_TEXTURE_IMAGE_SPAN;
        for(unsigned prior=0;prior<level;prior++){
            const struct ssx3_gpu_draw_resource *other=&v->resources[o->resources[prior]];
            if(index==o->resources[prior] || r->identity==other->identity ||
                overlaps(r->source.data,r->source.bytes,other->source.data,other->source.bytes))return SSX3_GPU_TEXTURE_IMAGE_GEOMETRY;
        }
        const struct ssx3_gpu_texture_geometry *g=&r->geometry;
        if(g->depth!=1)return SSX3_GPU_TEXTURE_IMAGE_PROFILE;
        if(dxt(o->format)){
            uint32_t physical_w=(w+3u)&~3u,physical_h=(h+3u)&~3u;size_t blocks,need;
            if(g->layout!=SSX3_GPU_TEXTURE_LINEAR || g->width!=physical_w || g->height!=physical_h ||
                g->texel_bytes || g->row_pitch || g->slice_pitch)return SSX3_GPU_TEXTURE_IMAGE_GEOMETRY;
            if(!mul(physical_w/4,physical_h/4,&blocks) || !mul(blocks,dxt(o->format)==1?8:16,&need))return SSX3_GPU_TEXTURE_IMAGE_LIMIT;
            if(need!=r->source.bytes)return SSX3_GPU_TEXTURE_IMAGE_SPAN;
        }else{
            if(g->width!=w || g->height!=h || g->texel_bytes!=4)return SSX3_GPU_TEXTURE_IMAGE_GEOMETRY;
            size_t last;
            if(ssx3_gpu_texture_offset(g,w-1,h-1,0,r->source.bytes,&last)!=SSX3_GPU_TEXTURE_OK)return SSX3_GPU_TEXTURE_IMAGE_GEOMETRY;
            size_t need;
            if(g->layout==SSX3_GPU_TEXTURE_LINEAR)need=g->slice_pitch;
            else if(!add(last,4,&need))return SSX3_GPU_TEXTURE_IMAGE_LIMIT;
            if(need!=r->source.bytes)return SSX3_GPU_TEXTURE_IMAGE_SPAN;
        }
        size_t row,bytes;
        if(!mul(w,4,&row) || !mul(row,h,&bytes) || !add(*total,bytes,total))return SSX3_GPU_TEXTURE_IMAGE_LIMIT;
        levels[level]=(struct ssx3_gpu_texture_image_level){w,h,row,bytes,r->identity,NULL};
        if(*total>o->maximum_rgba_bytes)return SSX3_GPU_TEXTURE_IMAGE_LIMIT;
        w=w>1?w/2:1;h=h>1?h/2:1;
    }
    return SSX3_GPU_TEXTURE_IMAGE_OK;
}
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_materialize(ssx3_gpu_texture_image *image) {
    if(!image)return SSX3_GPU_TEXTURE_IMAGE_ARGUMENT;
    if(pthread_mutex_trylock(&image->lock))return SSX3_GPU_TEXTURE_IMAGE_BUSY;
    enum ssx3_gpu_texture_image_status result=SSX3_GPU_TEXTURE_IMAGE_OK;
    if(image->closing){result=SSX3_GPU_TEXTURE_IMAGE_CLOSING;goto done;}
    if(!source_current(image)){result=SSX3_GPU_TEXTURE_IMAGE_STALE;goto done;}
    if(image->ready)goto done;
    struct ssx3_gpu_texture_image_level levels[SSX3_GPU_TEXTURE_IMAGE_LEVELS];memset(levels,0,sizeof levels);size_t total=0;
    result=plan(image,levels,&total);if(result!=SSX3_GPU_TEXTURE_IMAGE_OK)goto done;
    unsigned char *rgba=malloc(total);if(!rgba){result=SSX3_GPU_TEXTURE_IMAGE_NOMEM;goto done;}
    size_t offset=0;const struct ssx3_gpu_draw_view *v=image->source.data;
    for(unsigned level=0;level<image->options.level_count;level++){
        const struct ssx3_gpu_draw_resource *r=&v->resources[image->options.resources[level]];
        unsigned char *output=rgba+offset;int ok;
        if(dxt(image->options.format))ok=ssx3_gpu_texture_decode_2d_edges(dxt(image->options.format),levels[level].width,
            levels[level].height,r->source.data,r->source.bytes,output,levels[level].bytes,levels[level].row_stride)==SSX3_GPU_DECODE_OK;
        else ok=ssx3_gpu_texture_copy_linear(&r->geometry,r->source.data,r->source.bytes,output,levels[level].bytes)==SSX3_GPU_TEXTURE_OK;
        if(!ok){free(rgba);result=SSX3_GPU_TEXTURE_IMAGE_DECODE;goto done;}
        levels[level].rgba=output;offset+=levels[level].bytes;
    }
    memcpy(image->levels,levels,sizeof levels);image->rgba=rgba;image->bytes=total;image->ready=1;
done:
    pthread_mutex_unlock(&image->lock);return result;
}
static int vacant(const struct ssx3_gpu_texture_image_view *v) {
    return !v->levels&&!v->level_count&&!v->rgba_bytes&&!v->image_generation&&!v->lease_id&&
        !v->owner_generation&&!v->snapshot_id&&!v->source_generation&&!v->program_identity;
}
static struct consumer *consumer(ssx3_gpu_texture_image *image,const struct ssx3_gpu_texture_image_view *v) {
    if(!v || v->levels!=image->levels || v->level_count!=image->options.level_count || v->rgba_bytes!=image->bytes ||
       v->image_generation!=image->generation || v->owner_generation!=image->source.owner_generation ||
       v->snapshot_id!=image->source.snapshot_id || v->source_generation!=image->options.source_generation ||
       v->program_identity!=image->options.program_identity)return NULL;
    for(unsigned i=0;i<SSX3_GPU_TEXTURE_IMAGE_VIEWS;i++)if(image->consumers[i].slot==v && image->consumers[i].id==v->lease_id)return &image->consumers[i];
    return NULL;
}
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_retain(ssx3_gpu_texture_image *image,struct ssx3_gpu_texture_image_view *out) {
    if(!image || !out)return SSX3_GPU_TEXTURE_IMAGE_ARGUMENT;
    if(pthread_mutex_trylock(&image->lock))return SSX3_GPU_TEXTURE_IMAGE_BUSY;
    enum ssx3_gpu_texture_image_status result=SSX3_GPU_TEXTURE_IMAGE_OK;unsigned slot=0;
    if(!vacant(out)){result=SSX3_GPU_TEXTURE_IMAGE_ARGUMENT;goto done;}
    if(image->closing){result=SSX3_GPU_TEXTURE_IMAGE_CLOSING;goto done;}
    if(!image->ready){result=SSX3_GPU_TEXTURE_IMAGE_NOT_READY;goto done;}
    if(!source_current(image)){result=SSX3_GPU_TEXTURE_IMAGE_STALE;goto done;}
    if(!destination(image,out,sizeof *out)){result=SSX3_GPU_TEXTURE_IMAGE_DESTINATION;goto done;}
    while(slot<SSX3_GPU_TEXTURE_IMAGE_VIEWS && image->consumers[slot].slot)slot++;
    if(slot==SSX3_GPU_TEXTURE_IMAGE_VIEWS || image->next_lease==UINT64_MAX){result=SSX3_GPU_TEXTURE_IMAGE_LIMIT;goto done;}
    uint64_t id=image->next_lease++;image->consumers[slot]=(struct consumer){out,id};
    *out=(struct ssx3_gpu_texture_image_view){image->levels,image->options.level_count,image->bytes,image->generation,id,
        image->source.owner_generation,image->source.snapshot_id,image->options.source_generation,image->options.program_identity};
done:
    pthread_mutex_unlock(&image->lock);return result;
}
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_release(ssx3_gpu_texture_image *image,struct ssx3_gpu_texture_image_view *out) {
    if(!image || !out)return SSX3_GPU_TEXTURE_IMAGE_ARGUMENT;
    if(pthread_mutex_trylock(&image->lock))return SSX3_GPU_TEXTURE_IMAGE_BUSY;
    struct consumer *c=consumer(image,out);enum ssx3_gpu_texture_image_status result=SSX3_GPU_TEXTURE_IMAGE_STALE;
    if(c){memset(c,0,sizeof *c);memset(out,0,sizeof *out);result=SSX3_GPU_TEXTURE_IMAGE_OK;}
    pthread_mutex_unlock(&image->lock);return result;
}
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_pixel(ssx3_gpu_texture_image *image,
    const struct ssx3_gpu_texture_image_view *view,unsigned level,uint32_t x,uint32_t y,unsigned char rgba[4])
{
    if(!image || !view || !rgba)return SSX3_GPU_TEXTURE_IMAGE_ARGUMENT;
    if(pthread_mutex_trylock(&image->lock))return SSX3_GPU_TEXTURE_IMAGE_BUSY;
    enum ssx3_gpu_texture_image_status result=SSX3_GPU_TEXTURE_IMAGE_OK;
    if(!consumer(image,view) || !source_current(image)){result=SSX3_GPU_TEXTURE_IMAGE_STALE;goto done;}
    if(level>=image->options.level_count || x>=image->levels[level].width || y>=image->levels[level].height){result=SSX3_GPU_TEXTURE_IMAGE_GEOMETRY;goto done;}
    if(!destination(image,rgba,4)){result=SSX3_GPU_TEXTURE_IMAGE_DESTINATION;goto done;}
    memcpy(rgba,image->levels[level].rgba+(size_t)y*image->levels[level].row_stride+(size_t)x*4,4);
done:
    pthread_mutex_unlock(&image->lock);return result;
}
enum ssx3_gpu_texture_image_status ssx3_gpu_texture_image_destroy(ssx3_gpu_texture_image **slot) {
    if(!slot || !*slot || (*slot)->slot!=slot)return SSX3_GPU_TEXTURE_IMAGE_ARGUMENT;
    ssx3_gpu_texture_image *image=*slot;if(pthread_mutex_trylock(&image->lock))return SSX3_GPU_TEXTURE_IMAGE_BUSY;
    for(unsigned i=0;i<SSX3_GPU_TEXTURE_IMAGE_VIEWS;i++)if(image->consumers[i].slot){pthread_mutex_unlock(&image->lock);return SSX3_GPU_TEXTURE_IMAGE_BUSY;}
    image->closing=1;enum ssx3_gpu_draw_status released=ssx3_gpu_draw_release(image->owner,&image->source);
    if(released!=SSX3_GPU_DRAW_OK){pthread_mutex_unlock(&image->lock);
        return released==SSX3_GPU_DRAW_BUSY?SSX3_GPU_TEXTURE_IMAGE_BUSY:SSX3_GPU_TEXTURE_IMAGE_LEASE;}
    pthread_mutex_unlock(&image->lock);pthread_mutex_destroy(&image->lock);free(image->rgba);free(image);*slot=NULL;
    return SSX3_GPU_TEXTURE_IMAGE_OK;
}
