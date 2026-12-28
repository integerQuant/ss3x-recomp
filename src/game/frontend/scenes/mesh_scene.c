#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_pose.h"
#include "rendering/renderer/owner.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
struct ssx3_menu_hierarchy_lease {
    struct ssx3_mesh_hierarchy_asset *value;
    int owned;
};
static uint16_t read16(const unsigned char *p)
{return (uint16_t)((uint16_t)p[0]|((uint16_t)p[1]<<8));}
static uint32_t read32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
/* A source interval is one real shared owner. Partial overlaps remain
 * unadmitted until all node consumers are converted together. */
static int hierarchy_find(struct ssx3_menu_mesh_scene *scene,const void *base,
                          size_t offset,size_t count,
                          struct ssx3_mesh_hierarchy_asset **found)
{
    *found=NULL;
    if(count>SIZE_MAX/80 || offset>SIZE_MAX-count*80)return 0;
    size_t end=offset+count*80;
    for(size_t i=0;i<scene->hierarchy_count;i++) {
        struct ssx3_mesh_hierarchy_asset *h=scene->hierarchies[i].value;
        if(h->source_base!=base)continue;
        size_t other_end=h->source_offset+h->count*80;
        if(h->source_offset==offset && h->count==count){*found=h;return 1;}
        if(offset<other_end && h->source_offset<end)return 0;
    }
    return 1;
}
static int snapshot(struct ssx3_mesh_influence_view **out,size_t *count,
                    const struct ssx3_mesh_local_influences *local)
{
    *count=local->count;
    if(!local->count)return 1;
    if(local->count>SIZE_MAX/sizeof **out)return 0;
    struct ssx3_mesh_influence_view *v=malloc(local->count*sizeof *v);
    if(!v)return 0;
    memcpy(v,local->entries,local->count*sizeof *v);*out=v;return 1;
}
/* 20991B/209926: resolve the mesh header's scalar permutation at the
 * asset boundary. A group can share one hierarchy with multiple mesh
 * headers; admit it only when the real matching headers agree. */
