#include "frontend/scenes/mesh_owner.h"
#include "scene/mesh/decode.h"
#include <string.h>
static uint16_t read_u16(const unsigned char *p)
{return (uint16_t)((uint16_t)p[0]|((uint16_t)p[1]<<8));}
static int16_t read_i16(const unsigned char *p)
{uint16_t u=read_u16(p);int16_t v;memcpy(&v,&u,sizeof v);return v;}
static uint32_t read_u32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
void ssx3_menu_mesh_close(struct ssx3_menu_mesh_owner *owner)
{
    if(!owner)return;
    ssx3_mesh_vertex_cache_close(&owner->mesh);
    ssx3_native_mesh_morph_buffers_close(&owner->mesh);
    ssx3_mesh_parts_close(&owner->parts);
    ssx3_mesh_influence_asset_close(&owner->influences);
    ssx3_mesh_hierarchy_close(&owner->hierarchy);
    ssx3_mesh_morph_asset_close(&owner->morph);
    memset(owner,0,sizeof *owner);
}
enum ssx3_menu_mesh_result ssx3_menu_mesh_open_span(
    struct ssx3_menu_mesh_owner *owner,const unsigned char *h,unsigned char *base,size_t bytes,
    struct ssx3_mesh_hierarchy_asset *shared_hierarchy,
    const uint32_t *group_offsets,size_t group_count,float *weights,size_t weight_count,
    struct ssx3_mesh_local_influences *local,
    struct ssx3_renderer *renderer,struct ssx3_texture_registry *registry,
    const int32_t environment[10],struct ssx3_texture_load_outcome *outcome,
    int32_t *partial_texture)
{
    if(!owner||owner->started||owner->asset||!h||!base||
       !local||!renderer||!registry||!environment)
        return SSX3_MENU_MESH_INVALID;
    int16_t bones=read_i16(h+0x1aa),targets=read_i16(h+0x1ac);
    int16_t influences=read_i16(h+0x1b2),parts=read_i16(h+0x1b4);
    int16_t vertices=read_i16(h+0x1bc);
    size_t stream=read_u32(h+0x40);
    if(bones<0||targets<0||targets>64||influences<0||parts<0||vertices<0||
       stream>bytes||(size_t)vertices>(bytes-stream)/24)
        return SSX3_MENU_MESH_INVALID;
    owner->started=1;
    owner->mesh.morph.target_count=targets;owner->mesh.morph.vertex_count=vertices;
    if(ssx3_mesh_morph_asset_open(&owner->morph,&owner->mesh,base,bytes,
        read_u32(h+0x2c),weights,weight_count)!=SSX3_MORPH_ASSET_OK)
        return SSX3_MENU_MESH_MORPH_FAILED;
    if(shared_hierarchy) {
        if(shared_hierarchy->source_base!=base || shared_hierarchy->source_offset!=read_u32(h+0x24) ||
           shared_hierarchy->count!=(size_t)bones ||
           ssx3_mesh_hierarchy_rebase(shared_hierarchy,group_offsets,group_count)!=SSX3_MESH_HIERARCHY_OK)
            return SSX3_MENU_MESH_HIERARCHY_FAILED;
        owner->hierarchy_ref=shared_hierarchy;
    } else {
        if(ssx3_mesh_hierarchy_open(&owner->hierarchy,base,bytes,read_u32(h+0x24),
            bones,group_offsets,group_count)!=SSX3_MESH_HIERARCHY_OK)
            return SSX3_MENU_MESH_HIERARCHY_FAILED;
        owner->hierarchy_ref=&owner->hierarchy;
    }
    if(ssx3_mesh_influence_asset_decode(&owner->influences,base,bytes,
        read_u32(h+0x34),influences)!=SSX3_INFLUENCE_ASSET_OK ||
       ssx3_mesh_influence_asset_apply(&owner->influences,local,
        group_offsets,group_count)!=SSX3_INFLUENCE_ASSET_OK)
        return SSX3_MENU_MESH_INFLUENCE_FAILED;
    if(ssx3_mesh_parts_decode(&owner->parts,&owner->mesh,base,bytes,
        read_u32(h+0x38),parts)!=SSX3_MESH_PARTS_OK ||
       ssx3_mesh_parts_apply(&owner->parts,renderer,registry,&owner->influences,
        environment,outcome,partial_texture)!=SSX3_MESH_PARTS_OK)
        return SSX3_MENU_MESH_PARTS_FAILED;
    if(!ssx3_native_mesh_morph_buffers_open(&owner->mesh))
        return SSX3_MENU_MESH_STREAM_FAILED;
    owner->first_stream.bytes=base+stream;
    owner->first_stream.size=(size_t)vertices*24;
    owner->mesh.first_stream=&owner->first_stream;
    if(!ssx3_mesh_vertex_cache_open(&owner->mesh))return SSX3_MENU_MESH_STREAM_FAILED;
    owner->ready=1;
    return SSX3_MENU_MESH_OK;
}

enum ssx3_menu_mesh_result ssx3_menu_mesh_open(
 struct ssx3_menu_mesh_owner *owner,struct ssx3_scene_asset_entry *asset,size_t header,
 struct ssx3_mesh_hierarchy_asset *hierarchy,const uint32_t *offsets,size_t count,
 float *weights,size_t weight_count,
 struct ssx3_mesh_local_influences *local,struct ssx3_renderer *renderer,
 struct ssx3_texture_registry *registry,const int32_t environment[10],
 struct ssx3_texture_load_outcome *outcome,int32_t *partial)
{
 if(!asset||asset->state!=1||!asset->bytes||header>asset->allocation_size||
    asset->allocation_size-header<0x1be)return SSX3_MENU_MESH_INVALID;
 enum ssx3_menu_mesh_result r=ssx3_menu_mesh_open_span(owner,asset->bytes+header,
   asset->bytes,asset->allocation_size,hierarchy,offsets,count,weights,weight_count,
   local,renderer,registry,environment,outcome,partial);
 if(owner && r!=SSX3_MENU_MESH_INVALID)owner->asset=asset;
 return r;
}