static int admit_scalar_map(struct ssx3_menu_mesh_scene_group *group)
{
    size_t count=(size_t)group->morph_weight_count;
    if(!count)return 1;
    uint32_t *map=malloc(count*sizeof *map);
    if(!map)return -1;
    int found=0;uint32_t maximum=0;
    if(group->canonical_backing) {
        const unsigned char *h=ssx3_scene_backing_data(group->canonical_backing);
        size_t bytes=ssx3_scene_backing_size(group->canonical_backing);
        if(!h||bytes<0x1c0){free(map);return 0;}
        const unsigned char *base=h+0x1c0;bytes-=0x1c0;
        size_t offset=read32(h+0x30);
        if(offset>bytes||count>(bytes-offset)/4){free(map);return 0;}
        for(size_t i=0;i<count;i++) {
            uint32_t index=read32(base+offset+4*i);
            if(index>=count){free(map);return 0;}
            map[i]=index;if(index>maximum)maximum=index;
        }
        found=1;
    }
    for(size_t p=0;p<4;p++)for(size_t j=0;j<group->pass_count[p];j++) {
        struct ssx3_menu_mesh_call *call=&group->passes[p][j];
        const unsigned char *h;unsigned char *base;size_t bytes;
        if(!ssx3_menu_mesh_call_span(call,&h,&base,&bytes)||
           base!=group->hierarchy->source_base)continue;
        if(read32(h+0x24)!=group->hierarchy->source_offset)continue;
        int16_t n;uint16_t bits=read16(h+0x1ac);memcpy(&n,&bits,sizeof n);
        if(n<0||(size_t)n!=count){free(map);return 0;}
        size_t offset=read32(h+0x30);
        if(offset>bytes||count>(bytes-offset)/4){free(map);return 0;}
        for(size_t i=0;i<count;i++) {
            uint32_t index=read32(base+offset+4*i);
            if(index>=count||(found&&map[i]!=index)){free(map);return 0;}
            map[i]=index;if(index>maximum)maximum=index;
        }
        found=1;
    }
    if(!found){free(map);return 0;}
    group->animation_scalar_map=map;group->animation_scalar_count=count;
    group->animation_scalar_max=maximum;
    return 1;
}
void ssx3_menu_mesh_scene_close(struct ssx3_menu_mesh_scene *scene)
{
    if(!scene)return;
    ssx3_menu_physics_pose_release(&scene->physics_history.current);
    ssx3_menu_physics_pose_release(&scene->physics_history.previous);
    ssx3_menu_physics_pose_release(&scene->physics_history.older);
    scene->physics_history.cut=scene->physics_history.recovery_step=0;
    for(size_t g=0;g<scene->group_count;g++) {
        free(scene->groups[g].animation_scalar_map);
        scene->groups[g].animation_scalar_map=NULL;
        scene->groups[g].animation_scalar_count=0;
        scene->groups[g].animation_scalar_max=0;
    }
    ssx3_menu_scene_pose_release(&scene->pose_snapshot);
    ssx3_menu_scene_pose_release(&scene->previous_pose_snapshot);
    ssx3_menu_scene_pose_origin_release(&scene->pose_origin);scene->pose_generation=scene->matrix_generation=0;scene->pose_error=0;scene->pose_pending=0;
    ssx3_mesh_palette_close(&scene->inverse_bind);
    free(scene->pose_current);free(scene->scaled_pose);free(scene->bone_transforms);
    free(scene->bone_positions);free(scene->bone_rotations);free(scene->bone_channel_offsets);
    scene->pose_current=scene->scaled_pose=NULL;scene->bone_transforms=NULL;
    scene->bone_positions=scene->bone_rotations=NULL;scene->bone_channel_offsets=NULL;scene->pose_count=0;
    free(scene->weights);free(scene->weight_initialized);scene->weights=NULL;scene->weight_initialized=NULL;scene->weight_count=0;scene->matrix_mask=0;
    for(size_t i=0;i<scene->hierarchy_count;i++)if(scene->hierarchies[i].owned) {
        ssx3_mesh_hierarchy_close(scene->hierarchies[i].value);
        free(scene->hierarchies[i].value);
    }
    free(scene->hierarchies);scene->hierarchies=NULL;
    scene->hierarchy_count=scene->hierarchy_capacity=0;
    free(scene->saved_texture_cache);scene->saved_texture_cache=NULL;scene->saved_texture_count=0;
    for(size_t p=0;p<4;p++){free(scene->shared_influences[p]);scene->shared_influences[p]=NULL;scene->shared_count[p]=0;}
    for(size_t g=0;g<scene->group_count;g++)for(size_t p=0;p<4;p++) {
        struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
        for(size_t i=0;i<group->pass_count[p];i++) {
            struct ssx3_menu_mesh_call *call=&group->passes[p][i];
            free(call->local_influences);call->local_influences=NULL;call->local_count=0;
            call->hierarchy_ref=NULL;
            ssx3_menu_mesh_close(&call->mesh);
        }
    }
    scene->ready=0;
}
enum ssx3_menu_mesh_scene_result ssx3_menu_mesh_scene_load(
    struct ssx3_menu_mesh_scene *scene,struct ssx3_renderer *renderer,
    struct ssx3_texture_registry *registry,const int32_t environment[10],
    const float zero_vector[4],
    struct ssx3_texture_load_outcome *outcome,int32_t *partial_texture)
{
    if(!scene||scene->ready||scene->hierarchies||scene->hierarchy_count||scene->saved_texture_cache||scene->saved_texture_count||(!scene->groups&&scene->group_count)||
       !renderer||!registry||!environment||!zero_vector||
       (scene->collection_count&&!scene->collections))return SSX3_MENU_SCENE_INVALID;
    for(size_t p=0;p<4;p++)if(scene->shared_influences[p]||scene->shared_count[p])return SSX3_MENU_SCENE_INVALID;
    for(size_t g=0;g<scene->group_count;g++) {
        struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
        if(!group->hierarchy || !group->hierarchy->source_base || group->sort_key<0 || group->morph_weight_count<0||
           group->animation_scalar_map||group->animation_scalar_count)return SSX3_MENU_SCENE_INVALID;
        for(size_t p=0;p<4;p++) {
            size_t expected=scene->separate_variants?scene->variant_count:1;
            if(group->pass_count[p]!=expected||(expected&&!group->passes[p]))return SSX3_MENU_SCENE_INVALID;
            for(size_t i=0;i<expected;i++) {
                struct ssx3_menu_mesh_call *call=&group->passes[p][i];
                if(call->mesh.started||call->mesh.asset||call->hierarchy_ref||call->local_influences||call->local_count)return SSX3_MENU_SCENE_INVALID;
            }
        }
    }
    for(size_t g=0;g<scene->group_count;g++) {
        int admitted=admit_scalar_map(&scene->groups[g]);
        if(admitted<=0)return admitted<0?SSX3_MENU_SCENE_NOMEM:SSX3_MENU_SCENE_INVALID;
    }
    /* Sorting unique keys is equivalent to the source comparator when every
     * possible signed subtraction is representable. Reject unqualified ties. */
    for(size_t i=0;i<scene->group_count;i++)for(size_t j=i+1;j<scene->group_count;j++) {
        int64_t delta=(int64_t)scene->groups[i].sort_key-scene->groups[j].sort_key;
        if(!delta||delta>INT32_MAX||delta<-(int64_t)INT32_MAX)return SSX3_MENU_SCENE_INVALID;
    }
    for(size_t i=1;i<scene->group_count;i++) {
        struct ssx3_menu_mesh_scene_group item=scene->groups[i];size_t j=i;
        while(j&&scene->groups[j-1].sort_key>item.sort_key){scene->groups[j]=scene->groups[j-1];--j;}
        scene->groups[j]=item;
    }
    size_t capacity=scene->group_count;
    for(size_t g=0;g<scene->group_count;g++)for(size_t p=0;p<4;p++) {
        if(scene->groups[g].pass_count[p]>SIZE_MAX-capacity)return SSX3_MENU_SCENE_INVALID;
        capacity+=scene->groups[g].pass_count[p];
    }
    if(capacity>SIZE_MAX/sizeof *scene->hierarchies)return SSX3_MENU_SCENE_INVALID;
    scene->hierarchies=capacity?calloc(capacity,sizeof *scene->hierarchies):NULL;
    if(capacity&&!scene->hierarchies)return SSX3_MENU_SCENE_NOMEM;
    scene->hierarchy_capacity=capacity;
    for(size_t g=0;g<scene->group_count;g++) {
        struct ssx3_mesh_hierarchy_asset *h=scene->groups[g].hierarchy,*existing;
        if(!hierarchy_find(scene,h->source_base,h->source_offset,h->count,&existing))return SSX3_MENU_SCENE_INVALID;
        /* Already-decoded duplicate group owners are not silently merged: a
         * prior mutation could have changed either real native object. */
        if(existing && existing!=h)return SSX3_MENU_SCENE_INVALID;
        if(!existing)scene->hierarchies[scene->hierarchy_count++]=(struct ssx3_menu_hierarchy_lease){h,0};
    }
    for(size_t g=0;g<scene->group_count;g++)for(size_t p=0;p<4;p++) {
        struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
        for(size_t j=0;j<group->pass_count[p];j++) {
            struct ssx3_menu_mesh_call *call=&group->passes[p][j];
            if(!call->asset&&!call->backing)continue;
            const unsigned char *h;unsigned char *base;size_t bytes;
            if(!ssx3_menu_mesh_call_span(call,&h,&base,&bytes))return SSX3_MENU_SCENE_INVALID;
            int16_t count;uint16_t bits=read16(h+0x1aa);memcpy(&count,&bits,2);
            size_t offset=read32(h+0x24);
            if(count<0)return SSX3_MENU_SCENE_INVALID;
            struct ssx3_mesh_hierarchy_asset *existing;
            if(!hierarchy_find(scene,base,offset,(size_t)count,&existing))return SSX3_MENU_SCENE_INVALID;
            if(!existing) {
                existing=calloc(1,sizeof *existing);
                if(!existing)return SSX3_MENU_SCENE_NOMEM;
                enum ssx3_mesh_hierarchy_result hr=ssx3_mesh_hierarchy_decode(existing,
                    base,bytes,offset,count);
                if(hr!=SSX3_MESH_HIERARCHY_OK){free(existing);return hr==SSX3_MESH_HIERARCHY_NOMEM?SSX3_MENU_SCENE_NOMEM:SSX3_MENU_SCENE_INVALID;}
                scene->hierarchies[scene->hierarchy_count++]=(struct ssx3_menu_hierarchy_lease){existing,1};
            }
            call->hierarchy_ref=existing;
        }
    }
    size_t offset_count=scene->group_count?(size_t)scene->groups[scene->group_count-1].sort_key+1:0;
    if(offset_count>UINT32_MAX/4u)return SSX3_MENU_SCENE_INVALID;
    uint32_t *offsets=offset_count?malloc(offset_count*sizeof *offsets):NULL;
    if(offset_count&&!offsets)return SSX3_MENU_SCENE_NOMEM;
    for(size_t i=0;i<offset_count;i++)offsets[i]=UINT32_MAX;
    scene->animation_update_mask=0;
    size_t matrix_count=0,weight_count=0;int32_t weight_groups=0;
    for(size_t g=0;g<scene->group_count;g++) {
        struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
        if(group->hierarchy->count>INT32_MAX-matrix_count) {
            free(offsets);return SSX3_MENU_SCENE_INVALID;
        }
        group->first_matrix=matrix_count;
        group->first_weight=weight_count;
        offsets[(size_t)group->sort_key]=(uint32_t)matrix_count;
        matrix_count+=group->hierarchy->count;
        if((size_t)group->morph_weight_count>INT32_MAX-weight_count) {
            free(offsets);return SSX3_MENU_SCENE_INVALID;
        }
        weight_count+=(size_t)group->morph_weight_count;
        group->weight_group=group->morph_weight_count?weight_groups++:-1;
    }
    if(matrix_count+(size_t)weight_groups>64 || !renderer->owner || !renderer->owner->world) {
        free(offsets);return SSX3_MENU_SCENE_INVALID;
    }
    if(matrix_count) {
        scene->scaled_pose=malloc(matrix_count*sizeof *scene->scaled_pose);
        scene->pose_current=malloc(matrix_count*sizeof *scene->pose_current);
        scene->bone_transforms=malloc(matrix_count*sizeof *scene->bone_transforms);
        scene->bone_positions=malloc(matrix_count*sizeof *scene->bone_positions);
        scene->bone_rotations=malloc(matrix_count*sizeof *scene->bone_rotations);
        scene->bone_channel_offsets=malloc(matrix_count*sizeof *scene->bone_channel_offsets);
        if(!scene->scaled_pose||!scene->pose_current||!scene->bone_transforms||
           !scene->bone_positions||!scene->bone_rotations||!scene->bone_channel_offsets) {
            free(offsets);return SSX3_MENU_SCENE_NOMEM;
        }
        for(size_t i=0;i<matrix_count;i++) {
            memcpy(scene->scaled_pose[i],renderer->owner->world->identity_matrix,sizeof scene->scaled_pose[i]);
            memcpy(scene->pose_current[i],renderer->owner->world->identity_matrix,sizeof scene->pose_current[i]);
            memcpy(scene->bone_transforms[i],renderer->owner->world->identity_transform,sizeof scene->bone_transforms[i]);
        }
        uint32_t channel=0;
        for(size_t g=0;g<scene->group_count;g++) {
            struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
            for(size_t i=0;i<group->hierarchy->count;i++) {
                scene->bone_channel_offsets[group->first_matrix+i]=channel;
                uint16_t flags=group->hierarchy->nodes[i].flags;
                if(flags&1u)channel+=3u;
                if(flags&2u)channel+=3u;
            }
        }
        scene->pose_count=matrix_count;
    }
    scene->weights=weight_count?malloc(weight_count*sizeof *scene->weights):NULL;
    scene->weight_initialized=weight_count?calloc(weight_count,1):NULL;
    if(weight_count&&(!scene->weights||!scene->weight_initialized)){free(offsets);return SSX3_MENU_SCENE_NOMEM;}
    scene->weight_count=weight_count;
    for(size_t g=0;g<scene->group_count;g++) {
        struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
        size_t n=group->hierarchy->count;
        group->matrix_mask=n==64?UINT64_MAX:(n?((UINT64_C(1)<<n)-1)<<group->first_matrix:0);
        if(group->weight_group>=0)group->matrix_mask|=UINT64_C(1)<<(matrix_count+(size_t)group->weight_group);
        scene->matrix_mask|=group->matrix_mask;
    }
    if(scene->collection_count) {
        ssx3_texture_registry_set_collections(registry,scene->collections,scene->collection_count);
        if(scene->separate_variants &&
           !ssx3_texture_registry_preload(renderer,registry,scene->collections,
             &scene->collection_count,outcome,partial_texture)) {
            free(offsets);return SSX3_MENU_SCENE_MESH_FAILED;
        }
    }
    for(size_t p=0;p<4;p++) {
        struct ssx3_mesh_influence_view entries[1024];
        struct ssx3_mesh_local_influences local={entries,0,1024};
        for(size_t g=0;g<scene->group_count;g++) {
            struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
            for(size_t i=0;i<group->pass_count[p];i++) {
                struct ssx3_menu_mesh_call *call=&group->passes[p][i];
                if(!call->asset&&!call->backing)continue;
                const unsigned char *h;unsigned char *base;size_t bytes;
                if(!ssx3_menu_mesh_call_span(call,&h,&base,&bytes)){free(offsets);return SSX3_MENU_SCENE_INVALID;}
                if(ssx3_menu_mesh_open_span(&call->mesh,h,base,bytes,
                    call->hierarchy_ref,offsets,offset_count,
                    group->weight_group>=0?scene->weights+group->first_weight:NULL,
                    (size_t)group->morph_weight_count,&local,
                    renderer,registry,environment,outcome,partial_texture)!=SSX3_MENU_MESH_OK)
                    {free(offsets);return SSX3_MENU_SCENE_MESH_FAILED;}
                if(call->mesh.mesh.morph.target_count>0)
                    memset(scene->weight_initialized+group->first_weight,1,(size_t)call->mesh.mesh.morph.target_count);
                if(scene->separate_variants) {
                    if(!snapshot(&call->local_influences,&call->local_count,&local)){free(offsets);return SSX3_MENU_SCENE_NOMEM;}
                    local.count=0;
                }
            }
        }
        if(!scene->separate_variants &&
           !snapshot(&scene->shared_influences[p],&scene->shared_count[p],&local)){free(offsets);return SSX3_MENU_SCENE_NOMEM;}
    }
    free(offsets);
    struct ssx3_mesh_palette_group *palette_groups=scene->group_count?malloc(scene->group_count*sizeof *palette_groups):NULL;
    if(scene->group_count&&!palette_groups)return SSX3_MENU_SCENE_NOMEM;
    for(size_t g=0;g<scene->group_count;g++) {
        palette_groups[g].hierarchy=scene->groups[g].hierarchy;
        palette_groups[g].first_matrix=scene->groups[g].first_matrix;
    }
    enum ssx3_mesh_palette_result result=ssx3_mesh_palette_build(&scene->inverse_bind,
        palette_groups,scene->group_count,matrix_count,zero_vector);
    free(palette_groups);
    if(result!=SSX3_MESH_PALETTE_OK)return SSX3_MENU_SCENE_PALETTE_FAILED;
    /* 20ABF4 snapshots the renderer's real name/selector cache only in the
     * shared-variant mode; the per-variant mode leaves its prior owner alone. */
    if(!scene->separate_variants && registry->count) {
        scene->saved_texture_cache=malloc(registry->count*sizeof *scene->saved_texture_cache);
        if(!scene->saved_texture_cache)return SSX3_MENU_SCENE_NOMEM;
        memcpy(scene->saved_texture_cache,registry->cache,
               registry->count*sizeof *scene->saved_texture_cache);
        scene->saved_texture_count=registry->count;
    }
    if(!ssx3_menu_scene_publish_pose(scene))return scene->pose_error==ENOMEM?SSX3_MENU_SCENE_NOMEM:SSX3_MENU_SCENE_INVALID;
    scene->ready=1;return SSX3_MENU_SCENE_OK;
}
